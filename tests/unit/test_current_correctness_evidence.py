"""Current qualification rejects stale identities and unauthenticated payloads."""
from __future__ import annotations

import hashlib
import gzip
import io
import json
import platform
import subprocess
from pathlib import Path
import sys
import tempfile
import tarfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
sys.path.insert(0, str(ROOT / "scripts/build/release"))
sys.path.insert(0, str(ROOT / "tests/unit"))
import correctness_evidence as evidence
import check_vj_complete_correctness_gate as prerequisite
from cpp_release_content import content_contract, inspect_content

SYSTEM = "linux" if platform.system() == "Linux" else "macos"
ARCH = "aarch64" if platform.machine() in {"aarch64", "arm64"} else "x86_64"
TARGET = ARCH + ("-linux.5.10...6.19-gnu.2.31" if SYSTEM == "linux" else "-macos.11.0...15.6-none")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class EvidenceTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.prefix = self.root / "installed"
        self.binary = self.prefix / "bin/vj"
        self.identity = {
            "schema": "vj-build-info/v1", "executionSolution": "component-runtime",
            "startupPolicy": "component", "buildConfiguration": {
                "target": SYSTEM + "-" + ARCH, "targetTriple": TARGET,
                "optimization": "ReleaseFast", "linkage": "static",
                "sanitizer": "none", "llvmAvailable": True,
            },
        }
        contract = content_contract("component-runtime", SYSTEM + "-" + ARCH, "release")
        script = "#!" + sys.executable + "\nprint(" + repr(json.dumps(self.identity)) + ")\n"
        for row in contract["files"]:
            p = self.prefix / row["source"]
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(script if row["role"] == "executable" else "fixture")
            if row["role"] == "executable":
                p.chmod(0o755)
        for name in ("stdlib.vjp", "stdlib.vjsi"):
            p = self.prefix / "stdlib" / name
            p.parent.mkdir(exist_ok=True)
            p.write_text("checked fixture")
        self.receipt = self.prefix / "CPP-BUILD.json"
        self.write(self.receipt, {
            "schema": "vj-cpp-build-input/v1", "scope": "runtime-inputs",
            "formalReleaseAccepted": False, "sourceProvenanceAccepted": False,
            "contentRoot": str(self.prefix), "sourceLayout": "release",
            "identity": self.identity, "files": inspect_content(self.prefix, contract)["files"],
        })
        self.source = self.root / "app.vj"
        self.source.write_text("fn main() {}")
        self.sources = self.root / "sources.json"
        self.write(self.sources, self.inventory())
        self.cohort = self.root / "cohort"
        self.cohort.mkdir()
        self.write(self.cohort / "acceptance.json", {"status": "passed-scoped"})
        self.write(self.cohort / "exit.json", {
            "exit": 0, "expectedExit": 0, "forced": False,
            "childReaped": True, "processGroupExited": True,
            "interrupted": None, "retirementError": None,
        })
        self.binding_path = self.root / "binding.json"
        self.binding = {
            "schema": "vj.correctness-acquisition/v3", "producerSha256": digest(self.binary),
            "targetTriple": TARGET, "sourceInventory": self.ref(self.sources),
            "inputsBefore": self.ref(self.sources), "inputsAfter": self.ref(self.sources),
            "evidenceRoot": str(self.cohort), "command": [str(self.binary), "run", str(self.source)],
            "exitCode": 0, "mode": "acquired", "acquisitionInputSnapshots": {},
            "files": {str(p.relative_to(self.cohort)): digest(p) for p in self.cohort.iterdir()},
        }
        self.write(self.binding_path, self.binding)
        self.manifest_path = self.root / "manifest.json"
        self.manifest = {
            "schema": "vj.correctness-evidence-set/v3",
            "producer": {"binary": str(self.binary), "sha256": digest(self.binary),
                         "buildReceipt": self.ref(self.receipt), "identity": self.identity},
            "sourceInventory": self.ref(self.sources),
            "cohorts": {"service": self.ref(self.binding_path)},
        }
        self.save()
        self.addCleanup(patch.stopall)
        patch.object(evidence, "program_inputs", side_effect=lambda binary: self.inventory()).start()

    def test_sdk_input_tree_keeps_explicit_links_but_rejects_extra_members(self):
        sdk = self.root / 'sdk'
        sdk.mkdir()
        data = sdk / 'data'
        data.write_bytes(b'fixed')
        link = sdk / 'alias'
        link.symlink_to('data')
        current = self.authenticate()
        current.track(data, digest(data))
        current.track_link(data, None)
        current.track_link(link, 'data')
        current.track_input_tree(sdk, {'data', 'alias'})
        current.verify_unchanged()
        (sdk / 'extra').write_bytes(b'changed resolver input')
        with self.assertRaisesRegex(ValueError, 'input tree member set'):
            current.verify_unchanged()

    def test_external_intermediate_link_retarget_is_rejected(self):
        sdk = self.root / 'sdk'
        sdk.mkdir()
        first, second = self.root / 'first', self.root / 'second'
        first.write_bytes(b'same bytes'); second.write_bytes(b'same bytes')
        selector = self.root / 'selector'; selector.symlink_to(first)
        link = sdk / 'tool'; link.symlink_to(selector)
        current = self.authenticate()
        current.track(first, digest(first)); current.track_link(first, None)
        current.track_link(link, str(selector), resolved=first)
        current.track_input_tree(sdk, {'tool'})
        current.verify_unchanged()
        selector.unlink(); selector.symlink_to(second)
        with self.assertRaisesRegex(ValueError, 'resolved.*identity'):
            current.verify_unchanged()

    def inventory(self) -> dict[str, str]:
        return {str(p): digest(p) for p in (self.binary, self.source)}

    @staticmethod
    def write(path: Path, data: object) -> None:
        path.write_text(json.dumps(data, indent=2) + "\n")

    @staticmethod
    def ref(path: Path) -> dict[str, str]:
        return {"path": str(path), "sha256": digest(path)}

    def save(self) -> None:
        self.write(self.binding_path, self.binding)
        self.manifest["cohorts"]["service"] = self.ref(self.binding_path)
        self.write(self.manifest_path, self.manifest)

    def authenticate(self) -> evidence.EvidenceSet:
        return evidence.EvidenceSet(self.manifest_path, self.binary, TARGET)

    def test_current_payload_is_authenticated_without_running_evidence_commands(self) -> None:
        self.binding["command"] = ["/must/not/be/executed"]
        self.save()
        current = self.authenticate()
        self.assertEqual(current.cohort("service").read("acceptance.json")["status"], "passed-scoped")
        current.verify_unchanged()

    def test_input_reference_reuses_authenticated_archive_without_copying_producer(self) -> None:
        archive=self.cohort/'inputs.tar.gz';archive.write_bytes(b'immutable archived producer')
        self.binding['files']['inputs.tar.gz']=digest(archive);self.save()
        overlay=self.root/'checker.py';overlay.write_text('print("fixture")\n')
        output=self.root/'new-acquisition';output.mkdir()
        result=evidence.retain_input_reference(self.manifest_path,self.binary,output,
            {**self.inventory(),str(overlay):digest(overlay)})
        self.assertEqual(result['archive'],self.ref(archive))
        copied=list((output/'input-overlay').iterdir())
        self.assertEqual(len(copied),1)
        self.assertEqual(copied[0].read_bytes(),overlay.read_bytes())
        self.assertFalse((output/'inputs.tar.gz').exists())
        from types import SimpleNamespace
        payload=SimpleNamespace(root=output,read=lambda name:json.loads((output/name).read_text()),
            files={p.relative_to(output).as_posix():digest(p)for p in output.rglob('*')if p.is_file()})
        evidence.verify_input_reference(self.authenticate(),payload,
            {**self.inventory(),str(overlay):digest(overlay)})
        reference=payload.read('source-input-reference.json')
        for mutation in ('binding','archive','missing-overlay','extra-overlay','escaped-overlay','source-lineage'):
            changed=json.loads(json.dumps(reference))
            if mutation=='binding':changed['coreBinding']=None
            elif mutation=='archive':changed['archive']['path']='/different/archive.tar.gz'
            elif mutation=='missing-overlay':changed['overlays']={}
            elif mutation=='extra-overlay':changed['overlays']['extra']={}
            elif mutation=='escaped-overlay':changed['overlays'][str(overlay)]['path']=str(overlay)
            else:
                different=self.root/'different-source-inventory.json'
                self.write(different,{**self.inventory(),str(ROOT/'scripts/checks/product/check_vj_service_correctness.py'):'a'*64})
                changed['sourceInventory']=self.ref(different)
            self.write(output/'source-input-reference.json',changed)
            with self.subTest(mutation=mutation),self.assertRaises(ValueError):
                evidence.verify_input_reference(self.authenticate(),payload,
                    {**self.inventory(),str(overlay):digest(overlay)})
        self.write(output/'source-input-reference.json',reference)
        archive.write_bytes(b'changed immutable input')
        with self.assertRaises(ValueError):
            evidence.retain_input_reference(self.manifest_path,self.binary,output,self.inventory())

    def prepare_capsule_archive(self):
        capsule_root = self.root / 'capsule'
        capsule_root.mkdir()
        base = capsule_root / 'base.tar.gz'
        index = capsule_root / 'base.json'
        self.write(index, self.inventory())
        stream = io.BytesIO()
        with tarfile.open(fileobj=stream, mode='w', format=tarfile.PAX_FORMAT) as archive:
            for name in sorted(self.inventory()):
                data = Path(name).read_bytes()
                member = tarfile.TarInfo(name.lstrip('/'))
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
        base.write_bytes(gzip.compress(stream.getvalue(), mtime=0))
        byte_ref = lambda path: {**self.ref(path), 'bytes': path.stat().st_size}
        capsule = capsule_root / 'capsule.json'
        self.write(capsule, {'schema': 'vj.input-capsule/v1',
                            'base': {'archive': byte_ref(base), 'inventory': byte_ref(index)},
                            'identities': self.inventory(), 'overlays': {}})
        identities = {**self.inventory(), **{name: digest(Path(name)) for name in evidence.ACQUISITION_OWNERS}}
        self.write(self.cohort / 'identities.json', identities)
        from check_vj_service_correctness import archive_inputs
        metadata = archive_inputs(self.cohort, identities, capsule=capsule)
        self.binding['acquisitionInputSnapshots'] = {
            name: {'snapshot': self.ref(Path(row['path'])), 'symlinkTarget': None}
            for name, row in metadata['acquisitionOverlays'].items()}
        self.refresh_capsule_binding()
        return capsule, base, metadata

    def refresh_capsule_binding(self):
        self.binding['files'] = {path.relative_to(self.cohort).as_posix(): digest(path)
                                 for path in self.cohort.rglob('*') if path.is_file()}
        self.save()

    def test_capsule_archive_preserves_reference_lineage_and_publication_drift(self):
        _, base, _ = self.prepare_capsule_archive()
        archive = self.cohort / 'input-archive.json'
        owner = self.authenticate()
        self.assertEqual(evidence.core_archive_reference(owner, owner.cohort('service')), self.ref(archive))
        output = self.root / 'capsule-consumer'
        output.mkdir()
        record = evidence.retain_input_reference(self.manifest_path, self.binary, output, self.inventory())
        self.assertEqual(record['archive'], self.ref(archive))
        self.assertFalse((output / 'inputs.tar.gz').exists())
        from types import SimpleNamespace
        payload = SimpleNamespace(root=output, read=lambda name: json.loads((output/name).read_text()),
            files={path.relative_to(output).as_posix(): digest(path)
                   for path in output.rglob('*') if path.is_file()})
        evidence.verify_input_reference(owner, payload, self.inventory())
        owner.verify_unchanged()
        base.write_bytes(b'corrupted after reference verification')
        with self.assertRaisesRegex(ValueError, 'dependency changed'):
            owner.verify_unchanged()

    def test_input_archive_keeps_large_producer_in_one_sealed_archive(self):
        """A producer is hashed and tarred once; it is never copied into inputs/."""
        from check_vj_service_correctness import archive_inputs

        producer = self.root / 'vj'
        # Keep this fixture small enough for the unit suite while exercising the
        # same binary-shaped path that previously caused the 110 MiB duplicate
        # copy to fail on the x86 evidence host.
        producer.write_bytes(b'ELF' + (b'\0' * (2 * 1024 * 1024)))
        identities = {str(producer): digest(producer), str(self.source): digest(self.source)}
        output = self.root / 'sealed'
        output.mkdir()
        metadata = archive_inputs(output, identities)

        self.assertEqual(metadata['entries'], 2)
        self.assertFalse((output / 'inputs').exists())
        self.assertFalse((output / 'inputs' / str(producer).lstrip('/')).exists())
        with tarfile.open(output / 'inputs.tar.gz', mode='r:gz') as archive:
            names = {member.name for member in archive}
        self.assertEqual(names, {str(producer).lstrip('/'), str(self.source).lstrip('/')})
        self.assertEqual(json.loads((output / 'input-archive.json').read_text())['byteVerification'], 'passed')

    def test_capsule_archive_requires_all_acquisition_bytes_and_single_owner(self):
        _, _, metadata = self.prepare_capsule_archive()
        changed = json.loads(json.dumps(metadata))
        changed['acquisitionOverlays'] = {}
        self.write(self.cohort / 'input-archive.json', changed)
        self.refresh_capsule_binding()
        owner = self.authenticate()
        with self.assertRaisesRegex(ValueError, 'overlay population'):
            evidence.core_archive_reference(owner, owner.cohort('service'))
        self.write(self.cohort / 'input-archive.json', metadata)
        (self.cohort / 'inputs.tar.gz').write_bytes(b'second archive owner')
        self.refresh_capsule_binding()
        owner = self.authenticate()
        with self.assertRaisesRegex(ValueError, 'ambiguous'):
            evidence.core_archive_reference(owner, owner.cohort('service'))

    def test_capsule_archive_cannot_omit_owner_declarations_with_their_bytes(self):
        capsule, _, metadata = self.prepare_capsule_archive()
        original = json.loads((self.cohort / 'identities.json').read_text())
        for missing in [set(evidence.ACQUISITION_OWNERS), {next(iter(evidence.ACQUISITION_OWNERS))}]:
            with self.subTest(missing=sorted(missing)):
                identities = {name: sha for name, sha in original.items() if name not in missing}
                output = self.root / ('missing-' + str(len(missing)))
                output.mkdir()
                from check_vj_service_correctness import archive_inputs
                with self.assertRaisesRegex(ValueError, 'acquisition owners'):
                    archive_inputs(output, identities, capsule=capsule)
                self.assertFalse((output / 'input-archive.json').exists())
                value = json.loads(json.dumps(metadata))
                value['acquisitionOverlays'] = {name: row for name, row in value['acquisitionOverlays'].items()
                                               if name not in missing}
                self.write(self.cohort / 'identities.json', identities)
                self.write(self.cohort / 'input-archive.json', value)
                self.binding['acquisitionInputSnapshots'] = {
                    name: {'snapshot': self.ref(Path(row['path'])), 'symlinkTarget': None}
                    for name, row in value['acquisitionOverlays'].items()}
                self.refresh_capsule_binding()
                owner = self.authenticate()
                with self.assertRaisesRegex(ValueError, 'acquisition owners'):
                    evidence.core_archive_reference(owner, owner.cohort('service'))

    def test_capsule_archive_rejects_wrong_current_source_and_unknown_schema(self):
        capsule, _, metadata = self.prepare_capsule_archive()
        value = json.loads(capsule.read_text())
        value['identities'][str(self.source)] = 'a' * 64
        self.write(capsule, value)
        other = self.root / 'wrong-core'
        other.mkdir()
        from check_vj_service_correctness import archive_inputs
        with self.assertRaisesRegex(ValueError, 'identity inventory'):
            archive_inputs(other, {**self.inventory(), **{name: digest(Path(name)) for name in evidence.ACQUISITION_OWNERS}},
                           capsule=capsule)
        self.assertFalse((other / 'input-archive.json').exists())
        metadata['schema'] = 'unsupported-input-archive'
        self.write(self.cohort / 'input-archive.json', metadata)
        self.refresh_capsule_binding()
        owner = self.authenticate()
        with self.assertRaisesRegex(ValueError, 'unsupported'):
            evidence.core_archive_reference(owner, owner.cohort('service'))

    def test_wrong_target_is_rejected(self) -> None:
        with self.assertRaisesRegex(ValueError, "target"):
            evidence.EvidenceSet(self.manifest_path, self.binary, "aarch64-linux-gnu")

    def test_historical_tool_bytes_are_retained_without_impersonating_current_source(self) -> None:
        tool=ROOT/'scripts/checks/product/check_vj_service_correctness.py'
        snapshot=self.root/'acquisition-tool.py';snapshot.write_text('# exact historical tool fixture\n')
        self.write(self.cohort/'inputs.json',{str(tool):digest(snapshot)})
        self.binding['files']['inputs.json']=digest(self.cohort/'inputs.json')
        self.binding['acquisitionInputSnapshots']={str(tool):{'snapshot':self.ref(snapshot),'symlinkTarget':None}}
        self.save()
        current=self.authenticate();current.cohort('service');current.verify_unchanged()
        snapshot.write_text('# changed acquisition input\n')
        with self.assertRaises(ValueError):self.authenticate().cohort('service')

    def test_wrong_producer_is_rejected(self) -> None:
        self.manifest["producer"]["sha256"] = "0" * 64
        self.save()
        with self.assertRaisesRegex(ValueError, "producer"):
            self.authenticate()

    def test_receipt_configuration_drift_is_rejected(self) -> None:
        receipt = json.loads(self.receipt.read_text())
        receipt["identity"]["buildConfiguration"]["targetTriple"] = "aarch64-linux-gnu"
        self.write(self.receipt, receipt)
        self.manifest["producer"]["buildReceipt"] = self.ref(self.receipt)
        self.save()
        with self.assertRaisesRegex(ValueError, "identity"):
            self.authenticate()

    def test_current_source_drift_is_rejected(self) -> None:
        self.source.write_text("changed source")
        with self.assertRaisesRegex(ValueError, "source"):
            self.authenticate()

    def test_cohort_producer_target_and_inputs_must_match(self) -> None:
        for key, value in (("producerSha256", "0" * 64), ("targetTriple", "aarch64-linux-gnu"),
                           ("exitCode", 1)):
            with self.subTest(key=key):
                original = self.binding[key]
                self.binding[key] = value
                self.save()
                with self.assertRaises(ValueError):
                    self.authenticate().cohort("service")
                self.binding[key] = original
        self.save()

    def test_payload_tamper_and_undeclared_file_are_rejected(self) -> None:
        current = self.authenticate()
        (self.cohort / "acceptance.json").write_text("{}")
        with self.assertRaises(ValueError):
            current.cohort("service")
        self.write(self.cohort / "acceptance.json", {"status": "passed-scoped"})
        (self.cohort / "extra.json").write_text("{}")
        with self.assertRaisesRegex(ValueError, "payload"):
            self.authenticate().cohort("service")

    def test_escaping_and_symlink_payloads_are_rejected(self) -> None:
        for name in ("../app.vj", "/app.vj"):
            self.binding["files"][name] = digest(self.source)
            self.save()
            with self.assertRaises(ValueError):
                self.authenticate().cohort("service")
            del self.binding["files"][name]
        (self.cohort / "alias").symlink_to(self.source)
        self.binding["files"]["alias"] = digest(self.source)
        self.save()
        with self.assertRaises(ValueError):
            self.authenticate().cohort("service")

    def test_forced_retirement_is_rejected_even_if_summary_passes(self) -> None:
        p = self.cohort / "exit.json"
        value = json.loads(p.read_text())
        value["forced"] = True
        self.write(p, value)
        self.binding["files"]["exit.json"] = digest(p)
        self.save()
        with self.assertRaisesRegex(ValueError, "retirement"):
            self.authenticate().cohort("service")

    def test_drift_after_validation_is_rejected_before_publication(self) -> None:
        current = self.authenticate()
        current.cohort("service")
        self.source.write_text("late change")
        with self.assertRaises(ValueError):
            current.verify_unchanged()

    def test_late_payload_addition_is_rejected(self) -> None:
        current = self.authenticate()
        current.cohort("service")
        (self.cohort / "late.json").write_text("{}")
        with self.assertRaisesRegex(ValueError, "payload"):
            current.verify_unchanged()

    def test_checker_input_drift_is_rejected(self) -> None:
        tool = self.root / "checker.py"
        tool.write_text("original checker")
        inputs = self.cohort / "inputs.json"
        self.write(inputs, {str(tool): digest(tool)})
        self.binding["files"]["inputs.json"] = digest(inputs)
        self.save()
        tool.write_text("modified checker")
        with self.assertRaisesRegex(ValueError, "checker"):
            self.authenticate().cohort("service")

    def test_reused_acquisition_requires_original_receipt(self) -> None:
        receipt = self.root / "original.json"
        original=dict(self.binding)
        self.write(receipt, {**original, "exitCode": 1})
        self.binding.update(mode="reused-immutable", originalReceipt=self.ref(receipt))
        self.save()
        with self.assertRaisesRegex(ValueError, "reused"):
            self.authenticate().cohort("service")
        self.write(receipt, {**original, "exitCode": 0})
        self.binding["originalReceipt"] = self.ref(receipt)
        self.save()
        self.authenticate().cohort("service")

    def test_reuse_cannot_rewrite_original_retirement_or_success(self) -> None:
        receipt=self.root/'original-retirement.json'
        retirement=self.cohort.joinpath('exit.json')
        settled=json.loads(retirement.read_text())
        original={**self.binding,'retirement':settled}
        self.binding.update(mode='reused-immutable',retirement=settled)
        for change in ({'forced':True},{'childReaped':False},{'processGroupExited':False},{'interrupted':'failed'}):
            self.write(receipt,{**original,'retirement':{**settled,**change}})
            self.binding['originalReceipt']=self.ref(receipt);self.save()
            with self.subTest(change=change),self.assertRaises(ValueError):self.authenticate().cohort('service')
        self.write(receipt,{**original,'exitCode':False})
        self.binding['originalReceipt']=self.ref(receipt);self.save()
        with self.assertRaises(ValueError):self.authenticate().cohort('service')

    def test_duplicate_and_nonfinite_json_are_rejected(self) -> None:
        for data in (b'{"status":1,"status":2}', b'{"status":NaN}'):
            with self.assertRaises(ValueError):
                evidence.decode(data)

    def test_atomic_publication_never_overwrites_an_existing_gate(self) -> None:
        current = self.authenticate()
        current.cohort("service")
        output = self.root / "gate.json"
        current.publish(output, {"status": "unit-fixture-only", "performance": "unknown"})
        value = json.loads(output.read_text())
        self.assertEqual(value["producerSha256"], digest(self.binary))
        self.assertEqual(value["targetTriple"], TARGET)
        original = output.read_bytes()
        with self.assertRaisesRegex(ValueError, "already exists"):
            current.publish(output, {"status": "replacement"})
        self.assertEqual(output.read_bytes(), original)

    def test_invalid_current_inputs_cannot_publish_a_gate(self) -> None:
        current = self.authenticate()
        self.source.write_text("changed")
        output = self.root / "gate.json"
        with self.assertRaises(ValueError):
            current.publish(output, {"status": "fixture"})
        self.assertFalse(output.exists())

    def test_current_candidate_replays_actual_payload_and_rejects_late_source_drift(self) -> None:
        import os
        import correctness_admission as admission
        gate = self.root / 'current-prerequisite.json'
        def checks(owner):
            return {'unitFixture': owner.cohort('service').read('acceptance.json')}
        owner = self.authenticate()
        owner.publish(gate, {'status':'passed-vj-complete-prerequisite', 'fullReplacementGate':False,
                             'nodeComparisons':'not run', 'performance':'unknown', 'checks':checks(owner)})
        with patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}), patch.object(admission,'_candidate_lease',None), patch.object(prerequisite,'check_all',side_effect=checks):
            admission.qualify_gate(gate,self.binary,candidate_mode=True)
            admission.require_candidate_correctness(gate)
            self.source.write_text('late changed application')
            with self.assertRaisesRegex(ValueError,'source inventory'):
                admission.qualify_gate(gate,self.binary,candidate_mode=True)
            with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)

    def test_current_candidate_rejects_raw_payload_drift_before_lease(self) -> None:
        import os
        import correctness_admission as admission
        gate = self.root / 'current-prerequisite.json'
        def checks(owner):
            return {'unitFixture': owner.cohort('service').read('acceptance.json')}
        owner = self.authenticate()
        owner.publish(gate, {'status':'passed-vj-complete-prerequisite', 'fullReplacementGate':False,
                             'nodeComparisons':'not run', 'performance':'unknown', 'checks':checks(owner)})
        (self.cohort/'acceptance.json').write_text('{"status":"counterexample"}')
        with patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}), patch.object(admission,'_candidate_lease',None), patch.object(prerequisite,'check_all',side_effect=checks):
            with self.assertRaises(ValueError): admission.qualify_gate(gate,self.binary,candidate_mode=True)
            with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)

    def test_nested_prerequisite_remains_authenticated_until_publication(self) -> None:
        outer = self.authenticate()
        prior = self.authenticate()
        prior.cohort("service")
        outer.include(prior)
        (self.cohort / "acceptance.json").write_text("{}")
        with self.assertRaises(ValueError):
            outer.publish(self.root / "gate.json", {"status": "fixture"})
        self.assertFalse((self.root / "gate.json").exists())

    def test_same_byte_link_retarget_is_rejected_at_publication(self) -> None:
        first, second, alias = (self.root / name for name in ("first", "second", "alias"))
        first.write_text("same bytes")
        second.write_bytes(first.read_bytes())
        alias.symlink_to(first)
        inputs = self.cohort / "inputs.json"
        self.write(inputs, {str(alias): {"sha256": digest(alias), "symlinkTarget": str(first)}})
        self.binding["files"]["inputs.json"] = digest(inputs)
        self.save()
        prior = self.authenticate()
        prior.cohort("service")
        outer = self.authenticate()
        outer.include(prior)
        alias.unlink()
        alias.symlink_to(second)
        with self.assertRaisesRegex(ValueError, "link identity"):
            outer.verify_unchanged()


class PayloadFixture:
    """Synthetic domain input only; never an acquisition or acceptance report."""

    def __init__(self, values: dict[str, object]) -> None:
        self.values = values
        self.files = dict.fromkeys(values)

    def read(self, name: str) -> object:
        return self.values[name]


class SemanticTests(unittest.TestCase):
    def test_artifact_presence_without_artifact_execution_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            binary, artifact = root / "vj", root / "program.vjp"
            owner = unittest.mock.Mock()
            owner.binary = binary
            result = {"artifact": {"path": str(artifact), "sha256": "a" * 64}}
            payload = PayloadFixture({
                "artifact.json": {"lane": "program", **result["artifact"]},
                "vj/command.json": {"command": [str(binary), "run", "--no-env", str(root / "source.vj")]},
            })
            payload.root = root
            payload.files["program.vjp"] = "a" * 64
            with self.assertRaisesRegex(ValueError, "executed a different"):
                prerequisite.verify_blog_execution(owner, payload, "program", result)

    def test_retained_trace_inspection_performs_no_writes(self) -> None:
        import importlib
        oracle = importlib.import_module("test_service_correctness_oracle")
        fixture = oracle.TierProfileOracleTests()
        fixture.setUp()
        gate = oracle.MODULE
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            events = [{"phase": name, "trace_pid": 123}
                      for name in ("source.parse", "cpp.checked-program-lowering")]
            (directory / "trace.jsonl").write_text("\n".join(json.dumps(row) for row in events) + "\n")
            (directory / "command.json").write_text(json.dumps({
                "pid": 123, "environment": {"VJ_COMPONENT_COST_PROFILE_FILE": str(directory / "cost.json")}}))
            (directory / "cost.json").write_text(json.dumps(fixture.profile))
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            gate.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            before = {p.name: p.read_bytes() for p in directory.iterdir()}
            with patch.object(gate, "write_json", side_effect=AssertionError("read-only verification wrote evidence")):
                value = gate.inspect_lane_trace(directory, "source", diagnostic_tiers=True)
            self.assertEqual(value, json.loads(before["tier-observations.json"]))
            self.assertEqual({p.name: p.read_bytes() for p in directory.iterdir()}, before)

    def test_status_only_files_cannot_enter_the_full_gate_cli(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "gate.json"
            result = subprocess.run([
                sys.executable, str(ROOT / "scripts/checks/product/check_vj_full_replacement_correctness_gate.py"),
                "--output", str(output),
            ], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"--manifest", result.stderr)
            self.assertFalse(output.exists())

    @patch.object(evidence, 'core_archive_reference')
    def test_current_service_mode_requires_all_raw_validated_responses(self, archive_reference) -> None:
        # This synthetic domain fixture isolates response coverage. Real archive
        # ownership and corruption are checked by EvidenceTests.
        for diagnostic, express_count in ((False, 8), (True, 40)):
            with self.subTest(diagnostic=diagnostic):
                values = {"acceptance.json": {
                    "status": "passed-scoped", "inputStability": "verified", "diagnosticTiers": diagnostic,
                    "lanes": {lane: {"status": "passed", "expressValidatedResponses": express_count,
                                     "blogValidatedResponses": 98} for lane in ("source", "program", "aot")},
                }}
                for lane in ("source", "program", "aot"):
                    for work, count in (("express", express_count), ("blog/api", 98)):
                        values[f"{lane}/{work}/readiness-0000.json"] = {"validated": True}
                        for n in range(count - 1):
                            values[f"{lane}/{work}/request-{n:04d}.json"] = {"validated": True}
                payload = PayloadFixture(values)
                owner = unittest.mock.Mock()
                owner.cohort.return_value = payload
                self.assertEqual(prerequisite.check_service(owner)["expressResponsesPerLane"], express_count)
                self.assertEqual(prerequisite.check_service(owner)["blogResponsesPerLane"], 98)
                values["acceptance.json"]["lanes"]["source"]["blogValidatedResponses"] = 94
                with self.assertRaisesRegex(ValueError, "response population"):
                    prerequisite.check_service(owner)
                values["acceptance.json"]["lanes"]["source"]["blogValidatedResponses"] = 98
                values["source/express/request-0000.json"] = {"validated": False}
                with self.assertRaisesRegex(ValueError, "raw service"):
                    prerequisite.check_service(owner)
                values["source/express/request-0000.json"] = {"validated": True}
                readiness_only = {name.replace("request-", "readiness-"): value for name, value in values.items()}
                owner.cohort.return_value = PayloadFixture(readiness_only)
                with self.assertRaisesRegex(ValueError, "raw service"):
                    prerequisite.check_service(owner)

    def test_empty_blog_coverage_and_invalid_raw_cases_are_rejected(self) -> None:
        values = {
            "result.json": {"scope": "VJ-only", "nodeComparisons": "not run", "casesPerRuntime": 75, "lane": "source"},
            "state.json": {"state": "complete-vj-only-acquisition", "mismatches": 0, "lane": "source"},
            "vj/coverage.json": {"registered": [], "covered": [], "uncovered": []},
            **{f"vj/case-{n:03d}.json": {"label": str(n), "valid": True} for n in range(75)},
        }
        payload = PayloadFixture(values)
        owner = unittest.mock.Mock()
        owner.cohort.return_value = payload
        with patch("check_vjblog_application_equivalence.routes", return_value=[]):
            with self.assertRaisesRegex(ValueError, "route coverage"):
                prerequisite.check_blog(owner)
        route = {"method": "GET", "path": "/"}
        values["vj/coverage.json"] = {"registered": [route], "covered": [["GET", "/"]], "uncovered": []}
        with patch("check_vjblog_application_equivalence.routes", return_value=[route]):
            values["vj/case-000.json"]["valid"] = False
            with self.assertRaisesRegex(ValueError, "raw cases"):
                prerequisite.check_blog(owner)

    def test_worker_counts_without_raw_cases_are_rejected(self) -> None:
        payload = PayloadFixture({"acceptance.json": {
            "status": "passed-vj-only-worker-equivalence", "inputStability": "verified", "validatedCases": 18,
            "lanes": {lane: {"validatedCases": 6, "nodeComparisons": "not run"}
                      for lane in ("source", "program", "aot")},
        }})
        owner = unittest.mock.Mock()
        owner.cohort.return_value = payload
        with self.assertRaises((KeyError, ValueError)):
            prerequisite.check_worker(owner)

    def test_duplicated_computation_scenarios_are_rejected(self) -> None:
        rows = [{"status": "passed-scoped", "lane": lane, "scenario": "cancel"}
                for lane in ("source", "program", "aot") for _ in range(3)]
        payload = PayloadFixture({"acceptance.json": {
            "status": "passed-scoped", "nodeComparisons": "not run", "observations": rows,
        }, "identities.json": {}, "artifacts.json": {}})
        owner = unittest.mock.Mock()
        owner.cohort.return_value = payload
        with self.assertRaisesRegex(ValueError, "scenario matrix"):
            prerequisite.check_cancellation(owner)

    def test_incomplete_jit_matrix_requires_authenticated_supplement(self) -> None:
        rows = [{"status": "passed-scoped", "lane": lane, "scenario": scenario,
                 "program": "/fixture", "programSha256": "a" * 64}
                for lane in ("source", "program", "aot")
                for scenario in ("cancel", "drainAbort", "drainComplete")]
        values = {"acceptance.json": {"status": "incomplete-jit-coverage",
                  "nodeComparisons": "not run", "observations": rows},
                  "identities.json": {"/fixture": "a" * 64}, "artifacts.json": {"/fixture": "a" * 64}}
        for row in rows:
            values[f"{row['lane']}/{row['scenario']}/observation.json"] = row
        payload = PayloadFixture(values)
        payload.root = Path("/evidence")
        owner = unittest.mock.Mock()
        owner.cohort.side_effect = lambda name: payload if name == "computation" else (_ for _ in ()).throw(ValueError("supplement missing"))
        with patch("correctness_evidence.verify_input_reference"), \
             patch("check_vj_http_computation_cancellation.verify_observation", return_value={}):
            with self.assertRaisesRegex(ValueError, "supplement missing"):
                prerequisite.check_cancellation(owner)


if __name__ == "__main__":
    unittest.main()
