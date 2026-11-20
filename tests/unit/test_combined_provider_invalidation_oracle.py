import unittest

from scripts.checks.product.check_vj_combined_provider_invalidation import (
    optimized_execution_observed, optimized_promotion_observed,
)


class CombinedProviderInvalidationOracleTests(unittest.TestCase):
    def test_rejects_trace_without_optimized_publication(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.trace-backedge-threshold",
            "cpp.component-tier.trace-published",
        }

        self.assertFalse(optimized_promotion_observed(phases))

    def test_accepts_native_optimized_publication(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.optimized-feedback-threshold.function.total",
            "cpp.component-tier.native-optimized-published",
        }

        self.assertTrue(optimized_promotion_observed(phases))

    def test_rejects_jit_feedback_that_only_publishes_shared_catalog(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.jit-feedback-threshold.function.total",
            "cpp.component-tier.native-optimized-published",
        }

        self.assertFalse(optimized_promotion_observed(phases))

    def test_requires_completed_optimized_provider_work(self):
        echo = {"nameHex": "echo".encode().hex(), "rootedTierCompletedInstructions": [0, 0, 0],
                "borrowedTierCompletedInstructions": [0, 0, 4]}
        profile = {"execution": {"nativeOpcodeCompletionsByTier": {"optimized": 4}},
                   "functions": [echo]}
        self.assertTrue(optimized_execution_observed(profile))
        self.assertFalse(optimized_execution_observed({**profile, "functions": [{**echo, "borrowedTierCompletedInstructions": [0, 4, 0]}]}))
        self.assertFalse(optimized_execution_observed({**profile, "functions": [{**echo,
            "borrowedTierInstructions": [0, 0, 4], "borrowedTierCompletedInstructions": [0, 0, 0]}]}))
        self.assertFalse(optimized_execution_observed({**profile, "functions": [{**echo, "nameHex": "other".encode().hex()}]}))
        self.assertFalse(optimized_execution_observed({**profile, "execution": {"nativeOpcodeCompletionsByTier": {"optimized": 0}}}))

    def test_optimized_execution_is_bound_to_the_requested_function(self):
        row = {"nameHex": "main".encode().hex(), "rootedTierCompletedInstructions": [0, 0, 3],
               "borrowedTierCompletedInstructions": [0, 0, 0]}
        profile = {"execution": {"nativeOpcodeCompletionsByTier": {"optimized": 3}}, "functions": [row]}
        self.assertTrue(optimized_execution_observed(profile, "main"))
        self.assertFalse(optimized_execution_observed(profile, "echo"))

    def test_missing_phase_values_do_not_prove_optimized_promotion(self):
        self.assertFalse(optimized_promotion_observed({None, "cpp.component-tier.promotion-enabled",
                                                       "cpp.component-tier.native-optimized-published"}))

    def test_rejects_jit_without_optimized_publication(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.jit-published",
        }

        self.assertFalse(optimized_promotion_observed(phases))

    def test_requires_feedback_and_optimized_publication(self):
        self.assertFalse(optimized_promotion_observed({"cpp.component-tier.native-optimized-published"}))
        self.assertFalse(optimized_promotion_observed({"cpp.component-tier.promotion-enabled"}))
        self.assertFalse(optimized_promotion_observed({
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.native-optimized-published",
        }))
        self.assertFalse(optimized_promotion_observed({
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.trace-feedback-threshold.function.total",
            "cpp.component-tier.native-optimized-published",
        }))


if __name__ == "__main__":
    unittest.main()
