"""An atomic Blog gate cannot accept missing or coupled behaviors."""
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/maintenance'))
sys.path.insert(0, str(ROOT / 'scripts/checks/product'))
import check_blog_atomic_cohort as cohort


class Evidence:
    def __init__(self):
        self.labels = [f'case-{i}' for i in range(75)]
        self.modules = {lane + '-' + label: {'name': lane + '-' + label}
                        for lane in ('source', 'program', 'aot') for label in self.labels}
        self.index = {'schema': 'vj.atomic-blog-pairs/v1', 'catalog': 'catalog',
                      'snapshots': 'snapshots', 'modules': self.modules}

    def reference(self, ref):
        if isinstance(ref, dict):
            return {'payloadRoot': '/' + ref['name'], 'payloadInventory': 'inventory'}
        return {'index': self.index, 'catalog': [{'label': label} for label in self.labels],
                'snapshots': {}, 'inventory': {'vj/case-001.json': 'digest', 'seed-database.json': 'digest'}}[ref]

    def read_pinned(self, path, unused):
        row = {'slug': 'scheduled-example', 'status': 'scheduled', 'published_at': 'fixture'}
        if path.name == 'seed-database.json':
            return {'posts': [row]}
        return {'canonical': {'status': 200, 'effects': {'tables': {'posts': [row]}}}}

    def coupled(self, unused, ref, lane, label, snapshots):
        return {'labels': ['another-target', label], 'coverage': [('GET', '/health')]}


class BlogAtomicCohortTests(unittest.TestCase):
    def test_rejects_missing_behavior(self):
        evidence = Evidence()
        evidence.modules.pop('aot-case-0')
        with self.assertRaisesRegex(ValueError, 'behavior population'):
            cohort.check(evidence, 'index')

    def test_rejects_coupled_behavior(self):
        evidence = Evidence()
        with patch.object(cohort, 'check_module', side_effect=evidence.coupled), \
             patch.object(cohort, 'routes', return_value=[{'method': 'GET', 'path': '/health'}]):
            with self.assertRaisesRegex(ValueError, 'another target behavior'):
                cohort.check(evidence, 'index')

    def test_normalizes_only_unchanged_scheduled_seed(self):
        def packet(date):
            row = {'slug': 'scheduled-example', 'status': 'scheduled', 'published_at': date}
            return {'effects': {'tables': {'posts': [row]}}}, {'posts': [dict(row)]}
        a, seed_a = packet('2026-11-19 12:03:11')
        b, seed_b = packet('2026-11-19 12:05:14')
        self.assertEqual(cohort.normalize_scheduled_seed(a, seed_a), cohort.normalize_scheduled_seed(b, seed_b))
        b['effects']['tables']['posts'][0]['published_at'] = 'changed'
        with self.assertRaisesRegex(ValueError, 'scheduled seed changed'):
            cohort.normalize_scheduled_seed(b, seed_b)

    def test_normalizes_response_only_when_it_matches_the_seed(self):
        seed = {'id': 2, 'slug': 'scheduled-example', 'status': 'scheduled', 'published_at': 'date'}
        row = {'id': '2', 'slug': 'scheduled-example', 'status': 'scheduled', 'published_at': 'date'}
        target = {'payload': {'items': [row]}, 'effects': {'tables': {'posts': [dict(seed)]}}}
        result = cohort.normalize_scheduled_seed(target, {'posts': [seed]})
        self.assertEqual(result['payload']['items'][0]['published_at'], '@independent-scheduled-seed')
        row['published_at'] = 'different'
        with self.assertRaisesRegex(ValueError, 'scheduled response differs'):
            cohort.normalize_scheduled_seed(target, {'posts': [seed]})


if __name__ == '__main__':
    unittest.main()
