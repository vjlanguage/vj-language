"""Optimized Python and concurrent acquisitions must preserve retained packet bytes."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / 'scripts/lib/maintenance/evidence_request_inputs.py'
TARGET = 'x86_64-linux.5.10...6.19-gnu.2.31'
SPEC = importlib.util.spec_from_file_location('evidence_request_inputs', SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ImmutablePacketTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='packet-guard-', dir=ROOT / '.zig-cache')
        self.stage = Path(self.temporary.name)
        self.addCleanup(self.temporary.cleanup)
        self.sha = hashlib.sha256(b'same').hexdigest()
        self.write(self.stage / 'manifest.json', {'producer': {
            'sha256': 'a' * 64, 'identity': {'buildConfiguration': {'targetTriple': TARGET}}}})

    @staticmethod
    def write(path, data):
        path.write_text(json.dumps(data))

    def role(self, name, body=b'same', *, complete=True, target=TARGET):
        root = self.stage / name
        packet = root / 'request-inputs' / (self.sha + '.bin')
        packet.parent.mkdir(parents=True)
        packet.write_bytes(body)
        retirement = {'exit': 0, 'expectedExit': 0, 'forced': False, 'childReaped': True,
                      'processGroupExited': True, 'interrupted': None, 'retirementError': None}
        command = ['fixture-checker', str(root)]
        self.write(self.stage / (name + '-binding.json'), {
            'schema': 'vj.correctness-acquisition/v3', 'mode': 'acquired', 'exitCode': 0,
            'producerSha256': 'a' * 64, 'targetTriple': target, 'evidenceRoot': str(root),
            'command': command,
            'files': {packet.relative_to(root).as_posix(): self.sha},
            'retirement': retirement})
        self.write(self.stage / ('role-' + name + '-container-process.json'), {'command': command})
        self.write(self.stage / ('role-' + name + '-retirement.json'), retirement)
        if complete:
            self.write(self.stage / (name + '-command.json'),
                       {'command': ['fixture-host', name], 'exitCode': 0})
            MODULE.issue_ready(self.stage, name)
        return packet

    def run_guard(self, **kwargs):
        # -O removes Python assertions. Every safety check must still execute.
        return subprocess.run([sys.executable, '-O', str(SCRIPT), '--stage', str(self.stage)],
                              cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, **kwargs)

    def test_completed_packets_share_but_active_acquisition_is_untouched(self):
        first = self.role('source')
        second = self.role('program')
        active = self.role('active', b'evil', complete=False)
        inode = active.stat().st_ino
        result = self.run_guard()
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        self.assertEqual(json.loads(result.stdout)['eligibleInputs'], 2)
        self.assertTrue(os.path.samefile(first, second))
        self.assertEqual(active.read_bytes(), b'evil')
        self.assertEqual(active.stat().st_ino, inode)

    def test_mismatched_bytes_fail_before_replacement_under_optimized_python(self):
        first = self.role('source')
        second = self.role('program', b'evil')
        result = self.run_guard()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'packet bytes differ', result.stderr)
        self.assertEqual(first.read_bytes(), b'same')
        self.assertEqual(second.read_bytes(), b'evil')
        self.assertFalse(os.path.samefile(first, second))

    def test_tracked_input_guard_cannot_be_disabled(self):
        first, second = self.role('source'), self.role('program')
        tools = self.stage / 'tools'
        tools.mkdir()
        git = tools / 'git'
        git.write_text('#!/bin/sh\nprintf "tracked\\n"\n')
        git.chmod(0o700)
        result = self.run_guard(env={**os.environ, 'PATH': str(tools) + os.pathsep + os.environ['PATH']})
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'refuse to replace tracked', result.stderr)
        self.assertFalse(os.path.samefile(first, second))

    def test_cross_target_binding_is_rejected_before_any_replacement(self):
        first = self.role('source')
        second = self.role('program', target='aarch64-linux')
        result = self.run_guard()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'producer or target differs', result.stderr)
        self.assertFalse(os.path.samefile(first, second))

    def test_stale_binding_certificate_is_rejected(self):
        first, second = self.role('source'), self.role('program')
        path = self.stage / 'source-binding.json'
        binding = json.loads(path.read_text())
        binding['newAttempt'] = True
        self.write(path, binding)
        result = self.run_guard()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'retention proof or binding changed', result.stderr)
        self.assertFalse(os.path.samefile(first, second))

    def test_status_only_completion_is_not_retirement_proof(self):
        first, second = self.role('source'), self.role('program')
        completion = self.stage / 'source-command.json'
        self.write(completion, {'exitCode': 0})
        path = self.stage / 'source-retention-ready.json'
        ready = json.loads(path.read_text())
        ready['proofs']['completion']['sha256'] = MODULE.digest(completion)
        self.write(path, ready)
        result = self.run_guard()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'host completion lacks its acquisition command', result.stderr)
        self.assertFalse(os.path.samefile(first, second))

    def test_unrelated_owned_command_cannot_admit_a_binding(self):
        first, second = self.role('source'), self.role('program')
        process = self.stage / 'role-source-container-process.json'
        self.write(process, {'command': ['unrelated-acquisition']})
        path = self.stage / 'source-retention-ready.json'
        ready = json.loads(path.read_text())
        ready['proofs']['process']['sha256'] = MODULE.digest(process)
        self.write(path, ready)
        result = self.run_guard()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'owned acquisition command differs', result.stderr)
        self.assertFalse(os.path.samefile(first, second))


if __name__ == '__main__':
    unittest.main()
