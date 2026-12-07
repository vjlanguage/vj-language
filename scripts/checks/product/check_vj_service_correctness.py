#!/usr/bin/env python3
"""Acquire real service evidence without running a Node.js comparison."""
from __future__ import annotations

import argparse
import base64
from contextlib import ExitStack, closing
from dataclasses import dataclass
import gzip
import hashlib
import http.client
import importlib.util
import json
import math
import os
from pathlib import Path
import signal
import select
import shutil
import socket
import sqlite3
import struct
import subprocess
import tarfile
import tempfile
import time
from typing import Any, Callable

REPOSITORY_ROOT = Path(__file__).resolve().parents[3]
# The checker and its lifecycle owner always come from this checkout. Package
# inputs may be rooted at a separately frozen source tree for reproducible
# cross-producer correctness runs.
PACKAGE_ROOT = REPOSITORY_ROOT
BLOG_PACKAGE_ROOT = REPOSITORY_ROOT / "vjblog"
BLOG_APPLICATION_CONTRACT: dict[str, Any] = {
    "schema": "vj.vjblog.application-contract/v1",
    "postAuthorId": None,
    "sha256": None,
}
GA1_BLOG_SOURCE_COMMIT = "6f79383684d9beb5ce64958e8bbc6f55d2b4533c"
GA1_POST_MUTATION_SOURCE_SHA256 = "306ca5b06c2110af59fa694dba017c33344c785dca58613ee7f93bdf00b91f56"
SUPPORTED_TIER_PROFILE_SCHEMAS = {"vj-component-cost/v5", "vj-component-cost/v9", "vj-component-cost/v15", "vj-component-cost/v16", "vj-component-cost/v17", "vj-component-cost/v18", "vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}
GROUP_OWNER_PATH = REPOSITORY_ROOT / "scripts/lib/maintenance/with_vj_build_lock.py"
_group_spec = importlib.util.spec_from_file_location("service_process_group_owner", GROUP_OWNER_PATH)
assert _group_spec is not None and _group_spec.loader is not None
_group_owner = importlib.util.module_from_spec(_group_spec)
_group_spec.loader.exec_module(_group_owner)
JSON = Any
Predicate = Callable[[JSON], bool]
BLOG_FIXTURE_PUBLISHED_AT = "2000-01-01 00:00:00"
BLOG_FIXTURE_SCHEDULED_AT = "2999-01-02 00:00:00"
CANONICAL_RESPONSE_PROJECTIONS: dict[tuple[str, str, str], JSON] = {}


def expected_service_response_counts(diagnostic_tiers: bool) -> dict[str, int]:
    """Response populations for isolated service workload selectors."""
    hot_requests = 32 if diagnostic_tiers else 0
    return {
        "expressValidatedResponses": 8 + hot_requests,
        "blogValidatedResponses": 107 + hot_requests,
        "blogPublicReadValidatedResponses": 3 * (1 + hot_requests),
    }


def scheduler_await_suspension_fields(entry: JSON, schema: str) -> dict[str, int | None]:
    """Normalize request-scoped Await wall time added by cost profile v49."""
    names = (
        "schedulerAwaitSuspendedNs", "schedulerAwaitSuspensionCount",
        "abortSchedulerAwaitSuspendedNs", "abortSchedulerAwaitSuspensionCount",
    )
    if schema not in {"vj-component-cost/v49", "vj-component-cost/v50"}:
        return {name: None for name in names}
    values: dict[str, int] = {}
    for name in names:
        value = entry.get(name)
        require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                "malformed request scheduler Await counter: " + name)
        values[name] = value
    require(values["abortSchedulerAwaitSuspendedNs"] <= values["schedulerAwaitSuspendedNs"] and
            values["abortSchedulerAwaitSuspensionCount"] <= values["schedulerAwaitSuspensionCount"],
            "inconsistent request scheduler Await abort counters")
    return values


def scheduler_ready_queue_attribution(profile: JSON,
        request_transfer: dict[str, JSON] | None) -> dict[str, JSON] | None:
    """Keep each ready-queue interval separate; per-request sums are not critical-path time."""
    if profile.get("schema") != "vj-component-cost/v50":
        return None
    raw = profile.get("schedulerReadyQueueAttribution")
    require(isinstance(raw, dict), "missing scheduler ready-queue interval attribution")
    require(raw.get("schema") == "vj.scheduler-ready-queue/v1",
            "unsupported scheduler ready-queue attribution schema")
    incomplete = raw.get("incomplete")
    require(type(incomplete) is bool, "malformed scheduler ready-queue completeness")
    capacity = raw.get("capacity")
    dropped = raw.get("droppedEvents")
    require(type(capacity) is int and 0 < capacity <= 65536,
            "invalid scheduler ready-queue capacity")
    require(type(dropped) is int and 0 <= dropped <= (1 << 64) - 1,
            "malformed scheduler ready-queue dropped-event count")
    require(incomplete or dropped == 0,
            "complete scheduler ready-queue attribution contains dropped events")
    entries = raw.get("entries")
    require(isinstance(entries, list) and len(entries) <= capacity,
            "malformed scheduler ready-queue events")

    transfer_identities = set()
    transfer_incomplete = request_transfer is None or request_transfer["incomplete"]
    if request_transfer is not None:
        transfer_identities = {
            (entry["request"], entry["owner"], entry["slot"], entry["generation"])
            for entry in request_transfer["entries"]
        }
    retained_requests = {identity[0] for identity in transfer_identities}
    dropped_transfers = request_transfer.get("droppedEntries", 0) if request_transfer is not None else 0
    unmatched_identities = set()
    normalized: list[dict[str, JSON]] = []
    unmatched = 0
    for event_index, item in enumerate(entries):
        require(isinstance(item, dict), "malformed scheduler ready-queue event")
        request = item.get("request")
        owner = item.get("requestOwner")
        request_slot = item.get("requestSlot")
        request_generation = item.get("requestGeneration")
        scheduler_slot = item.get("schedulerSlot")
        scheduler_generation = item.get("schedulerGeneration")
        enqueued = item.get("enqueuedAtNs")
        unlinked = item.get("unlinkedAtNs")
        wait = item.get("waitNs")
        enqueue_depth = item.get("enqueueDepth")
        unlink_depth = item.get("unlinkDepth")
        dequeued = item.get("dequeued")
        identity_values = (request, owner, request_slot, request_generation,
                           scheduler_slot, scheduler_generation, enqueued, unlinked,
                           wait, enqueue_depth, unlink_depth)
        require(all(type(value) is int and 0 <= value <= (1 << 64) - 1
                    for value in identity_values),
                "malformed scheduler ready-queue event counter")
        require(request > 0 and owner > 0 and request_generation > 0 and
                scheduler_generation > 0 and enqueued > 0 and unlinked >= enqueued and
                wait == unlinked - enqueued and enqueue_depth > 0 and unlink_depth > 0,
                "inconsistent scheduler ready-queue event")
        require(type(dequeued) is bool, "malformed scheduler ready-queue unlink kind")
        request_identity = (request, owner, request_slot, request_generation)
        if request_identity not in transfer_identities:
            require(request not in retained_requests,
                    "scheduler ready-queue event disagrees with retained request transfer identity")
            unmatched_identities.add(request_identity)
            unmatched += 1
        normalized.append({
            "eventIndex": event_index, "request": request, "requestOwner": owner, "requestSlot": request_slot,
            "requestGeneration": request_generation, "schedulerSlot": scheduler_slot,
            "schedulerGeneration": scheduler_generation, "enqueuedAtNs": enqueued,
            "unlinkedAtNs": unlinked, "waitNs": wait, "enqueueDepth": enqueue_depth,
            "unlinkDepth": unlink_depth, "dequeued": dequeued,
        })
    require(transfer_incomplete or len(unmatched_identities) <= dropped_transfers,
            "scheduler ready-queue event has no matching request transfer")
    return {"schema": raw["schema"], "incomplete": incomplete, "capacity": capacity,
            "droppedEvents": dropped, "unmatchedRequestEvents": unmatched,
            "entries": normalized}


class CheckFailure(RuntimeError):
    """A required application or evidence invariant failed."""


def require(condition: bool, message: str) -> None:
    if not condition:
        raise CheckFailure(message)


def optional_profile_count(record: JSON, field: str) -> int | None:
    """Preserve absent profile counters as unknown instead of measured zero."""
    require(isinstance(record, dict), "profile counter owner must be an object")
    value = record.get(field)
    if value is None:
        return None
    require(type(value) is int and 0 <= value <= (1 << 64) - 1,
            "malformed optional profile counter: " + field)
    return value


def checked_host_call_dispatches(profile: JSON, checked_opcodes: dict[str, int]) -> dict[str, int] | None:
    """Validate the checked CALL_HOST module/ordinal map introduced in v33."""
    if profile.get("schema") not in {"vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        return None
    raw = profile.get("checkedHostCalls")
    require(isinstance(raw, dict), "missing checked host-call dispatch attribution")
    normalized: dict[str, int] = {}
    for identity, value in raw.items():
        parts = identity.split(":") if isinstance(identity, str) else []
        require(len(parts) == 2 and all(part.isascii() and part.isdecimal() and
                str(int(part)) == part and 0 <= int(part) <= 0xffffffff for part in parts),
                "invalid checked host-call identity")
        require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                "malformed checked host-call dispatch count")
        normalized[identity] = value
    drops = profile.get("checkedHostCallDrops")
    require(type(drops) is int and drops == 0,
            "checked host-call identity table overflowed")
    require(sum(normalized.values()) == checked_opcodes.get("13", 0),
            "checked host-call identities differ from CALL_HOST dispatches")
    return normalized


def checked_dispatch_profile_fields(schema: str) -> tuple[str, str, str | None, str]:
    """Return the checked-counter fields and their producer-declared unit."""
    if schema in {"vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        return ("checkedDispatchStepsByFunction", "checkedDispatchSteps",
                "checkedDispatchOpcodeCounts", "validated-opcode-dispatch")
    if schema == "vj-component-cost/v5":
        return ("checkedInstructionsByFunction", "checkedInstructions", None,
                "producer-defined-checked-instruction-counter:v5")
    return ("checkedInstructionsByFunction", "checkedInstructions",
            "checkedInstructionOpcodes", f"schema-specific-checked-counter:{schema}")


def checked_owner_attribution(execution: JSON, checked: dict[str, int],
                              checked_opcodes: dict[str, int],
                              identities: set[int]) -> tuple[list[dict[str, int]], list[dict[str, int]]]:
    """Validate v40 per-function opcode and native-call fallback cross-tabs."""
    raw_owners = execution.get("checkedDispatchOpcodesByFunction")
    require(isinstance(raw_owners, list) and len(raw_owners) <= 4096,
            "missing or oversized checked opcode/function attribution")
    require(type(execution.get("checkedDispatchOpcodeOwnerDrops")) is int and
            execution["checkedDispatchOpcodeOwnerDrops"] == 0,
            "checked opcode/function attribution overflowed")
    opcode_owners: list[dict[str, int]] = []
    owner_function_totals: dict[str, int] = {}
    owner_opcode_totals: dict[str, int] = {}
    seen_owner_opcodes: set[tuple[int, int]] = set()
    def counter(value: JSON) -> int:
        require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                "malformed checked owner count")
        return value
    for row in raw_owners:
        require(isinstance(row, dict), "malformed checked opcode/function row")
        function = counter(row.get("function"))
        opcode = counter(row.get("opcode"))
        amount = counter(row.get("count"))
        require(opcode < 256 and amount > 0 and
                (function == 0xffffffff or function in identities),
                "invalid checked opcode/function identity")
        pair = (function, opcode)
        require(pair not in seen_owner_opcodes, "duplicate checked opcode/function identity")
        seen_owner_opcodes.add(pair)
        if function != 0xffffffff:
            key = str(function)
            owner_function_totals[key] = owner_function_totals.get(key, 0) + amount
        key = str(opcode)
        owner_opcode_totals[key] = owner_opcode_totals.get(key, 0) + amount
        opcode_owners.append({"function": function, "opcode": opcode, "count": amount})
    require(owner_function_totals == checked,
            "checked opcode/function owners differ from per-function dispatch totals")
    require(owner_opcode_totals == checked_opcodes,
            "checked opcode/function owners differ from process opcode totals")

    raw_fallbacks = execution.get("checkedNativeCallFallbacksByFunction")
    require(isinstance(raw_fallbacks, list) and len(raw_fallbacks) <= 4096,
            "missing or oversized checked native fallback/function attribution")
    require(type(execution.get("checkedNativeCallFallbackOwnerDrops")) is int and
            execution["checkedNativeCallFallbackOwnerDrops"] == 0,
            "checked native fallback/function attribution overflowed")
    raw_reasons = execution.get("checkedNativeCallFallbackReasons")
    require(isinstance(raw_reasons, dict) and
            all(isinstance(key, str) and key.isascii() and key.isdecimal() and
                str(int(key)) == key and 0 <= int(key) < 6 for key in raw_reasons),
            "missing or malformed checked native fallback reason totals")
    reason_totals = {key: counter(value) for key, value in raw_reasons.items()}
    fallback_owners: list[dict[str, int]] = []
    fallback_reason_totals: dict[str, int] = {}
    seen_fallbacks: set[tuple[int, int]] = set()
    for row in raw_fallbacks:
        require(isinstance(row, dict), "malformed checked native fallback/function row")
        function = counter(row.get("function"))
        reason = counter(row.get("reason"))
        amount = counter(row.get("count"))
        require(reason < 6 and amount > 0 and
                (function == 0xffffffff or function in identities),
                "invalid checked native fallback/function identity")
        pair = (function, reason)
        require(pair not in seen_fallbacks, "duplicate checked native fallback/function identity")
        seen_fallbacks.add(pair)
        key = str(reason)
        fallback_reason_totals[key] = fallback_reason_totals.get(key, 0) + amount
        fallback_owners.append({"function": function, "reason": reason, "count": amount})
    require(fallback_reason_totals == reason_totals,
            "checked native fallback owners differ from process reason totals")
    return opcode_owners, fallback_owners


def resolve_blog_package_root(package_root: Path) -> Path:
    """Resolve the Blog package in either a repository snapshot or package snapshot."""
    nested = package_root / "vjblog"
    if nested.is_dir():
        return nested
    return package_root


def blog_process_environment(environment: dict[str, str], package_root: Path) -> dict[str, str]:
    """Pass source roots to the compiler before startup; keep app configuration in the env file."""
    process_environment = {
        key: environment[key] for key in ("VJ_ARTIFACT_ROOT", "VJBLOG_PACKAGE_ROOT", "VJBLOG_PORT")
    }
    configured_stdlib = environment.get("VJ_STDLIB_PATH") or os.environ.get("VJ_STDLIB_PATH")
    if configured_stdlib:
        process_environment["VJ_STDLIB_PATH"] = configured_stdlib
        return process_environment

    artifact_root = Path(environment["VJ_ARTIFACT_ROOT"])
    stdlib_roots = (
        artifact_root / "cpp-runtime/stdlib/std",
        package_root / "engine/vj/rust/std",
    )
    for stdlib_root in stdlib_roots:
        if stdlib_root.is_dir():
            process_environment["VJ_STDLIB_PATH"] = str(stdlib_root.resolve())
            return process_environment
    raise CheckFailure(
        "Blog source verification requires the producer's cpp-runtime/stdlib/std "
        "or a source snapshot's engine/vj/rust/std; the legacy engine/vj/cpp/std tree is not a match"
    )


def validate_package_root(path: Path, selected_workloads: list[str] | None = None) -> Path:
    """Require only the source files selected by this isolated service acquisition."""
    try:
        root = path.resolve(strict=True)
    except OSError as error:
        raise CheckFailure(f"package source root cannot be resolved: {path}") from error
    require(root.is_dir(), f"package source root is not a directory: {root}")
    workloads = selected_workloads if selected_workloads is not None else ["express", "blog"]
    required = ["vj.json"]
    if "express" in workloads:
        required.append("benchmarks/http/vjExpressBenchmarkServer.vj")
    if "blog" in workloads or "blog-cancellation" in workloads or "blog-public-read" in workloads:
        blog_root = resolve_blog_package_root(root)
        prefix = "vjblog/" if blog_root != root else ""
        required.extend(prefix + name for name in ("migrate.vj", "api.vj"))
        if "blog" in workloads:
            required.append(prefix + "worker.vj")
    missing = [relative for relative in required if not (root / relative).is_file()]
    require(not missing, "package source root is incomplete: " + ", ".join(missing))
    return root


def load_blog_application_contract(path: Path | None, package_root: Path) -> dict[str, Any]:
    """Load source-specific Blog effects while keeping the current contract default."""
    if path is None:
        return {"schema": "vj.vjblog.application-contract/v1", "postAuthorId": None,
                "sha256": None}
    try:
        contract_path = path.resolve(strict=True)
        contract = json.loads(contract_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise CheckFailure(f"Blog application contract cannot be read: {path}") from error
    require(isinstance(contract, dict) and
            contract.get("schema") == "vj.vjblog.application-contract/v1" and
            contract.get("sourceCommit") == GA1_BLOG_SOURCE_COMMIT and
            contract.get("sourceFile") == "vjblog/src/api/postMutationRoutes.vj" and
            contract.get("sourceSha256") == GA1_POST_MUTATION_SOURCE_SHA256 and
            type(contract.get("postAuthorId")) is int and
            contract.get("postAuthorId") == 1,
            "Blog application contract is malformed")
    relative_source = Path(contract["sourceFile"])
    if package_root.name == "vjblog" and relative_source.parts[:1] == ("vjblog",):
        relative_source = Path(*relative_source.parts[1:])
    source = package_root / relative_source
    require(source.is_file() and digest(source) == contract["sourceSha256"],
            "Blog application contract does not match its source revision")
    return {"schema": contract["schema"], "postAuthorId": contract["postAuthorId"],
            "sourceCommit": contract["sourceCommit"], "sourceFile": contract["sourceFile"],
            "sourceSha256": contract["sourceSha256"], "sha256": digest(contract_path)}


def write_json(path: Path, value: JSON) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def strict_json(raw: bytes) -> JSON:
    def pairs(items: list[tuple[str, JSON]]) -> dict[str, JSON]:
        result: dict[str, JSON] = {}
        for key, value in items:
            require(key not in result, "duplicate response JSON key")
            result[key] = value
        return result

    def constant(_value: str) -> JSON:
        raise CheckFailure("non-JSON numeric constant")

    try:
        return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs, parse_constant=constant)
    except (ValueError, UnicodeError) as error:
        raise CheckFailure("response is not strict UTF-8 JSON") from error


def json_equal(actual: JSON, expected: JSON) -> bool:
    """Compare JSON without Python's boolean/numeric coercion."""
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(json_equal(actual[key], value) for key, value in expected.items())
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(json_equal(a, b) for a, b in zip(actual, expected))
    return actual == expected


def canonical_response_projection(body: bytes, media_type: str) -> tuple[JSON, dict[str, int]]:
    """Project a response in memory, masking only declared runtime-generated fields."""
    if media_type != "application/json":
        return {"$nonJsonBodySha256": hashlib.sha256(body).hexdigest()}, {}
    value = strict_json(body)
    dynamic_counts: dict[str, int] = {}
    token_keys = {"token", "access_token", "refresh_token", "accesstoken", "refreshtoken",
                  "token_hash", "access_token_hash", "refresh_token_hash"}
    timestamp_keys = {"timestamp", "created_at", "updated_at", "published_at", "expires_at",
                      "used_at", "revoked_at", "generated_at", "issued_at", "servertime",
                      "server_time", "uptime", "uptime_seconds", "uptimeseconds"}
    runtime_path_keys = {"root_dir", "rootdir", "runtime_path", "runtimepath"}

    def normalize(current: JSON, key: str = "", parent: str = "") -> JSON:
        normalized_key = key.casefold()
        if normalized_key in token_keys:
            kind = "token"
        elif normalized_key in timestamp_keys:
            kind = "timestamp"
        elif (normalized_key in runtime_path_keys or normalized_key == "preview_url" or
              (normalized_key == "storage_path" and parent.casefold() == "media") or
              (normalized_key == "url" and parent.casefold() == "database")):
            kind = "runtimePath"
        else:
            kind = ""
        if kind:
            dynamic_counts[kind] = dynamic_counts.get(kind, 0) + 1
            return {"$runtimeGenerated": kind, "$valueType": type(current).__name__}
        if isinstance(current, dict):
            return {name: normalize(item, name, key) for name, item in sorted(current.items())}
        if isinstance(current, list):
            return [normalize(item, key=key) for item in current]
        return current

    normalized = normalize(value)
    return normalized, dynamic_counts


def canonical_response_summary(body: bytes, media_type: str) -> tuple[str, dict[str, int]]:
    """Hash response semantics while masking only declared runtime-generated fields."""
    if media_type != "application/json":
        return hashlib.sha256(body).hexdigest(), {}
    normalized, dynamic_counts = canonical_response_projection(body, media_type)
    encoded = json.dumps(normalized, ensure_ascii=False, sort_keys=True,
                         separators=(",", ":"), allow_nan=False).encode("utf-8")
    return hashlib.sha256(encoded).hexdigest(), dynamic_counts


def json_difference_paths(left: JSON, right: JSON, path: str = "$", *, limit: int = 100) -> list[str]:
    """Return differing JSON paths only; never include either field value."""
    differences: list[str] = []

    def visit(first: JSON, second: JSON, current: str) -> None:
        if len(differences) >= limit:
            return
        if type(first) is not type(second):
            differences.append(current)
        elif isinstance(first, dict):
            first_keys, second_keys = set(first), set(second)
            if first_keys != second_keys:
                differences.append(current + "/<keys>")
            for key in sorted(first_keys & second_keys):
                visit(first[key], second[key], current + "/" + str(key))
        elif isinstance(first, list):
            if len(first) != len(second):
                differences.append(current + "/<length>")
            for index, (first_item, second_item) in enumerate(zip(first, second)):
                visit(first_item, second_item, current + "/" + str(index))
        elif first != second:
            differences.append(current)

    visit(left, right, path)
    return differences[:limit]


def candidate_generation_observation(profile: JSON) -> JSON | None:
    """Validate and retain candidate-memory counters in the tier observation."""
    if profile.get("schema") not in {"vj-component-cost/v36", "vj-component-cost/v37",
                                     "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        return None
    raw_generation = profile.get("candidateGeneration")
    require(isinstance(raw_generation, dict), "missing candidate generation accounting")
    raw_memory = raw_generation.get("memory")
    require(isinstance(raw_memory, dict), "missing candidate memory accounting")

    def count(value: JSON) -> int:
        require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                "malformed candidate generation count")
        return value

    memory = {
        "completedAttempts": count(raw_memory.get("completedAttempts")),
        "peakReservedBytes": count(raw_memory.get("peakReservedBytes")),
        "quotaBytes": count(raw_memory.get("quotaBytes")),
    }
    if profile.get("schema") in {"vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50"}:
        if profile.get("schema") in {"vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50"}:
            memory["ownerPeakReservedBytes"] = count(raw_memory.get("ownerPeakReservedBytes"))
        memory["maxOwnerReservedBytesAfterAttempt"] = count(raw_memory.get("maxOwnerReservedBytesAfterAttempt"))
    generation = {
        "submitted": count(raw_generation.get("submitted")),
        "published": count(raw_generation.get("published")),
        "failed": count(raw_generation.get("failed")),
        "memory": memory,
    }
    require(generation["published"] <= generation["submitted"] and
            generation["failed"] <= generation["submitted"] and
            generation["memory"]["completedAttempts"] <= generation["submitted"] and
            generation["published"] <= generation["memory"]["completedAttempts"],
            "inconsistent candidate generation accounting")
    return generation


def verify_tier_profile(profile: JSON, process_id: int) -> dict[str, JSON]:
    """Validate actual execution evidence without treating publication as use."""
    require(isinstance(profile, dict), "tier profile must be an object")
    require(profile.get("schema") in SUPPORTED_TIER_PROFILE_SCHEMAS, "unexpected tier profile schema")
    candidate_generation = candidate_generation_observation(profile)
    if profile.get("schema") == "vj-component-cost/v5":
        require("inlineHostEffects" not in profile,
                "v5 profile unexpectedly publishes inline host-effect attribution")
    else:
        require(isinstance(profile.get("inlineHostEffects"), dict), "inline host effect profile is missing")
    require(profile.get("performanceScoresExcluded") is True, "profile is not excluded from performance scores")
    require(profile.get("borrowedCountersOverlapRootedBudget") is True, "borrowed attribution lacks overlap declaration")
    require(type(process_id) is int and process_id > 0 and
            type(profile.get("processId")) is int and profile["processId"] == process_id,
            "tier profile belongs to another process")

    def count(value: JSON) -> int:
        require(type(value) is int and 0 <= value <= (1 << 64) - 1, "malformed tier execution count")
        return value

    request_transfer: dict[str, JSON] | None = None
    request_tier_events: dict[str, JSON] | None = None
    request_jit_events: dict[str, JSON] | None = None
    if profile.get("schema") in {"vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        raw_transfer = profile.get("requestParameterTransfer")
        require(isinstance(raw_transfer, dict), "missing request parameter-transfer attribution")
        require(type(raw_transfer.get("incomplete")) is bool,
                "malformed request parameter-transfer completeness")
        capacity = count(raw_transfer.get("capacity"))
        require(capacity > 0 and capacity <= 65536,
                "invalid request parameter-transfer capacity")
        dropped = count(raw_transfer.get("droppedEntries"))
        raw_entries = raw_transfer.get("entries")
        require(isinstance(raw_entries, list) and len(raw_entries) <= capacity,
                "malformed request parameter-transfer entries")
        seen_requests: set[tuple[int, int, int, int]] = set()
        transfer_entries: list[dict[str, JSON]] = []
        for item in raw_entries:
            require(isinstance(item, dict), "malformed request parameter-transfer entry")
            request = count(item.get("request"))
            owner = count(item.get("owner"))
            slot = count(item.get("slot"))
            generation = count(item.get("generation"))
            require(request > 0 and owner > 0 and generation > 0,
                    "invalid request parameter-transfer identity")
            identity = (request, owner, slot, generation)
            require(identity not in seen_requests,
                    "duplicate request parameter-transfer identity")
            seen_requests.add(identity)
            cpu_ns = count(item.get("transferCpuNs"))
            calls = count(item.get("transferCalls"))
            abort_cpu_ns = count(item.get("abortTransferCpuNs"))
            abort_calls = count(item.get("abortTransferCalls"))
            scheduler_cpu_ns = count(item.get("schedulerAdvanceCpuNs"))
            scheduler_advances = count(item.get("schedulerAdvanceCount"))
            abort_scheduler_cpu_ns = count(item.get("abortSchedulerAdvanceCpuNs"))
            abort_scheduler_advances = count(item.get("abortSchedulerAdvanceCount"))
            await_suspension = scheduler_await_suspension_fields(item, str(profile.get("schema")))
            completed = item.get("completed")
            aborted = item.get("abortCaptured")
            abandoned = item.get("abandoned")
            require(type(completed) is bool and type(aborted) is bool and type(abandoned) is bool,
                    "malformed request parameter-transfer lifecycle")
            require(not (completed and abandoned) and abort_cpu_ns <= cpu_ns and abort_calls <= calls and
                    abort_scheduler_cpu_ns <= scheduler_cpu_ns and abort_scheduler_advances <= scheduler_advances,
                    "inconsistent request parameter-transfer lifecycle counters")
            transfer_entries.append({
                "request": request, "owner": owner, "slot": slot, "generation": generation,
                "transferCpuNs": cpu_ns, "transferCalls": calls, "completed": completed,
                "abortCaptured": aborted, "abortTransferCpuNs": abort_cpu_ns,
                "abortTransferCalls": abort_calls, "abandoned": abandoned,
                "schedulerAdvanceCpuNs": scheduler_cpu_ns,
                "schedulerAdvanceCount": scheduler_advances,
                "abortSchedulerAdvanceCpuNs": abort_scheduler_cpu_ns,
                "abortSchedulerAdvanceCount": abort_scheduler_advances,
                **await_suspension,
            })
        request_transfer = {"incomplete": raw_transfer["incomplete"], "capacity": capacity,
                            "droppedEntries": dropped, "entries": transfer_entries}
        await_entries = [entry for entry in transfer_entries
                         if entry["schedulerAwaitSuspensionCount"] is not None]
        request_transfer["schedulerAwaitSuspendedNs"] = (
            sum(int(entry["schedulerAwaitSuspendedNs"]) for entry in await_entries)
            if await_entries else None)
        request_transfer["schedulerAwaitSuspensionCount"] = (
            sum(int(entry["schedulerAwaitSuspensionCount"]) for entry in await_entries)
            if await_entries else None)
    scheduler_ready_queue_events = scheduler_ready_queue_attribution(profile, request_transfer)

    raw_tier_events = profile.get("requestTierEventAttribution")
    if raw_tier_events is not None:
        require(isinstance(raw_tier_events, dict) and
                raw_tier_events.get("schema") == "vj.request-tier-events/v1",
                "unexpected request tier-event schema")
        require(type(raw_tier_events.get("incomplete")) is bool,
                "malformed request tier-event completeness")
        capacity = count(raw_tier_events.get("capacity"))
        dropped = count(raw_tier_events.get("droppedEntries"))
        raw_entries = raw_tier_events.get("entries")
        require(0 < capacity <= 65536 and isinstance(raw_entries, list) and len(raw_entries) <= capacity,
                "malformed request tier-event entries")
        seen: set[tuple[int, int, int, int]] = set()
        event_entries: list[dict[str, JSON]] = []
        def checked_call_reason_counts(raw: object) -> dict[str, int] | None:
            if profile.get("schema") not in {"vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
                return None
            require(isinstance(raw, dict), "missing checked native call fallback reasons")
            normalized: dict[str, int] = {}
            for key, value in raw.items():
                require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                        str(int(key)) == key and 0 <= int(key) < 6,
                        "invalid checked native call fallback reason")
                normalized[key] = count(value)
            return normalized
        promotion_event_names = (
            "nativePromotion", "jitFeedbackThreshold", "optimizedFeedbackThreshold",
            "traceFeedbackThreshold", "traceBackedgeThreshold", "traceAsyncResumeThreshold")
        def promotion_event_counts(raw: object) -> dict[str, int] | None:
            if profile.get("schema") not in {"vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
                return None
            require(isinstance(raw, dict) and set(raw) == set(promotion_event_names),
                    "missing or malformed promotion event counts")
            return {key: count(raw[key]) for key in promotion_event_names}
        for item in raw_entries:
            require(isinstance(item, dict), "malformed request tier-event entry")
            identity = (count(item.get("request")), count(item.get("owner")),
                        count(item.get("slot")), count(item.get("generation")))
            require(identity[0] > 0 and identity[1] > 0 and identity[3] > 0 and identity not in seen,
                    "invalid or duplicate request tier-event identity")
            seen.add(identity)
            vectors: dict[str, list[int]] = {}
            for key, length in (("tierEntries", 3), ("tierInstructions", 3),
                                ("borrowedTierEntries", 3), ("borrowedTierInstructions", 3),
                                ("opcodeAttempts", 4), ("opcodeCompletions", 4)):
                values = item.get(key)
                require(isinstance(values, list) and len(values) == length,
                        "malformed request tier-event vector: " + key)
                vectors[key] = [count(value) for value in values]
            require(all(done <= attempted for done, attempted in
                        zip(vectors["opcodeCompletions"], vectors["opcodeAttempts"])),
                    "request opcode completions exceed attempts")
            trace_attempts = count(item.get("traceAttempts"))
            trace_exits = count(item.get("traceExits"))
            trace_completed = count(item.get("traceCompletedInstructions"))
            require(trace_exits <= trace_attempts and trace_completed <= vectors["opcodeCompletions"][3],
                    "inconsistent request trace counters")
            raw_reasons = item.get("traceExitReasons")
            reasons_known = isinstance(raw_reasons, dict) or trace_exits == 0
            trace_reasons = raw_reasons if reasons_known else {}
            require(all(isinstance(key, str) and key.isascii() and key.isdecimal() and
                        str(int(key)) == key and 0 <= int(key) < 8 and
                        type(value) is int and value >= 0
                        for key, value in trace_reasons.items()),
                    "malformed request trace exit reasons")
            if reasons_known:
                require(sum(trace_reasons.values()) == trace_exits,
                        "request trace exit reasons differ from request exits")
            completed = item.get("completed")
            abandoned = item.get("abandoned")
            require(type(completed) is bool and type(abandoned) is bool and not (completed and abandoned),
                    "invalid request tier-event lifecycle")
            checked_fallback_count = (count(item.get("checkedNativeCallFallbacks"))
                if profile.get("schema") in {"vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None)
            checked_fallback_reasons = checked_call_reason_counts(
                item.get("checkedNativeCallFallbackReasons"))
            if checked_fallback_reasons is not None:
                require(sum(checked_fallback_reasons.values()) == checked_fallback_count,
                        "request checked fallback reasons differ from fallback count")
            event_entries.append({
                "request": identity[0], "owner": identity[1], "slot": identity[2], "generation": identity[3],
                **vectors, "traceAttempts": trace_attempts, "traceCompletedInstructions": trace_completed,
                "traceExits": trace_exits, "traceExitReasons": trace_reasons,
                "traceExitReasonsKnown": reasons_known,
                "nativeHandoffs": count(item.get("nativeHandoffs")),
                "deoptimizations": count(item.get("deoptimizations")),
                "directFallbacks": count(item.get("directFallbacks")),
                "indirectFallbacks": count(item.get("indirectFallbacks")),
                "checkedNativeCallFallbacks": checked_fallback_count,
                "checkedNativeCallFallbackReasons": checked_fallback_reasons,
                "promotionEvents": promotion_event_counts(item.get("promotionEvents")),
                "completed": completed, "abandoned": abandoned,
            })
        raw_unattributed = raw_tier_events.get("unattributed", {})
        require(isinstance(raw_unattributed, dict), "malformed unattributed tier-event summary")
        unattributed: dict[str, JSON] = {}
        for key, width in (("tierEntries", 3), ("tierInstructions", 3),
                           ("borrowedTierEntries", 3), ("borrowedTierInstructions", 3),
                           ("opcodeAttempts", 4), ("opcodeCompletions", 4)):
            values = raw_unattributed.get(key, [0] * width)
            require(isinstance(values, list) and len(values) == width,
                    "malformed unattributed tier-event vector: " + key)
            unattributed[key] = [count(value) for value in values]
        for key in ("traceAttempts", "traceCompletedInstructions", "traceExits", "nativeHandoffs",
                    "deoptimizations", "directFallbacks", "indirectFallbacks"):
            unattributed[key] = count(raw_unattributed.get(key, 0))
        unattributed["checkedNativeCallFallbacks"] = (count(raw_unattributed.get("checkedNativeCallFallbacks"))
            if profile.get("schema") in {"vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None)
        unattributed_checked_reasons = checked_call_reason_counts(
            raw_unattributed.get("checkedNativeCallFallbackReasons"))
        if unattributed_checked_reasons is not None:
            require(sum(unattributed_checked_reasons.values()) == unattributed["checkedNativeCallFallbacks"],
                    "unattributed checked fallback reasons differ from fallback count")
        unattributed["checkedNativeCallFallbackReasons"] = unattributed_checked_reasons
        unattributed_promotion_events = promotion_event_counts(raw_unattributed.get("promotionEvents"))
        unattributed["promotionEvents"] = unattributed_promotion_events
        unattributed["traceExitReasonsKnown"] = (
            isinstance(raw_unattributed.get("traceExitReasons"), dict) or unattributed["traceExits"] == 0)
        unattributed["traceExitReasons"] = raw_unattributed.get("traceExitReasons", {})
        require(isinstance(unattributed["traceExitReasons"], dict) and
                all(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    0 <= int(key) < 8 and type(value) is int and value >= 0
                    for key, value in unattributed["traceExitReasons"].items()),
                "malformed unattributed trace exit reasons")
        request_tier_events = {"schema": raw_tier_events["schema"],
                               "incomplete": raw_tier_events["incomplete"], "capacity": capacity,
                               "droppedEntries": dropped, "entries": event_entries,
                               "unattributed": unattributed}
        raw_evicted = raw_tier_events.get("evicted")
        evicted_promotions = {key: 0 for key in promotion_event_names}
        if raw_evicted is not None:
            require(profile.get("schema") in {"vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"},
                    "evicted tier-event summary requires promotion accounting")
            require(isinstance(raw_evicted, dict) and
                    type(raw_tier_events.get("evictedAggregateIncomplete")) is bool,
                    "malformed evicted tier-event summary")
            for key, width in (("tierEntries", 3), ("tierInstructions", 3),
                               ("borrowedTierEntries", 3), ("borrowedTierInstructions", 3),
                               ("opcodeAttempts", 4), ("opcodeCompletions", 4)):
                values = raw_evicted.get(key)
                require(isinstance(values, list) and len(values) == width,
                        "malformed evicted tier-event vector: " + key)
                for value in values:
                    count(value)
            for key in ("traceAttempts", "traceCompletedInstructions", "traceExits", "nativeHandoffs",
                        "deoptimizations", "directFallbacks", "indirectFallbacks", "checkedNativeCallFallbacks"):
                count(raw_evicted.get(key))
            require(all(done <= attempted for done, attempted in zip(
                raw_evicted["opcodeCompletions"], raw_evicted["opcodeAttempts"])) and
                raw_evicted["traceExits"] <= raw_evicted["traceAttempts"] and
                raw_evicted["traceCompletedInstructions"] <= raw_evicted["opcodeCompletions"][3],
                "inconsistent evicted tier-event counters")
            evicted_promotions = promotion_event_counts(raw_evicted.get("promotionEvents"))
            evicted_reasons = checked_call_reason_counts(raw_evicted.get("checkedNativeCallFallbackReasons"))
            require(evicted_reasons is not None and
                    sum(evicted_reasons.values()) == raw_evicted["checkedNativeCallFallbacks"],
                    "evicted checked fallback reasons differ from fallback count")
            reasons = raw_evicted.get("traceExitReasons")
            require(isinstance(reasons, dict) and all(
                isinstance(key, str) and key.isascii() and key.isdecimal() and str(int(key)) == key and
                0 <= int(key) < 8 and type(value) is int and value >= 0
                for key, value in reasons.items()) and sum(reasons.values()) == raw_evicted["traceExits"],
                "malformed evicted trace exit reasons")
            request_tier_events["evicted"] = raw_evicted
            request_tier_events["evictedAggregateIncomplete"] = raw_tier_events["evictedAggregateIncomplete"]
        process_promotion_events = promotion_event_counts(raw_tier_events.get("processPromotionEvents"))
        request_tier_events["processPromotionEvents"] = process_promotion_events
        if process_promotion_events is not None:
            combined_promotion_events = {key: unattributed_promotion_events[key] + evicted_promotions[key]
                                         for key in promotion_event_names}
            for row in event_entries:
                for key, value in row["promotionEvents"].items():
                    combined_promotion_events[key] += value
            require(combined_promotion_events == process_promotion_events,
                    "request and unattributed promotion events differ from process totals")
            request_tier_events["promotionEventsReconciliation"] = "passed"

    functions = profile.get("functions")
    require(isinstance(functions, list) and bool(functions), "profile lacks physical functions")
    identities: set[int] = set()
    observed_functions: list[dict[str, JSON]] = []
    trace_over_optimized_function_total = 0
    for function in functions:
        require(isinstance(function, dict), "malformed physical function")
        identity = count(function.get("id"))
        require(identity not in identities, "duplicate physical function id")
        identities.add(identity)
        name_hex = function.get("nameHex")
        require(isinstance(name_hex, str), "missing function name identity")
        try:
            name_bytes = bytes.fromhex(name_hex)
            name = name_bytes.decode("utf-8")
        except (ValueError, UnicodeError) as error:
            raise CheckFailure("malformed function name identity") from error
        require(name_bytes.hex() == name_hex, "noncanonical function name identity")
        attempts = function.get("rootedTierAttempts")
        instructions = function.get("rootedTierInstructions")
        require(isinstance(attempts, list) and len(attempts) == 3 and
                isinstance(instructions, list) and len(instructions) == 3,
                "malformed rooted catalog counters")
        attempts = [count(value) for value in attempts]
        instructions = [count(value) for value in instructions]
        rooted_completed = function.get("rootedTierCompletedInstructions")
        if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
            require(isinstance(rooted_completed, list) and len(rooted_completed) == 3,
                    "malformed rooted native completion counters")
            rooted_completed = [count(value) for value in rooted_completed]
            rooted_opcode_attempts = function.get("rootedTierOpcodeAttempts")
            if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
                require(isinstance(rooted_opcode_attempts, list) and len(rooted_opcode_attempts) == 3,
                        "malformed rooted native opcode-attempt counters")
                rooted_opcode_attempts = [count(value) for value in rooted_opcode_attempts]
                require(all(done <= attempts for done, attempts in zip(rooted_completed, rooted_opcode_attempts)),
                        "rooted native completions exceed opcode attempts")
        else:
            rooted_completed = None
            rooted_opcode_attempts = None
        require(all(not work or attempt for work, attempt in zip(instructions, attempts)),
                "catalog work lacks an acquired entry")
        borrowed_attempts = function.get("borrowedTierAttempts")
        borrowed_instructions = function.get("borrowedTierInstructions")
        require(isinstance(borrowed_attempts, list) and len(borrowed_attempts) == 3 and
                isinstance(borrowed_instructions, list) and len(borrowed_instructions) == 3,
                "malformed borrowed catalog counters")
        borrowed_attempts = [count(value) for value in borrowed_attempts]
        borrowed_instructions = [count(value) for value in borrowed_instructions]
        borrowed_completed = function.get("borrowedTierCompletedInstructions")
        if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
            require(isinstance(borrowed_completed, list) and len(borrowed_completed) == 3,
                    "malformed borrowed native completion counters")
            borrowed_completed = [count(value) for value in borrowed_completed]
            borrowed_opcode_attempts = function.get("borrowedTierOpcodeAttempts")
            if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
                require(isinstance(borrowed_opcode_attempts, list) and len(borrowed_opcode_attempts) == 3,
                        "malformed borrowed native opcode-attempt counters")
                borrowed_opcode_attempts = [count(value) for value in borrowed_opcode_attempts]
                require(all(done <= attempts for done, attempts in zip(borrowed_completed, borrowed_opcode_attempts)),
                        "borrowed native completions exceed opcode attempts")
        else:
            borrowed_completed = None
            borrowed_opcode_attempts = None
        require(all(not work or attempt for work, attempt in zip(borrowed_instructions, borrowed_attempts)),
                "borrowed catalog work lacks an acquired entry")
        trace_over_optimized = (count(function.get("traceOverOptimizedDispatchSelections"))
                               if profile.get("schema") in {"vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None)
        if trace_over_optimized is not None:
            trace_over_optimized_function_total += trace_over_optimized
        trace_attempts = (optional_profile_count(function, "nativeTraceAttempts")
                          if profile.get("schema") == "vj-component-cost/v5" else
                          count(function.get("nativeTraceAttempts")))
        promotion_events = None
        if profile.get("schema") in {"vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
            promotion_events = promotion_event_counts(function.get("promotionEvents"))
            require(promotion_events is not None,
                    "missing function promotion-event attribution")
        observed_function = {"id": identity, "name": name,
                             "rootedTierAttempts": attempts, "rootedTierInstructions": instructions,
                             "rootedTierCompletedInstructions": rooted_completed,
                             "rootedTierOpcodeAttempts": rooted_opcode_attempts,
                             "borrowedTierAttempts": borrowed_attempts, "borrowedTierInstructions": borrowed_instructions,
                             "borrowedTierCompletedInstructions": borrowed_completed,
                             "borrowedTierOpcodeAttempts": borrowed_opcode_attempts,
                             "nativeTraceAttempts": trace_attempts,
                             "nativeTraceInstructions": count(function.get("nativeTraceInstructions")),
                             "nativeTraceExits": optional_profile_count(function, "nativeTraceExits"),
                             "traceOverOptimizedDispatchSelections": trace_over_optimized}
        if profile.get("schema") in {"vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
            observed_function["traceAsyncResumeObservations"] = count(
                function.get("traceAsyncResumeObservations"))
        if promotion_events is not None:
            observed_function["promotionEvents"] = promotion_events
        observed_functions.append(observed_function)
    if profile.get("schema") in {"vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        unattributed = promotion_event_counts(profile.get("unattributedPromotionEvents"))
        require(unattributed is not None and request_tier_events.get("processPromotionEvents") is not None,
                "missing function promotion-event reconciliation totals")
        function_totals = {key: sum(row["promotionEvents"][key] for row in observed_functions)
                           for key in unattributed}
        require({key: function_totals[key] + unattributed[key] for key in unattributed} ==
                request_tier_events["processPromotionEvents"],
                "function and unattributed promotion events differ from process totals")
        request_tier_events["functionPromotionEventsReconciliation"] = "passed"
    execution = profile.get("execution")
    require(isinstance(execution, dict), "missing execution counters")
    if profile.get("schema") in {"vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        process_observations = count(execution.get("traceAsyncResumeObservations"))
        unattributed_observations = count(
            execution.get("unattributedTraceAsyncResumeObservations"))
        function_observations = sum(
            row["traceAsyncResumeObservations"] for row in observed_functions)
        require(function_observations + unattributed_observations == process_observations,
                "function and unattributed async-resume observations differ from process total")
        request_tier_events["traceAsyncResumeObservationsReconciliation"] = "passed"
        if profile.get("schema") in {"vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
            raw_owner_observations = execution.get("traceAsyncResumeObservationsByTierOwner")
            owner_drops = count(execution.get("traceAsyncResumeOwnerAttributionDrops"))
            require(isinstance(raw_owner_observations, list) and owner_drops == 0,
                    "missing or incomplete async-resume tier-owner attribution")
            owner_observations: list[dict[str, int]] = []
            owner_function_totals: dict[int, int] = {}
            owner_pairs: set[tuple[int, int]] = set()
            owner_process_total = 0
            for row in raw_owner_observations:
                require(isinstance(row, dict), "malformed async-resume tier-owner row")
                owner = count(row.get("ownerId"))
                function = count(row.get("function"))
                amount = count(row.get("observations"))
                require(function < len(identities) and amount > 0 and
                        (owner, function) not in owner_pairs,
                        "invalid or duplicate async-resume tier-owner attribution")
                owner_pairs.add((owner, function))
                owner_function_totals[function] = owner_function_totals.get(function, 0) + amount
                owner_process_total += amount
                owner_observations.append({"ownerId": owner, "function": function,
                                           "observations": amount})
            expected_owner_function_totals = {
                row["id"]: row["traceAsyncResumeObservations"]
                for row in observed_functions if row["traceAsyncResumeObservations"]
            }
            require(owner_process_total == process_observations and
                    owner_function_totals == expected_owner_function_totals,
                    "tier-owner async-resume observations differ from function/process totals")
            request_tier_events["traceAsyncResumeOwnerObservations"] = owner_observations
            request_tier_events["traceAsyncResumeObservations"] = process_observations
            request_tier_events["traceAsyncResumeOwnerAttributionDrops"] = owner_drops
            request_tier_events["traceAsyncResumeOwnerAttributionReconciliation"] = "passed"
    require(type(profile.get("entryFunction")) is int and profile["entryFunction"] in identities,
            "profile lacks its admitted entry identity")
    if profile.get("schema") in {"vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        trace_over_optimized_total = count(execution.get("traceOverOptimizedDispatchSelections"))
        require(trace_over_optimized_function_total <= trace_over_optimized_total,
                "function trace/optimized overlap exceeds process total")
    else:
        trace_over_optimized_total = None
    if profile.get("schema") in {"vj-component-cost/v16", "vj-component-cost/v17", "vj-component-cost/v18", "vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        for field in ("nativeCallFrameTraversalCpuNs", "nativeCallFrameStoragePushCpuNs",
                      "nativeCallFrameRecordCpuNs"):
            count_value = execution.get(field)
            require(type(count_value) is int and 0 <= count_value <= (1 << 64) - 1,
                "malformed frame setup counter: " + field)
    if profile.get("schema") in {"vj-component-cost/v17", "vj-component-cost/v18", "vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        count_value = execution.get("nativeParameterPreflightCpuNs")
        require(type(count_value) is int and 0 <= count_value <= (1 << 64) - 1,
                "malformed preflight counter")
    if profile.get("schema") in {"vj-component-cost/v18", "vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        require(profile.get("functionExclusiveTimingMode") in
                {"phase-scope-flat", "disabled-by-sampling"},
                "malformed function exclusive timing mode")
        exclusive_total = 0
        for function in functions:
            value = function.get("attributedExclusiveCpuNs")
            if profile["functionExclusiveTimingMode"] == "disabled-by-sampling":
                require(value is None, "sampled profile published exact exclusive CPU")
            else:
                exclusive_total += count(value)
        if profile["functionExclusiveTimingMode"] == "phase-scope-flat":
            phases = profile.get("phases")
            require(isinstance(phases, dict), "profile lacks phase counters")
            phase_total = 0
            for phase in phases.values():
                require(isinstance(phase, dict), "malformed phase counter")
                phase_cpu = phase.get("cpuNs")
                if phase_cpu is not None:
                    phase_total += count(phase_cpu)
            require(exclusive_total <= phase_total,
                    "function exclusive CPU exceeds measured phase CPU")
        native_children = profile.get("nativeCallChildByFunction")
        require(isinstance(native_children, dict),
                "profile lacks native child timing owners")
        for child in native_children.values():
            require(isinstance(child, dict), "malformed native child timing owner")
            child_cpu = child.get("cpuNs")
            if profile["functionExclusiveTimingMode"] == "disabled-by-sampling":
                require(child_cpu is None,
                        "sampled profile published exact native child CPU")
            else:
                count(child_cpu)
    if profile.get("schema") in {"vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        for field in ("nativeCallStoragePushAttempts", "nativeCallStoragePushReuses",
                      "nativeCallStoragePushSegmentGrowths", "nativeCallStoragePushRecordGrowths",
                      "nativeCallStoragePushOverflows", "nativeCallStoragePushRejections"):
            value = execution.get(field)
            require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                    "malformed v19 storage-push counter: " + field)
    if profile.get("schema") in {"vj-component-cost/v20", "vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        for field in ("nativeParameterOwnerSetupCpuNs", "nativeParameterInitializedCheckCpuNs",
                      "nativeParameterStagingCpuNs", "nativeParameterPublicationCpuNs"):
            value = execution.get(field)
            require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                    "malformed v20 parameter-transfer counter: " + field)
    if profile.get("schema") in {"vj-component-cost/v21", "vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        value = execution.get("nativeParameterBorrowedLeafMapValues")
        require(type(value) is int and 0 <= value <= (1 << 64) - 1,
                "malformed v21 borrowed leaf-map counter")
    if profile.get("schema") in {"vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        attempts = execution.get("nativeOpcodeAttempts")
        by_function = execution.get("nativeOpcodeAttemptsByFunction")
        require(type(attempts) is int and 0 <= attempts <= (1 << 64) - 1,
                "malformed v22 native opcode-attempt total")
        require(isinstance(by_function, dict), "missing v22 native opcode-attempt attribution")
        normalized = 0
        for key, value in by_function.items():
            require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    str(int(key)) == key and int(key) < len(functions),
                    "invalid v22 native opcode-attempt function key")
            normalized += count(value)
        require(normalized == attempts, "inconsistent v22 native opcode-attempt attribution")
    native_opcode_attempts_by_tier: dict[str, int] | None = None
    if profile.get("schema") in {"vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        by_tier = execution.get("nativeOpcodeAttemptsByTier")
        require(isinstance(by_tier, dict) and set(by_tier) == {"baseline", "jit", "optimized", "trace"},
                "missing or malformed v23 native opcode-attempt tiers")
        native_opcode_attempts_by_tier = {name: count(by_tier[name]) for name in
                                          ("baseline", "jit", "optimized", "trace")}
        require(sum(native_opcode_attempts_by_tier.values()) == count(execution["nativeOpcodeAttempts"]),
                "inconsistent v23 native opcode-attempt tier total")

    native_opcode_completions_by_tier: dict[str, int] | None = None
    native_opcode_completions: int | None = None
    if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        by_tier = execution.get("nativeOpcodeCompletionsByTier")
        require(isinstance(by_tier, dict) and set(by_tier) == {"baseline", "jit", "optimized", "trace"},
                "missing or malformed v24 native opcode-completion tiers")
        native_opcode_completions_by_tier = {name: count(by_tier[name]) for name in
                                             ("baseline", "jit", "optimized", "trace")}
        completion_total = count(execution.get("nativeOpcodeCompletions"))
        native_opcode_completions = completion_total
        require(sum(native_opcode_completions_by_tier.values()) == completion_total,
                "inconsistent v24 native opcode-completion tier total")
        require(all(done <= native_opcode_attempts_by_tier[name]
                    for name, done in native_opcode_completions_by_tier.items()),
                "native opcode completions exceed attempts")
        for index, name in enumerate(("baseline", "jit", "optimized")):
            attributed = sum(function["rootedTierCompletedInstructions"][index] +
                             function["borrowedTierCompletedInstructions"][index]
                             for function in observed_functions)
            require(attributed == native_opcode_completions_by_tier[name],
                    "inconsistent v24 rooted/borrowed completion attribution: " + name)
            if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
                opcode_attributed = sum(function["rootedTierOpcodeAttempts"][index] +
                                        function["borrowedTierOpcodeAttempts"][index]
                                        for function in observed_functions)
                require(opcode_attributed == native_opcode_attempts_by_tier[name],
                        "inconsistent v25 rooted/borrowed opcode-attempt attribution: " + name)

    def counter_map(name: str, total: str) -> dict[str, int]:
        values = execution.get(name)
        require(isinstance(values, dict), "missing per-function execution map: " + name)
        for key, value in values.items():
            require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    str(int(key)) == key and int(key) in identities, "foreign physical function counter")
            count(value)
        require(sum(values.values()) == count(execution.get(total)), "inconsistent execution total: " + total)
        return values

    checked_functions_field, checked_total_field, checked_opcodes_field, checked_unit = (
        checked_dispatch_profile_fields(profile.get("schema")))
    if profile.get("schema") in {"vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        require(execution.get("checkedDispatchUnit") == checked_unit,
                "checked dispatch unit does not match v34+ schema")
    checked = counter_map(checked_functions_field, checked_total_field)
    if profile.get("schema") in {"vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        require(execution.get("checkedLoopUnit") ==
                "checked-loop-budget-quantum-including-terminators",
                "checked loop unit does not match v35+ schema")
        counter_map("checkedLoopStepsByFunction", "checkedLoopSteps")
    if profile.get("schema") == "vj-component-cost/v5":
        require("checkedAttemptsByFunction" not in execution and "checkedAttempts" not in execution,
                "v5 profile unexpectedly publishes checked attempt attribution")
        checked_attempt_total = None
        checked_opcodes = None
    else:
        checked_attempts = execution.get("checkedAttemptsByFunction")
        require(isinstance(checked_attempts, dict), "missing checked attempt attribution")
        for key, value in checked_attempts.items():
            require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    str(int(key)) == key and int(key) in identities, "foreign checked attempt counter")
            count(value)
        checked_attempt_total = count(execution.get("checkedAttempts"))
        require(sum(checked_attempts.values()) == checked_attempt_total,
                "inconsistent checked attempt total")
        checked_opcodes = execution.get(checked_opcodes_field)
        require(isinstance(checked_opcodes, dict), "missing checked opcode attribution")
        for opcode, value in checked_opcodes.items():
            require(isinstance(opcode, str) and opcode.isascii() and opcode.isdecimal() and
                    0 <= int(opcode) < 256, "invalid checked opcode attribution key")
            count(value)
    checked_total = count(execution.get(checked_total_field))
    if checked_opcodes is not None:
        require(sum(checked_opcodes.values()) == checked_total,
                "inconsistent checked opcode attribution total")
    checked_host_calls = checked_host_call_dispatches(profile, checked_opcodes or {})
    checked_opcode_owners: list[dict[str, int]] | None = None
    checked_fallback_owners: list[dict[str, int]] | None = None
    if profile.get("schema") in {"vj-component-cost/v40", "vj-component-cost/v41"}:
        checked_opcode_owners, checked_fallback_owners = checked_owner_attribution(
            execution, checked, checked_opcodes or {}, identities)
    native = counter_map("nativeInstructionsByFunction", "nativeInstructions")
    runs = counter_map("nativeRunsByFunction", "nativeRuns")
    if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        completion_by_function = counter_map("nativeOpcodeCompletionsByFunction", "nativeOpcodeCompletions")
        require(sum(completion_by_function.values()) == count(execution["nativeOpcodeCompletions"]),
                "inconsistent v24 native opcode-completion function total")
    if profile.get("schema") in {"vj-component-cost/v22", "vj-component-cost/v23", "vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        native_opcode_attempts: int | None = count(execution["nativeOpcodeAttempts"])
        native_opcode_attempts_by_function: dict[str, int] | None = counter_map(
            "nativeOpcodeAttemptsByFunction", "nativeOpcodeAttempts")
    else:
        # Older schemas only expose consumed native budget, not native opcode
        # entries in the checked-dispatch unit.
        native_opcode_attempts = None
        native_opcode_attempts_by_function = None
    # These counters describe terminal outcomes at the direct/indirect native
    # boundary.  Keep them separate from trace work: a handoff is not proof of
    # A native handoff is not itself deoptimization.  New producers expose
    # the explicit counter recorded at the native-to-checked boundary;
    # retain unknown only for older profiles that predate that field.
    direct_calls = count(execution.get("nativeDirectCalls", 0))
    direct_completions = count(execution.get("nativeDirectCompletions", 0))
    direct_fallbacks = count(execution.get("nativeDirectFallbacks", 0))
    indirect_fallbacks = count(execution.get("nativeIndirectFallbacks", 0))
    checked_native_call_fallbacks = (count(execution.get("checkedNativeCallFallbacks"))
        if profile.get("schema") in {"vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None)
    native_handoffs = count(execution.get("nativeHandoffs", 0))
    require(direct_completions + direct_fallbacks <= direct_calls,
            "direct terminal outcomes exceed direct calls")

    def counter_mapping(name: str) -> dict[str, int]:
        values = execution.get(name, {})
        require(isinstance(values, dict), "malformed execution reason map: " + name)
        normalized: dict[str, int] = {}
        for key, value in values.items():
            require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    str(int(key)) == key,
                    "invalid execution reason key: " + name)
            normalized[key] = count(value)
        return normalized

    checked_native_call_fallback_reasons = (
        counter_mapping("checkedNativeCallFallbackReasons")
        if profile.get("schema") in {"vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None)
    if checked_native_call_fallback_reasons is not None:
        require(all(int(reason) < 6 for reason in checked_native_call_fallback_reasons) and
                sum(checked_native_call_fallback_reasons.values()) == checked_native_call_fallbacks,
                "checked native call fallback reasons differ from fallback count")

    handoff_reasons = counter_mapping("nativeHandoffReasons")
    trace_exit_reasons = counter_mapping("nativeTraceExitReasons")
    if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        require(sum(trace_exit_reasons.values()) == count(execution.get("nativeTraceExits")),
                "inconsistent v25+ trace-exit reason total")
    direct_eligibility_rejects = counter_mapping("nativeDirectEligibilityRejects")
    machine_rejects = counter_mapping("nativeMachineRejects")
    linear_rejects = counter_mapping("nativeLinearRejects")
    accounting = {
        "directCalls": direct_calls,
        "directCompletions": direct_completions,
        "directFallbacks": direct_fallbacks,
        "indirectFallbacks": indirect_fallbacks,
        "checkedNativeCallFallbacks": checked_native_call_fallbacks,
        "checkedDispatchOpcodesByFunction": checked_opcode_owners,
        "checkedNativeCallFallbacksByFunction": checked_fallback_owners,
        "checkedNativeCallFallbackReasons": checked_native_call_fallback_reasons,
        "fallbacks": direct_fallbacks + indirect_fallbacks,
        "fallbacksScope": "native direct and indirect helper handoffs; checked caller fallback is separate",
        "nativeHandoffs": native_handoffs,
        # Preserve the owning runtime's reason attribution in the compact
        # observation.  Totals alone cannot identify a promotion/admission
        # bottleneck and caused repeated root-cause rediscovery.
        "nativeHandoffReasons": handoff_reasons,
        "traceExitReasons": trace_exit_reasons,
        "nativeOpcodeAttempts": native_opcode_attempts,
        "nativeOpcodeAttemptsByFunction": native_opcode_attempts_by_function,
        "nativeOpcodeAttemptsByTier": native_opcode_attempts_by_tier,
        "nativeOpcodeCompletions": native_opcode_completions,
        "nativeOpcodeCompletionsByTier": native_opcode_completions_by_tier,
        "nativeDirectEligibilityRejects": direct_eligibility_rejects,
        "nativeMachineRejects": machine_rejects,
        "nativeLinearRejects": linear_rejects,
        # The current runtime records handoffs but does not classify every
        "deoptimization": (execution.get("deoptimization")
                            if isinstance(execution.get("deoptimization"), int)
                            and execution.get("deoptimization") >= 0 else "unknown"),
    }
    rooted_attempts = execution.get("rootedNativeEntryAttempts")
    require(isinstance(rooted_attempts, dict), "missing rooted catalog attempt totals")
    catalog_names = ["baseline", "jit", "optimized"]
    tiers: dict[str, JSON] = {}
    # Catalog entry attempts and consumed budget belong to the rooted owner.
    # Opcode attempts/completions are process totals and include borrowed
    # inline executions; keep their units and ownership scope explicit.
    for index, name in enumerate(catalog_names):
        attempts = sum(function["rootedTierAttempts"][index] for function in observed_functions)
        require(attempts == count(rooted_attempts.get(name)), "inconsistent rooted catalog attempt total")
        instructions = sum(function["rootedTierInstructions"][index] for function in observed_functions)
        completed = (native_opcode_completions_by_tier[name]
                     if native_opcode_completions_by_tier is not None else None)
        opcode_attempts = (native_opcode_attempts_by_tier[name]
                           if native_opcode_attempts_by_tier is not None else None)
        tiers[name] = {"attempts": attempts, "attemptUnit": "rooted-native-entry",
                       "instructions": instructions,
                       "instructionUnit": "rooted-consumed-budget-steps",
                       "opcodeAttempts": opcode_attempts,
                       "completedInstructions": completed,
                       "completionUnit": "successful-native-opcode-commits",
                       "rootedCompletedInstructions": sum(
                           function["rootedTierCompletedInstructions"][index]
                           for function in observed_functions)
                           if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None,
                       "rootedOpcodeAttempts": sum(function["rootedTierOpcodeAttempts"][index]
                                                   for function in observed_functions)
                           if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None,
                       "borrowedOpcodeAttempts": sum(function["borrowedTierOpcodeAttempts"][index]
                                                      for function in observed_functions)
                           if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None,
                       "borrowedCompletedInstructions": sum(
                           function["borrowedTierCompletedInstructions"][index]
                           for function in observed_functions)
                           if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None,
                       "status": "observed" if instructions or completed else "not-observed"}
    tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
        name: {"attempts": sum(function["borrowedTierAttempts"][index] for function in observed_functions),
               "instructions": sum(function["borrowedTierInstructions"][index] for function in observed_functions),
               "attemptUnit": "borrowed-native-entry",
               "instructionUnit": "borrowed-overlapping-budget-steps",
               "opcodeAttempts": (sum(function["borrowedTierOpcodeAttempts"][index]
                                              for function in observed_functions)
                                 if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None),
               "rootedOpcodeAttempts": 0,
               "borrowedOpcodeAttempts": (sum(function["borrowedTierOpcodeAttempts"][index]
                                               for function in observed_functions)
                                          if profile.get("schema") in {"vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None),
               "completedInstructions": (sum(function["borrowedTierCompletedInstructions"][index]
                                              for function in observed_functions)
                                         if profile.get("schema") in {"vj-component-cost/v24", "vj-component-cost/v25", "vj-component-cost/v26", "vj-component-cost/v27", "vj-component-cost/v28", "vj-component-cost/v29", "vj-component-cost/v30", "vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"} else None),
               "completionUnit": "successful-borrowed-native-opcode-commits"}
        for index, name in enumerate(catalog_names)}}
    trace = sum(function["nativeTraceInstructions"] for function in observed_functions)
    function_trace_attempts = [function["nativeTraceAttempts"] for function in observed_functions]
    trace_attempts = (sum(function_trace_attempts)
                      if all(value is not None for value in function_trace_attempts) else None)
    function_trace_exits = [function["nativeTraceExits"] for function in observed_functions]
    trace_exits = (sum(function_trace_exits)
                   if all(value is not None for value in function_trace_exits) else None)
    aggregate_trace_attempts = execution.get("nativeTraceAttempts")
    if aggregate_trace_attempts is not None:
        process_trace_attempts = count(aggregate_trace_attempts)
        require(trace_attempts <= process_trace_attempts,
                "function trace attempts exceed process total")
        # Process totals are authoritative. A trace can cross a deoptimization
        # boundary before its function identity is available, so per-function
        # rows are attribution and may be lower than the aggregate.
        trace_attempts = process_trace_attempts
    # Trace entries are a separate native tier. The runtime intentionally does
    # not also count them as baseline/JIT/optimized entries, so they cannot be
    # bounded by the non-trace rooted and borrowed catalogs.
    aggregate_trace_exits = execution.get("nativeTraceExits")
    if aggregate_trace_exits is not None:
        process_trace_exits = count(aggregate_trace_exits)
        if trace_exits is not None:
            require(trace_exits <= process_trace_exits,
                    "function trace exits exceed process total")
        trace_exits = process_trace_exits
    orphan_exits = count(execution.get("nativeTraceOrphanExits", 0))
    orphan_completions = count(execution.get("nativeTraceOrphanCompletions", 0))
    require(orphan_exits == 0 and orphan_completions == 0,
            "trace producer emitted orphan exit/completion without an attempt")
    process_trace_instructions = count(execution.get("nativeTraceCompletedInstructions"))
    require(trace <= process_trace_instructions,
            "function trace instructions exceed process total")
    trace = process_trace_instructions
    require(trace <= sum(native.values()),
            "process trace instructions exceed actual native work")
    require(not trace or trace_attempts is None or trace_attempts > 0,
            "trace work lacks an acquired entry")
    if trace_exits is not None:
        require(trace_exits <= trace_attempts, "trace exits exceed trace attempts")
    tiers["trace"] = {"attempts": trace_attempts,
                       "attemptUnit": ("trace-entry" if trace_attempts is not None else
                                       "not-reported-by-profile-schema"),
                       "exits": trace_exits,
                       "instructions": trace, "instructionUnit": "completed-trace-opcodes",
                       "opcodeAttempts": (native_opcode_attempts_by_tier["trace"]
                                          if native_opcode_attempts_by_tier is not None else None),
                       "completedInstructions": trace,
                       "completionUnit": "successful-trace-opcode-commits",
                       "status": "observed" if trace else "not-observed"}
    tiers["typedSlot"] = {"attempts": checked_attempt_total,
                           "attemptUnit": ("checked-advance-slice-with-dispatch"
                                           if checked_attempt_total is not None else
                                           "not-reported-by-profile-schema"),
                           "instructions": checked_total,
                           "instructionUnit": checked_unit,
                           "opcodeAttempts": None,
                           "completedInstructions": None,
                           "completionUnit": None,
                           "opcodeInstructions": checked_opcodes,
                           "checkedHostCallsByModuleAndOrdinal": checked_host_calls,
                          "status": "observed" if checked_total else "not-observed"}
    tiers["accounting"] = accounting
    require(checked_total + execution["nativeInstructions"] > 0, "profile contains no actual work")
    if request_tier_events is not None and native_opcode_attempts_by_tier is not None and native_opcode_completions_by_tier is not None:
        evicted = request_tier_events.get("evicted")
        require(request_tier_events["incomplete"] is False and
                (evicted is not None or request_tier_events["droppedEntries"] == 0),
                "request tier-event retention is incomplete")
        require(request_tier_events.get("evictedAggregateIncomplete", False) is False,
                "evicted request tier-event aggregate is incomplete")
        entries = request_tier_events["entries"]
        if evicted is not None:
            entries = [*entries, dict(evicted, traceExitReasonsKnown=True)]
        unattributed = request_tier_events.get("unattributed", {})
        require(isinstance(unattributed, dict), "unattributed tier events are malformed")

        def unattributed_vector(field: str, width: int) -> list[int]:
            values = unattributed.get(field, [0] * width)
            require(isinstance(values, list) and len(values) == width and
                    all(type(value) is int and value >= 0 for value in values),
                    "invalid unattributed tier-event vector: " + field)
            return values

        def unattributed_count(field: str) -> int:
            value = unattributed.get(field, 0)
            require(type(value) is int and value >= 0,
                    "invalid unattributed tier-event count: " + field)
            return value

        def event_sum(field: str) -> int:
            return sum(row[field] for row in entries)

        def vector_sum(field: str, width: int) -> list[int]:
            return [sum(row[field][index] for row in entries) for index in range(width)]

        rooted_attempts_by_tier = [a + b for a, b in zip(vector_sum("tierEntries", 3), unattributed_vector("tierEntries", 3))]
        borrowed_attempts_by_tier = [a + b for a, b in zip(vector_sum("borrowedTierEntries", 3), unattributed_vector("borrowedTierEntries", 3))]
        rooted_instructions_by_tier = [a + b for a, b in zip(vector_sum("tierInstructions", 3), unattributed_vector("tierInstructions", 3))]
        borrowed_instructions_by_tier = [a + b for a, b in zip(vector_sum("borrowedTierInstructions", 3), unattributed_vector("borrowedTierInstructions", 3))]
        opcode_attempts_by_tier = [a + b for a, b in zip(vector_sum("opcodeAttempts", 4), unattributed_vector("opcodeAttempts", 4))]
        opcode_completions_by_tier = [a + b for a, b in zip(vector_sum("opcodeCompletions", 4), unattributed_vector("opcodeCompletions", 4))]
        require(rooted_attempts_by_tier == [sum(row["rootedTierAttempts"][index] for row in observed_functions)
                                            for index in range(3)],
                "request tier-entry attribution differs from function totals")
        require(borrowed_attempts_by_tier == [sum(row["borrowedTierAttempts"][index] for row in observed_functions)
                                              for index in range(3)],
                "request borrowed tier-entry attribution differs from function totals")
        require(rooted_instructions_by_tier == [sum(row["rootedTierInstructions"][index] for row in observed_functions)
                                                for index in range(3)],
                "request rooted instructions differ from function totals")
        require(borrowed_instructions_by_tier == [sum(row["borrowedTierInstructions"][index] for row in observed_functions)
                                                  for index in range(3)],
                "request borrowed instructions differ from function totals")
        require(opcode_attempts_by_tier == [native_opcode_attempts_by_tier[name]
                                            for name in ("baseline", "jit", "optimized", "trace")],
                "request opcode attempts differ from process totals")
        require(opcode_completions_by_tier == [native_opcode_completions_by_tier[name]
                                               for name in ("baseline", "jit", "optimized", "trace")],
                "request opcode completions differ from process totals")
        require(event_sum("traceAttempts") + unattributed_count("traceAttempts") == count(execution.get("nativeTraceAttempts")) and
                event_sum("traceExits") + unattributed_count("traceExits") == count(execution.get("nativeTraceExits")) and
                event_sum("traceCompletedInstructions") + unattributed_count("traceCompletedInstructions") == count(execution.get("nativeTraceCompletedInstructions")),
                "request trace lifecycle differs from process totals")
        require(event_sum("nativeHandoffs") + unattributed_count("nativeHandoffs") == native_handoffs and
                event_sum("deoptimizations") + unattributed_count("deoptimizations") == accounting["deoptimization"] and
                event_sum("directFallbacks") + unattributed_count("directFallbacks") == direct_fallbacks and
                event_sum("indirectFallbacks") + unattributed_count("indirectFallbacks") == indirect_fallbacks,
                "request fallback/deoptimization events differ from process totals")
        if checked_native_call_fallbacks is not None:
            require(event_sum("checkedNativeCallFallbacks") + unattributed_count("checkedNativeCallFallbacks") == checked_native_call_fallbacks,
                    "checked native call fallback events differ from process totals")
        if checked_native_call_fallback_reasons is not None:
            attributed_reasons: dict[str, int] = {}
            for row in entries:
                for reason, value in (row.get("checkedNativeCallFallbackReasons") or {}).items():
                    attributed_reasons[reason] = attributed_reasons.get(reason, 0) + value
            for reason, value in (unattributed.get("checkedNativeCallFallbackReasons") or {}).items():
                attributed_reasons[reason] = attributed_reasons.get(reason, 0) + value
            require(attributed_reasons == checked_native_call_fallback_reasons,
                    "request checked fallback reasons differ from process totals")
        request_tier_events["processReconciliation"] = "passed"
        if (unattributed.get("traceExitReasonsKnown") and
                all(row["traceExitReasonsKnown"] for row in entries)):
            unattributed_reasons = unattributed["traceExitReasons"]
            require(sum(unattributed_reasons.values()) == unattributed_count("traceExits"),
                    "unattributed trace exit reasons differ from unattributed exits")
            request_reasons: dict[str, int] = {}
            for row in entries:
                for reason, amount in row["traceExitReasons"].items():
                    request_reasons[reason] = request_reasons.get(reason, 0) + amount
            combined_reasons = {reason: request_reasons.get(reason, 0) + unattributed_reasons.get(reason, 0)
                                for reason in set(request_reasons) | set(unattributed_reasons)}
            require(combined_reasons == trace_exit_reasons,
                    "request and unattributed trace exit reasons differ from process totals")
            request_tier_events["traceExitReasonsReconciliation"] = "passed"
        else:
            request_tier_events["traceExitReasonsReconciliation"] = "unknown"
        request_tier_events["unresolvedEvents"] = (
            [] if request_tier_events.get("promotionEventsReconciliation") == "passed"
            else ["promotionEvents"])
    if profile.get("schema") in {"vj-component-cost/v31", "vj-component-cost/v32", "vj-component-cost/v33", "vj-component-cost/v34", "vj-component-cost/v35", "vj-component-cost/v36", "vj-component-cost/v37", "vj-component-cost/v38", "vj-component-cost/v39", "vj-component-cost/v41", "vj-component-cost/v42", "vj-component-cost/v43", "vj-component-cost/v44", "vj-component-cost/v45", "vj-component-cost/v46", "vj-component-cost/v47", "vj-component-cost/v48", "vj-component-cost/v49", "vj-component-cost/v50", "vj-component-cost/v40"}:
        raw_jit = profile.get("asyncJitCompilationAttribution")
        require(isinstance(raw_jit, dict) and raw_jit.get("schema") in {
                    "vj.async-jit-request-events/v1", "vj.async-jit-request-events/v2"},
                "missing async JIT request attribution")
        jit_requires_retained_identity = raw_jit["schema"] == "vj.async-jit-request-events/v1"
        jit_incomplete = raw_jit.get("incomplete")
        require(type(jit_incomplete) is bool, "malformed async JIT attribution completeness")
        jit_capacity = count(raw_jit.get("capacity"))
        jit_dropped = count(raw_jit.get("droppedEntries"))
        jit_pending = count(raw_jit.get("pendingEntries"))
        raw_jit_entries = raw_jit.get("entries")
        require(0 < jit_capacity <= 65536 and isinstance(raw_jit_entries, list) and
                len(raw_jit_entries) <= jit_capacity,
                "malformed async JIT attribution entries")
        require(isinstance(raw_tier_events, dict),
                "async JIT attribution requires request tier-event identities")
        tier_identities = {
            (count(item.get("request")), count(item.get("owner")),
             count(item.get("slot")), count(item.get("generation")))
            for item in raw_tier_events.get("entries", []) if isinstance(item, dict)
        }
        jit_entries: list[dict[str, JSON]] = []
        jit_seen: set[tuple[int, int, int, int, int]] = set()
        jit_pending_actual = 0
        jit_has_loss = bool(jit_dropped)
        for item in raw_jit_entries:
            require(isinstance(item, dict), "malformed async JIT event")
            request = item.get("request")
            if request is None:
                identity = None
                owner = count(item.get("owner"))
                slot = count(item.get("slot"))
                generation = count(item.get("generation"))
                require(owner == 0 and slot == 0 and generation == 0,
                        "unattributed JIT event has a request identity")
            else:
                request = count(request)
                owner = count(item.get("owner"))
                slot = count(item.get("slot"))
                generation = count(item.get("generation"))
                require(request > 0 and owner > 0 and generation > 0,
                        "invalid async JIT request identity")
                identity = (request, owner, slot, generation)
                if jit_requires_retained_identity and identity not in tier_identities:
                    jit_has_loss = True
            function = count(item.get("function"))
            key = (request or 0, owner, slot, generation, function)
            require(key not in jit_seen, "duplicate async JIT request event")
            jit_seen.add(key)
            attempts = count(item.get("attempts"))
            failures = count(item.get("failures"))
            state = item.get("state")
            require(state in {"pending", "running", "retryable-failure", "settled-failure",
                              "published", "retired", "superseded"},
                    "unknown async JIT event state")
            overflow = item.get("overflow")
            require(type(overflow) is bool, "malformed async JIT counter-overflow state")
            categories = item.get("failureCategories")
            require(isinstance(categories, dict), "missing async JIT failure categories")
            valid_categories = {"allocation", "baseline-unavailable", "no-profitable-version",
                                "encoder-rejected", "identity-rejected", "retired-owner",
                                "unknown", "submission"}
            require(set(categories) <= valid_categories,
                    "unknown async JIT failure category")
            checked_categories = {name: count(value) for name, value in categories.items()}
            require(sum(checked_categories.values()) == failures,
                    "async JIT failure categories do not sum to failures")
            require(not (state in {"retryable-failure", "settled-failure"} and not failures),
                    "failed async JIT state has no failed attempt")
            require(not (state == "published" and not attempts),
                    "published async JIT event has no compile attempt")
            if state in {"pending", "running"}:
                jit_pending_actual += 1
            if overflow:
                jit_has_loss = True
            jit_entries.append({"request": request, "owner": owner, "slot": slot,
                                "generation": generation, "function": function,
                                "attempts": attempts, "failures": failures,
                                "state": state, "overflow": overflow,
                                "failureCategories": checked_categories})
        require(jit_pending == jit_pending_actual,
                "async JIT pending-entry count differs from event states")
        require(not jit_has_loss or jit_incomplete,
                "async JIT attribution loss is not marked incomplete")
        if not jit_incomplete:
            require(jit_dropped == 0 and not jit_has_loss,
                    "complete async JIT attribution contains dropped or unresolved identities")
        request_jit_events = {"incomplete": jit_incomplete, "capacity": jit_capacity,
                              "droppedEntries": jit_dropped, "pendingEntries": jit_pending,
                              "entries": jit_entries}
    for function in observed_functions:
        identity = str(function["id"])
        function["checkedExecutionCounter"] = checked.get(identity, 0)
        function["checkedExecutionCounterUnit"] = checked_unit
        function.update(nativeInstructions=native.get(identity, 0), nativeRuns=runs.get(identity, 0))
        function["nativeOpcodeAttempts"] = (
            native_opcode_attempts_by_function.get(identity, 0)
            if native_opcode_attempts_by_function is not None else None)
        require(not function["nativeTraceInstructions"] or function["nativeTraceAttempts"] is None or
                function["nativeTraceAttempts"] > 0,
                "trace instructions lack an acquired entry for the same function")
        # Function trace attempts are independently attributed entries, not a
        # subset of baseline/JIT/optimized attempts. Counting them in both
        # streams would double-count tier dispatches and distort coverage.
        if function["nativeTraceExits"] is not None:
            require(function["nativeTraceExits"] <= function["nativeTraceAttempts"],
                    "trace exits exceed attempts for the same function")
        require(sum(function["rootedTierInstructions"]) <= function["nativeInstructions"],
                "rooted catalog instructions exceed function native work")
    return {"schema": "vj.service-tier-observation/v2",
            "profileSchema": profile.get("schema"),
            "processId": process_id, "entryFunction": profile["entryFunction"],
            "performance": "unknown", "performanceScoresExcluded": True,
            "tiers": tiers, "functions": observed_functions,
            "candidateGeneration": candidate_generation,
            "traceOverOptimizedDispatchSelections": trace_over_optimized_total,
            "requestParameterTransfer": request_transfer,
            "schedulerReadyQueueAttribution": scheduler_ready_queue_events,
            "requestTierEventAttribution": request_tier_events,
            "asyncJitCompilationAttribution": request_jit_events}


@dataclass
class Response:
    label: str
    status: int
    headers: list[tuple[str, str]]
    body: bytes
    validated: bool = False


def validate_response(response: Response, status: int, oracle: Predicate, *,
                      required_headers: dict[str, str] | None = None,
                      side_effect: Callable[[], bool] = lambda: True,
                      media_type: str = "application/json") -> JSON:
    require(not response.validated, response.label + ": response already counted")
    require(response.status == status, f"{response.label}: expected status {status}, got {response.status}")
    headers: dict[str, list[str]] = {}
    for name, value in response.headers:
        headers.setdefault(name.lower(), []).append(value)
    types = headers.get("content-type", [])
    require(len(types) == 1, response.label + ": missing or duplicate content-type")
    parts = [part.strip().lower() for part in types[0].split(";")]
    require(parts[0] == media_type, response.label + ": wrong response media type")
    for part in parts[1:]:
        if part.startswith("charset="):
            require(part.split("=", 1)[1].strip('"') == "utf-8", response.label + ": non-UTF-8 charset")
    for name, value in (required_headers or {}).items():
        require(headers.get(name.lower()) == [value], response.label + ": required header differs: " + name)
    if "content-length" in headers:
        require(headers["content-length"] == [str(len(response.body))], response.label + ": body length differs")
    payload = strict_json(response.body) if media_type == "application/json" else response.body.decode("utf-8")
    require(oracle(payload) is True, response.label + ": body contract failed")
    require(side_effect() is True, response.label + ": persisted effect contract failed")
    response.validated = True
    return payload


def redact_environment_for_evidence(environment: dict[str, str]) -> tuple[dict[str, str], list[str]]:
    """Keep credentials available to the child while excluding them from evidence."""
    sensitive_markers = ("SECRET", "PRIVATE", "TOKEN", "PASSWORD", "PASSWD",
                         "_PASS", "CREDENTIAL", "AUTH", "COOKIE", "SESSION",
                         "_KEY", "APIKEY", "_URL", "_URI", "_DSN")
    redacted_keys = sorted(
        key for key in environment
        if any(marker in key.upper() for marker in sensitive_markers))
    safe_environment = {
        key: "<redacted>" if key in redacted_keys else value
        for key, value in environment.items()
    }
    return safe_environment, redacted_keys


class Process:
    def __init__(self, directory: Path, command: list[str], environment: dict[str, str], *,
                 diagnostic_tiers: bool = False, coordinated_tiers: bool = False,
                 baseline_tier_only: bool = False, mid_tier_only: bool = False,
                 gc_stress: bool | None = None,
                 function_timing: bool = False,
                 env_file: Path | None = None,
                 startup_trace: bool = True):
        directory.mkdir(parents=True)
        if len(command) > 1 and command[1] in {"run", "build"}:
            command = [*command[:2], *( ["--env-file", str(env_file)] if env_file else ["--no-env"] ), *command[2:]]
        self.directory, self.command, self.environment = directory, command, environment
        self.forced = False
        self.closed = False
        self.process = None
        self.isolation_root: Path | None = None
        with ExitStack() as initialization:
            self.stdout = initialization.enter_context((directory / "stdout").open("wb"))
            self.stderr = initialization.enter_context((directory / "stderr").open("wb"))
            env = {key: value for key, value in os.environ.items()
                   if key in {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL", "SYSTEMROOT",
                              "VJ_STDLIB_PATH",
                              "VJ_DISABLE_INSTALLED_PACKAGES", "VJ_STARTUP_TRACE_MAX_BYTES",
                              "VJ_STARTUP_TRACE_MAX_EVENTS", "VJ_HTTP_PROFILE",
                              "VJ_HTTP_PROFILE_WINDOW_REQUESTS", "VJ_HTTP_STAGE_PROFILE"}}
            env.update(environment)
            if startup_trace:
                env["VJ_STARTUP_TRACE_FILE"] = str(directory / "trace.jsonl")
            if diagnostic_tiers:
                require(len(command) > 1 and command[1] == "run", "tier diagnostics require a product run")
                env["VJ_COMPONENT_COST_PROFILE_FILE"] = str(directory / "cost.json")
                # The component profile attributes scheduler/native phases but
                # deliberately stops at the host-effect boundary.  Enable the
                # SQLite owner profile in the same diagnostic cohort so SQL
                # prepare/bind/step/decode/reset work is measured separately
                # without changing the ordinary product path.
                env["VJ_CPP_SQLITE_COST_PROFILE_FILE"] = str(directory / "sqlite-cost.jsonl")
                if function_timing:
                    env.pop("VJ_COMPONENT_COST_SAMPLE_PERIOD", None)
                else:
                    env["VJ_COMPONENT_COST_SAMPLE_PERIOD"] = "4096"
            else:
                require(not function_timing, "function timing requires tier diagnostics")
            baseline_tier = coordinated_tiers or baseline_tier_only
            mid_tier = coordinated_tiers or mid_tier_only
            if baseline_tier or mid_tier:
                require(len(command) > 1 and command[1] == "run", "native tiers require a product run")
                if baseline_tier:
                    env["VJ_VM_BASELINE_TIER"] = "1"
                    env["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(directory / "component-tier.trace.jsonl")
                if mid_tier:
                    env["VJ_VM_MID_TIER"] = "1"
            if gc_stress is None:
                gc_stress = coordinated_tiers
            if gc_stress:
                require(len(command) > 1 and command[1] == "run", "GC stress requires a product run")
                env["VJ_COMPONENT_GC_STRESS"] = "1"
            isolation_root = Path(tempfile.mkdtemp(prefix="process-environment-", dir=directory))
            home = isolation_root / "home"
            temporary = isolation_root / "tmp"
            xdg_directories = {
                "XDG_CACHE_HOME": home / ".cache",
                "XDG_CONFIG_HOME": home / ".config",
                "XDG_DATA_HOME": home / ".local" / "share",
            }
            for path in (home, temporary, *xdg_directories.values()):
                path.mkdir(parents=True, exist_ok=True)
            env.update({"HOME": str(home), "TMPDIR": str(temporary),
                        **{name: str(path) for name, path in xdg_directories.items()}})
            self.isolation_root = isolation_root
            self.environment = env
            try:
                try:
                    self.process = subprocess.Popen(command, cwd=PACKAGE_ROOT, env=env, stdout=self.stdout,
                                                    stderr=self.stderr, start_new_session=True)
                except OSError as error:
                    write_json(directory / "launch-failure.json", {"error": str(error), "command": command})
                    raise
                evidence_env, redacted_keys = redact_environment_for_evidence(env)
                write_json(directory / "command.json", {"command": command, "cwd": str(PACKAGE_ROOT),
                           "environment": evidence_env,
                           "redactedEnvironmentKeys": redacted_keys,
                           "pid": self.process.pid})
                initialization.pop_all()
            except BaseException:
                if self.process is not None:
                    _group_owner.retire(self.process)
                shutil.rmtree(isolation_root)
                self.isolation_root = None
                raise


    def finish(self, timeout: float, *, terminate: bool = False, expected_exit: int = 0) -> None:
        if self.closed:
            return
        interruption = None
        retirement_error = None
        try:
            if terminate and self.process.poll() is None:
                try:
                    os.killpg(self.process.pid, signal.SIGTERM)
                except ProcessLookupError:
                    pass
            try:
                self.process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                self.forced = True
                _group_owner.retire(self.process)
            if _group_owner.group_alive(self.process.pid, 1):
                self.forced = True
                _group_owner.retire(self.process)
        except BaseException as error:
            interruption = error
            self.forced = True
            try:
                _group_owner.retire(self.process)
            except BaseException as cleanup_error:
                retirement_error = repr(cleanup_error)
        finally:
            code = self.process.poll()
            reaped = code is not None
            try:
                group_exited = not _group_owner.group_alive(self.process.pid, 1)
            except BaseException as observation_error:
                group_exited = False
                retirement_error = retirement_error or repr(observation_error)
            self.closed = reaped and group_exited
            if self.closed:
                self.stdout.close()
                self.stderr.close()
                if self.isolation_root is not None:
                    try:
                        shutil.rmtree(self.isolation_root)
                        self.isolation_root = None
                    except OSError as cleanup_error:
                        retirement_error = retirement_error or repr(cleanup_error)
            write_json(self.directory / "exit.json", {
                "exit": code, "expectedExit": expected_exit, "forced": self.forced,
                "childReaped": reaped, "processGroupExited": group_exited,
                "interrupted": repr(interruption) if interruption is not None else None,
                "retirementError": retirement_error})
        if interruption is not None:
            raise interruption
        require(self.closed and retirement_error is None and not self.forced and code == expected_exit,
                str(self.directory) + ": process did not settle with expected status " + str(expected_exit))

    def __enter__(self) -> Process:
        return self

    def __exit__(self, kind: Any, value: Any, traceback: Any) -> bool:
        try:
            self.finish(10, terminate=True)
        except CheckFailure:
            if kind is None:
                raise
        return False


def free_port() -> int:
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        return reservation.getsockname()[1]


def leased_port(environment_name: str) -> int:
    """Use the GA runner's cross-process port lease when one is supplied."""
    value = os.environ.get(environment_name)
    if value is None:
        return free_port()
    try:
        port = int(value)
    except ValueError as error:
        raise CheckFailure(f"{environment_name} must be a TCP port number") from error
    require(1 <= port <= 65535, f"{environment_name} is outside the TCP port range")
    return port


class Client:
    def __init__(self, process: Process, port: int, *, blog: bool,
                 lane: str = "test", workload: str = "test"):
        self.process, self.port, self.blog = process, port, blog
        self.lane, self.workload = lane, workload
        self.responses: list[Response] = []
        self.attempts = 0
        self.readiness_responses: list[Response] = []
        self.readiness_attempts = 0

    def expect(self, method: str, path: str, status: int, oracle: Predicate, *,
               data: JSON = None, token: str = "", raw: bytes | None = None,
               content_type: str = "application/json", media_type: str = "application/json",
               effect: Callable[[], bool] = lambda: True) -> JSON:
        require(self.process.process.poll() is None, "server exited before request")
        label = f"request-{self.attempts:04d}"
        self.attempts += 1
        return self._expect_label(label, method, path, status, oracle, data=data, token=token,
                                  raw=raw, content_type=content_type, media_type=media_type,
                                  effect=effect, responses=self.responses)

    def _expect_label(self, label: str, method: str, path: str, status: int, oracle: Predicate, *,
                      data: JSON = None, token: str = "", raw: bytes | None = None,
                      content_type: str = "application/json", media_type: str = "application/json",
                      effect: Callable[[], bool] = lambda: True,
                      responses: list[Response]) -> JSON:
        headers = {"Connection": "close", "X-Request-ID": label}
        body = raw if raw is not None else (json.dumps(data).encode() if data is not None else None)
        if body is not None:
            headers["Content-Type"] = content_type
        if token:
            headers["Authorization"] = "Bearer " + token
        target = self.process.directory / (label + ".json")
        request_bytes = body or b""
        record = {"method": method, "path": path,
                  "requestHeaderNames": sorted(name.lower() for name in headers),
                  "authorizationPresent": "Authorization" in headers,
                  "inputBytes": len(request_bytes),
                  "inputSha256": hashlib.sha256(request_bytes).hexdigest(),
                  "validated": False}
        write_json(target, record)
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        request_started = time.perf_counter()
        try:
            connection.request(method, path, body=body, headers=headers)
            reply = connection.getresponse()
            response = Response(label, reply.status, reply.getheaders(), reply.read())
        except (OSError, http.client.HTTPException) as error:
            record.update({"transportError": str(error),
                           "durationMs": (time.perf_counter() - request_started) * 1000.0})
            write_json(target, record)
            raise
        finally:
            connection.close()
        responses.append(response)
        sensitive_headers = {"authorization", "proxy-authorization", "set-cookie", "cookie", "x-api-key"}
        safe_headers = [(name, value) for name, value in response.headers
                        if name.lower() not in sensitive_headers]
        redacted_headers = sorted({name.lower() for name, _ in response.headers
                                   if name.lower() in sensitive_headers})
        canonical_body_sha256, canonicalized_fields = canonical_response_summary(response.body, media_type)
        record.update({"status": response.status, "headers": safe_headers,
                       "redactedResponseHeaderNames": redacted_headers,
                       "bodyBytes": len(response.body),
                       "bodySha256": hashlib.sha256(response.body).hexdigest(),
                       "canonicalizationPolicy": "vj.runtime-generated-fields.v1",
                       "canonicalBodySha256": canonical_body_sha256,
                       "canonicalizedDynamicFieldCounts": canonicalized_fields,
                       "durationMs": (time.perf_counter() - request_started) * 1000.0})
        write_json(target, record)
        required = {"x-request-id": label, "x-content-type-options": "nosniff"} if self.blog else {}
        result = validate_response(response, status, oracle, required_headers=required,
                                   side_effect=effect, media_type=media_type)
        record["validated"] = True
        write_json(target, record)
        if label.startswith("request-"):
            projection, _ = canonical_response_projection(response.body, media_type)
            CANONICAL_RESPONSE_PROJECTIONS[(self.lane, self.workload, label)] = projection
        return result

    def ready(self, oracle: Predicate) -> None:
        deadline = time.monotonic() + 30
        while True:
            label = f"readiness-{self.readiness_attempts:04d}"
            self.readiness_attempts += 1
            try:
                require(self.process.process.poll() is None, "server exited before request")
                self._expect_label(label, "GET", "/health", 200, oracle,
                                   responses=self.readiness_responses)
                return
            except (OSError, http.client.HTTPException):
                require(self.process.process.poll() is None, "server exited before readiness")
                require(time.monotonic() < deadline, "listener readiness timed out")
                time.sleep(0.02)

    def validated_response_count(self) -> int:
        """Count every validated response while keeping readiness out of business IDs."""
        return sum(response.validated for response in self.responses + self.readiness_responses)


def rows(database: Path, sql: str, parameters: tuple[JSON, ...] = ()) -> list[tuple[JSON, ...]]:
    with closing(sqlite3.connect(database, timeout=5)) as connection:
        return connection.execute(sql, parameters).fetchall()


def normalize_blog_seed_timestamps(database: Path) -> None:
    """Give every service lane the same migration-created Blog seed state."""
    fixtures = (
        ("hello-vjblog", BLOG_FIXTURE_PUBLISHED_AT),
        ("scheduled-example", BLOG_FIXTURE_SCHEDULED_AT),
    )
    with closing(sqlite3.connect(database, timeout=5)) as connection:
        for slug, published_at in fixtures:
            cursor = connection.execute(
                "UPDATE posts SET published_at=?, created_at=?, updated_at=? WHERE slug=?",
                (published_at, BLOG_FIXTURE_PUBLISHED_AT, BLOG_FIXTURE_PUBLISHED_AT, slug),
            )
            require(cursor.rowcount == 1, "migration seed timestamp target missing: " + slug)
        connection.commit()


def database_state_summary(database: Path) -> dict[str, JSON]:
    """Summarize validated database effects without persisting credentials or row contents."""
    sensitive_markers = ("password", "token", "secret", "credential", "email", "user_agent",
                         "cookie", "_ip", "_hash", "_url", "family_id")
    dynamic_columns = {"created_at", "updated_at", "published_at", "expires_at", "used_at", "revoked_at"}
    content_columns = {"body", "body_source", "body_html", "message", "value"}

    def quote(identifier: str) -> str:
        return '"' + identifier.replace('"', '""') + '"'

    def stable_value(value: JSON) -> JSON:
        if isinstance(value, bytes):
            return {"bytesSha256": hashlib.sha256(value).hexdigest(), "length": len(value)}
        return value

    with closing(sqlite3.connect(database, timeout=5)) as connection:
        integrity = connection.execute("PRAGMA integrity_check").fetchone()[0]
        table_names = [row[0] for row in connection.execute(
            "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name")]
        tables: dict[str, JSON] = {}
        for table in table_names:
            table_sql = quote(table)
            info = connection.execute(f"PRAGMA table_info({table_sql})").fetchall()
            columns = [row[1] for row in info]
            primary_key = [row[1] for row in sorted((row for row in info if row[5]), key=lambda row: row[5])]
            selected = [column for column in columns
                        if column.lower() not in dynamic_columns | content_columns
                        and not any(marker in column.lower() for marker in sensitive_markers)]
            order_columns = primary_key or ["rowid"]
            projection = ",".join(quote(column) for column in selected) if selected else "1"
            order = ",".join(quote(column) for column in order_columns)
            values = connection.execute(f"SELECT {projection} FROM {table_sql} ORDER BY {order}").fetchall()
            normalized = [[stable_value(value) for value in row] for row in values]
            encoded = json.dumps({"columns": selected, "rows": normalized}, sort_keys=True,
                                 separators=(",", ":"), ensure_ascii=False).encode("utf-8")
            timestamp_presence: dict[str, int] = {}
            for column in columns:
                if column.lower() in dynamic_columns:
                    timestamp_presence[column] = connection.execute(
                        f"SELECT COUNT(*) FROM {table_sql} WHERE {quote(column)} IS NOT NULL "
                        f"AND CAST({quote(column)} AS TEXT) != ''").fetchone()[0]
            tables[table] = {
                "rowCount": connection.execute(f"SELECT COUNT(*) FROM {table_sql}").fetchone()[0],
                "schemaColumns": [{"name": row[1], "type": row[2], "primaryKeyOrder": row[5]} for row in info],
                "stableProjectionColumns": selected,
                "stableProjectionSha256": hashlib.sha256(encoded).hexdigest(),
                "timestampPresenceCounts": timestamp_presence,
            }
            if table == "refresh_tokens":
                tables[table]["tokenStateCounts"] = [list(row) for row in connection.execute(
                    "SELECT user_id,CASE WHEN used_at='' THEN 0 ELSE 1 END,"
                    "CASE WHEN revoked_at='' THEN 0 ELSE 1 END,"
                    "CASE WHEN replaced_by_hash='' THEN 0 ELSE 1 END,COUNT(*) "
                    "FROM refresh_tokens GROUP BY 1,2,3,4 ORDER BY 1,2,3,4")]
                tables[table]["familyCount"] = connection.execute(
                    "SELECT COUNT(DISTINCT family_id) FROM refresh_tokens").fetchone()[0]
        semantic_state = {
            name: {key: value for key, value in detail.items()
                   if key != "stableProjectionColumns"}
            for name, detail in tables.items()
        }
    semantic_json = json.dumps(semantic_state, sort_keys=True, separators=(",", ":"), ensure_ascii=False)
    return {
        "schema": "vjblog.database-state-summary.v1",
        "integrity": integrity,
        "tables": tables,
        "semanticStateSha256": hashlib.sha256(semantic_json.encode("utf-8")).hexdigest(),
        "excludedData": {
            "sensitiveColumnNameMarkers": list(sensitive_markers),
            "dynamicTimestampColumns": sorted(dynamic_columns),
            "contentColumns": sorted(content_columns),
            "rawRowsPersisted": False,
        },
    }


def compare_database_state_summaries(summaries: dict[str, dict[str, JSON]]) -> dict[str, JSON]:
    """Compare all retained business-state projections across execution lanes."""
    require(bool(summaries), "no lane database summaries were provided")
    digests = {lane: summary.get("semanticStateSha256") for lane, summary in sorted(summaries.items())}
    require(all(summary.get("integrity") == "ok" for summary in summaries.values()),
            "a lane database failed integrity validation")
    return {
        "schema": "vjblog.cross-lane-database-state.v1",
        "status": "passed" if len(set(digests.values())) <= 1 else "mismatch",
        "semanticStateSha256ByLane": digests,
        "allLaneStatesEqual": len(set(digests.values())) <= 1,
        "lanes": sorted(summaries),
        "comparedTableNames": sorted(next(iter(summaries.values()))["tables"]) if summaries else [],
        "rawRowsPersisted": False,
    }


def compare_cross_lane_responses(directory: Path, lanes: list[str],
                                 workloads: tuple[str, ...] = ("express", "blog/api"),
                                 request_roots: dict[tuple[str, str], Path] | None = None) -> dict[str, JSON]:
    """Compare exact request sets and canonical body hashes without retaining response bodies."""
    require(bool(lanes), "no response lanes were provided")
    comparisons: dict[str, JSON] = {}
    for workload in workloads:
        per_lane: dict[str, dict[str, dict[str, JSON]]] = {}
        for lane in lanes:
            request_root = (request_roots or {}).get((lane, workload), directory / lane / workload)
            records = {
                path.name: strict_json(path.read_bytes())
                for path in sorted(request_root.glob("request-*.json"))
            }
            require(bool(records), f"{lane}/{workload}: no request receipts for cross-lane comparison")
            require(all(record.get("validated") is True for record in records.values()),
                    f"{lane}/{workload}: an unvalidated response entered cross-lane comparison")
            require(all(type(record.get("status")) is int for record in records.values()),
                    f"{lane}/{workload}: missing HTTP response status")
            require(all(isinstance(record.get("canonicalBodySha256"), str)
                        and len(record["canonicalBodySha256"]) == 64 for record in records.values()),
                    f"{lane}/{workload}: missing canonical response digest")
            per_lane[lane] = records
        request_sets = [set(records) for records in per_lane.values()]
        require(all(names == request_sets[0] for names in request_sets[1:]),
                f"{workload}: source/program/AOT request sets differ")
        names = sorted(request_sets[0])
        raw_body_differences = [name for name in names if
                                len({per_lane[lane][name].get("bodySha256") for lane in lanes}) > 1]
        canonical_differences = [name for name in names if
                                 len({per_lane[lane][name].get("canonicalBodySha256") for lane in lanes}) > 1]
        canonical_difference_paths = {}
        missing_difference_projections = []
        for name in canonical_differences:
            label = name.removesuffix(".json")
            reference = CANONICAL_RESPONSE_PROJECTIONS.get((lanes[0], workload, label))
            projections = [CANONICAL_RESPONSE_PROJECTIONS.get((lane, workload, label)) for lane in lanes[1:]]
            if reference is None or any(projection is None for projection in projections):
                missing_difference_projections.append(name)
                continue
            paths = set()
            for projection in projections:
                paths.update(json_difference_paths(reference, projection))
            paths = sorted(paths)
            canonical_difference_paths[name] = paths
        status_differences = [name for name in names if
                              len({per_lane[lane][name].get("status") for lane in lanes}) > 1]
        body_length_differences = [name for name in names if
                                   len({per_lane[lane][name].get("bodyBytes") for lane in lanes}) > 1]
        comparisons[workload] = {
            "commonValidatedRecords": len(names),
            "rawBodyHashDifferenceCount": len(raw_body_differences),
            "rawBodyHashDifferenceRecords": raw_body_differences,
            "canonicalBodyHashDifferenceCount": len(canonical_differences),
            "canonicalBodyHashDifferenceRecords": canonical_differences,
            "canonicalBodyDifferencePaths": canonical_difference_paths,
            "canonicalBodyDifferencePathsUnavailable": missing_difference_projections,
            "statusDifferenceCount": len(status_differences),
            "bodyLengthDifferenceCount": len(body_length_differences),
        }
    canonical_equal = all(value["canonicalBodyHashDifferenceCount"] == 0
                          for value in comparisons.values())
    statuses_equal = all(value["statusDifferenceCount"] == 0
                         for value in comparisons.values())
    return {
        "schema": "vj.cross-lane-response-comparison.v1",
        "status": "passed" if canonical_equal and statuses_equal else "mismatch",
        "canonicalResponseHashesMatch": canonical_equal,
        "statusesMatch": statuses_equal,
        "canonicalization": "JSON body hashes replace declared token/timestamp fields, lane-local runtime roots and database URLs, plus generated media paths; all response oracles still validate unmodified bodies",
        "lanes": lanes,
        "workloads": comparisons,
    }


def response_comparison_workloads(selected_workloads: list[str]) -> tuple[str, ...]:
    """Map service selectors to the directories that own request receipts."""
    workload_roots = {"express": "express", "blog": "blog/api",
                      "blog-public-read": "blog-public-read/api"}
    return tuple(workload_roots[name] for name in ("express", "blog", "blog-public-read")
                 if name in selected_workloads)


def program_names_for_workloads(selected_workloads: list[str]) -> set[str]:
    names = {"express"} if "express" in selected_workloads else set()
    if "blog" in selected_workloads:
        names.update(("migration", "api", "worker"))
    if "blog-public-read" in selected_workloads:
        names.update(("migration", "api"))
    if "blog-cancellation" in selected_workloads:
        names.update(("migration", "api"))
    return names


def inspect_lane_trace(directory: Path, lane: str, *, diagnostic_tiers: bool = False,
                       allow_forced_exit: bool = False, expected_exit: int = 0) -> dict[str, JSON] | None:
    """Verify retained lane bytes without rewriting any evidence."""
    events = [json.loads(line) for line in (directory / "trace.jsonl").read_text().splitlines()]
    phases = {event.get("phase") for event in events}
    if lane == "source":
        require({"source.parse", "cpp.checked-program-lowering"} <= phases, "source lane skipped source admission")
    else:
        require(not phases & {"source.parse", "cpp.checked-program-lowering"}, "artifact re-entered compiler")
        require(any(event.get("phase") == "artifact.file-read.digest" for event in events),
                "artifact lane lacks authenticated loading")
        if lane == "aot":
            require({"artifact.native-image-decode", "cpp.component-runtime.aot",
                     "cpp.component-tier.native-optimized-published"} <= phases,
                    "AOT lane lacks native image admission and publication")
    if diagnostic_tiers:
        command = strict_json((directory / "command.json").read_bytes())
        exit_record = strict_json((directory / "exit.json").read_bytes())
        require(type(exit_record.get("exit")) is int and
                (exit_record["exit"] == expected_exit or (allow_forced_exit and exit_record.get("forced") is True)) and
                (exit_record.get("forced") is False or allow_forced_exit),
                "tier profile process did not exit cleanly")
        profile_path = directory / "cost.json"
        require(command["environment"].get("VJ_COMPONENT_COST_PROFILE_FILE") == str(profile_path),
                "cost profile path differs from the acquired command")
        observation = verify_tier_profile(strict_json(profile_path.read_bytes()), command["pid"])
        require(all(type(event.get("trace_pid")) is int and event["trace_pid"] == observation["processId"]
                    for event in events), "trace and profile belong to different processes")
        observation.update(lane=lane, evidenceSha256={name: digest(directory / name)
                           for name in ["cost.json", "trace.jsonl", "command.json", "exit.json"]})
        return observation
    return None


def verify_lane_trace(directory: Path, lane: str, *, diagnostic_tiers: bool = False,
                      allow_forced_exit: bool = False, expected_exit: int = 0) -> None:
    """Publish the trace observation while acquiring a new lane."""
    observation = inspect_lane_trace(directory, lane, diagnostic_tiers=diagnostic_tiers,
                                     allow_forced_exit=allow_forced_exit, expected_exit=expected_exit)
    if observation is not None:
        write_json(directory / "tier-observations.json", observation)


def trace_metrics(process: Process) -> list[dict[str, JSON]]:
    path = process.directory / "trace.jsonl"
    if not path.exists():
        return []
    lines = path.read_bytes().splitlines(keepends=True)
    return [json.loads(line) for line in lines if line.endswith(b"\n") and json.loads(line).get("kind") == "metric"]


def completion_before_reset(metrics: list[dict[str, JSON]], request: int,
                            reset_started_unix_us: int | None) -> dict[str, JSON] | None:
    """A historical parked event cannot prove pending lifetime at reset."""
    if (type(request) is not int or request <= 0 or
            type(reset_started_unix_us) is not int or reset_started_unix_us <= 0):
        return None
    for event in metrics:
        stamp = event.get("observed_unix_us")
        if (event.get("metric") == "cpp.http.request.completed" and
                type(event.get("value")) is int and event["value"] == request and
                type(stamp) is int and 0 < stamp < reset_started_unix_us):
            return event
    return None


def await_metric(process: Process, metric: str, after: int, expected: int | None = None) -> dict[str, JSON]:
    deadline = time.monotonic() + 5
    while True:
        require(process.process.poll() is None, "server exited during cancellation acquisition")
        for event in trace_metrics(process)[after:]:
            if event.get("metric") == metric and (expected is None or event.get("value") == expected):
                return event
        require(time.monotonic() < deadline, "missing cancellation evidence: " + metric)
        time.sleep(0.001)


def purge_blog_post(client: Client, database: Path, token: str, identity: str) -> None:
    path = "/api/v1/admin/posts/" + str(identity)
    current = client.expect("GET", path, 200,
                            lambda value: bool(value["post"]["updated_at"]), token=token)
    trashed = client.expect("POST", path + "/trash", 200,
                            lambda value: value["post"]["status"] == "trash",
                            data={"expected_updated_at": current["post"]["updated_at"]}, token=token)
    client.expect("DELETE", path, 200,
                  lambda value: json_equal(value, {"ok": True, "id": str(identity)}),
                  data={"expected_updated_at": trashed["post"]["updated_at"]}, token=token,
                  effect=lambda: rows(database, "SELECT id FROM posts WHERE id=?", (identity,)) == [])


def blocked_write_contract(client: Client, database: Path, token: str) -> None:
    """Cancel actual post creation after a required query parks behind an external lock."""
    process = client.process
    request = {"title": "Cancelled write", "slug": "correctness-cancelled", "excerpt": "",
               "body_source": "Cancelled", "status": "draft", "category_ids": [], "tag_ids": []}
    body = json.dumps(request).encode()
    wire = (f"POST /api/v1/admin/posts HTTP/1.1\r\nHost: 127.0.0.1:{client.port}\r\n"
            f"Authorization: Bearer {token}\r\nContent-Type: application/json\r\n"
            f"Content-Length: {len(body)}\r\nX-Request-ID: cancellation-probe\r\n\r\n").encode() + body
    record: dict[str, JSON] = {"status": "in-progress", "validatedResponses": 0,
                               "method": "POST", "path": "/api/v1/admin/posts",
                               "authorizationPresent": True,
                               "requestBytes": len(wire),
                               "requestSha256": hashlib.sha256(wire).hexdigest(),
                               "bodyBytes": len(body),
                               "bodySha256": hashlib.sha256(body).hexdigest(),
                               "resetAttempted": False}
    target = process.directory / "cancellation.json"
    write_json(target, record)
    with closing(sqlite3.connect(database, timeout=5)) as lock:
        lock.execute("BEGIN EXCLUSIVE")
        after = len(trace_metrics(process))
        reset_after = after
        with socket.create_connection(("127.0.0.1", client.port), timeout=5) as connection:
            connection.sendall(wire)
            admitted = await_metric(process, "cpp.http.request.admitted", after)
            parked = await_metric(process, "cpp.database.operation.parked", after)
            record.update({"admitted": admitted, "parked": parked})
            ready, _, _ = select.select([connection], [], [], 0)
            if ready:
                observed = connection.recv(4096, socket.MSG_PEEK)
                record["earlyReply"] = {"bytes": len(observed),
                                         "sha256": hashlib.sha256(observed).hexdigest()}
                write_json(target, record)
                raise CheckFailure("blocked request replied or closed before cancellation")
            before_reset = trace_metrics(process)
            require(not any(event.get("metric") == "cpp.http.request.aborted" and event.get("value") == admitted["value"]
                            or event.get("metric") == "cpp.database.operation.cancelled" and event.get("value") == parked["value"]
                            for event in before_reset[after:]), "request or database job cancelled before client reset")
            reset_after = len(before_reset)
            record["resetMetricBoundary"] = reset_after
            record["pendingSocketObserved"] = True
            write_json(target, record)
            # A reset is an unambiguous disconnect; a write half-close can mean
            # a legitimate request followed by a still-readable response stream.
            # Trace parsing and evidence writes above may expire the first peek.
            # Keep the final successful pending check adjacent to actual close.
            ready, _, _ = select.select([connection], [], [], 0)
            if ready:
                observed = connection.recv(4096, socket.MSG_PEEK)
                record["preResetCheckUnixUs"] = time.time_ns() // 1000
                record["earlyReply"] = {"bytes": len(observed),
                                         "sha256": hashlib.sha256(observed).hexdigest()}
                witness = completion_before_reset(trace_metrics(process), admitted["value"],
                                                  record["preResetCheckUnixUs"])
                record["probeValidity"] = "completed-before-reset" if witness is not None else "unproven"
                if witness is not None:
                    record["completionBeforeReset"] = witness
                write_json(target, record)
                raise CheckFailure("pending cancellation snapshot expired before reset; reset not attempted")
            connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            record["resetStartedUnixUs"] = time.time_ns() // 1000
        record["resetCompletedUnixUs"] = time.time_ns() // 1000
        record["resetAttempted"] = True
        write_json(target, record)
        try:
            aborted = await_metric(process, "cpp.http.request.aborted", reset_after, admitted["value"])
            cancelled = await_metric(process, "cpp.database.operation.cancelled", reset_after, parked["value"])
        except CheckFailure:
            witness = completion_before_reset(trace_metrics(process), admitted["value"],
                                              record["resetStartedUnixUs"])
            if witness is not None:
                record["probeValidity"] = "expired-before-reset"
                record["completionBeforeReset"] = witness
            else:
                record["probeValidity"] = "unproven"
            write_json(target, record)
            if witness is not None:
                raise CheckFailure("cancellation probe expired before reset; completion witness retained") from None
            raise
        require(lock.execute("SELECT id FROM posts WHERE slug=?", (request["slug"],)).fetchall() == [],
                "blocked cancelled write unexpectedly persisted")
        record.update({"admitted": admitted, "parked": parked, "aborted": aborted, "cancelled": cancelled})
        client.expect("GET", "/api/auth/session", 401,
                      lambda value: value["error"] == "unauthorized",
                      effect=lambda: lock.execute("SELECT id FROM posts WHERE slug=?",
                                                  (request["slug"],)).fetchall() == [])
        record["independentRequest"] = {"label": client.responses[-1].label,
                                        "validated": client.responses[-1].validated,
                                        "beforeLockRelease": True}
        write_json(target, record)
        lock.rollback()
    require(rows(database, "SELECT id FROM posts WHERE slug=?", (request["slug"],)) == [],
            "cancelled write persisted after releasing external lock")
    recovery = {**request, "slug": "correctness-after-cancel"}
    created = client.expect("POST", "/api/v1/admin/posts", 201,
                            lambda value: str(value["post"]["id"]).isdigit(), data=recovery, token=token,
                            effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (recovery["slug"],)) == [("draft",)])
    identity = created["post"]["id"]
    purge_blog_post(client, database, token, identity)
    require(rows(database, "SELECT id FROM posts WHERE slug IN (?,?)",
                 (request["slug"], recovery["slug"])) == [], "cancelled or recovery post remains")
    record["status"] = "passed"
    write_json(target, record)


def blog_contract(binary: Path, programs: dict[str, Path], directory: Path, lane: str, *,
                  diagnostic_tiers: bool = False, coordinated_tiers: bool = False,
                  baseline_tier_only: bool = False, mid_tier_only: bool = False,
                  gc_stress: bool | None = None,
                  function_timing: bool = False) -> int:
    with tempfile.TemporaryDirectory(prefix="vj-blog-correctness-") as temporary:
        root = Path(temporary)
        return _blog_contract_with_runtime(
            binary, programs, directory, lane, root / "runtime", root / "shared.env",
            diagnostic_tiers=diagnostic_tiers,
            coordinated_tiers=coordinated_tiers,
            baseline_tier_only=baseline_tier_only,
            mid_tier_only=mid_tier_only,
            gc_stress=gc_stress,
            function_timing=function_timing,
        )


def blog_public_read_contract(binary: Path, programs: dict[str, Path], directory: Path, lane: str, *,
                              diagnostic_tiers: bool = False, coordinated_tiers: bool = False,
                              baseline_tier_only: bool = False, mid_tier_only: bool = False,
                              gc_stress: bool | None = None,
                              function_timing: bool = False) -> int:
    """Validate only the frozen public-read routes in a private Blog runtime."""
    with tempfile.TemporaryDirectory(prefix="vj-blog-public-read-") as temporary:
        root = Path(temporary)
        runtime = root / "runtime"
        runtime.mkdir()
        env_file = root / "shared.env"
        port = leased_port("VJBLOG_PORT")
        env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "development",
               "VJBLOG_ROOT": str(runtime), "VJBLOG_PACKAGE_ROOT": str(BLOG_PACKAGE_ROOT),
               "VJBLOG_PORT": str(port), "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
               "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin",
               "VJBLOG_RATE_LIMIT_ENABLED": "0",
               "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
               "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0"}
        env_file.write_text("\n".join(f"{key}={value}" for key, value in env.items()
                                      if key != "VJ_ARTIFACT_ROOT") + "\n", encoding="utf-8")
        process_env = blog_process_environment(env, PACKAGE_ROOT)
        with Process(directory / "migration", [str(binary), "run", str(programs["migration"])], process_env,
                     diagnostic_tiers=diagnostic_tiers, function_timing=function_timing,
                     env_file=env_file) as migration:
            migration.finish(120)

        database = runtime / "data/vjblog.db"
        require(rows(database, "PRAGMA integrity_check") == [("ok",)],
                "public-read fixture migration database is corrupt")
        require(rows(database, "SELECT slug,status FROM posts ORDER BY id") ==
                [("hello-vjblog", "published"), ("scheduled-example", "scheduled")],
                "public-read fixture seeds differ")
        normalize_blog_seed_timestamps(database)

        def database_snapshot() -> list[str]:
            with closing(sqlite3.connect(database, timeout=5)) as connection:
                return list(connection.iterdump())

        before_requests = database_snapshot()
        with Process(directory / "api", [str(binary), "run", str(programs["api"])], process_env,
                     diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers,
                     baseline_tier_only=baseline_tier_only, mid_tier_only=mid_tier_only,
                     gc_stress=gc_stress, function_timing=function_timing,
                     env_file=env_file) as api:
            client = Client(api, port, blog=True, lane=lane, workload="blog-public-read/api")
            healthy = lambda value: value["status"] == "ok" and \
                value["database"]["schema_ready"] is True and \
                value["database"]["url"] == "sqlite:" + str(database) and \
                value["app"]["root_dir"] == str(runtime)
            client.ready(healthy)
            cycles = 33 if diagnostic_tiers else 1
            for _ in range(cycles):
                client.expect("GET", "/health", 200, healthy)
                client.expect("GET", "/api/posts", 200,
                              lambda value: value["total_items"] == "1" and
                              [post["slug"] for post in value["items"]] == ["hello-vjblog"])
                client.expect("GET", "/api/metadata", 200,
                              lambda value: "site_title" in value and
                              "site_description" in value)
            count = len(client.responses)

        after_requests = database_snapshot()
        require(before_requests == after_requests,
                "public-read HTTP workload changed the isolated database")
        require(rows(database, "PRAGMA integrity_check") == [("ok",)],
                "public-read fixture database failed after API shutdown")
        state_summary = database_state_summary(database)
        require(state_summary["integrity"] == "ok", "public-read database integrity summary failed")
        write_json(directory / "database.json", state_summary)
        write_json(directory / "public-read.json", {
            "schema": "vjblog.public-read-correctness.v1",
            "status": "passed",
            "lane": lane,
            "routes": ["/health", "/api/posts", "/api/metadata"],
            "cycles": cycles,
            "validatedResponses": count,
            "databaseUnchangedByRequests": True,
        })
        for name in ("migration", "api"):
            verify_lane_trace(directory / name, lane, diagnostic_tiers=diagnostic_tiers)
        return count


def blog_http_cancellation_contract(binary: Path, programs: dict[str, Path], directory: Path, lane: str, *,
                                   diagnostic_tiers: bool = False,
                                   coordinated_tiers: bool = False,
                                   baseline_tier_only: bool = False,
                                   mid_tier_only: bool = False,
                                   gc_stress: bool | None = None,
                                   function_timing: bool = False) -> int:
    """Run the blocked-write HTTP cancellation probe in its own process and database."""
    with tempfile.TemporaryDirectory(prefix="vj-blog-cancel-correctness-") as temporary:
        root = Path(temporary)
        runtime = root / "runtime"
        runtime.mkdir()
        env_file = root / "shared.env"
        port = leased_port("VJBLOG_PORT")
        env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "development",
               "VJBLOG_ROOT": str(runtime), "VJBLOG_PACKAGE_ROOT": str(BLOG_PACKAGE_ROOT),
               "VJBLOG_PORT": str(port), "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
               "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin",
               "VJBLOG_RATE_LIMIT_ENABLED": "0",
               "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
               "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0"}
        env_file.write_text("\n".join(f"{key}={value}" for key, value in env.items()
                                      if key != "VJ_ARTIFACT_ROOT") + "\n", encoding="utf-8")
        process_env = blog_process_environment(env, PACKAGE_ROOT)
        with Process(directory / "migration", [str(binary), "run", str(programs["migration"])], process_env,
                     diagnostic_tiers=diagnostic_tiers, function_timing=function_timing,
                     env_file=env_file) as migration:
            migration.finish(120)
        database = runtime / "data/vjblog.db"
        require(rows(database, "PRAGMA integrity_check") == [("ok",)],
                "cancellation fixture migration database is corrupt")
        with Process(directory / "api", [str(binary), "run", str(programs["api"])], process_env,
                     diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers,
                     baseline_tier_only=baseline_tier_only, mid_tier_only=mid_tier_only,
                     gc_stress=gc_stress, function_timing=function_timing,
                     env_file=env_file) as api:
            client = Client(api, port, blog=True, lane=lane, workload="blog/cancellation")
            healthy = lambda value: value["status"] == "ok" and \
                value["database"]["schema_ready"] is True and \
                value["database"]["url"] == "sqlite:" + str(database) and \
                value["app"]["root_dir"] == str(runtime)
            client.ready(healthy)
            login = client.expect("POST", "/api/auth/login", 200,
                                  lambda value: isinstance(value.get("access_token"), str) and
                                  len(value["access_token"].split(".")) == 3,
                                  data={"username": "admin", "password": "admin"})
            blocked_write_contract(client, database, login["access_token"])
            count = len(client.responses)
        for name in ("migration", "api"):
            verify_lane_trace(directory / name, lane, diagnostic_tiers=diagnostic_tiers)
        return count


def _blog_contract_with_runtime(binary: Path, programs: dict[str, Path], directory: Path, lane: str,
                                runtime: Path, env_file: Path, *,
                                diagnostic_tiers: bool = False, coordinated_tiers: bool = False,
                                baseline_tier_only: bool = False, mid_tier_only: bool = False,
                                gc_stress: bool | None = None,
                                function_timing: bool = False) -> int:
    runtime.mkdir(parents=True)
    port = leased_port("VJBLOG_PORT")
    env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "development",
           "VJBLOG_ROOT": str(runtime), "VJBLOG_PACKAGE_ROOT": str(BLOG_PACKAGE_ROOT),
           "VJBLOG_PORT": str(port), "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
           "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin",
           "VJBLOG_RATE_LIMIT_ENABLED": "0",
           "VJBLOG_RATE_LIMIT_MAX_REQUESTS": "0",
           "VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS": "0"}
    env_file.write_text("\n".join(f"{key}={value}" for key, value in env.items() if key != "VJ_ARTIFACT_ROOT") + "\n",
                        encoding="utf-8")
    process_env = blog_process_environment(env, PACKAGE_ROOT)
    with Process(directory / "migration", [str(binary), "run", str(programs["migration"])], process_env,
                 diagnostic_tiers=diagnostic_tiers, function_timing=function_timing,
                 env_file=env_file) as migration:
        migration.finish(120)
    database = runtime / "data/vjblog.db"
    require(rows(database, "PRAGMA integrity_check") == [("ok",)], "migration database corrupt")
    require(rows(database, "SELECT slug,status FROM posts ORDER BY id") ==
            [("hello-vjblog", "published"), ("scheduled-example", "scheduled")], "migration seeds differ")
    normalize_blog_seed_timestamps(database)
    require(rows(database, "SELECT slug,published_at,created_at,updated_at FROM posts ORDER BY id") == [
        ("hello-vjblog", BLOG_FIXTURE_PUBLISHED_AT, BLOG_FIXTURE_PUBLISHED_AT, BLOG_FIXTURE_PUBLISHED_AT),
        ("scheduled-example", BLOG_FIXTURE_SCHEDULED_AT, BLOG_FIXTURE_PUBLISHED_AT, BLOG_FIXTURE_PUBLISHED_AT),
    ], "normalized migration seed timestamps differ")
    with Process(directory / "api", [str(binary), "run", str(programs["api"])], process_env,
                 diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers,
                 baseline_tier_only=baseline_tier_only, mid_tier_only=mid_tier_only,
                 gc_stress=gc_stress,
                 function_timing=function_timing,
                 env_file=env_file) as api:
        client = Client(api, port, blog=True, lane=lane, workload="blog/api")
        healthy = lambda value: value["status"] == "ok" and value["database"]["schema_ready"] is True and \
            value["database"]["url"] == "sqlite:" + str(runtime / "data/vjblog.db") and \
            value["app"]["root_dir"] == str(runtime)
        client.ready(healthy)
        client.expect("GET", "/api/posts", 200, lambda value: value["total_items"] == "1" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/categories", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/tags", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/feed", 200, lambda value: value["limit"] == "20" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/metadata", 200, lambda value: "site_title" in value and "site_description" in value)
        client.expect("GET", "/api/archive", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/search", 400,
                      lambda value: value["error"] == "invalid_query" and
                      value["message"] == "Search query is required.")
        client.expect("GET", "/api/search?q=Hello", 200,
                      lambda value: value["query"] == "Hello" and
                      value["total_items"] == "1" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        if diagnostic_tiers:
            for _ in range(32):
                client.expect("GET", "/api/search?q=Hello", 200,
                              lambda value: value["query"] == "Hello" and
                              value["total_items"] == "1" and
                              [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/archive/20x5", 400,
                      lambda value: value["error"] == "invalid_archive")
        client.expect("GET", "/api/archive/2025/13", 400,
                      lambda value: value["error"] == "invalid_archive")
        client.expect("POST", "/api/search", 405,
                      lambda value: json_equal(value, {"error": "method_not_allowed",
                                                        "message": "The request method is not allowed for this resource."}))
        for slug in ["scheduled-example", "does-not-exist"]:
            client.expect("GET", "/api/posts/" + slug, 404, lambda value: value["error"] == "not_found")
        client.expect("GET", "/api/auth/session", 401, lambda value: value["error"] == "unauthorized")
        client.expect("POST", "/api/auth/login", 400, lambda value: value["error"] == "invalid_request", raw=b"{")
        client.expect("POST", "/api/auth/login", 401,
                      lambda value: value["error"] == "invalid_credentials",
                      data={"username": "admin", "password": "wrong-password"})
        def refresh_rows(refresh_token: str) -> list[tuple[JSON, ...]]:
            return rows(database, "SELECT family_id,used_at,revoked_at FROM refresh_tokens WHERE token_hash=?",
                        (hashlib.sha256(refresh_token.encode()).hexdigest(),))

        def valid_login(value: JSON) -> bool:
            if not isinstance(value["access_token"], str) or len(value["access_token"].split(".")) != 3:
                return False
            if not isinstance(value["refresh_token"], str) or not value["refresh_token"]:
                return False
            stored = refresh_rows(value["refresh_token"])
            return len(stored) == 1 and bool(stored[0][0]) and stored[0][1:] == ("", "")

        login = client.expect("POST", "/api/auth/login", 200, valid_login,
                              data={"username": "admin", "password": "admin"})
        token, refresh = login["access_token"], login["refresh_token"]
        family = refresh_rows(refresh)[0][0]
        client.expect("GET", "/api/auth/session", 200, lambda value: value["user"]["username"] == "admin", token=token)

        # Exercise authenticated mutation effects with a real non-admin
        # principal. The fixture uses the migration-created admin hash, so
        # login remains deterministic without a password-hashing dependency.
        admin_hash = rows(database, "SELECT password_hash FROM users WHERE username='admin'")[0][0]
        editor_id = 9001
        with closing(sqlite3.connect(database, timeout=5)) as connection:
            connection.execute(
                "INSERT INTO users (id, username, password_hash, role, display_name, is_active, auth_version) "
                "VALUES (?, 'fixture-editor', ?, 'editor', 'Fixture Editor', 1, 0)",
                (editor_id, admin_hash),
            )
            connection.commit()
        editor_login = client.expect("POST", "/api/auth/login", 200, valid_login,
                                     data={"username": "fixture-editor", "password": "admin"})
        editor_token = editor_login["access_token"]
        client.expect("GET", "/api/auth/session", 200,
                      lambda value: value["user"]["username"] == "fixture-editor" and
                      value["user"]["role"] == "editor", token=editor_token)
        editor_post = {"title": "Authenticated author", "slug": "authenticated-author",
                       "excerpt": "principal ownership", "body_source": "# Authenticated author",
                       "status": "draft", "category_ids": [], "tag_ids": []}
        expected_post_author_id = (BLOG_APPLICATION_CONTRACT["postAuthorId"]
                                   if BLOG_APPLICATION_CONTRACT["postAuthorId"] is not None
                                   else editor_id)
        editor_created = client.expect(
            "POST", "/api/v1/admin/posts", 201,
            lambda value: str(value["post"]["id"]).isdigit(),
            data=editor_post, token=editor_token,
            effect=lambda: rows(database,
                                 "SELECT author_id FROM posts WHERE slug=?",
                                 (editor_post["slug"],)) == [(expected_post_author_id,)] and
            rows(database,
                 "SELECT editor_user_id,editor_username FROM post_revisions "
                 "WHERE post_id=(SELECT id FROM posts WHERE slug=?) "
                 "ORDER BY id DESC LIMIT 1", (editor_post["slug"],)) ==
            [(editor_id, "fixture-editor")])
        editor_post_id = str(editor_created["post"]["id"])
        ownership_rows = rows(database, "SELECT author_id FROM posts WHERE id=?", (editor_post_id,))
        revision_rows = rows(database,
                             "SELECT editor_user_id,editor_username FROM post_revisions "
                             "WHERE post_id=? ORDER BY id DESC LIMIT 1", (editor_post_id,))
        write_json(directory / "authenticated-author.json", {
            "schema": "vj.vjblog.authenticated-author-contract.v2",
            "status": "passed",
            "principal": {"id": editor_id, "username": "fixture-editor", "role": "editor"},
            "post": {"id": int(editor_post_id), "authorId": ownership_rows[0][0]},
            "applicationContract": BLOG_APPLICATION_CONTRACT,
            "latestRevision": {"editorUserId": revision_rows[0][0], "editorUsername": revision_rows[0][1]},
            "assertions": {
                "postAuthorMatchesApplicationContract": ownership_rows == [(expected_post_author_id,)],
                "revisionActorMatchesAuthenticatedPrincipal": revision_rows == [(editor_id, "fixture-editor")],
            },
        })
        purge_blog_post(client, database, token, editor_post_id)
        parts = token.split(".")
        forged = ".".join([parts[0], parts[1], ("A" if parts[2][0] != "A" else "B") + parts[2][1:]])
        client.expect("GET", "/api/auth/session", 401, lambda value: value["error"] == "unauthorized", token=forged)
        media_count_before_auth_failures = rows(database, "SELECT COUNT(*) FROM media")
        for invalid_token in (None, forged):
            client.expect("POST", "/api/v1/admin/media", 401,
                          lambda value: value["error"] == "unauthorized",
                          raw=b"{}", token=invalid_token,
                          effect=lambda: rows(database, "SELECT COUNT(*) FROM media") == media_count_before_auth_failures)
        for column in ("is_active", "auth_version"):
            with closing(sqlite3.connect(database, timeout=5)) as connection:
                connection.execute("UPDATE users SET " + column + " = ? WHERE id = ?",
                                   (0 if column == "is_active" else 1, editor_id))
                connection.commit()
            client.expect("POST", "/api/v1/admin/media", 403,
                          lambda value: value["error"] == "forbidden",
                          raw=b"{}", token=editor_token,
                          effect=lambda: rows(database, "SELECT COUNT(*) FROM media") == media_count_before_auth_failures)
            with closing(sqlite3.connect(database, timeout=5)) as connection:
                connection.execute("UPDATE users SET " + column + " = ? WHERE id = ?",
                                   (1 if column == "is_active" else 0, editor_id))
                connection.commit()
        for resource in ["posts", "pages", "categories", "tags", "media"]:
            client.expect("GET", "/api/v1/admin/" + resource, 200, lambda value: isinstance(value["items"], list), token=token)
        with closing(sqlite3.connect(database, timeout=5)) as connection:
            first_media_id = connection.execute("SELECT COALESCE(MAX(id), 0) + 1 FROM media").fetchone()[0]
            logo_path = "media/settings-logo-fixture.png"
            favicon_path = "media/settings-favicon-fixture.png"
            connection.executemany(
                "INSERT INTO media (id, storage_path, original_name, mime_type, size_bytes) VALUES (?, ?, ?, 'image/png', 0)",
                ((first_media_id, logo_path, "settings-logo-fixture.png"),
                 (first_media_id + 1, favicon_path, "settings-favicon-fixture.png")),
            )
            connection.executemany(
                "INSERT OR REPLACE INTO site_settings (key, value) VALUES (?, ?)",
                (("site_logo_media_id", str(first_media_id)),
                 ("site_favicon_media_id", str(first_media_id + 1))),
            )
            connection.commit()
        client.expect(
            "GET", "/api/v1/admin/settings", 200,
            lambda value: value["settings"].get("site_logo_storage_path") == logo_path and
            value["settings"].get("site_favicon_storage_path") == favicon_path,
            token=token,
        )
        client.expect("POST", "/api/v1/admin/posts", 400, lambda value: value["error"] == "invalid_request", raw=b"{", token=token,
                      effect=lambda: rows(database, "SELECT COUNT(*) FROM posts") == [(2,)])
        post = {"title": "Correctness post", "slug": "correctness-post", "excerpt": "validated mutation",
                "body_source": "# Correctness post", "status": "draft", "category_ids": [], "tag_ids": []}
        created = client.expect("POST", "/api/v1/admin/posts", 201,
                                lambda value: str(value["post"]["id"]).isdigit(), data=post, token=token,
                                effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (post["slug"],)) == [("draft",)])
        post_id = str(created["post"]["id"])
        client.expect("GET", "/api/v1/admin/posts/" + post_id, 200,
                      lambda value: str(value["post"]["id"]) == post_id, token=token)
        html = '<h1 id="correctness-post">Correctness post</h1>'
        client.expect("PATCH", "/api/v1/admin/posts/" + post_id, 200,
                      lambda value: value["post"]["status"] == "published", data={**post, "status": "published"}, token=token,
                      effect=lambda: rows(database, "SELECT status,body_source,body_html FROM posts WHERE id=?", (post_id,)) ==
                      [("published", post["body_source"], html)])
        client.expect("GET", "/api/posts/correctness-post", 200,
                      lambda value: value["post"]["body_html"] == html and value["post"]["id"] == post_id)
        purge_blog_post(client, database, token, post_id)
        for kind in ["categories", "tags"]:
            slug = "correctness-" + kind
            created = client.expect("POST", "/api/v1/admin/" + kind, 201,
                                    lambda value: str(value["item"]["id"]).isdigit(),
                                    data={"name": slug, "slug": slug, "description": "validated"}, token=token,
                                    effect=lambda kind=kind, slug=slug: rows(database, f"SELECT slug FROM {kind} WHERE slug=?", (slug,)) == [(slug,)])
            identity = str(created["item"]["id"])
            client.expect("PATCH", "/api/v1/admin/" + kind + "/" + identity, 200,
                          lambda value, identity=identity: str(value["item"]["id"]) == identity,
                          data={"name": slug + " updated", "slug": slug + "-updated", "description": "updated"}, token=token)
            client.expect("DELETE", "/api/v1/admin/" + kind + "/" + identity, 200,
                          lambda value, identity=identity: json_equal(value, {"ok": True, "id": identity}), token=token,
                          effect=lambda kind=kind, identity=identity: rows(database, f"SELECT id FROM {kind} WHERE id=?", (identity,)) == [])
        page = {"title": "Correctness page", "slug": "correctness-page", "excerpt": "page mutation",
                "body_source": "# Page", "status": "draft", "show_in_nav": "1", "nav_order": "1",
                "nav_label": "Page", "cover_media_id": "0", "seo_title": "", "seo_description": ""}
        created = client.expect("POST", "/api/v1/admin/pages", 201,
                                lambda value: str(value["page"]["id"]).isdigit(), data=page, token=token,
                                effect=lambda: rows(database, "SELECT slug FROM pages WHERE slug=?", (page["slug"],)) == [(page["slug"],)])
        page_id = str(created["page"]["id"])
        client.expect("PATCH", "/api/v1/admin/pages/" + page_id, 200,
                      lambda value: str(value["page"]["id"]) == page_id,
                      data={**page, "title": "Updated page", "slug": "correctness-page-updated", "status": "published"}, token=token)
        client.expect("GET", "/api/pages/correctness-page-updated", 200,
                      lambda value: value["page"]["slug"] == "correctness-page-updated")
        page_path = "/api/v1/admin/pages/" + page_id
        current_page = client.expect("GET", page_path, 200,
                                     lambda value: str(value["page"]["id"]) == page_id, token=token)
        client.expect("POST", page_path + "/trash", 200,
                      lambda value: value["id"] == page_id,
                      data={"expected_updated_at": current_page["page"]["updated_at"]}, token=token)
        trashed_pages = client.expect("GET", "/api/v1/admin/pages?status=trash", 200,
                                      lambda value: any(str(item["id"]) == page_id and item["status"] == "trash"
                                                        for item in value["items"]), token=token)
        trashed_page = next(item for item in trashed_pages["items"] if str(item["id"]) == page_id)
        client.expect("DELETE", page_path, 200,
                      lambda value: json_equal(value, {"ok": True, "id": page_id}), token=token,
                      data={"expected_updated_at": trashed_page["updated_at"]},
                      effect=lambda: rows(database, "SELECT id FROM pages WHERE id=?", (page_id,)) == [])
        settings = {"site_title": "Correctness site", "site_tagline": "Listener", "site_description": "Validated settings",
                    "site_footer_text": "", "site_about_url": "/about", "site_github_url": "", "site_x_url": "",
                    "site_logo_media_id": "0", "site_favicon_media_id": "0", "public_theme": "default",
                    "author_display_name": "Admin", "author_bio": "", "author_avatar_media_id": "0",
                    "author_website_url": "", "author_github_url": "", "author_x_url": ""}
        client.expect("PATCH", "/api/v1/admin/settings", 200,
                      lambda value: value["settings"]["site_title"] == settings["site_title"] and
                      value["settings"]["site_logo_storage_path"] == "" and
                      value["settings"]["site_favicon_storage_path"] == "", data=settings, token=token,
                      effect=lambda: rows(database, "SELECT value FROM site_settings WHERE key='site_title'") == [(settings["site_title"],)])
        png = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jWTkAAAAASUVORK5CYII=")
        client.expect("POST", "/api/v1/admin/media", 400,
                      lambda value: value["error"] == "invalid_request" and
                      value["message"] == "Multipart form data is required.",
                      raw=b"{}", content_type="application/json", token=token)
        boundary = "vj-correctness-upload"
        multipart = (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="correctness.png"\r\n'
                     'Content-Type: image/png\r\n\r\n').encode() + png + f"\r\n--{boundary}--\r\n".encode()

        def stored_media(value: JSON) -> bool:
            if not isinstance(value.get("media"), list) or len(value["media"]) != 1:
                return False
            media = value["media"][0]
            stored = rows(database, "SELECT storage_path,size_bytes,id,mime_type FROM media WHERE original_name='correctness.png'")
            if len(stored) != 1 or stored[0][1] != len(png):
                return False
            if (media["mime_type"] != "image/png" or str(stored[0][2]) != media["id"] or stored[0][0] != media["storage_path"] or
                    stored[0][3] != media["mime_type"] or media["size_bytes"] != str(len(png))):
                return False
            path = (runtime / stored[0][0].lstrip("/")).resolve()
            return path.is_relative_to(runtime.resolve()) and path.is_file() and path.read_bytes() == png

        uploaded = client.expect("POST", "/api/v1/admin/media", 201,
                                 stored_media, raw=multipart,
                                 content_type="multipart/form-data; boundary=" + boundary, token=token)
        media_id = uploaded["media"][0]["id"]
        media_path = runtime / uploaded["media"][0]["storage_path"].lstrip("/")
        client.expect("GET", "/api/v1/admin/media/" + media_id + "/preview", 200,
                      lambda value: value["media"]["mime_type"] == "image/png" and
                      value["media"]["id"] == media_id and
                      value["preview_url"] == value["media"]["storage_path"] and
                      value["preview_kind"] == "image/png", token=token)
        client.expect("PATCH", "/api/v1/admin/media/" + media_id, 200,
                      lambda value: str(value["media"]["id"]) == media_id,
                      data={"alt_text": "updated"}, token=token)
        client.expect("POST", "/api/v1/admin/media/bulk", 200,
                      lambda value: value.get("updated") == "1",
                      data={"operation": "update_alt_text", "ids": [media_id], "alt_text": "bulk"}, token=token)
        client.expect("DELETE", "/api/v1/admin/media/" + media_id, 200,
                      lambda value: json_equal(value, {"ok": True, "id": media_id}), token=token,
                      effect=lambda: rows(database, "SELECT id FROM media WHERE id=?", (media_id,)) == [] and not media_path.exists() and
                      rows(database, "SELECT id FROM media WHERE original_name='correctness.png'") == [])
        mp4 = b"\x00\x00\x00\x18ftypisom\x00\x00\x02\x00isomiso2"
        mp4_boundary = "vj-correctness-mp4-upload"
        mp4_multipart = (f'--{mp4_boundary}\r\nContent-Disposition: form-data; name="file"; filename="correctness.mp4"\r\n'
                         'Content-Type: video/mp4\r\n\r\n').encode() + mp4 + f"\r\n--{mp4_boundary}--\r\n".encode()

        def stored_mp4(value: JSON) -> bool:
            if not isinstance(value.get("media"), list) or len(value["media"]) != 1:
                return False
            media = value["media"][0]
            stored = rows(database, "SELECT storage_path,size_bytes,id,mime_type FROM media WHERE original_name='correctness.mp4'")
            if len(stored) != 1 or stored[0][1] != len(mp4):
                return False
            if (media["mime_type"] != "video/mp4" or str(stored[0][2]) != media["id"] or
                    stored[0][0] != media["storage_path"] or stored[0][3] != media["mime_type"] or
                    media["size_bytes"] != str(len(mp4))):
                return False
            path = (runtime / stored[0][0].lstrip("/")).resolve()
            return path.is_relative_to(runtime.resolve()) and path.is_file() and path.read_bytes() == mp4

        uploaded_mp4 = client.expect("POST", "/api/v1/admin/media", 201, stored_mp4,
                                     raw=mp4_multipart,
                                     content_type="multipart/form-data; boundary=" + mp4_boundary, token=token)
        mp4_id = uploaded_mp4["media"][0]["id"]
        mp4_path = runtime / uploaded_mp4["media"][0]["storage_path"].lstrip("/")
        client.expect("DELETE", "/api/v1/admin/media/" + mp4_id, 200,
                      lambda value: json_equal(value, {"ok": True, "id": mp4_id}), token=token,
                      effect=lambda: rows(database, "SELECT id FROM media WHERE id=?", (mp4_id,)) == [] and
                      not mp4_path.exists() and rows(database,
                          "SELECT id FROM media WHERE original_name='correctness.mp4'") == [])
        due = {**post, "slug": "correctness-due", "status": "scheduled", "published_at": "2000-01-01 00:00:00"}
        client.expect("POST", "/api/v1/admin/posts", 201, lambda value: str(value["post"]["id"]).isdigit(), data=due, token=token,
                      effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (due["slug"],)) == [("scheduled",)])
        feedback_wait_seconds = float(os.environ.get("VJBLOG_WORKER_FEEDBACK_WAIT_SECONDS", "20.2"))
        require(math.isfinite(feedback_wait_seconds) and 0 <= feedback_wait_seconds <= 900,
                "worker feedback wait must be finite and between 0 and 900 seconds")
        with Process(directory / "worker", [str(binary), "run", str(programs["worker"])],
                     {**env, "VJBLOG_WORKER_INTERVAL_MS": "1000"},
                     diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers,
                     gc_stress=gc_stress,
                     function_timing=function_timing) as worker:
            deadline = time.monotonic() + 30
            while rows(database, "SELECT status FROM posts WHERE slug=?", (due["slug"],)) != [("published",)]:
                require(worker.process.poll() is None and time.monotonic() < deadline, "worker failed to publish due post")
                time.sleep(0.02)
            # Keep the ordinary worker loop alive after the first publication
            # so checked feedback observes repeated no-op polling iterations.
            # The bounded duration is configurable for threshold-crossing
            # evidence and exits early if the worker stops.
            feedback_deadline = time.monotonic() + feedback_wait_seconds
            while time.monotonic() < feedback_deadline:
                require(worker.process.poll() is None, "worker stopped during feedback observation")
                remaining = feedback_deadline - time.monotonic()
                if remaining > 0:
                    time.sleep(min(0.02, remaining))
            require(rows(database, "SELECT status FROM posts WHERE slug='scheduled-example'") == [("scheduled",)], "worker published future post")
            client.expect("GET", "/health", 200, healthy)
        def valid_rotation(value: JSON) -> bool:
            if not valid_login(value) or value["refresh_token"] == refresh:
                return False
            old = refresh_rows(refresh)
            return (refresh_rows(value["refresh_token"])[0][0] == family and
                    len(old) == 1 and bool(old[0][1]) and old[0][2] == "")

        def revoked_family(identity: str) -> bool:
            stored = rows(database, "SELECT revoked_at FROM refresh_tokens WHERE family_id=?", (identity,))
            return bool(stored) and all(bool(row[0]) for row in stored)

        rotated = client.expect("POST", "/api/auth/refresh", 200, valid_rotation, data={"refresh_token": refresh})
        client.expect("GET", "/api/auth/session", 200, lambda value: value["user"]["username"] == "admin",
                      token=rotated["access_token"])
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": refresh}, effect=lambda: revoked_family(family))
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": rotated["refresh_token"]})
        fresh = client.expect("POST", "/api/auth/login", 200, valid_login,
                              data={"username": "admin", "password": "admin"})
        fresh_family = refresh_rows(fresh["refresh_token"])[0][0]
        require(fresh_family != family, "independent login reused revoked family")
        client.expect("POST", "/api/auth/logout", 200, lambda value: json_equal(value, {"ok": True}),
                      data={"refresh_token": fresh["refresh_token"]}, effect=lambda: revoked_family(fresh_family))
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": fresh["refresh_token"]})
        for _ in range(32):
            client.expect("GET", "/api/posts/hello-vjblog", 200,
                          lambda value: value["post"]["slug"] == "hello-vjblog" and value["post"]["title"] == "Hello VJ Blog")
        count = client.validated_response_count()
    require(rows(database, "PRAGMA integrity_check") == [("ok",)], "database failed after shutdown")
    require(rows(database, "SELECT id FROM posts WHERE slug='correctness-cancelled'") == [],
            "abandoned write appeared before shutdown")
    state_summary = database_state_summary(database)
    require(state_summary["integrity"] == "ok", "database failed integrity summary")
    write_json(directory / "database.json", state_summary)
    for name in ["migration", "api", "worker"]:
        verify_lane_trace(directory / name, lane, diagnostic_tiers=diagnostic_tiers)
    return count


def express_contract(binary: Path, program: Path, directory: Path, lane: str, *,
                     diagnostic_tiers: bool = False, coordinated_tiers: bool = False,
                     baseline_tier_only: bool = False, mid_tier_only: bool = False,
                     gc_stress: bool | None = None, function_timing: bool = False) -> int:
    port = leased_port("BENCHMARK_PORT")
    with Process(directory, [str(binary), "run", str(program)],
                 {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "BENCHMARK_PORT": str(port)},
                 diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers,
                 baseline_tier_only=baseline_tier_only, mid_tier_only=mid_tier_only,
                 gc_stress=gc_stress, function_timing=function_timing) as server:
        client = Client(server, port, blog=False, lane=lane, workload="express")
        client.ready(lambda value: json_equal(value, {"status": "ok"}))
        client.expect("GET", "/api/items/a%20b", 200, lambda value: json_equal(value, {"id": "a b", "status": "ok"}))
        for body, name in [({"name": "Alice"}, "Alice"), ({}, ""), ({"name": 42}, "")]:
            client.expect("POST", "/api/echo", 200, lambda value, name=name: json_equal(value, {"echo": name, "status": "ok"}), data=body)
        client.expect("POST", "/api/echo", 400, lambda value: json_equal(value, {"error": "invalid_request"}), raw=b"{")
        client.expect("GET", "/missing", 404, lambda value: value == "not found", media_type="text/plain")
        client.expect("GET", "/api/echo", 405, lambda value: value == "method not allowed", media_type="text/plain")
        # Keep the ordinary product route hot enough for tier diagnostics to
        # observe feedback-driven promotion. Every response still goes through
        # the same status, headers, body, and side-effect validation as the
        # correctness cases above; this is not a benchmark-only selector.
        if diagnostic_tiers:
            for _ in range(32):
                client.expect("GET", "/api/items/a%20b", 200,
                              lambda value: json_equal(value, {"id": "a b", "status": "ok"}))
        count = client.validated_response_count()
    verify_lane_trace(directory, lane, diagnostic_tiers=diagnostic_tiers)
    return count


def is_module_scoped_input(path: Path, *, source_root: Path | None = None) -> bool:
    package_root = PACKAGE_ROOT if source_root is None else source_root
    blog_root = BLOG_PACKAGE_ROOT if source_root is None else resolve_blog_package_root(source_root)
    vendor = package_root / "src/vendor"
    return (path == blog_root / "api.vjp" or
            path.is_relative_to(blog_root / "tests") or
            path.is_relative_to(package_root / "engine/cpp/tests") or
            path.is_relative_to(package_root / "tests/doctest") or
            (path.is_relative_to(vendor) and
             bool(set(path.relative_to(vendor).parts) & {"test", "tests", "testdata"})))


def product_source_inventory(values: dict[str, str], *, source_root: Path | None = None) -> dict[str, str]:
    return {name: expected for name, expected in values.items()
            if not is_module_scoped_input(Path(name), source_root=source_root)}


def program_inputs(binary: Path, *, source_root: Path | None = None) -> dict[str, str]:
    """Inputs that identify the executable product and its application graph."""
    paths = {binary}
    suffixes = {".vj", ".json", ".cpp", ".hpp", ".h", ".zig", ".vjp", ".vjsi"}
    package_root = PACKAGE_ROOT if source_root is None else source_root
    blog_root = BLOG_PACKAGE_ROOT if source_root is None else resolve_blog_package_root(source_root)
    source_roots = [package_root / name for name in ["src", "engine", "include", "stdlib", "build", "vjblog"]]
    if blog_root not in source_roots:
        source_roots.append(blog_root)
    for root in source_roots + [binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"]:
        if root.is_dir():
            paths.update(path for path in root.rglob("*") if path.is_file() and path.suffix in suffixes
                         and not set(path.relative_to(root).parts) & {"node_modules", ".git", ".cache", ".zig-cache", ".vjbuild"}
                         and not is_module_scoped_input(path, source_root=source_root))
    paths.update(path for path in [package_root / "vj.json", package_root / "build.zig",
                                  package_root / "benchmarks/http/vjExpressBenchmarkServer.vj",
                                  blog_root / "vj.json"] if path.is_file())
    return {str(path): digest(path) for path in sorted(paths)}


def acquisition_inputs(binary: Path) -> dict[str, str]:
    """Program inputs plus the exact acquisition and retirement owners."""
    inputs = program_inputs(binary)
    for path in (Path(__file__).resolve(), GROUP_OWNER_PATH,
                 REPOSITORY_ROOT / "tests/unit/test_service_correctness_oracle.py"):
        inputs[str(path)] = digest(path)
    return inputs


def archive_inputs(directory: Path, identities: dict[str, str], *, capsule: Path | None = None,
                   decoder_library: Path | None = None) -> dict[str, JSON]:
    """Store the reproducible source snapshot once, compressed and byte-verified.

    Keep large producers inside this single authenticated archive.  In
    particular, never recreate an ``inputs/<absolute-source-path>`` tree: that
    legacy duplicate made the x86 GA evidence acquisition fail before runtime
    execution when the 110 MiB producer crossed the host's per-file limit.
    """
    if capsule is not None:
        from correctness_evidence import retain_capsule_archive
        return retain_capsule_archive(directory, identities, capsule.resolve(strict=True), decoder_library=decoder_library)
    archive = directory / "inputs.tar.gz"
    temporary = directory / ".inputs.tar.gz.tmp"
    require(not archive.exists() and not temporary.exists(), "input archive path already exists")
    expanded_bytes = 0
    try:
        with temporary.open("wb") as raw:
            with gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as compressed:
                with tarfile.open(fileobj=compressed, mode="w|", format=tarfile.PAX_FORMAT) as snapshot:
                    for name, expected in sorted(identities.items()):
                        source = Path(name)
                        require(digest(source) == expected, "source changed before evidence archive: " + name)
                        status = source.stat()
                        expanded_bytes += status.st_size
                        info = tarfile.TarInfo(name.lstrip("/"))
                        info.size = status.st_size
                        info.mode = status.st_mode & 0o777
                        info.mtime = 0
                        info.uid = info.gid = 0
                        info.uname = info.gname = ""
                        with source.open("rb") as stream:
                            snapshot.addfile(info, stream)
        actual: set[str] = set()
        with tarfile.open(temporary, mode="r:gz") as snapshot:
            for member in snapshot:
                name = "/" + member.name
                expected = identities.get(name)
                require(expected is not None and member.isfile(), "unexpected input archive member: " + member.name)
                stream = snapshot.extractfile(member)
                require(stream is not None, "input archive member is unreadable: " + member.name)
                hasher = hashlib.sha256()
                while chunk := stream.read(1024 * 1024):
                    hasher.update(chunk)
                require(hasher.hexdigest() == expected, "input archive bytes differ from identity: " + name)
                actual.add(name)
        require(actual == set(identities), "input archive member set differs from identity manifest")
        temporary.replace(archive)
    except BaseException:
        temporary.unlink(missing_ok=True)
        raise
    archive_bytes = archive.stat().st_size
    result = {"path": archive.name, "sha256": digest(archive), "bytes": archive_bytes,
              "entries": len(identities), "compression": "gzip-tar", "byteVerification": "passed",
              "expandedBytes": expanded_bytes, "savedBytes": expanded_bytes - archive_bytes,
              "ratio": archive_bytes / expanded_bytes if expanded_bytes else None}
    write_json(directory / "input-archive.json", {"schema": "vj.input-archive.v1", **result})
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--package-root", type=Path, default=REPOSITORY_ROOT,
                        help="application source root; defaults to this checkout")
    parser.add_argument("--application-contract", type=Path,
                        help="source-specific VJ Blog side-effect contract; defaults to authenticated author ownership")
    parser.add_argument("--input-capsule", type=Path,
                        help="reuse a fully verified current core byte capsule; retains acquisition source overlays")
    parser.add_argument("--lanes", nargs="+", choices=["source", "program", "aot"], default=["source", "program", "aot"])
    parser.add_argument("--workloads", nargs="+",
                        choices=["express", "blog", "blog-public-read", "blog-cancellation"],
                        default=["express", "blog"],
                        help="run selected isolated service workloads independently")
    parser.add_argument("--diagnostic-tiers", action="store_true",
                        help="retain actual service execution counters; excluded from performance acceptance")
    tier_group = parser.add_mutually_exclusive_group()
    tier_group.add_argument("--coordinated-tiers", action="store_true",
                            help="enable baseline and mid-tier admission for ordinary VJ-only lifecycle diagnostics; includes GC stress by default")
    tier_group.add_argument("--baseline-tier-only", action="store_true",
                            help="enable baseline admission alone for tier fault isolation")
    tier_group.add_argument("--mid-tier-only", action="store_true",
                            help="enable mid-tier admission alone for tier fault isolation")
    parser.add_argument("--gc-stress", dest="gc_stress", action="store_true",
                        help="enable GC stress independently of coordinated tier admission")
    parser.add_argument("--no-gc-stress", dest="gc_stress", action="store_false",
                        help="disable GC stress while keeping coordinated tier admission enabled")
    parser.set_defaults(gc_stress=None)
    parser.add_argument("--function-timing", action="store_true",
                        help="collect unsampled diagnostic CPU time by scheduler function; requires --diagnostic-tiers")
    args = parser.parse_args()
    require(len(set(args.lanes)) == len(args.lanes), "execution lanes must be unique")
    require(len(set(args.workloads)) == len(args.workloads), "service workloads must be unique")
    require(not {"blog", "blog-public-read"} <= set(args.workloads),
            "run the full Blog and public-read modules in separate acquisitions")
    global PACKAGE_ROOT, BLOG_PACKAGE_ROOT, BLOG_APPLICATION_CONTRACT
    PACKAGE_ROOT = validate_package_root(args.package_root, args.workloads)
    BLOG_PACKAGE_ROOT = resolve_blog_package_root(PACKAGE_ROOT)
    BLOG_APPLICATION_CONTRACT = load_blog_application_contract(args.application_contract, BLOG_PACKAGE_ROOT)
    require(not args.function_timing or args.diagnostic_tiers,
            "function timing requires --diagnostic-tiers")
    directory, binary = args.evidence.resolve(), args.binary.resolve()
    directory.mkdir(parents=True, exist_ok=False)
    report: dict[str, JSON] = {"status": "in-progress", "metrics": "unknown", "nodeRatios": "unknown",
                               "nodeComparisons": "not run", "fullReplacementGate": False,
                               "packageRoot": str(PACKAGE_ROOT),
                               "workloads": args.workloads,
                               "diagnosticTiers": args.diagnostic_tiers,
                               "functionTiming": args.function_timing,
                               "coordinatedTiers": args.coordinated_tiers,
                               "baselineTierOnly": args.baseline_tier_only,
                               "midTierOnly": args.mid_tier_only,
                               "gcStress": (args.coordinated_tiers if args.gc_stress is None else args.gc_stress),
                               "lanes": {}}
    try:
        require(binary.is_file(), "missing product binary")
        programs = {"express": PACKAGE_ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj",
                    "migration": BLOG_PACKAGE_ROOT / "migrate.vj", "api": BLOG_PACKAGE_ROOT / "api.vj",
                    "worker": BLOG_PACKAGE_ROOT / "worker.vj"}
        selected_names = program_names_for_workloads(args.workloads)
        identities = acquisition_inputs(binary)
        write_json(directory / "identities.json", identities)
        archive_inputs(directory, identities, capsule=args.input_capsule)
        artifact_identities: dict[str, str] = {}
        for lane in args.lanes:
            selected = {name: programs[name] for name in selected_names}
            if lane != "source":
                for name, source in selected.items():
                    artifact = directory / "artifacts" / lane / (name + ".vjp")
                    artifact.parent.mkdir(parents=True, exist_ok=True)
                    with Process(directory / "build" / lane / name,
                                 [str(binary), "build", str(source), "--emit", "program", *(["--aot"] if lane == "aot" else []), "-o", str(artifact)],
                                 {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as build:
                        build.finish(120)
                    artifact_identities[str(artifact)] = digest(artifact)
                    write_json(directory / "artifact-identities.json", artifact_identities)
                    selected[name] = artifact
            lane_result: dict[str, JSON] = {"status": "passed"}
            if "express" in args.workloads:
                lane_result["expressValidatedResponses"] = express_contract(
                    binary, selected["express"], directory / lane / "express", lane,
                    diagnostic_tiers=args.diagnostic_tiers,
                    coordinated_tiers=args.coordinated_tiers,
                    baseline_tier_only=args.baseline_tier_only,
                    mid_tier_only=args.mid_tier_only,
                    gc_stress=args.gc_stress,
                    function_timing=args.function_timing)
            if "blog" in args.workloads:
                lane_result["blogValidatedResponses"] = blog_contract(
                    binary, selected, directory / lane / "blog", lane,
                    diagnostic_tiers=args.diagnostic_tiers,
                    coordinated_tiers=args.coordinated_tiers,
                    baseline_tier_only=args.baseline_tier_only,
                    mid_tier_only=args.mid_tier_only,
                    gc_stress=args.gc_stress,
                    function_timing=args.function_timing)
            if "blog-public-read" in args.workloads:
                lane_result["blogPublicReadValidatedResponses"] = blog_public_read_contract(
                    binary, selected, directory / lane / "blog-public-read", lane,
                    diagnostic_tiers=args.diagnostic_tiers,
                    coordinated_tiers=args.coordinated_tiers,
                    baseline_tier_only=args.baseline_tier_only,
                    mid_tier_only=args.mid_tier_only,
                    gc_stress=args.gc_stress,
                    function_timing=args.function_timing)
            if "blog-cancellation" in args.workloads:
                lane_result["blogCancellationValidatedResponses"] = blog_http_cancellation_contract(
                    binary, selected, directory / lane / "blog-cancellation", lane,
                    diagnostic_tiers=args.diagnostic_tiers,
                    coordinated_tiers=args.coordinated_tiers,
                    baseline_tier_only=args.baseline_tier_only,
                    mid_tier_only=args.mid_tier_only,
                    gc_stress=args.gc_stress,
                    function_timing=args.function_timing)
            if args.diagnostic_tiers:
                entry_names = (["express"] if "express" in args.workloads else [])
                if "blog" in args.workloads:
                    entry_names.extend(("blog/migration", "blog/api", "blog/worker"))
                if "blog-public-read" in args.workloads:
                    entry_names.extend(("blog-public-read/migration", "blog-public-read/api"))
                if "blog-cancellation" in args.workloads:
                    entry_names.extend(("blog-cancellation/migration", "blog-cancellation/api"))
                entries = {name: directory / lane / name / "tier-observations.json"
                           for name in entry_names}
                if lane == "aot":
                    require(any(strict_json(path.read_bytes())["tiers"]["optimized"]["instructions"] > 0
                                for path in entries.values()), "AOT lane published code without observed package execution")
                report.setdefault("tierEvidence", {})[lane] = {name: {"path": str(path), "sha256": digest(path)}
                                                               for name, path in entries.items()}
            for key, expected in expected_service_response_counts(args.diagnostic_tiers).items():
                if key in lane_result:
                    require(lane_result[key] == expected,
                            f"{lane}: {key} population differs from the service contract")
            report["lanes"][lane] = lane_result
            write_json(directory / "acceptance.json", report)
        if len(args.lanes) > 1:
            if "blog" in args.workloads or "blog-public-read" in args.workloads:
                blog_directory = "blog" if "blog" in args.workloads else "blog-public-read"
                database_summaries = {
                    lane: strict_json((directory / lane / blog_directory / "database.json").read_bytes())
                    for lane in args.lanes
                }
                cross_lane_state = compare_database_state_summaries(database_summaries)
                write_json(directory / "cross-lane-database-state.json", cross_lane_state)
                require(cross_lane_state["allLaneStatesEqual"],
                        "source/program/AOT Blog database effects differ")
                report["crossLaneDatabaseState"] = cross_lane_state
            response_workloads = response_comparison_workloads(args.workloads)
            if response_workloads:
                cross_lane_responses = compare_cross_lane_responses(directory, args.lanes, response_workloads)
                write_json(directory / "cross-lane-response-comparison.json", cross_lane_responses)
                require(cross_lane_responses["canonicalResponseHashesMatch"],
                        "source/program/AOT canonical response bodies differ")
                require(cross_lane_responses["statusesMatch"],
                        "source/program/AOT HTTP response statuses differ")
                report["crossLaneResponseComparison"] = cross_lane_responses
            else:
                report["crossLaneComparison"] = "not-run: selected modules do not collect response equivalence"
        else:
            report["crossLaneComparison"] = "not-run: a single lane cannot establish cross-lane equivalence"
        final_identities = acquisition_inputs(binary)
        write_json(directory / "identities-final.json", final_identities)
        require(identities == final_identities, "acquisition inputs changed during run")
        require(all(digest(Path(path)) == expected for path, expected in artifact_identities.items()),
                "generated artifact changed during acquisition")
        report["inputStability"] = "verified"
        report["status"] = "passed-scoped"
        report["remaining"] = ["complete workload/error/input equivalence", "active-query cancellation and shutdown races",
                               "full five-tier workload coverage and invalidation", "quantitative acceptance"]
    except Exception as error:
        report["status"] = "failed"
        report["error"] = f"{type(error).__name__}: {error}"
    finally:
        write_json(directory / "acceptance.json", report)
        CANONICAL_RESPONSE_PROJECTIONS.clear()
    print(json.dumps(report))
    return 0 if report["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
