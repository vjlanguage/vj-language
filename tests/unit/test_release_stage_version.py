"""Check the version contract at packaging and target-native smoke entry points."""

import os
from pathlib import Path
import platform
import subprocess
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
CONTENT = ROOT / "scripts/checks/release/check_release_stage_content_contract.sh"
SMOKE = ROOT / "scripts/checks/release/check_release_stage_tool_smoke.sh"
ARCHIVE_SMOKE = ROOT / "scripts/checks/release/check_release_archive_clean_host_smoke.sh"
MANIFEST = ROOT / "scripts/build/release/stage_manifest.sh"


class ReleaseStageVersionTests(unittest.TestCase):
    def run_stage_check(self, checker, *, metadata, cli):
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            stage = work / "vj-v1.0.0-rc.1-macos-aarch64"
            for directory in ("bin", "lib", "docs/reference", "docs/guides", "engine/vj/cpp/std",
                              "libexec/vj-linker/bin"):
                (stage / directory).mkdir(parents=True)
            for name in ("HOME", "TMPDIR"):
                (work / name).mkdir()
            env = {
                "PATH": os.defpath,
                "HOME": str(work / "HOME"),
                "TMPDIR": str(work / "TMPDIR"),
                "VJ_ARTIFACT_ROOT": str(work / "targets/aarch64-macos/ReleaseFast"),
            }
            modules = subprocess.check_output(
                ["/bin/bash", "-c", 'source "$1"; printf "%s\\n" "${release_public_stdlib_files[@]}"',
                 "manifest", str(MANIFEST)],
                cwd=work, env=env, text=True,
            ).splitlines()
            for module in modules:
                (stage / "stdlib" / module).touch()
            for name in ("README.md", "LICENSE", "CHANGELOG.md", "VERSION-NOTES.md",
                         "MODULES.sha256", "RUNTIME-DEPENDENCIES.txt"):
                (stage / name).touch()
            (stage / "VERSION").write_text(metadata + "\n")
            for linker in ("ld64.lld", "ld.lld"):
                path = stage / "libexec/vj-linker/bin" / linker
                path.touch()
                path.chmod(0o755)
            binary = stage / "bin/vj"
            binary.write_text(
                "#!/bin/sh\n"
                "case \"$1\" in\n"
                f"  --version) printf '%s\\n' 'vjlanguage {cli}' ;;\n"
                "  --help) : ;;\n"
                "  build) : > native-app ;;\n"
                "  run) : ;;\n"
                "  *) exit 2 ;;\n"
                "esac\n"
            )
            binary.chmod(0o755)
            checked_path = stage
            if checker == ARCHIVE_SMOKE:
                checked_path = work / f"{stage.name}.tar.gz"
                with tarfile.open(checked_path, "w:gz") as archive:
                    archive.add(stage, arcname=stage.name)
            return subprocess.run(
                ["/bin/bash", str(checker), str(checked_path)],
                cwd=work, env=env, text=True, capture_output=True, timeout=15,
            )

    def test_packaging_rejects_mislabeled_stage_metadata(self):
        result = self.run_stage_check(CONTENT, metadata="v1.0.0-beta.1", cli="v1.0.0-rc.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("bundle directory name does not match VERSION", result.stderr)

    def test_target_smoke_rejects_stale_cli(self):
        result = self.run_stage_check(SMOKE, metadata="v1.0.0-rc.1", cli="v1.0.0-beta.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("CLI version does not match VERSION", result.stderr)

    def test_matching_version_satisfies_packaging(self):
        result = self.run_stage_check(CONTENT, metadata="v1.0.0-rc.1", cli="v1.0.0-rc.1")
        self.assertEqual(result.returncode, 0, result.stderr)

    @unittest.skipUnless(platform.system() in ("Darwin", "Linux"), "native release host")
    def test_matching_version_satisfies_target_smoke(self):
        result = self.run_stage_check(SMOKE, metadata="v1.0.0-rc.1", cli="v1.0.0-rc.1")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_extracted_archive_rejects_stale_cli(self):
        result = self.run_stage_check(ARCHIVE_SMOKE, metadata="v1.0.0-rc.1", cli="v1.0.0-beta.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("archive CLI version does not match VERSION", result.stderr)

    def test_matching_version_satisfies_extracted_archive(self):
        result = self.run_stage_check(ARCHIVE_SMOKE, metadata="v1.0.0-rc.1", cli="v1.0.0-rc.1")
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
