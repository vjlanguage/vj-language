import importlib.util
from pathlib import Path
import unittest


MODULE = Path(__file__).resolve().parents[2] / 'engine/cpp/tests/portable_dependency_callable_test.py'
spec = importlib.util.spec_from_file_location('portable_dependency_callable', MODULE)
portable = importlib.util.module_from_spec(spec)
spec.loader.exec_module(portable)


def event(phase):
    return {'phase': phase}


class RuntimeIdentityTablesTest(unittest.TestCase):
    def test_validates_provider_and_executed_tables(self):
        package = 'a' * 64
        events = [event('cpp.runtime-function.count.1'),
                  event(f'cpp.runtime-function.owner.0.{package}.1'),
                  event('cpp.runtime-function.count.2'),
                  event(f'cpp.runtime-function.owner.0.{package}.2'),
                  event(f'cpp.runtime-function.owner.1.{package}.3'),
                  event('vm.execute.begin')]
        self.assertEqual(portable.runtime_identities(events), {(package, 2), (package, 3)})

    def test_incomplete_provider_is_not_hidden_by_executed_table(self):
        package = 'a' * 64
        events = [event('cpp.runtime-function.count.2'),
                  event(f'cpp.runtime-function.owner.0.{package}.1'),
                  event('cpp.runtime-function.count.1'),
                  event(f'cpp.runtime-function.owner.0.{package}.2'),
                  event('vm.execute.begin')]
        with self.assertRaises(AssertionError):
            portable.runtime_identities(events)


if __name__ == '__main__':
    unittest.main()
