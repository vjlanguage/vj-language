"""Metric floors are independent and invalid denominators cannot pass."""
import unittest

from replay_vjblog_d14k_benchmark import METRICS, ratios


class MetricGateTests(unittest.TestCase):
    def test_individual_failure_cannot_be_offset(self):
        baseline = dict.fromkeys(METRICS, 1)
        subject = dict.fromkeys(METRICS, 1)
        subject['p95Milliseconds'] = 2.01
        subject['throughputPerSecond'] = 10
        values, gates = ratios(subject, baseline)
        self.assertEqual(values['p95Milliseconds'], 2.01)
        self.assertFalse(gates['p95Milliseconds'])
        self.assertTrue(gates['throughputPerSecond'])

    def test_exact_floor_is_accepted(self):
        baseline = dict.fromkeys(METRICS, 1)
        subject = dict.fromkeys(METRICS, 2)
        subject['throughputPerSecond'] = .5
        self.assertTrue(all(ratios(subject, baseline)[1].values()))

    def test_zero_or_nonfinite_reference_is_rejected(self):
        for value in [0, float('nan'), float('inf')]:
            baseline = dict.fromkeys(METRICS, 1)
            baseline['p95Milliseconds'] = value
            with self.assertRaises(AssertionError):
                ratios(dict.fromkeys(METRICS, 1), baseline)


if __name__ == '__main__':
    unittest.main()
