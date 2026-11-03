"""Maintenance exclusion must interoperate with real build admission."""
from pathlib import Path
import fcntl
import hashlib
import importlib.util
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
LIB = ROOT/'scripts/lib/maintenance'
SPEC = importlib.util.spec_from_file_location('repository_lock',LIB/'repository_lock.py')
module = importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(module)


class RepositoryLockTest(unittest.TestCase):
    def test_invalid_deadline_rejected(self):
        for value in [0,-1,float('inf'),float('nan')]:
            with self.assertRaises(ValueError),module.repository_lock(ROOT,value):pass

    def test_existing_build_lock_protocol_blocks_maintenance(self):
        with tempfile.TemporaryDirectory() as temporary,patch.dict(os.environ,{'VJ_BUILD_LOCK_DIR':temporary}):
            root=Path(temporary).resolve();key=hashlib.sha256(str(root).encode()).hexdigest()[:16]
            with (root/f'vj-build-{key}.lock').open('a+') as held:
                fcntl.flock(held.fileno(),fcntl.LOCK_EX)
                with self.assertRaises(TimeoutError),module.repository_lock(root,.05):self.fail('overlapping owner')
            with module.repository_lock(root,.1):pass

    def test_build_capacity_failure_does_not_prevent_maintenance_exclusion(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary).resolve();env={'PATH':os.environ['PATH'],'VJ_BUILD_LOCK_DIR':str(root),'VJ_BUILD_MIN_FREE_KB':str(2**60),'VJ_BUILD_AUTO_PRUNE':'0','PYTHONDONTWRITEBYTECODE':'1'}
            result=subprocess.run([sys.executable,str(LIB/'with_vj_build_lock.py'),'--',sys.executable,'-c','raise SystemExit(91)'],cwd=root,env=env,capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,75,result.stderr)
            with patch.dict(os.environ,env),module.repository_lock(root,.1):
                (root/'maintenance-completed').write_text('verified')
            self.assertEqual((root/'maintenance-completed').read_text(),'verified')

    def test_live_space_stop_reports_and_records_its_cause(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary).resolve();receipt=root/'receipt.json'
            env={'PATH':os.environ['PATH'],'VJ_BUILD_LOCK_DIR':str(root),
                 'VJ_BUILD_MIN_FREE_KB':'0','VJ_BUILD_STOP_FREE_KB':str(2**60),
                 'VJ_BUILD_PROCESS_RECEIPT':str(receipt),'VJ_BUILD_AUTO_PRUNE':'0',
                 'PYTHONDONTWRITEBYTECODE':'1'}
            result=subprocess.run([sys.executable,str(LIB/'with_vj_build_lock.py'),'--',sys.executable,'-c','import time;time.sleep(5)'],cwd=root,env=env,capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,75,result.stderr)
            self.assertIn('below stop watermark',result.stderr)
            state=json.loads(receipt.read_text())
            self.assertEqual(state['status'],'free-space-aborted')
            self.assertLess(state['availableFreeKB'],state['stopFreeKB'])
            self.assertTrue(state['childReaped'])
            self.assertTrue(state['processGroupExited'])

    def test_child_descriptor_retains_exclusion_until_child_reaped(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary).resolve();env={**os.environ,'VJ_BUILD_LOCK_DIR':str(root),'PYTHONPATH':str(LIB),'PYTHONDONTWRITEBYTECODE':'1'}
            child="import sys,time;from pathlib import Path;p=Path(sys.argv[1]);end=time.monotonic()+5\nwhile not p.exists() and time.monotonic()<end:time.sleep(.01)"
            host="from repository_lock import repository_lock\nfrom pathlib import Path\nimport subprocess,sys\nroot=Path(sys.argv[1])\nwith repository_lock(root) as lock:\n p=subprocess.Popen([sys.executable,'-c',sys.argv[2],str(root/'release')],pass_fds=(lock.fileno(),))\n(root/'host-closed').touch()\ntry:p.wait(timeout=7)\nfinally:\n if p.poll() is None:p.kill();p.wait()\n"
            process=subprocess.Popen([sys.executable,'-c',host,str(root),child],env=env,start_new_session=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
            try:
                deadline=time.monotonic()+3
                while not(root/'host-closed').exists() and time.monotonic()<deadline:time.sleep(.01)
                self.assertTrue((root/'host-closed').exists())
                with patch.dict(os.environ,env),self.assertRaises(TimeoutError),module.repository_lock(root,.05):self.fail('child lost exclusion')
                (root/'release').touch();out,err=process.communicate(timeout=10);self.assertEqual(process.returncode,0,err)
                with patch.dict(os.environ,env),module.repository_lock(root,.1):pass
            finally:
                if process.poll() is None:os.killpg(process.pid,signal.SIGKILL)
                process.communicate(timeout=5)


if __name__=='__main__':unittest.main()
