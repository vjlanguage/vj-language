"""Comparison launch requires current admission, not a historical green file."""
import hashlib
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import check_vj_complete_correctness_gate as prerequisite_checks
import correctness_admission as admission
import check_http_application_equivalence as http
import check_vjblog_application_equivalence as blog
import check_vjblog_worker_equivalence as worker


class AdmissionTests(unittest.TestCase):
    def test_explicit_module_admission_does_not_mutate_default(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate, default, module = root / 'gate.json', root / 'default.json', root / 'module.json'
            gate.write_text('{}')
            default.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'other target'}))
            module.write_text(json.dumps({'schema': 1, 'state': 'admitted', 'gate': str(gate.resolve()),
                                         'gateSha256': hashlib.sha256(gate.read_bytes()).hexdigest()}))
            with patch.object(admission, 'ADMISSION', default):
                admission.require_current_admission(gate, admission=module)
                with self.assertRaisesRegex(ValueError, 'other target'):
                    admission.require_current_admission(gate)
                gate.write_text('{"changed": true}')
                with self.assertRaisesRegex(ValueError, 'different gate'):
                    admission.require_current_admission(gate, admission=module)

    def test_blog_node_entry_rejects_candidate_bypass(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate = root / 'candidate.json'
            active = root / 'active.json'
            gate.write_text(json.dumps({
                'replacementCorrectnessGate': 'candidate-current-producer-correctness-acquisition',
                'performance': 'unknown',
                'nodeComparisons': 'correctness-only candidate acquisition',
            }))
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'candidate must not authorize Node'}))
            with patch.object(admission, 'ADMISSION', active), patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS': '1'}):
                with self.assertRaisesRegex(ValueError, 'candidate must not authorize Node'):
                    blog.require_current_admission(gate)

    def test_blog_candidate_mode_is_explicit_and_separate(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate = root / 'candidate.json'
            active = root / 'active.json'
            gate.write_text(json.dumps({
                'replacementCorrectnessGate': 'candidate-current-producer-correctness-acquisition',
                'performance': 'unknown',
                'nodeComparisons': 'correctness-only candidate acquisition',
            }))
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'candidate mode only'}))
            with patch.object(admission, 'ADMISSION', active), patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS': '1'}):
                with self.assertRaisesRegex(ValueError, 'candidate mode only'):
                    blog.require_current_admission(gate)
                with self.assertRaisesRegex(ValueError, "authenticated acquisition lease"):
                    admission.require_candidate_correctness(gate)

    def test_blog_candidate_flow_uses_candidate_admission_only_in_explicit_mode(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); runtime = root / 'runtime'; (runtime / 'data').mkdir(parents=True)
            import sqlite3
            sqlite3.connect(runtime / 'data/vjblog.db').close()
            gate = root / 'candidate.json'; active = root / 'active.json'
            gate.write_text(json.dumps({
                'replacementCorrectnessGate': 'candidate-current-producer-correctness-acquisition',
                'performance': 'unknown',
                'nodeComparisons': 'correctness-only candidate acquisition',
            }))
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'candidate flow only'}))
            with patch.object(admission, 'ADMISSION', active), patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS': '1'}), patch.object(blog, 'Process') as process:
                with self.assertRaisesRegex(ValueError, 'candidate flow only'):
                    blog.Flow('node', root / 'ordinary', runtime, root / 'binary', 'node', correctness_gate=gate)
                with self.assertRaisesRegex(ValueError, 'authenticated acquisition lease'):
                    blog.Flow('node', root / 'candidate', runtime, root / 'binary', 'node', correctness_gate=gate, candidate_mode=True)
                process.assert_not_called()

    def test_full_gate_cannot_bypass_revoked_admission(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); gate = root / 'gate.json'; active = root / 'active.json'
            gate.write_text(json.dumps({'status': 'passed-full-replacement-correctness', 'fullReplacementGate': True}))
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'gate': str(gate),
                                          'gateSha256': hashlib.sha256(gate.read_bytes()).hexdigest(),
                                          'producerSha256': '0' * 64}))
            with patch.object(admission, 'ADMISSION', active):
                with self.assertRaises(ValueError):
                    blog.qualify_gate(gate, Path('/nonexistent-vj'))

    def test_full_gate_rechecks_admitted_producer_identity(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); gate = root / 'gate.json'; active = root / 'active.json'; binary = root / 'vj'
            binary.write_bytes(b'current producer')
            gate.write_text(json.dumps({'status': 'passed-full-replacement-correctness', 'fullReplacementGate': True}))
            active.write_text(json.dumps({'schema': 1, 'state': 'admitted', 'gate': str(gate.resolve()),
                                          'gateSha256': hashlib.sha256(gate.read_bytes()).hexdigest(),
                                          'producerSha256': '0' * 64}))
            with patch.object(admission, 'ADMISSION', active):
                with self.assertRaisesRegex(ValueError, 'admitted producer'):
                    blog.qualify_gate(gate, binary)

    def test_candidate_lease_requires_current_predicate_replay_and_pins_gate(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); gate = root / 'prerequisite.json'; binary = root / 'vj'
            record = {'status':'passed-vj-complete-prerequisite', 'targetTriple':'x86_64-linux-gnu'}
            gate.write_text(json.dumps(record))
            owner = SimpleNamespace(verify_unchanged=Mock())
            with patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}), patch.object(admission, '_candidate_lease', None), patch.object(prerequisite_checks, 'authenticate_prerequisite', return_value=owner) as authenticate:
                with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)
                self.assertEqual(admission.qualify_gate(gate, binary, candidate_mode=True), record)
                authenticate.assert_called_once_with(gate.resolve(), binary, record['targetTriple'])
                owner.verify_unchanged.assert_called_once()
                admission.require_candidate_correctness(gate)
                other = root / 'other.json'; other.write_bytes(gate.read_bytes())
                with self.assertRaises(ValueError): admission.require_candidate_correctness(other)
                gate.write_text(json.dumps({**record,'changed':True}))
                with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)

    def test_failed_current_replay_revokes_earlier_candidate_lease(self):
        with tempfile.TemporaryDirectory() as temporary:
            gate = Path(temporary) / 'prerequisite.json'
            gate.write_text(json.dumps({'status':'passed-vj-complete-prerequisite','targetTriple':'x86_64-linux-gnu'}))
            with patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}), patch.object(admission, '_candidate_lease', admission._CandidateLease(gate.resolve(), hashlib.sha256(gate.read_bytes()).hexdigest())), patch.object(prerequisite_checks, 'authenticate_prerequisite', side_effect=ValueError('payload changed')):
                with self.assertRaisesRegex(ValueError,'payload changed'):
                    admission.qualify_gate(gate, Path('/fixture-vj'), candidate_mode=True)
                with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)

    def test_gate_change_during_replay_cannot_mint_lease(self):
        with tempfile.TemporaryDirectory() as temporary:
            gate = Path(temporary) / 'prerequisite.json'
            gate.write_text(json.dumps({'status':'passed-vj-complete-prerequisite','targetTriple':'x86_64-linux-gnu'}))
            owner = SimpleNamespace(verify_unchanged=lambda:gate.write_text('{}'))
            with patch.dict(os.environ, {'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}), patch.object(admission, '_candidate_lease', None), patch.object(prerequisite_checks, 'authenticate_prerequisite', return_value=owner):
                with self.assertRaisesRegex(ValueError,'changed during admission'):
                    admission.qualify_gate(gate, Path('/fixture-vj'), candidate_mode=True)
                with self.assertRaises(ValueError): admission.require_candidate_correctness(gate)

    def test_missing_and_suspended_record_deny_even_a_historical_passed_gate(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate, active = root / 'gate.json', root / 'active.json'
            gate.write_text(json.dumps({'replacementCorrectnessGate': 'passed-current-declared-contract'}))
            with patch.object(admission, 'ADMISSION', active):
                with self.assertRaises(ValueError): admission.require_current_admission(gate)
                active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'known counterexample'}))
                with self.assertRaisesRegex(ValueError, 'known counterexample'): admission.require_current_admission(gate)

    def test_current_admission_requires_exact_gate_path_and_bytes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate, active = root / 'gate.json', root / 'active.json'
            gate.write_text('{}')
            active.write_text(json.dumps({'schema': 1, 'state': 'admitted', 'gate': str(gate.resolve()), 'gateSha256': hashlib.sha256(gate.read_bytes()).hexdigest()}))
            with patch.object(admission, 'ADMISSION', active):
                admission.require_current_admission(gate)
                other = root / 'other.json'; other.write_bytes(gate.read_bytes())
                with self.assertRaises(ValueError): admission.require_current_admission(other)
                gate.write_text('{"modified":true}')
                with self.assertRaises(ValueError): admission.require_current_admission(gate)

    def test_suspension_blocks_both_entry_points_before_process_or_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            active = root / 'active.json'
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'counterexample'}))
            with patch.object(admission, 'ADMISSION', active), patch.object(http, 'Process') as process:
                output = root / 'output'
                with patch.object(sys, 'argv', ['checker', '--vj', str(root / 'binary'), '--correctness-gate', str(root / 'gate.json'), '--output', str(output)]):
                    with self.assertRaises(ValueError): http.main()
                with self.assertRaises(ValueError): blog.qualify_gate(root / 'gate.json', root / 'binary')
                with patch.object(sys, 'argv', ['checker', '--vj', str(root / 'binary'), '--correctness-gate', str(root / 'gate.json'), '--output', str(output)]):
                    with self.assertRaises(ValueError): blog.main()
                process.assert_not_called()
                self.assertFalse(output.exists())

    def test_revocation_after_entry_blocks_later_node_owner_and_cases(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate, active = root / 'gate.json', root / 'active.json'
            gate.write_text('{}')
            record = {'schema': 1, 'state': 'admitted', 'gate': str(gate.resolve()), 'gateSha256': hashlib.sha256(gate.read_bytes()).hexdigest()}
            active.write_text(json.dumps(record))
            with patch.object(admission, 'ADMISSION', active), patch.object(blog, 'Process') as process:
                admission.require_current_admission(gate)
                record['state'] = 'suspended'; active.write_text(json.dumps(record))
                with self.assertRaises(ValueError):
                    blog.Flow('node', root / 'process', root / 'runtime', root / 'binary', 'node', correctness_gate=gate)
                flow = object.__new__(blog.Flow)
                flow.owner, flow.correctness_gate = 'node', gate
                with self.assertRaises(ValueError): flow.step('next', 'GET', '/health', 200)
                process.assert_not_called()
                self.assertFalse((root / 'process').exists())

    def test_worker_rechecks_admission_before_each_node_process(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            active = root / 'active.json'
            active.write_text(json.dumps({'schema': 1, 'state': 'suspended', 'reason': 'revoked after VJ half'}))
            with patch.object(admission, 'ADMISSION', active), patch.object(worker, 'Process') as process:
                with self.assertRaises(ValueError):
                    worker.acquire_owner('node', root / 'worker', root / 'program', root / 'binary', root / 'node', root / 'seed', 'source', gate=root / 'gate.json')
                process.assert_not_called()


if __name__ == '__main__': unittest.main()
