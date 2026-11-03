"""Actual database bytes and fixed full-population contracts cannot be weakened."""
import copy
import gzip
import hashlib
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import blog_concurrency_packet as packet


class PacketTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        with sqlite3.connect(':memory:') as connection:
            connection.executescript('CREATE TABLE posts(id INTEGER); CREATE TABLE categories(id INTEGER,name TEXT,slug TEXT,description TEXT); CREATE TABLE post_revisions(id INTEGER); CREATE TABLE refresh_tokens(id INTEGER); INSERT INTO categories VALUES(10000,"Current","current","full effect");')
            self.data = connection.serialize()
        self.state = {'expected': {'schema': 'committed-category-state/v1', 'items': [
            {'id': '10000', 'name': 'Current', 'slug': 'current', 'description': 'full effect'}]},
            'counts': {'posts': 0, 'categories': 1, 'post_revisions': 0, 'refresh_tokens': 0}}

    def test_real_sqlite_bytes_are_replayed_not_just_reported_success(self):
        self.assertEqual(packet.validate_database_bytes(self.data, self.state), self.state)
        forged = copy.deepcopy(self.state)
        forged['expected']['items'][0]['name'] = 'Uncommitted response value'
        with self.assertRaisesRegex(ValueError, 'committed business state differs'):
            packet.validate_database_bytes(self.data, forged)
        forged = copy.deepcopy(self.state); forged['counts']['post_revisions'] = 1
        with self.assertRaisesRegex(ValueError, 'committed business state differs'):
            packet.validate_database_bytes(self.data, forged)

    def test_compressed_archive_requires_exact_raw_and_plain_identity(self):
        path = self.root / 'database.gz'
        path.write_bytes(gzip.compress(self.data))
        record = {'path': str(path), 'readbackVerified': True, 'codec': 'gzip',
            'bytes': path.stat().st_size, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
            'plainBytes': len(self.data), 'plainSha256': hashlib.sha256(self.data).hexdigest()}
        packet.database_archive(record, self.root, self.state)
        record['plainSha256'] = '0' * 64
        with self.assertRaisesRegex(ValueError, 'readback differs'):
            packet.database_archive(record, self.root, self.state)

    def test_reduced_workload_preload_and_metrics_modes_rejected_before_replay(self):
        runtime = packet.PacketContext(self.root, self.root, self.root/'vj', self.root/'node', 'v24.22.1', None)
        report = {'schema': 'vjblog-api-baseline/v2', 'vjBinary': str(runtime.binary),
            'nodeVersion': runtime.node_version, 'repoRoot': str(self.root), 'performance': 'not acquired',
            'configuration': {'mode': 'correctness', 'profile': 'public-read', 'rounds': 1,
                'requests': 8192, 'concurrencies': [1, 16], 'preloadMs': 0, 'phase': 'initial-load'}}
        for change in ({'requests': 32}, {'concurrencies': [1]}, {'preloadMs': 2000}, {'mode': 'performance'}, {'rounds': 0}):
            changed = copy.deepcopy(report); changed['configuration'].update(change)
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, 'configuration differs'):
                packet.validate_acquisition(runtime, changed, 'public-read', [])

    def test_port_reuse_or_ephemeral_overlap_is_rejected(self):
        good = {'schema': 'vj.acquisition-server-ports/v1',
                'policy': 'unique unprivileged ports outside actual Linux ephemeral range',
                'ephemeralRange': [32768, 60999], 'unprivilegedMinimum': 1024,
                'ports': list(range(12000, 12008))}
        packet.validate_port_plan(good, 8)
        for ports in ([12000] * 8, list(range(32768, 32776)), list(range(12000, 12007))):
            with self.subTest(ports=ports), self.assertRaisesRegex(ValueError, 'overlap or enter'):
                packet.validate_port_plan({**good, 'ports': ports}, 8)

    def test_process_proof_is_bound_to_child_and_unique_generation(self):
        calls = []
        context = packet.PacketContext(self.root, self.root, self.root/'vj', self.root/'node',
                                       'v24.22.1', lambda *args: calls.append(args))
        observations = [{'pid': 123, 'startTicksBefore': '456'}] * 2
        packet.bind_process(context, '/node', ['app.mjs'], observations, 123)
        self.assertEqual(len(calls), 2)
        with self.assertRaisesRegex(ValueError, 'generation reused'):
            packet.bind_process(context, '/node', ['app.mjs'], observations, 123)
        with self.assertRaisesRegex(ValueError, 'another child PID'):
            packet.bind_process(context, '/node', ['app.mjs'], observations, 124)
        with self.assertRaisesRegex(ValueError, 'generation changed'):
            packet.bind_process(context, '/node', ['app.mjs'],
                                [observations[0], {'pid': 123, 'startTicksBefore': '457'}], 123)
        for pid in (None, True, 0, '123'):
            with self.subTest(pid=pid), self.assertRaisesRegex(ValueError, 'PID is required'):
                packet.bind_process(context, '/node', [], observations, pid)
        with self.assertRaisesRegex(ValueError, 'PID is required'):
            packet.bind_process(context, '/node', [], [], 123)

    def test_shutdown_requires_exact_types_and_no_extra_fields(self):
        good = {'forced': False, 'exitCode': 0, 'signal': None}
        self.assertTrue(packet.clean_shutdown(good))
        for change in ({'forced': 0}, {'forced': 'false'}, {'exitCode': False},
                       {'exitCode': '0'}, {'signal': 0}, {'unexpected': True}):
            with self.subTest(change=change):
                self.assertFalse(packet.clean_shutdown({**good, **change}))
        self.assertFalse(packet.clean_shutdown({'forced': False, 'exitCode': 0}))


if __name__ == '__main__':
    unittest.main()
