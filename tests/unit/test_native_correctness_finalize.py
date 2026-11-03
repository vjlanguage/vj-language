"""Retained correctness renewal admits only reviewed owner identities, never predicate drift."""
from pathlib import Path
import copy
import sys
import tempfile
from unittest.mock import patch
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'scripts/maintenance'))
import native_correctness_finalize as module

class FinalizerTests(unittest.TestCase):
    def fixture(self):
        before={'native_parity.py':'8965e959118fedb6912a563d8b70a3b23d5487ff6dd21e84c52bcb22a6a828d1',
                'native_blog.py':'b8336e881962c57962db58677b775cf20ddbb7b343190e7700d65e98ba0e9a36',
                'native_performance.py':'unchanged'}
        previous={'semanticPairs':314,'blogConcurrency':{'validatedResponses':262144,
            'replayerInputs':{str(module.ROOT/'scripts/maintenance'/name):value for name,value in before.items()}}}
        current=copy.deepcopy(previous)
        for name in ['native_parity.py','native_blog.py']:
            path=module.ROOT/'scripts/maintenance'/name
            current['blogConcurrency']['replayerInputs'][str(path)]=module.m.sha(path)
        return current,previous

    def test_fresh_restore_copies_and_records_finalizer_before_test_discovery(self):
        with tempfile.TemporaryDirectory()as temporary:
            root=Path(temporary).resolve()/'restored';control=Path(temporary).resolve()/'control'
            names=['scripts/maintenance/native_correctness_finalize.py','tests/unit/test_native_parity.py',
                   'tests/unit/test_native_blog.py','tests/unit/test_native_correctness_finalize.py']
            for name in names:
                source=control/name;source.parent.mkdir(parents=True,exist_ok=True);source.write_text('# current '+name)
            with patch.object(module,'ROOT',root),patch.object(module.m,'CONTROL',control/'scripts'):
                overlays=module.overlay_finalization_sources({'coreMembers':{},'extraMembers':{}})
                self.assertEqual(set(overlays),{str(root/name)for name in names})
                for name in names:
                    self.assertEqual((root/name).read_bytes(),(control/name).read_bytes())
                    self.assertEqual(overlays[str(root/name)],{'before':None,'after':module.m.sha(root/name)})
                with self.assertRaisesRegex(ValueError,'source differs'):
                    module.overlay_finalization_sources({'coreMembers':{},'extraMembers':{}})

    def test_only_reviewed_replayers_change_and_inputs_are_not_mutated(self):
        current,previous=self.fixture();snapshot=copy.deepcopy(current)
        module.require_unchanged_semantics(current,previous)
        self.assertEqual(current,snapshot)

    def test_semantic_or_unreviewed_owner_drift_fails(self):
        current,previous=self.fixture()
        for mutate in [lambda v:v.update(semanticPairs=313),
            lambda v:v['blogConcurrency'].update(validatedResponses=1),
            lambda v:v['blogConcurrency']['replayerInputs'].update({str(module.ROOT/'scripts/maintenance/native_performance.py'):'changed'})]:
            wrong=copy.deepcopy(current);mutate(wrong)
            with self.assertRaisesRegex(ValueError,'semantic predicates'):module.require_unchanged_semantics(wrong,previous)

    def test_before_and_after_replayer_generations_are_pinned(self):
        current,previous=self.fixture();path=str(module.ROOT/'scripts/maintenance/native_blog.py')
        for which in ['before','after']:
            old=copy.deepcopy(previous);new=copy.deepcopy(current)
            (old if which=='before'else new)['blogConcurrency']['replayerInputs'][path]='0'*64
            with self.assertRaisesRegex(ValueError,'generation differs'):module.require_unchanged_semantics(new,old)

if __name__=='__main__':unittest.main()
