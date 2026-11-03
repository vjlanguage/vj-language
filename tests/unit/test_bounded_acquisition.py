"""Check explicit environment and Linux process retirement for acquisition owners."""
import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[2] / "scripts/lib/maintenance/bounded_acquisition.py"
SPEC = importlib.util.spec_from_file_location("bounded_acquisition", SOURCE)
owner = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(owner)


class BoundedAcquisitionTest(unittest.TestCase):
    def test_accounting_file_is_rejected_before_launch(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(owner.subprocess,'Popen') as launch:
            root=Path(directory);file=root/'not-directory';file.touch()
            with self.assertRaises(ValueError):
                owner.run_owned('invalid-root',[sys.executable],{},evidence_root=root,budget_bytes=67108864,timeout_seconds=1,accounting_roots=(file,))
            launch.assert_not_called()

    @unittest.skipUnless(sys.platform=='linux','requires Linux pidfd and subreaper')
    def test_extra_root_prelaunch_storage_stop(self):
        with tempfile.TemporaryDirectory() as directory,patch.object(owner.subprocess,'Popen') as launch:
            root=Path(directory);evidence=root/'evidence';extra=root/'extra';evidence.mkdir();extra.mkdir()
            with(extra/'large').open('wb')as stream:stream.truncate(33*1024*1024)
            with self.assertRaisesRegex(RuntimeError,'budget rejected'):
                owner.run_owned('external-preflight',[sys.executable],{},evidence_root=evidence,budget_bytes=67108864,timeout_seconds=1,accounting_roots=(extra,))
            launch.assert_not_called()

    @unittest.skipUnless(sys.platform=='linux','requires Linux pidfd and subreaper')
    def test_extra_root_fast_write_cannot_bypass_final_stop(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);evidence=root/'evidence';extra=root/'extra';evidence.mkdir();extra.mkdir()
            code="from pathlib import Path;import sys\nwith Path(sys.argv[1]).open('wb')as stream:stream.truncate(33*1024*1024)"
            with self.assertRaisesRegex(RuntimeError,'budget stop'):
                owner.run_owned('external-final',[sys.executable,'-c',code,str(extra/'large')],{},evidence_root=evidence,budget_bytes=67108864,timeout_seconds=5,accounting_roots=(extra,))
            self.assertFalse((evidence/'role-external-final-retirement.json').exists())

    @unittest.skipUnless(sys.platform=='linux','requires Linux pidfd and subreaper')
    def test_overlapping_roots_share_inode_accounting_and_explicit_cwd(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);evidence=root/'evidence';extra=root/'extra';nested=extra/'nested';evidence.mkdir();nested.mkdir(parents=True)
            with(evidence/'large').open('wb')as stream:stream.truncate(17*1024*1024)
            os.link(evidence/'large',nested/'same-inode')
            code="from pathlib import Path;import os,sys;Path(sys.argv[1]).write_text(os.getcwd())"
            owner.run_owned('overlap',[sys.executable,'-c',code,str(evidence/'cwd')],{},evidence_root=evidence,budget_bytes=67108864,timeout_seconds=5,accounting_roots=(extra,nested),working_directory=nested)
            self.assertEqual((evidence/'cwd').read_text(),str(nested.resolve()))
            self.assertEqual(json.loads((evidence/'role-overlap-retirement.json').read_text())['exit'],0)

    def test_invalid_contract_never_launches(self):
        for role, quota, deadline in (("../escape", 67108864, 1), ("valid", 1, 1),
                                      ("valid", 67108864, 0), ("valid", 67108864, float("nan"))):
            with patch.object(owner.subprocess, "Popen") as launch:
                with self.assertRaises(ValueError):
                    owner.run_owned(role, [sys.executable], {}, evidence_root=Path.cwd(),
                                    budget_bytes=quota, timeout_seconds=deadline)
                launch.assert_not_called()

    @unittest.skipUnless(sys.platform == "linux", "requires Linux pidfd and subreaper")
    def test_only_declared_environment_reaches_child(self):
        # This isolated unit-test directory has a 64 MiB quota and is retired
        # after the child and its recorded owner have completed.
        with tempfile.TemporaryDirectory(prefix="vj-linux-owner-env-") as directory:
            root = Path(directory)
            code = "import os;assert 'VJ_UNDECLARED_FIXTURE' not in os.environ;assert os.environ['VJ_DECLARED_FIXTURE']=='present'"
            with patch.dict(os.environ, {"VJ_UNDECLARED_FIXTURE": "fixture"}):
                owner.run_owned("environment", [sys.executable, "-c", code],
                                {"VJ_DECLARED_FIXTURE": "present"}, evidence_root=root,
                                budget_bytes=67108864, timeout_seconds=5)
            retirement = json.loads((root / "role-environment-retirement.json").read_text())
            self.assertEqual(retirement["exit"], 0)
            self.assertIs(retirement["childReaped"], True)
            self.assertIs(retirement["processGroupExited"], True)
            self.assertIs(retirement["forced"], False)

    @unittest.skipUnless(sys.platform == "linux", "requires Linux pidfd and subreaper")
    def test_whole_acquisition_deadline_is_bounded_and_not_success(self):
        with tempfile.TemporaryDirectory(prefix="vj-linux-owner-timeout-") as directory:
            root = Path(directory)
            with self.assertRaisesRegex(RuntimeError, "timed out"):
                owner.run_owned("deadline", [sys.executable, "-c", "import time;time.sleep(10)"],
                                {}, evidence_root=root, budget_bytes=67108864,
                                timeout_seconds=0.25)
            self.assertFalse((root / "role-deadline-retirement.json").exists())

    @unittest.skipUnless(sys.platform == "linux", "requires Linux pidfd and subreaper")
    def test_fast_final_report_cannot_bypass_storage_stop(self):
        with tempfile.TemporaryDirectory(prefix="vj-linux-owner-final-write-") as directory:
            root = Path(directory)
            code = "from pathlib import Path;import sys;Path(sys.argv[1]).write_bytes(bytes(33*1024*1024))"
            with self.assertRaisesRegex(RuntimeError, "budget stop"):
                owner.run_owned("final-write", [sys.executable, "-c", code, str(root / "report")],
                                {}, evidence_root=root, budget_bytes=67108864, timeout_seconds=5)
            self.assertFalse((root / "role-final-write-retirement.json").exists())

    @unittest.skipUnless(sys.platform == "linux", "requires Linux pidfd and subreaper")
    def test_exit_between_polls_cannot_bypass_deadline(self):
        with tempfile.TemporaryDirectory(prefix="vj-linux-owner-final-time-") as directory:
            root = Path(directory)
            with self.assertRaisesRegex(RuntimeError, "timed out"):
                owner.run_owned("final-time", [sys.executable, "-c", "import time;time.sleep(0.15)"],
                                {}, evidence_root=root, budget_bytes=67108864,
                                timeout_seconds=0.1)
            self.assertFalse((root / "role-final-time-retirement.json").exists())


if __name__ == "__main__":
    unittest.main()
