"""Architecture and mount guards must reject foreign dependency trees."""
import importlib.util
from pathlib import Path
import unittest
from unittest.mock import Mock

SOURCE = Path(__file__).resolve().parents[2] / "scripts/maintenance/check_node_dependency_target.py"
SPEC = importlib.util.spec_from_file_location("node_dependency_target", SOURCE)
guard = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(guard)


class DependencyTargetTest(unittest.TestCase):
    def test_node_path_must_be_absolute(self):
        guard.require_absolute_node(Path('/opt/linux-x86_64/bin/node'))
        for name in ('node', './node', '../node'):
            with self.assertRaises(ValueError):
                guard.require_absolute_node(Path(name))

    def test_distinct_linux_instruction_sets(self):
        for target, machine in (("linux-x86_64", 62), ("linux-aarch64", 183)):
            header = b"\x7fELF\x02\x01" + bytes(12) + machine.to_bytes(2, "little")
            guard.verify_elf(header, target)
            other = "linux-aarch64" if machine == 62 else "linux-x86_64"
            with self.assertRaises(ValueError):
                guard.verify_elf(header, other)

    def test_foreign_format_and_truncated_header(self):
        for header in (b"\xcf\xfa\xed\xfe" + bytes(20), b"MZ" + bytes(20), b"\x7fELF"):
            with self.assertRaises(ValueError):
                guard.verify_elf(header, "linux-x86_64")

    def test_explicit_readonly_target_volume(self):
        row = {"Destination": "/app/node_modules", "Type": "volume", "Name": "x86", "RW": False}
        guard.verify_mount([row], "/app/node_modules", "x86")
        for changed in ({"RW": True}, {"Type": "bind"}, {"Name": "arm"}):
            with self.assertRaises(ValueError):
                guard.verify_mount([{**row, **changed}], "/app/node_modules", "x86")
        for rows in ([], [row, row], [row, {"Destination": "/app/node_modules/cmark-gfm", "Type": "bind"}]):
            with self.assertRaises(ValueError):
                guard.verify_mount(rows, "/app/node_modules", "x86")

    def test_foreign_node_or_active_addon_never_runs_probe(self):
        header = (b"\x7fELF\x02\x01" + bytes(12) + (62).to_bytes(2, "little")).hex()
        baseline = {"nodeSha256": "node", "lockSha256": "lock", "nodeHeader": header,
                    "native": {"binding.node": {"header": header}}}
        foreign = (b"\x7fELF\x02\x01" + bytes(12) + (183).to_bytes(2, "little")).hex()
        for change in ({"nodeHeader": foreign}, {"nodeSha256": "changed"},
                       {"native": {"binding.node": {"header": foreign}}}):
            probe = Mock()
            with self.assertRaises(ValueError):
                guard.probe_runtime({**baseline, **change}, "linux-x86_64", "node", "lock", "v24", probe)
            probe.assert_not_called()


if __name__ == "__main__":
    unittest.main()
