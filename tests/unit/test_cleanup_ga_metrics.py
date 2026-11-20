import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / 'scripts/maintenance/cleanup_ga_metrics.py'
spec = importlib.util.spec_from_file_location('cleanup_ga_metrics', SCRIPT)
cleanup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cleanup)


class CleanupMetricsTest(unittest.TestCase):
    def test_archive_excludes_tracked_and_verifies_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'repo'
            root.mkdir()
            subprocess.run(['git', 'init', '-q', str(root)], check=True)
            metrics = root / cleanup.METRICS
            metrics.mkdir(parents=True)
            (metrics / 'tracked.json').write_text('tracked')
            subprocess.run(['git', '-C', str(root), 'add', 'docs/plan/metrics/tracked.json'], check=True)
            (root / '.gitignore').write_text('/docs/plan/metrics/\n')
            (metrics / 'experiment.json').write_text('experiment')
            archive_dir = Path(tmp) / 'archive'
            with patch.object(cleanup, 'ROOT', root), patch('sys.argv', ['cleanup', '--archive-dir', str(archive_dir), '--apply', '--ga-complete', '--producers-stopped']):
                self.assertEqual(cleanup.main(), 0)
            self.assertTrue((metrics / 'tracked.json').exists())
            self.assertFalse((metrics / 'experiment.json').exists())
            import json
            manifest = json.loads((archive_dir / 'manifest.json').read_text())
            cleanup.verify(archive_dir / 'metrics.tar.gz', manifest['entries'])
            manifest['entries'][0]['sha256'] = 'bad'
            with self.assertRaises(ValueError):
                cleanup.verify(archive_dir / 'metrics.tar.gz', manifest['entries'])

    def test_symlink_candidate_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            subprocess.run(['git', 'init', '-q', str(root)], check=True)
            metrics = root / cleanup.METRICS
            metrics.mkdir(parents=True)
            (metrics / 'link').symlink_to(root / 'elsewhere')
            with self.assertRaises(ValueError):
                cleanup.untracked(root)


if __name__ == '__main__':
    unittest.main()
