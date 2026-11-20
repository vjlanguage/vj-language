import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.benchmarks import symbolize_vj_sample as module


class DirectCodeProfileSymbolizationTest(unittest.TestCase):
    def run_symbolizer(self, sample_text, events):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sample = root / "sample.txt"
            profile = root / "profile.jsonl"
            sample.write_text(sample_text)
            profile.write_text("\n".join(json.dumps(event) for event in events) + "\n")
            output = io.StringIO()
            with patch.object(sys, "argv", [
                "symbolize_vj_sample.py", "--sample", str(sample),
                "--component-code-profile", str(profile),
            ]), contextlib.redirect_stdout(output):
                result = module.main()
            return result, json.loads(output.getvalue())

    def test_maps_unknown_sample_frames_to_same_pid_function_ranges(self):
        events = [
            {"schema": 1, "pid": 42, "event": "load", "owner": "jit", "ownerEpoch": 3,
             "resource": 7, "address": 4096, "size": 64},
            {"schema": 1, "pid": 42, "event": "component_code_range", "owner": "jit",
             "ownerEpoch": 3, "resource": 7, "tier": "trace", "functionName": "handlePosts",
             "function": 11},
            {"schema": 1, "pid": 99, "event": "load", "owner": "jit", "ownerEpoch": 3,
             "resource": 8, "address": 4096, "size": 64},
        ]
        result, report = self.run_symbolizer(
            "Process: vj [42]\n  5 ??? (in <unknown binary>) [0x1010]\n", events
        )
        self.assertEqual(result, 0)
        self.assertEqual(report["sample_pid"], 42)
        self.assertEqual(report["uniquely_mapped_ip_addresses"], 1)
        self.assertEqual(report["ambiguous_ip_addresses"], 0)
        self.assertEqual(report["top_mapped_frame_counts_inclusive_not_self_time"][0]["function"], "handlePosts")

    def test_overlapping_code_ranges_remain_ambiguous(self):
        events = []
        for resource, function in ((7, "first"), (8, "second")):
            events.extend([
                {"schema": 1, "pid": 42, "event": "load", "owner": "jit", "ownerEpoch": 3,
                 "resource": resource, "address": 4096, "size": 64},
                {"schema": 1, "pid": 42, "event": "component_code_range", "owner": "jit",
                 "ownerEpoch": 3, "resource": resource, "tier": "trace", "functionName": function,
                 "function": resource},
            ])
        result, report = self.run_symbolizer(
            "Process: vj [42]\n  5 ??? (in <unknown binary>) [0x1010]\n", events
        )
        self.assertEqual(result, 2)
        self.assertEqual(report["uniquely_mapped_ip_addresses"], 0)
        self.assertEqual(report["ambiguous_ip_addresses"], 1)
        self.assertEqual(report["unmapped_ip_addresses"], 0)

    def test_jit_event_map_remains_usable_with_capture_window(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sample = root / "sample.txt"
            events = root / "events.jsonl"
            window = root / "window.txt"
            sample.write_text("Process: vj [42]\n  5 ??? (in <unknown binary>) [0x1010]\n")
            events.write_text(json.dumps({
                "schema": "vj-jit-range-v1", "pid": 42, "generation": 4, "event": "add",
                "start": "0x1000", "length": 64, "wall_ns": 10, "tier": "trace",
                "module": "vjblog", "function": "handlePosts", "function_offset": 2,
            }) + "\n")
            window.write_text("5\n20\n")
            output = io.StringIO()
            with patch.object(sys, "argv", [
                "symbolize_vj_sample.py", "--sample", str(sample), "--events", str(events),
                "--window", str(window),
            ]), contextlib.redirect_stdout(output):
                result = module.main()
        self.assertEqual(result, 0)
        report = json.loads(output.getvalue())
        self.assertEqual(report["range_source"], "jit-code-map")
        self.assertEqual(report["capture_window_ns"], [5, 20])
        self.assertEqual(report["uniquely_mapped_ip_addresses"], 1)
        self.assertEqual(report["top_mapped_frame_counts_inclusive_not_self_time"][0]["function"], "handlePosts")


if __name__ == "__main__":
    unittest.main()
