"""Native conservation rejects both duplicate charges and missing aggregate owners."""
from pathlib import Path
import importlib.util,json,tempfile,unittest
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('native_budget_oracle',ROOT/'scripts/checks/runtime/check_vj_native_budget_conservation.py');oracle=importlib.util.module_from_spec(spec);spec.loader.exec_module(oracle)

class ConservationTests(unittest.TestCase):
    def check(self,total,leaves,rooted):
        with tempfile.TemporaryDirectory()as temporary:
            p=Path(temporary)/'cost.json';p.write_text(json.dumps({'execution':{'nativeScalarLeafCompletions':leaves,'nativeInstructions':total},'functions':[{'rootedTierInstructions':rooted}]}))
            return oracle.verify(p)
    def test_one_native_owner_with_nested_leaf_conserves_work(self):
        self.assertEqual(self.check(7,1,[7,0,0])['nativeChargedBudget'],7)
    def test_zeroed_aggregate_cannot_hide_checked_bridge_work(self):
        with self.assertRaises(ValueError):self.check(0,1,[0,0,0])
    def test_leaf_is_not_added_again_to_outer_budget(self):
        with self.assertRaises(ValueError):self.check(8,1,[7,0,0])
    def test_fixture_must_exercise_leaf_and_use_exact_integer_units(self):
        for total,leaves,rooted in ((0,0,[0,0,0]),(True,1,[1,0,0]),(7,1,[7.0,0,0]),(7,1,[7,0]),(7,1,[8,-1,0])):
            with self.subTest(total=total,leaves=leaves,rooted=rooted),self.assertRaises(ValueError):self.check(total,leaves,rooted)

if __name__=='__main__':unittest.main()
