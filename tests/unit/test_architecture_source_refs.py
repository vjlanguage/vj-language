import importlib.util
from pathlib import Path
import tempfile
import unittest


SCRIPT = Path(__file__).parents[2] / "scripts/checks/docs/check_architecture_source_refs.py"
SPEC = importlib.util.spec_from_file_location("architecture_source_refs", SCRIPT)
architecture_source_refs = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(architecture_source_refs)


class ArchitectureSourceReferenceTest(unittest.TestCase):
    def test_suffix_after_source_path_is_ignored(self):
        self.assertEqual(
            architecture_source_refs.source_path("scripts/maintenance/evidence_environment.py::environment_record"),
            Path("scripts/maintenance/evidence_environment.py"),
        )

    def test_type_suffix_and_globs_resolve(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "include/vj").mkdir(parents=True)
            (root / "include/vj/package.hpp").touch()
            (root / "tests").mkdir()
            (root / "tests/testOne.vj").touch()

            self.assertTrue(architecture_source_refs.reference_exists(
                root, "docs/design/current.md", "include/vj/package.hpp:PackageTypedProduct"
            ))
            self.assertTrue(architecture_source_refs.reference_exists(
                root, "docs/design/current.md", "tests/test*.vj"
            ))

    def test_brace_lists_and_package_relative_paths_resolve(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "include/vj").mkdir(parents=True)
            (root / "include/vj/vm.hpp").touch()
            (root / "include/vj/gc.hpp").touch()
            (root / "vjblog/src/api").mkdir(parents=True)
            (root / "vjblog/src/api/routes.vj").touch()

            self.assertTrue(architecture_source_refs.reference_exists(
                root, "docs/design/current.md", "include/vj/{vm,gc}.hpp"
            ))
            self.assertTrue(architecture_source_refs.reference_exists(
                root, "vjblog/specification.md", "src/api/routes.vj"
            ))

    def test_active_document_reports_missing_source_path(self):
        missing = architecture_source_refs.missing_references(
            Path("."),
            "docs/design/current.md",
            "The owner is `src/missing_owner.cpp`.",
        )

        self.assertEqual(missing, [(1, "src/missing_owner.cpp")])

    def test_historical_document_may_retain_retired_source_path(self):
        missing = architecture_source_refs.missing_references(
            Path("."),
            "docs/design/historical.md",
            "<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->\n`src/retired_owner.cpp`",
        )

        self.assertEqual(missing, [])

    def test_retired_proposal_may_explain_missing_owner(self):
        missing = architecture_source_refs.missing_references(
            Path("."),
            "docs/design/retired.md",
            "<!-- VJ-DOC-SCOPE: retired; reviewed 2026-12-05 -->\n`src/removed_abi.hpp`",
        )

        self.assertEqual(missing, [])


if __name__ == "__main__":
    unittest.main()
