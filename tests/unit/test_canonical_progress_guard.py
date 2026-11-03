import json
from pathlib import Path
import tempfile
import unittest

from scripts.checks.product.check_canonical_progress import (
    EXPECTED_DENOMINATOR,
    EXPECTED_PROGRESS,
    check_metric_progress_lock,
)


class CanonicalProgressGuardTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temp_dir = tempfile.TemporaryDirectory()
        self.repo_root = Path(self.temp_dir.name)
        self.metrics_root = self.repo_root / "docs/plan/metrics"
        self.metrics_root.mkdir(parents=True)
        self.canonical = self.metrics_root / "current-progress-canonical-20261101T149.json"
        self.canonical.write_text("{}", encoding="utf-8")

    def tearDown(self) -> None:
        self.temp_dir.cleanup()

    def write_metric(self, payload: dict[str, object]) -> None:
        (self.metrics_root / "metric-20261102T001.json").write_text(
            json.dumps(payload), encoding="utf-8"
        )

    def assert_drift(self, payload: dict[str, object]) -> None:
        self.write_metric(payload)
        with self.assertRaisesRegex(SystemExit, "progress drifted|denominator"):
            check_metric_progress_lock(self.repo_root, self.canonical)

    def test_accepts_all_published_progress_shapes(self) -> None:
        self.write_metric(
            {
                "overallProgressPercent": EXPECTED_PROGRESS,
                "nested": {
                    "canonicalProgress": {
                        "percent": EXPECTED_PROGRESS,
                        "denominator": EXPECTED_DENOMINATOR,
                    },
                    "overall_progress": {
                        "value": EXPECTED_PROGRESS,
                        # Older evidence used different capitalization only.
                        "denominator": EXPECTED_DENOMINATOR.casefold(),
                    },
                    "progressDenominator": EXPECTED_DENOMINATOR,
                },
            }
        )
        check_metric_progress_lock(self.repo_root, self.canonical)

    def test_rejects_overall_progress_percent_drift(self) -> None:
        self.assert_drift({"overallProgressPercent": 68.75})

    def test_rejects_nested_canonical_progress_drift(self) -> None:
        self.assert_drift({"result": {"canonicalProgress": {"percent": 89.8}}})

    def test_rejects_development_progress_alias_drift(self) -> None:
        self.assert_drift(
            {"overallDevelopmentProgress": {"index": 89.8}}
        )

    def test_rejects_development_progress_percent_alias_drift(self) -> None:
        self.assert_drift({"overallDevelopmentProgressPercent": 68.75})

    def test_accepts_canonical_ga_progress_prose(self) -> None:
        self.write_metric(
            {
                "gaProgress": "unchanged; canonical overall progress remains 83.06%",
                "gaOverallProgress": "unchanged at canonical 83.06%",
            }
        )
        check_metric_progress_lock(self.repo_root, self.canonical)

    def test_rejects_ga_progress_alias_drift(self) -> None:
        self.assert_drift({"gaProgress": 99.0})

    def test_rejects_ga_overall_progress_alias_drift(self) -> None:
        self.assert_drift(
            {"gaOverallProgress": {"percent": 1.0, "denominator": "bad"}}
        )

    def test_rejects_ga_overall_progress_prose_drift(self) -> None:
        self.assert_drift({"gaOverallProgress": "99%"})

    def test_rejects_canonical_progress_prose_drift(self) -> None:
        self.assert_drift({"canonicalProgress": "99%"})

    def test_rejects_snake_case_progress_prose_drift(self) -> None:
        self.assert_drift({"overall_progress": "99%"})

    def test_rejects_current_overall_progress_alias_drift(self) -> None:
        self.assert_drift({"currentOverallProgressPercent": 1.0})

    def test_rejects_competing_percentage_hidden_in_prose(self) -> None:
        self.assert_drift(
            {"gaProgress": "current 99%, old canonical 83.06%"}
        )

    def test_rejects_snake_case_progress_drift(self) -> None:
        self.assert_drift({"overall_progress": {"value": 62.9}})

    def test_rejects_progress_denominator_drift(self) -> None:
        self.assert_drift({"progressDenominator": "legacy-four-axis"})

    def test_ignores_unrelated_nested_denominator(self) -> None:
        self.write_metric({"latency": {"denominator": "validated-responses"}})
        check_metric_progress_lock(self.repo_root, self.canonical)

    def test_preserves_pre_lock_progress_as_historical_evidence(self) -> None:
        (self.metrics_root / "metric-20261029T.json").write_text(
            json.dumps({"overallProgressPercent": 68.75}), encoding="utf-8"
        )
        check_metric_progress_lock(self.repo_root, self.canonical)

    def test_unsortable_post_lock_record_cannot_bypass_lock(self) -> None:
        (self.metrics_root / "post-lock.json").write_text(
            json.dumps({"overallDevelopmentProgressPercent": 1.0}),
            encoding="utf-8",
        )
        with self.assertRaisesRegex(SystemExit, "progress drifted"):
            check_metric_progress_lock(self.repo_root, self.canonical)


if __name__ == "__main__":
    unittest.main()
