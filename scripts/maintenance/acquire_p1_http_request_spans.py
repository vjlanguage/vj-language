#!/usr/bin/env python3
"""Acquire one isolated ARM64 AOT route module with request-correlated HTTP spans."""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
SNAPSHOT = ROOT / "docs/plan/evidence/native-arm64-p1-ga1-workload-current-producer-profile-v246-20261106-local/source-snapshot"
SNAPSHOT_MANIFEST = SNAPSHOT.parent / "source-snapshot-manifest.json"
CANDIDATE_ROOT = ROOT / "zig-out/targets/aarch64-macos.27.2.1...27.2.1-none/ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0"
ARTIFACT_ROOTS = {
    "candidate": CANDIDATE_ROOT / "ga-modules/p1-posts-request-attribution-r6/aot",
}
PRODUCERS = {"candidate": CANDIDATE_ROOT / "bin/vj"}
EXPECTED = {
    "candidate": {
        "producer": "89672003bca0edb8a7526283819549da2ddc7a26dfe276ff0b85a2188e7b8d4e",
        "api": "45753bcbcc72011e0ba847ba3b4dcb2adbe378ebcaeebdec5fd0d09a26d85aa0",
        "migration": "499e17ccd8a2f03eece4959da5f632372a2afa747d9d47a44c8b05957ec7a883",
    },
}
ROUTES = {
    "posts": ("/api/posts", lambda value: value.get("total_items") == "1" and
              [post.get("slug") for post in value.get("items", [])] == ["hello-vjblog"]),
    "metadata": ("/api/metadata", lambda value: "site_title" in value and
                 "site_description" in value),
}
WARMUP_REQUESTS = 20
PROFILE_REQUESTS = 150
EVIDENCE_BUDGET_BYTES = 16 * 1024 * 1024
STOP_THRESHOLD_BYTES = 12 * 1024 * 1024


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, ensure_ascii=False, sort_keys=True, indent=2) + "\n", encoding="utf-8")


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load diagnostic owner: {path}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def import_owners():
    harness = load_module("p1_http_span_service_correctness_owner",
                          ROOT / "scripts/checks/product/check_vj_service_correctness.py")
    harness.PACKAGE_ROOT = SNAPSHOT
    runner = load_module("p1_http_span_port_lease_owner",
                         ROOT / "scripts/checks/product/vjblog/run_ga_module.py")
    correlation = load_module("p1_http_profile_correlation_owner",
                              ROOT / "scripts/benchmarks/bench_vjblog_vj_only_python.py")
    return harness, runner, correlation


def module_id(route_name: str) -> str:
    return f"p1-route-{route_name}-request-database-attribution-20261116-r6"


def evidence_root(route_name: str) -> Path:
    return ROOT / f"docs/plan/evidence/native-arm64-p1-{route_name}-request-database-attribution-20261116-r6-local"


def make_plan(route_name: str) -> dict:
    route, _ = ROUTES[route_name]
    producer_rows = {}
    for name in ("candidate",):
        producer = PRODUCERS[name]
        artifacts = ARTIFACT_ROOTS[name]
        if not producer.is_file() or not (artifacts / "api.vjp").is_file() or not (artifacts / "migration.vjp").is_file():
            raise RuntimeError(f"required {name} producer or AOT artifact is missing")
        producer_sha = sha256(producer)
        api_sha = sha256(artifacts / "api.vjp")
        migration_sha = sha256(artifacts / "migration.vjp")
        expected = EXPECTED[name]
        if (producer_sha, api_sha, migration_sha) != (expected["producer"], expected["api"], expected["migration"]):
            raise RuntimeError(f"{name} producer or AOT artifact identity does not match the frozen module")
        producer_rows[name] = {
            "producerPath": str(producer), "producerSha256": producer_sha,
            "apiArtifactPath": str(artifacts / "api.vjp"), "apiArtifactSha256": api_sha,
            "migrationArtifactPath": str(artifacts / "migration.vjp"), "migrationArtifactSha256": migration_sha,
        }
    if not SNAPSHOT.is_dir() or not SNAPSHOT_MANIFEST.is_file():
        raise RuntimeError("the immutable v246 source snapshot is unavailable")
    owner_paths = {
        "acquisitionScriptSha256": Path(__file__).resolve(),
        "serviceCorrectnessOwnerSha256": ROOT / "scripts/checks/product/check_vj_service_correctness.py",
        "portLeaseOwnerSha256": ROOT / "scripts/checks/product/vjblog/run_ga_module.py",
        "requestCorrelationOwnerSha256": ROOT / "scripts/benchmarks/bench_vjblog_vj_only_python.py",
    }
    root = evidence_root(route_name)
    if root.exists():
        raise RuntimeError(f"module evidence root already exists; refusing to overwrite: {root}")
    return {
        "schema": "vj.p1.request-level-http-database-attribution-module.v1",
        "moduleId": module_id(route_name),
        "status": "prepared",
        "route": {"method": "GET", "path": route},
        "target": {"triple": "aarch64-macos.27.2.1...27.2.1-none", "configuration": "ReleaseFast / static LLVM / no sanitizer", "host": "native Apple ARM64"},
        "workload": {
            "package": "immutable VJBlog v246 source snapshot",
            "packageSnapshot": str(SNAPSHOT),
            "packageSnapshotManifestSha256": sha256(SNAPSHOT_MANIFEST),
            "warmupRequests": WARMUP_REQUESTS,
            "profileRequests": PROFILE_REQUESTS,
            "lanes": ["AOT"],
        "requestIds": "unique X-Request-ID labels paired to HTTP transport IDs; raw IDs are not logged by the runtime profiler",
            "acceptance": "Pinned ARM64 candidate: HTTP 200, route oracle, stable canonical body, private DB integrity, exact one-to-one HTTP span and ComponentRequestTierLedger database phase correlation",
        },
        "producer": producer_rows["candidate"],
        "owners": {key: sha256(path) for key, path in owner_paths.items()},
        "storage": {
            "owner": module_id(route_name),
            "evidenceBudgetBytes": EVIDENCE_BUDGET_BYTES,
            "stopThresholdBytes": STOP_THRESHOLD_BYTES,
            "beforeBytes": 0,
            "afterBytes": 0,
            "immutableSnapshotReused": True,
            "generatedBuildProducts": False,
            "retirement": "retain sealed raw request/response spans and private producer-cell evidence; remove no evidence or binaries",
        },
        "interpretation": "Diagnostic attribution only. Profiling overhead invalidates performance comparisons; no P1 performance or optimization-contract credit.",
    }


def module_bytes(root: Path) -> int:
    return sum(path.stat().st_size for path in root.rglob("*") if path.is_file())


def seal(root: Path, plan: dict) -> None:
    plan_path = root / "acquisition-plan.json"
    manifest_path = root / "evidence-files.sha256.json"
    plan["storage"]["afterBytes"] = 0
    for _ in range(4):
        write_json(plan_path, plan)
        rows = []
        for path in sorted(root.rglob("*")):
            if path.is_file() and path != manifest_path:
                rows.append({"path": path.relative_to(root).as_posix(), "bytes": path.stat().st_size, "sha256": sha256(path)})
        manifest = {"schema": "vj.evidence-manifest/v1", "files": rows}
        write_json(manifest_path, manifest)
        total = module_bytes(root)
        if total > plan["storage"]["evidenceBudgetBytes"]:
            raise RuntimeError(f"module evidence exceeded its declared budget: {total}")
        if plan["storage"]["afterBytes"] == total:
            break
        plan["storage"]["afterBytes"] = total
    write_json(plan_path, plan)
    rows = []
    for path in sorted(root.rglob("*")):
        if path.is_file() and path != manifest_path:
            rows.append({"path": path.relative_to(root).as_posix(), "bytes": path.stat().st_size, "sha256": sha256(path)})
    write_json(manifest_path, {"schema": "vj.evidence-manifest/v1", "files": rows})
    actual = module_bytes(root)
    if actual != plan["storage"]["afterBytes"] or actual > plan["storage"]["evidenceBudgetBytes"]:
        raise RuntimeError("sealed evidence size differs from the plan")
    for row in rows:
        path = root / row["path"]
        if path.stat().st_size != row["bytes"] or sha256(path) != row["sha256"]:
            raise RuntimeError(f"sealed evidence failed byte/hash verification: {row['path']}")


def percentile(values: list[float], p: float) -> float:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, math.floor(len(ordered) * p))]


def summarize_component_database_operations(lines: list[str]) -> dict:
    prefix = "[VJ_HTTP_PROFILE] component_db_async owner="
    required_phases = ("queue_ms", "acquire_ms", "worker_ms", "owner_after_ms")
    phases: dict[str, dict[str, list[float]]] = {}
    for line in lines:
        if not line.startswith("[VJ_HTTP_PROFILE] component_db_async "):
            continue
        if not line.startswith(prefix):
            raise RuntimeError("malformed component database timing record")
        tokens = line[len(prefix):].split()
        if not tokens:
            raise RuntimeError("malformed component database timing record")
        owner = tokens[0]
        fields: dict[str, str] = {}
        for token in tokens[1:]:
            key, separator, value = token.partition("=")
            if not separator or not key or not value or key in fields:
                raise RuntimeError("malformed component database timing record")
            fields[key] = value
        if any(name not in fields for name in required_phases):
            raise RuntimeError("malformed component database timing record")
        try:
            values = [float(fields[name]) for name in required_phases]
        except ValueError as error:
            raise RuntimeError("malformed component database timing record") from error
        if any(not math.isfinite(value) or value < 0 for value in values):
            raise RuntimeError("malformed component database timing record")
        samples = phases.setdefault(owner, {name: [] for name in
            ("queueMs", "acquireMs", "workerMs", "ownerAfterMs")})
        for name, value in zip(samples, values):
            samples[name].append(float(value))

    return {
        "owner": "ComponentDatabaseService/NativeDatabaseOperations",
        "sampleCountByOperation": {owner: len(next(iter(values.values())))
                                    for owner, values in phases.items()},
        "requestCorrelated": False,
        "sampleLimitPerService": 128,
        "phasesMs": {
            owner: {
                phase: {"p50": percentile(values, .50), "p95": percentile(values, .95),
                        "p99": percentile(values, .99), "max": max(values)}
                for phase, values in phase_samples.items()
            }
            for owner, phase_samples in phases.items()
        },
        "performanceAcceptance": False,
    }


def attach_database_timing(paired_samples: list[dict], transfer: dict,
                           client_by_hash: dict[str, dict]) -> None:
    if (not isinstance(transfer, dict) or transfer.get("incomplete") is not False or
            transfer.get("droppedEntries") != 0):
        raise RuntimeError("current request-scoped database ledger is incomplete")
    entries = transfer.get("entries", [])
    transfer_by_request = {int(entry["request"]): entry for entry in entries}
    if len(transfer_by_request) != len(entries):
        raise RuntimeError("database ledger contains duplicate request identities")
    for sample in paired_samples:
        request = int(sample["transportId"])
        database = transfer_by_request.get(request)
        client = client_by_hash[sample["requestIdHash"]]
        required = client["measurement"] == "profile"
        if database is None or int(database.get("databaseCalls", 0)) <= 0:
            sample["databaseTiming"] = None
            if required:
                raise RuntimeError(
                    f"HTTP transport {request} has no current database owner timing"
                )
            continue
        sample["databaseTiming"] = {
            "owner": "ComponentDatabaseService/NativeDatabaseOperations",
            "calls": int(database["databaseCalls"]),
            "queueNs": int(database["databaseQueueNs"]),
            "acquireNs": int(database["databaseAcquireNs"]),
            "workerNs": int(database["databaseWorkerNs"]),
            "queuePublishNs": int(database["databaseQueuePublishNs"]),
            "publishToCoordinatorDrainNs": int(database["databasePublishToCoordinatorDrainNs"]),
            "coordinatorToOwnerDrainNs": int(database["databaseCoordinatorToOwnerDrainNs"]),
            "publishToDrainNs": int(database["databasePublishToDrainNs"]),
            "ownerAcceptNs": int(database["databaseOwnerAcceptNs"]),
        }


def capture_producer(route_name: str, producer_name: str, root: Path, plan: dict,
                     harness, runner, correlation) -> dict:
    route, oracle = ROUTES[route_name]
    producer = PRODUCERS[producer_name]
    artifacts = ARTIFACT_ROOTS[producer_name]
    plan_producer = plan["producer"]
    for path, identity_key in ((producer, "producerSha256"), (artifacts / "api.vjp", "apiArtifactSha256"),
                               (artifacts / "migration.vjp", "migrationArtifactSha256")):
        if sha256(path) != plan_producer[identity_key]:
            raise RuntimeError(f"{producer_name} artifact changed after module preparation: {identity_key}")
    cell = root / producer_name
    runtime = cell / "runtime"
    api_dir = cell / "api"
    base_env = {
        "VJ_ARTIFACT_ROOT": str(producer.parent.parent),
        "VJ_ENV": "development",
        "VJBLOG_ROOT": str(runtime),
        "VJBLOG_PACKAGE_ROOT": str(SNAPSHOT / "vjblog"),
        "VJBLOG_PORT": "0",
        "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "256",
        "VJ_HTTP_PROFILE": "0",
        "VJ_HTTP_PROFILE_WINDOW_REQUESTS": "256",
    }
    database = runtime / "data/vjblog.db"
    if not cell.exists():
        cell.mkdir(parents=True, exist_ok=False)
        runtime.mkdir()
        with runner.module_port_leases("service-correctness-aot-blog") as ports:
            base_env["VJBLOG_PORT"] = str(ports["VJBLOG_PORT"])
            migration_dir = cell / "migration"
            with harness.Process(migration_dir, [str(producer), "run", str(artifacts / "migration.vjp")],
                                 base_env, startup_trace=False) as migration:
                migration.finish(120)
            harness.require(harness.rows(database, "PRAGMA integrity_check") == [("ok",)],
                            f"{producer_name}: private DB failed integrity check after migration")
            harness.require(harness.rows(database, "SELECT slug,status FROM posts ORDER BY id") ==
                            [("hello-vjblog", "published"), ("scheduled-example", "scheduled")],
                            f"{producer_name}: private DB fixture differs from the frozen seed")
            harness.normalize_blog_seed_timestamps(database)

            api_env = {
                **base_env,
                "VJ_HTTP_PROFILE": "1",
                "VJ_COMPONENT_COST_PROFILE_FILE": str(api_dir / "component-cost.json"),
                "VJ_COMPONENT_COST_SAMPLE_PERIOD": "1",
            }
            process = harness.Process(api_dir, [str(producer), "run", str(artifacts / "api.vjp")],
                                      api_env, startup_trace=False)
            client = harness.Client(process, int(base_env["VJBLOG_PORT"]), blog=True,
                                    lane=producer_name, workload=f"blog/api/{route_name}/request-spans")
            try:
                client.ready(lambda value: value.get("status") == "ok" and
                             value.get("database", {}).get("schema_ready") is True and
                             value.get("database", {}).get("url") == "sqlite:" + str(database) and
                             value.get("app", {}).get("root_dir") == str(runtime))
                for _ in range(WARMUP_REQUESTS):
                    client.expect("GET", route, 200, oracle)
                for _ in range(PROFILE_REQUESTS):
                    client.expect("GET", route, 200, oracle)
                harness.require(len(client.responses) == WARMUP_REQUESTS + PROFILE_REQUESTS,
                                f"{producer_name}: validated response count differs from module contract")
            finally:
                process.__exit__(None, None, None)
    elif not (api_dir / "stderr").is_file() or not database.is_file():
        raise RuntimeError(f"{producer_name}: incomplete saved producer cell cannot be resumed")

    harness.require(harness.rows(database, "PRAGMA integrity_check") == [("ok",)],
                    f"{producer_name}: private DB failed integrity check")

    stderr = (api_dir / "stderr").read_text(encoding="utf-8", errors="replace").splitlines()
    span_lines = [line for line in stderr if line.startswith("[VJ_HTTP_PROFILE]")]
    request_rows = []
    for record_path in sorted(api_dir.glob("readiness-*.json")):
        record = json.loads(record_path.read_text(encoding="utf-8"))
        if record.get("validated") is not True and record.get("transportError"):
            continue
        if record.get("validated") is not True or record.get("path") != "/health" or record.get("status") != 200:
            raise RuntimeError(f"{producer_name}: invalid readiness record {record_path.name}")
        label = record_path.stem
        request_rows.append({"requestIdHash": correlation.request_id_fingerprint(label),
                             "requestLabel": label, "latencyMs": record["durationMs"],
                             "canonicalBodySha256": record["canonicalBodySha256"],
                             "measurement": "readiness"})
    for index in range(WARMUP_REQUESTS + PROFILE_REQUESTS):
        label = f"request-{index:04d}"
        record_path = api_dir / f"{label}.json"
        record = json.loads(record_path.read_text(encoding="utf-8"))
        if record.get("validated") is not True or record.get("path") != route or record.get("status") != 200:
            raise RuntimeError(f"{producer_name}: invalid retained response record {label}")
        request_rows.append({"requestIdHash": correlation.request_id_fingerprint(label),
                             "requestLabel": label, "latencyMs": record["durationMs"],
                             "canonicalBodySha256": record["canonicalBodySha256"],
                             "measurement": "warmup" if index < WARMUP_REQUESTS else "profile"})
    paired = correlation.correlate_request_spans(span_lines, request_rows)
    cost_path = api_dir / "component-cost.json"
    if not cost_path.is_file():
        raise RuntimeError(f"{producer_name}: current component cost profile is missing")
    cost = json.loads(cost_path.read_text(encoding="utf-8"))
    transfer = cost.get("requestParameterTransfer")
    client_by_hash = {row["requestIdHash"]: row for row in request_rows}
    try:
        attach_database_timing(paired["pairedSamples"], transfer, client_by_hash)
    except (KeyError, TypeError, ValueError, RuntimeError) as error:
        raise RuntimeError(f"{producer_name}: {error}") from error
    samples = [row for row in paired["pairedSamples"] if client_by_hash[row["requestIdHash"]]["measurement"] == "profile"]
    if len(samples) != PROFILE_REQUESTS or paired["serverOnlyRequestCount"] != 0 or paired["clientOnlyRequestCount"] != 0:
        raise RuntimeError(f"{producer_name}: HTTP request span correlation is incomplete: {len(samples)}/{PROFILE_REQUESTS}")
    for sample in samples:
        source = client_by_hash[sample["requestIdHash"]]
        sample["requestLabel"] = source["requestLabel"]
        sample["canonicalBodySha256"] = source["canonicalBodySha256"]
        sample["residualMs"] = sample["clientMs"] - sample["serverMs"]
    p95_start = math.floor(PROFILE_REQUESTS * 0.95)
    p99_start = math.floor(PROFILE_REQUESTS * 0.99)
    client_sorted = sorted(samples, key=lambda row: row["clientMs"])
    profiled_database_samples = [sample for sample in paired["pairedSamples"]
                                 if client_by_hash[sample["requestIdHash"]]["measurement"] == "profile"]
    body_digests = sorted({row["canonicalBodySha256"] for row in request_rows
                           if row["measurement"] != "readiness"})
    if len(body_digests) != 1:
        raise RuntimeError(f"{producer_name}: route response body changed across the isolated profile")
    database_operations = {
        "owner": "ComponentDatabaseService/NativeDatabaseOperations",
        "requestCorrelated": True,
        "joinKey": "ComponentHttpJobCoordinator transport request ID equals ComponentRequestTierLedger request identity",
        "sampleCount": len(profiled_database_samples),
        "databaseCallCount": sum(sample["databaseTiming"]["calls"] for sample in profiled_database_samples),
        "phasesMs": {
            field: {
                "p50": percentile([sample["databaseTiming"][field] / 1_000_000 for sample in profiled_database_samples], .50),
                "p95": percentile([sample["databaseTiming"][field] / 1_000_000 for sample in profiled_database_samples], .95),
                "p99": percentile([sample["databaseTiming"][field] / 1_000_000 for sample in profiled_database_samples], .99),
            }
            for field in ("queueNs", "acquireNs", "workerNs", "queuePublishNs", "publishToCoordinatorDrainNs",
                          "coordinatorToOwnerDrainNs", "publishToDrainNs", "ownerAcceptNs")
        },
        "aggregateLogSamples": summarize_component_database_operations(span_lines),
    }
    result = {
        "status": "passed-scoped",
        "producer": producer_name,
        "producerSha256": sha256(producer),
        "apiArtifactSha256": sha256(artifacts / "api.vjp"),
        "migrationArtifactSha256": sha256(artifacts / "migration.vjp"),
        "target": plan["target"],
        "validatedRequests": PROFILE_REQUESTS,
        "warmupRequests": WARMUP_REQUESTS,
        "canonicalBodySha256": body_digests[0],
        "databaseIntegrity": "ok",
        "pairedSpanCount": len(samples),
        "profilePercentilesMs": {
            "clientP95": percentile([row["clientMs"] for row in samples], .95),
            "clientP99": percentile([row["clientMs"] for row in samples], .99),
            "serverP95": percentile([row["serverMs"] for row in samples], .95),
            "serverP99": percentile([row["serverMs"] for row in samples], .99),
            "handlerP95": percentile([row["handlerResponseMs"] for row in samples], .95),
            "handlerP99": percentile([row["handlerResponseMs"] for row in samples], .99),
            "admissionP95": percentile([row["serverAdmissionMs"] for row in samples], .95),
            "admissionP99": percentile([row["serverAdmissionMs"] for row in samples], .99),
            "responseWriteP95": percentile([row["responseWriteMs"] for row in samples], .95),
            "responseWriteP99": percentile([row["responseWriteMs"] for row in samples], .99),
            "residualP95": percentile([row["residualMs"] for row in samples], .95),
            "residualP99": percentile([row["residualMs"] for row in samples], .99),
        },
        "clientP95Tail": client_sorted[p95_start:],
        "clientP99Tail": client_sorted[p99_start:],
        "httpProfileAggregate": next((line for line in span_lines if "request_span_p50_ms=" in line), None),
        "componentDatabaseOperations": database_operations,
        "evidencePath": str(cell.relative_to(ROOT)),
    }
    write_json(root / f"{producer_name}-request-spans.json", result)
    return result


def prepare(route_name: str) -> Path:
    root = evidence_root(route_name)
    plan = make_plan(route_name)
    root.mkdir(parents=True, exist_ok=False)
    plan["storage"]["beforeBytes"] = 0
    write_json(root / "acquisition-plan.json", plan)
    return root / "acquisition-plan.json"


def run(route_name: str) -> dict:
    root = evidence_root(route_name)
    plan_path = root / "acquisition-plan.json"
    plan = json.loads(plan_path.read_text(encoding="utf-8"))
    if plan.get("schema") != "vj.p1.request-level-http-database-attribution-module.v1" or plan.get("moduleId") != module_id(route_name):
        raise RuntimeError("prepared module plan does not match the selected route")
    if plan.get("status") != "prepared":
        raise RuntimeError("module plan is not in prepared state")
    harness, runner, correlation = import_owners()
    current_owners = {
        "acquisitionScriptSha256": Path(__file__).resolve(),
        "serviceCorrectnessOwnerSha256": ROOT / "scripts/checks/product/check_vj_service_correctness.py",
        "portLeaseOwnerSha256": ROOT / "scripts/checks/product/vjblog/run_ga_module.py",
        "requestCorrelationOwnerSha256": ROOT / "scripts/benchmarks/bench_vjblog_vj_only_python.py",
    }
    for name, path in current_owners.items():
        if sha256(path) != plan["owners"][name]:
            raise RuntimeError(f"acquisition owner changed after plan preparation: {name}")
    plan["status"] = "running"
    write_json(plan_path, plan)
    results = []
    try:
        for producer in ("candidate",):
            results.append(capture_producer(route_name, producer, root, plan,
                                            harness, runner, correlation))
            size = module_bytes(root)
            if size > plan["storage"]["stopThresholdBytes"]:
                raise RuntimeError(f"module reached its declared stop threshold after {producer}: {size} bytes")
        result = {
            "schema": "vj.p1.request-level-http-database-attribution-module-result.v1",
            "status": "passed-scoped",
            "moduleId": plan["moduleId"],
            "route": plan["route"],
            "target": plan["target"],
            "workload": plan["workload"],
            "producerCells": results,
            "routeResponseStability": "one canonical body across the current producer's warmup and profile requests",
            "crossProducerParity": "not measured; this diagnostic acquisition is not a performance comparison",
            "requestSpanCorrelation": "One-to-one X-Request-ID fingerprint pairing; database timings joined by exact transport/request identity.",
            "performanceAcceptance": False,
            "optimizationContractCredit": 0,
            "nextStep": "Use the p95/p99 handler-owned requests with retained route function and CPU-stack evidence; change runtime code only if an owner-specific cause is established.",
        }
        write_json(root / "result.json", result)
        plan["status"] = "completed-scoped"
        plan["result"] = "result.json"
        plan["producerCells"] = [row["producerSha256"] for row in results]
        plan["storage"]["afterBytes"] = module_bytes(root)
        write_json(plan_path, plan)
        if module_bytes(root) > plan["storage"]["stopThresholdBytes"]:
            raise RuntimeError("completed evidence exceeds the stop threshold")
        seal(root, plan)
        return result
    except BaseException as error:
        plan["status"] = "failed"
        plan["failure"] = f"{type(error).__name__}: {error}"
        plan["storage"]["afterBytes"] = module_bytes(root)
        write_json(root / "failure.json", {"schema": "vj.p1.request-level-http-span-failure.v1", "failure": plan["failure"]})
        if module_bytes(root) <= plan["storage"]["evidenceBudgetBytes"]:
            seal(root, plan)
        raise


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", choices=sorted(ROUTES), required=True)
    parser.add_argument("--prepare", action="store_true", help="write the immutable acquisition plan before running")
    parser.add_argument("--run", action="store_true", help="run exactly the selected route module")
    args = parser.parse_args()
    if args.prepare == args.run:
        parser.error("select exactly one of --prepare or --run")
    try:
        if args.prepare:
            print(json.dumps({"status": "prepared", "moduleId": module_id(args.module),
                              "plan": str(prepare(args.module))}, sort_keys=True))
        else:
            result = run(args.module)
            print(json.dumps({"status": result["status"], "moduleId": result["moduleId"],
                              "evidence": str(evidence_root(args.module) / "result.json"),
                              "pairedRequests": PROFILE_REQUESTS}, sort_keys=True))
        return 0
    except (OSError, KeyError, TypeError, ValueError, RuntimeError) as error:
        print(f"P1 HTTP request-span module failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
