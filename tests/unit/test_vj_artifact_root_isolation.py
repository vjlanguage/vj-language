"""Verify runtime artifact selection rejects a foreign ISA namespace."""

from pathlib import Path
import os
import platform
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
RESOLVER = ROOT / "scripts/lib/artifacts/resolve_root.sh"


class ArtifactRootIsolationTests(unittest.TestCase):
    def test_default_selection_ignores_nested_experiment_roots(self):
        system = platform.system()
        machine = platform.machine().lower()
        if system == "Darwin" and machine in {"arm64", "aarch64"}:
            target = "aarch64-macos.fixture"
        elif system == "Darwin" and machine in {"x86_64", "amd64"}:
            target = "x86_64-macos.fixture"
        elif system == "Linux" and machine in {"aarch64", "arm64"}:
            target = "aarch64-linux.fixture"
        elif system == "Linux" and machine in {"x86_64", "amd64"}:
            target = "x86_64-linux.fixture"
        else:
            self.skipTest(f"unsupported host for target-isolation fixture: {system} {machine}")

        with tempfile.TemporaryDirectory() as temporary:
            checkout = Path(temporary)
            resolver = checkout / "scripts/lib/artifacts/resolve_root.sh"
            resolver.parent.mkdir(parents=True)
            resolver.write_bytes(RESOLVER.read_bytes())
            resolver.chmod(0o755)

            canonical = checkout / "zig-out/targets" / target / "ReleaseFast"
            canonical_bin = canonical / "bin/vj"
            canonical_bin.parent.mkdir(parents=True)
            canonical_bin.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
            canonical_bin.chmod(0o755)

            experiment = checkout / "zig-out/targets/vj-release-p2body.fixture/targets" / target / "ReleaseFast"
            experiment_bin = experiment / "bin/vj"
            experiment_bin.parent.mkdir(parents=True)
            experiment_bin.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
            experiment_bin.chmod(0o755)
            os.utime(canonical_bin, (1_700_000_000, 1_700_000_000))
            os.utime(experiment_bin, (1_800_000_000, 1_800_000_000))

            environment = {
                key: value for key, value in os.environ.items()
                if key not in {"VJ_ARTIFACT_ROOT", "VJ_ARTIFACT_CONFIGURATION"}
            }
            environment["VJ_ARTIFACT_CONFIGURATION"] = "ReleaseFast"
            result = subprocess.run(
                [str(resolver)], env=environment, capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(Path(result.stdout.strip()).resolve(), canonical.resolve())

            explicit = subprocess.run(
                [str(resolver)],
                env={**environment, "VJ_ARTIFACT_ROOT": str(experiment.resolve())},
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(explicit.returncode, 0, explicit.stderr)
            self.assertEqual(Path(explicit.stdout.strip()).resolve(), experiment.resolve())

    def test_explicit_foreign_target_is_rejected_before_binary_lookup(self):
        system = platform.system()
        machine = platform.machine().lower()
        if system == "Darwin" and machine in {"arm64", "aarch64"}:
            foreign = "x86_64-macos.fake"
        elif system == "Darwin" and machine in {"x86_64", "amd64"}:
            foreign = "aarch64-macos.fake"
        elif system == "Linux" and machine in {"aarch64", "arm64"}:
            foreign = "x86_64-linux.fake"
        elif system == "Linux" and machine in {"x86_64", "amd64"}:
            foreign = "aarch64-linux.fake"
        else:
            self.skipTest(f"unsupported host for target-isolation fixture: {system} {machine}")

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "zig-out" / "targets" / foreign / "ReleaseFast"
            result = subprocess.run(
                [str(RESOLVER)],
                env={**os.environ, "VJ_ARTIFACT_ROOT": str(root)},
                capture_output=True,
                text=True,
                check=False,
            )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("not isolated to the host ISA/OS", result.stderr)


if __name__ == "__main__":
    unittest.main()
