"""The reusable data-only estimator preserves the reviewed historical method."""
from pathlib import Path
import importlib.util
import unittest

ROOT=Path(__file__).resolve().parents[2]
def load(name,path):
    spec=importlib.util.spec_from_file_location(name,path);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module
stats=load('paired_statistics',ROOT/'scripts/maintenance/paired_statistics.py')

class StatisticsTests(unittest.TestCase):
    def test_unknown_populations_and_cpu_resolution_fail_closed(self):
        self.assertEqual(stats.summarize([1]*9)['status'],'unknown')
        self.assertEqual(stats.paired([1]*10,[0]*10)['decision'],'unknown')
        self.assertEqual(stats.paired_cpu([.001]*10,[.001]*10,100)['decision'],'unknown')
        for clock,requests in [(None,8192),(0,8192),(100,0),(100,False)]:
            self.assertEqual(stats.paired_cpu([1]*10,[1]*10,clock,requests)['decision'],'unknown')

    def test_independent_metric_thresholds_and_tick_units(self):
        self.assertEqual(stats.paired([2]*10,[1]*10)['decision'],'pass')
        self.assertEqual(stats.paired([2.1]*10,[1]*10)['decision'],'fail')
        self.assertEqual(stats.paired([.5]*10,[1]*10,throughput=True)['decision'],'pass')
        self.assertEqual(stats.paired([.49]*10,[1]*10,throughput=True)['decision'],'fail')
        result=stats.paired_cpu([1]*10,[1]*10,100,1000)
        self.assertEqual(result['quantizationErrorMsPerValidatedResponse'],.02)
        self.assertEqual(result['decision'],'pass')

    def test_reviewed_algorithm_is_preserved_on_synthetic_pairs(self):
        historical=ROOT/'docs/plan/evidence/native-linux-x86-performance-20261026T1/independent_replay.py'
        if not historical.is_file():self.skipTest('Historical method unavailable; no current application run is required')
        original=load('historical_paired_statistics',historical)
        candidate=[1,1.1,.9,1.2,.8,1.15,.85,1.05,.95,1]
        node=[1.1,1,.95,1.1,.9,1,.9,1,.85,1.05]
        self.assertEqual(stats.summarize(candidate),original.summarize(candidate))
        self.assertEqual(stats.paired(candidate,node),original.paired(candidate,node))
        self.assertEqual(stats.paired_cpu(candidate,node,100),original.paired_cpu(candidate,node,100))

if __name__=='__main__':unittest.main()
