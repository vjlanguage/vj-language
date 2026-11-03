import unittest

from scripts.checks.product.check_vj_combined_provider_invalidation import source_promotion_observed


class CombinedProviderInvalidationOracleTests(unittest.TestCase):
    def test_accepts_trace_as_the_published_tier(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.trace-backedge-threshold",
            "cpp.component-tier.trace-published",
        }

        self.assertTrue(source_promotion_observed(phases))

    def test_accepts_native_optimized_publication(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.native-optimized-published",
        }

        self.assertTrue(source_promotion_observed(phases))

    def test_accepts_jit_publication(self):
        phases = {
            "cpp.component-tier.promotion-enabled",
            "cpp.component-tier.jit-published",
        }

        self.assertTrue(source_promotion_observed(phases))

    def test_requires_feedback_and_a_published_tier(self):
        self.assertFalse(source_promotion_observed({"cpp.component-tier.trace-published"}))
        self.assertFalse(source_promotion_observed({"cpp.component-tier.promotion-enabled"}))


if __name__ == "__main__":
    unittest.main()
