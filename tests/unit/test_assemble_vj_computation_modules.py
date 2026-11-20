"""Independent computation modules retain their lifecycle and tier boundaries."""
from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
import qualify_vj_computation_module as qualifier
import assemble_vj_computation_modules as assembler
import acquire_correctness_receipt as owner
import check_vj_complete_correctness_gate as complete_gate
import check_vj_http_computation_cancellation as computation_checker
from correctness_evidence import verify_input_reference


def write_json(path: Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value))


class ComputationFixture(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.binary = self.root / "bin/vj"
        self.binary.parent.mkdir()
        self.binary.write_bytes(b"producer")
        self.fixture = self.root / "tests/integration/http/computeCancellation.vj"
        self.fixture.parent.mkdir(parents=True)
        self.fixture.write_text("fixture")
        self.fixture_patch = patch.object(qualifier, "FIXTURE", self.fixture)
        self.fixture_patch.start()
        self.addCleanup(self.fixture_patch.stop)
        self.replay_patch = patch.object(qualifier, "verify_observation", side_effect=self.replay)
        self.replay_patch.start()
        self.addCleanup(self.replay_patch.stop)
        self.inputs_patch = patch.object(owner, "observed_inputs", side_effect=self.acquired_inputs)
        self.inputs_patch.start()
        self.addCleanup(self.inputs_patch.stop)

    def replay(self, directory: Path, record: dict) -> dict:
        command = json.loads((directory / "command.json").read_text())
        self.assertEqual(command["environment"]["VJ_COMPONENT_COST_PROFILE_FILE"], str(directory / "cost.json"))
        return {key: record[key] for key in (
            "validatedResponses", "computation", "tierExecutionRequestAttribution"
        )}

    def acquired_inputs(self, binary: Path, command: list[str]) -> tuple[dict, dict]:
        sources = {str(self.binary): qualifier.digest(self.binary),
                   str(self.fixture): qualifier.digest(self.fixture)}
        return sources, {**sources, str(assembler.QUALIFIER): qualifier.digest(assembler.QUALIFIER)}

    def create_module(self, module_id: str, payload: Path, *, partial: bool = False) -> dict:
        lane, scenario = qualifier.MODULES[module_id]
        payload.mkdir(parents=True)
        identities = {str(self.binary): qualifier.digest(self.binary),
                      str(self.fixture): qualifier.digest(self.fixture)}
        artifacts = {}
        program = self.fixture
        if lane != "source":
            program = payload / (lane + ".vjp")
            program.write_bytes((lane + "-program").encode())
            artifacts[str(program)] = qualifier.digest(program)
        record = {
            "status": "passed-scoped", "lane": lane, "scenario": scenario,
            "program": str(program), "programSha256": qualifier.digest(program),
            "tierExecutionRequestAttribution": "isolated-single-work-activation",
            "validatedResponses": 5,
            "computation": {"rootedTierInstructions": [0, 0 if partial else 20, 0],
                            "borrowedTierInstructions": [0, 0, 0], "nativeTraceInstructions": 0},
        }
        acceptance = {
            "status": "incomplete-promoted-tier-cancellation" if partial else "passed-vj-module",
            "moduleId": module_id, "moduleScope": "one-lane-one-scenario", "mode": "vj-only-module",
            "nodeComparisons": "not run", "producerSha256": qualifier.digest(self.binary),
            "tierExecutionRequestAttribution": "isolated-single-work-activation",
            "observations": [record], "artifacts": artifacts, "validatedResponses": 5,
        }
        write_json(payload / "acceptance.json", acceptance)
        write_json(payload / "identities.json", identities)
        write_json(payload / "artifacts.json", artifacts)
        write_json(payload / "source-input-reference.json", {
            "schema": "vj.vj-only-inputs/v1", "producerSha256": qualifier.digest(self.binary),
            "producerCopied": False, "nodeComparisons": "not run", "sourceInventory": identities,
        })
        write_json(payload / lane / scenario / "observation.json", record)
        process = payload / lane / scenario / "process"
        write_json(process / "command.json", {
            "command": [str(self.binary), "run", "--env-file", str(payload / "runtime.env"), str(program)],
            "environment": {"VJ_COMPONENT_COST_PROFILE_FILE": str(process / "cost.json")},
        })
        write_json(process / "cost.json", {"processId": 123})
        return acceptance

    def create_qualified_module(self, module_id: str, *, partial: bool = False) -> Path:
        payload = self.root / module_id / "payload"
        acceptance = self.create_module(module_id, payload, partial=partial)
        record = acceptance["observations"][0]
        actual_exit = 1 if partial else 0
        write_json(payload / "qualifier-result.json", {
            "schema": "vj.computation-lifecycle-module-qualification/v1",
            "status": "passed-lifecycle-module", "moduleId": module_id,
            "producerSha256": qualifier.digest(self.binary), "actualCheckerExit": actual_exit,
            "originalStatus": acceptance["status"], "validatedResponses": record["validatedResponses"],
            "jitObserved": qualifier.tier_observed(record, 1),
            "promotedObserved": qualifier.promoted_observed(record),
        })
        write_json(payload / "checker-acquisition/command.json", {
            "command": [sys.executable, str(qualifier.CHECKER), str(self.binary), "--vj-only",
                        "--module", module_id, "--evidence", str(payload)],
        })
        retirement = {
            "exit": actual_exit, "expectedExit": actual_exit, "forced": False,
            "childReaped": True, "processGroupExited": True,
            "interrupted": None, "retirementError": None,
        }
        write_json(payload / "checker-acquisition/exit.json", retirement)
        receipt_root = self.root / module_id / "owner"
        command = [sys.executable, str(assembler.QUALIFIER), "--binary", str(self.binary),
                   "--module", module_id, "--evidence", str(payload)]
        sources, inputs = self.acquired_inputs(self.binary, command)
        for name, value in (("inputs-before.json", inputs), ("inputs-after.json", inputs),
                            ("source-before.json", sources), ("source-after.json", sources),
                            ("process/command.json", {"command": command}),
                            ("process/exit.json", {**retirement, "exit": 0, "expectedExit": 0}),
                            ("payload-inventory.json", owner.payload_inventory(payload))):
            write_json(receipt_root / name, value)
        fields = {"inputsBefore": "inputs-before.json", "inputsAfter": "inputs-after.json",
                  "sourceBefore": "source-before.json", "sourceAfter": "source-after.json",
                  "command": "process/command.json", "retirement": "process/exit.json",
                  "payloadInventory": "payload-inventory.json"}
        receipt = {"schema": "vj.acquisition-owner-receipt/v1", "status": "passed",
                   "producerSha256": qualifier.digest(self.binary), "payloadRoot": str(payload)}
        receipt.update({key: owner.reference(receipt_root / name) for key, name in fields.items()})
        path = receipt_root / "receipt.json"
        write_json(path, receipt)
        return path

    def refresh_payload_inventory(self, receipt_path: Path) -> None:
        receipt = json.loads(receipt_path.read_text())
        inventory = receipt_path.parent / "payload-inventory.json"
        write_json(inventory, owner.payload_inventory(Path(receipt["payloadRoot"])))
        receipt["payloadInventory"] = owner.reference(inventory)
        write_json(receipt_path, receipt)

    def create_matrix(self, *, partial: set[str] | None = None) -> dict[str, Path]:
        partial = partial or set()
        return {module_id: self.create_qualified_module(module_id, partial=module_id in partial)
                for module_id in qualifier.MODULES}

    def aggregate_evidence(self, output: Path) -> SimpleNamespace:
        def read(name):
            return json.loads((output / name).read_text())
        cohort = SimpleNamespace(root=output, read=read, files=owner.payload_inventory(output))
        sources, _ = self.acquired_inputs(self.binary, [])
        def get_cohort(role):
            self.assertEqual(role, "computation")
            return cohort
        dependencies = {}
        def track(path, expected):
            self.assertEqual(qualifier.digest(path), expected)
            dependencies[path] = expected
        def reference(ref):
            path = Path(ref["path"])
            track(path, ref["sha256"])
            return json.loads(path.read_text())
        return SimpleNamespace(sources=sources, producer_sha256=qualifier.digest(self.binary),
                               binary=self.binary, cohort=get_cohort, track=track,
                               reference=reference, payloads=[], dependencies=dependencies)


class QualifierTests(ComputationFixture):
    def test_complete_module_retains_original_acceptance_and_exit(self) -> None:
        payload = self.root / "source-cancel"
        def run(binary, module_id, evidence, artifact_root, timeout):
            self.create_module(module_id, evidence)
            return 0
        with patch.object(qualifier, "run_checker", side_effect=run):
            result = qualifier.qualify(self.binary, "source-cancel", payload)
        self.assertEqual(result["status"], "passed-lifecycle-module")
        self.assertEqual(result["actualCheckerExit"], 0)
        self.assertEqual(json.loads((payload / "acceptance.json").read_text())["status"], "passed-vj-module")

    def test_partial_promotion_preserves_nonzero_checker_exit(self) -> None:
        payload = self.root / "source-cancel"
        def run(binary, module_id, evidence, artifact_root, timeout):
            self.create_module(module_id, evidence, partial=True)
            return 1
        with patch.object(qualifier, "run_checker", side_effect=run):
            result = qualifier.qualify(self.binary, "source-cancel", payload)
        self.assertEqual(result["status"], "passed-lifecycle-module")
        self.assertEqual(result["actualCheckerExit"], 1)
        self.assertEqual(result["originalStatus"], "incomplete-promoted-tier-cancellation")
        self.assertFalse(result["promotedObserved"])

    def test_request_attribution_failure_cannot_qualify(self) -> None:
        payload = self.root / "source-cancel"
        acceptance = self.create_module("source-cancel", payload, partial=True)
        acceptance["status"] = "incomplete-request-tier-attribution"
        write_json(payload / "acceptance.json", acceptance)
        with self.assertRaisesRegex(ValueError, "status or checker exit"):
            qualifier.validate_module_payload(self.binary, "source-cancel", payload, 1)

    def test_partial_status_cannot_hide_a_lifecycle_failure(self) -> None:
        payload = self.root / "source-cancel"
        acceptance = self.create_module("source-cancel", payload, partial=True)
        acceptance["observations"][0]["status"] = "failed"
        write_json(payload / "acceptance.json", acceptance)
        with self.assertRaisesRegex(ValueError, "lifecycle observation"):
            qualifier.validate_module_payload(self.binary, "source-cancel", payload, 1)

    def test_partial_status_is_specific_to_cancellation(self) -> None:
        payload = self.root / "source-drainAbort"
        self.create_module("source-drainAbort", payload, partial=True)
        with self.assertRaisesRegex(ValueError, "status or checker exit"):
            qualifier.validate_module_payload(self.binary, "source-drainAbort", payload, 1)

    def test_changed_program_and_wrong_case_are_rejected(self) -> None:
        payload = self.root / "program-cancel"
        acceptance = self.create_module("program-cancel", payload)
        program = Path(acceptance["observations"][0]["program"])
        program.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "input or artifact changed"):
            qualifier.validate_module_payload(self.binary, "program-cancel", payload, 0)
        with self.assertRaisesRegex(ValueError, "identity or request attribution"):
            qualifier.validate_module_payload(self.binary, "aot-cancel", payload, 0)

    def test_checker_exit_must_match_original_status(self) -> None:
        payload = self.root / "source-cancel"
        self.create_module("source-cancel", payload)
        with self.assertRaisesRegex(ValueError, "status or checker exit"):
            qualifier.validate_module_payload(self.binary, "source-cancel", payload, 1)

    def test_historical_acquisition_tool_requires_its_pinned_source_bytes(self) -> None:
        payload = self.root / "source-cancel"
        self.create_module("source-cancel", payload)
        tool = self.root / "checker.py"
        tool.write_text("old checker")
        retained = self.root / "retained-checker.py"
        retained.write_bytes(tool.read_bytes())
        acquired_sha = qualifier.digest(tool)
        identities = json.loads((payload / "identities.json").read_text())
        identities[str(tool)] = acquired_sha
        write_json(payload / "identities.json", identities)
        reference = json.loads((payload / "source-input-reference.json").read_text())
        reference["sourceInventory"] = identities
        write_json(payload / "source-input-reference.json", reference)
        tool.write_text("current checker")
        snapshots = {acquired_sha: {"path": str(retained), "sha256": acquired_sha}}
        with patch.object(qualifier, "is_acquisition_tool", side_effect=lambda path: path == tool):
            with self.assertRaisesRegex(ValueError, "input or artifact changed"):
                qualifier.validate_module_payload(self.binary, "source-cancel", payload, 0)
            qualifier.validate_module_payload(self.binary, "source-cancel", payload, 0,
                                              retained_tool_snapshots=snapshots)
            retained.write_text("changed snapshot")
            with self.assertRaisesRegex(ValueError, "retained computation acquisition tool"):
                qualifier.validate_module_payload(self.binary, "source-cancel", payload, 0,
                                                  retained_tool_snapshots=snapshots)

    def test_retained_tool_snapshot_never_substitutes_a_generated_artifact(self) -> None:
        payload = self.root / "program-cancel"
        acceptance = self.create_module("program-cancel", payload)
        artifact = Path(acceptance["observations"][0]["program"])
        acquired_sha = qualifier.digest(artifact)
        retained = self.root / "old-program.vjp"
        retained.write_bytes(artifact.read_bytes())
        artifact.write_bytes(b"changed program")
        with patch.object(qualifier, "is_acquisition_tool", return_value=True):
            with self.assertRaisesRegex(ValueError, "input or artifact changed"):
                qualifier.validate_module_payload(self.binary, "program-cancel", payload, 0,
                    retained_tool_snapshots={acquired_sha: {"path": str(retained), "sha256": acquired_sha}})


class AssemblyTests(ComputationFixture):
    def test_all_nine_modules_replay_through_the_existing_gate(self) -> None:
        modules = self.create_matrix()
        output = self.root / "assembly"
        result = assembler.assemble(self.binary, output, modules)
        self.assertEqual(result["status"], "passed-vj-only")
        self.assertEqual(result["validatedResponses"], 45)
        self.assertEqual(len(result["observations"]), 9)
        self.assertEqual(result["requiredWarmedJitLanes"], [])
        evidence = self.aggregate_evidence(output)
        verify_input_reference(evidence, evidence.cohort("computation"),
                               json.loads((output / "identities.json").read_text()))
        with patch.object(computation_checker, "verify_observation", side_effect=self.replay):
            self.assertEqual(complete_gate.check_cancellation(evidence),
                             {"observations": 9, "lanes": ["source", "program", "aot"]})
        for item in json.loads((output / "input-modules.json").read_text()):
            self.assertEqual(item["originalStatus"], "passed-vj-module")
            self.assertEqual(item["actualCheckerExit"], 0)
            lane, scenario = qualifier.MODULES[item["moduleId"]]
            copied = json.loads((output / lane / scenario / "process/command.json").read_text())
            original = json.loads((Path(item["payload"]) / lane / scenario / "process/command.json").read_text())
            self.assertEqual(copied, original)
        self.assertEqual(qualifier.digest(output / "program.vjp"),
                         next(row["programSha256"] for row in result["observations"]
                              if row["lane"] == "program"))

    def test_each_of_the_nine_modules_is_required(self) -> None:
        modules = {module_id: Path("/missing/receipt.json") for module_id in qualifier.MODULES}
        for module_id in modules:
            with self.subTest(module_id=module_id), self.assertRaisesRegex(ValueError, "all nine"):
                assembler.assemble(self.binary, self.root / "assembly",
                                   {key: value for key, value in modules.items() if key != module_id})
        self.assertFalse((self.root / "assembly").exists())

    def test_original_absolute_profile_paths_survive_copy_and_replay(self) -> None:
        modules = self.create_matrix()
        output = self.root / "assembly"
        result = assembler.assemble(self.binary, output, modules)
        row = result["observations"][0]
        copied = output / row["lane"] / row["scenario"] / "process"
        with self.assertRaises(AssertionError):
            self.replay(copied, row)
        evidence = self.aggregate_evidence(output)
        with patch.object(computation_checker, "verify_observation", side_effect=self.replay) as replay:
            complete_gate.check_cancellation(evidence)
        for call in replay.call_args_list:
            self.assertFalse(call.args[0].is_relative_to(output))
            self.assertIn(call.args[0] / "cost.json", evidence.dependencies)
        original_cost = replay.call_args_list[0].args[0] / "cost.json"
        original_cost.write_text("changed original profile")
        with self.assertRaisesRegex(ValueError, "original computation module bytes changed"):
            complete_gate.check_cancellation(self.aggregate_evidence(output))

    def test_complete_gate_rejects_a_different_copied_scenario(self) -> None:
        modules = self.create_matrix()
        output = self.root / "assembly"
        assembler.assemble(self.binary, output, modules)
        write_json(output / "source/cancel/process/cost.json", {"processId": 456})
        with self.assertRaisesRegex(ValueError, "retained computation scenario differs"):
            complete_gate.check_cancellation(self.aggregate_evidence(output))

    def test_complete_gate_rejects_an_owner_from_another_case(self) -> None:
        modules = self.create_matrix()
        output = self.root / "assembly"
        assembler.assemble(self.binary, output, modules)
        path = output / "input-modules.json"
        references = json.loads(path.read_text())
        wrong = dict(references[1])
        wrong["moduleId"] = references[0]["moduleId"]
        references[0] = wrong
        write_json(path, references)
        with self.assertRaisesRegex(ValueError, "module qualification differs"):
            complete_gate.check_cancellation(self.aggregate_evidence(output))

    def test_explicit_snapshot_index_is_retained_byte_for_byte(self) -> None:
        modules = self.create_matrix()
        retained = self.root / "retained-checker.py"
        retained.write_text("retained checker")
        sha = qualifier.digest(retained)
        index = self.root / "tool-snapshots.json"
        write_json(index, {sha: {"path": str(retained), "sha256": sha}})
        output = self.root / "assembly"
        assembler.assemble(self.binary, output, modules, acquisition_tool_snapshots=index)
        self.assertEqual(index.read_bytes(), (output / "acquisition-tool-snapshots.json").read_bytes())

    def test_missing_jit_requires_separate_warmed_modules_and_preserves_partial_status(self) -> None:
        modules = self.create_matrix(partial={"source-cancel", "program-cancel"})
        output = self.root / "assembly"
        result = assembler.assemble(self.binary, output, modules)
        self.assertEqual(result["status"], "incomplete-jit-coverage")
        self.assertEqual(result["requiredWarmedJitLanes"], ["program", "source"])
        self.assertFalse(result["fullReplacementGate"])
        references = {item["moduleId"]: item for item in
                      json.loads((output / "input-modules.json").read_text())}
        for module_id in ("source-cancel", "program-cancel"):
            self.assertEqual(references[module_id]["originalStatus"],
                             "incomplete-promoted-tier-cancellation")
            self.assertEqual(references[module_id]["actualCheckerExit"], 1)
            self.assertEqual(json.loads(Path(references[module_id]["acceptancePath"]).read_text())["status"],
                             "incomplete-promoted-tier-cancellation")
        with patch.object(computation_checker, "verify_observation", side_effect=self.replay), \
             patch.object(complete_gate, "__file__",
                          str(self.root / "scripts/checks/product/check_vj_complete_correctness_gate.py")):
            with self.assertRaisesRegex(AssertionError, "computation-warmed-jit-source"):
                complete_gate.check_cancellation(self.aggregate_evidence(output))

    def test_aot_cancellation_requires_its_own_promoted_witness(self) -> None:
        modules = self.create_matrix(partial={"aot-cancel"})
        with self.assertRaisesRegex(ValueError, "AOT cancellation"):
            assembler.assemble(self.binary, self.root / "assembly", modules)
        self.assertFalse((self.root / "assembly").exists())

    def test_optimized_cancellation_still_requires_a_warmed_jit_witness(self) -> None:
        modules = self.create_matrix()
        receipt = modules["source-cancel"]
        payload = Path(json.loads(receipt.read_text())["payloadRoot"])
        acceptance = json.loads((payload / "acceptance.json").read_text())
        record = acceptance["observations"][0]
        record["computation"]["rootedTierInstructions"] = [0, 0, 20]
        write_json(payload / "acceptance.json", acceptance)
        write_json(payload / "source/cancel/observation.json", record)
        qualification = json.loads((payload / "qualifier-result.json").read_text())
        qualification["jitObserved"] = False
        write_json(payload / "qualifier-result.json", qualification)
        self.refresh_payload_inventory(receipt)
        result = assembler.assemble(self.binary, self.root / "assembly", modules)
        self.assertEqual(result["status"], "incomplete-jit-coverage")
        self.assertEqual(result["requiredWarmedJitLanes"], ["source"])
        self.assertEqual(acceptance["status"], "passed-vj-module")

    def test_another_producer_or_case_cannot_supply_a_module(self) -> None:
        modules = self.create_matrix()
        wrong_case = dict(modules)
        wrong_case["source-cancel"] = modules["source-drainAbort"]
        with self.assertRaisesRegex(ValueError, "qualification command differs"):
            assembler.assemble(self.binary, self.root / "assembly", wrong_case)
        receipt_path = modules["source-cancel"]
        receipt = json.loads(receipt_path.read_text())
        receipt["producerSha256"] = "another-producer"
        write_json(receipt_path, receipt)
        with self.assertRaisesRegex(ValueError, "producer identity changed"):
            assembler.assemble(self.binary, self.root / "assembly", modules)

    def test_raw_checker_command_and_retirement_remain_binding(self) -> None:
        receipt = self.create_qualified_module("source-cancel", partial=True)
        payload = Path(json.loads(receipt.read_text())["payloadRoot"])
        retirement_path = payload / "checker-acquisition/exit.json"
        retirement = json.loads(retirement_path.read_text())
        retirement["forced"] = True
        write_json(retirement_path, retirement)
        self.refresh_payload_inventory(receipt)
        with self.assertRaisesRegex(ValueError, "process retirement"):
            assembler.module_input(self.binary, "source-cancel", receipt)
        retirement["forced"] = False
        write_json(retirement_path, retirement)
        command_path = payload / "checker-acquisition/command.json"
        command = json.loads(command_path.read_text())
        command["command"][command["command"].index("--module") + 1] = "source-drainAbort"
        write_json(command_path, command)
        self.refresh_payload_inventory(receipt)
        with self.assertRaisesRegex(ValueError, "raw computation acquisition command"):
            assembler.module_input(self.binary, "source-cancel", receipt)

    def test_program_artifacts_must_match_the_warmed_matrix_program(self) -> None:
        modules = self.create_matrix()
        receipt = modules["program-drainAbort"]
        payload = Path(json.loads(receipt.read_text())["payloadRoot"])
        acceptance = json.loads((payload / "acceptance.json").read_text())
        record = acceptance["observations"][0]
        program = Path(record["program"])
        program.write_bytes(b"another checked program")
        record["programSha256"] = qualifier.digest(program)
        acceptance["artifacts"][str(program)] = qualifier.digest(program)
        write_json(payload / "acceptance.json", acceptance)
        write_json(payload / "artifacts.json", acceptance["artifacts"])
        write_json(payload / "program/drainAbort/observation.json", record)
        self.refresh_payload_inventory(receipt)
        with self.assertRaisesRegex(ValueError, "same matrix program"):
            assembler.assemble(self.binary, self.root / "assembly", modules)

    def test_conflicting_source_identities_are_rejected(self) -> None:
        with self.assertRaisesRegex(ValueError, "conflicting input identities"):
            assembler.merge_inventory({"source.vj": "first"}, {"source.vj": "second"})

    def test_independent_tool_versions_keep_the_same_aggregate_program_identity(self) -> None:
        modules = self.create_matrix()
        snapshots = {}
        tool = str(qualifier.CHECKER)
        for version, module_id in enumerate(list(modules)[:2]):
            retained = self.root / f"checker-version-{version}.py"
            retained.write_text(f"version = {version}\n")
            expected = qualifier.digest(retained)
            snapshots[expected] = {"path": str(retained), "sha256": expected}
            receipt = modules[module_id]
            payload = Path(json.loads(receipt.read_text())["payloadRoot"])
            identities = json.loads((payload / "identities.json").read_text())
            identities[tool] = expected
            write_json(payload / "identities.json", identities)
            reference = json.loads((payload / "source-input-reference.json").read_text())
            reference["sourceInventory"] = identities
            write_json(payload / "source-input-reference.json", reference)
            self.refresh_payload_inventory(receipt)
        index = self.root / "tool-snapshots.json"
        write_json(index, snapshots)
        output = self.root / "assembly"
        assembler.assemble(self.binary, output, modules, acquisition_tool_snapshots=index)
        identities = json.loads((output / "identities.json").read_text())
        self.assertNotIn(tool, identities)
        self.assertEqual(identities[str(self.binary)], qualifier.digest(self.binary))
        with patch.object(computation_checker, "verify_observation", side_effect=self.replay):
            complete_gate.check_cancellation(self.aggregate_evidence(output))

    def test_corrupted_copy_cannot_publish_aggregate_acceptance(self) -> None:
        modules = self.create_matrix()
        output = self.root / "assembly"
        original_copy = assembler.copy_retained
        def corrupt_copy(source, destination):
            original_copy(source, destination)
            if destination.is_dir():
                write_json(destination / "observation.json", {"status": "failed"})
        with patch.object(assembler, "copy_retained", side_effect=corrupt_copy):
            with self.assertRaisesRegex(ValueError, "copied computation scenario"):
                assembler.assemble(self.binary, output, modules)
        self.assertFalse((output / "acceptance.json").exists())


if __name__ == "__main__":
    unittest.main()
