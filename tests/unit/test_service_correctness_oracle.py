"""Acceptance must reject plausible-looking but invalid HTTP responses."""
import hashlib
import importlib.util
from pathlib import Path
import sys
import tempfile
import subprocess
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "service_correctness", ROOT / "scripts/checks/product/check_vj_service_correctness.py"
)
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class ResponseOracleTests(unittest.TestCase):
    def test_leased_port_uses_runner_assignment_and_keeps_standalone_fallback(self):
        with patch.dict(MODULE.os.environ, {"VJBLOG_PORT": "42017"}):
            self.assertEqual(MODULE.leased_port("VJBLOG_PORT"), 42017)
        with patch.dict(MODULE.os.environ, {"VJBLOG_PORT": "not-a-port"}):
            with self.assertRaisesRegex(MODULE.CheckFailure, "must be a TCP port number"):
                MODULE.leased_port("VJBLOG_PORT")
        with patch.dict(MODULE.os.environ, {}, clear=True), patch.object(MODULE, "free_port", return_value=41001):
            self.assertEqual(MODULE.leased_port("VJBLOG_PORT"), 41001)

    def test_v39_candidate_memory_counters_are_preserved_for_tier_coverage(self):
        profile = {
            "schema": "vj-component-cost/v39",
            "candidateGeneration": {
                "submitted": 3,
                "published": 2,
                "failed": 1,
                "lastFailure": "diagnostic text omitted from normalized evidence",
                "memory": {"completedAttempts": 3, "peakReservedBytes": 4096,
                           "quotaBytes": 8192},
            },
        }
        normalized = MODULE.candidate_generation_observation(profile)
        self.assertEqual(normalized, {
            "submitted": 3,
            "published": 2,
            "failed": 1,
            "memory": {"completedAttempts": 3, "peakReservedBytes": 4096,
                       "quotaBytes": 8192},
        })

        del profile["candidateGeneration"]
        with self.assertRaisesRegex(MODULE.CheckFailure, "missing candidate generation"):
            MODULE.candidate_generation_observation(profile)

    def test_v41_candidate_owner_reservation_is_preserved(self):
        profile = {
            "schema": "vj-component-cost/v41",
            "candidateGeneration": {
                "submitted": 2,
                "published": 1,
                "failed": 1,
                "lastFailure": "optimized candidate cancelled",
                "memory": {"completedAttempts": 2, "peakReservedBytes": 4096,
                           "maxOwnerReservedBytesAfterAttempt": 3072, "quotaBytes": 8192},
            },
        }
        normalized = MODULE.candidate_generation_observation(profile)
        self.assertEqual(normalized["memory"]["maxOwnerReservedBytesAfterAttempt"], 3072)

    def test_v42_candidate_owner_reservation_is_preserved(self):
        profile = {
            "schema": "vj-component-cost/v42",
            "candidateGeneration": {
                "submitted": 1,
                "published": 1,
                "failed": 0,
                "memory": {"completedAttempts": 1, "peakReservedBytes": 4096,
                           "maxOwnerReservedBytesAfterAttempt": 2048, "quotaBytes": 8192},
            },
        }
        normalized = MODULE.candidate_generation_observation(profile)
        self.assertEqual(normalized["memory"]["maxOwnerReservedBytesAfterAttempt"], 2048)

    def test_v43_preserves_owner_local_and_shared_budget_high_waters(self):
        profile = {
            "schema": "vj-component-cost/v43",
            "candidateGeneration": {
                "submitted": 1,
                "published": 1,
                "failed": 0,
                "memory": {
                    "completedAttempts": 1,
                    "peakReservedBytes": 4096,
                    "ownerPeakReservedBytes": 2048,
                    "maxOwnerReservedBytesAfterAttempt": 1024,
                    "quotaBytes": 8192,
                },
            },
        }
        normalized = MODULE.candidate_generation_observation(profile)
        self.assertEqual(normalized["memory"]["peakReservedBytes"], 4096)
        self.assertEqual(normalized["memory"]["ownerPeakReservedBytes"], 2048)
        self.assertEqual(normalized["memory"]["maxOwnerReservedBytesAfterAttempt"], 1024)

    def test_canonical_response_digest_masks_only_declared_runtime_values(self):
        first = MODULE.json.dumps({
            "access_token": "token-one",
            "refresh_token": "refresh-one",
            "published_at": "2026-11-03T10:00:00Z",
            "app": {"root_dir": "/tmp/lane-one", "status": "ok"},
            "post": {"id": 7, "status": "published"},
        }, sort_keys=True).encode()
        second = MODULE.json.dumps({
            "access_token": "token-two",
            "refresh_token": "refresh-two",
            "published_at": "2026-11-03T10:00:02Z",
            "app": {"root_dir": "/tmp/lane-two", "status": "ok"},
            "post": {"id": 7, "status": "published"},
        }, sort_keys=True).encode()
        first_hash, counts = MODULE.canonical_response_summary(first, "application/json")
        second_hash, second_counts = MODULE.canonical_response_summary(second, "application/json")
        self.assertEqual(first_hash, second_hash)
        self.assertEqual(counts, {"token": 2, "timestamp": 1, "runtimePath": 1})
        self.assertEqual(counts, second_counts)

        changed_business_state = second.replace(b'"published"', b'"draft"')
        changed_hash, _ = MODULE.canonical_response_summary(changed_business_state, "application/json")
        self.assertNotEqual(first_hash, changed_hash)

        plain = b"opaque non-JSON response"
        plain_hash, plain_counts = MODULE.canonical_response_summary(plain, "text/plain")
        self.assertEqual(plain_hash, hashlib.sha256(plain).hexdigest())
        self.assertEqual(plain_counts, {})

    def test_canonical_digest_masks_only_runtime_paths_at_declared_response_locations(self):
        first = MODULE.json.dumps({
            "database": {"url": "sqlite:/tmp/a/data/vjblog.db"},
            "media": [{"storage_path": "/media/uploads/a.png"}],
            "preview_url": "/media/uploads/a.png",
            "settings": {"site_about_url": "https://example.test/a"},
        }, sort_keys=True).encode()
        second = MODULE.json.dumps({
            "database": {"url": "sqlite:/tmp/b/data/vjblog.db"},
            "media": [{"storage_path": "/media/uploads/b.png"}],
            "preview_url": "/media/uploads/b.png",
            "settings": {"site_about_url": "https://example.test/a"},
        }, sort_keys=True).encode()
        self.assertEqual(
            MODULE.canonical_response_summary(first, "application/json")[0],
            MODULE.canonical_response_summary(second, "application/json")[0],
        )
        changed_business_url = second.replace(b"https://example.test/a", b"https://example.test/b")
        self.assertNotEqual(
            MODULE.canonical_response_summary(first, "application/json")[0],
            MODULE.canonical_response_summary(changed_business_url, "application/json")[0],
        )

    def test_json_difference_paths_expose_field_locations_without_values(self):
        paths = MODULE.json_difference_paths(
            {"post": {"title": "private A", "status": "published"}},
            {"post": {"title": "private B", "status": "published"}},
        )
        self.assertEqual(paths, ["$/post/title"])
        self.assertNotIn("private", " ".join(paths))

    def test_cross_lane_response_comparison_requires_matching_canonical_hashes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for lane in ["source", "program", "aot"]:
                for workload in ["express", "blog/api"]:
                    directory = root / lane / workload
                    directory.mkdir(parents=True)
                    MODULE.write_json(directory / "request-0000.json", {
                        "validated": True,
                        "bodySha256": hashlib.sha256(("raw-" + lane).encode()).hexdigest(),
                        "canonicalBodySha256": "a" * 64,
                        "status": 200,
                        "bodyBytes": 20,
                    })
                    MODULE.CANONICAL_RESPONSE_PROJECTIONS[(lane, workload, "request-0000")] = {"value": "same"}
            comparison = MODULE.compare_cross_lane_responses(root, ["source", "program", "aot"])
            self.assertTrue(comparison["canonicalResponseHashesMatch"])
            self.assertEqual(comparison["workloads"]["blog/api"]["rawBodyHashDifferenceCount"], 1)

            record = MODULE.strict_json((root / "aot" / "blog/api" / "request-0000.json").read_bytes())
            record["canonicalBodySha256"] = "b" * 64
            MODULE.write_json(root / "aot" / "blog/api" / "request-0000.json", record)
            MODULE.CANONICAL_RESPONSE_PROJECTIONS[("aot", "blog/api", "request-0000")] = {"value": "different"}
            mismatch = MODULE.compare_cross_lane_responses(root, ["source", "program", "aot"])
            self.assertFalse(mismatch["canonicalResponseHashesMatch"])
            self.assertEqual(
                mismatch["workloads"]["blog/api"]["canonicalBodyDifferencePaths"]["request-0000.json"],
                ["$/value"],
            )

    def test_selected_blog_workload_maps_to_its_request_receipt_root(self):
        self.assertEqual(MODULE.response_comparison_workloads(["blog"]), ("blog/api",))
        self.assertEqual(
            MODULE.response_comparison_workloads(["express", "blog"]),
            ("express", "blog/api"),
        )
        self.assertEqual(MODULE.response_comparison_workloads([]), ())

    def test_cross_lane_response_comparison_rejects_status_mismatch(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for lane, status in (("source", 200), ("program", 201)):
                directory = root / lane / "express"
                directory.mkdir(parents=True)
                MODULE.write_json(directory / "request-0000.json", {
                    "validated": True,
                    "bodySha256": "a" * 64,
                    "canonicalBodySha256": "a" * 64,
                    "status": status,
                    "bodyBytes": 2,
                })
            result = MODULE.compare_cross_lane_responses(root, ["source", "program"], ("express",))
            self.assertTrue(result["canonicalResponseHashesMatch"])
            self.assertFalse(result["statusesMatch"])
            self.assertEqual(result["status"], "mismatch")

    def test_cross_lane_mismatch_is_reported_without_in_memory_projections(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for lane, digest in (("source", "a" * 64), ("program", "b" * 64)):
                directory = root / lane / "express"
                directory.mkdir(parents=True)
                MODULE.write_json(directory / "request-external.json", {
                    "validated": True, "bodySha256": digest,
                    "canonicalBodySha256": digest, "status": 200, "bodyBytes": 2,
                })
            result = MODULE.compare_cross_lane_responses(root, ["source", "program"], ("express",))
            self.assertEqual(result["status"], "mismatch")
            self.assertEqual(result["workloads"]["express"]["canonicalBodyDifferencePathsUnavailable"],
                             ["request-external.json"])

    def test_blog_cancellation_is_a_separate_workload_and_omits_worker(self):
        self.assertEqual(
            MODULE.program_names_for_workloads(["blog-cancellation"]),
            {"migration", "api"},
        )
        self.assertEqual(
            MODULE.program_names_for_workloads(["blog"]),
            {"migration", "api", "worker"},
        )
        self.assertEqual(MODULE.response_comparison_workloads(["blog-cancellation"]), ())

    def test_blog_seed_timestamps_are_stable_across_fresh_migrations(self):
        with tempfile.TemporaryDirectory() as temporary:
            database = Path(temporary) / "blog.db"
            with MODULE.closing(MODULE.sqlite3.connect(database)) as connection:
                connection.execute(
                    "CREATE TABLE posts (id INTEGER PRIMARY KEY, slug TEXT UNIQUE, published_at TEXT, "
                    "created_at TEXT NOT NULL, updated_at TEXT NOT NULL)"
                )
                connection.executemany(
                    "INSERT INTO posts (slug,published_at,created_at,updated_at) VALUES (?, ?, ?, ?)",
                    [
                        ("hello-vjblog", "2026-11-03 05:40:00", "2026-11-03 05:40:00", "2026-11-03 05:40:00"),
                        ("scheduled-example", "2026-11-04 05:40:00", "2026-11-03 05:40:00", "2026-11-03 05:40:00"),
                    ],
                )
                connection.commit()

            MODULE.normalize_blog_seed_timestamps(database)
            self.assertEqual(MODULE.rows(
                database, "SELECT slug,published_at,created_at,updated_at FROM posts ORDER BY id"
            ), [
                ("hello-vjblog", MODULE.BLOG_FIXTURE_PUBLISHED_AT,
                 MODULE.BLOG_FIXTURE_PUBLISHED_AT, MODULE.BLOG_FIXTURE_PUBLISHED_AT),
                ("scheduled-example", MODULE.BLOG_FIXTURE_SCHEDULED_AT,
                 MODULE.BLOG_FIXTURE_PUBLISHED_AT, MODULE.BLOG_FIXTURE_PUBLISHED_AT),
            ])

    def test_database_state_summary_omits_secrets_and_normalizes_dynamic_tokens(self):
        with tempfile.TemporaryDirectory() as temporary:
            database = Path(temporary) / "blog.db"
            with MODULE.closing(MODULE.sqlite3.connect(database)) as connection:
                connection.executescript(
                    "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, password_hash TEXT, created_at TEXT);"
                    "CREATE TABLE posts (id INTEGER PRIMARY KEY, slug TEXT, status TEXT, body_source TEXT, created_at TEXT);"
                    "CREATE TABLE refresh_tokens (id INTEGER PRIMARY KEY, token_hash TEXT, family_id TEXT, "
                    "user_id INTEGER, used_at TEXT, revoked_at TEXT, replaced_by_hash TEXT);"
                    "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT);"
                )
                connection.execute("INSERT INTO users VALUES (1, 'admin', 'first-password-hash', 'time-one')")
                connection.execute("INSERT INTO posts VALUES (1, 'fixture-post', 'draft', 'content', 'time-one')")
                connection.execute(
                    "INSERT INTO refresh_tokens VALUES (1, 'first-token-hash', 'first-family', 1, '', '', '')"
                )
                connection.execute("INSERT INTO site_settings VALUES ('api_secret', 'first-secret')")
                connection.commit()

            first = MODULE.database_state_summary(database)
            with MODULE.closing(MODULE.sqlite3.connect(database)) as connection:
                connection.execute("UPDATE users SET password_hash='second-password-hash', created_at='time-two'")
                connection.execute("UPDATE refresh_tokens SET token_hash='second-token-hash', family_id='second-family'")
                connection.execute("UPDATE site_settings SET value='second-secret'")
                connection.commit()
            second = MODULE.database_state_summary(database)
            self.assertEqual(first["semanticStateSha256"], second["semanticStateSha256"])
            serialized = MODULE.json.dumps(first, sort_keys=True)
            for secret in ["first-password-hash", "first-token-hash", "first-family", "first-secret"]:
                self.assertNotIn(secret, serialized)

            with MODULE.closing(MODULE.sqlite3.connect(database)) as connection:
                connection.execute("UPDATE posts SET status='published'")
                connection.commit()
            third = MODULE.database_state_summary(database)
            self.assertNotEqual(second["semanticStateSha256"], third["semanticStateSha256"])

    def test_cross_lane_database_state_comparison_requires_semantic_equality(self):
        shared = {"integrity": "ok", "semanticStateSha256": "same", "tables": {"posts": {}}}
        equal = MODULE.compare_database_state_summaries({"source": shared, "program": shared, "aot": shared})
        self.assertTrue(equal["allLaneStatesEqual"])
        self.assertEqual(equal["status"], "passed")
        different = MODULE.compare_database_state_summaries({
            "source": shared,
            "program": {**shared, "semanticStateSha256": "different"},
        })
        self.assertFalse(different["allLaneStatesEqual"])
        self.assertEqual(different["status"], "mismatch")

    def test_program_inputs_exclude_zig_cache_but_track_build_sources(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            binary = root / "artifact/bin/vj"
            source = root / "build/platform.zig"
            cached = root / "build/.zig-cache/o/generated/dependencies.zig"
            for path in (binary, source, cached):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("initial")
            with patch.object(MODULE, "PACKAGE_ROOT", root):
                before = MODULE.program_inputs(binary)
                cached.write_text("changed cache")
                self.assertEqual(before, MODULE.program_inputs(binary))
                self.assertNotIn(str(cached), before)
                source.write_text("changed source")
                self.assertNotEqual(before, MODULE.program_inputs(binary))

    def test_process_receipt_failure_retires_real_child_and_closes_streams(self):
        with tempfile.TemporaryDirectory() as temporary:
            launched=[]
            real_popen=subprocess.Popen
            real_write=MODULE.write_json
            def start(*args,**kwargs):
                child=real_popen(*args,**kwargs)
                if args[0][:2]==[sys.executable,'-c']:
                    launched.append((child,kwargs['stdout'],kwargs['stderr']))
                return child
            def fail_receipt(path,value):
                if path.name=='command.json':raise OSError('injected receipt publication failure')
                real_write(path,value)
            with patch.object(MODULE.subprocess,'Popen',side_effect=start),patch.object(MODULE,'write_json',side_effect=fail_receipt):
                with self.assertRaisesRegex(OSError,'publication failure'):
                    MODULE.Process(Path(temporary)/'process',[sys.executable,'-c','import time;time.sleep(60)'],{})
            self.assertEqual(len(launched),1)
            child,stdout,stderr=launched[0]
            try:
                self.assertIsNotNone(child.poll())
                self.assertFalse(MODULE._group_owner.group_alive(child.pid,1))
                self.assertTrue(stdout.closed)
                self.assertTrue(stderr.closed)
            finally:
                if child.poll()is None:MODULE._group_owner.retire(child)
                stdout.close();stderr.close()

    def response(self, *, status=200, body=b'{"ok":true}', headers=None):
        return MODULE.Response("probe", status, headers if headers is not None else [
            ("Content-Type", "application/json; charset=utf-8")
        ], body)

    def validate(self, response, effect=lambda: True):
        return MODULE.validate_response(response, 200, lambda value: MODULE.json_equal(value, {"ok": True}),
                                        side_effect=effect)

    def test_validated_only_after_body_and_effect(self):
        response = self.response()
        self.assertFalse(response.validated)
        self.validate(response)
        self.assertTrue(response.validated)

    def test_numeric_boolean_and_duplicate_count_reject(self):
        for body in [b'{"ok":1}', b'{"ok":1.0}']:
            response = self.response(body=body)
            with self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)
        response = self.response()
        self.validate(response)
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response)
        self.assertFalse(MODULE.json_equal([True], [1]))
        self.assertFalse(MODULE.json_equal({"a": True}, {"a": True, "b": 1}))

    def test_status_alone_cannot_pass(self):
        for response in [self.response(status=500), self.response(body=b'{"ok":false}'),
                         self.response(headers=[]), self.response(body=b"not json")]:
            with self.subTest(response=response), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_duplicate_or_wrong_content_type_rejects(self):
        for headers in [[("Content-Type", "text/html")],
                        [("content-type", "application/json"), ("Content-Type", "application/json")],
                        [("content-type", "application/json; charset=latin-1")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                self.validate(response)
            self.assertFalse(response.validated)

    def test_invalid_json_constants_duplicate_keys_and_utf8_reject(self):
        for body in [b'{"ok":NaN}', b'{"ok":false,"ok":true}', b'{"ok":"\xff"}']:
            response = self.response(body=body)
            with self.subTest(body=body), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True)
            self.assertFalse(response.validated)

    def test_side_effect_failure_never_counts(self):
        response = self.response()
        with self.assertRaises(MODULE.CheckFailure):
            self.validate(response, effect=lambda: False)
        self.assertFalse(response.validated)

    def test_completion_witness_requires_exact_identity_and_strict_order(self):
        event = {"metric": "cpp.http.request.completed", "value": 31,
                 "observed_unix_us": 100}
        self.assertEqual(MODULE.completion_before_reset([event], 31, 101), event)
        for identity, reset in [(30, 101), (31, 100), (31, 99), (True, 101), (31, None)]:
            self.assertIsNone(MODULE.completion_before_reset([event], identity, reset))
        for stamp in [True, None, "100", -1]:
            self.assertIsNone(MODULE.completion_before_reset(
                [{**event, "observed_unix_us": stamp}], 31, 101))
        self.assertIsNone(MODULE.completion_before_reset(
            [{**event, "metric": "cpp.http.request.aborted"}], 31, 101))

    def test_required_header_is_unique_and_exact(self):
        for headers in [[("content-type", "application/json")],
                        [("content-type", "application/json"), ("x-request-id", "wrong")],
                        [("content-type", "application/json"), ("x-request-id", "right"),
                         ("X-Request-ID", "right")]]:
            response = self.response(headers=headers)
            with self.subTest(headers=headers), self.assertRaises(MODULE.CheckFailure):
                MODULE.validate_response(response, 200, lambda _: True,
                                         required_headers={"x-request-id": "right"})
            self.assertFalse(response.validated)

    def test_readiness_probes_do_not_shift_business_request_ids(self):
        process = type("ProcessStub", (), {"process": type("ChildStub", (), {
            "poll": lambda self: None
        })()})()
        client = MODULE.Client(process, 12345, blog=False)
        seen = []

        def record(label, method, path, status, oracle, *, responses, **_kwargs):
            seen.append(label)
            if label == "readiness-0000":
                raise OSError("listener is not ready yet")
            response = self.response()
            response.validated = True
            responses.append(response)
            return None

        with patch.object(client, "_expect_label", side_effect=record):
            client.ready(lambda _: True)
            client.expect("GET", "/business", 200, lambda _: True)

        self.assertEqual(seen, ["readiness-0000", "readiness-0001", "request-0000"])
        self.assertEqual(client.readiness_attempts, 2)
        self.assertEqual(len(client.readiness_responses), 1)
        self.assertEqual(client.attempts, 1)
        self.assertEqual(len(client.responses), 1)
        self.assertEqual(client.validated_response_count(), 2)


class TierProfileOracleTests(unittest.TestCase):
    def setUp(self):
        self.profile = {
            "schema": "vj-component-cost/v9", "processId": 123, "borrowedCountersOverlapRootedBudget": True,
            "inlineHostEffects": {"byIdentity": {}},
            "performanceScoresExcluded": True, "entryFunction": 0,
            "execution": {"checkedAttempts": 1, "checkedInstructions": 9, "nativeRuns": 2,
                          "nativeInstructions": 30, "nativeTraceCompletedInstructions": 5,
                          "nativeDirectCalls": 3, "nativeDirectCompletions": 1,
                          "nativeDirectFallbacks": 1, "nativeIndirectFallbacks": 2,
                          "nativeHandoffs": 4,
                          "rootedNativeEntryAttempts": {"baseline": 1, "jit": 1, "optimized": 0},
                          "checkedAttemptsByFunction": {"0": 1},
                          "checkedInstructionsByFunction": {"0": 9},
                          "checkedInstructionOpcodes": {"1": 9},
                          "nativeRunsByFunction": {"0": 2},
                          "nativeInstructionsByFunction": {"0": 30}},
            "functions": [{"id": 0, "nameHex": "main".encode().hex(),
                           "rootedTierAttempts": [1, 1, 0],
                           "borrowedTierAttempts": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
                           "rootedTierInstructions": [10, 20, 0],
                           "nativeTraceAttempts": 1, "nativeTraceInstructions": 5}],
        }

    def verify(self):
        return MODULE.verify_tier_profile(self.profile, 123)

    def test_scheduler_await_attribution_is_required_and_abort_bounded_in_v49_and_v50(self):
        base = {
            "schedulerAwaitSuspendedNs": 900,
            "schedulerAwaitSuspensionCount": 2,
            "abortSchedulerAwaitSuspendedNs": 400,
            "abortSchedulerAwaitSuspensionCount": 1,
        }
        for schema in ("vj-component-cost/v49", "vj-component-cost/v50"):
            self.assertEqual(MODULE.scheduler_await_suspension_fields(base, schema), base)
        self.assertTrue(all(value is None for value in MODULE.scheduler_await_suspension_fields(
            {}, "vj-component-cost/v48").values()))
        for invalid in (
            {**base, "schedulerAwaitSuspendedNs": True},
            {**base, "schedulerAwaitSuspensionCount": -1},
            {**base, "abortSchedulerAwaitSuspendedNs": 901},
            {**base, "abortSchedulerAwaitSuspensionCount": 3},
        ):
            with self.subTest(invalid=invalid), self.assertRaises(MODULE.CheckFailure):
                MODULE.scheduler_await_suspension_fields(invalid, "vj-component-cost/v50")

    def test_scheduler_ready_queue_events_preserve_each_slot_and_request_identity(self):
        request = {"request": 71, "owner": 9, "slot": 3, "generation": 4}
        transfer = {"incomplete": False, "entries": [request]}
        profile = {
            "schema": "vj-component-cost/v50",
            "schedulerReadyQueueAttribution": {
                "schema": "vj.scheduler-ready-queue/v1", "incomplete": False,
                "capacity": 16, "droppedEvents": 0,
                "entries": [
                    {"request": 71, "requestOwner": 9, "requestSlot": 3,
                     "requestGeneration": 4, "schedulerSlot": 5,
                     "schedulerGeneration": 1, "enqueuedAtNs": 100,
                     "unlinkedAtNs": 107, "waitNs": 7, "enqueueDepth": 2,
                     "unlinkDepth": 3, "dequeued": True},
                    {"request": 71, "requestOwner": 9, "requestSlot": 3,
                     "requestGeneration": 4, "schedulerSlot": 6,
                     "schedulerGeneration": 2, "enqueuedAtNs": 200,
                     "unlinkedAtNs": 211, "waitNs": 11, "enqueueDepth": 4,
                     "unlinkDepth": 2, "dequeued": False},
                    {"request": 71, "requestOwner": 9, "requestSlot": 3,
                     "requestGeneration": 4, "schedulerSlot": 5,
                     "schedulerGeneration": 1, "enqueuedAtNs": 100,
                     "unlinkedAtNs": 107, "waitNs": 7, "enqueueDepth": 2,
                     "unlinkDepth": 3, "dequeued": True},
                ],
            },
        }
        result = MODULE.scheduler_ready_queue_attribution(profile, transfer)
        self.assertEqual([row["eventIndex"] for row in result["entries"]], [0, 1, 2])
        self.assertEqual([row["schedulerSlot"] for row in result["entries"]], [5, 6, 5])
        self.assertEqual([row["waitNs"] for row in result["entries"]], [7, 11, 7])
        self.assertEqual([row["dequeued"] for row in result["entries"]], [True, False, True])
        self.assertEqual(result["unmatchedRequestEvents"], 0)

        profile["schedulerReadyQueueAttribution"]["entries"][1]["waitNs"] = 10
        with self.assertRaisesRegex(MODULE.CheckFailure, "inconsistent scheduler ready-queue event"):
            MODULE.scheduler_ready_queue_attribution(profile, transfer)

    def test_scheduler_ready_queue_events_require_complete_request_join(self):
        profile = {
            "schema": "vj-component-cost/v50",
            "schedulerReadyQueueAttribution": {
                "schema": "vj.scheduler-ready-queue/v1", "incomplete": False,
                "capacity": 4, "droppedEvents": 0,
                "entries": [{"request": 71, "requestOwner": 9, "requestSlot": 3,
                             "requestGeneration": 4, "schedulerSlot": 5,
                             "schedulerGeneration": 1, "enqueuedAtNs": 100,
                             "unlinkedAtNs": 107, "waitNs": 7, "enqueueDepth": 1,
                             "unlinkDepth": 1, "dequeued": True}],
            },
        }
        with self.assertRaisesRegex(MODULE.CheckFailure,
                                    "no matching request transfer"):
            MODULE.scheduler_ready_queue_attribution(
                profile, {"incomplete": False, "entries": []})
        unmatched = MODULE.scheduler_ready_queue_attribution(
            profile, {"incomplete": True, "entries": []})
        self.assertEqual(unmatched["unmatchedRequestEvents"], 1)
        evicted = MODULE.scheduler_ready_queue_attribution(
            profile, {"incomplete": False, "droppedEntries": 1, "entries": []})
        self.assertEqual(evicted["unmatchedRequestEvents"], 1)
        with self.assertRaisesRegex(MODULE.CheckFailure, "retained request transfer identity"):
            MODULE.scheduler_ready_queue_attribution(
                profile, {"incomplete": False, "droppedEntries": 1,
                          "entries": [{"request": 71, "owner": 9, "slot": 3, "generation": 5}]})

    def test_optional_profile_counters_keep_absence_distinct_from_zero(self):
        self.assertIsNone(MODULE.optional_profile_count({}, "nativeTraceAttempts"))
        self.assertEqual(MODULE.optional_profile_count(
            {"nativeTraceAttempts": 0}, "nativeTraceAttempts"), 0)
        self.assertEqual(MODULE.optional_profile_count(
            {"nativeTraceAttempts": 7}, "nativeTraceAttempts"), 7)
        for value in (True, -1, 1 << 64, "0"):
            with self.subTest(value=value), self.assertRaises(MODULE.CheckFailure):
                MODULE.optional_profile_count({"nativeTraceAttempts": value},
                                              "nativeTraceAttempts")

    def test_checked_dispatch_profile_schema_names_its_unit(self):
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v5"),
            ("checkedInstructionsByFunction", "checkedInstructions", None,
             "producer-defined-checked-instruction-counter:v5"))
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v34"),
            ("checkedDispatchStepsByFunction", "checkedDispatchSteps",
             "checkedDispatchOpcodeCounts", "validated-opcode-dispatch"))
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v35"),
            ("checkedDispatchStepsByFunction", "checkedDispatchSteps",
             "checkedDispatchOpcodeCounts", "validated-opcode-dispatch"))
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v36"),
            ("checkedDispatchStepsByFunction", "checkedDispatchSteps",
             "checkedDispatchOpcodeCounts", "validated-opcode-dispatch"))
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v40"),
            ("checkedDispatchStepsByFunction", "checkedDispatchSteps",
             "checkedDispatchOpcodeCounts", "validated-opcode-dispatch"))
        self.assertEqual(
            MODULE.checked_dispatch_profile_fields("vj-component-cost/v33"),
            ("checkedInstructionsByFunction", "checkedInstructions",
             "checkedInstructionOpcodes",
             "schema-specific-checked-counter:vj-component-cost/v33"))

    def test_legacy_trace_exit_counter_remains_unknown_when_absent(self):
        observation = self.verify()
        self.assertIsNone(observation["tiers"]["trace"]["exits"])
        self.assertIsNone(observation["functions"][0]["nativeTraceExits"])

        self.profile["functions"][0]["nativeTraceExits"] = 0
        observation = self.verify()
        self.assertEqual(observation["tiers"]["trace"]["exits"], 0)
        self.assertEqual(observation["functions"][0]["nativeTraceExits"], 0)

    def test_v5_absent_attribution_remains_unknown(self):
        from copy import deepcopy
        self.profile = deepcopy(self.profile)
        self.profile["schema"] = "vj-component-cost/v5"
        self.profile.pop("inlineHostEffects")
        execution = self.profile["execution"]
        execution.pop("checkedAttempts")
        execution.pop("checkedAttemptsByFunction")
        execution.pop("checkedInstructionOpcodes")
        for function in self.profile["functions"]:
            function.pop("nativeTraceAttempts")

        observation = self.verify()
        self.assertIsNone(observation["tiers"]["typedSlot"]["attempts"])
        self.assertEqual(observation["tiers"]["typedSlot"]["instructions"], 9)
        self.assertIsNone(observation["tiers"]["typedSlot"]["opcodeInstructions"])
        self.assertIsNone(observation["tiers"]["trace"]["attempts"])
        self.assertEqual(observation["tiers"]["trace"]["instructions"], 5)

    def test_checked_host_dispatches_reconcile_with_call_host_opcode(self):
        profile = {"schema": "vj-component-cost/v33", "checkedHostCalls": {"24:13": 2, "41:7": 1},
                   "checkedHostCallDrops": 0}
        self.assertEqual(MODULE.checked_host_call_dispatches(profile, {"13": 3}),
                         {"24:13": 2, "41:7": 1})
        with self.assertRaisesRegex(MODULE.CheckFailure, "differ from CALL_HOST"):
            MODULE.checked_host_call_dispatches(profile, {"13": 2})
        with self.assertRaisesRegex(MODULE.CheckFailure, "missing checked host-call"):
            MODULE.checked_host_call_dispatches({"schema": "vj-component-cost/v33"}, {"13": 0})
        with self.assertRaisesRegex(MODULE.CheckFailure, "invalid checked host-call identity"):
            MODULE.checked_host_call_dispatches(
                {"schema": "vj-component-cost/v33", "checkedHostCalls": {"024:1": 1},
                 "checkedHostCallDrops": 0}, {"13": 1})
        with self.assertRaisesRegex(MODULE.CheckFailure, "table overflowed"):
            MODULE.checked_host_call_dispatches(
                {"schema": "vj-component-cost/v33", "checkedHostCalls": {"24:13": 1},
                 "checkedHostCallDrops": 1}, {"13": 1})

    def test_checked_function_owner_cross_tabs_reconcile_and_reject_loss(self):
        execution = {
            "checkedDispatchOpcodesByFunction": [
                {"function": 0, "opcode": 13, "count": 2},
                {"function": 1, "opcode": 9, "count": 3},
                {"function": 4294967295, "opcode": 9, "count": 1}],
            "checkedDispatchOpcodeOwnerDrops": 0,
            "checkedNativeCallFallbacksByFunction": [
                {"function": 1, "reason": 4, "count": 2}],
            "checkedNativeCallFallbackOwnerDrops": 0,
            "checkedNativeCallFallbackReasons": {"4": 2},
        }
        opcodes, fallbacks = MODULE.checked_owner_attribution(
            execution, {"0": 2, "1": 3}, {"9": 4, "13": 2}, {0, 1})
        self.assertEqual(len(opcodes), 3)
        self.assertEqual(fallbacks, [{"function": 1, "reason": 4, "count": 2}])
        execution["checkedDispatchOpcodeOwnerDrops"] = 1
        with self.assertRaisesRegex(MODULE.CheckFailure, "overflowed"):
            MODULE.checked_owner_attribution(
                execution, {"0": 2, "1": 3}, {"9": 4, "13": 2}, {0, 1})

    def test_request_tier_event_attribution_is_validated_and_retained(self):
        self.profile["requestTierEventAttribution"] = {
            "schema": "vj.request-tier-events/v1", "incomplete": False,
            "capacity": 4, "droppedEntries": 0, "entries": [{
                "request": 9, "owner": 2, "slot": 1, "generation": 3,
                "completed": True, "abandoned": False,
                "tierEntries": [0, 1, 0], "tierInstructions": [0, 6, 0],
                "borrowedTierEntries": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
                "opcodeAttempts": [0, 8, 0, 5], "opcodeCompletions": [0, 6, 0, 5],
                "traceAttempts": 1, "traceCompletedInstructions": 5, "traceExits": 1,
                "nativeHandoffs": 1, "deoptimizations": 1,
                "directFallbacks": 1, "indirectFallbacks": 0,
            }],
        }
        events = self.verify()["requestTierEventAttribution"]
        self.assertEqual(events["entries"][0]["request"], 9)
        self.assertEqual(events["entries"][0]["deoptimizations"], 1)
        self.assertEqual(events["entries"][0]["opcodeCompletions"][3], 5)

        self.profile["requestTierEventAttribution"]["entries"][0]["opcodeCompletions"][1] = 9
        with self.assertRaisesRegex(MODULE.CheckFailure, "completions exceed attempts"):
            self.verify()

    def test_dispatch_and_budget_counters_do_not_claim_completed_instructions(self):
        tiers = self.verify()["tiers"]
        self.assertEqual(tiers["typedSlot"]["attemptUnit"], "checked-advance-slice-with-dispatch")
        self.assertEqual(
            tiers["typedSlot"]["instructionUnit"],
            "schema-specific-checked-counter:vj-component-cost/v9")
        self.assertEqual(sum(tiers["typedSlot"]["opcodeInstructions"].values()),
                         tiers["typedSlot"]["instructions"])
        self.assertIsNone(tiers["typedSlot"]["checkedHostCallsByModuleAndOrdinal"])
        for tier in ("typedSlot", "baseline", "jit", "optimized"):
            self.assertIsNone(tiers[tier]["completedInstructions"])
        for tier in ("baseline", "jit", "optimized"):
            self.assertIsNone(tiers["borrowed"]["catalogs"][tier]["completedInstructions"])
        self.assertEqual(tiers["trace"]["completedInstructions"], 5)

    def test_borrowed_work_is_a_separate_overlapping_target_view(self):
        self.profile["functions"].append({"id": 1, "nameHex": "helper".encode().hex(),
            "rootedTierAttempts": [0, 0, 0], "rootedTierInstructions": [0, 0, 0],
            "borrowedTierAttempts": [0, 1, 0], "borrowedTierInstructions": [0, 20, 0],
            "nativeTraceAttempts": 1, "nativeTraceInstructions": 15})
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 20
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["borrowed"]["catalogs"]["jit"]["instructions"], 20)
        self.assertTrue(observation["tiers"]["borrowed"]["overlapsRootedBudget"])
        self.assertEqual(observation["functions"][1]["nativeInstructions"], 0)

    def test_borrowed_malformed_or_entryless_work_rejects(self):
        function = self.profile["functions"][0]
        for attempts, work in [([0, True, 0], [0, 0, 0]),
                               ([0, 0, 0], [0, 1, 0]),
                               ([0, 1], [0, 1, 0]),
                               ([0, 1, 0], [0, -1, 0])]:
            with self.subTest(attempts=attempts, work=work):
                function.update(borrowedTierAttempts=attempts, borrowedTierInstructions=work)
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()

    def test_actual_instructions_separate_from_attempts_and_publication(self):
        observation = self.verify()
        self.assertEqual(observation["tiers"]["jit"]["instructions"], 20)
        self.assertEqual(observation["tiers"]["trace"]["status"], "observed")
        self.profile["functions"][0]["rootedTierInstructions"] = [0, 0, 0]
        self.profile["functions"][0]["nativeTraceInstructions"] = 0
        self.profile["execution"]["nativeTraceCompletedInstructions"] = 0
        observation = self.verify()
        for tier in ["baseline", "jit", "optimized", "trace"]:
            self.assertEqual(observation["tiers"][tier]["status"], "not-observed")

    def test_process_trace_totals_include_unattributed_events(self):
        self.profile["execution"].update(nativeTraceAttempts=3, nativeTraceExits=2,
                                         nativeTraceCompletedInstructions=9)
        self.profile["execution"]["rootedNativeEntryAttempts"].update(baseline=2, jit=2)
        self.profile["functions"][0].update(nativeTraceAttempts=1,
                                             nativeTraceInstructions=5,
                                             nativeTraceExits=1,
                                             rootedTierAttempts=[2, 2, 0])
        self.profile["functions"].append({"id": 1, "nameHex": "68656c706572",
            "rootedTierAttempts": [0, 0, 0], "rootedTierInstructions": [0, 0, 0],
            "borrowedTierAttempts": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
            "nativeTraceAttempts": 0, "nativeTraceInstructions": 0})
        observation = self.verify()
        self.assertEqual(observation["tiers"]["trace"], {
            "attempts": 3, "attemptUnit": "trace-entry", "exits": 2,
            "instructions": 9, "instructionUnit": "completed-trace-opcodes",
            "opcodeAttempts": None, "completedInstructions": 9,
            "completionUnit": "successful-trace-opcode-commits", "status": "observed"})

    def test_function_trace_attribution_cannot_exceed_process_totals(self):
        self.profile["execution"].update(nativeTraceAttempts=0, nativeTraceExits=0,
                                         nativeTraceCompletedInstructions=0)
        with self.assertRaisesRegex(MODULE.CheckFailure, "attempts exceed process total"):
            self.verify()
        self.profile["execution"].update(nativeTraceAttempts=1, nativeTraceExits=0,
                                         nativeTraceCompletedInstructions=5)
        self.profile["functions"][0].update(nativeTraceExits=1)
        with self.assertRaisesRegex(MODULE.CheckFailure, "exits exceed process total"):
            self.verify()

    def test_trace_entries_are_independent_of_non_trace_native_entries(self):
        self.profile["execution"].update(
            nativeTraceAttempts=3, nativeTraceExits=3,
            nativeTraceCompletedInstructions=9,
            rootedNativeEntryAttempts={"baseline": 0, "jit": 0, "optimized": 0})
        self.profile["functions"][0].update(
            rootedTierAttempts=[0, 0, 0], rootedTierInstructions=[0, 0, 0],
            nativeTraceAttempts=3, nativeTraceInstructions=9,
            nativeTraceExits=3)
        self.assertEqual(self.verify()["tiers"]["trace"]["attempts"], 3)

    def test_process_trace_instructions_cannot_exceed_native_work(self):
        self.profile["execution"]["nativeInstructions"] = 4
        self.profile["execution"]["nativeInstructionsByFunction"] = {"0": 4}
        with self.assertRaisesRegex(MODULE.CheckFailure, "trace instructions exceed actual native work"):
            self.verify()

    def test_boundary_accounting_keeps_fallback_and_deoptimization_unknown(self):
        observation = self.verify()
        accounting = observation["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 3)
        self.assertEqual(accounting["nativeHandoffs"], 4)
        self.assertEqual(accounting["deoptimization"], "unknown")
        self.assertIsNone(accounting["nativeOpcodeAttempts"])

        self.profile["execution"]["nativeDirectCompletions"] = 3
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_optional_boundary_counters_default_to_zero(self):
        for key in ("nativeDirectCalls", "nativeDirectCompletions",
                    "nativeDirectFallbacks", "nativeIndirectFallbacks",
                    "nativeHandoffs"):
            self.profile["execution"].pop(key)
        accounting = self.verify()["tiers"]["accounting"]
        self.assertEqual(accounting["fallbacks"], 0)
        self.assertEqual(accounting["nativeHandoffs"], 0)
        self.assertEqual(accounting["deoptimization"], "unknown")

    def test_trace_instructions_require_a_trace_attempt_on_the_same_function(self):
        self.profile["functions"][0]["nativeTraceAttempts"] = 0
        with self.assertRaises(MODULE.CheckFailure):
            self.verify()

    def test_function_trace_entries_do_not_need_a_non_trace_entry(self):
        self.profile["execution"].update(
            nativeTraceAttempts=3, nativeTraceExits=3,
            nativeTraceCompletedInstructions=9,
            rootedNativeEntryAttempts={"baseline": 0, "jit": 0, "optimized": 0})
        self.profile["functions"][0].update(
            rootedTierAttempts=[0, 0, 0], rootedTierInstructions=[0, 0, 0],
            nativeTraceAttempts=3, nativeTraceInstructions=9,
            nativeTraceExits=3)
        self.assertEqual(self.verify()["functions"][0]["nativeTraceAttempts"], 3)

    def test_v21_requires_a_well_formed_borrowed_leaf_map_counter(self):
        self.profile["schema"] = "vj-component-cost/v21"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        self.profile["functions"][0]["attributedExclusiveCpuNs"] = 0
        self.profile["execution"].update(
            nativeCallFrameTraversalCpuNs=0,
            nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0,
            nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0,
            nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0,
            nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0,
            nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0,
            nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0,
            nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=2,
        )
        self.assertIsNone(self.verify()["tiers"]["accounting"]["nativeOpcodeAttempts"])

        for invalid in [None, True, -1, "2"]:
            with self.subTest(invalid=invalid):
                self.profile["execution"]["nativeParameterBorrowedLeafMapValues"] = invalid
                with self.assertRaisesRegex(MODULE.CheckFailure,
                                            "malformed v21 borrowed leaf-map counter"):
                    self.verify()

    def test_v22_native_opcode_attempts_are_exactly_attributed(self):
        from copy import deepcopy
        self.profile["schema"] = "vj-component-cost/v22"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        self.profile["functions"][0]["attributedExclusiveCpuNs"] = 0
        self.profile["execution"].update(
            nativeCallFrameTraversalCpuNs=0,
            nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0,
            nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0,
            nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0,
            nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0,
            nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0,
            nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0,
            nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=0,
            nativeOpcodeAttempts=4,
            nativeOpcodeAttemptsByFunction={"0": 4},
        )
        observation = self.verify()
        self.assertEqual(observation["functions"][0]["id"], 0)
        self.assertEqual(observation["tiers"]["accounting"]["nativeOpcodeAttempts"], 4)
        self.assertEqual(observation["tiers"]["accounting"]["nativeOpcodeAttemptsByFunction"], {"0": 4})
        self.assertEqual(observation["functions"][0]["nativeOpcodeAttempts"], 4)
        base = deepcopy(self.profile)
        for total, attribution in [(3, {"0": 4}), (4, {"1": 4}),
                                   (True, {"0": 4}), (4, {"0": -1})]:
            self.profile = deepcopy(base)
            self.profile["execution"]["nativeOpcodeAttempts"] = total
            self.profile["execution"]["nativeOpcodeAttemptsByFunction"] = attribution
            with self.subTest(total=total, attribution=attribution), self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_v23_native_opcode_attempts_reconcile_by_tier(self):
        from copy import deepcopy
        self.profile["schema"] = "vj-component-cost/v23"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        self.profile["functions"][0]["attributedExclusiveCpuNs"] = 0
        self.profile["execution"].update(
            nativeCallFrameTraversalCpuNs=0,
            nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0,
            nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0,
            nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0,
            nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0,
            nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0,
            nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0,
            nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=0,
            nativeOpcodeAttempts=4,
            nativeOpcodeAttemptsByFunction={"0": 4},
            nativeOpcodeAttemptsByTier={"baseline": 1, "jit": 1,
                                        "optimized": 1, "trace": 1},
        )
        observation = self.verify()
        self.assertEqual(observation["tiers"]["accounting"]["nativeOpcodeAttemptsByTier"],
                         {"baseline": 1, "jit": 1, "optimized": 1, "trace": 1})
        base = deepcopy(self.profile)
        for tiers in [{"baseline": 1, "jit": 1, "optimized": 1, "trace": 0},
                      {"baseline": True, "jit": 1, "optimized": 1, "trace": 1},
                      {"baseline": 1, "jit": -1, "optimized": 1, "trace": 3},
                      {"baseline": 1, "jit": 1, "optimized": 1, "other": 1}]:
            self.profile = deepcopy(base)
            self.profile["execution"]["nativeOpcodeAttemptsByTier"] = tiers
            with self.subTest(tiers=tiers), self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_v24_opcode_completions_reconcile_by_tier_and_owner(self):
        from copy import deepcopy
        self.profile["schema"] = "vj-component-cost/v24"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        self.profile["functions"][0]["attributedExclusiveCpuNs"] = 0
        self.profile["functions"][0].update(
            rootedTierInstructions=[1, 1, 0],
            borrowedTierAttempts=[1, 0, 0],
            borrowedTierInstructions=[2, 0, 0],
            rootedTierCompletedInstructions=[1, 1, 0],
            borrowedTierCompletedInstructions=[2, 0, 0])
        self.profile["execution"].update(
            nativeCallFrameTraversalCpuNs=0,
            nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0,
            nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0,
            nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0,
            nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0,
            nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0,
            nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0,
            nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=0,
            nativeOpcodeAttempts=7,
            nativeOpcodeAttemptsByFunction={"0": 7},
            nativeOpcodeAttemptsByTier={"baseline": 4, "jit": 1,
                                        "optimized": 1, "trace": 1},
            nativeOpcodeCompletions=4,
            nativeOpcodeCompletionsByFunction={"0": 4},
            nativeOpcodeCompletionsByTier={"baseline": 3, "jit": 1,
                                           "optimized": 0, "trace": 0})
        observation = self.verify()
        self.assertEqual(observation["tiers"]["baseline"]["instructions"], 1)
        self.assertEqual(observation["tiers"]["baseline"]["opcodeAttempts"], 4)
        self.assertEqual(observation["tiers"]["baseline"]["completedInstructions"], 3)
        self.assertEqual(observation["tiers"]["baseline"]["rootedCompletedInstructions"], 1)
        self.assertEqual(observation["tiers"]["baseline"]["borrowedCompletedInstructions"], 2)
        self.assertEqual(observation["tiers"]["borrowed"]["catalogs"]["baseline"]["completedInstructions"], 2)
        self.assertEqual(observation["tiers"]["jit"]["completedInstructions"], 1)
        self.assertEqual(observation["tiers"]["accounting"]["nativeOpcodeCompletions"], 4)
        self.assertEqual(observation["tiers"]["accounting"]["nativeOpcodeCompletionsByTier"], {
            "baseline": 3, "jit": 1, "optimized": 0, "trace": 0,
        })

        base = deepcopy(self.profile)
        self.profile["functions"][0]["borrowedTierInstructions"] = [4, 0, 0]
        self.profile["functions"][0]["borrowedTierCompletedInstructions"] = [4, 0, 0]
        self.profile["execution"].update(nativeOpcodeCompletions=6,
            nativeOpcodeCompletionsByFunction={"0": 6},
            nativeOpcodeCompletionsByTier={"baseline": 5, "jit": 1,
                                           "optimized": 0, "trace": 0})
        with self.assertRaisesRegex(MODULE.CheckFailure, "completions exceed attempts"):
            self.verify()
        self.profile = deepcopy(base)
        self.profile["execution"]["nativeOpcodeCompletionsByFunction"] = {"0": 1}
        with self.assertRaisesRegex(MODULE.CheckFailure, "inconsistent execution total"):
            self.verify()

    def test_v25_v26_completion_bounds_and_request_transfer_attribution(self):
        from copy import deepcopy
        self.profile["schema"] = "vj-component-cost/v25"
        self.profile.update(functionExclusiveTimingMode="phase-scope-flat",
                            phases={"dispatch": {"cpuNs": 0}},
                            nativeCallChildByFunction={})
        function = self.profile["functions"][0]
        function["attributedExclusiveCpuNs"] = 0
        function.update(rootedTierInstructions=[1, 1, 0],
                        rootedTierCompletedInstructions=[2, 1, 0],
                        rootedTierOpcodeAttempts=[2, 1, 0],
                        nativeTraceInstructions=0,
                        borrowedTierAttempts=[1, 0, 0],
                        borrowedTierInstructions=[1, 0, 0],
                        borrowedTierOpcodeAttempts=[4, 0, 0],
                        borrowedTierCompletedInstructions=[3, 0, 0])
        execution = self.profile["execution"]
        execution.update(
            nativeCallFrameTraversalCpuNs=0, nativeCallFrameStoragePushCpuNs=0,
            nativeCallFrameRecordCpuNs=0, nativeParameterPreflightCpuNs=0,
            nativeCallStoragePushAttempts=0, nativeCallStoragePushReuses=0,
            nativeCallStoragePushSegmentGrowths=0, nativeCallStoragePushRecordGrowths=0,
            nativeCallStoragePushOverflows=0, nativeCallStoragePushRejections=0,
            nativeParameterOwnerSetupCpuNs=0, nativeParameterInitializedCheckCpuNs=0,
            nativeParameterStagingCpuNs=0, nativeParameterPublicationCpuNs=0,
            nativeParameterBorrowedLeafMapValues=0,
            nativeOpcodeAttempts=8, nativeOpcodeAttemptsByFunction={"0": 8},
            nativeOpcodeAttemptsByTier={"baseline": 6, "jit": 1, "optimized": 0, "trace": 1},
            nativeOpcodeCompletions=6, nativeOpcodeCompletionsByFunction={"0": 6},
            nativeOpcodeCompletionsByTier={"baseline": 5, "jit": 1, "optimized": 0, "trace": 0},
            nativeTraceAttempts=1, nativeTraceExits=1,
            nativeTraceCompletedInstructions=0, nativeTraceExitReasons={"2": 1})
        observation = self.verify()
        baseline = observation["tiers"]["baseline"]
        self.assertGreater(baseline["rootedCompletedInstructions"], baseline["instructions"])
        self.assertEqual(baseline["rootedOpcodeAttempts"], 2)
        self.assertEqual(baseline["borrowedOpcodeAttempts"], 4)
        borrowed = observation["tiers"]["borrowed"]["catalogs"]["baseline"]
        self.assertGreater(borrowed["completedInstructions"], borrowed["instructions"])
        self.assertEqual(borrowed["opcodeAttempts"], 4)
        self.assertEqual(observation["tiers"]["trace"]["exits"], 1)
        self.assertEqual(observation["tiers"]["accounting"]["traceExitReasons"], {"2": 1})

        self.profile["schema"] = "vj-component-cost/v26"
        self.profile["requestParameterTransfer"] = {
            "incomplete": False, "capacity": 256, "droppedEntries": 0,
            "entries": [{"request": 41, "owner": 7, "slot": 3, "generation": 2,
                         "transferCpuNs": 900, "transferCalls": 3, "completed": True,
                         "abortCaptured": False, "abortTransferCpuNs": 0,
                         "abortTransferCalls": 0, "schedulerAdvanceCpuNs": 0,
                         "schedulerAdvanceCount": 0, "abortSchedulerAdvanceCpuNs": 0,
                         "abortSchedulerAdvanceCount": 0, "abandoned": False}],
        }
        observation = self.verify()
        self.assertEqual(observation["requestParameterTransfer"]["entries"][0]["transferCpuNs"], 900)
        valid_v26 = deepcopy(self.profile)
        invalid = deepcopy(valid_v26)
        invalid["requestParameterTransfer"]["entries"].append(
            deepcopy(invalid["requestParameterTransfer"]["entries"][0]))
        self.profile = invalid
        with self.assertRaisesRegex(MODULE.CheckFailure, "duplicate request parameter-transfer identity"):
            self.verify()
        self.profile = valid_v26

        self.profile["schema"] = "vj-component-cost/v27"
        self.profile["execution"]["traceOverOptimizedDispatchSelections"] = 2
        self.profile["functions"][0]["traceOverOptimizedDispatchSelections"] = 2
        self.profile["execution"].update(nativeTraceAttempts=1, nativeTraceExits=1,
                                          nativeTraceCompletedInstructions=0, deoptimization=1)
        self.profile["requestTierEventAttribution"] = {
            "schema": "vj.request-tier-events/v1", "incomplete": False,
            "capacity": 256, "droppedEntries": 0, "entries": [{
                "request": 41, "owner": 7, "slot": 3, "generation": 2,
                "completed": True, "abandoned": False,
                "tierEntries": [1, 1, 0], "tierInstructions": [1, 1, 0],
                "borrowedTierEntries": [1, 0, 0], "borrowedTierInstructions": [1, 0, 0],
                "opcodeAttempts": [6, 1, 0, 1], "opcodeCompletions": [5, 1, 0, 0],
                "traceAttempts": 1, "traceCompletedInstructions": 0, "traceExits": 1,
                "traceExitReasons": {"2": 1},
                "nativeHandoffs": 4, "deoptimizations": 1,
                "directFallbacks": 1, "indirectFallbacks": 2,
            }],
        }
        observation = self.verify()
        self.assertEqual(observation["traceOverOptimizedDispatchSelections"], 2)
        self.assertEqual(observation["requestTierEventAttribution"]["processReconciliation"], "passed")
        self.assertEqual(observation["requestTierEventAttribution"]["traceExitReasonsReconciliation"], "passed")
        self.assertEqual(observation["requestTierEventAttribution"]["unresolvedEvents"], ["promotionEvents"])
        valid_v27 = deepcopy(self.profile)
        self.assertIsNone(observation["tiers"]["accounting"]["checkedNativeCallFallbacks"])
        self.profile = deepcopy(valid_v27)
        self.profile["schema"] = "vj-component-cost/v28"
        self.profile["execution"]["checkedNativeCallFallbacks"] = 1
        self.profile["requestTierEventAttribution"]["entries"][0]["checkedNativeCallFallbacks"] = 1
        self.profile["requestTierEventAttribution"]["unattributed"] = {"checkedNativeCallFallbacks": 0}
        v28 = self.verify()
        self.assertEqual(v28["tiers"]["accounting"]["checkedNativeCallFallbacks"], 1)
        self.profile["requestTierEventAttribution"]["entries"][0]["checkedNativeCallFallbacks"] = 0
        with self.assertRaisesRegex(MODULE.CheckFailure, "checked native call fallback events differ"):
            self.verify()
        self.profile = deepcopy(valid_v27)
        self.profile["schema"] = "vj-component-cost/v29"
        self.profile["execution"]["checkedNativeCallFallbacks"] = 1
        self.profile["execution"]["checkedNativeCallFallbackReasons"] = {"2": 1}
        request_event = self.profile["requestTierEventAttribution"]["entries"][0]
        request_event["checkedNativeCallFallbacks"] = 1
        request_event["checkedNativeCallFallbackReasons"] = {"2": 1}
        self.profile["requestTierEventAttribution"]["unattributed"] = {
            "checkedNativeCallFallbacks": 0,
            "checkedNativeCallFallbackReasons": {},
        }
        v29 = self.verify()
        self.assertEqual(v29["tiers"]["accounting"]["checkedNativeCallFallbackReasons"], {"2": 1})
        request_event["checkedNativeCallFallbackReasons"] = {"4": 1}
        with self.assertRaisesRegex(MODULE.CheckFailure, "request checked fallback reasons differ"):
            self.verify()
        self.profile = deepcopy(valid_v27)
        self.profile["schema"] = "vj-component-cost/v30"
        self.profile["execution"].update(checkedNativeCallFallbacks=0,
                                         checkedNativeCallFallbackReasons={})
        promotion_counts = {
            "nativePromotion": 0, "jitFeedbackThreshold": 1,
            "optimizedFeedbackThreshold": 0, "traceFeedbackThreshold": 0,
            "traceBackedgeThreshold": 0, "traceAsyncResumeThreshold": 0,
        }
        promotion_unattributed = {key: 0 for key in promotion_counts}
        promotion_total = dict(promotion_counts)
        self.profile["requestTierEventAttribution"]["entries"][0].update(
            checkedNativeCallFallbacks=0, checkedNativeCallFallbackReasons={},
            promotionEvents=promotion_counts)
        self.profile["requestTierEventAttribution"]["unattributed"] = {
            "checkedNativeCallFallbacks": 0, "checkedNativeCallFallbackReasons": {},
            "promotionEvents": promotion_unattributed,
        }
        self.profile["requestTierEventAttribution"]["processPromotionEvents"] = dict(promotion_counts)
        promoted = self.verify()["requestTierEventAttribution"]
        self.assertEqual(promoted["promotionEventsReconciliation"], "passed")
        self.assertEqual(promoted["unresolvedEvents"], [])
        self.profile["requestTierEventAttribution"]["processPromotionEvents"]["jitFeedbackThreshold"] = 2
        with self.assertRaisesRegex(MODULE.CheckFailure, "request and unattributed promotion events differ"):
            self.verify()
        self.profile["requestTierEventAttribution"]["processPromotionEvents"] = dict(promotion_total)
        events = self.profile["requestTierEventAttribution"]
        evicted = {
            "tierEntries": [0, 0, 0], "tierInstructions": [0, 0, 0],
            "borrowedTierEntries": [0, 0, 0], "borrowedTierInstructions": [0, 0, 0],
            "opcodeAttempts": [0, 0, 0, 0], "opcodeCompletions": [0, 0, 0, 0],
            "traceAttempts": 0, "traceCompletedInstructions": 0, "traceExits": 0,
            "traceExitReasons": {}, "nativeHandoffs": 0, "deoptimizations": 0,
            "directFallbacks": 0, "indirectFallbacks": 0,
            "checkedNativeCallFallbacks": 0, "checkedNativeCallFallbackReasons": {},
            "promotionEvents": dict(promotion_unattributed, nativePromotion=1),
        }
        events.update(incomplete=True, droppedEntries=1, evicted=evicted,
                      evictedAggregateIncomplete=False)
        events["processPromotionEvents"]["nativePromotion"] = 1
        with self.assertRaisesRegex(MODULE.CheckFailure, "request tier-event retention is incomplete"):
            self.verify()
        events["incomplete"] = False
        saturated = self.verify()["requestTierEventAttribution"]
        self.assertEqual(saturated["droppedEntries"], 1)
        self.assertEqual(saturated["processReconciliation"], "passed")
        self.assertEqual(saturated["promotionEventsReconciliation"], "passed")
        events["evictedAggregateIncomplete"] = True
        with self.assertRaisesRegex(MODULE.CheckFailure, "evicted request tier-event aggregate is incomplete"):
            self.verify()
        events.pop("evicted")
        events.pop("evictedAggregateIncomplete")
        events.update(incomplete=False, droppedEntries=0, processPromotionEvents=dict(promotion_total))
        self.profile["schema"] = "vj-component-cost/v31"
        self.profile["asyncJitCompilationAttribution"] = {
            "schema": "vj.async-jit-request-events/v1", "incomplete": False,
            "capacity": 256, "droppedEntries": 0, "pendingEntries": 0,
            "entries": [{"request": 41, "owner": 7, "slot": 3, "generation": 2,
                         "function": 0, "attempts": 1, "failures": 1,
                         "state": "retryable-failure", "overflow": False,
                         "failureCategories": {"allocation": 1}}],
        }
        jit_events = self.verify()["asyncJitCompilationAttribution"]
        self.assertEqual(jit_events["entries"][0]["failureCategories"], {"allocation": 1})
        jit = self.profile["asyncJitCompilationAttribution"]
        ticket = jit["entries"][0]
        ticket["request"] = 40
        with self.assertRaisesRegex(MODULE.CheckFailure, "attribution loss"):
            self.verify()
        jit["schema"] = "vj.async-jit-request-events/v2"
        self.assertEqual(self.verify()["asyncJitCompilationAttribution"]["entries"][0]["request"], 40)
        ticket["request"] = 41
        self.profile["asyncJitCompilationAttribution"]["pendingEntries"] = 1
        with self.assertRaisesRegex(MODULE.CheckFailure, "pending-entry count"):
            self.verify()
        self.profile["asyncJitCompilationAttribution"]["pendingEntries"] = 0
        self.profile["asyncJitCompilationAttribution"]["entries"][0]["failureCategories"] = {}
        with self.assertRaisesRegex(MODULE.CheckFailure, "categories do not sum"):
            self.verify()
        self.profile["asyncJitCompilationAttribution"]["entries"][0]["failureCategories"] = {"allocation": 1}
        self.profile["schema"] = "vj-component-cost/v32"
        region_accounting = self.verify()["tiers"]["accounting"]
        self.assertEqual(region_accounting["nativeOpcodeCompletions"],
                         self.profile["execution"]["nativeOpcodeCompletions"])
        self.assertEqual(region_accounting["nativeOpcodeCompletionsByTier"],
                         self.profile["execution"]["nativeOpcodeCompletionsByTier"])
        self.profile = valid_v27
        startup_partition = deepcopy(valid_v27)
        startup_events = startup_partition["requestTierEventAttribution"]["entries"][0]
        startup_events["tierEntries"][0] -= 1
        functions = startup_partition["functions"]
        function_counts = [sum(row["rootedTierAttempts"][index] for row in functions)
                           for index in range(3)]
        request_counts = [sum(row["tierEntries"][index]
                              for row in startup_partition["requestTierEventAttribution"]["entries"])
                          for index in range(3)]
        startup_partition["requestTierEventAttribution"]["unattributed"] = {
            "tierEntries": [function_counts[index] - request_counts[index] for index in range(3)]}
        self.profile = startup_partition
        startup_observation = self.verify()
        self.assertEqual(startup_observation["requestTierEventAttribution"]["processReconciliation"], "passed")
        self.profile = valid_v27
        mismatch = deepcopy(self.profile)
        mismatch["requestTierEventAttribution"]["entries"][0]["deoptimizations"] = 0
        self.profile = mismatch
        with self.assertRaisesRegex(MODULE.CheckFailure, "fallback/deoptimization events differ"):
            self.verify()
        self.profile = valid_v27
        bad_trace_reason = deepcopy(self.profile)
        bad_trace_reason["requestTierEventAttribution"]["entries"][0]["traceExitReasons"] = {"3": 1}
        self.profile = bad_trace_reason
        with self.assertRaisesRegex(MODULE.CheckFailure, "trace exit reasons differ from process totals"):
            self.verify()
        self.profile = valid_v27
        invalid_overlap = deepcopy(self.profile)
        invalid_overlap["execution"]["traceOverOptimizedDispatchSelections"] = 1
        self.profile = invalid_overlap
        with self.assertRaisesRegex(MODULE.CheckFailure, "overlap exceeds process total"):
            self.verify()
        self.profile = deepcopy(valid_v26)

        invalid = deepcopy(self.profile)
        invalid["functions"][0]["borrowedTierOpcodeAttempts"] = [2, 0, 0]
        self.profile = invalid
        with self.assertRaisesRegex(MODULE.CheckFailure, "borrowed native completions exceed opcode attempts"):
            self.verify()
        self.profile = deepcopy(invalid)
        self.profile["functions"][0]["borrowedTierOpcodeAttempts"] = [4, 0, 0]
        self.profile["execution"]["nativeTraceExits"] = 1
        self.profile["execution"]["nativeTraceExitReasons"] = {}
        with self.assertRaisesRegex(MODULE.CheckFailure, "trace-exit reason total"):
            self.verify()

    def test_wrong_process_schema_and_performance_claim_reject(self):
        for key, value in [("processId", 124), ("processId", True),
                           ("schema", "vj-component-cost/v4"),
                           ("performanceScoresExcluded", False), ("entryFunction", 1)]:
            with self.subTest(key=key, value=value):
                previous = self.profile[key]
                self.profile[key] = value
                with self.assertRaises(MODULE.CheckFailure):
                    self.verify()
                self.profile[key] = previous

    def test_function_id_and_name_identity_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"].append(deepcopy(p["functions"][0])),
                    lambda p: p["functions"][0].update(id=True),
                    lambda p: p["functions"][0].update(nameHex="zz"),
                    lambda p: p["execution"]["nativeRunsByFunction"].update({"1": 1}),
                    lambda p: p["execution"]["checkedInstructionsByFunction"].update({"00": 0})]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_malformed_and_inconsistent_counts_reject(self):
        from copy import deepcopy
        base = deepcopy(self.profile)
        variants = [lambda p: p["functions"][0].update(rootedTierInstructions=[1, 2]),
                    lambda p: p["functions"][0].update(rootedTierAttempts=[True, 1, 0]),
                    lambda p: p["functions"][0].update(nativeTraceInstructions=-1),
                    lambda p: p["execution"].update(nativeInstructions=31),
                    lambda p: p["execution"].update(checkedInstructions=9.0),
                    lambda p: p["execution"].update(nativeTraceCompletedInstructions=4),
                    lambda p: p["execution"].update(nativeInstructions=1 << 64),
                    lambda p: p["execution"]["rootedNativeEntryAttempts"].update(jit=2)]
        for modify in variants:
            self.profile = deepcopy(base)
            modify(self.profile)
            with self.assertRaises(MODULE.CheckFailure):
                self.verify()

    def test_retained_profile_requires_matching_trace_and_clean_exit(self):
        import json
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as temporary:
            directory = Path(temporary)
            trace = [{"phase": phase, "trace_pid": 123} for phase in
                     ["source.parse", "cpp.checked-program-lowering"]]
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            (directory / "command.json").write_text(json.dumps({
                "pid": 123, "environment": {"VJ_COMPONENT_COST_PROFILE_FILE": str(directory / "cost.json")}}))
            (directory / "cost.json").write_text(json.dumps(self.profile))
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            observation = json.loads((directory / "tier-observations.json").read_text())
            self.assertEqual(observation["evidenceSha256"]["cost.json"], MODULE.digest(directory / "cost.json"))
            for exit_record in [{"exit": 1, "forced": False}, {"exit": 0, "forced": True},
                                {"exit": False, "forced": False}]:
                (directory / "exit.json").write_text(json.dumps(exit_record))
                with self.assertRaises(MODULE.CheckFailure):
                    MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)
            (directory / "exit.json").write_text(json.dumps({"exit": 0, "forced": False}))
            trace[0]["trace_pid"] = 124
            (directory / "trace.jsonl").write_text("".join(json.dumps(event) + "\n" for event in trace))
            with self.assertRaises(MODULE.CheckFailure):
                MODULE.verify_lane_trace(directory, "source", diagnostic_tiers=True)


class InputArchiveTests(unittest.TestCase):
    def test_compressed_snapshot_preserves_and_authenticates_each_input(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source.vj"
            payload = (b"stable checked source input\n" * 4096)
            source.write_bytes(payload)
            evidence = root / "evidence"
            evidence.mkdir()
            result = MODULE.archive_inputs(evidence, {
                str(source): hashlib.sha256(payload).hexdigest()
            })

            archive = evidence / "inputs.tar.gz"
            with MODULE.tarfile.open(archive, "r:gz") as snapshot:
                member = snapshot.getmember(str(source).lstrip("/"))
                restored = snapshot.extractfile(member).read()
            self.assertEqual(restored, payload)
            self.assertEqual(result["entries"], 1)
            self.assertEqual(result["sha256"], MODULE.digest(archive))
            self.assertEqual(result["expandedBytes"], len(payload))
            self.assertEqual(result["savedBytes"], len(payload) - archive.stat().st_size)
            self.assertLess(result["ratio"], 1)
            self.assertLess(result["bytes"], len(payload))
            self.assertEqual(source.read_bytes(), payload)
            manifest = MODULE.strict_json((evidence / "input-archive.json").read_bytes())
            self.assertEqual(manifest["byteVerification"], "passed")

    def test_snapshot_rejects_changed_source_without_leaving_partial_archive(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "source.vj"
            source.write_bytes(b"changed")
            evidence = root / "evidence"
            evidence.mkdir()
            with self.assertRaises(MODULE.CheckFailure):
                MODULE.archive_inputs(evidence, {str(source): hashlib.sha256(b"original").hexdigest()})
            self.assertFalse((evidence / "inputs.tar.gz").exists())
            self.assertFalse((evidence / ".inputs.tar.gz.tmp").exists())


class ProcessDiagnosticModeTests(unittest.TestCase):
    def test_processes_receive_and_retire_independent_home_and_temporary_roots(self):
        with tempfile.TemporaryDirectory() as temporary, \
             patch.dict(MODULE.os.environ, {
                 "HOME": "/host/home",
                 "TMPDIR": "/host/tmp",
                 "XDG_CACHE_HOME": "/host/cache",
             }):
            roots = []
            for name in ("first", "second"):
                directory = Path(temporary) / name
                with MODULE.Process(directory, [sys.executable, "-c", "pass"], {}) as process:
                    home = Path(process.environment["HOME"])
                    temp = Path(process.environment["TMPDIR"])
                    self.assertEqual(home.parent, temp.parent)
                    self.assertEqual(home.parent.parent, directory)
                    self.assertTrue(home.is_dir())
                    self.assertTrue(temp.is_dir())
                    self.assertEqual(Path(process.environment["XDG_CACHE_HOME"]), home / ".cache")
                    roots.append((home, temp, process.isolation_root))
                    process.finish(10)

                self.assertIsNone(process.isolation_root)
                self.assertFalse(home.parent.exists())
                evidence = MODULE.strict_json((directory / "command.json").read_bytes())
                self.assertEqual(evidence["environment"]["HOME"], str(home))
                self.assertEqual(evidence["environment"]["TMPDIR"], str(temp))

            self.assertEqual(len({root[0] for root in roots}), 2)
            self.assertEqual(len({root[1] for root in roots}), 2)

    def test_blog_process_environment_rejects_legacy_stdlib_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            package_root = Path(temporary)
            stdlib_root = package_root / "stdlib" / "std"
            stdlib_root.mkdir(parents=True)
            (stdlib_root / "string.vj").write_text("module string\n")
            (stdlib_root / "io.vj").write_text("module io\n")
            environment = {
                "VJ_ARTIFACT_ROOT": "/artifacts/arm64",
                "VJBLOG_PACKAGE_ROOT": "/snapshot/workspace/vjblog",
                "VJBLOG_PORT": "43127",
                "VJBLOG_ADMIN_PASSWORD": "runtime-only-secret",
            }

            with self.assertRaisesRegex(MODULE.CheckFailure, "legacy engine/vj/cpp/std tree is not a match"):
                MODULE.blog_process_environment(environment, package_root)

    def test_blog_process_environment_prefers_producer_runtime_stdlib(self):
        with tempfile.TemporaryDirectory() as temporary:
            package_root = Path(temporary)
            artifact_stdlib = package_root / "artifacts" / "cpp-runtime" / "stdlib" / "std"
            source_stdlib = package_root / "engine" / "stdlib" / "std"
            artifact_stdlib.mkdir(parents=True)
            source_stdlib.mkdir(parents=True)
            environment = {
                "VJ_ARTIFACT_ROOT": str(artifact_stdlib.parents[2]),
                "VJBLOG_PACKAGE_ROOT": "/repository/vjblog",
                "VJBLOG_PORT": "43127",
            }

            self.assertEqual(MODULE.blog_process_environment(environment, package_root)["VJ_STDLIB_PATH"],
                             str(artifact_stdlib.resolve()))

    def test_blog_process_environment_uses_frozen_engine_stdlib_when_artifact_omits_it(self):
        with tempfile.TemporaryDirectory() as temporary:
            package_root = Path(temporary)
            stdlib_root = package_root / "engine" / "stdlib" / "std"
            stdlib_root.mkdir(parents=True)
            environment = {
                "VJ_ARTIFACT_ROOT": str(package_root / "binary-only-artifact"),
                "VJBLOG_PACKAGE_ROOT": str(package_root / "vjblog"),
                "VJBLOG_PORT": "43127",
            }

            self.assertEqual(MODULE.blog_process_environment(environment, package_root)["VJ_STDLIB_PATH"],
                             str(stdlib_root.resolve()))

    def test_blog_process_environment_preserves_explicit_stdlib_path(self):
        with tempfile.TemporaryDirectory() as temporary:
            package_root = Path(temporary)
            explicit_stdlib = package_root / "selected-runtime" / "std"
            explicit_stdlib.mkdir(parents=True)
            environment = {
                "VJ_ARTIFACT_ROOT": str(package_root / "artifact"),
                "VJBLOG_PACKAGE_ROOT": str(package_root / "vjblog"),
                "VJBLOG_PORT": "43127",
                "VJ_STDLIB_PATH": str(explicit_stdlib),
            }

            self.assertEqual(MODULE.blog_process_environment(environment, package_root)["VJ_STDLIB_PATH"],
                             str(explicit_stdlib))

    def test_blog_runtime_and_env_file_are_removed_after_lane(self):
        captured = {}

        def run_lane(_binary, _programs, _directory, _lane, runtime, env_file, **_options):
            runtime.mkdir(parents=True)
            (runtime / "data").mkdir()
            (runtime / "data" / "vjblog.db").write_text("fixture database")
            env_file.write_text("VJBLOG_ADMIN_PASSWORD=fixture\n")
            captured["runtime"] = runtime
            captured["env_file"] = env_file
            return 40

        with patch.object(MODULE, "_blog_contract_with_runtime", side_effect=run_lane):
            self.assertEqual(MODULE.blog_contract(Path("vj"), {}, Path("evidence/blog"), "source"), 40)

        self.assertFalse(captured["runtime"].exists())
        self.assertFalse(captured["env_file"].exists())

    def test_process_passes_secrets_to_child_but_redacts_them_from_evidence(self):
        secret = "sentinel-service-password"
        with tempfile.TemporaryDirectory() as temporary:
            with patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                process = MODULE.Process(
                    Path(temporary) / "secret", ["vj", "run", "app.vj"],
                    {"VJBLOG_ADMIN_PASSWORD": secret})
                try:
                    child_environment = popen.call_args.kwargs["env"]
                    self.assertEqual(child_environment["VJBLOG_ADMIN_PASSWORD"], secret)
                    self.assertEqual(child_environment["VJ_STARTUP_TRACE_FILE"],
                                     str(Path(temporary) / "secret" / "trace.jsonl"))
                    self.assertEqual(process.environment["VJBLOG_ADMIN_PASSWORD"], secret)

                    evidence = MODULE.strict_json(
                        (Path(temporary) / "secret" / "command.json").read_bytes())
                    self.assertEqual(evidence["environment"]["VJBLOG_ADMIN_PASSWORD"], "<redacted>")
                    self.assertIn("VJBLOG_ADMIN_PASSWORD", evidence["redactedEnvironmentKeys"])
                    self.assertNotIn(secret, repr(evidence))
                finally:
                    process.stdout.close()
                    process.stderr.close()

    def test_explicit_stdlib_path_reaches_product_process(self):
        with tempfile.TemporaryDirectory() as temporary:
            with patch.dict(MODULE.os.environ, {"VJ_STDLIB_PATH": "/fixture/stdlib"}), \
                 patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                process = MODULE.Process(Path(temporary) / "stdlib", ["vj", "run", "app.vj"], {})
                try:
                    self.assertEqual(process.environment["VJ_STDLIB_PATH"], "/fixture/stdlib")
                    popen.assert_called_once()
                finally:
                    process.stdout.close()
                    process.stderr.close()

    def test_function_timing_selects_unsampled_profile_without_changing_runtime_mode(self):
        with tempfile.TemporaryDirectory() as temporary:
            with patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                profile = MODULE.Process(Path(temporary) / "profile", ["vj", "run", "app.vj"], {},
                                         diagnostic_tiers=True, function_timing=True)
                try:
                    self.assertIn("VJ_COMPONENT_COST_PROFILE_FILE", profile.environment)
                    self.assertNotIn("VJ_COMPONENT_COST_SAMPLE_PERIOD", profile.environment)
                    self.assertNotIn("VJ_VM_BASELINE_TIER", profile.environment)
                    popen.assert_called_once()
                finally:
                    profile.stdout.close()
                    profile.stderr.close()

    def test_process_can_disable_unrequested_startup_trace(self):
        with tempfile.TemporaryDirectory() as temporary:
            with patch.object(MODULE.subprocess, "Popen") as popen:
                popen.return_value.pid = 123
                process = MODULE.Process(Path(temporary) / "sample", ["vj", "run", "app.vj"], {},
                                         startup_trace=False)
                try:
                    self.assertNotIn("VJ_STARTUP_TRACE_FILE", process.environment)
                    self.assertNotIn("VJ_STARTUP_TRACE_FILE", popen.call_args.kwargs["env"])
                    evidence = MODULE.strict_json(
                        (Path(temporary) / "sample" / "command.json").read_bytes())
                    self.assertNotIn("VJ_STARTUP_TRACE_FILE", evidence["environment"])
                    popen.assert_called_once()
                finally:
                    process.stdout.close()
                    process.stderr.close()


class PackageRootTests(unittest.TestCase):
    def test_accepts_complete_frozen_application_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for relative in (
                "vj.json",
                "benchmarks/http/vjExpressBenchmarkServer.vj",
                "vjblog/migrate.vj",
                "vjblog/api.vj",
                "vjblog/worker.vj",
            ):
                path = root / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("fixture", encoding="utf-8")
            self.assertEqual(MODULE.validate_package_root(root), root.resolve())

    def test_blog_only_accepts_isolated_package_without_express_fixture(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for relative in ("vj.json", "migrate.vj", "api.vj", "worker.vj"):
                (root / relative).write_text("fixture", encoding="utf-8")
            resolved = MODULE.validate_package_root(root, ["blog"])
            self.assertEqual(resolved, root.resolve())
            self.assertEqual(MODULE.resolve_blog_package_root(resolved), root.resolve())

    def test_express_only_does_not_require_blog_package(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "vj.json").write_text("{}", encoding="utf-8")
            express = root / "benchmarks/http/vjExpressBenchmarkServer.vj"
            express.parent.mkdir(parents=True)
            express.write_text("fixture", encoding="utf-8")
            self.assertEqual(MODULE.validate_package_root(root, ["express"]), root.resolve())

    def test_rejects_incomplete_root_and_names_missing_package_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "vj.json").write_text("{}", encoding="utf-8")
            express = root / "benchmarks/http/vjExpressBenchmarkServer.vj"
            express.parent.mkdir(parents=True, exist_ok=True)
            express.write_text("fixture", encoding="utf-8")
            blog = root / "vjblog"
            blog.mkdir()
            for relative in ("migrate.vj", "worker.vj"):
                (blog / relative).write_text("fixture", encoding="utf-8")
            with self.assertRaisesRegex(MODULE.CheckFailure, "vjblog/api.vj"):
                MODULE.validate_package_root(root)


if __name__ == "__main__":
    unittest.main()
