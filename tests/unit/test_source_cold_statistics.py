import importlib.util
import math
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


SCRIPT = Path(__file__).resolve().parents[2] / "scripts/benchmarks/bench_vj_source_cold_fixture.py"
SPEC = importlib.util.spec_from_file_location("bench_vj_source_cold_fixture", SCRIPT)
BENCH = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BENCH)


class StartupConfidenceTests(unittest.TestCase):
    def test_one_sample_does_not_claim_confidence(self):
        result = BENCH.confidence95([3.0])
        self.assertIsNone(result["sampleSdMs"])
        self.assertIsNone(result["ci95Ms"])

    def test_three_samples_use_two_degrees_of_freedom(self):
        result = BENCH.confidence95([1.0, 2.0, 3.0])
        margin = 4.303 / math.sqrt(3)
        self.assertAlmostEqual(result["ci95Ms"][0], 2.0 - margin)
        self.assertAlmostEqual(result["ci95Ms"][1], 2.0 + margin)

    def test_ten_samples_use_nine_degrees_of_freedom(self):
        values = list(range(1, 11))
        result = BENCH.confidence95(values)
        margin = 2.262 * result["sampleSdMs"] / math.sqrt(10)
        self.assertAlmostEqual(result["ci95Ms"][0], 5.5 - margin)
        self.assertAlmostEqual(result["ci95Ms"][1], 5.5 + margin)


class SourceColdIsolationTests(unittest.TestCase):
    def test_target_triple_uses_innermost_target_root(self):
        self.assertEqual(
            BENCH.target_triple_from_artifact_path(
                Path("/build/zig-out/targets/release-root/targets/aarch64-macos/bin/vj")
            ),
            "aarch64-macos",
        )

    def test_target_triple_accepts_single_target_root(self):
        self.assertEqual(
            BENCH.target_triple_from_artifact_path(
                Path("/build/zig-out/targets/aarch64-linux/bin/vj")
            ),
            "aarch64-linux",
        )

    def test_run_uses_private_cache_and_ignores_inherited_product_settings(self):
        observed = {}

        def run(*_args, **kwargs):
            observed.update(kwargs["env"])
            self.assertTrue(Path(observed["VJ_RUN_CACHE_DIR"]).is_dir())
            return BENCH.subprocess.CompletedProcess([], 0, "VJBlog schema ready:\n", "")

        with tempfile.TemporaryDirectory() as temporary:
            evidence = Path(temporary) / "evidence"
            evidence.mkdir()
            package_root = Path(temporary) / "frozen-package"
            package_root.mkdir()
            with patch.dict(os.environ, {
                "VJ_RUN_CACHE_DIR": "/shared/run-cache",
                "VJ_SEMANTIC_PROFILE": "1",
                "VJBLOG_ROOT": "/shared/vjblog-runtime",
                "VJBLOG_DB_URL": "sqlite:/shared/vjblog.db",
            }, clear=False), patch.object(BENCH.subprocess, "run", side_effect=run):
                BENCH.run_once(
                    Path("/target/bin/vj"), SCRIPT, evidence, 1, False, package_root
                )

        self.assertNotEqual(observed["VJ_RUN_CACHE_DIR"], "/shared/run-cache")
        self.assertNotIn("VJ_SEMANTIC_PROFILE", observed)
        self.assertNotIn("VJBLOG_ROOT", observed)
        self.assertNotIn("VJBLOG_DB_URL", observed)
        self.assertEqual(observed["VJ_RUN_USE_ADJACENT_ARTIFACT"], "0")
        self.assertEqual(observed["VJBLOG_PACKAGE_ROOT"], str(package_root.resolve()))


if __name__ == "__main__":
    unittest.main()
