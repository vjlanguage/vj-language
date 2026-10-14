"""Validate resource unit conversion and process identity before benchmark use."""
import unittest

from pathlib import Path
from tempfile import TemporaryDirectory

from bench_vjblog_d14k import application_lane, cpu_delta


class CpuDeltaTests(unittest.TestCase):
    def fixture(self, user, system):
        return {'pid': 12, 'processStartTicks': '123', 'timebaseNumer': 125,
                'timebaseDenom': 3, 'userTicks': str(user), 'systemTicks': str(system)}

    def test_cpu_units_cover_user_and_system_ticks(self):
        self.assertEqual(cpu_delta(self.fixture(12, 3), self.fixture(18, 6)), 375)

    def test_reused_process_identity_is_rejected(self):
        before = self.fixture(12, 3)
        after = self.fixture(18, 6)
        after['processStartTicks'] = '124'
        with self.assertRaises(AssertionError):
            cpu_delta(before, after)

    def test_decreasing_cpu_is_rejected(self):
        with self.assertRaises(AssertionError):
            cpu_delta(self.fixture(18, 6), self.fixture(12, 3))

    def test_extensionless_checked_artifact_is_not_source_lane(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / 'api'
            path.write_bytes(b'VJCP\x00')
            self.assertEqual(application_lane(path), 'artifact')

    def test_source_file_without_extension_remains_source_lane(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / 'api'
            path.write_text('fn main() {}\n')
            self.assertEqual(application_lane(path), 'source')


if __name__ == '__main__':
    unittest.main()
