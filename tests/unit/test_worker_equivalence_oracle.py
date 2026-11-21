"""Publication evidence must reject unvalidated clocks, counts and unrelated effects."""
import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import check_vjblog_worker_equivalence as worker


class WorkerOracleTests(unittest.TestCase):
    def test_expected_native_failure_diagnostics_are_exact_and_sanitized(self):
        def diagnostic(code="SQLITE_CONSTRAINT_TRIGGER", errno=1811, **changes):
            value={"code":code,"errno":errno,"lastNativeOperation":"run","writer":True,"leaseId":"1"}
            value.update(changes)
            return "SQLite operation failure: "+json.dumps(value)
        worker.validate_stderr("node","sqlFailure",[worker.POLICY,diagnostic()])
        worker.validate_stderr("node","nativeCancel",[worker.POLICY,diagnostic("SQLITE_INTERRUPT",9)])
        worker.validate_stderr("node","once",[worker.POLICY])
        worker.validate_stderr("vj","sqlFailure",[])
        for lines in [[worker.POLICY], [worker.POLICY,diagnostic(),diagnostic()],
                [worker.POLICY,diagnostic(errno=True)], [worker.POLICY,diagnostic(code="SQLITE_BUSY")],
                [worker.POLICY,diagnostic(message="private SQL")], [worker.POLICY,diagnostic(writer=False)],
                [worker.POLICY,diagnostic(leaseId="0")], [worker.POLICY,"unexpected stack trace"]]:
            with self.subTest(lines=lines),self.assertRaises(RuntimeError):
                worker.validate_stderr("node","sqlFailure",lines)
        with self.assertRaises(RuntimeError):worker.validate_stderr("node","once",[worker.POLICY,diagnostic()])
        with self.assertRaises(RuntimeError):worker.validate_stderr("vj","sqlFailure",[diagnostic()])

    def test_historical_worker_seal_cannot_authorize_current_pairing(self):
        import os
        import correctness_admission as admission
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary); gate = root / 'gate.json'; active = root / 'active.json'
            gate.write_text(json.dumps({'replacementCorrectnessGate':'candidate-current-producer-correctness-acquisition'}))
            (root/'correctness-prerequisite-seal.json').write_text(json.dumps({'state':'passed-current-declared-correctness-prerequisite'}))
            active.write_text(json.dumps({'schema':1,'state':'suspended','reason':'old worker seal is not current proof'}))
            with patch.object(admission,'ADMISSION',active), patch.dict(os.environ,{'VJ_ALLOW_CANDIDATE_CORRECTNESS':'1'}):
                with self.assertRaises(ValueError):
                    admission.qualify_gate(gate,root/'binary',candidate_mode=True)

    def fixture(self):
        rows = []
        for identity in range(1, 8):
            rows.append([identity, "title", "slug" + str(identity), "", "body", "html", "scheduled",
                         None, "", "", 1, "2000-01-01 00:00:00", "2025-01-01 00:00:00", "2025-01-01 00:00:00"])
        columns = ["id", "title", "slug", "excerpt", "body_source", "body_html", "status",
                   "cover_media_id", "seo_title", "seo_description", "author_id", "published_at",
                   "created_at", "updated_at"]
        return {"schema": [["table", "posts", "posts", "CREATE TABLE posts(...)"]],
                "postColumns": columns, "rows": {"posts": rows, "users": [[1, "admin"]]}}

    def test_clock_normalization_requires_the_actual_commit_window(self):
        before = self.fixture()
        after = copy.deepcopy(before)
        after["rows"]["posts"][0][6] = "published"
        after["rows"]["posts"][0][13] = "2026-10-19 00:00:00"
        stamp = 1792368000
        accepted = worker.canonical_state(before, after, {1}, stamp, stamp + 1)
        self.assertEqual(accepted["rows"]["posts"][0][13], "<validated-publication-clock>")
        with self.assertRaises(RuntimeError):
            worker.canonical_state(before, after, {1}, stamp + 10, stamp + 11)

    def test_millisecond_clock_requires_the_actual_commit_window(self):
        before = self.fixture()
        after = copy.deepcopy(before)
        after["rows"]["posts"][0][6] = "published"
        after["rows"]["posts"][0][13] = "2026-10-19 00:00:00.500"
        stamp = 1792368000
        worker.canonical_state(before, after, {1}, stamp + .4, stamp + .6)
        with self.assertRaisesRegex(RuntimeError, "unvalidated publication timestamp"):
            worker.canonical_state(before, after, {1}, stamp + .6, stamp + .7)

    def test_unrelated_row_table_schema_and_population_changes_reject(self):
        before = self.fixture()
        for change in (lambda state: state["rows"]["posts"][2].__setitem__(6, "published"),
                       lambda state: state["rows"]["users"].append([2, "unexpected"]),
                       lambda state: state["schema"].append(["table", "extra", "extra", "SQL"]),
                       lambda state: state["rows"]["posts"].pop()):
            after = copy.deepcopy(before)
            change(after)
            with self.subTest(change=change), self.assertRaises(RuntimeError):
                worker.canonical_state(before, after, set(), 0, 1)

    def test_reordered_columns_preserve_unrelated_private_flag(self):
        before = self.fixture()
        before["postColumns"].insert(0, "is_private")
        for row in before["rows"]["posts"]:
            row.insert(0, 0)
        after = copy.deepcopy(before)
        post = after["rows"]["posts"][0]
        post[before["postColumns"].index("status")] = "published"
        post[before["postColumns"].index("updated_at")] = "2026-10-19 00:00:00"
        stamp = 1792368000
        worker.canonical_state(before, after, {1}, stamp, stamp + 1)
        post[0] = 1
        with self.assertRaisesRegex(RuntimeError, "unexpected post effect: 1"):
            worker.canonical_state(before, after, {1}, stamp, stamp + 1)

    def test_publication_history_rejects_unexpected_revision_and_run_effects(self):
        before = self.fixture()
        before["rows"].update(post_revisions=[], publication_runs=[], post_categories=[[1, 4]], post_tags=[[1, 8]])
        after = copy.deepcopy(before)
        stamp = 1792368000
        clock = "2026-10-19 00:00:00"
        after["rows"]["posts"][0][6] = "published"
        after["rows"]["posts"][0][13] = clock
        after["rows"]["post_revisions"] = [
            [1, 1, "title", "slug1", "", "body", "html", "published", 0, "", "",
             "2000-01-01 00:00:00", "4", "8", 0, "", "Scheduled publisher", clock, None]
        ]
        after["rows"]["publication_runs"] = [[1, "ok", 1, "", clock]]
        worker.canonical_state(before, after, {1}, stamp, stamp + 1, publication_batches=(1,))
        for table, column, value, message in (
            ("post_revisions", 16, "Unexpected editor", "unexpected publication revision effect"),
            ("publication_runs", 2, 2, "unexpected publication run effect"),
            ("publication_runs", 4, "2026-10-19 00:00:09", "unvalidated publication timestamp"),
        ):
            tampered = copy.deepcopy(after)
            tampered["rows"][table][0][column] = value
            with self.subTest(table=table, column=column), self.assertRaisesRegex(RuntimeError, message):
                worker.canonical_state(before, tampered, {1}, stamp, stamp + 1, publication_batches=(1,))

    def test_unknown_stdout_and_boolean_count_do_not_pass(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            runtime = directory / "runtime"
            process = type("Observed", (), {"directory": directory})()
            header = "=== VJ Blog Publish Worker ===\nRoot: " + str(runtime) + "\n"
            (directory / "stdout").write_text(header + '[publish-worker] {"status":"ok","published_count":false,"message":""}\n')
            values = worker.read_output(process, runtime)
            self.assertFalse(worker.json_equal(values, [worker.result(0)]))
            (directory / "stdout").write_text(header + "unrecognized output\n")
            with self.assertRaises(RuntimeError):
                worker.read_output(process, runtime)

    def test_data_directory_files_are_not_omitted(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "data").mkdir()
            (root / "data/vjblog.db").write_bytes(b"SQLite")
            before = worker.inventory(root)
            (root / "data/unexpected.log").write_text("effect")
            after = worker.inventory(root)
            self.assertNotEqual(before, after)
            self.assertIn("data/unexpected.log", after["files"])

    def test_gate_rejection_precedes_any_process_or_evidence_acquisition(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            gate = root / "gate.json"
            gate.write_text("{}")
            output = root / "evidence"
            with patch.object(sys, "argv", ["checker", str(root / "binary"), "--gate", str(gate),
                                           "--seed", str(root / "seed.db"), "--evidence", str(output)]), \
                    patch.object(worker, "Process") as process:
                with self.assertRaises(ValueError):
                    worker.main()
                process.assert_not_called()
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
