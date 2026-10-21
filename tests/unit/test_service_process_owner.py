"""Owned verification processes must settle even when their observer is interrupted."""
from pathlib import Path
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
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vj_service_correctness import Process


class Interrupted(BaseException):
    pass


class ProcessOwnerTests(unittest.TestCase):
    def test_interrupted_wait_retires_before_marking_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            process = Process(Path(temporary) / "product", [sys.executable, "-c", "import time; time.sleep(60)"], {})
            wait = process.process.wait
            first = True

            def interrupted_wait(*args, **kwargs):
                nonlocal first
                if first:
                    first = False
                    raise Interrupted("observer interrupted")
                return wait(*args, **kwargs)

            try:
                with patch.object(process.process, "wait", interrupted_wait):
                    with self.assertRaises(Interrupted):
                        process.finish(30)
                self.assertIsNotNone(process.process.poll(), "observer orphaned its owned process")
                self.assertTrue(process.closed)
                receipt = json.loads((process.directory / "exit.json").read_text())
                self.assertTrue(receipt["childReaped"])
                self.assertTrue(receipt["processGroupExited"])
                self.assertIn("Interrupted", receipt["interrupted"])
            finally:
                if process.process.poll() is None:
                    os.killpg(process.process.pid, signal.SIGKILL)
                    wait(timeout=5)
                process.stdout.close()
                process.stderr.close()

    def test_explicit_nonzero_status_and_default_rejection(self):
        with tempfile.TemporaryDirectory() as temporary:
            command = [sys.executable, "-c", "raise SystemExit(7)"]
            with Process(Path(temporary) / "expected", command, {}) as expected:
                expected.finish(10, expected_exit=7)
            with self.assertRaises(RuntimeError):
                with Process(Path(temporary) / "unexpected", command, {}) as unexpected:
                    unexpected.finish(10)

    def test_real_retirement_signal_unwinds_wait_and_reaps_product(self):
        for requested in (signal.SIGTERM, signal.SIGHUP):
            with self.subTest(signal=requested), tempfile.TemporaryDirectory() as temporary:
                directory = Path(temporary)
                code = '''from pathlib import Path
import signal,sys
sys.path.insert(0,sys.argv[1])
from check_vj_service_correctness import Process
from check_vjblog_worker_ownership import interrupted
for name in (signal.SIGTERM,signal.SIGHUP):signal.signal(name,interrupted)
root=Path(sys.argv[2])
with Process(root/'product',[sys.executable,'-c','import time;time.sleep(60)'],{}) as product:
 (root/'ready').write_text('ready')
 product.finish(30)
'''
                observer = subprocess.Popen([sys.executable, "-B", "-c", code,
                                             str(ROOT / "scripts/checks/product"), str(directory)],
                                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                product_pid = None
                try:
                    deadline = time.monotonic() + 5
                    while not (directory / "ready").exists():
                        self.assertIsNone(observer.poll())
                        self.assertLess(time.monotonic(), deadline)
                        time.sleep(0.01)
                    product_pid = json.loads((directory / "product/command.json").read_text())["pid"]
                    time.sleep(0.03)
                    observer.send_signal(requested)
                    self.assertNotEqual(observer.wait(timeout=15), 0)
                    receipt = json.loads((directory / "product/exit.json").read_text())
                    self.assertTrue(receipt["childReaped"])
                    self.assertTrue(receipt["processGroupExited"])
                    self.assertIn("AcquisitionInterrupted", receipt["interrupted"])
                finally:
                    if observer.poll() is None:
                        observer.kill()
                    observer.wait(timeout=5)
                    if product_pid is not None:
                        try:
                            os.killpg(product_pid, signal.SIGKILL)
                        except ProcessLookupError:
                            pass


if __name__ == "__main__":
    unittest.main()
