"""Validate process binding, fixed work and unknown sampled CPU accounting."""
from datetime import datetime
import json
from pathlib import Path
import tempfile
import unittest

from summarize_d14k_cpu_profile import summarize


class SummaryTests(unittest.TestCase):
    def fixture(self, root):
        (root / 'client').mkdir()
        epoch = datetime.fromisoformat('2026-01-01T00:00:00+00:00').timestamp() * 1000
        for name, value in [('result.json', {'passed': True, 'serverPid': 5}),
            ('client-config.json', {'cases': [{}, {}], 'repetitions': 1}),
            ('client/result.json', {'passed': True, 'validatedResponses': 2, 'total': 2, 'counts': [1, 1]})]:
            (root / name).write_text(json.dumps(value))
        requests = [{'sequence': n, 'index': n, 'validated': True,
                     'startedEpochMs': epoch + 1000 * (n + 1),
                     'completedEpochMs': epoch + 1000 * (n + 2)} for n in range(2)]
        (root / 'client/requests.jsonl').write_text(''.join(json.dumps(r) + '\n' for r in requests))
        (root / 'trace-toc.xml').write_text('<trace-toc><run><info><target><process pid="5"/></target>'
            '<start-date>2026-01-01T00:00:00+00:00</start-date><duration>10</duration></info></run></trace-toc>')
        (root / 'time-profile.xml').write_text('''<table>
          <row><sample-time>1500000000</sample-time><weight>1000</weight>
            <thread-state>Running</thread-state><process fmt="fixture (5)"/>
            <thread fmt="main"/><tagged-backtrace><frame name="foo"/><frame name="foo"/></tagged-backtrace></row>
          <row><sample-time>2500000000</sample-time><weight>2000</weight>
            <thread-state>Running</thread-state><process fmt="fixture (5)"/><thread fmt="main"/></row>
          <row><sample-time>4000000000</sample-time><weight>4000</weight><thread-state>Running</thread-state></row>
        </table>''')

    def test_excludes_outside_samples_and_retains_unknown_cpu(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.fixture(root)
            result = summarize(root)
            self.assertEqual(result['sampledRunningCpuNanoseconds'], 3000)
            self.assertEqual(result['unknownLeafNanoseconds'], 2000)
            self.assertEqual(result['excludedOutsidePhaseWeightNanoseconds'], 4000)
            self.assertEqual(next(x['nanoseconds'] for x in result['topInclusive'] if x['function'] == 'foo'), 1000)

    def test_wrong_target_and_sample_process_are_rejected(self):
        for name in ['trace-toc.xml', 'time-profile.xml']:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                self.fixture(root)
                path = root / name
                path.write_text(path.read_text().replace('pid="5"', 'pid="9"').replace('fixture (5)', 'fixture (9)'))
                with self.assertRaises(AssertionError):
                    summarize(root)

    def test_wrong_case_mapping_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.fixture(root)
            path = root / 'client/requests.jsonl'
            path.write_text(path.read_text().replace('"index": 0', '"index": 1'))
            with self.assertRaises(AssertionError):
                summarize(root)


if __name__ == '__main__':
    unittest.main()
