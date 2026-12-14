"""Check the version contract at packaging and target-native smoke entry points."""

import os
from pathlib import Path
import platform
import shutil
import subprocess
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
CONTENT = ROOT / "scripts/checks/release/check_release_stage_content_contract.sh"
SMOKE = ROOT / "scripts/checks/release/check_release_stage_tool_smoke.sh"
ARCHIVE_SMOKE = ROOT / "scripts/checks/release/check_release_archive_clean_host_smoke.sh"
VERSION = (ROOT / "VERSION").read_text().strip()


class ReleaseStageVersionTests(unittest.TestCase):
    def run_stage_check(self, checker, *, metadata, cli, directory_version=VERSION):
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            stage = work / f"vj-{directory_version}-macos-aarch64"
            for directory in ("bin", "lib", "stdlib"):
                (stage / directory).mkdir(parents=True)
            for name in ("HOME", "TMPDIR"):
                (work / name).mkdir()
            env = {
                "PATH": os.defpath,
                "HOME": str(work / "HOME"),
                "TMPDIR": str(work / "TMPDIR"),
                "VJ_ARTIFACT_ROOT": str(work / "targets/aarch64-macos/ReleaseFast"),
            }
            (stage / "stdlib/stdlib.vjp").write_bytes(b"VJCP")
            (stage / "stdlib/stdlib.vjsi").write_bytes(b"VJSEMPK1")
            shutil.copyfile(ROOT / "LICENSE", stage / "LICENSE")
            shutil.copyfile(ROOT / "src/vendor/quickjs-regexp/LICENSE", stage / "LICENSE.quickjs-regexp")
            (stage / "MODULES.sha256").touch()
            (stage / "RUNTIME-DEPENDENCIES.txt").write_text("capability llvm-backend disabled\n")
            (stage / "VERSION").write_text(metadata + "\n")
            binary = stage / "bin/vj"
            if checker == CONTENT:
                binary.write_bytes(b"\xcf\xfa\xed\xfe")
            else:
                binary.write_text(
                    "#!/bin/sh\n"
                    "case \"$1\" in\n"
                    f"  --version) printf '%s\\n' 'vjlanguage {cli}' ;;\n"
                    "  --help) : ;;\n"
                    "  build)\n"
                    "    executable=0; output=native-app\n"
                    "    while [ $# -gt 0 ]; do\n"
                    "      case \"$1\" in\n"
                    "        --emit) [ \"$2\" = executable ] && executable=1; shift ;;\n"
                    "        -o) output=$2; shift ;;\n"
                    "      esac\n"
                    "      shift\n"
                    "    done\n"
                    "    if [ \"$executable\" = 1 ]; then\n"
                    "      printf '#!/bin/sh\\nprintf binary-stdlib-ok\\n' > \"$output\"\n"
                    "      /bin/chmod +x \"$output\"\n"
                    "    else : > \"$output\"; fi ;;\n"
                    "  run) printf binary-stdlib-ok ;;\n"
                    "  *) exit 2 ;;\n"
                    "esac\n"
                )
            binary.chmod(0o755)
            runner = stage / "bin/vj-run"
            runner.write_bytes(b"\xcf\xfa\xed\xfe")
            runner.chmod(0o755)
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
        result = self.run_stage_check(CONTENT, metadata=VERSION, cli=VERSION, directory_version="v1.0.0-beta.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("bundle directory name does not match VERSION", result.stderr)

    def test_target_smoke_rejects_stale_cli(self):
        result = self.run_stage_check(SMOKE, metadata=VERSION, cli="v1.0.0-beta.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("CLI version does not match VERSION", result.stderr)

    def test_matching_version_satisfies_packaging(self):
        result = self.run_stage_check(CONTENT, metadata=VERSION, cli=VERSION)
        self.assertEqual(result.returncode, 0, result.stderr)

    @unittest.skipUnless(platform.system() in ("Darwin", "Linux"), "native release host")
    def test_matching_version_satisfies_target_smoke(self):
        result = self.run_stage_check(SMOKE, metadata=VERSION, cli=VERSION)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_extracted_archive_rejects_stale_cli(self):
        result = self.run_stage_check(ARCHIVE_SMOKE, metadata=VERSION, cli="v1.0.0-beta.1")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("archive CLI version does not match VERSION", result.stderr)

    def test_matching_version_satisfies_extracted_archive(self):
        result = self.run_stage_check(ARCHIVE_SMOKE, metadata=VERSION, cli=VERSION)
        self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
