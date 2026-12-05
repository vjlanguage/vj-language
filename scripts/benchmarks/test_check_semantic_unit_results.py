"""Exact application output must reject incorrect values and duplicate effects."""
from pathlib import Path
import unittest

from check_semantic_unit_results import expected_output, output_matches, negative_output_matches


class OutputTests(unittest.TestCase):
    def test_receiver_effect_order_and_count_are_exact(self):
        effects = ['RECEIVER_EVALUATED', 'ARGUMENT_EVALUATED', 'RECEIVER_ORDER_41']
        arguments = ('run-source', effects, Path('/tmp/program.vjp'))
        lines = expected_output(*arguments)
        self.assertTrue(output_matches('\n'.join(lines) + '\n', *arguments))
        self.assertFalse(output_matches('\n'.join(lines[:-3] + effects[::-1]) + '\n', *arguments))
        self.assertFalse(output_matches('\n'.join(lines + [effects[0]]) + '\n', *arguments))

    def test_correct_result_has_exact_single_effect(self):
        lines = expected_output('run-source', 'VALUE_41', Path('/tmp/program.vjp'))
        arguments = ('run-source', 'VALUE_41', Path('/tmp/program.vjp'))
        self.assertTrue(output_matches('\n'.join(lines) + '\n', *arguments))
        self.assertFalse(output_matches('\n'.join(lines[:-1] + ['VALUE_410']) + '\n', *arguments))
        self.assertFalse(output_matches('\n'.join(lines + ['VALUE_41']) + '\n', *arguments))

    def test_build_receipt_retains_artifact_path_and_runs_are_quiet(self):
        path = Path('/tmp/program.vjp')
        self.assertEqual(expected_output('build', 'OK', path),
                         ['=== Build Succeeded ===', '  Checked program: /tmp/program.vjp'])
        self.assertEqual(expected_output('run-artifact', 'OK', path), ['OK'])
        self.assertEqual(expected_output('check', 'OK', path), [])

    def test_invalid_receiver_rejects_at_owner_boundary_before_effects(self):
        stdout = ''
        diagnostic = 'app.vj:5:0: Method receiver type does not match its owner struct\n'
        self.assertTrue(negative_output_matches('mismatchedReceiver', stdout, diagnostic))
        self.assertFalse(negative_output_matches('mismatchedReceiver', stdout, 'argument 1 type mismatch'))
        self.assertFalse(negative_output_matches('mismatchedReceiver', stdout, 'Return type mismatch'))
        self.assertFalse(negative_output_matches('mismatchedReceiver', stdout + 'FORBIDDEN_UNIT_EFFECT\n', diagnostic))

    def test_unknown_command_is_rejected(self):
        with self.assertRaises(ValueError):
            expected_output('unknown', 'OK', Path('/tmp/program.vjp'))


if __name__ == '__main__':
    unittest.main()
