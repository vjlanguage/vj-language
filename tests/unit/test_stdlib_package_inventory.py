"""The installed checked package covers every publicly shipped module."""
import importlib.util
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "stdlib_package", ROOT / "scripts/build/release/build_stdlib_package.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class StdlibInventoryTests(unittest.TestCase):
    def test_build_uses_its_own_package_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary = root / "vj"
            binary.touch(mode=0o755)
            stdlib = root / "std"
            stdlib.mkdir()
            output = root / "output"
            output.mkdir()
            calls = []

            def build(command, *, cwd, env, check):
                self.assertEqual(env["VJ_PACKAGE_ALL_FUNCTIONS"], "1")
                self.assertNotIn("VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT", env)
                if not calls:
                    self.assertNotIn("VJ_BYTECODE_AGGREGATE_OUTPUT", env)
                    self.assertNotIn("VJ_STDLIB_SEMANTIC_PACK", env)
                else:
                    self.assertTrue(env["VJ_BYTECODE_AGGREGATE_OUTPUT"].endswith("/stdlib.vjp"))
                    self.assertTrue(env["VJ_STDLIB_SEMANTIC_PACK"].endswith("/stdlib.vjsi"))
                calls.append(command)
                Path(command[command.index("-o") + 1]).write_bytes(b"fixture")

            args = ["build_stdlib_package.py", "--binary", str(binary),
                    "--stdlib-root", str(stdlib), "--output-root", str(output)]
            with mock.patch.object(sys, "argv", args), mock.patch.dict(os.environ, {
                    "VJ_BYTECODE_AGGREGATE_OUTPUT": "stale.vjp", "VJ_STDLIB_SEMANTIC_PACK": "stale.vjsi",
                    "VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT": "stale"}), \
                    mock.patch.object(MODULE, "public_modules", return_value=("bytes",)), \
                    mock.patch.object(MODULE.subprocess, "run", side_effect=build):
                MODULE.main()
            self.assertEqual(len(calls), 2)
            self.assertTrue((output / "stdlib/stdlib.vjp").is_file())
            self.assertTrue((output / "stdlib/stdlib.vjsi").is_file())

    def test_cpp_product_tree_matches_release_module_inventory(self):
        stdlib = ROOT / "engine/vj/cpp/product/std"
        modules = MODULE.public_modules(stdlib)
        self.assertIn("bytes", modules)
        self.assertIn("datetime", modules)
        self.assertIn("url", modules)
        self.assertEqual(
            {file.name for file in stdlib.iterdir()},
            {name + ".vj" for name in modules} | {"array.vj"},
        )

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
