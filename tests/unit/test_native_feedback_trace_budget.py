import importlib.util
from pathlib import Path
import unittest


SCRIPT = Path(__file__).parents[2] / "scripts/checks/product/check_native_feedback_trace_budget.py"
SPEC = importlib.util.spec_from_file_location("native_feedback_budget", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class NativeFeedbackTraceBudgetTest(unittest.TestCase):
    def test_truncation_marker_is_not_runtime_feedback(self):
        records = [
            {"event": "seed"},
            {"event": "trace.truncated", "reason": "budget"},
        ]
        self.assertEqual(MODULE.runtime_feedback_records(records), [])

    def test_native_feedback_event_is_runtime_feedback(self):
        self.assertEqual(MODULE.runtime_feedback_records([{"event": "enter"}]), [{"event": "enter"}])


if __name__ == "__main__":
    unittest.main()
