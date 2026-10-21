"""A dependency pathname cannot substitute for authenticated package ownership."""
import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    'dependency_callable', ROOT / 'engine/cpp/tests/portable_dependency_callable_test.py')
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class DependencyMemberOracleTest(unittest.TestCase):
    def setUp(self):
        self.package = 'a' * 64
        self.other = 'b' * 64
        self.paths = {Path('/service/foreign.vj'), Path('/service/left.vj'),
                      Path('/service/right.vj')}
        self.identities = {(self.package, 17)}
        self.events = [self.member(self.package, path) for path in sorted(self.paths)]

    @staticmethod
    def member(package, path):
        return {'phase': f'cpp.semantic-package.member.{package}.{str(path).encode().hex()}'}

    def test_complete_diamond_membership_passes(self):
        MODULE.verify_dependency_members(self.events, self.identities, self.paths)

    def test_wrong_package_cannot_substitute_same_path(self):
        events = [self.member(self.other, path) for path in self.paths]
        with self.assertRaises(AssertionError):
            MODULE.verify_dependency_members(events, self.identities, self.paths)

    def test_missing_duplicate_or_multiple_owner_rejects(self):
        for events in (self.events[1:], self.events + [self.events[0]],
                       self.events + [self.member(self.other, sorted(self.paths)[0])]):
            with self.subTest(events=events), self.assertRaises(AssertionError):
                MODULE.verify_dependency_members(events, self.identities, self.paths)

    def test_ambiguous_or_missing_generic_package_rejects(self):
        for identities in (set(), self.identities | {(self.other, 18)}):
            with self.subTest(identities=identities), self.assertRaises(AssertionError):
                MODULE.verify_dependency_members(self.events, identities, self.paths)

    def test_unrelated_package_members_do_not_change_expected_owners(self):
        events = self.events + [self.member(self.other, Path('/other/item.vj'))]
        MODULE.verify_dependency_members(events, self.identities, self.paths)


if __name__ == '__main__':
    unittest.main()
