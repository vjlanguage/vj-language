import unittest

from scripts.analysis.paired_abba import candidate_control_pairs


class CandidateControlPairsTest(unittest.TestCase):
    def test_pairs_both_balanced_block_orders_with_candidate_first(self):
        arms = [
            "control", "candidate", "candidate", "control",
            "candidate", "control", "control", "candidate",
        ]
        pairs = candidate_control_pairs(arms)
        self.assertEqual(
            pairs,
            [(1, 0), (2, 3), (4, 5), (7, 6)],
        )
        self.assertTrue(all(arms[candidate] == "candidate" for candidate, _ in pairs))
        self.assertTrue(all(arms[control] == "control" for _, control in pairs))

    def test_pairs_the_archived_sixteen_run_order_by_arm_labels(self):
        arms = [
            "control", "candidate", "candidate", "control",
            "candidate", "control", "control", "candidate",
            "control", "candidate", "candidate", "control",
            "candidate", "control", "control", "candidate",
        ]
        pairs = candidate_control_pairs(arms)
        self.assertEqual(
            pairs,
            [(1, 0), (2, 3), (4, 5), (7, 6), (9, 8), (10, 11), (12, 13), (15, 14)],
        )
        self.assertTrue(all(arms[candidate] == "candidate" for candidate, _ in pairs))
        self.assertTrue(all(arms[control] == "control" for _, control in pairs))

    def test_rejects_partial_or_unbalanced_blocks(self):
        with self.assertRaises(ValueError):
            candidate_control_pairs(["control", "candidate"])
        with self.assertRaises(ValueError):
            candidate_control_pairs(["control", "control", "candidate", "candidate"])


if __name__ == "__main__":
    unittest.main()
