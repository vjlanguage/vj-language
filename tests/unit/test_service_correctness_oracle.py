"""Acceptance must reject plausible-looking but invalid HTTP responses."""
import hashlib
import importlib.util
from pathlib import Path
import sys
import tempfile
import subprocess
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "service_correctness", ROOT / "scripts/checks/product/check_vj_service_correctness.py"
)
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class ResponseOracleTests(unittest.TestCase):
    def test_process_receipt_failure_retires_real_child_and_closes_streams(self):
        with tempfile.TemporaryDirectory() as temporary:
            launched=[]
            real_popen=subprocess.Popen
            real_write=MODULE.write_json
            def start(*args,**kwargs):
                child=real_popen(*args,**kwargs)
                if args[0][:2]==[sys.executable,'-c']:
                    launched.append((child,kwargs['stdout'],kwargs['stderr']))
                return child
            def fail_receipt(path,value):
                if path.name=='command.json':raise OSError('injected receipt publication failure')
                real_write(path,value)
            with patch.object(MODULE.subprocess,'Popen',side_effect=start),patch.object(MODULE,'write_json',side_effect=fail_receipt):
                with self.assertRaisesRegex(OSError,'publication failure'):
                    MODULE.Process(Path(temporary)/'process',[sys.executable,'-c','import time;time.sleep(60)'],{})
            self.assertEqual(len(launched),1)
            child,stdout,stderr=launched[0]
            try:
                self.assertIsNotNone(child.poll())
                self.assertFalse(MODULE._group_owner.group_alive(child.pid,1))
                self.assertTrue(stdout.closed)
                self.assertTrue(stderr.closed)
            finally:
                if child.poll()is None:MODULE._group_owner.retire(child)
                stdout.close();stderr.close()

    def response(self, *, status=200, body=b'{"ok":true}', headers=None):
        return MODULE.Response("probe", status, headers if headers is not None else [
            ("Content-Type", "application/json; charset=utf-8")
        ], body)

    def validate(self, response, effect=lambda: True):
        return MODULE.validate_response(response, 200, lambda value: MODULE.json_equal(value, {"ok": True}),
                                        side_effect=effect)

    def test_validated_only_after_body_and_effect(self):
        response = self.response()
        self.assertFalse(response.validated)
        self.validate(response)
        self.assertTrue(response.validated)

    def test_numeric_boolean_and_duplicate_count_reject(self):
        for body in [b'{"ok":1}', b'{"ok":1.0}']:
            response = self.response(body=body)
            with self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)
        response = self.response()
        self.validate(response)
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response)
        self.assertFalse(MODULE.json_equal([True], [1]))
        self.assertFalse(MODULE.json_equal({"a": True}, {"a": True, "b": 1}))

    def test_status_alone_cannot_pass(self):
        for response in [self.response(status=500), self.response(body=b'{"ok":false}'),
                         self.response(headers=[]), self.response(body=b"not json")]:
            with self.subTest(response=response), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_duplicate_or_wrong_content_type_rejects(self):
        for headers in [[("Content-Type", "text/html")],
                        [("content-type", "application/json"), ("Content-Type", "application/json")],
                        [("content-type", "application/json; charset=latin-1")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_invalid_json_constants_duplicate_keys_and_utf8_reject(self):
        for body in [b'{"ok":NaN}', b'{"ok":false,"ok":true}', b'{"ok":"\xff"}']:
            response = self.response(body=body)
            with self.subTest(body=body), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True)
            self.assertFalse(response.validated)

    def test_side_effect_failure_never_counts(self):
        response = self.response()
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response, effect=lambda: False)
        self.assertFalse(response.validated)

    def test_completion_witness_requires_exact_identity_and_strict_order(self):
        event = {"metric": "cpp.http.request.completed", "value": 31,
                 "observed_unix_us": 100}
        self.assertEqual(MODULE.completion_before_reset([event], 31, 101), event)
        for identity, reset in [(30, 101), (31, 100), (31, 99), (True, 101), (31, None)]:
            self.assertIsNone(MODULE.completion_before_reset([event], identity, reset))
        for stamp in [True, None, "100", -1]:
            self.assertIsNone(MODULE.completion_before_reset(
                [{**event, "observed_unix_us": stamp}], 31, 101))
        self.assertIsNone(MODULE.completion_before_reset(
            [{**event, "metric": "cpp.http.request.aborted"}], 31, 101))

    def test_required_header_is_unique_and_exact(self):
        for headers in [[("content-type", "application/json")],
                        [("content-type", "application/json"), ("x-request-id", "wrong")],
                        [("content-type", "application/json"), ("x-request-id", "right"),
                         ("X-Request-ID", "right")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True,
                                         required_headers={"x-request-id": "right"})
            self.assertFalse(response.validated)

    def test_readiness_probes_do_not_shift_business_request_ids(self):
        process = type("ProcessStub", (), {"process": type("ChildStub", (), {
            "poll": lambda self: None
        })()})()
        client = MODULE.Client(process, 12345, blog=False)
        seen = []

        def record(label, method, path, status, oracle, *, responses, **_kwargs):
            seen.append(label)
            if label == "readiness-0000":
                raise OSError("listener is not ready yet")
            response = self.response()
            response.validated = True
            responses.append(response)
            return None

        with patch.object(client, "_expect_label", side_effect=record):
            client.ready(lambda _: True)
            client.expect("GET", "/business", 200, lambda _: True)

        self.assertEqual(seen, ["readiness-0000", "readiness-0001", "request-0000"])
        self.assertEqual(client.readiness_attempts, 2)
        self.assertEqual(len(client.readiness_responses), 1)
        self.assertEqual(client.attempts, 1)
        self.assertEqual(len(client.responses), 1)
        self.assertEqual(client.validated_response_count(), 2)


class TierProfileOracleTests(unittest.TestCase):
    def setUp(self):
        self.profile = {
            "schema": "vj-component-cost/v9", "processId": 123, "borrowedCountersOverlapRootedBudget": True,
            "inlineHostEffects": {"byIdentity": {}},
            "performanceScoresExcluded": True, "entryFunction": 0,
            "execution": {"checkedAttempts": 1, "checkedInstructions": 9, "nativeRuns": 2,
                          "nativeInstructions": 30, "nativeTraceCompletedInstructions": 5,
                          "nativeDirectCalls": 3, "nativeDirectCompletions": 1,
                          "nativeDirectFallbacks": 1, "nativeIndirectFallbacks": 2,
                          "nativeHandoffs": 4,
                          "rootedNativeEntryAttempts": {"baseline": 1, "jit": 1, "optimized": 0},
                          "checkedAttemptsByFunction": {"0": 1},
                          "checkedInstructionsByFunction": {"0": 9},
                          "checkedInstructionOpcodes": {"1": 9},
                          "nativeRunsByFunction": {"0": 2},
                          "nativeInstructionsByFunction": {"0": 30}},
            "functions": [{"id": 0, "nameHex": "main".encode().hex(),
                           "rootedTierAttempts": [1, 1, 0],
                           "borrowedTierAttempts": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
                           "rootedTierInstructions": [10, 20, 0],
                           "nativeTraceAttempts": 1, "nativeTraceInstructions": 5}],
        }

    def verify(self):
        return MODULE.verify_tier_profile(self.profile, 123)

    def test_dispatch_and_budget_counters_do_not_claim_completed_instructions(self):
        tiers = self.verify()["tiers"]
        for tier in ("typedSlot", "baseline", "jit", "optimized"):
            self.assertIsNone(tiers[tier]["completedInstructions"])
        for tier in ("baseline", "jit", "optimized"):
            self.assertIsNone(tiers["borrowed"]["catalogs"][tier]["completedInstructions"])
        self.assertEqual(tiers["trace"]["completedInstructions"], 5)

    def test_borrowed_work_is_a_separate_overlapping_target_view(self):
        self.profile["functions"].append({"id": 1, "nameHex": "helper".encode().hex(),
            "rootedTierAttempts": [0, 0, 0], "rootedTierInstructions": [0, 0, 0],
            "borrowedTierAttempts": [0, 1, 0], "borrowedTierInstructions": [0, 20, 0],
            "nativeTraceAttempts": 1, "nativeTraceInstructions": 15})
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 20
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["borrowed"]["catalogs"]["jit"]["instructions"], 20)
        self.assertTrue(observation["tiers"]["borrowed"]["overlapsRootedBudget"])
        self.assertEqual(observation["functions"][1]["nativeInstructions"], 0)

    def test_borrowed_malformed_or_entryless_work_rejects(self):
        function = self.profile["functions"][0]
        for attempts, work in [([0, True, 0], [0, 0, 0]),
                               ([0, 0, 0], [0, 1, 0]),
                               ([0, 1], [0, 1, 0]),
                               ([0, 1, 0], [0, -1, 0])]:
            with self.subTest(attempts=attempts, work=work):
                function.update(borrowedTierAttempts=attempts, borrowedTierInstructions=work)
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()

    def test_actual_instructions_separate_from_attempts_and_publication(self):
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["trace"]["status"], "observed")
        self.profile["functions"][0]["rootedTierInstructions"] = [0, 0, 0]
        self.profile["functions"][0]["nativeTraceInstructions"] = 0
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 0
        observation = self.verify()
        for tier in ["baseline", "jit", "optimized", "trace"]:
            self.assertEqual(observation["tiers"][tier]["status"], "not-observed")

    def test_process_trace_totals_include_unattributed_events(self):
        self.profile["execution"].update(nativeTraceAttempts=3, nativeTraceExits=2,
                                         nativeTraceCompletedInstructions=9)
        self.profile["execution"]["rootedNativeEntryAttempts"].update(baseline=2, jit=2)
        self.profile["functions"][0].update(nativeTraceAttempts=1,
                                             nativeTraceInstructions=5,
                                             nativeTraceExits=1,
                                             rootedTierAttempts=[2, 2, 0])
        self.profile["functions"].append({"id": 1, "nameHex": "68656c706572",
            "rootedTierAttempts": [0, 0, 0], "rootedTierInstructions": [0, 0, 0],
            "borrowedTierAttempts": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
            "nativeTraceAttempts": 0, "nativeTraceInstructions": 0})
        observation = self.verify()
        self.assertEqual(observation["tiers"]["trace"], {
            "attempts": 3, "exits": 2, "instructions": 9,
            "completedInstructions": 9, "status": "observed"})

    def test_function_trace_attribution_cannot_exceed_process_totals(self):
        self.profile["execution"].update(nativeTraceAttempts=0, nativeTraceExits=0,
                                         nativeTraceCompletedInstructions=0)
        with self.assertRaisesRegex(MODULE.CheckFailure, "attempts exceed process total"):
            self.verify()
        self.profile["execution"].update(nativeTraceAttempts=1, nativeTraceExits=0,
                                         nativeTraceCompletedInstructions=5)
        self.profile["functions"][0].update(nativeTraceExits=1)
        with self.assertRaisesRegex(MODULE.CheckFailure, "exits exceed process total"):
            self.verify()

    def test_trace_entries_are_independent_of_non_trace_native_entries(self):
        self.profile["execution"].update(
            nativeTraceAttempts=3, nativeTraceExits=3,
            nativeTraceCompletedInstructions=9,
            rootedNativeEntryAttempts={"baseline": 0, "jit": 0, "optimized": 0})
        self.profile["functions"][0].update(
            rootedTierAttempts=[0, 0, 0], rootedTierInstructions=[0, 0, 0],
            nativeTraceAttempts=3, nativeTraceInstructions=9,
            nativeTraceExits=3)
        self.assertEqual(self.verify()["tiers"]["trace"]["attempts"], 3)

    def test_process_trace_instructions_cannot_exceed_native_work(self):
        self.profile["execution"]["nativeInstructions"] = 4
        self.profile["execution"]["nativeInstructionsByFunction"] = {"0": 4}
        with self.assertRaisesRegex(MODULE.CheckFailure, "trace instructions exceed actual native work"):
            self.verify()

    def test_boundary_accounting_keeps_fallback_and_deoptimization_unknown(self):
        observation = self.verify()
        accounting = observation["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 3)
        self.assertEqual(accounting["nativeHandoffs"], 4)
        self.assertEqual(accounting["deoptimization"], "unknown")

        self.profile["execution"]["nativeDirectCompletions"] = 3
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_optional_boundary_counters_default_to_zero(self):
        for key in ("nativeDirectCalls", "nativeDirectCompletions",
                    "nativeDirectFallbacks", "nativeIndirectFallbacks",
                    "nativeHandoffs"):
            self.profile["execution"].pop(key)
        accounting = self.verify()["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 0)
        self.assertEqual(accounting["nativeHandoffs"], 0)
        self.assertEqual(accounting["deoptimization"], "unknown")

    def test_trace_instructions_require_a_trace_attempt_on_the_same_function(self):
        self.profile["functions"][0]["nativeTraceAttempts"] = 0
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_function_trace_entries_do_not_need_a_non_trace_entry(self):
        self.profile["execution"].update(
            nativeTraceAttempts=3, nativeTraceExits=3,
            nativeTraceCompletedInstructions=9,
            rootedNativeEntryAttempts={"baseline": 0, "jit": 0, "optimized": 0})
        self.profile["functions"][0].update(
            rootedTierAttempts=[0, 0, 0], rootedTierInstructions=[0, 0, 0],
            nativeTraceAttempts=3, nativeTraceInstructions=9,
            nativeTraceExits=3)
        self.assertEqual(self.verify()["functions"][0]["nativeTraceAttempts"], 3)

    def test_v21_requires_a_well_formed_borrowed_leaf_map_counter(self):
        self.profile["schema"] = "vj-component-cost/v21"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        self.profile["functions"][0]["attributedExclusiveCpuNs"] = 0
        self.profile["execution"].update(
            nativeCallFrameTraversalCpuNs=0,
            nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0,
            nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0,
            nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0,
            nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0,
            nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0,
            nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0,
            nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=2,
        )
        self.assertEqual(self.verify()["functions"][0]["id"], 0)

        for invalid in [None, True, -1, "2"]:
            with self.subTest(invalid=invalid):
                self.profile["execution"]["nativeParameterBorrowedLeafMapValues"] = invalid
                with self.assertRaisesRegex(MODULE.CheckFailure,
                                            "malformed v21 borrowed leaf-map counter"):
                    self.verify()

    def test_wrong_process_schema_and_performance_claim_reject(self):
        for key, value in [("processId", 124), ("processId", True),
                           ("schema", "vj-component-cost/v5"),
                           ("performanceScoresExcluded", False), ("entryFunction", 1)]:
            with self.subTest(key=key, value=value):
                previous = self.profile[key]
                self.profile[key] = value
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()
                self.profile[key] = previous

    def test_function_id_and_name_identity_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"].append(deepcopy(p["functions"][0])),
                    lambda p: p["functions"][0].update(id=True),
                    lambda p: p["functions"][0].update(nameHex="zz"),
                    lambda p: p["execution"]["nativeRunsByFunction"].update({"1": 1}),
                    lambda p: p["execution"]["checkedInstructionsByFunction"].update({"00": 0})]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_malformed_and_inconsistent_counts_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"][0].update(rootedTierInstructions=[1, 2]),
                    lambda p: p["functions"][0].update(rootedTierAttempts=[True, 1, 0]),
                    lambda p: p["functions"][0].update(nativeTraceInstructions=-1),
                    lambda p: p["execution"].update(nativeInstructions=31),
                    lambda p: p["execution"].update(checkedInstructions=9.0),
                    lambda p: p["execution"].update(nativeTraceCompletedInstructions=4),
                    lambda p: p["execution"].update(nativeInstructions=1 << 64),
                    lambda p: p["execution"]["rootedNativeEntryAttempts"].update(jit=2)]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_retained_profile_requires_matching_trace_and_clean_exit(self):
        import json
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as temporary:
            directory = Path(temporary)
            trace = [{"phase": phase, "trace_pid": 123} for phase in
                     ["source.parse", "cpp.checked-program-lowering"]]
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            (directory / "command.json").write_text(json.dumps({
                "pid": 123, "environment": {"VJ_COMPONENT_COST_PROFILE_FILE": str(directory / "cost.json")}}))
            (directory / "cost.json").write_text(json.dumps(self.profile))
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            observation = json.loads((directory / "tier-observations.json").read_text())
            self.assertEqual(observation["evidenceSha256"]["cost.json"], MODULE.digest(directory / "cost.json"))
            for exit_record in [{"exit": 1, "forced": False}, {"exit": 0, "forced": True},
                                {"exit": False, "forced": False}]:
                (directory / "exit.json").write_text(json.dumps(exit_record))
                with self.assertRaises(MODULE.CheckFailure):
                    MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            trace[0]["trace_pid"] = 124
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            with self.assertRaises(MODULE.CheckFailure):
                MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)


class InputArchiveTests(unittest.TestCase):
    def test_compressed_snapshot_preserves_and_authenticates_each_input(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source.vj"
            payload = (b"stable checked source input\n" * 4096)
            source.write_bytes(payload)
            evidence = root / "evidence"
            evidence.mkdir()
            result = MODULE.archive_inputs(evidence, {
                str(source): hashlib.sha256(payload).hexdigest()
            })

            archive = evidence / "inputs.tar.gz"
            with MODULE.tarfile.open(archive, "r:gz") as snapshot:
                member = snapshot.getmember(str(source).lstrip("/"))
                restored = snapshot.extractfile(member).read()
            self.assertEqual(restored, payload)
            self.assertEqual(result["entries"], 1)
            self.assertEqual(result["sha256"], MODULE.digest(archive))
            self.assertEqual(result["expandedBytes"], len(payload))
            self.assertEqual(result["savedBytes"], len(payload) - archive.stat().st_size)
            self.assertLess(result["ratio"], 1)
            self.assertLess(result["bytes"], len(payload))
            self.assertEqual(source.read_bytes(), payload)
            manifest = MODULE.strict_json((evidence / "input-archive.json").read_bytes())
            self.assertEqual(manifest["byteVerification"], "passed")

    def test_snapshot_rejects_changed_source_without_leaving_partial_archive(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source.vj"
            source.write_bytes(b"changed")
            evidence = root / "evidence"
            evidence.mkdir()
            with self.assertRaises(MODULE.CheckFailure):
                MODULE.archive_inputs(evidence, {str(source): hashlib.sha256(b"original").hexdigest()})
            self.assertFalse((evidence / "inputs.tar.gz").exists())
            self.assertFalse((evidence / ".inputs.tar.gz.tmp").exists())


class ProcessDiagnosticModeTests(unittest.TestCase):
    def test_explicit_stdlib_path_reaches_product_process(self):
        with tempfile.TemporaryDirectory() as temporary:
            with patch.dict(MODULE.os.environ, {"VJ_STDLIB_PATH": "/fixture/stdlib"}), \
                 patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                process = MODULE.Process(Path(temporary) / "stdlib", ["vj", "run", "app.vj"], {})
                try:
                    self.assertEqual(process.environment["VJ_STDLIB_PATH"], "/fixture/stdlib")
                    popen.assert_called_once()
                finally:
                    process.stdout.close()
                    process.stderr.close()

    def test_function_timing_selects_unsampled_profile_without_changing_runtime_mode(self):
        with tempfile.TemporaryDirectory() as temporary:
            with patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                profile = MODULE.Process(Path(temporary) / "profile", ["vj", "run", "app.vj"], {},
                                         diagnostic_tiers=True, function_timing=True)
                try:
                    self.assertIn("VJ_COMPONENT_COST_PROFILE_FILE", profile.environment)
                    self.assertNotIn("VJ_COMPONENT_COST_SAMPLE_PERIOD", profile.environment)
                    self.assertNotIn("VJ_VM_BASELINE_TIER", profile.environment)
                    popen.assert_called_once()
                finally:
                    profile.stdout.close()
                    profile.stderr.close()


class PackageRootTests(unittest.TestCase):
    def test_accepts_complete_frozen_application_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for relative in (
                "vj.json",
                "benchmarks/http/vjExpressBenchmarkServer.vj",
                "vjblog/migrate.vj",
                "vjblog/api.vj",
                "vjblog/worker.vj",
            ):
                path = root / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("fixture", encoding="utf-8")
            self.assertEqual(MODULE.validate_package_root(root), root.resolve())

    def test_rejects_incomplete_root_and_names_missing_package_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "vj.json").write_text("{}", encoding="utf-8")
            with self.assertRaisesRegex(MODULE.CheckFailure, "vjblog/api.vj"):
                MODULE.validate_package_root(root)


if __name__ == "__main__":
    unittest.main()
