#!/usr/bin/env python3
"""Verify detached build-group ownership, termination, and receipt preservation."""
import json
import fcntl
import hashlib
import os
from pathlib import Path
import signal
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock
import importlib.util

ROOT = Path(__file__).resolve().parents[3]
OWNER = ROOT / 'scripts/lib/maintenance/with_vj_build_lock.py'


class BuildProbeTest(unittest.TestCase):
    def setUp(self):
        spec = importlib.util.spec_from_file_location('build_owner_probe', OWNER)
        self.owner = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.owner)

    def test_absent_group_skips_global_scan(self):
        with mock.patch.object(self.owner.os, 'killpg', side_effect=ProcessLookupError), \
             mock.patch.object(self.owner.subprocess, 'run') as inspect:
            self.assertFalse(self.owner.group_alive(991, 3))
            inspect.assert_not_called()

    def test_probe_timeout_is_live_until_confirmed(self):
        timeout = subprocess.TimeoutExpired(['/bin/ps'], 1)
        completed = subprocess.CompletedProcess(['/bin/ps'], 0, stdout='')
        with mock.patch.object(self.owner.os, 'killpg'), \
             mock.patch.object(self.owner.subprocess, 'run', side_effect=[timeout, completed]):
            self.assertTrue(self.owner.group_alive(991, 3))
            self.assertFalse(self.owner.group_alive(991, 3))

    def test_permission_probe_requires_process_observation(self):
        for output, expected in [('991 S\n', True), ('991 Z\n', False), ('', False)]:
            with self.subTest(output=output), \
                 mock.patch.object(self.owner.os, 'killpg', side_effect=PermissionError), \
                 mock.patch.object(self.owner.subprocess, 'run', return_value=
                                   subprocess.CompletedProcess(['/bin/ps'], 0, stdout=output)):
                self.assertEqual(self.owner.group_alive(991, 3), expected)

    def test_signal_permission_failure_requires_retirement(self):
        with mock.patch.object(self.owner.os, 'killpg', side_effect=PermissionError), \
             mock.patch.object(self.owner, 'group_alive', return_value=False):
            self.owner.terminate_group(991, signal.SIGTERM)
        with mock.patch.object(self.owner.os, 'killpg', side_effect=PermissionError), \
             mock.patch.object(self.owner, 'group_alive', return_value=True):
            with self.assertRaises(PermissionError):
                self.owner.terminate_group(991, signal.SIGTERM)

    def test_ordinary_build_pruning_uses_target_cache_manager(self):
        for explicit in (None, '1'):
            with self.subTest(explicit=explicit), \
                 mock.patch.dict(self.owner.os.environ,
                                 {'VJ_BUILD_AUTO_PRUNE': '1'}, clear=True), \
                 mock.patch.object(self.owner.subprocess, 'run') as run:
                if explicit is not None:
                    self.owner.os.environ['VJ_DEV_PRUNE_ZIG_CACHE'] = explicit
                self.owner.auto_prune(str(ROOT), prune_zig_cache=True)
                guard_env = run.call_args.kwargs['env']
                self.assertNotIn('VJ_DEV_PRUNE_ZIG_CACHE', guard_env)


class BuildOwnershipTest(unittest.TestCase):
    def environment(self, root):
        return {'PATH': '/usr/bin:/bin', 'VJ_BUILD_AUTO_PRUNE': '0',
                'VJ_BUILD_MIN_FREE_KB': '0', 'VJ_BUILD_STOP_FREE_KB': '0',
                'VJ_BUILD_NICE': '0', 'VJ_BUILD_LOCK_DIR': str(root),
                'VJ_BUILD_PROCESS_RECEIPT': str(root / 'owner.json')}

    def cleanup_fixture_group(self, root):
        path = root / 'owner.json'
        if not path.exists():
            return
        try:
            value = json.loads(path.read_text())
        except json.JSONDecodeError:
            return
        if not isinstance(value, dict):
            return
        group = value.get('childPgid')
        if value.get('schema') != 'vj-build-process/v1' or value.get('root') != str(root.resolve()) or value.get('processGroupExited') is True:
            return
        if isinstance(group, int) and group > 1 and group == value.get('childPid'):
            try:
                os.killpg(group, signal.SIGKILL)
            except ProcessLookupError:
                pass

    def invoke(self, arguments, root, environment, timeout=20):
        process = subprocess.Popen(arguments, cwd=root, env=environment, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, text=True, start_new_session=True)
        try:
            stdout, stderr = process.communicate(timeout=timeout)
            return subprocess.CompletedProcess(arguments, process.returncode, stdout, stderr)
        finally:
            try:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGKILL)
            finally:
                # The detached child can hold inherited pipes open. Retire it
                # before draining, even when outer cleanup itself fails.
                self.cleanup_fixture_group(root)
            if process.poll() is None:
                process.communicate(timeout=5)

    def check_receipt(self, root):
        value = json.loads((root / 'owner.json').read_text())
        self.assertTrue(value['childReaped'])
        self.assertTrue(value['processGroupExited'])
        state = subprocess.run(['/bin/ps', '-axo', 'pgid=,stat='], capture_output=True,
                               text=True, check=True, timeout=3)
        self.assertFalse(any(parts[0] == str(value['childPgid']) and not parts[1].startswith('Z')
                             for line in state.stdout.splitlines() if len(parts := line.split()) == 2))
        return value

    def test_success_retires_children_after_leader_exits(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            script = 'import subprocess, sys; subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])'
            result = self.invoke([sys.executable, str(OWNER), '--', sys.executable, '-c', script],
                                 root, self.environment(root))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.check_receipt(root)

    def test_timeout_retires_detached_group(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            env = self.environment(root)
            env['VJ_BUILD_TIMEOUT_SECONDS'] = '.1'
            result = self.invoke([sys.executable, str(OWNER), '--', sys.executable, '-c', 'import time; time.sleep(30)'],
                                 root, env)
            self.assertEqual(result.returncode, 124, result.stderr)
            self.assertEqual(self.check_receipt(root)['status'], 'timed-out')

    def test_term_retires_detached_group(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            process = subprocess.Popen([sys.executable, str(OWNER), '--', sys.executable, '-c', 'import time; time.sleep(30)'],
                                       cwd=root, env=self.environment(root), stdout=subprocess.PIPE,
                                       stderr=subprocess.PIPE, text=True, start_new_session=True)
            try:
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    if (root / 'owner.json').exists() and 'childPid' in json.loads((root / 'owner.json').read_text()):
                        break
                    time.sleep(.02)
                else:
                    self.fail('owner did not publish child ownership')
                process.send_signal(signal.SIGTERM)
                stdout, stderr = process.communicate(timeout=20)
                self.assertEqual(process.returncode, 143, stderr)
                self.check_receipt(root)
            finally:
                try:
                    if process.poll() is None:
                        os.killpg(process.pid, signal.SIGKILL)
                finally:
                    self.cleanup_fixture_group(root)
                if process.poll() is None:
                    process.communicate(timeout=5)

    def test_parent_exit_retires_detached_group(self):
        for signum in (signal.SIGTERM, signal.SIGKILL):
            with self.subTest(signum=signum), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                child = 'import subprocess,sys,time; from pathlib import Path; p=subprocess.Popen([sys.executable,"-c","import time; time.sleep(30)"]); Path("descendant.pid").write_text(str(p.pid)); time.sleep(30)'
                self.check_parent_exit(root, signum, child, False)

    def test_parent_exit_cancels_lock_wait_without_launch(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            key = hashlib.sha256(str(root.resolve()).encode()).hexdigest()[:16]
            with (root / f'vj-build-{key}.lock').open('a+') as lock:
                fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
                self.check_parent_exit(root, signal.SIGKILL, 'raise SystemExit(91)', True)

    def test_canonical_entry_parent_exit_retires_detached_group(self):
        for signum in (signal.SIGTERM, signal.SIGKILL):
            with self.subTest(signum=signum), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                # Preserve the real launcher's bytes and relative layout. The
                # dependency and compiler fixtures only make a sleeping process
                # tree; this test does not qualify a compiler or product build.
                for relative in ('scripts/maintenance/vj_build.sh',
                                 'scripts/maintenance/vj_build_cache_env.py',
                                 'scripts/env/env_file.py',
                                 'scripts/maintenance/resolve_vj_build_cache.py',
                                 'scripts/lib/maintenance/with_vj_build_lock.py'):
                    target = root / relative
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(ROOT / relative, target)
                helper = root / 'scripts/build/dependencies/ensure_uwebsockets_output_query.py'
                helper.parent.mkdir(parents=True, exist_ok=True)
                helper.write_text('import os,sys; os.execvp(sys.argv[2], sys.argv[2:])\n')
                compiler = root / 'compiler-fixture'
                compiler.write_text('#!' + sys.executable + '\n'
                    'import subprocess,sys,time\nfrom pathlib import Path\n'
                    'if len(sys.argv) > 1 and sys.argv[1] == "env":\n'
                    ' print(\'.target = "aarch64-macos-none",\')\n'
                    'elif len(sys.argv) > 1 and sys.argv[1] == "version":\n'
                    ' print("0.14.1")\n'
                    'else:\n'
                    ' p=subprocess.Popen([sys.executable,"-c","import time; time.sleep(30)"])\n'
                    ' Path("descendant.pid").write_text(str(p.pid))\n'
                    ' time.sleep(30)\n')
                compiler.chmod(0o755)
                environment = self.environment(root)
                environment['ZIG'] = str(compiler)
                self.check_parent_exit(root, signum, '', False,
                    command=['/bin/bash', str(root / 'scripts/maintenance/vj_build.sh')],
                    environment=environment)

    def check_parent_exit(self, root, signum, child, waiting, command=None, environment=None):
        launcher = ('import subprocess,sys,time; '
                    'subprocess.Popen(sys.argv[1:]); time.sleep(30)')
        command = command if command is not None else [sys.executable, str(OWNER),
                                                       '--', sys.executable, '-c', child]
        process = subprocess.Popen([sys.executable, '-c', launcher, *command],
                                   cwd=root, env=environment if environment is not None else self.environment(root),
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                   start_new_session=True)
        receipt = root / 'owner.json'
        try:
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                if receipt.exists():
                    try:
                        value = json.loads(receipt.read_text())
                    except json.JSONDecodeError:
                        time.sleep(.02)
                        continue
                    if waiting or ('childPid' in value and (root / 'descendant.pid').exists()):
                        break
                time.sleep(.02)
            else:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                stdout, stderr = process.communicate(timeout=5)
                self.fail('guard did not publish its ownership handshake; '
                          f'stdout={stdout!r}, stderr={stderr!r}')
            self.assertEqual(value['parentPid'], process.pid)
            process.send_signal(signum)  # Terminate only the driver, not its process group.
            _, stderr = process.communicate(timeout=20)
            value = json.loads(receipt.read_text())
            self.assertEqual(value['status'], 'parent-exited-before-launch' if waiting else 'parent-exited', stderr)
            if waiting:
                self.assertNotIn('childPid', value)
            else:
                self.check_receipt(root)
        finally:
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            self.cleanup_fixture_group(root)
            if process.poll() is None:
                process.communicate(timeout=5)

    def test_existing_receipt_is_preserved(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / 'owner.json').write_text('retained evidence')
            result = subprocess.run([sys.executable, str(OWNER), '--', sys.executable, '-c', 'raise SystemExit(91)'],
                                    cwd=root, env=self.environment(root), capture_output=True, text=True, timeout=5)
            self.assertEqual(result.returncode, 2)
            self.assertEqual((root / 'owner.json').read_text(), 'retained evidence')


if __name__ == '__main__':
    unittest.main()
