#!/usr/bin/env python3
"""Check release-entry flag forwarding without building or packaging products."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[3]
class PackageSelectionTest(unittest.TestCase):
    def invoke(self, channel, flags, *, skip=False, staged=False, runtime_stage=False):
        with tempfile.TemporaryDirectory(prefix="vj-package-selection-") as temporary:
            root = Path(temporary)
            for relative in (
                "scripts/build/release/package_artifacts.sh",
                "scripts/build/release/stage_manifest.sh",
                "scripts/build/release/public_stdlib.txt",
                "scripts/lib/artifacts/require_root.sh",
            ):
                destination = root / relative
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(ROOT / relative, destination)
            (root / "VERSION").write_text("test-version\n")
            guard = root / "scripts/maintenance/vj_build.sh"
            guard.parent.mkdir(parents=True)
            # Capture arguments separately from the compiler identity; the real
            # guarded wrapper is not executed by this entry-boundary fixture.
            guard.write_text(
                '#!/bin/bash\n'
                'printf "%s\\n" "$ZIG" "$@" "END" >> "$VJ_TEST_RECEIPT"\n'
            )
            zig = root / "fake-zig"
            zig.write_text('#!/bin/bash\n[ "$1" = version ] || exit 91\nprintf "0.16.0\\n"\n')
            zig.chmod(0o700)
            receipt = root / "receipt"
            environment = {
                "PATH": "/usr/bin:/bin:/usr/sbin:/sbin",
                "VJ_RELEASE_CHANNEL": channel,
                "VJ_RELEASE_OUTPUT_DIR": str(root / "output"),
                "VJ_ARTIFACT_ROOT": str(root / "targets/probe/ReleaseFast"),
                "VJ_ZIG": str(zig),
                "VJ_TEST_RECEIPT": str(receipt),
                "VJ_RELEASE_SKIP_BUILD": "1" if skip else "0",
                "VJ_RELEASE_USE_STAGED": "1" if staged else "0",
            }
            if runtime_stage:
                stage = root / "preverified/vj-test-version-macos-aarch64"
                stage.mkdir(parents=True)
                (stage / "CPP-RUNTIME.json").write_text("{}")
                environment["VJ_RELEASE_STAGE_DIR"] = str(stage.parent)
            result = subprocess.run(
                ["/bin/bash", "scripts/build/release/package_artifacts.sh", *flags],
                cwd=root, env=environment, capture_output=True, text=True, timeout=10,
            )
            calls = []
            if receipt.exists():
                for block in receipt.read_text().split("END\n")[:-1]:
                    lines = block.splitlines()
                    self.assertEqual(lines[0], str(zig))
                    calls.append(lines[1:])
            return result, calls, (root / "output").exists()

    def test_all_selected_builds(self):
        for channel in ("candidate", "production"):
            with self.subTest(channel=channel):
                result, calls, _ = self.invoke(channel, [])
                self.assertNotEqual(result.returncode, 0)
                steps = (["release-linux-x86_64", "release-linux-aarch64",
                          "release-linux-musl-x86_64", "release-linux-musl-aarch64",
                          "release-macos-aarch64"]
                         if channel == "candidate" else ["release-all"])
                self.assertEqual(calls, [[step] for step in steps])

    def test_omitted_options_remain_build_owned(self):
        _, calls, _ = self.invoke("production", [])
        self.assertEqual(calls, [["release-all"]])

    def test_invalid_selection_fails_before_mutation(self):
        cases = [
            ["-Dcpp-solution=component-runtime"], ["-Dcpp-solution=unknown"],
            ["-Dtarget=unexpected"],
        ]
        for flags in cases:
            with self.subTest(flags=flags):
                result, calls, output_exists = self.invoke("production", flags)
                self.assertEqual(result.returncode, 2)
                self.assertEqual(calls, [])
                self.assertFalse(output_exists)

    def test_runtime_stage_cannot_create_formal_output(self):
        result, calls, output_exists = self.invoke(
            "candidate", [], skip=True, staged=True, runtime_stage=True,
        )
        self.assertEqual(result.returncode, 1)
        self.assertIn("runtime relocation stage cannot authorize", result.stderr)
        self.assertEqual(calls, [])
        self.assertFalse(output_exists)

    def test_removed_selection_flags_are_rejected(self):
        result, calls, output_exists = self.invoke(
            "candidate", ["-Dcpp-ir-startup=eager"], skip=True, staged=False,
        )
        self.assertEqual(result.returncode, 2)
        self.assertIn("unsupported release build argument", result.stderr)
        self.assertEqual(calls, [])
        self.assertFalse(output_exists)


if __name__ == "__main__":
    unittest.main()
