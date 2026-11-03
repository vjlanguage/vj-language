"""Authenticate locally acquired correctness evidence for one current producer."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tempfile
from typing import Any

from check_vj_service_correctness import program_inputs, json_equal

ROOT = Path(__file__).resolve().parents[3]
ACQUISITION_OWNERS = frozenset(str(ROOT / name) for name in (
    'scripts/checks/product/check_vj_service_correctness.py',
    'scripts/lib/maintenance/with_vj_build_lock.py', 'tests/unit/test_service_correctness_oracle.py'))
sys.path.insert(0, str(ROOT / "scripts/build/release"))
from cpp_release_inputs import build_identity
from cpp_release_content import content_contract, inspect_content


def require(condition: bool, message: str) -> None:
    """Reject incomplete evidence without accepting a partial report."""
    if not condition:
        raise ValueError(message)


def digest(path: Path) -> str:
    """Hash file bytes without retaining entire executables in memory."""
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def _object(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON field: " + key)
        result[key] = value
    return result


def decode(data: bytes) -> Any:
    """Decode evidence JSON with duplicate fields rejected."""
    def invalid_constant(value: str) -> None:
        raise ValueError("nonfinite JSON constant: " + value)
    return json.loads(data, object_pairs_hook=_object, parse_constant=invalid_constant)


def _hash(value: Any) -> bool:
    return isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def _retirement(value: dict[str, Any], name: str) -> None:
    require(type(value.get("exit")) is int and type(value.get("expectedExit")) is int and
            value["exit"] == value["expectedExit"] and value.get("forced") is False and
            value.get("childReaped") is True and value.get("processGroupExited") is True and
            value.get("interrupted") is None and value.get("retirementError") is None,
            "failed or unverified process retirement: " + name)


def is_acquisition_tool(path: Path) -> bool:
    """Acquisition code may be historical; application and package data may not."""
    return (path.is_relative_to(ROOT / "scripts") and path.suffix in {".py", ".sh"} or
            path.is_relative_to(ROOT / "tests/unit") and path.suffix == ".py")


def program_inventory(values: dict[str, str]) -> dict[str, str]:
    """Project the three historical mixed-in acquisition owners out explicitly."""
    return {name: expected for name, expected in values.items() if name not in ACQUISITION_OWNERS}


def verify_capsule_reference(reference: dict[str, Any], sources: dict[str, str],
                             owner: EvidenceSet | None = None, *,
                             decoder_library: Path | None = None) -> dict[str, Any]:
    """Verify the complete current byte graph and keep dependencies live."""
    import input_capsule as capsule
    raw = capsule.read_reference(reference, capsule.MAX_JSON)
    descriptor = capsule.decode(raw)
    dependencies = [reference, descriptor['base']['archive'], descriptor['base']['inventory']]
    dependencies.extend(row['payload'] for row in descriptor['overlays'].values())
    generations = {}
    for item in dependencies:
        require(isinstance(item, dict) and set(item) == {'path', 'sha256', 'bytes'},
                'invalid capsule dependency reference')
        path = Path(item['path'])
        capsule.regular(path)
        generations[path] = capsule.generation(path.stat())
        if owner is not None:
            owner.track(path, item['sha256'])
            owner.track_link(path, None)
    library = decoder_library if decoder_library is not None else getattr(owner, 'archive_decoder_library', None)
    if library is not None:
        library = library.resolve(strict=True)
        capsule.regular(library)
        generations[library] = capsule.generation(library.stat())
        library_sha = digest(library)
        if owner is not None:
            owner.track(library, library_sha)
            owner.track_link(library, None)
    result = capsule.verify(Path(reference['path']), sources, str(library) if library is not None else None)
    require(library is None or digest(library) == library_sha, 'archive decoder library changed')
    require(capsule.read_reference(reference, capsule.MAX_JSON) == raw and
            all(capsule.generation(path.stat()) == value for path, value in generations.items()),
            'capsule byte graph changed during archive verification')
    return result


def retain_capsule_archive(directory: Path, identities: dict[str, str], path: Path, *,
                           decoder_library: Path | None = None) -> dict[str, Any]:
    """Retain a current core reference and all acquisition-only source bytes."""
    import input_capsule as capsule
    require(not (directory / 'inputs.tar.gz').exists() and not (directory / 'input-archive.json').exists(),
            'archive ownership is already assigned')
    require(ACQUISITION_OWNERS <= identities.keys(), 'required acquisition owners are missing')
    raw = capsule.read_file(path, capsule.MAX_JSON)
    reference = {'path': str(path), 'sha256': hashlib.sha256(raw).hexdigest(), 'bytes': len(raw)}
    sources = program_inventory(identities)
    result = verify_capsule_reference(reference, sources, decoder_library=decoder_library)
    overlays = {}
    for name, expected in identities.items():
        if name in sources:
            continue
        source = Path(name)
        require(is_acquisition_tool(source) and source.suffix == '.py' and digest(source) == expected,
                'capsule acquisition source differs')
        data = capsule.read_file(source, 1048576)
        require(hashlib.sha256(data).hexdigest() == expected, 'acquisition source changed while reading')
        destination = directory / 'core-acquisition-inputs' / (expected + '-' + source.name)
        destination.parent.mkdir(parents=True, exist_ok=True)
        with destination.open('xb') as output:
            output.write(data)
        require(digest(destination) == expected, 'retained acquisition source differs')
        overlays[name] = {'path': str(destination.resolve()), 'sha256': expected}
    value = {'schema': 'vj.input-archive/v2', 'capsule': reference,
             'acquisitionOverlays': overlays, 'entries': len(identities),
             'coreEntries': len(sources), 'expandedCoreBytes': result['expandedBytes'],
             'byteVerification': 'passed'}
    verify_capsule_reference(reference, sources, decoder_library=decoder_library)
    (directory / 'input-archive.json').write_text(json.dumps(value, indent=2) + '\n')
    return value


def core_archive_reference(owner: EvidenceSet, core: Cohort) -> dict[str, str]:
    """Resolve one source-archive owner without changing producer admission."""
    metadata = core.read('input-archive.json') if 'input-archive.json' in core.files else None
    if metadata is not None and metadata.get('schema') == 'vj.input-archive/v2':
        require('inputs.tar.gz' not in core.files, 'ambiguous core archive ownership')
        require(set(metadata) == {'schema', 'capsule', 'acquisitionOverlays', 'entries',
                                 'coreEntries', 'expandedCoreBytes', 'byteVerification'},
                'invalid capsule archive record')
        identities = core.read('identities.json')
        require(ACQUISITION_OWNERS <= identities.keys(), 'required acquisition owners are missing')
        require(program_inventory(identities) == owner.sources, 'capsule core identity differs')
        result = verify_capsule_reference(metadata['capsule'], owner.sources, owner)
        expected = {name: sha for name, sha in identities.items() if name not in owner.sources}
        overlays = metadata['acquisitionOverlays']
        require(isinstance(overlays, dict) and set(overlays) == set(expected),
                'capsule acquisition overlay population differs')
        for name, row in overlays.items():
            require(isinstance(row, dict) and set(row) == {'path', 'sha256'}, 'invalid acquisition overlay')
            path = Path(row['path'])
            require(is_acquisition_tool(Path(name)) and path.is_absolute() and not path.is_symlink() and
                    path.resolve(strict=True).is_relative_to(core.root) and row['sha256'] == expected[name] and
                    core.files.get(path.relative_to(core.root).as_posix()) == expected[name] and
                    digest(path) == expected[name], 'capsule acquisition overlay bytes differ')
            owner.track(path, expected[name])
            owner.track_link(path, None)
        require(all(type(metadata[key]) is int for key in ['entries', 'coreEntries', 'expandedCoreBytes']) and
                metadata['entries'] == len(identities) and metadata['coreEntries'] == len(owner.sources) and
                metadata['expandedCoreBytes'] == result['expandedBytes'] and
                metadata['byteVerification'] == 'passed', 'capsule archive summary differs')
        return {'path': str(core.root / 'input-archive.json'), 'sha256': core.files['input-archive.json']}
    require(metadata is None or metadata.get('schema') == 'vj.input-archive.v1', 'unsupported input archive schema')
    require('inputs.tar.gz' in core.files, 'sealed core input archive is missing')
    return {'path': str(core.root / 'inputs.tar.gz'), 'sha256': core.files['inputs.tar.gz']}


def retain_input_reference(manifest: Path, binary: Path, output: Path,
                           inputs: dict[str, str], *, decoder_library: Path | None = None) -> dict[str, Any]:
    """Reuse sealed core bytes and retain only small current source overlays."""
    manifest = manifest.resolve(strict=True)
    target = decode(manifest.read_bytes())["producer"]["identity"]["buildConfiguration"]["targetTriple"]
    owner = EvidenceSet(manifest, binary, target, decoder_library=decoder_library)
    core = owner.cohort("service")
    archive_reference = core_archive_reference(owner, core)
    require(all(inputs.get(name) == expected for name, expected in owner.sources.items()),
            "acquisition core inputs differ from sealed source inventory")
    overlays = {}
    for name, expected in inputs.items():
        if name in owner.sources:
            continue
        path = Path(name)
        require(path.is_file() and path.suffix in {".py", ".vj", ".mjs", ".json", ".md"} and
                path.stat().st_size <= 1048576 and digest(path) == expected,
                "input overlay must be bounded authenticated source")
        destination = output / "input-overlay" / (expected + "-" + path.name)
        destination.parent.mkdir(parents=True, exist_ok=True)
        with destination.open("xb") as stream:
            stream.write(path.read_bytes())
        require(digest(destination) == expected, "input overlay copy differs")
        owner.track(path, expected)
        overlays[name] = {"path": str(destination.resolve()), "sha256": expected}
    owner.verify_unchanged()
    reference = {"schema":"vj.reused-core-inputs/v1", "sourceManifest":{
                    "path":str(manifest), "sha256":owner.manifest_sha256},
                 "coreBinding":owner.manifest["cohorts"]["service"],
                 "sourceInventory":owner.manifest["sourceInventory"],
                 "archive":archive_reference,
                 "overlays":overlays, "producerCopied":False}
    (output / "source-input-reference.json").write_text(json.dumps(reference, indent=2) + "\n")
    return reference


def verify_input_reference(evidence: EvidenceSet, payload: Cohort, inputs: dict[str, str]) -> None:
    """Bind a reused archive and its source overlays to the current core owner."""
    reference = payload.read("source-input-reference.json")
    if reference.get("schema") == "vj.vj-only-inputs/v1":
        # VJ-only prerequisite acquisitions intentionally retain the exact
        # source inventory inline; they have no cross-runtime archive to reuse.
        def normalize(values: dict[str, str]) -> dict[str, str]:
            return {(str(ROOT / name) if not Path(name).is_absolute() else name): expected
                    for name, expected in values.items()}
        expected_sources = normalize(evidence.sources)
        reference_sources = normalize(reference.get("sourceInventory", {}))
        acquired_sources = normalize(inputs)
        require(reference.get("producerSha256") == evidence.producer_sha256 and
                all(reference_sources.get(name) == expected for name, expected in expected_sources.items()) and
                all(acquired_sources.get(name) == expected for name, expected in expected_sources.items()),
                "VJ-only source inventory differs from the current producer")
        return
    archived_inputs = evidence.reference(reference["sourceInventory"])
    require(reference.get("schema") == "vj.reused-core-inputs/v1" and reference.get("producerCopied") is False and
            program_inventory(archived_inputs) == evidence.sources,
            "acquisition source archive reference differs")
    prior = evidence.reference(reference["sourceManifest"])
    require(prior.get("producer") == evidence.manifest["producer"] and
            prior.get("sourceInventory") == reference["sourceInventory"] and
            program_inventory(evidence.reference(prior["sourceInventory"])) == evidence.sources and
            prior.get("cohorts", {}).get("service") == reference["coreBinding"],
            "source archive belongs to a different core")
    core = evidence.cohort("service")
    historical = evidence.reference(reference["coreBinding"])
    require(historical.get("producerSha256") == evidence.producer_sha256 and
            historical.get("targetTriple") == evidence.target and historical.get("evidenceRoot") == str(core.root) and
            historical.get("files") == core.files, "referenced core raw payload differs")
    require(reference.get("archive") == core_archive_reference(evidence, core) and
            all(inputs.get(name) == expected for name, expected in evidence.sources.items()),
            "acquisition source archive or core inputs differ")
    overlays = reference.get("overlays", {})
    require(set(overlays) == {name for name, expected in inputs.items() if archived_inputs.get(name) != expected},
            "source overlay population differs")
    for name, row in overlays.items():
        path = Path(row["path"])
        require(path.is_absolute() and path.resolve(strict=True).is_relative_to(payload.root) and
                row.get("sha256") == inputs[name] and
                payload.files.get(path.relative_to(payload.root).as_posix()) == inputs[name],
                "retained source overlay differs")


class Cohort:
    """One fully hashed payload; semantic checks must read through this owner."""

    def __init__(self, owner: EvidenceSet, binding: dict[str, Any]) -> None:
        self.owner = owner
        self.root = Path(binding["evidenceRoot"])
        require(self.root.is_absolute() and self.root.resolve(strict=True) == self.root and
                self.root.is_dir(), "noncanonical evidence payload root")
        self.files = binding.get("files")
        require(isinstance(self.files, dict) and bool(self.files), "empty evidence payload")
        for name, expected in self.files.items():
            relative = PurePosixPath(name)
            require(not relative.is_absolute() and relative.as_posix() == name and
                    bool(relative.parts) and all(part not in (".", "..") for part in relative.parts),
                    "invalid evidence payload path")
            path = self.root / name
            require(not path.is_symlink() and path.resolve(strict=True).is_relative_to(self.root) and
                    path.is_file(), "escaped or non-file evidence payload")
            owner.track(path, expected)
            require(digest(path) == expected, "evidence payload bytes changed: " + name)
        actual = set()
        for path in self.root.rglob("*"):
            require(not path.is_symlink(), "symbolic link in evidence payload")
            if path.is_file():
                actual.add(path.relative_to(self.root).as_posix())
        require(actual == set(self.files), "evidence payload member set changed")
        owner.payloads.append((self.root, set(self.files)))
        snapshots = binding.get("acquisitionInputSnapshots")
        require(isinstance(snapshots, dict), "acquisition tool snapshots are required")
        tool_inputs = set()
        for name in ("identities.json", "identities-final.json", "inputs.json", "generated-inputs.json",
                     "artifacts.json", "artifact-identities.json"):
            if name in self.files:
                inputs = self.read(name)
                require(isinstance(inputs, dict) and bool(inputs), "empty acquired input inventory")
                for source, expected in inputs.items():
                    path = Path(source)
                    require(path.is_absolute(), "acquired input path is not absolute")
                    if is_acquisition_tool(path):
                        link = None
                        if isinstance(expected, dict):
                            require(set(expected) == {"sha256", "symlinkTarget"}, "invalid acquired tool link identity")
                            link, expected = expected["symlinkTarget"], expected["sha256"]
                        snapshot = snapshots.get(source)
                        require(isinstance(snapshot, dict) and set(snapshot) == {"snapshot", "symlinkTarget"} and
                                snapshot["symlinkTarget"] == link and snapshot["snapshot"].get("sha256") == expected,
                                "historical acquisition tool snapshot differs")
                        retained = Path(snapshot["snapshot"]["path"])
                        require(retained.is_absolute() and not retained.is_symlink() and
                                retained.resolve(strict=True) == retained and digest(retained) == expected,
                                "historical acquisition tool bytes changed")
                        owner.track(retained, expected)
                        tool_inputs.add(source)
                        continue
                    if isinstance(expected, dict):
                        require(set(expected) == {"sha256", "symlinkTarget"} and
                                expected["symlinkTarget"] == (os.readlink(path) if path.is_symlink() else None),
                                "acquired input link identity differs")
                        owner.track_link(path, expected["symlinkTarget"])
                        expected = expected["sha256"]
                    owner.track(path, expected)
                    require(digest(path) == expected, "acquired checker or input bytes changed")
        require(set(binding["acquisitionInputSnapshots"]) == tool_inputs,
                "acquisition tool snapshot population differs")
        exits = [name for name in self.files if PurePosixPath(name).name == "exit.json"]
        require(bool(exits) or isinstance(binding.get("retirement"), dict),
                "evidence has no process retirement proof")
        for name in exits:
            _retirement(self.read(name), name)
        if "retirement" in binding:
            _retirement(binding["retirement"], "acquisition")

    def read(self, name: str) -> Any:
        """Read only a declared, byte-authenticated JSON payload member."""
        require(name in self.files, "required evidence payload is missing: " + name)
        return self.owner.read_pinned(self.root / name, self.files[name])

    def bytes(self, name: str) -> bytes:
        """Read a declared trace or other non-JSON payload without execution."""
        require(name in self.files, "required evidence payload is missing: " + name)
        data = (self.root / name).read_bytes()
        require(hashlib.sha256(data).hexdigest() == self.files[name], "evidence payload bytes changed")
        return data


class EvidenceSet:
    """Bind gates to exact current runtime inputs, target and payload bytes."""

    def __init__(self, manifest: Path, binary: Path, target: str, *, decoder_library: Path | None = None) -> None:
        self.archive_decoder_library = decoder_library
        self.dependencies: dict[Path, str] = {}
        self.payloads: list[tuple[Path, set[str]]] = []
        self.links: dict[Path, str | None] = {}
        self.input_trees: list[tuple[Path, set[str]]] = []
        self.resolved_links: dict[Path, Path] = {}
        self.verifier_inputs = {str(path): digest(path) for directory in
                                (ROOT / "scripts/checks/product", ROOT / "scripts/build/release")
                                for path in directory.glob("*.py")}
        for name, expected in self.verifier_inputs.items():
            self.track(Path(name), expected)
        self.manifest_path = manifest.resolve(strict=True)
        self.manifest_sha256 = digest(self.manifest_path)
        self.manifest = self.read_pinned(self.manifest_path, self.manifest_sha256)
        require(isinstance(self.manifest, dict) and
                self.manifest.get("schema") == "vj.correctness-evidence-set/v3",
                "current correctness evidence manifest is required")
        self.binary = binary.resolve(strict=True)
        producer = self.manifest["producer"]
        require(producer.get("binary") == str(self.binary), "producer binary path differs")
        self.producer_sha256 = producer.get("sha256")
        require(_hash(self.producer_sha256) and digest(self.binary) == self.producer_sha256,
                "current producer bytes differ")
        self.track(self.binary, self.producer_sha256)
        self.identity = build_identity(producer["identity"])
        require(self.identity["buildConfiguration"]["targetTriple"] == target,
                "requested target differs from producer identity")
        self.target = target
        receipt = self.reference(producer["buildReceipt"])
        prefix = self.binary.parent.parent
        require(producer["buildReceipt"]["path"] == str(prefix / "CPP-BUILD.json") and
                receipt.get("schema") == "vj-cpp-build-input/v1" and
                receipt.get("scope") == "runtime-inputs" and
                receipt.get("contentRoot") == str(prefix) and receipt.get("identity") == self.identity,
                "build receipt identity differs from current producer")
        actual = subprocess.run([str(self.binary), "build-info"], check=True,
                                stdout=subprocess.PIPE, timeout=15)
        require(decode(actual.stdout) == self.identity, "actual producer build identity differs")
        contract = content_contract(self.identity["executionSolution"],
                                    self.identity["buildConfiguration"]["target"], receipt["sourceLayout"])
        installed = inspect_content(prefix, contract)["files"]
        require(installed == receipt.get("files"), "installed producer content differs from receipt")
        for row in installed:
            self.track(prefix / row["source"], row["sha256"])
        for name in ("stdlib.vjp", "stdlib.vjsi"):
            require((prefix / "stdlib" / name).is_file(), "checked standard package is missing")
        self.sources = self.reference(self.manifest["sourceInventory"])
        require(isinstance(self.sources, dict) and bool(self.sources) and
                self.sources == program_inputs(self.binary), "current source inventory differs")
        for name, expected in self.sources.items():
            path = Path(name)
            require(path.is_absolute(), "source inventory path is not absolute")
            self.track(path, expected)
        require(isinstance(self.manifest.get("cohorts"), dict) and bool(self.manifest["cohorts"]),
                "no correctness evidence cohorts")

    def track(self, path: Path, expected: str) -> None:
        """Retain dependencies for the final publication-time drift check."""
        require(_hash(expected), "invalid evidence SHA256")
        require(path not in self.dependencies or self.dependencies[path] == expected,
                "conflicting evidence identities")
        self.dependencies[path] = expected

    def track_link(self, path: Path, target: str | None, *, resolved: Path | None = None) -> None:
        """Retain filesystem identity even when two targets have equal bytes."""
        require(target is None or isinstance(target, str), "invalid input link identity")
        require(path not in self.links or self.links[path] == target, "conflicting input link identity")
        self.links[path] = target
        if target is not None:
            endpoint = path.resolve(strict=True) if resolved is None else resolved
            require(path.is_symlink() and os.readlink(path) == target
                    and endpoint.is_absolute() and endpoint.resolve(strict=True) == endpoint
                    and path.resolve(strict=True) == endpoint, 'resolved link identity differs')
            require(path not in self.resolved_links or self.resolved_links[path] == endpoint,
                    'conflicting resolved link identity')
            self.resolved_links[path] = endpoint
        else:
            require(resolved is None, 'regular input cannot declare a link endpoint')

    def track_input_tree(self, root: Path, entries: set[str]) -> None:
        """Keep SDK membership stable while explicitly owned links remain valid."""
        require(root.is_absolute() and not root.is_symlink() and root.resolve(strict=True) == root
                and root.is_dir(), 'input tree root is noncanonical')
        for name in entries:
            relative = PurePosixPath(name)
            require(not relative.is_absolute() and relative.as_posix() == name and
                    all(part not in {'.', '..'} for part in relative.parts), 'input tree path escapes root')
            path = root / name
            require(path in self.links and
                    (path.is_symlink() or path in self.dependencies), 'input tree member is not explicitly tracked')
        self.input_trees.append((root, set(entries)))

    def read_pinned(self, path: Path, expected: str) -> Any:
        """Parse exactly the bytes whose digest was authenticated."""
        self.track(path, expected)
        data = path.read_bytes()
        require(hashlib.sha256(data).hexdigest() == expected, "pinned evidence bytes changed: " + str(path))
        return decode(data)

    def reference(self, ref: dict[str, str]) -> Any:
        """Resolve an explicit reference without archive or cache discovery."""
        require(isinstance(ref, dict) and set(ref) == {"path", "sha256"}, "invalid evidence reference")
        path = Path(ref["path"])
        require(path.is_absolute() and path.resolve(strict=True) == path, "noncanonical evidence reference")
        return self.read_pinned(path, ref["sha256"])

    def cohort(self, name: str) -> Cohort:
        """Authenticate one required acquisition before consuming its results."""
        require(name in self.manifest["cohorts"], "required correctness cohort is missing: " + name)
        value = self.reference(self.manifest["cohorts"][name])
        require(value.get("schema") == "vj.correctness-acquisition/v3" and
                value.get("producerSha256") == self.producer_sha256 and
                value.get("targetTriple") == self.target, "cohort producer or target differs")
        require(value.get("sourceInventory") == self.manifest["sourceInventory"],
                "cohort source inventory identity differs")
        require(type(value.get("exitCode")) is int and value["exitCode"] == 0 and
                isinstance(value.get("command"), list) and bool(value["command"]) and
                all(isinstance(item, str) for item in value["command"]) and
                value.get("mode") in {"acquired", "reused-immutable"}, "acquisition is incomplete")
        require(self.reference(value["inputsBefore"]) == self.sources and
                self.reference(value["inputsAfter"]) == self.sources, "acquisition input drift")
        if value["mode"] == "reused-immutable":
            original = self.reference(value["originalReceipt"])
            require(original.get("schema") in {"vj.correctness-acquisition/v2", "vj.correctness-acquisition/v3"} and
                    original.get("mode") == "acquired" and type(original.get("exitCode")) is int and
                    original["exitCode"] == 0 and original.get("command") == value["command"] and
                    ("retirement" in original) == ("retirement" in value) and
                    json_equal(original.get("retirement"), value.get("retirement")) and
                    original.get("producerSha256") == self.producer_sha256 and original.get("targetTriple") == self.target and
                    original.get("evidenceRoot") == value["evidenceRoot"] and original.get("files") == value["files"] and
                    program_inventory(self.reference(original["sourceInventory"])) == self.sources and
                    program_inventory(self.reference(original["inputsBefore"])) == self.sources and
                    program_inventory(self.reference(original["inputsAfter"])) == self.sources,
                    "reused acquisition receipt differs")
            if "retirement" in original:
                require(isinstance(original["retirement"], dict), "original retirement proof is missing")
                _retirement(original["retirement"], "original acquisition")
        return Cohort(self, value)

    def verify_unchanged(self) -> None:
        """Reject source, installed or evidence drift before writing a gate."""
        require(program_inputs(self.binary) == self.sources, "current source inventory changed")
        for path, expected in self.dependencies.items():
            require(digest(path) == expected, "correctness dependency changed: " + str(path))
        for path, expected in self.links.items():
            require((os.readlink(path) if path.is_symlink() else None) == expected,
                    "correctness input link identity changed")
        for path, endpoint in self.resolved_links.items():
            require(path.resolve(strict=True) == endpoint, 'resolved link identity changed before publication')
        for root, expected in self.payloads:
            paths = list(root.rglob("*"))
            require(not any(path.is_symlink() for path in paths) and
                    {path.relative_to(root).as_posix() for path in paths if path.is_file()} == expected,
                    "evidence payload member set changed before publication")

        for root, expected in self.input_trees:
            paths = list(root.rglob('*'))
            require(not root.is_symlink() and root.resolve(strict=True) == root and root.is_dir()
                    and all(p.is_dir() or p.is_file() or p.is_symlink() for p in paths)
                    and {p.relative_to(root).as_posix() for p in paths if p.is_file() or p.is_symlink()} == expected,
                    'input tree member set changed before publication')

    def include(self, other: EvidenceSet) -> None:
        """Keep nested prerequisite dependencies live through final publication."""
        require(self.producer_sha256 == other.producer_sha256 and self.target == other.target and
                self.identity == other.identity and self.sources == other.sources,
                "nested correctness evidence belongs to a different producer or inputs")
        for path, expected in other.dependencies.items():
            self.track(path, expected)
        for path, target in other.links.items():
            self.track_link(path, target, resolved=other.resolved_links.get(path))
        self.payloads.extend(other.payloads)
        self.input_trees.extend(other.input_trees)

    def publish(self, output: Path, report: dict[str, Any]) -> None:
        """Atomically publish only after all semantic and byte checks passed."""
        self.verify_unchanged()
        report.update(schema="vj-current-correctness-gate/v3", producerSha256=self.producer_sha256,
                      targetTriple=self.target, buildIdentity=self.identity,
                      evidenceManifest=str(self.manifest_path), evidenceManifestSha256=self.manifest_sha256,
                      verifierInputs=self.verifier_inputs)
        require(not output.exists(), "correctness output already exists")
        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(mode="w", dir=output.parent, delete=False) as stream:
            temporary = Path(stream.name)
            json.dump(report, stream, indent=2)
            stream.write("\n")
        try:
            os.link(temporary, output)
        finally:
            temporary.unlink()
