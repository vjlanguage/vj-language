"""Ensure diagnostic setup failures retain a failed acquisition receipt."""
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import profile_vjblog_d14k as profile


class CaseSelectionTests(unittest.TestCase):
    def setUp(self):
        self.cases = [{'path': '/health'}, {'path': '/api/metadata'}, {'path': '/api/posts'}]

    def test_default_retains_all_cases(self):
        selected = profile.select_cases(self.cases, None)
        self.assertEqual(selected, self.cases)
        self.assertIsNot(selected, self.cases)

    def test_subset_retains_oracle_order(self):
        selected = profile.select_cases(self.cases, ['/api/posts', '/health'])
        self.assertEqual(selected, [self.cases[0], self.cases[2]])

    def test_invalid_selection_rejected(self):
        for paths in ([], ['/health', '/health'], ['/unknown']):
            with self.subTest(paths=paths), self.assertRaises(ValueError):
                profile.select_cases(self.cases, paths)

    def test_rate_limit_covers_work_and_readiness(self):
        self.assertEqual(profile.diagnostic_rate_limit(200, 31), 100000)
        self.assertEqual(profile.diagnostic_rate_limit(50000, 2), 101024)
        self.assertGreater(profile.diagnostic_rate_limit(50000, 2), 100000)


class SetupFailureTests(unittest.TestCase):
    def test_missing_database_retains_failure_receipt(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            args = SimpleNamespace(evidence=root, dataset=root / 'absent', working_directory=root)
            result = profile.acquire('fixture', ['not-launched'], args, [], {})
            self.assertFalse(result['passed'])
            self.assertEqual(result['processes'], [])
            self.assertFalse(json.loads((root / 'fixture/result.json').read_text())['passed'])

    def test_notification_library_failure_retains_failure_receipt(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'dataset/data').mkdir(parents=True)
            with closing(sqlite3.connect(root / 'dataset/data/vjblog.db')) as db:
                db.execute('CREATE TABLE sentinel(value INTEGER)')
                db.commit()
            args = SimpleNamespace(evidence=root, dataset=root / 'dataset', working_directory=root, repetitions=1)
            with patch.object(profile.ctypes, 'CDLL', side_effect=OSError('notification unavailable')):
                result = profile.acquire('fixture', ['not-launched'], args, [], {})
            self.assertFalse(result['passed'])
            self.assertIn('notification unavailable', result['error'])
            self.assertEqual(result['processes'], [])
            self.assertFalse(json.loads((root / 'fixture/result.json').read_text())['passed'])


if __name__ == '__main__':
    unittest.main()
