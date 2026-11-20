import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from compare_vj_service_correctness_modules import snapshot_input, workload_inputs, require_matching_workload_inputs
from check_vj_service_correctness import CheckFailure


class ServiceComparisonInputIsolationTest(unittest.TestCase):
    def test_snapshot_survives_other_module_refresh(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "other-module"
            request = source / "service-correctness/source/blog/api/request-1.json"
            request.parent.mkdir(parents=True)
            request.write_text('{"validated": true}')
            database = request.parent.parent / "database.json"
            database.write_text('{"rows": 1}')
            acceptance = source / "service-correctness/acceptance.json"
            acceptance.write_text('{"status": "passed-scoped"}')
            (source / "service-correctness/identities.json").write_text('{"input": "first"}')
            receipt_path = root / "receipt.json"
            receipt_path.write_text(json.dumps({"evidence": str(source), "producerSha256": "first"}))

            receipt, snapshot, copied_receipt = snapshot_input(receipt_path, root / "comparison", "source", "blog")
            receipt_path.write_text(json.dumps({"evidence": str(source), "producerSha256": "second"}))
            request.write_text('{"validated": false}')
            database.write_text('{"rows": 2}')
            acceptance.write_text('{"status": "failed"}')
            (source / "service-correctness/identities.json").write_text('{"input": "second"}')

            self.assertEqual(receipt["producerSha256"], "first")
            self.assertEqual(json.loads(copied_receipt.read_text())["producerSha256"], "first")
            self.assertTrue(json.loads((snapshot / "source/blog/api/request-1.json").read_text())["validated"])
            self.assertEqual(json.loads((snapshot / "source/blog/database.json").read_text())["rows"], 1)
            self.assertEqual(json.loads((snapshot / "acceptance.json").read_text())["status"], "passed-scoped")
            self.assertEqual(json.loads((snapshot / "identities.json").read_text())["input"], "first")

    def test_workload_identity_ignores_unrelated_files_and_normalizes_roots(self):
        def inputs(root, content):
            package = Path(root) / "app"
            producer = Path(root) / "runtime"
            identities = {
                str(producer / "bin/vj"): "producer",
                str(producer / "stdlib/stdlib.vjp"): "stdlib",
                str(package / "api.vj"): content,
                str(package / "vj.json"): "manifest",
                str(package / "client/readme.txt"): root,
            }
            return workload_inputs({"producerSha256": "producer"}, {"packageRoot": str(package)}, identities, "blog")

        self.assertEqual(inputs("/first", "same"), inputs("/second", "same"))
        self.assertNotEqual(inputs("/first", "same"), inputs("/second", "changed"))
        with self.assertRaisesRegex(CheckFailure, "workload inputs differ"):
            require_matching_workload_inputs("blog", {
                "source": inputs("/first", "same"), "program": inputs("/second", "same"),
                "aot": inputs("/third", "changed"),
            })

    def test_comparison_rejects_a_lane_with_different_workload_source(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            command = [sys.executable, str(ROOT / "scripts/checks/product/compare_vj_service_correctness_modules.py"),
                       "--evidence", str(root / "comparison")]
            for lane in ("source", "program", "aot"):
                for workload in ("express", "blog"):
                    module = root / f"{lane}-{workload}"
                    data = module / "service-correctness"
                    package = module / "package"
                    producer = module / "producer"
                    request = data / lane / ("express" if workload == "express" else "blog/api") / "request-1.json"
                    request.parent.mkdir(parents=True)
                    request.write_text('{"validated": true, "status": 200, "canonicalBodySha256": "' + "a" * 64 + '"}')
                    if workload == "blog":
                        (data / lane / "blog/database.json").write_text("{}")
                    count = "expressValidatedResponses" if workload == "express" else "blogValidatedResponses"
                    (data / "acceptance.json").write_text(json.dumps({
                        "status": "passed-scoped", "inputStability": "verified", "workloads": [workload],
                        "packageRoot": str(package), "lanes": {lane: {"status": "passed", count: 1}},
                    }))
                    entry = package / ("api.vj" if workload == "blog" else "benchmarks/http/vjExpressBenchmarkServer.vj")
                    (data / "identities.json").write_text(json.dumps({
                        str(producer / "bin/vj"): "producer", str(producer / "stdlib/stdlib.vjp"): "stdlib",
                        str(entry): "changed" if (lane, workload) == ("aot", "blog") else "same",
                    }))
                    receipt = module / "receipt.json"
                    receipt.write_text(json.dumps({
                        "module": f"service-correctness-{lane}-{workload}", "status": "passed", "exitCode": 0,
                        "scratchCleanup": "complete", "evidence": str(module),
                        "producerSha256": "producer", "targetIdentity": "arm64",
                    }))
                    command.extend([f"--{lane}-{workload}", str(receipt)])
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("blog: source/program/AOT workload inputs differ", result.stderr)
            report = json.loads((root / "comparison/acceptance.json").read_text())
            self.assertEqual(report["status"], "failed")


if __name__ == "__main__":
    unittest.main()
