"""Project include bytes and namespace changes must invalidate aggregate inputs."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "cpp_header_inputs", ROOT / "scripts/build/tooling/cpp_header_inputs.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class HeaderInputTests(unittest.TestCase):
    def test_namespace_changes_only_for_lookup_changes(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "value.h"
            path.write_text("one")
            before = MODULE.identities([root])
            path.write_text("two")
            changed = MODULE.identities([root])
            self.assertNotEqual(before[0], changed[0])
            self.assertEqual(before[1], changed[1])
            (root / "shadow.h").write_text("two")
            self.assertNotEqual(changed[1], MODULE.identities([root])[1])

    def test_relocatable_stable_bytes_and_unused_header_change(self):
        with tempfile.TemporaryDirectory() as directory:
            roots = [Path(directory) / name for name in ("first", "second")]
            for root in roots:
                root.mkdir()
                (root / "value.h").write_text("#define VALUE 1\n")
            before = MODULE.fingerprint([roots[0]])
            self.assertEqual(before, MODULE.fingerprint([roots[0]]))
            self.assertEqual(before, MODULE.fingerprint([roots[1]]))
            (roots[0] / "value.h").write_text("#define VALUE 2\n")
            self.assertNotEqual(before, MODULE.fingerprint([roots[0]]))

    def test_shadow_add_remove_and_nonstandard_extension(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            original = MODULE.fingerprint([root])
            path = root / "noExtension"
            path.write_text("value")
            added = MODULE.fingerprint([root])
            self.assertNotEqual(original, added)
            path.write_text("other")
            self.assertNotEqual(added, MODULE.fingerprint([root]))
            path.unlink()
            self.assertEqual(original, MODULE.fingerprint([root]))

    def test_symlink_referent_and_retarget(self):
        with tempfile.TemporaryDirectory() as directory:
            parent = Path(directory)
            root = parent / "include"
            root.mkdir()
            first, second = parent / "first.h", parent / "second.h"
            first.write_text("one")
            second.write_text("one")
            link = root / "value.h"
            link.symlink_to("../first.h")
            before = MODULE.fingerprint([root])
            first.write_text("two")
            self.assertNotEqual(before, MODULE.fingerprint([root]))
            first.write_text("one")
            link.unlink()
            link.symlink_to("../second.h")
            self.assertNotEqual(before, MODULE.fingerprint([root]))

    def test_missing_root_and_directory_cycle(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "include"
            missing = MODULE.fingerprint([root])
            root.mkdir()
            self.assertNotEqual(missing, MODULE.fingerprint([root]))
            (root / "cycle").symlink_to(".")
            cycle = MODULE.fingerprint([root])
            self.assertEqual(cycle, MODULE.fingerprint([root]))
            (root / "value.h").write_text("reachable through cycle")
            self.assertNotEqual(cycle, MODULE.fingerprint([root]))

    def test_symlink_cycles_have_explicit_stable_identity(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            link = root / "value.h"
            link.symlink_to("value.h")
            cycle = MODULE.fingerprint([root])
            self.assertEqual(cycle, MODULE.fingerprint([root]))
            link.unlink()
            link.symlink_to("other.h")
            (root / "other.h").symlink_to("value.h")
            self.assertNotEqual(cycle, MODULE.fingerprint([root]))


if __name__ == "__main__":
    unittest.main()
