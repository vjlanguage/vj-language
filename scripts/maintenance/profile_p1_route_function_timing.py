#!/usr/bin/env python3
"""Collect one isolated ARM64 AOT route profile for P1 owner attribution."""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
PACKAGE_SNAPSHOT = ROOT / "docs/plan/evidence/native-arm64-p1-ga1-workload-current-producer-profile-v246-20261106-local/source-snapshot"
REFERENCE_ROOT = Path("/Volumes/ORICO/vj-data/vj-v2-p1-ga1-target271-reference-20261111/zig-out/targets/aarch64-macos.27.2.1...27.2.1-none/ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0")
CANDIDATE_ROOT = ROOT / "zig-out/targets/aarch64-macos.27.2.1...27.2.1-none/ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0"
ARTIFACTS = {
    "ga1": ROOT / "docs/plan/evidence/native-arm64-p1-ga1-aot-function-profile-20261112-local/aot-blog/artifacts/aot",
    "ad174": ROOT / "docs/plan/evidence/native-arm64-p1-ad174-blog-tier-attribution-20261112-local/profiles/aot/blog/artifacts/aot",
}
PRODUCERS = {"ga1": REFERENCE_ROOT / "bin/vj", "ad174": CANDIDATE_ROOT / "bin/vj"}
EXPECTED = {
    "ga1": {
        "producer": "cb35a6e7076372c74008e8e1f41355e23f27bb04587a6a8ba51908a97b091bd8",
        "api": "dfe2e69390a2994736b1bfb6d6b8f4d724f4a343a8f09278ccd8be4482cc09f5",
        "migration": "8159929590dd0cf65320a70bc6987d52c47aa8cd297d3d7c985aac509d2802c2",
    },
    "ad174": {
        "producer": "ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456",
        "api": "b8ca2fec3527f3fde5aafae5c7909121b367848213bf18a1b9e88dcd063c2d7d",
        "migration": "a6959cba7636d4a7e3407e2113eacc4042d081acbee7b9481fbc9b067cf65902",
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


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, sort_keys=True, indent=2) + "\n", encoding="utf-8")


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load diagnostic owner: {path}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def output_bytes(root: Path) -> int:
    return sum(path.stat().st_size for path in root.rglob("*") if path.is_file())


def validate_plan(module_id: str, evidence: Path) -> dict:
    plan_path = evidence / "acquisition-plan.json"
    plan = json.loads(plan_path.read_text(encoding="utf-8"))
    if plan.get("schema") != "vj.p1.route-function-timing-module.v1":
        raise RuntimeError("unsupported route-function acquisition plan")
    if plan.get("moduleId") != module_id or plan.get("status") not in {"prepared", "running"}:
        raise RuntimeError("selected module does not have a prepared matching acquisition plan")
    if plan.get("owners", {}).get("runnerSha256") != sha256(Path(__file__).resolve()):
        raise RuntimeError("profile runner changed after the acquisition plan was recorded")
    if plan.get("owners", {}).get("serviceCorrectnessSha256") != sha256(
            ROOT / "scripts/checks/product/check_vj_service_correctness.py"):
        raise RuntimeError("service-correctness helper changed after the acquisition plan was recorded")
    if plan.get("owners", {}).get("gaModuleRunnerSha256") != sha256(
            ROOT / "scripts/checks/product/vjblog/run_ga_module.py"):
        raise RuntimeError("port-lease owner changed after the acquisition plan was recorded")
    if not PACKAGE_SNAPSHOT.is_dir():
        raise RuntimeError("the immutable v246 package snapshot is unavailable")
    manifest = PACKAGE_SNAPSHOT.parent / "source-snapshot-manifest.json"
    if sha256(manifest) != plan["source"]["packageSnapshotManifestSha256"]:
        raise RuntimeError("package snapshot manifest differs from the acquisition plan")
    if evidence.joinpath("result.json").exists():
        raise RuntimeError("module already has a result; completed evidence is immutable")
    if output_bytes(evidence) > plan["storage"]["stopThresholdBytes"]:
        raise RuntimeError("module evidence is already at its declared stop threshold")
    return plan


def import_owners():
    harness = load_module("vj_service_correctness_for_p1_route_timing",
                          ROOT / "scripts/checks/product/check_vj_service_correctness.py")
    harness.PACKAGE_ROOT = PACKAGE_SNAPSHOT
    runner = load_module("vjblog_ga_module_owner_for_p1_route_timing",
                         ROOT / "scripts/checks/product/vjblog/run_ga_module.py")
    return harness, runner


def recover_completed_cell(harness, module_name: str, route: str, producer_name: str,
                           evidence: Path, plan: dict) -> dict:
    """Accept a completed cell from its retained raw records without rerunning it."""
    cell = evidence / producer_name
    producer = PRODUCERS[producer_name]
    artifacts = ARTIFACTS[producer_name]
    expected = EXPECTED[producer_name]
    api_artifact = artifacts / "api.vjp"
    migration_artifact = artifacts / "migration.vjp"
    plan_producer = plan["producers"][producer_name]
    if sha256(producer) != expected["producer"] or sha256(producer) != plan_producer["producerSha256"]:
        raise RuntimeError(f"{producer_name} producer identity differs from this cell")
    if sha256(api_artifact) != expected["api"] or sha256(api_artifact) != plan_producer["apiArtifactSha256"]:
        raise RuntimeError(f"{producer_name} API artifact identity differs from this cell")
    if sha256(migration_artifact) != expected["migration"] or sha256(migration_artifact) != plan_producer["migrationArtifactSha256"]:
        raise RuntimeError(f"{producer_name} migration artifact identity differs from this cell")

    api_dir = cell / "api"
    profile_path = api_dir / "cost.json"
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    if not isinstance(profile.get("functions"), list) or not profile["functions"]:
        raise RuntimeError(f"{producer_name} profile has no function records")
    request_paths = sorted(api_dir.glob("request-*.json"))
    readiness_paths = sorted(api_dir.glob("readiness-*.json"))
    if len(request_paths) != WARMUP_REQUESTS + PROFILE_REQUESTS:
        raise RuntimeError(f"{producer_name} retained request count is incomplete")
    request_records = [json.loads(path.read_text(encoding="utf-8")) for path in request_paths]
    if any(item.get("path") != route or item.get("status") != 200 or
           item.get("validated") is not True for item in request_records):
        raise RuntimeError(f"{producer_name} retained route request contract failed")
    body_digests = {item.get("canonicalBodySha256") for item in request_records}
    if len(body_digests) != 1 or None in body_digests:
        raise RuntimeError(f"{producer_name} route response was not stable")
    ready_records = [json.loads(path.read_text(encoding="utf-8")) for path in readiness_paths]
    if not any(item.get("path") == "/health" and item.get("status") == 200 and
               item.get("validated") is True for item in ready_records):
        raise RuntimeError(f"{producer_name} has no successful readiness record")
    for exit_path in (cell / "migration/exit.json", api_dir / "exit.json"):
        record = json.loads(exit_path.read_text(encoding="utf-8"))
        if record.get("exit") != 0 or record.get("forced") or not record.get("processGroupExited"):
            raise RuntimeError(f"{producer_name} process did not exit cleanly: {exit_path}")
    database = cell / "runtime/data/vjblog.db"
    harness.require(harness.rows(database, "PRAGMA integrity_check") == [("ok",)],
                    f"{producer_name} private database integrity check failed")

    top_functions = []
    for function in profile["functions"]:
        value = function.get("attributedExclusiveCpuNs")
        if type(value) is int and value > 0:
            name = bytes.fromhex(function.get("nameHex", "")).decode("utf-8", errors="replace")
            source = bytes.fromhex(function.get("sourcePathHex", "")).decode("utf-8", errors="replace")
            top_functions.append({"cpuNs": value, "function": name, "sourcePath": source,
                                  "functionId": function.get("id"), "scopes": function.get("scopes")})
    top_functions.sort(key=lambda item: item["cpuNs"], reverse=True)
    return {
        "producer": producer_name,
        "producerSha256": sha256(producer),
        "apiArtifactSha256": sha256(api_artifact),
        "migrationArtifactSha256": sha256(migration_artifact),
        "validatedResponses": len(request_records),
        "readinessResponses": sum(item.get("status") == 200 and item.get("validated") is True
                                  for item in ready_records),
        "canonicalBodySha256": next(iter(body_digests)),
        "databaseIntegrity": "ok",
        "profileSchema": profile.get("schema"),
        "functionExclusiveTimingMode": profile.get("functionExclusiveTimingMode", "unavailable-in-producer"),
        "profileSha256": sha256(profile_path),
        "profileBytes": profile_path.stat().st_size,
        "profiledFunctionCount": len(profile["functions"]),
        "topFunctionsByExclusiveCpu": top_functions[:20],
        "phaseCpuNs": {name: value.get("cpuNs") for name, value in profile.get("phases", {}).items()},
        "performanceAcceptance": False,
        "evidencePath": str(cell.relative_to(ROOT)),
        "recoveredFromRetainedCell": True,
    }


def profile_producer(harness, runner, module_name: str, route: str, oracle,
                     producer_name: str, evidence: Path, plan: dict) -> dict:
    producer = PRODUCERS[producer_name]
    artifact_root = ARTIFACTS[producer_name]
    expected = EXPECTED[producer_name]
    if sha256(producer) != expected["producer"]:
        raise RuntimeError(f"{producer_name} producer identity changed")
    api_artifact = artifact_root / "api.vjp"
    migration_artifact = artifact_root / "migration.vjp"
    if sha256(api_artifact) != expected["api"] or sha256(migration_artifact) != expected["migration"]:
        raise RuntimeError(f"{producer_name} AOT artifact identity changed")

    cell = evidence / producer_name
    cell.mkdir(parents=True, exist_ok=False)
    runtime = cell / "runtime"
    runtime.mkdir()
    process_env = {
        "VJ_ARTIFACT_ROOT": str(producer.parent.parent),
        "VJ_ENV": "development",
        "VJBLOG_ROOT": str(runtime),
        "VJBLOG_PACKAGE_ROOT": str(PACKAGE_SNAPSHOT / "vjblog"),
        "VJBLOG_PORT": "0",
        "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
        "VJBLOG_ADMIN_USERNAME": "admin",
        "VJBLOG_ADMIN_PASSWORD": "admin",
        "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "256",
    }
    module_spec = plan["producers"][producer_name]
    for artifact_name, artifact in (("api.vjp", api_artifact), ("migration.vjp", migration_artifact)):
        identity_key = "apiArtifactSha256" if artifact_name == "api.vjp" else "migrationArtifactSha256"
        if module_spec[identity_key] != sha256(artifact):
            raise RuntimeError(f"{producer_name} {artifact_name} differs from the acquisition plan")

    with runner.module_port_leases("service-correctness-aot-blog") as ports:
        process_env["VJBLOG_PORT"] = str(ports["VJBLOG_PORT"])
        migration_dir = cell / "migration"
        with harness.Process(migration_dir, [str(producer), "run", str(migration_artifact)],
                             process_env, startup_trace=False) as migration_process:
            migration_process.finish(120)

        database = runtime / "data/vjblog.db"
        harness.require(harness.rows(database, "PRAGMA integrity_check") == [("ok",)],
                        "private migration database failed integrity check")
        harness.require(harness.rows(database, "SELECT slug,status FROM posts ORDER BY id") ==
                        [("hello-vjblog", "published"), ("scheduled-example", "scheduled")],
                        "private database seed differs from the frozen Blog fixture")
        harness.normalize_blog_seed_timestamps(database)

        api_dir = cell / "api"
        process = harness.Process(api_dir, [str(producer), "run", str(api_artifact)], process_env,
                                  diagnostic_tiers=True, function_timing=True, startup_trace=False)
        client = harness.Client(process, int(process_env["VJBLOG_PORT"]), blog=True,
                                lane=producer_name, workload=f"blog/{module_name}")
        try:
            client.ready(lambda value: value.get("status") == "ok" and
                         value.get("database", {}).get("schema_ready") is True and
                         value.get("database", {}).get("url") == "sqlite:" + str(database) and
                         value.get("app", {}).get("root_dir") == str(runtime))
            for _ in range(WARMUP_REQUESTS):
                client.expect("GET", route, 200, oracle)
            for _ in range(PROFILE_REQUESTS):
                client.expect("GET", route, 200, oracle)
            harness.require(len(client.responses) == WARMUP_REQUESTS + PROFILE_REQUESTS and
                            client.validated_response_count() == WARMUP_REQUESTS + PROFILE_REQUESTS +
                            len(client.readiness_responses),
                            "route module response count differs from its acquisition plan")
        finally:
            process.__exit__(None, None, None)

    profile_path = api_dir / "cost.json"
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    harness.require(isinstance(profile.get("functions"), list) and bool(profile["functions"]),
                    "function profile has no function entries")
    digests = {harness.canonical_response_summary(response.body, "application/json")[0]
               for response in client.responses}
    harness.require(len(digests) == 1, "profiled route response changed during one producer cell")
    exclusive = []
    for function in profile["functions"]:
        value = function.get("attributedExclusiveCpuNs")
        if type(value) is int and value > 0:
            name = bytes.fromhex(function.get("nameHex", "")).decode("utf-8", errors="replace")
            source = bytes.fromhex(function.get("sourcePathHex", "")).decode("utf-8", errors="replace")
            exclusive.append({"cpuNs": value, "function": name, "sourcePath": source,
                              "functionId": function.get("id"), "scopes": function.get("scopes")})
    exclusive.sort(key=lambda item: item["cpuNs"], reverse=True)
    return {
        "producer": producer_name,
        "producerSha256": sha256(producer),
        "apiArtifactSha256": sha256(api_artifact),
        "migrationArtifactSha256": sha256(migration_artifact),
        "validatedResponses": len(client.responses),
        "canonicalBodySha256": next(iter(digests)),
        "databaseIntegrity": "ok",
        "profileSchema": profile.get("schema"),
        "functionExclusiveTimingMode": profile.get("functionExclusiveTimingMode", "unavailable-in-producer"),
        "profileSha256": sha256(profile_path),
        "profileBytes": profile_path.stat().st_size,
        "profiledFunctionCount": len(profile["functions"]),
        "topFunctionsByExclusiveCpu": exclusive[:20],
        "phaseCpuNs": {name: value.get("cpuNs") for name, value in profile.get("phases", {}).items()},
        "performanceAcceptance": False,
        "evidencePath": str(cell.relative_to(ROOT)),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", choices=sorted(ROUTES), required=True,
                        help="run exactly one route attribution module")
    args = parser.parse_args()
    route, oracle = ROUTES[args.module]
    module_id = f"p1-route-{args.module}-function-timing"
    evidence = ROOT / "docs/plan/evidence/native-arm64-p1-route-function-timing-modules-20261112-local" / args.module
    plan = validate_plan(module_id, evidence)
    harness, runner = import_owners()
    identities = {}
    results = []
    for producer_name in ("ga1", "ad174"):
        if (evidence / producer_name).exists():
            results.append(recover_completed_cell(harness, args.module, route, producer_name,
                                                   evidence, plan))
        else:
            results.append(profile_producer(harness, runner, args.module, route, oracle,
                                            producer_name, evidence, plan))
        identities[producer_name] = results[-1]["producerSha256"]
        used = output_bytes(evidence)
        if used > plan["storage"]["stopThresholdBytes"]:
            raise RuntimeError(f"module exceeded its stop threshold after {producer_name}: {used} bytes")
    harness.require(results[0]["canonicalBodySha256"] == results[1]["canonicalBodySha256"],
                    "GA1 and current producer returned different canonical route responses")
    result = {
        "schema": "vj.p1.route-function-timing-module.v1",
        "status": "passed-scoped",
        "moduleId": module_id,
        "route": {"method": "GET", "path": route},
        "target": plan["target"],
        "workload": plan["workload"],
        "producerCells": results,
        "producerIdentities": identities,
        "responseParity": True,
        "functionTiming": "Owner attribution only; producer schema differences and timing instrumentation preclude cross-version CPU ratios.",
        "performanceAcceptance": False,
        "optimizationContractCredit": 0,
        "evidenceBytes": output_bytes(evidence),
        "nextStep": "Compare matched function names and source owners within this route, then inspect only the top stable owner in source before changing runtime code.",
    }
    write_json(evidence / "result.json", result)
    print(json.dumps({"status": result["status"], "moduleId": module_id,
                      "route": route, "responsesPerProducer": PROFILE_REQUESTS,
                      "evidenceBytes": result["evidenceBytes"],
                      "result": str(evidence / "result.json")}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
