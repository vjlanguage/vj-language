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
