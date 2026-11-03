"""Reject wrong-function and wrong-lane promotion evidence."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/checks/product'))
from check_vj_single_invocation_promotion import verify_observations
from replay_vj_single_invocation_promotion import replay_matches


class PromotionOracleTests(unittest.TestCase):
    def setUp(self):
        self.profile = {
            'schema': 'vj-component-cost/v9', 'borrowedCountersOverlapRootedBudget': True, 'entryFunction': 0,
            'execution': {'nativeTraceAttempts': 2, 'nativeTraceExits': 2,
                          'nativeTraceCompletedInstructions': 100,
                          'nativeTraceOrphanExits': 0, 'nativeTraceOrphanCompletions': 0,
                          'nativeRunsByFunction': {'0': 2, '2': 8},
                          'nativeInstructionsByFunction': {'0': 100, '2': 900}},
            'functions': [
                {'id': i, 'nameHex': 'main'.encode().hex(),
                 'rootedTierAttempts': [1, 1, 0], 'rootedTierInstructions': [10, 90, 0],
                 'borrowedTierAttempts': [0, 0, 0], 'borrowedTierInstructions': [0, 0, 0],
                 'nativeTraceInstructions': 20, 'nativeTraceAttempts': 1,
                 'nativeTraceExits': 1} for i in (0, 2)],
        }
        self.phases = ['source.parse', 'cpp.checked-program-lowering',
                       'cpp.initializers.complete', 'cpp.component-tier.promotion-enabled',
                       'cpp.component-tier.jit-published', 'cpp.component-tier.trace-published']

    def check_case(self, profile=None, phases=None, lane='source', target='main'):
        return verify_observations(profile if profile is not None else self.profile,
                                   [{'phase': phase} for phase in (phases if phases is not None else self.phases)],
                                   target, lane)

    def test_duplicate_main_uses_checked_entry_only(self):
        result = self.check_case()
        self.assertTrue(result['executionValid'])
        self.assertEqual(result['targetFunction'], 0)
        self.assertEqual(result['targetNativeRuns'], 2)
        self.profile['execution']['nativeRunsByFunction']['0'] = 0
        self.assertFalse(self.check_case()['executionValid'])

    def test_other_function_jit_and_trace_cannot_substitute(self):
        for field, value in [('rootedTierInstructions', [100, 0, 0]),
                             ('nativeTraceInstructions', 0)]:
            with self.subTest(field=field):
                profile = deepcopy(self.profile)
                profile['functions'][0][field] = value
                self.assertFalse(self.check_case(profile)['executionValid'])

    def test_lane_admission_is_required_and_exclusive(self):
        common = self.phases[2:]
        package = common + ['artifact.file-read.digest', 'artifact.load']
        aot = package + ['artifact.native-image-decode', 'cpp.component-runtime.aot',
                         'cpp.component-tier.native-optimized-published']
        for lane in ('source', 'program', 'aot'):
            self.assertFalse(self.check_case(phases=common, lane=lane)['executionValid'])
        self.assertTrue(self.check_case(phases=package, lane='program')['executionValid'])
        self.assertTrue(self.check_case(phases=aot, lane='aot')['executionValid'])
        self.assertFalse(self.check_case(phases=aot, lane='program')['executionValid'])
        self.assertFalse(self.check_case(phases=self.phases + aot, lane='aot')['executionValid'])
        self.assertFalse(self.check_case(phases=self.phases + aot)['executionValid'])
        self.assertFalse(self.check_case(phases=self.phases + package)['executionValid'])
        self.assertFalse(self.check_case(phases=common + ['artifact.file-read.digest'], lane='program')['executionValid'])
        self.assertTrue(self.check_case(phases=self.phases + ['artifact.file-read.digest'], lane='source')['executionValid'])
        self.assertFalse(self.check_case(phases=self.phases + ['artifact.file-read.digest', 'artifact.load'], lane='source')['executionValid'])

    def test_unknown_entry_and_ambiguous_helper_fail_closed(self):
        with self.assertRaises(ValueError):
            self.check_case(target='step')
        self.profile['entryFunction'] = 3
        with self.assertRaises(ValueError):
            self.check_case()
        self.profile['entryFunction'] = 0
        for function in self.profile['functions']:
            function['nameHex'] = 'step'.encode().hex()
        with self.assertRaises(ValueError):
            self.check_case(target='step')

    def test_malformed_counts_and_duplicate_ids_fail_closed(self):
        self.profile['functions'][0]['nativeTraceInstructions'] = True
        with self.assertRaises(ValueError):
            self.check_case()
        self.profile['functions'][0]['nativeTraceInstructions'] = 20
        self.profile['functions'][1]['id'] = 0
        with self.assertRaises(ValueError):
            self.check_case()

    def test_borrowed_target_needs_actual_jit_and_trace_work(self):
        function = self.profile['functions'][0]
        self.profile['execution']['nativeRunsByFunction']['0'] = 0
        self.profile['execution']['nativeInstructionsByFunction']['0'] = 0
        function.update(rootedTierAttempts=[0, 0, 0], rootedTierInstructions=[0, 0, 0],
                        borrowedTierAttempts=[1, 2, 0], borrowedTierInstructions=[10, 90, 0])
        result = self.check_case()
        self.assertTrue(result['executionValid'])
        self.assertEqual(result['targetRootedNativeInstructions'], 0)
        self.assertEqual(result['targetBorrowedInstructions'], [10, 90, 0])
        for change in ({'borrowedTierInstructions': [100, 0, 0]},
                       {'borrowedTierAttempts': [1, 0, 0]},
                       {'borrowedTierInstructions': [10, True, 0]},
                       {'nativeTraceInstructions': 101}):
            with self.subTest(change=change):
                profile = deepcopy(self.profile)
                profile['functions'][0].update(change)
                try:
                    self.assertFalse(self.check_case(profile)['executionValid'])
                except ValueError:
                    pass
        profile = deepcopy(self.profile)
        profile['functions'][0].update(borrowedTierAttempts=[0, 0, 0], borrowedTierInstructions=[0, 0, 0], nativeTraceInstructions=0)
        self.assertFalse(self.check_case(profile)['executionValid'])

    def test_borrowed_work_cannot_hide_inconsistent_rooted_counts(self):
        self.profile['execution']['nativeInstructionsByFunction']['0'] = 1
        with self.assertRaises(ValueError):
            self.check_case()
        self.profile['execution']['nativeInstructionsByFunction']['0'] = 100
        self.profile['execution']['nativeRunsByFunction']['0'] = 0
        self.profile['functions'][0].update(borrowedTierAttempts=[0, 1, 0], borrowedTierInstructions=[0, 90, 0])
        self.assertFalse(self.check_case()['executionValid'])

    def test_borrowed_trace_is_attributed_to_callee_not_its_native_budget(self):
        function = self.profile['functions'][0]
        function.update(nativeTraceInstructions=80, borrowedTierAttempts=[1, 0, 0],
                        borrowedTierInstructions=[1, 0, 0])
        self.profile['execution']['nativeInstructionsByFunction']['0'] = 100
        function['rootedTierInstructions'] = [10, 1, 0]
        self.profile['execution']['nativeInstructionsByFunction']['0'] = 11
        self.assertTrue(self.check_case()['executionValid'])
        for key, value in [('nativeTraceCompletedInstructions', 79),
                           ('nativeTraceOrphanExits', 1), ('nativeTraceOrphanCompletions', 1)]:
            profile = deepcopy(self.profile)
            profile['execution'][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.check_case(profile)
        function['nativeTraceAttempts'] = 0
        with self.assertRaises(ValueError):
            self.check_case()

    def test_retired_schema_is_rejected(self):
        self.profile['schema'] = 'vj-component-cost/v4'
        with self.assertRaises(ValueError):
            self.check_case()

    def test_publication_and_initialization_order_are_required(self):
        for phase in ('cpp.initializers.complete', 'cpp.component-tier.jit-published',
                      'cpp.component-tier.trace-published'):
            self.assertFalse(self.check_case(phases=[p for p in self.phases if p != phase])['executionValid'])
        phases = list(self.phases)
        phases[2], phases[3] = phases[3], phases[2]
        self.assertFalse(self.check_case(phases=phases)['executionValid'])

    def test_trace_dominated_loop_does_not_require_jit_publication(self):
        profile = deepcopy(self.profile)
        profile['functions'][0].update(rootedTierAttempts=[2, 0, 0], rootedTierInstructions=[100, 0, 0],
                                       nativeTraceInstructions=80)
        profile['execution']['nativeRunsByFunction']['0'] = 2
        profile['execution']['nativeInstructionsByFunction']['0'] = 100
        phases = ['source.parse', 'cpp.checked-program-lowering', 'cpp.initializers.complete',
                  'cpp.component-tier.promotion-enabled', 'cpp.component-tier.trace-backedge-threshold',
                  'cpp.component-tier.trace-published']
        result = self.check_case(profile, phases)
        self.assertTrue(result['executionValid'])
        self.assertFalse(result['jitPublished'])
        self.assertFalse(result['optimizedPublished'])
        self.assertTrue(replay_matches(True, result, {'executionValid': True}))
        self.assertFalse(replay_matches(True, result, {'executionValid': False}))

    def test_aot_precompiled_trace_does_not_require_jit_invocation(self):
        profile = deepcopy(self.profile)
        profile['schema'] = 'vj-component-cost/v17'
        profile['functions'][0].update(
            rootedTierAttempts=[1, 0, 1], rootedTierInstructions=[100, 0, 20],
            nativeTraceInstructions=80)
        profile['execution']['nativeRunsByFunction']['0'] = 2
        profile['execution']['nativeInstructionsByFunction']['0'] = 120
        phases = ['artifact.file-read.digest', 'artifact.load',
                  'artifact.native-image-decode', 'cpp.component-runtime.aot',
                  'cpp.initializers.complete', 'cpp.component-tier.promotion-enabled',
                  'cpp.component-tier.native-optimized-published',
                  'cpp.component-tier.trace-backedge-threshold',
                  'cpp.component-tier.trace-published']
        result = self.check_case(profile, phases, lane='aot')
        self.assertTrue(result['executionValid'])
        self.assertEqual(result['targetJitAttempts'], 0)
        self.assertTrue(result['optimizedPublished'])
        self.assertTrue(result['nativeOptimizedPublished'])

        missing_publication = [phase for phase in phases
                               if phase != 'cpp.component-tier.native-optimized-published']
        self.assertFalse(self.check_case(profile, missing_publication, lane='aot')['executionValid'])

        # A runtime JIT publication is not proof that the AOT package carried
        # and admitted its precompiled optimized body.
        jit_only = missing_publication + ['cpp.component-tier.jit-published']
        jit_only_result = self.check_case(profile, jit_only, lane='aot')
        self.assertTrue(jit_only_result['optimizedPublished'])
        self.assertFalse(jit_only_result['nativeOptimizedPublished'])
        self.assertFalse(jit_only_result['executionValid'])


if __name__ == '__main__':
    unittest.main()
