"""Portable concurrency admission binds actual source, SDK and target identities."""
from pathlib import Path
import hashlib
import json
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import check_blog_concurrency_correctness as checker
import check_vj_full_replacement_correctness_gate as full


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def elf(path, machine=183):
    header = bytearray(20)
    header[:6] = b'\x7fELF\x02\x01'
    header[18:20] = machine.to_bytes(2, 'little')
    path.write_bytes(header)


class ConcurrencyAdmissionTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve() / 'packet'
        self.root.mkdir()
        self.path = self.root / 'state.json'
        self.path.write_text('{}')
        self.inventory = {'state.json': {'sha256': digest(self.path), 'bytes': 2}}
        self.owner = SimpleNamespace(manifest={}, reference=lambda value: self.inventory,
            track=lambda path, expected: None, track_link=lambda path, expected, **kwargs: None,
            track_input_tree=lambda root, expected: None, payloads=[])
        self.reference = {'root': str(self.root), 'inventory': {'path': 'inventory', 'sha256': 'fixture'},
                          'contract': {'path': 'contract', 'sha256': 'fixture'}}

    def test_full_gate_requires_stress_before_replaying_paired_modules(self):
        prior = {'schema': 'vj-current-correctness-gate/v3',
            'status': 'passed-vj-complete-prerequisite', 'fullReplacementGate': False,
            'nodeComparisons': 'not run', 'producerSha256': 'current', 'targetTriple': 'native',
            'evidenceManifestSha256': 'pinned-manifest', 'checks': {}}
        self.owner.producer_sha256 = 'current'
        self.owner.target = 'native'
        self.owner.binary = self.root / 'vj'
        self.owner.cohort = lambda name: SimpleNamespace(root=self.root, read=lambda name: prior)
        authenticated = SimpleNamespace(source_root=None, manifest_sha256='pinned-manifest')
        with patch.object(full.prerequisite_checks, 'authenticate_prerequisite', return_value=authenticated), \
             patch.object(full, 'bind_prerequisite_inputs'), patch.object(full.http_replay, 'check') as http:
            with self.assertRaisesRegex(ValueError, 'required Blog concurrency'):
                full.check(self.owner)
            http.assert_not_called()

    def test_full_gate_cannot_reuse_prerequisite_from_old_verifiers(self):
        prior = {'schema': 'vj-current-correctness-gate/v3',
            'status': 'passed-vj-complete-prerequisite', 'fullReplacementGate': False,
            'nodeComparisons': 'not run', 'producerSha256': 'current', 'targetTriple': 'native'}
        self.owner.producer_sha256 = 'current'
        self.owner.target = 'native'
        self.owner.binary = self.root / 'vj'
        self.owner.cohort = lambda name: SimpleNamespace(root=self.root, read=lambda name: prior)
        with patch.object(full.concurrency_checks, 'check', return_value={}), \
             patch.object(full.prerequisite_checks, 'authenticate_prerequisite',
                          side_effect=ValueError('verifier identity changed')) as authenticate:
            with self.assertRaisesRegex(ValueError, 'verifier identity changed'):
                full.check(self.owner)
        authenticate.assert_called_once_with(self.root / 'gate.json', self.owner.binary, 'native')

    def test_exact_payload_member_set_is_retained(self):
        self.assertEqual(checker.authenticate_payload(self.owner, self.reference), self.root)
        self.assertEqual(self.owner.payloads, [(self.root, {'state.json'})])

    def test_separate_profiles_require_disjoint_exact_inventories(self):
        parent = self.root.parent
        inventories = {}
        profiles = {}
        for name in checker.PROFILES:
            root = parent / name
            root.mkdir()
            path = root / 'result.json'
            path.write_text(name)
            inventories[name] = {'result.json': {'sha256': digest(path), 'bytes': path.stat().st_size}}
            profiles[name] = {'root': str(root), 'inventory': name}
        self.owner.reference = lambda key: inventories[key]
        reference = {'profilePayloads': profiles, 'contract': self.reference['contract']}
        roots = checker.authenticate_profile_payloads(self.owner, reference, self.root)
        self.assertEqual(set(roots), set(checker.PROFILES))
        (roots['post-edit'] / 'result.json').write_text('tampered')
        with self.assertRaisesRegex(ValueError, 'size differs|bytes differ'):
            checker.authenticate_profile_payloads(self.owner, reference, self.root)

    def test_profile_roots_cannot_overlap_or_be_missing(self):
        inventories = {'shared': self.inventory}
        self.owner.reference = lambda key: inventories[key]
        item = {'root': str(self.root), 'inventory': 'shared'}
        reference = {'profilePayloads': {name: item for name in checker.PROFILES},
                     'contract': self.reference['contract']}
        with self.assertRaisesRegex(ValueError, 'roots must be independent'):
            checker.authenticate_profile_payloads(self.owner, reference, self.root)
        reference['profilePayloads'].pop('post-edit')
        with self.assertRaisesRegex(ValueError, 'population differs'):
            checker.authenticate_profile_payloads(self.owner, reference, self.root)

    def test_profiles_cannot_share_one_separately_sealed_payload(self):
        shared = self.root.parent / 'shared'
        shared.mkdir()
        payload = shared / 'result.json'
        payload.write_text('acquired')
        inventory = {'result.json': {'sha256': digest(payload), 'bytes': payload.stat().st_size}}
        self.owner.reference = lambda key: inventory
        item = {'root': str(shared), 'inventory': 'shared-inventory'}
        reference = {'profilePayloads': {name: dict(item) for name in checker.PROFILES},
                     'contract': self.reference['contract']}
        with self.assertRaisesRegex(ValueError, 'roots must be independent'):
            checker.authenticate_profile_payloads(self.owner, reference, self.root)

    def test_retired_source_control_binding_is_rejected(self):
        retired = {k: v for k, v in self.reference.items() if k != 'contract'}
        retired['sourceControl'] = {'path': 'old-x86-owner', 'sha256': 'old'}
        with self.assertRaisesRegex(ValueError, 'required Blog concurrency'):
            checker.authenticate_payload(self.owner, retired)

    def test_changed_bytes_are_rejected_even_when_sizes_match(self):
        self.path.write_text('[]')
        with self.assertRaisesRegex(ValueError, 'bytes differ'):
            checker.authenticate_payload(self.owner, self.reference)

    def test_missing_extra_and_symlink_members_are_rejected(self):
        for change in ['missing', 'extra', 'symlink']:
            with self.subTest(change=change):
                if change == 'missing': self.path.unlink()
                elif change == 'extra': (self.root / 'extra').write_text('unexpected')
                else: (self.root / 'link').symlink_to(self.path)
                with self.assertRaisesRegex(ValueError, 'member set differs'):
                    checker.authenticate_payload(self.owner, self.reference)
                if change == 'missing': self.path.write_text('{}')
                else: (self.root / ('extra' if change == 'extra' else 'link')).unlink()

    def runtime(self):
        binary, node = self.root / 'vj', self.root / 'node'
        elf(binary); elf(node)
        self.owner.binary = binary
        self.owner.producer_sha256 = digest(binary)
        self.owner.target = 'aarch64-linux.5.10...6.19-gnu.2.31'
        contract = {'schema': 'vj.blog-concurrency-contract/v1', 'binary': str(binary),
            'producerSha256': digest(binary), 'targetTriple': self.owner.target,
            'node': {'binary': str(node), 'sha256': digest(node), 'version': 'v24.22.1'}}
        return contract, node

    def test_declared_sdk_path_and_hash_replace_historical_globals(self):
        contract, node = self.runtime()
        with patch.object(checker.subprocess, 'run', return_value=SimpleNamespace(stdout=b'v24.22.1\n')) as run:
            actual, _ = checker.runtime_identity(self.owner, contract)
        self.assertEqual(actual, node)
        self.assertEqual(run.call_args.args[0], [str(node), '--version'])

    def test_mixed_target_rejected_before_node_probe(self):
        contract, node = self.runtime()
        elf(node, 62)
        contract['node']['sha256'] = digest(node)
        with patch.object(checker.subprocess, 'run') as run:
            with self.assertRaisesRegex(ValueError, 'ELF identities differ'):
                checker.runtime_identity(self.owner, contract)
        run.assert_not_called()

    def test_wrong_producer_target_and_sdk_corruption_rejected(self):
        contract, node = self.runtime()
        contract['targetTriple'] = 'x86_64-linux.5.10...6.19-gnu.2.31'
        with self.assertRaisesRegex(ValueError, 'producer or target'):
            checker.runtime_identity(self.owner, contract)
        contract['targetTriple'] = self.owner.target
        node.write_bytes(node.read_bytes() + b'changed')
        with self.assertRaisesRegex(ValueError, 'SDK binary identity'):
            checker.runtime_identity(self.owner, contract)

    def test_actual_handler_storage_and_new_source_members_invalidate_packet(self):
        application = self.root / 'application'
        names = ['nodeVjblogDatabase.mjs', 'sqliteStoragePolicy.cjs', 'package.json',
                 'package-lock.json', 'nodeVjblogExpressEquivalentServer.mjs']
        paths = [application / 'benchmarks/http' / name for name in names]
        paths += [application / name for name in checker.REQUIRED_SCRIPTS]
        for path in paths:
            path.parent.mkdir(parents=True, exist_ok=True); path.write_text('current source')
        inventory = {str(path): digest(path) for path in paths}
        self.owner.reference = lambda ref: inventory
        contract = {'applicationInputs': {'path': 'inventory', 'sha256': 'fixture'}}
        with patch.object(checker, 'ROOT', application):
            checker.application_inputs(self.owner, contract)
            for path in paths[:2]:
                path.write_text('changed handler or storage policy')
                with self.assertRaisesRegex(ValueError, 'application graph differs'):
                    checker.application_inputs(self.owner, contract)
                path.write_text('current source')
            (application / 'benchmarks/http/newImport.mjs').write_text('new source')
            with self.assertRaisesRegex(ValueError, 'input population differs'):
                checker.application_inputs(self.owner, contract)

    def test_sdk_external_link_requires_declared_resolved_bytes(self):
        sdk = self.root / 'sdk'; sdk.mkdir()
        target = self.root / 'system-tool'; target.write_bytes(b'qualified tool')
        link = sdk / 'tool'; link.symlink_to(target)
        descriptor = {'schema': 'vj.node-installed-dependencies/v1', 'root': str(sdk), 'files': {
            'tool': {'kind': 'symlink', 'target': str(target), 'resolvedPath': str(target), 'resolvedSha256': digest(target)}}}
        self.owner.reference = lambda ref: descriptor
        checker.sdk_inputs(self.owner, {'dependencyInputs': {}})
        target.write_bytes(b'changed image tool')
        with self.assertRaisesRegex(ValueError, 'resolved link bytes differ'):
            checker.sdk_inputs(self.owner, {'dependencyInputs': {}})


if __name__ == '__main__':
    unittest.main()
