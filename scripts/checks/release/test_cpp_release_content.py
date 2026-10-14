#!/usr/bin/env python3
"""Verify the C++ runtime content contract independently of product execution."""

import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location(
    "cpp_release_content", ROOT / "scripts/build/release/cpp_release_content.py",
)
content = importlib.util.module_from_spec(spec)
spec.loader.exec_module(content)


class ContentContractTest(unittest.TestCase):
    def fixture(self, root, contract):
        for record in contract["files"]:
            path = root / record["source"]
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"selected-product-test-content\n")
            if record["role"] == "executable":
                path.chmod(0o700)

    def test_every_strategy_target_and_layout(self):
        for solution in content.SOLUTIONS:
            for target in content.TARGETS:
                for layout in ("installed", "release"):
                    with self.subTest(solution=solution, target=target, layout=layout):
                        contract = content.content_contract(solution, target, layout)
                        files = contract["files"]
                        providers = [r for r in files if r["role"] == "compiler-provider"]
                        self.assertEqual(providers, [])
                        self.assertEqual(len(files), 2 + len(content.STDLIB_FILES) + len(providers))
                        self.assertEqual(len({r["destination"] for r in files}), len(files))
                        with tempfile.TemporaryDirectory() as temporary:
                            root = Path(temporary)
                            self.fixture(root, contract)
                            inspected = content.inspect_content(root, contract)
                            self.assertEqual(inspected["status"], "required-content-present")
                            self.assertTrue(all(len(r["sha256"]) == 64 for r in inspected["files"]))

    def test_inventory_matches_owned_stdlib(self):
        expected = {f"std/{name}" for name in content.STDLIB_FILES}
        actual = {p.relative_to(ROOT / "engine/stdlib").as_posix()
                  for p in (ROOT / "engine/stdlib").rglob("*.vj")}
        self.assertEqual(expected, actual)

    def test_missing_extra_escape_permissions_and_cli_mismatch(self):
        contract = content.content_contract("component-runtime", "macos-aarch64", "installed")
        for failure in ("missing", "extra", "escape", "permissions", "cli-mismatch", "stdlib-link"):
            with self.subTest(failure=failure), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary) / "product"
                self.fixture(root, contract)
                if failure == "missing":
                    (root / "bin/vj").unlink()
                elif failure == "extra":
                    (root / "cpp-runtime/stdlib/std/undeclared.vj").write_text("unexpected")
                elif failure == "escape":
                    outside = Path(temporary) / "outside"
                    outside.write_text("outside")
                    (root / "bin/vj").unlink()
                    (root / "bin/vj-server").symlink_to(outside)
                elif failure == "permissions":
                    (root / "bin/vj").chmod(0o600)
                elif failure == "cli-mismatch":
                    (root / "bin/vj-compiler").write_text("different CLI")
                else:
                    (root / "cpp-runtime/stdlib/std/link.vj").symlink_to("db.vj")
                with self.assertRaises((ValueError, OSError)):
                    content.inspect_content(root, contract)

    def test_invalid_selection(self):
        for solution, target, layout in (("legacy", "macos-aarch64", "installed"),
                                         ("component-runtime", "unknown", "installed"),
                                         ("component-runtime", "macos-aarch64", "search")):
            with self.assertRaises(ValueError):
                content.content_contract(solution, target, layout)


if __name__ == "__main__":
    unittest.main()
