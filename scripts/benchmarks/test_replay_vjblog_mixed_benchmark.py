"""Regression contracts for typed JSON and lifecycle timestamp replay."""
import unittest

from replay_vjblog_mixed_benchmark import json_matches, public_body


class ReplayContractTests(unittest.TestCase):
    def test_boolean_cannot_be_replaced_by_integer(self):
        self.assertFalse(json_matches({'ok': 1}, {'ok': True}))
        self.assertFalse(json_matches({'ok': True}, {'ok': 1}))
        self.assertTrue(json_matches({'ok': True}, {'ok': True}))

    def test_json_numbers_remain_semantically_equivalent(self):
        self.assertTrue(json_matches({'value': 1.0}, {'value': 1}))
        self.assertFalse(json_matches({'value': '1'}, {'value': 1}))

    def test_shapes_and_array_order_are_exact(self):
        self.assertFalse(json_matches({'a': 1, 'extra': None}, {'a': 1}))
        self.assertFalse(json_matches([1, 2], [2, 1]))
        self.assertTrue(json_matches({'a': [None, 'x']}, {'a': [None, 'x']}))

    def test_hidden_transition_does_not_require_public_timestamps(self):
        status, body, previous = public_body({'status': 'draft', 'published_at': ''}, '14501', {}, {}, {}, None)
        self.assertEqual(status, 404)
        self.assertEqual(body, {'error': 'not_found', 'message': 'Post not found.'})
        self.assertIsNone(previous)

    def test_timestamp_before_dispatch_fails(self):
        form = {'status': 'published', 'published_at': '2024-01-01 00:00:00'}
        actual = {'post': {'created_at': '1970-01-01 00:00:01', 'updated_at': '1970-01-01 00:00:01'}}
        bounds = {'dispatchEpochMs': 10000, 'completedEpochMs': 11000}
        with self.assertRaises(AssertionError):
            public_body(form, '14501', actual, bounds, bounds, None)


if __name__ == '__main__':
    unittest.main()
