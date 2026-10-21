"""SDK changes must invalidate host-link cache identity."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("sdk_identity", Path(__file__).resolve().parents[2] /
                                            "scripts/build/tooling/macos_sdk_identity.py")
M = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(M)


class SdkIdentityTests(unittest.TestCase):
    def test_missing_settings_and_empty_stubs_reject(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with self.assertRaises(ValueError):
                M.identity(root)
            (root / "SDKSettings.json").write_text("{}")
            with self.assertRaises(ValueError):
                M.identity(root)

    def test_stub_content_membership_and_settings_change_identity(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            settings = root / "SDKSettings.json"
            settings.write_text("{}")
            stub = root / "system.tbd"
            stub.write_text("first")
            first = M.identity(root)
            self.assertEqual(first, M.identity(root))
            stub.write_text("second")
            changed = M.identity(root)
            self.assertNotEqual(first, changed)
            extra = root / "other.tbd"
            extra.write_text("third")
            self.assertNotEqual(changed, M.identity(root))
            extra.unlink()
            self.assertEqual(changed, M.identity(root))
            settings.write_text('{"version":2}')
            self.assertNotEqual(changed, M.identity(root))

    def test_linked_directory_content_and_cycle_are_tracked(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            root = base / "SDK"
            root.mkdir()
            (root / "SDKSettings.json").write_text("{}")
            (root / "framework.tbd").write_text("regular")
            external = base / "shared"
            external.mkdir()
            stub = external / "libSystem.tbd"
            stub.write_text("first")
            (root / "lib").symlink_to(external, target_is_directory=True)
            (external / "cycle").symlink_to(root, target_is_directory=True)
            first = M.identity(root)
            self.assertEqual(first, M.identity(root))
            self.assertIn("lib/libSystem.tbd", first["files"])
            stub.write_text("second")
            self.assertNotEqual(first, M.identity(root))
            (external / "missing.tbd").symlink_to(external / "absent")
            with self.assertRaises(FileNotFoundError):
                M.identity(root)

    def test_sdk_symlink_switch_changes_identity(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ("one", "two"):
                sdk = root / name
                sdk.mkdir()
                (sdk / "SDKSettings.json").write_text("{}")
                (sdk / "system.tbd").write_text("same")
            selected = root / "Current.sdk"
            selected.symlink_to(root / "one", target_is_directory=True)
            first = M.identity(selected)
            selected.unlink()
            selected.symlink_to(root / "two", target_is_directory=True)
            self.assertNotEqual(first, M.identity(selected))


if __name__ == "__main__":
    unittest.main()
