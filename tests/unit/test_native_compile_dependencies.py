"""Protect dependency acquisition against false selective-rebuild acceptance."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
sys.path.insert(0, str(ROOT / "scripts/build/tooling"))
from check_vj_native_compile_dependencies import changed_object_roles
from header_namespace import identity


class ObjectChangeTests(unittest.TestCase):
    def test_existing_object_rewrite_cannot_hide_behind_new_object(self):
        before = {"o/a/body-ab.o": (32, 1)}
        after = {"o/a/body-ab.o": (32, 2), "o/b/main-cd.o": (32, 2)}
        self.assertEqual(changed_object_roles(before, after), {"main", "body"})

    def test_removal_is_a_change(self):
        self.assertEqual(changed_object_roles({"o/a/body-ab.o": (32, 1)}, {}), {"body"})

    def test_unchanged_cache_is_empty(self):
        objects = {"o/a/body-ab.o": (32, 1)}
        self.assertEqual(changed_object_roles(objects, objects.copy()), set())


class NamespaceTests(unittest.TestCase):
    def test_names_change_identity_but_contents_do_not(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "include"
            absent = identity(root)
            root.mkdir()
            self.assertNotEqual(absent, identity(root))
            header = root / "optional.hpp"
            header.write_text("first")
            present = identity(root)
            header.write_text("second and longer")
            self.assertEqual(present, identity(root))
            header.unlink()
            self.assertNotEqual(present, identity(root))

    def test_external_symlink_lookup_and_cycles(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "include"
            external = Path(temporary) / "external"
            root.mkdir()
            external.mkdir()
            (root / "alias").symlink_to(external, target_is_directory=True)
            (external / "cycle").symlink_to(root, target_is_directory=True)
            before = identity(root)
            (external / "optional.hpp").write_text("header")
            self.assertNotEqual(before, identity(root))
            self.assertEqual(identity(root), identity(root))

    def test_symlink_retarget_changes_identity(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "a.hpp").write_text("a")
            (root / "b.hpp").write_text("b")
            link = root / "current.hpp"
            link.symlink_to("a.hpp")
            before = identity(root)
            link.unlink()
            link.symlink_to("b.hpp")
            self.assertNotEqual(before, identity(root))


if __name__ == "__main__":
    unittest.main()
