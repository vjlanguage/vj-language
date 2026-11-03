"""Contract tests for coordinated execution-tier coverage checks."""

from __future__ import annotations

import importlib.util
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch


CHECKER_PATH = Path(__file__).resolve().parents[2] / "scripts/checks/product/check_vj_tier_coverage.py"
SPEC = importlib.util.spec_from_file_location("vj_tier_coverage", CHECKER_PATH)
assert SPEC is not None and SPEC.loader is not None
CHECKER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECKER)


def lane_totals(*, source: int, program: int, aot: int) -> dict[str, dict[str, dict[str, int]]]:
    return {
        "source": {"optimized": {"instructions": source}},
        "program": {"optimized": {"instructions": program}},
        "aot": {"optimized": {"instructions": aot}},
    }


class OptimizedLaneCoverageTests(unittest.TestCase):
    def test_requires_optimized_instructions_in_source_and_program(self) -> None:
        CHECKER.require_source_program_optimized(lane_totals(source=1, program=1, aot=100))

    def test_aot_optimized_work_cannot_mask_source_program_gaps(self) -> None:
        with self.assertRaisesRegex(SystemExit, "source lane has no optimized instructions"):
            CHECKER.require_source_program_optimized(lane_totals(source=0, program=1, aot=100))
        with self.assertRaisesRegex(SystemExit, "program lane has no optimized instructions"):
            CHECKER.require_source_program_optimized(lane_totals(source=1, program=0, aot=100))

    def test_coverage_does_not_promote_legacy_dispatch_counts_to_completions(self) -> None:
        accounting = {"directCalls": 0, "directCompletions": 0, "directFallbacks": 0,
                      "indirectFallbacks": 0, "fallbacks": 0, "nativeHandoffs": 0,
                      "deoptimization": 0}
        with tempfile.TemporaryDirectory() as directory:
            for number, lane in enumerate(("source", "program", "aot"), 1):
                tiers = {name: {"attempts": 1, "instructions": 2, "completedInstructions": 2}
                         for name in CHECKER.REQUIRED_TIERS}
                tiers["trace"]["exits"] = 1
                tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
                    name: {"attempts": 0, "instructions": 0, "completedInstructions": 0}
                    for name in ("baseline", "jit", "optimized")}}
                tiers["accounting"] = accounting
                path = Path(directory) / lane / "tier-observations.json"
                path.parent.mkdir()
                path.write_text(json.dumps({"lane": lane, "processId": number,
                                            "entryFunction": 0, "tiers": tiers}))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            for tier in ("typedSlot", "baseline", "jit", "optimized"):
                self.assertIsNone(result["tierTotals"][tier]["completedInstructions"])
            self.assertEqual(result["tierTotals"]["trace"]["completedInstructions"], 6)

            path = Path(directory) / "source" / "tier-observations.json"
            record = json.loads(path.read_text())
            del record["tiers"]["trace"]["completedInstructions"]
            record["tiers"]["borrowed"]["catalogs"]["baseline"]["completedInstructions"] = None
            path.write_text(json.dumps(record))
            output = io.StringIO()
            with patch.object(sys, "argv", ["checker", directory]), contextlib.redirect_stdout(output):
                self.assertEqual(CHECKER.main(), 0)
            result = json.loads(output.getvalue())
            self.assertIsNone(result["tierTotals"]["trace"]["completedInstructions"])
            self.assertIsNone(result["tierTotalsByLane"]["source"]["trace"]["completedInstructions"])
            self.assertEqual(result["tierTotalsByLane"]["program"]["trace"]["completedInstructions"], 2)


if __name__ == "__main__":
    unittest.main()
