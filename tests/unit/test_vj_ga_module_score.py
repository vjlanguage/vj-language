import hashlib
import json
import tempfile
import unittest
from pathlib import Path
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from scripts.checks.product.check_vj_ga_module_score import (
    _family_modules_table,
    _followup_family_score_block,
    _has_duplicate_overall_score_row,
    _historical_vjblog_receipt,
    _open_modules_table,
    _remaining_modules_score_block,
    _release_gate_errors,
    _shared_test_selector_errors,
    _test_module_receipt_errors,
    _source_summary_errors,
    _sync_vjblog_rows,
    _trace_lifecycle_receipt_errors,
    _target_policy_errors,
    _test_module_registrations,
    recompute_summaries,
    validate_ledger,
)
from scripts.checks.product import check_vj_ga_module_score as score_checker


def ledger_for(*modules: dict[str, object]) -> dict[str, object]:
    accepted = sum(
        int(module.get("scoreIncrement", 0))
        for module in modules
        if str(module["status"]).startswith("accepted")
    )
    total = len(modules)
    return {
        "schema": "vj.ga.modular-progress.v2",
        "modules": list(modules),
        "families": {
            "test": {"passed": accepted, "total": total},
        },
        "overall": {
            "passed": accepted,
            "total": total,
            "percent": round(100 * accepted / total, 2) if total else 0,
            "remaining": total - accepted,
        },
        "rollups": {},
    }


class VjGaModuleScoreTest(unittest.TestCase):
    def module(self, ident: str, status: str) -> dict[str, object]:
        return {
            "moduleId": ident,
            "family": "test",
            "status": status,
            "scoreIncrement": 1,
            "evidence": "module-result.json" if status.startswith("accepted") else None,
            "evidenceRoot": "evidence/test" if status == "pending" else None,
        }

    def test_each_accepted_module_contributes_exactly_one_point(self) -> None:
        ledger = ledger_for(
            self.module("test:first", "accepted"),
            self.module("test:second", "pending"),
        )
        errors, result = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertEqual(errors, [])
        self.assertEqual((result["accepted"], result["total"], result["percent"]), (1, 2, 50.0))

    def test_refresh_advances_score_from_one_newly_accepted_module(self) -> None:
        ledger = ledger_for(
            self.module("test:first", "accepted"),
            self.module("test:second", "pending"),
        )
        ledger["modules"][1]["status"] = "accepted-scoped"
        ledger["modules"][1]["evidence"] = "second-result.json"
        recompute_summaries(ledger)
        errors, result = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertEqual(errors, [])
        self.assertEqual((result["accepted"], result["total"], result["percent"]), (2, 2, 100.0))

    def test_parent_rollup_status_never_adds_a_module_point(self) -> None:
        ledger = ledger_for(self.module("test:first", "accepted"))
        ledger["rollups"] = {
            "optimization:p1-example": {
                "moduleId": "optimization:p1-example",
                "family": "optimization-contract",
                "status": "accepted-scoped",
                "scoreIncrement": 0,
                "scoredSeparately": False,
                "evidence": "parent-integration.json",
            },
        }

        errors, result = validate_ledger(ledger, check_sources=False, check_views=False)

        self.assertEqual(errors, [])
        self.assertEqual(
            (result["accepted"], result["total"], result["percent"]),
            (1, 1, 100.0),
        )

    def test_score_view_has_only_one_progress_total(self) -> None:
        ledger = ledger_for(
            self.module("test:first", "accepted"),
            self.module("test:second", "pending"),
        )
        rendered = _remaining_modules_score_block(ledger)
        self.assertIn("**1/2 (50.00%)**", rendered)
        self.assertNotIn("currentProducerQualified", rendered)
        self.assertNotIn("qualify 1/2", rendered)

    def test_new_producer_does_not_revoke_an_independent_module_point(self) -> None:
        from scripts.checks.product.vjblog import run_ga_module as runner

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            evidence = root / "evidence"
            evidence.mkdir()
            with patch.object(score_checker, "ROOT", root.resolve()), \
                 patch.object(runner, "EVIDENCE", evidence), \
                 patch.object(runner, "artifact_root", return_value=root / "artifact"), \
                 patch.object(runner, "module_identity", return_value=("target/os-arm64", "d" * 64)), \
                 patch.object(runner, "receipt_is_current", return_value=False):
                receipt = runner.receipt_path(
                    "api-http-readiness", "target/os-arm64", "c" * 64, "a" * 64
                )
                receipt.parent.mkdir(parents=True)
                run_evidence = evidence / "runs" / "api-http-readiness"
                run_evidence.mkdir(parents=True)
                receipt.write_text(json.dumps({
                    "schema": "vjblog-ga-module-result/v1",
                    "runnerContractVersion": runner.RUNNER_CONTRACT_VERSION,
                    "module": "api-http-readiness",
                    "status": "passed",
                    "exitCode": 0,
                    "targetIdentity": "target/os-arm64",
                    "producerSha256": "c" * 64,
                    "moduleSourceFingerprint": "a" * 64,
                    "evidence": str(run_evidence),
                }), encoding="utf-8")
                ledger = ledger_for({
                    "moduleId": "vjb:api-http-readiness",
                    "family": "vjblog-ga",
                    "status": "pending",
                    "scoreIncrement": 1,
                    "evidenceRoot": "docs/plan/evidence/vjblog-ga-modules",
                    "currentProducerStatus": "qualified",
                })
                ledger["families"] = {"vjblog-ga": {"passed": 0, "total": 1}}

                self.assertIsNotNone(_historical_vjblog_receipt(
                    runner, "api-http-readiness", "target/os-arm64"
                ))
                _sync_vjblog_rows(ledger)

            row = ledger["modules"][0]
            self.assertEqual(row["status"], "accepted")
            self.assertNotIn("currentProducerStatus", row)
            self.assertEqual(row["producerSha256"], "c" * 64)
            self.assertEqual(row["receipt"], receipt.relative_to(root).as_posix())
            self.assertNotIn("currentProducerQualified", ledger["families"]["vjblog-ga"])
            recompute_summaries(ledger)
            errors, result = validate_ledger(ledger, check_sources=False, check_views=False)
            self.assertEqual(errors, [])
            self.assertEqual((result["accepted"], result["total"]), (1, 1))

    def test_duplicate_module_cannot_add_another_point(self) -> None:
        module = self.module("test:one", "accepted")
        ledger = ledger_for(module, dict(module))
        errors, _ = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertIn("module IDs are not unique", errors)

    def test_source_rejects_reused_module_selectors_and_callbacks(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            source = root / "engine/cpp/tests/isolated_test.cpp"
            source.parent.mkdir(parents=True)
            source.write_text(
                'run_test_module("first", shared_callback);\n'
                'run_test_module("second", shared_callback);\n'
                'run_test_module("second", another_callback);\n',
                encoding="utf-8",
            )

            selectors, callbacks, errors = _test_module_registrations(root)
            module = {
                "moduleId": "test:first",
                "family": "test",
                "status": "accepted-scoped",
                "command": "VJ_GA_TEST_MODULE=first scripts/maintenance/vj_build.sh test-module",
                "testModule": "first",
            }
            with patch.object(score_checker, "ROOT", root):
                score_errors = _shared_test_selector_errors([module])

        self.assertEqual(selectors, {"first", "second"})
        self.assertEqual(callbacks["first"], "shared_callback")
        self.assertEqual(callbacks["second"], "another_callback")
        self.assertTrue(any(
            "selector 'second' is registered 2 times" in error for error in errors
        ))
        self.assertTrue(any(
            "callback 'shared_callback' is shared" in error for error in errors
        ))
        self.assertTrue(any(
            "selector 'second' is registered 2 times" in error for error in score_errors
        ))

    def test_production_catalog_size_is_frozen_when_validating_sources(self) -> None:
        with patch.object(score_checker, "FROZEN_MODULE_CATALOG_SIZE", 2):
            ledger = ledger_for(
                self.module("test:first", "accepted"),
                self.module("test:second", "pending"),
            )
            errors, _ = validate_ledger(ledger, check_sources=True, check_views=False)
            self.assertFalse(any("frozen GA module catalog size changed" in error for error in errors))

            ledger["modules"].append(self.module("test:accidental-expansion", "pending"))
            errors, _ = validate_ledger(ledger, check_sources=True, check_views=False)
            self.assertTrue(any("frozen GA module catalog size changed" in error for error in errors))

    def test_zero_credit_refresh_cannot_score_under_a_new_id(self) -> None:
        module = self.module("test:refresh", "accepted-scoped")
        module["receipt"] = "refresh-receipt.json"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            receipt_path = root / "refresh-receipt.json"
            for refresh_marker in (
                {"scoreIncrement": 0},
                {"additionalScorePoint": False},
                {"relatedScoredModuleId": "test:original"},
            ):
                with self.subTest(refresh_marker=refresh_marker):
                    receipt_path.write_text(json.dumps({
                        "schema": "vj.ga.module-receipt.v1",
                        "moduleId": "test:refresh",
                        **refresh_marker,
                    }), encoding="utf-8")
                    with patch.object(score_checker, "ROOT", root):
                        errors, _ = validate_ledger(
                            ledger_for(module), check_sources=False, check_views=False
                        )
                    self.assertTrue(any("refresh receipt cannot add" in error for error in errors))

    def test_independent_one_point_receipt_can_score(self) -> None:
        module = self.module("test:one", "accepted-scoped")
        module["receipt"] = "module-receipt.json"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "module-receipt.json").write_text(json.dumps({
                "schema": "vj.ga.module-receipt.v1",
                "moduleId": "test:one",
                "scoreIncrement": 1,
            }), encoding="utf-8")
            with patch.object(score_checker, "ROOT", root):
                errors, _ = validate_ledger(
                    ledger_for(module), check_sources=False, check_views=False
                )
            self.assertEqual(errors, [])

    def test_shared_evidence_cannot_score_modules_without_isolated_commands(self) -> None:
        ledger = ledger_for(
            self.module("test:first", "accepted"),
            self.module("test:second", "accepted"),
        )
        errors, _ = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertTrue(any("shared evidence" in error for error in errors))

    def test_module_owned_receipt_and_root_cannot_be_shared(self) -> None:
        first = self.module("test:first", "accepted")
        second = self.module("test:second", "accepted")
        first["receipt"] = second["receipt"] = "evidence/shared/receipt.json"
        first["evidenceRoot"] = second["evidenceRoot"] = "evidence/shared"
        errors, _ = validate_ledger(
            ledger_for(first, second), check_sources=False, check_views=False
        )
        self.assertTrue(any("module-owned" in error for error in errors))

    def test_one_test_selector_cannot_score_multiple_modules(self) -> None:
        first = self.module("test:first", "accepted")
        second = self.module("test:second", "accepted")
        first["command"] = second["command"] = (
            "VJ_GA_TEST_MODULE=shared_selector scripts/maintenance/vj_build.sh test"
        )
        errors = _shared_test_selector_errors([first, second])
        self.assertEqual(len(errors), 1)
        self.assertIn("each acceptance module needs its own selector", errors[0])

    def test_distinct_test_selectors_are_independent(self) -> None:
        first = self.module("test:first", "accepted")
        second = self.module("test:second", "accepted")
        first["command"] = "VJ_GA_TEST_MODULE=first scripts/maintenance/vj_build.sh test"
        second["command"] = "VJ_GA_TEST_MODULE=second scripts/maintenance/vj_build.sh test"
        self.assertEqual(_shared_test_selector_errors([first, second]), [])

    def test_declared_test_selector_requires_a_matching_command(self) -> None:
        module = self.module("test:first", "accepted")
        module["testModule"] = "first"
        errors = _shared_test_selector_errors([module])
        self.assertEqual(len(errors), 1)
        self.assertIn("without a module-specific command", errors[0])

    def test_cpp_test_command_requires_an_isolated_module_selector(self) -> None:
        module = self.module("p2:unscoped", "accepted-scoped")
        module["family"] = "p2-lifecycle"
        module["command"] = "scripts/maintenance/vj_build.sh test-host-loop-wake-batch"
        errors = _shared_test_selector_errors([module])
        self.assertTrue(any("without declaring its isolated testModule" in error for error in errors))

    def test_declared_test_selector_must_match_command(self) -> None:
        module = self.module("test:first", "accepted")
        module["testModule"] = "first"
        module["command"] = "VJ_GA_TEST_MODULE=other scripts/maintenance/vj_build.sh test"
        errors = _shared_test_selector_errors([module])
        self.assertTrue(any("but its command selects 'other'" in error for error in errors))

    def test_declared_test_selector_must_exist_in_current_test_sources(self) -> None:
        module = self.module("test:first", "accepted")
        module["testModule"] = "registered_module"
        module["command"] = (
            "VJ_GA_TEST_MODULE=registered_module scripts/maintenance/vj_build.sh test"
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            test_dir = root / "engine/cpp/tests"
            test_dir.mkdir(parents=True)
            (test_dir / "sample_test.cpp").write_text(
                'modules.run("registered_module", registered_module);\n',
                encoding="utf-8",
            )
            with patch.object(score_checker, "ROOT", root):
                self.assertEqual(_shared_test_selector_errors([module]), [])

                module["testModule"] = "removed_module"
                module["command"] = (
                    "VJ_GA_TEST_MODULE=removed_module scripts/maintenance/vj_build.sh test"
                )
                errors = _shared_test_selector_errors([module])
        self.assertEqual(len(errors), 1)
        self.assertIn("has no current test-source registration", errors[0])

    def test_direct_module_argument_is_an_isolated_selector(self) -> None:
        module = self.module("test:first", "accepted")
        module["testModule"] = "registered_module"
        module["command"] = "env -u VJ_GA_TEST_MODULE test-binary --module registered_module"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            test_dir = root / "engine/cpp/tests"
            test_dir.mkdir(parents=True)
            (test_dir / "sample_test.cpp").write_text(
                'modules.run("registered_module", registered_module);\n',
                encoding="utf-8",
            )
            with patch.object(score_checker, "ROOT", root):
                self.assertEqual(_shared_test_selector_errors([module]), [])

    def test_module_receipt_must_use_the_recorded_test_selector(self) -> None:
        module = self.module("test:first", "accepted")
        module["testModule"] = "current_module"
        module["receipt"] = "receipt.json"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "receipt.json").write_text(json.dumps({
                "schema": "vj.ga.module-receipt.v1",
                "testModule": "stale_module",
                "command": "VJ_GA_TEST_MODULE=stale_module test-binary",
            }), encoding="utf-8")
            with patch.object(score_checker, "ROOT", root):
                errors = _test_module_receipt_errors([module])
        self.assertEqual(len(errors), 2)
        self.assertTrue(any("differs from receipt selector" in error for error in errors))
        self.assertTrue(any("receipt command does not select" in error for error in errors))

    def test_distinct_test_selectors_cannot_share_one_named_callback(self) -> None:
        first = self.module("test:first", "accepted")
        first["testModule"] = "first_module"
        first["command"] = (
            "VJ_GA_TEST_MODULE=first_module scripts/maintenance/vj_build.sh test"
        )
        second = self.module("test:second", "accepted")
        second["testModule"] = "second_module"
        second["command"] = (
            "VJ_GA_TEST_MODULE=second_module scripts/maintenance/vj_build.sh test"
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            test_dir = root / "engine/cpp/tests"
            test_dir.mkdir(parents=True)
            (test_dir / "sample_test.cpp").write_text(
                'modules.run("first_module", shared_callback);\n'
                'modules.run("second_module", shared_callback);\n',
                encoding="utf-8",
            )
            with patch.object(score_checker, "ROOT", root):
                errors = _shared_test_selector_errors([first, second])
        self.assertTrue(any(
            "each acceptance module needs its own test function" in error
            for error in errors
        ))

    def test_pending_diagnostic_requires_an_executable_command(self) -> None:
        module = self.module("p3:stale-placeholder", "pending")
        module["family"] = "p3-trace-admission"
        errors = _shared_test_selector_errors([module])
        self.assertEqual(len(errors), 1)
        self.assertIn("pending diagnostic module needs an executable isolated command", errors[0])

    def test_one_module_may_reference_its_root_through_multiple_fields(self) -> None:
        module = self.module("test:first", "accepted")
        module["evidenceRoot"] = "evidence/test:first"
        module["isolatedEvidenceRoot"] = "evidence/test:first"
        errors, _ = validate_ledger(
            ledger_for(module), check_sources=False, check_views=False
        )
        self.assertEqual(errors, [])

    def test_pending_module_requires_an_isolated_evidence_root(self) -> None:
        module = self.module("test:pending", "pending")
        module.pop("evidenceRoot")
        errors, _ = validate_ledger(
            ledger_for(module), check_sources=False, check_views=False
        )
        self.assertIn("test:pending: pending module has no isolated evidence root", errors)

    def test_x86_performance_module_cannot_qualify_ga(self) -> None:
        module = self.module("p1:benchmark", "accepted-scoped")
        module.update({
            "family": "p1-performance-measurement",
            "target": "x86_64-linux-gnu under Docker",
            "acceptance": "Matched throughput and p95 performance comparison",
        })
        errors = _target_policy_errors([module])
        self.assertEqual(len(errors), 1)
        self.assertIn("correctness-only", errors[0])

    def test_x86_docker_correctness_module_remains_eligible(self) -> None:
        module = self.module("p3:x86-correctness", "accepted-scoped")
        module.update({
            "target": "x86_64-linux-gnu under Docker; correctness only",
            "acceptance": "Pass the isolated HTTP cancellation correctness scenarios.",
        })
        self.assertEqual(_target_policy_errors([module]), [])

    def test_arm64_performance_module_remains_eligible(self) -> None:
        module = self.module("p1:arm64-performance", "accepted-scoped")
        module.update({
            "family": "p1-performance-measurement",
            "target": "aarch64-macos native",
            "acceptance": "Matched throughput and p95 performance comparison",
        })
        self.assertEqual(_target_policy_errors([module]), [])

    def test_shared_index_can_reference_independent_module_commands(self) -> None:
        first = self.module("test:first", "accepted")
        second = self.module("test:second", "accepted")
        first["command"] = "VJ_GA_TEST_MODULE=first make test-module"
        second["command"] = "VJ_GA_TEST_MODULE=second make test-module"
        first["receipt"] = "evidence/first/receipt.json"
        second["receipt"] = "evidence/second/receipt.json"
        first["evidenceRoot"] = "evidence/first"
        second["evidenceRoot"] = "evidence/second"
        errors, result = validate_ledger(
            ledger_for(first, second), check_sources=False, check_views=False
        )
        self.assertEqual(errors, [])
        self.assertEqual(result["accepted"], 2)

    def test_shared_index_with_commands_but_no_module_owned_results_is_rejected(self) -> None:
        first = self.module("test:first", "accepted")
        second = self.module("test:second", "accepted")
        first["command"] = "VJ_GA_TEST_MODULE=first make test-module"
        second["command"] = "VJ_GA_TEST_MODULE=second make test-module"
        errors, _ = validate_ledger(
            ledger_for(first, second), check_sources=False, check_views=False
        )
        self.assertTrue(any("module-owned receipts or evidence roots" in error for error in errors))

    def test_non_unit_weight_is_rejected(self) -> None:
        module = self.module("test:one", "accepted")
        module["scoreIncrement"] = 2
        errors, _ = validate_ledger(ledger_for(module), check_sources=False, check_views=False)
        self.assertIn("test:one: score increment must be exactly one", errors)

    def test_family_rollup_cannot_create_a_second_score(self) -> None:
        ledger = ledger_for(self.module("test:one", "accepted"))
        ledger["rollups"]["optimization:p1-example"] = {
            "moduleId": "optimization:p1-example",
            "family": "optimization-contract",
            "status": "accepted-scoped",
            "scoreIncrement": 0,
            "scoredSeparately": True,
            "evidence": "parent-integration.json",
        }
        errors, _ = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertIn("optimization:p1-example: rollups cannot create a score", errors)

    def test_percentage_must_reconcile_with_unique_module_rows(self) -> None:
        ledger = ledger_for(self.module("test:one", "accepted"))
        ledger["overall"]["percent"] = 83.06
        errors, _ = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertIn("overall percentage or remaining count does not reconcile", errors)

    def test_duplicate_overall_score_view_is_rejected(self) -> None:
        text = "| Family | Latest value |\n|---|---:|\n| Overall accepted modules | 114/140 |"
        self.assertTrue(_has_duplicate_overall_score_row(text))
        self.assertFalse(_has_duplicate_overall_score_row("| Follow-up checkpoints | 21/35 |"))

    def test_family_summary_must_reconcile_with_module_rows(self) -> None:
        errors = _source_summary_errors(
            "release-gate family",
            {"passed": 18, "total": 26, "percent": 69.23076923076923},
            passed=18,
            total=26,
        )
        self.assertEqual(errors, [])

    def test_family_summary_rejects_independent_or_stale_score(self) -> None:
        errors = _source_summary_errors(
            "release-gate family",
            {"passed": 19, "total": 27, "percent": 70.37},
            passed=18,
            total=26,
        )
        self.assertEqual(len(errors), 3)

    def test_family_summary_rejects_wrong_percent(self) -> None:
        errors = _source_summary_errors(
            "follow-up family",
            {"passed": 21, "total": 35, "percent": 83.06},
            passed=21,
            total=35,
        )
        self.assertEqual(errors, ["follow-up family: family percentage differs from its module rows"])

    def test_family_summary_uses_display_precision(self) -> None:
        errors = _source_summary_errors(
            "follow-up family",
            {"passed": 20, "total": 35, "percent": 57.14},
            passed=20,
            total=35,
        )
        self.assertEqual(errors, [])

    def test_current_candidate_unknown_does_not_erase_scoped_module_credit(self) -> None:
        release = {
            "catalog": {"denominator": 2},
            "cumulative": {"passed": 1, "passedGateIds": ["X01"], "percent": 50.0, "total": 2},
            "cumulativeGateEvidence": {"X01": {"evidence": "scoped-result.json"}},
        }
        modules = [
            {"moduleId": "gate:X01", "family": "release-gate", "status": "accepted-scoped-cumulative",
             "evidence": "docs/plan/vj-ga-cumulative-verified-progress-20261103.json#cumulativeGateEvidence[X01]"},
            {"moduleId": "gate:X02", "family": "release-gate", "status": "pending",
             "evidence": "docs/plan/metrics/vj-ga-release-readiness-inventory-20261103-rc1.json#items[X02]"},
        ]
        candidate = {"items": []}
        current = {"items": [{"id": "X01", "status": "unknown"}, {"id": "X02", "status": "unknown"}]}

        errors = _release_gate_errors(
            modules,
            release,
            candidate,
            [],
            current,
            ROOT / "docs/plan/metrics/candidate-inventory.json",
        )

        self.assertEqual(errors, [])

    def test_release_module_must_point_to_its_own_gate_evidence(self) -> None:
        release = {
            "catalog": {"denominator": 1},
            "cumulative": {"passed": 1, "passedGateIds": ["X01"], "percent": 100.0, "total": 1},
            "cumulativeGateEvidence": {"X01": {"evidence": "scoped-result.json"}},
        }
        modules = [{
            "moduleId": "gate:X01", "family": "release-gate", "status": "accepted-scoped-cumulative",
            "evidence": "docs/plan/vj-ga-cumulative-verified-progress-20261103.json#cumulative.passedGateIds",
        }]

        errors = _release_gate_errors(
            modules,
            release,
            {"items": []},
            [],
            {"items": [{"id": "X01", "status": "unknown"}]},
            ROOT / "docs/plan/metrics/candidate-inventory.json",
        )

        self.assertIn("gate:X01: evidence must point to its own inventory item", errors)

    def test_open_module_view_lists_each_pending_row_once(self) -> None:
        ledger = ledger_for(
            self.module("test:accepted", "accepted"),
            self.module("test:pending", "pending"),
        )

        table = _open_modules_table(ledger)

        self.assertIn("`test:pending`", table)
        self.assertNotIn("`test:accepted`", table)
        self.assertEqual(table.count("`test:pending`"), 1)

    def test_family_progress_is_a_view_of_one_point_module_rows(self) -> None:
        ledger = ledger_for(
            self.module("test:scoped", "accepted-scoped"),
            self.module("test:pending", "pending"),
        )

        table = _family_modules_table(ledger)

        self.assertIn("| Test | **1/2** | 50.00% |", table)
        self.assertEqual(table.count("**1/2**"), 1)

    def test_followup_score_view_uses_pending_checkpoint_modules(self) -> None:
        ledger = {
            "asOf": "2026-11-13",
            "families": {"followup-checkpoint": {"passed": 1, "total": 2}},
            "modules": [
                {"moduleId": "checkpoint:1.1", "family": "followup-checkpoint", "status": "accepted-scoped"},
                {"moduleId": "checkpoint:1.2", "family": "followup-checkpoint", "status": "pending"},
            ],
        }

        block = _followup_family_score_block(ledger)

        self.assertIn("**1/2 (50.00%)**", block)
        self.assertIn("1 modules remain open: `checkpoint:1.2`", block)
        self.assertIn("not a second overall score", block)

    def test_refresh_updates_family_module_id_view(self) -> None:
        ledger = ledger_for(
            self.module("test:first", "accepted"),
            self.module("test:second", "pending"),
        )
        ledger["families"]["test"]["moduleIds"] = ["test:first"]

        recompute_summaries(ledger)

        self.assertEqual(
            ledger["families"]["test"]["moduleIds"],
            ["test:first", "test:second"],
        )
        errors, _ = validate_ledger(ledger, check_sources=False, check_views=False)
        self.assertEqual(errors, [])

    def test_trace_lifecycle_point_requires_its_own_isolated_receipt(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            receipt_path = root / "evidence/module-receipt.json"
            output_path = root / "evidence/module.stdout.txt"
            output_path.parent.mkdir(parents=True)
            output = b"GA test module passed [+1/1]: trace_invalidation\n"
            output_path.write_bytes(output)
            receipt = {
                "schema": "vj.ga.module-receipt.v1",
                "moduleId": "p3-trace-invalidation",
                "family": "p3-trace-lifecycle",
                "status": "accepted-scoped",
                "scoreIncrement": 1,
                "testModule": "trace_invalidation",
                "result": {
                    "status": "passed",
                    "retainedOutput": "evidence/module.stdout.txt",
                    "retainedOutputSha256": hashlib.sha256(output).hexdigest(),
                },
            }
            receipt_path.write_text(json.dumps(receipt), encoding="utf-8")
            row = {
                "moduleId": "p3-trace-invalidation",
                "family": "p3-trace-lifecycle",
                "status": "accepted-scoped",
                "evidence": "evidence/module-receipt.json",
            }

            self.assertEqual(_trace_lifecycle_receipt_errors([row], root), [])

            receipt["moduleId"] = "p3-other-module"
            receipt_path.write_text(json.dumps(receipt), encoding="utf-8")
            errors = _trace_lifecycle_receipt_errors([row], root)
            self.assertIn(
                "p3-trace-invalidation: trace lifecycle receipt does not prove its own one-point module",
                errors,
            )


if __name__ == "__main__":
    unittest.main()
