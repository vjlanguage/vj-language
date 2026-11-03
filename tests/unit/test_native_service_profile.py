"""Ordinary diagnostic acquisition cannot force execution tiers or qualify performance."""
from pathlib import Path
import copy
import importlib.util
import json
import sys
import unittest
import tempfile
import subprocess
import os
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scripts/maintenance'));sys.path.insert(0,str(ROOT/'scripts/checks/product'))
import native_service_profile as module
checker=module.load_checker()

class ServiceProfileTests(unittest.TestCase):
    def test_guard_uses_the_actual_restored_checker_owner(self):
        self.assertEqual(Path(checker.__file__).resolve(),module.ROOT/'scripts/checks/product/check_vj_service_correctness.py')

    def test_sparse_control_import_does_not_require_an_unrestored_control_checker(self):
        with tempfile.TemporaryDirectory()as temporary:
            control=Path(temporary).resolve()/'control'
            for name in ['scripts/maintenance/native_service_profile.py','tests/unit/test_native_service_profile.py']:
                target=control/name;target.parent.mkdir(parents=True,exist_ok=True)
                target.write_bytes((ROOT/name).read_bytes())
            code='import importlib.util;from pathlib import Path;spec=importlib.util.spec_from_file_location("sparse_guard",'+repr(str(control/'tests/unit/test_native_service_profile.py'))+');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);assert Path(m.checker.__file__).resolve()==m.module.ROOT/"scripts/checks/product/check_vj_service_correctness.py"'
            result=subprocess.run([sys.executable,'-B','-c',code],env={**os.environ,
                'PYTHONPATH':str(module.ROOT/'scripts/maintenance'),'PYTHONDONTWRITEBYTECODE':'1'},
                capture_output=True,text=True,timeout=20)
            self.assertEqual(result.returncode,0,result.stderr)

    def test_commands_keep_default_tiers_gc_and_separate_performance(self):
        command=module.command();self.assertIn('--diagnostic-tiers',command);self.assertIn('--no-gc-stress',command)
        for flag in ['--coordinated-tiers','--baseline-tier-only','--mid-tier-only','--gc-stress','--function-timing']:
            self.assertNotIn(flag,command)
        self.assertEqual(len(module.CASES),12);self.assertEqual(module.BUDGET,268435456);self.assertEqual(module.DEADLINE,900)
        self.assertFalse(any('TIER'in key or 'GC_STRESS'in key for key in module.environment()))

    def test_wrong_platform_stops_before_restore_or_app_launch(self):
        with patch.object(module.shared.sys,'platform','darwin'),patch.object(module.shared,'restore_frozen_environment')as restore:
            with self.assertRaisesRegex(ValueError,'native Linux x86'):module.prepare(None,None,None,None,None,None)
            restore.assert_not_called()

    def fixture(self):
        # Keep the guard self-contained.  Historical evidence is deliberately
        # archived and must not be a hidden input to a unit test that checks
        # the v15 counter contract.  This is a synthetic profile, not product
        # evidence and is never used by an acquisition or acceptance report.
        cost_path=module.ROOT/'tests/unit/fixtures/synthetic-native-service-cost.json'
        profile={
            'schema':'vj-component-cost/v15',
            'measurementMode':'sampled-inclusive-phases',
            'samplingPeriod':4096,
            'phaseTimesOverlap':True,
            'phases':{},
            'inlineHostEffects':{},
            'performanceScoresExcluded':True,
            'borrowedCountersOverlapRootedBudget':True,
            'processId':123,
            'functions':[{
                'id':1,'nameHex':'6d61696e',
                'rootedTierAttempts':[1,1,1],
                'rootedTierInstructions':[2,3,4],
                'borrowedTierAttempts':[0,0,0],
                'borrowedTierInstructions':[0,0,0],
                'nativeTraceAttempts':1,
                'nativeTraceInstructions':1,
                'nativeTraceExits':1,
            }],
            'entryFunction':1,
            'execution':{
                'checkedInstructions':4,
                'checkedInstructionsByFunction':{'1':4},
                'checkedAttempts':1,
                'checkedAttemptsByFunction':{'1':1},
                'checkedInstructionOpcodes':{'1':4},
                'nativeInstructions':9,
                'nativeInstructionsByFunction':{'1':9},
                'nativeRuns':1,
                'nativeRunsByFunction':{'1':1},
                'rootedNativeEntryAttempts':{'baseline':1,'jit':1,'optimized':1},
                'nativeTraceAttempts':1,
                'nativeTraceExits':1,
                'nativeTraceCompletedInstructions':1,
                'nativeTraceOrphanExits':0,
                'nativeTraceOrphanCompletions':0,
            },
        }
        record={'pid':123,'command':[str(module.m.B),'run'],
                'environment':{'VJ_COMPONENT_COST_PROFILE_FILE':str(cost_path),
                               'VJ_COMPONENT_COST_SAMPLE_PERIOD':'4096'}}
        return profile,record,cost_path

    def test_budget_shares_exclude_borrowed_and_trace_overlaps(self):
        profile,record,path=self.fixture()
        result=module.ordinary_case(profile,record,path,checker.verify_tier_profile)
        self.assertFalse(result['budgetPartitionVerified'])
        self.assertTrue(result['rootedCatalogMatchesNativeBudget'])
        self.assertIsNone(result['checkedCfgBudgetSteps'])
        self.assertEqual(result['checkedDispatchedInstructions'],4)
        self.assertEqual(result['nativeCfgBudgetSteps'],9)
        self.assertIsNone(result['checkedBudgetShare'])
        self.assertTrue(result['traceAndBorrowedOverlapNative']);self.assertTrue(result['performanceScoresExcluded'])

    def test_gc_and_tier_controls_even_zero_cannot_enter_ordinary_scope(self):
        profile,record,path=self.fixture()
        for key in ['VJ_COMPONENT_GC_STRESS','VJ_VM_BASELINE_TIER','VJ_VM_MID_TIER',
                    'VJ_VM_BASELINE_TIER_TRACE_FILE','VJ_COMPONENT_TIER_COUNTER_ONLY']:
            wrong=copy.deepcopy(record);wrong['environment'][key]='0'
            with self.assertRaisesRegex(ValueError,'nonordinary'):module.ordinary_case(profile,wrong,path,checker.verify_tier_profile)

    def test_pid_cost_path_and_sampling_identity_are_required(self):
        profile,record,path=self.fixture()
        for mutate in [lambda p,r:r.update(pid=r['pid']+1),
            lambda p,r:r['environment'].update(VJ_COMPONENT_COST_PROFILE_FILE='/outside/cost.json'),
            lambda p,r:p.update(performanceScoresExcluded=False),lambda p,r:p.update(samplingPeriod=1)]:
            p=copy.deepcopy(profile);r=copy.deepcopy(record);mutate(p,r)
            with self.assertRaises((ValueError,checker.CheckFailure)):module.ordinary_case(p,r,path,checker.verify_tier_profile)

if __name__=='__main__':unittest.main()
