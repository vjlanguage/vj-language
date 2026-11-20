"""One worker module validates only its own lifecycle timing."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from vjblog_worker_result_contract import timing_contract
from check_vj_service_correctness import CheckFailure


class WorkerTimingTests(unittest.TestCase):
    def test_single_loop_requires_its_own_ordered_events(self):
        record = {"loop": {"timing": {"firstPublicationMs": 1, "secondPublicationMs": 2}}}
        result = timing_contract(record, record, cases=("loop",))
        self.assertEqual(set(result), {"loop"})
        bad = {"loop": {"timing": {"firstPublicationMs": 2, "secondPublicationMs": 1}}}
        with self.assertRaises(CheckFailure):
            timing_contract(bad, record, cases=("loop",))

    def test_non_timed_case_has_no_unrelated_timing_dependency(self):
        self.assertEqual(timing_contract({}, {}, cases=()), {})
        with self.assertRaises(CheckFailure):
            timing_contract({}, {}, cases=("unknown",))


if __name__ == "__main__":
    unittest.main()
