"""Reject incomplete post-shutdown evidence even after a successful HTTP phase."""
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import check_vjblog_post_atomicity as admission
import check_vjblog_d14k_products as reads


class EvidenceFailureTests(unittest.TestCase):
    def test_artifact_build_uses_selected_directory_and_scrubbed_environment(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            working = root / 'empty'
            working.mkdir()
            process = Mock(pid=999999)
            process.wait.return_value = 0
            process.returncode = 0
            with patch.object(reads.subprocess, 'Popen', return_value=process) as launch, \
                 patch.object(reads, 'alive', return_value=False), \
                 patch.dict(reads.os.environ, {'VJ_STDLIB_PATH': '/forbidden',
                    'DYLD_LIBRARY_PATH': '/forbidden', 'NODE_OPTIONS': '--inspect'}, clear=True):
                reads.build_artifact(['fixture-command'], root, working)
            self.assertEqual(launch.call_args.kwargs['cwd'], working)
            self.assertEqual(launch.call_args.kwargs['env'], {'PATH': '/usr/bin:/bin:/usr/sbin:/sbin'})
            retained = json.loads((root / 'artifact-build.json').read_text())
            self.assertTrue(retained['passed'])
            self.assertEqual(retained['workingDirectory'], str(working))

    def test_post_shutdown_snapshot_failure_cannot_pass(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            dataset = root / 'dataset'
            (dataset / 'data').mkdir(parents=True)
            with closing(sqlite3.connect(dataset / 'data/vjblog.db')) as db:
                db.execute('CREATE TABLE sentinel(n INTEGER)')
                db.commit()
            evidence = root / 'evidence'
            evidence.mkdir()
            args = SimpleNamespace(dataset=dataset, evidence=evidence)
            process = Mock(pid=999999)
            process.poll.return_value = None
            process.wait.return_value = 0

            def fake_fetch(port, path, output, *args):
                return {'status': 200, 'body': {'access_token': 'fixture-token'}}

            def fake_lifecycle(port, root, database, token, record):
                record.update(lifecyclePassed=True, lifecycleFinalState={})

            with patch.object(admission.subprocess, 'Popen', return_value=process), \
                 patch.object(admission, 'fetch', side_effect=fake_fetch), \
                 patch.object(admission, 'validate_headers'), \
                 patch.object(admission, 'lifecycle', side_effect=fake_lifecycle), \
                 patch.object(admission, 'state', side_effect=OSError('snapshot unavailable')), \
                 patch.object(admission, 'retire'):
                result = admission.acquire('fixture', 'lifecycle', ['fixture-command'], args)
            self.assertFalse(result['passed'])
            self.assertIn('snapshot unavailable', result['error'])
            self.assertNotIn('persistentStateMatches', result)
            retained = json.loads((evidence / 'fixture-lifecycle/result.json').read_text())
            self.assertFalse(retained['passed'])


if __name__ == '__main__':
    unittest.main()
