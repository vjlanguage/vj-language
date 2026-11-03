"""The installed checked package covers every publicly shipped module."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "stdlib_package", ROOT / "scripts/build/release/build_stdlib_package.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class StdlibInventoryTests(unittest.TestCase):
    def test_current_public_modules_include_previously_missing_bytes(self):
        modules = MODULE.public_modules(ROOT / "engine/stdlib/std")
        self.assertIn("bytes", modules)
        self.assertIn("datetime", modules)
        self.assertIn("url", modules)

    def test_manifest_change_is_consumed_without_a_second_list(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            manifest = root / "manifest.sh"
            for name in ("bytes", "futureModule"):
                (root / (name + ".vj")).write_text("func main() {}\n")
            manifest.write_text("release_public_stdlib_files=(std/bytes.vj std/futureModule.vj)\n")
            self.assertEqual(MODULE.public_modules(root, manifest), ("bytes", "futureModule"))

    def test_missing_duplicate_and_external_entries_reject(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "bytes.vj").write_text("")
            manifest = root / "manifest.sh"
            for entries in ("std/missing.vj", "std/bytes.vj std/bytes.vj",
                            "../bytes.vj", ""):
                with self.subTest(entries=entries):
                    manifest.write_text("release_public_stdlib_files=(" + entries + ")\n")
                    with self.assertRaises(ValueError):
                        MODULE.public_modules(root, manifest)


if __name__ == "__main__":
    unittest.main()
