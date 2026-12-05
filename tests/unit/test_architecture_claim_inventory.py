import importlib.util
from pathlib import Path
import unittest


SCRIPT = Path(__file__).parents[2] / "docs/plan/evidence/architecture-source-audit-2026-12-04/architecture-claims.py"
SPEC = importlib.util.spec_from_file_location("architecture_claims", SCRIPT)
architecture_claims = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(architecture_claims)


class ArchitectureClaimClassificationTest(unittest.TestCase):
    def test_source_pointer_requires_judgment_instead_of_auto_deletion(self):
        kind, _, refs = architecture_claims.classify(
            "These shapes are defined in `src/main.cpp`.", "", "prose"
        )

        self.assertEqual(kind, "judgment")
        self.assertEqual(refs, ["src/main.cpp"])

    def test_normative_behavior_remains_an_enforcement_candidate(self):
        kind, _, _ = architecture_claims.classify(
            "A Task must settle exactly once.", "", "prose"
        )

        self.assertEqual(kind, "enforceable")


if __name__ == "__main__":
    unittest.main()
