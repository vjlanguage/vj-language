#!/usr/bin/env python3
"""Run independent GA acceptance modules and retain one receipt for each pass."""
from __future__ import annotations

import argparse
import ast
from contextlib import contextmanager
from dataclasses import dataclass
import fcntl
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[4]
EVIDENCE = ROOT / "docs/plan/evidence/vjblog-ga-modules"
RUNNER_CONTRACT_VERSION = "8"
LEGACY_SERVER_SOURCE_ROOTS = ("vjblog/api.vj", "vjblog/migrate.vj", "vjblog/worker.vj", "vjblog/db", "vjblog/src")
SERVER_SOURCE_MODULES = frozenset({
    "native-artifact-startup", "schema-lifecycle-source", "schema-lifecycle-program",
    "publish-worker-source", "publish-worker-program", "publish-worker-aot",
    "publish-worker-loop-source", "publish-worker-loop-program", "publish-worker-loop-aot",
    "host-effects-source", "host-effects-program",
    "host-effects-aot", "api-http-readiness", "api-http-health-recovery",
    "api-http-posts-collection", "api-http-request-id-ascii-limit",
    "api-http-request-id-oversized", "api-http-request-id-invalid",
    "api-http-unknown-route", "api-http-search-query-required",
    "api-http-method-rejected", "api-http-cors-preflight", "jwt-migration",
    "jwt-security-http",
})
VJ_IMPORT = re.compile(r'''\bimport\s+(?:\{[^}]*\}\s+from\s+|[A-Za-z_][A-Za-z0-9_]*\s+from\s+)['\"]([^'\"]+)['\"]''')
JS_IMPORT = re.compile(r'''(?:^|\n)\s*(?:import|export)\s+(?:[^'";]*?\s+from\s+)?['\"]([^'\"]+)['\"]''')


PYTHON_IMPORT_ROOTS = (
    "scripts/checks/product",
    "scripts/build/release",
    "scripts/lib",
    "scripts/maintenance",
    "tests/unit",
)


@dataclass(frozen=True)
class ModuleSpec:
    module_id: str
    description: str
    owners: tuple[str, ...]
    source_roots: tuple[str, ...]
    make_target: str | None
    uses_runtime: bool
    contract_version: str = RUNNER_CONTRACT_VERSION
    source_entries: tuple[str, ...] = ()
    executor: str = "make"
    port_environment: tuple[str, ...] = ()
    evidence_environment: str | None = None
    evidence_filename: str = "acceptance"
    executor_args: tuple[str, ...] = ()
    test_lane: str | None = None
    test_case: str | None = None
    path_inventory_roots: tuple[str, ...] = ()
    tracked_path_roots: tuple[str, ...] = ()
    depends_on: tuple[str, ...] = ()
    use_adjacent_artifacts: bool = False


def validate_module_selector_owner(module: ModuleSpec) -> None:
    selectors = (
        ("VJBLOG_GA_LANE", "selected_lane", module.test_lane),
        ("VJBLOG_GA_CASE", "selected_case", module.test_case),
    )
    for environment_name, selector_name, value in selectors:
        if value is None:
            continue
        dispatch_name = "run_lane" if selector_name == "selected_lane" else "run_case"
        binding = f'{selector_name}="${{{environment_name}:-}}"'
        for owner in module.owners:
            path = ROOT / owner
            if not path.is_file():
                continue
            source = path.read_text(encoding="utf-8")
            if binding in source and value in source and dispatch_name in source:
                break
        else:
            raise RuntimeError(
                f"GA module {module.module_id} declares {environment_name}={value} "
                "without a consuming dispatch owner"
            )


# One entry owns each module's acceptance boundary: implementation inputs,
# source inputs, target, producer dependency and module-local contract version.
MODULES = (
    ModuleSpec(
        "release-artifacts", "tracked package excludes runtime-private data",
        ("scripts/checks/product/vjblog/check_vjblog_release_artifacts.sh", ".gitignore"),
        (), "check-vjblog-release-artifacts", False,
        tracked_path_roots=("vjblog",),
    ),
    ModuleSpec(
        "npm-package", "published npm package inventory and scripts",
        ("scripts/checks/product/vjblog/check_vjblog_npm_package.py",
         "vjblog/package.json", "vjblog/README.md", "vjblog/OPERATIONS.md",
         "vjblog/config/env.example", "vjblog/scripts/start-api.mjs"),
        (), "check-vjblog-npm-package", False,
        path_inventory_roots=("vjblog",),
    ),
    ModuleSpec(
        "checked-package-invalidation", "checked package invalidation",
        ("scripts/checks/product/check_vj_checked_package_invalidation.sh",),
        (), "check-vj-checked-package-invalidation", True, "9",
        evidence_environment="VJ_INVALIDATION_EVIDENCE_DIR",
        use_adjacent_artifacts=True,
    ),
    ModuleSpec(
        "package-cycle-rejection", "package cycle rejection",
        ("scripts/checks/product/check_vj_package_cycle_rejection.sh",),
        (), "check-vj-package-cycle-rejection", True,
        evidence_environment="VJ_CYCLE_EVIDENCE_DIR",
    ),
    *(ModuleSpec(
        f"react-client-{check}", f"client {check.replace('-', ' ')}",
        ("vjblog/client/package.json", "vjblog/client/package-lock.json",
         *(("vjblog/client/scripts/generate-api-types.mjs", "vjblog/client/api-contract.json",
            "vjblog/client/src/api.generated.ts") if check == "api-contract" else
           ("vjblog/client/scripts/check-runtime-config.mjs", "vjblog/client/vite.config.ts",
            "vjblog/scripts/env-file.mjs") if check == "runtime-config" else
           ("vjblog/client/vite.config.ts", "vjblog/scripts/env-file.mjs") if check == "build" else ())),
        ("vjblog/client",) if check == "build" else (), None, False, "8",
        executor="react-client", executor_args=(check,),
    ) for check in ("api-contract", "runtime-config", "build")),
    ModuleSpec(
        "clean-machine-onboarding", "clean-machine package onboarding",
        ("scripts/checks/product/vjblog/check_vjblog_clean_machine_onboarding.sh",
         "scripts/lib/artifacts/require_root.sh", "vjblog/vj.json"),
        (), "check-vjblog-clean-machine-onboarding", True, "8",
        source_entries=("vjblog/api.vj", "vjblog/migrate.vj"),
    ),
    ModuleSpec(
        "native-artifact-startup", "checked native API and migration artifacts start",
        ("vjblog/package.json", "vjblog/scripts/build-api.mjs",
         "scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh"),
        (), "check-vjblog-native-artifact-startup", True, "9",
        ("vjblog/api.vj", "vjblog/migrate.vj"), "native-artifact-startup",
        ("VJBLOG_NATIVE_ARTIFACT_PORT",), "VJBLOG_NATIVE_ARTIFACT_TIMING_FILE",
        "startup-timing.json",
    ),
    *(ModuleSpec(
        f"schema-lifecycle-{lane}", f"schema migration lifecycle ({lane})",
        ("scripts/checks/product/vjblog/check_vjblog_schema_lifecycle.sh",
         "vjblog/tests/integration/schemaLifecycleProductContract.vj"),
        (), "check-vjblog-schema-lifecycle", True, test_lane=lane,
        source_entries=("vjblog/tests/integration/schemaLifecycleProductContract.vj",),
    ) for lane in ("source", "program")),
    *(ModuleSpec(
        f"publish-worker-{lane}", f"publish worker state transitions ({lane})",
        ("scripts/checks/product/vjblog/check_vjblog_publish_worker.sh",
         "vjblog/tests/integration/publishWorkerProductContract.vj"),
        (), "check-vjblog-publish-worker", True, test_lane=lane,
        source_entries=("vjblog/tests/integration/publishWorkerProductContract.vj",),
    ) for lane in ("source", "program", "aot")),
    *(ModuleSpec(
        f"publish-worker-loop-{lane}", f"publish worker loop integration ({lane})",
        ("scripts/checks/product/vjblog/check_vjblog_publish_worker_loop.sh",),
        (), "check-vjblog-publish-worker-loop", True, test_lane=lane,
        source_entries=("vjblog/worker.vj", "vjblog/migrate.vj"),
    ) for lane in ("source", "program", "aot")),
    *(ModuleSpec(
        f"host-effects-{lane}", f"host-effect contract and cleanup ({lane})",
        ("scripts/checks/product/vjblog/check_vjblog_host_effects.sh",
         "vjblog/tests/integration/hostEffectsProductContract.vj"),
        (), "check-vjblog-host-effects", True, test_lane=lane,
        source_entries=("vjblog/tests/integration/hostEffectsProductContract.vj",),
        evidence_environment="VJBLOG_HOST_EFFECTS_EVIDENCE_DIR",
    ) for lane in ("source", "program", "aot")),
    *(ModuleSpec(
        f"service-correctness-{lane}-{workload}",
        f"{lane} {workload} service correctness",
        ("scripts/checks/product/check_vj_service_correctness.py",
         "scripts/checks/product/correctness_evidence.py",
         "scripts/lib/maintenance/with_vj_build_lock.py",
         "tests/unit/test_service_correctness_oracle.py"),
        (), None, True, "1",
        source_entries=(
            ("benchmarks/http/vjExpressBenchmarkServer.vj",)
            if workload == "express"
            else ("vjblog/migrate.vj", "vjblog/api.vj", "vjblog/worker.vj")
        ),
        executor="service-correctness",
        executor_args=(lane, workload),
        port_environment=(
            ("BENCHMARK_PORT",) if workload == "express" else ("VJBLOG_PORT",)
        ),
    ) for lane in ("source", "program", "aot") for workload in ("express", "blog")),
    ModuleSpec(
        "service-correctness-equivalence", "cross-lane service response and Blog database equivalence",
        ("scripts/checks/product/compare_vj_service_correctness_modules.py",
         "scripts/checks/product/check_vj_service_correctness.py",
         "scripts/checks/product/vjblog/run_ga_module.py"),
        (), None, True, "1",
        executor="service-correctness-equivalence",
        depends_on=tuple(
            f"service-correctness-{lane}-{workload}"
            for lane in ("source", "program", "aot")
            for workload in ("express", "blog")
        ),
    ),
    *(ModuleSpec(
        f"api-http-{case}", f"public API HTTP contract ({case})",
        ("vjblog/tests/integration/test_public_api_http.sh",
         f"vjblog/tests/integration/publicApiHttpCases/{case}.sh",
         "scripts/lib/artifacts/require_root.sh"),
        (), "check-vjblog-api-http", True, "9", ("vjblog/api.vj",),
        port_environment=("VJBLOG_HTTP_PORT",),
        test_case=case,
    ) for case in (
        "readiness", "health-recovery", "posts-collection", "request-id-ascii-limit",
        "request-id-oversized", "request-id-invalid", "unknown-route",
        "search-query-required", "method-rejected", "cors-preflight",
    )),
    ModuleSpec(
        "jwt-migration", "JWT migration rehearsal and recovery",
        ("scripts/checks/product/vjblog/check_vjblog_jwt_retirement.sh",
         "scripts/product/vjblog/vjblog_backup.sh", "scripts/product/vjblog/vjblog_restore.sh",
         "scripts/lib/artifacts/require_root.sh"),
        (), "check-vjblog-jwt-migration-rehearsal", True, "9",
        ("vjblog/api.vj", "vjblog/migrate.vj"),
        port_environment=("VJBLOG_JWT_MIGRATION_PORT",),
    ),
    ModuleSpec(
        "jwt-security-http", "JWT authentication and HTTP security integration",
        ("vjblog/tests/integration/test_jwt_api_http.sh", "scripts/lib/artifacts/require_root.sh"),
        (), "check-vjblog-jwt-http", True, "10", ("vjblog/api.vj",),
        port_environment=("VJBLOG_JWT_HTTP_PORT",),
    ),
    ModuleSpec(
        "jwt-security-source", "browser token and API security source contract",
        ("scripts/checks/product/vjblog/check_vjblog_jwt_security.py",
         "vjblog/client/src/authWorker.ts", "vjblog/client/src/api.ts",
         "vjblog/tests/integration/test_jwt_api_http.sh",
         "vjblog/src/api/authLoginRoutes.vj"),
        (), "check-vjblog-jwt-security-source", False, "8",
    ),
    ModuleSpec(
        "api-dependency-boundary", "standalone API import boundary",
        ("scripts/checks/product/vjblog/check_vjblog_api_dependency_boundary.py",),
        (), "check-vjblog-api-dependency-boundary", False,
        source_entries=("vjblog/api.vj",),
    ),
    ModuleSpec(
        "operations-recovery", "backup and restore of Blog runtime state",
        ("scripts/checks/product/vjblog/check_vjblog_operations_recovery.sh",
         "scripts/product/vjblog/vjblog_backup.sh",
         "scripts/product/vjblog/vjblog_restore.sh",
         "scripts/lib/artifacts/require_root.sh"),
        (), "check-vjblog-operations-recovery", True,
        source_entries=("vjblog/api.vj", "vjblog/migrate.vj"),
    ),
    ModuleSpec(
        "route-boundary-reason", "checked native API route boundary behavior",
        ("scripts/checks/product/vjblog/check_vjblog_route_boundary_reason.sh",
         "vjblog/package.json",
         "vjblog/scripts/build-api.mjs", "vjblog/scripts/artifact-manifest.mjs",
         "vjblog/scripts/env-file.mjs"),
        (), "check-vjblog-route-boundary-reason", True, "1",
        source_entries=("vjblog/api.vj", "vjblog/migrate.vj"),
        executor="route-boundary",
        port_environment=("VJBLOG_BOUNDARY_CHECK_PORT",),
    ),
    ModuleSpec(
        "linux-container", "Linux container package build",
        ("scripts/checks/product/vjblog/check_vjblog_linux_container.sh",
         "vjblog/scripts/env-file.mjs"),
        ("vjblog/client",), "check-vjblog-linux-container", False, "8",
    ),
)
MODULE_MAP = {module.module_id: module for module in MODULES}
RUNTIME_MODULES = frozenset(module.module_id for module in MODULES if module.uses_runtime)
MAKE_TARGETS = {module.module_id: module.make_target for module in MODULES if module.make_target}
EXECUTOR_CONTRACT_VERSIONS = {
    "make": RUNNER_CONTRACT_VERSION,
    "native-artifact-startup": "9",
    "react-client": RUNNER_CONTRACT_VERSION,
    "service-correctness": RUNNER_CONTRACT_VERSION,
    "service-correctness-equivalence": RUNNER_CONTRACT_VERSION,
    "route-boundary": "2",
}

if len(MODULE_MAP) != len(MODULES):
    raise RuntimeError("GA module catalog contains duplicate module IDs")
for module in MODULES:
    validate_module_selector_owner(module)
module_positions = {module.module_id: position for position, module in enumerate(MODULES)}
for module in MODULES:
    if len(set(module.depends_on)) != len(module.depends_on):
        raise RuntimeError(f"GA module repeats a dependency: {module.module_id}")
    for dependency in module.depends_on:
        if dependency not in MODULE_MAP:
            raise RuntimeError(f"GA module dependency is missing: {module.module_id} -> {dependency}")
        if module_positions[dependency] >= module_positions[module.module_id]:
            raise RuntimeError(f"GA module dependency must precede its consumer: {module.module_id} -> {dependency}")
if set(MAKE_TARGETS) != {module.module_id for module in MODULES
                         if module.executor in {"make", "native-artifact-startup", "route-boundary"}}:
    raise RuntimeError("every Make-backed GA module must declare exactly one Make target")
if any(module.executor not in {"make", "native-artifact-startup", "react-client",
                              "service-correctness", "service-correctness-equivalence",
                              "route-boundary"}
       for module in MODULES):
    raise RuntimeError("GA module catalog contains an unsupported executor")
if set(EXECUTOR_CONTRACT_VERSIONS) != {module.executor for module in MODULES}:
    raise RuntimeError("GA module executor contract versions do not match the catalog")
if any(module.executor == "react-client" and module.make_target is not None for module in MODULES):
    raise RuntimeError("client-build GA modules must not also declare a Make target")
if any(module.executor == "service-correctness" and
       (module.make_target is not None or len(module.executor_args) != 2)
       for module in MODULES):
    raise RuntimeError("service-correctness GA modules require one lane and one workload")
if any(module.executor == "service-correctness-equivalence" and
       (module.make_target is not None or module.executor_args)
       for module in MODULES):
    raise RuntimeError("service-correctness equivalence module cannot accept mutable arguments")
if any(len(set(module.port_environment)) != len(module.port_environment) for module in MODULES):
    raise RuntimeError("GA module repeats an ephemeral port variable within one invocation")
for target in {module.make_target for module in MODULES if module.make_target}:
    target_modules = [module for module in MODULES if module.make_target == target]
    if len(target_modules) > 1:
        lane_values = [module.test_lane for module in target_modules]
        case_values = [module.test_case for module in target_modules]
        selectors = lane_values if all(value is not None for value in lane_values) else case_values
        if any(value is None for value in selectors) or len(set(selectors)) != len(selectors):
            raise RuntimeError(f"Make target {target} has overlapping GA module selectors")
        if any(module.test_lane is not None and module.test_case is not None for module in target_modules):
            raise RuntimeError(f"Make target {target} mixes GA selector kinds")


@lru_cache(maxsize=None)
def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


@lru_cache(maxsize=None)
def tree_fingerprint(root: Path) -> bytes:
    excluded = {"node_modules", "dist", ".vjbuild", "data", "uploads", "derived", ".cache"}
    digest = hashlib.sha256()
    for directory, names, files in os.walk(root, topdown=True, followlinks=False):
        names[:] = sorted(name for name in names if name not in excluded and not name.startswith(".env"))
        for name in sorted(files):
            if name.startswith(".env"):
                continue
            path = Path(directory) / name
            if path.is_symlink() or not path.is_file():
                continue
            digest.update(path.relative_to(ROOT).as_posix().encode())
            digest.update(b"\0")
            digest.update(bytes.fromhex(sha256(path)))
    return digest.digest()


@lru_cache(maxsize=None)
def make_target_fingerprint(module_id: str) -> bytes:
    target = MAKE_TARGETS.get(module_id)
    if target is None:
        module = MODULE_MAP[module_id]
        if module.executor in {"react-client", "service-correctness", "service-correctness-equivalence"}:
            return json.dumps({"executor": module.executor,
                               "arguments": module.executor_args}, sort_keys=True).encode()
        raise RuntimeError(f"GA module has no execution target: {module_id}")
    lines = (ROOT / "Makefile").read_text().splitlines()
    target_line = f"{target}:"
    for index, line in enumerate(lines):
        if not line.startswith(target_line):
            continue
        recipe = [line]
        for following in lines[index + 1:]:
            if following and not following[0].isspace() and not following.startswith("#"):
                break
            recipe.append(following)
        return "\n".join(recipe).encode()
    raise RuntimeError(f"Make target is missing: {target}")


def module_fingerprint(module_id: str) -> str:
    module = MODULE_MAP[module_id]
    owners = [ROOT / item for item in module.owners]
    roots = module.source_roots
    owners.extend(ROOT / item for item in roots)
    digest = hashlib.sha256()
    # Execution-contract changes stay within the executor that owns them.
    # RUNNER_CONTRACT_VERSION remains receipt metadata for compatibility.
    digest.update(f"{EXECUTOR_CONTRACT_VERSIONS[module.executor]}:{module.contract_version}".encode())
    digest.update(b"\0")
    digest.update(make_target_fingerprint(module_id))
    digest.update(b"\0")
    if module.test_lane is not None:
        digest.update(module.test_lane.encode())
        digest.update(b"\0")
    if module.test_case is not None:
        digest.update(module.test_case.encode())
        digest.update(b"\0")
    for dependency in module.depends_on:
        digest.update(b"module-dependency\0")
        digest.update(dependency.encode())
        digest.update(b"\0")
        digest.update(bytes.fromhex(module_fingerprint(dependency)))
        digest.update(b"\0")
    dependencies = set(source_dependency_files(ROOT, module.source_entries))
    for owner in owners:
        if owner.is_file() and owner.suffix in {".mjs", ".js"}:
            dependencies.update(local_javascript_dependencies(ROOT, owner))
        elif owner.is_file() and owner.suffix == ".py":
            dependencies.update(local_python_dependencies(ROOT, owner))
    for source in sorted(dependencies):
        digest.update(source.relative_to(ROOT.resolve()).as_posix().encode())
        digest.update(b"\0")
        digest.update(bytes.fromhex(sha256(source)))
    for inventory_root in module.path_inventory_roots:
        digest.update(b"package-path-inventory\0")
        digest.update(inventory_root.encode())
        digest.update(b"\0")
        for path in path_inventory(ROOT / inventory_root):
            digest.update(path.encode())
            digest.update(b"\0")
    for tracked_root in module.tracked_path_roots:
        digest.update(b"tracked-path-inventory\0")
        digest.update(tracked_root.encode())
        digest.update(b"\0")
        for path in tracked_path_inventory(ROOT, tracked_root):
            digest.update(path.encode())
            digest.update(b"\0")
    for owner in sorted(set(owners)):
        digest.update(owner.relative_to(ROOT).as_posix().encode())
        digest.update(b"\0")
        if owner.is_file():
            digest.update(bytes.fromhex(sha256(owner)))
        elif owner.is_dir():
            digest.update(tree_fingerprint(owner))
    return digest.hexdigest()


def path_inventory(root: Path) -> tuple[str, ...]:
    excluded = {"node_modules", "dist", ".vjbuild", "data", "uploads", "derived", ".cache"}
    paths: list[str] = []
    for directory, names, files in os.walk(root, topdown=True, followlinks=False):
        names[:] = sorted(name for name in names if name not in excluded and not name.startswith(".env"))
        for name in sorted(files):
            if name.startswith(".env"):
                continue
            path = Path(directory) / name
            if path.is_symlink() or not path.is_file():
                continue
            paths.append(path.relative_to(ROOT).as_posix())
    return tuple(paths)


@lru_cache(maxsize=None)
def tracked_path_inventory(root: Path, relative_root: str) -> tuple[str, ...]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--", relative_root], cwd=root,
        capture_output=True, check=True,
    )
    return tuple(sorted(path.decode() for path in result.stdout.split(b"\0") if path))


@lru_cache(maxsize=None)
def local_javascript_dependencies(root: Path, entry: Path) -> tuple[Path, ...]:
    """Resolve local static JavaScript imports that affect an owned entrypoint."""
    root = root.resolve()
    entry = entry.resolve()
    pending = [entry]
    visited: set[Path] = set()
    while pending:
        source = pending.pop()
        if not source.is_relative_to(root):
            raise RuntimeError(f"GA module JavaScript dependency escapes the checkout: {source}")
        if source in visited:
            continue
        if not source.is_file():
            raise RuntimeError(f"GA module JavaScript dependency is missing: {source}")
        visited.add(source)
        for import_name in JS_IMPORT.findall(source.read_text(encoding="utf-8")):
            if not import_name.startswith(("./", "../")):
                continue
            dependency = (source.parent / import_name).resolve()
            if dependency.suffix == "":
                candidates = [dependency.with_suffix(suffix) for suffix in (".mjs", ".js", ".json")]
                dependency = next((item for item in candidates if item.is_file()), dependency)
            pending.append(dependency)
    visited.discard(entry)
    return tuple(sorted(visited))


@lru_cache(maxsize=None)
def local_python_dependencies(root: Path, entry: Path) -> tuple[Path, ...]:
    """Resolve checked-in Python imports owned by a GA checker or helper."""
    root = root.resolve()
    entry = entry.resolve()
    search_roots = tuple(root / relative for relative in PYTHON_IMPORT_ROOTS) + (root,)
    pending = [entry]
    visited: set[Path] = set()

    def resolve(module: str, importing_file: Path) -> tuple[Path, ...]:
        if not module:
            return ()
        parts = module.split(".")
        candidates: list[Path] = []
        for search_root in (importing_file.parent, *search_roots):
            base = search_root.joinpath(*parts)
            candidates.extend((base.with_suffix(".py"), base / "__init__.py"))
        for candidate in candidates:
            path = candidate.resolve()
            if path.is_file() and path.is_relative_to(root):
                return (path,)
        return ()

    while pending:
        source = pending.pop().resolve()
        if not source.is_relative_to(root):
            raise RuntimeError(f"GA module Python dependency escapes the checkout: {source}")
        if source in visited:
            continue
        if not source.is_file() or source.suffix != ".py":
            raise RuntimeError(f"GA module Python dependency is missing: {source}")
        visited.add(source)
        tree = ast.parse(source.read_text(encoding="utf-8"), filename=str(source))
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                pending.extend(path for alias in node.names for path in resolve(alias.name, source))
            elif isinstance(node, ast.ImportFrom) and node.module:
                pending.extend(resolve(node.module, source))

    visited.discard(entry)
    return tuple(sorted(visited))


def legacy_server_module_fingerprint(module_id: str) -> str:
    """Identify passes made with the former conservative server source boundary."""
    spec = MODULE_MAP[module_id]
    owners = [ROOT / item for item in spec.owners]
    owners.extend(ROOT / item for item in LEGACY_SERVER_SOURCE_ROOTS)
    digest = hashlib.sha256()
    digest.update(f"{RUNNER_CONTRACT_VERSION}:{spec.contract_version}".encode())
    digest.update(b"\0")
    digest.update(make_target_fingerprint(module_id))
    digest.update(b"\0")
    for owner in sorted(set(owners)):
        digest.update(owner.relative_to(ROOT).as_posix().encode())
        digest.update(b"\0")
        if owner.is_file():
            digest.update(bytes.fromhex(sha256(owner)))
        elif owner.is_dir():
            digest.update(tree_fingerprint(owner))
    return digest.hexdigest()


@lru_cache(maxsize=None)
def source_dependency_files(root: Path, entries: tuple[str, ...]) -> tuple[Path, ...]:
    """Return the exact checked-in VJ import closure for a module's entrypoints."""
    root = root.resolve()
    pending = [root / entry for entry in entries]
    visited: set[Path] = set()
    while pending:
        source = pending.pop().resolve()
        if not source.is_relative_to(root):
            raise RuntimeError(f"GA module source entry escapes the checkout: {source}")
        if source in visited:
            continue
        if not source.is_file():
            raise RuntimeError(f"GA module source dependency is missing: {source}")
        visited.add(source)
        for import_name in VJ_IMPORT.findall(source.read_text()):
            if import_name.startswith("std."):
                continue
            if import_name.startswith("vjblog/"):
                dependency = ROOT / import_name
            elif import_name.startswith(("./", "../")):
                dependency = source.parent / import_name
            else:
                continue
            if dependency.suffix == "":
                dependency = dependency.with_suffix(".vj")
            pending.append(dependency)
    return tuple(sorted(visited))


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return int(probe.getsockname()[1])


def git_common_dir() -> Path:
    git_dir = subprocess.run(
        ["git", "rev-parse", "--git-common-dir"],
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=True,
    ).stdout.strip()
    path = Path(git_dir)
    return path.resolve() if path.is_absolute() else (ROOT / path).resolve()


@contextmanager
def module_port_leases(module_id: str):
    """Keep ports unique across concurrently running GA module processes."""
    leases = []
    assigned: dict[str, int] = {}
    try:
        for variable in MODULE_MAP[module_id].port_environment:
            for _ in range(64):
                port = free_port()
                if port in assigned.values():
                    continue
                path = git_common_dir() / f"vjblog-ga-port-{port}.lock"
                path.parent.mkdir(parents=True, exist_ok=True)
                lease = path.open("a")
                try:
                    fcntl.flock(lease, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    lease.close()
                    continue
                leases.append(lease)
                assigned[variable] = port
                break
            else:
                raise RuntimeError(f"could not reserve a unique port for {module_id}:{variable}")
        yield assigned
    finally:
        for lease in reversed(leases):
            lease.close()


def host_target_name() -> str:
    system = {"Darwin": "macos", "Linux": "linux"}.get(os.uname().sysname)
    architecture = {"arm64": "aarch64", "aarch64": "aarch64", "x86_64": "x86_64", "amd64": "x86_64"}.get(os.uname().machine)
    if not system or not architecture:
        raise RuntimeError(f"unsupported GA host: {os.uname().sysname}/{os.uname().machine}")
    return f"{architecture}-{system}"


def artifact_root(*, build: bool) -> Path:
    configuration = os.environ.get("VJ_ARTIFACT_CONFIGURATION", "ReleaseFast")
    if configuration != "ReleaseFast":
        raise RuntimeError("vjblog GA modules require VJ_ARTIFACT_CONFIGURATION=ReleaseFast")
    environment = os.environ.copy()
    environment["VJ_ARTIFACT_CONFIGURATION"] = configuration
    resolver = ROOT / "scripts/lib/artifacts/resolve_root.sh"
    if build and not environment.get("VJ_ARTIFACT_ROOT"):
        subprocess.run([str(ROOT / "scripts/maintenance/vj_build.sh"), "-Doptimize=ReleaseFast"], cwd=ROOT, env=environment, check=True)
    selected = subprocess.run([str(resolver)], cwd=ROOT, env=environment, text=True, capture_output=True)
    if selected.returncode != 0:
        raise RuntimeError(selected.stderr.strip() or "no ReleaseFast VJ artifact; run the GA build first")
    root = Path(selected.stdout.strip()).resolve()
    if not root.is_relative_to(ROOT / "zig-out/targets"):
        raise RuntimeError(f"artifact root is outside zig-out/targets: {root}")
    if not (root / "bin/vj").is_file():
        raise RuntimeError(f"VJ artifact is missing: {root / 'bin/vj'}")
    return root


def target_identity(root: Path | None) -> tuple[str, str | None]:
    if root is None:
        return "source-tree", None
    binary = root / "bin/vj"
    return f"{root.parent.name}/{root.name}", sha256(binary)


def module_identity(module_id: str, root: Path | None) -> tuple[str, str | None]:
    if module_id in RUNTIME_MODULES:
        if root is None:
            return "runtime-unavailable", None
        return target_identity(root)
    return "source-tree", None


def receipt_path(module_id: str, identity: str, producer: str | None, fingerprint: str) -> Path:
    producer_key = producer or "no-runtime-producer"
    target_key = identity.replace("/", "--")
    return EVIDENCE / "receipts" / target_key / producer_key / fingerprint / f"{module_id}.json"


def write_json_atomic(path: Path, payload: dict[str, object]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{os.getpid()}.tmp")
    try:
        temporary.write_text(json.dumps(payload, indent=2) + "\n")
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def accepted_modules(root: Path | None) -> tuple[str, ...]:
    return tuple(
        module_id
        for module_id in MODULE_MAP
        if receipt_is_current(module_id, *module_identity(module_id, root))
    )


def receipt_is_current(module_id: str, identity: str, producer: str | None) -> bool:
    module = MODULE_MAP[module_id]
    for dependency in module.depends_on:
        dependency_identity = identity if dependency in RUNTIME_MODULES else "source-tree"
        dependency_producer = producer if dependency in RUNTIME_MODULES else None
        if not receipt_is_current(dependency, dependency_identity, dependency_producer):
            return False

    fingerprint = module_fingerprint(module_id)
    path = receipt_path(module_id, identity, producer, fingerprint)
    try:
        receipt = json.loads(path.read_text())
    except (OSError, ValueError):
        receipt = None
    if receipt and (
        receipt.get("schema") == "vjblog-ga-module-result/v1"
        and receipt.get("runnerContractVersion") == RUNNER_CONTRACT_VERSION
        and receipt.get("module") == module_id
        and receipt.get("status") == "passed"
        and receipt.get("exitCode") == 0
        and receipt.get("targetIdentity") == identity
        and receipt.get("producerSha256") == producer
        and receipt.get("moduleSourceFingerprint") == fingerprint
    ):
        return True

    # Earlier receipts hashed the complete server source tree. They remain
    # valid under the narrower import-closure boundary only while that entire
    # old input set is byte-identical; the broad digest proves no dependency
    # changed since the module passed.
    if module_id not in SERVER_SOURCE_MODULES:
        return False
    legacy_fingerprint = legacy_server_module_fingerprint(module_id)
    legacy_path = receipt_path(module_id, identity, producer, legacy_fingerprint)
    try:
        legacy = json.loads(legacy_path.read_text())
    except (OSError, ValueError):
        return False
    return (
        legacy.get("schema") == "vjblog-ga-module-result/v1"
        and legacy.get("runnerContractVersion") == RUNNER_CONTRACT_VERSION
        and legacy.get("module") == module_id
        and legacy.get("status") == "passed"
        and legacy.get("exitCode") == 0
        and legacy.get("targetIdentity") == identity
        and legacy.get("producerSha256") == producer
        and legacy.get("moduleSourceFingerprint") == legacy_fingerprint
    )


def prepare_vjblog_copy(work_root: Path) -> Path:
    source = ROOT / "vjblog"
    copied = work_root / "vjblog"
    shutil.copytree(source, copied, ignore=shutil.ignore_patterns(
        "node_modules", "dist", ".cache", ".vjbuild", "data", "uploads", "derived", ".env*"
    ))
    return copied


def prepare_client_copy(work_root: Path) -> Path:
    return prepare_vjblog_copy(work_root)


def isolated_environment(module_id: str, work_root: Path, root: Path | None,
                         evidence: Path) -> dict[str, str]:
    """Keep module inputs explicit and give every invocation private state."""
    env = os.environ.copy()
    inherited_control = {
        "BASH_ENV", "CDPATH", "ENV", "GNUMAKEFLAGS", "MAKEFLAGS",
        "MAKEOVERRIDES", "MFLAGS", "NODE_OPTIONS", "NODE_PATH",
        "PYTHONHOME", "PYTHONPATH",
    }
    for key in tuple(env):
        if key in inherited_control or key.startswith((
            "VJ_", "VJBLOG_", "npm_config_", "NPM_CONFIG_", "XDG_"
        )):
            env.pop(key)
        elif MODULE_MAP[module_id].executor == "react-client" and key.startswith("VITE_"):
            env.pop(key)

    home = work_root / "home"
    temp_root = work_root / "tmp"
    for directory in (home, temp_root):
        directory.mkdir(parents=True, exist_ok=True)
    evidence.mkdir(parents=True, exist_ok=True)
    environment_file = evidence / "module.env"
    environment_file.write_text("")
    env.update({
        "HOME": str(home),
        "TMPDIR": str(temp_root),
        "TMP": str(temp_root),
        "TEMP": str(temp_root),
        "PYTHONPYCACHEPREFIX": str(work_root / "python-cache"),
        "VJ_RUN_CACHE_DIR": str(work_root / "run-cache"),
        "VJ_RUN_USE_ADJACENT_ARTIFACT": "0",
        "XDG_CACHE_HOME": str(home / ".cache"),
        "XDG_CONFIG_HOME": str(home / ".config"),
        "XDG_DATA_HOME": str(home / ".local/share"),
        "XDG_STATE_HOME": str(home / ".local/state"),
        "VJ_ARTIFACT_CONFIGURATION": "ReleaseFast",
        "VJ_ENV_FILE": str(environment_file),
        "npm_config_cache": str(work_root / "npm-cache"),
        "npm_config_userconfig": str(work_root / "npmrc"),
        "npm_config_globalconfig": str(work_root / "npm-global-npmrc"),
    })
    if module_id in RUNTIME_MODULES:
        if root is None:
            raise RuntimeError(f"runtime module {module_id} requires a ReleaseFast VJ producer")
        env["VJ_ARTIFACT_ROOT"] = str(root)
        env["VJ_BIN"] = str(root / "bin/vj")
        env["VJ_CANDIDATE_BIN"] = str(root / "bin/vj")
        env["VJ_STDLIB_PATH"] = str(root / "cpp-runtime/stdlib/std")

    module = MODULE_MAP[module_id]
    if module.use_adjacent_artifacts:
        env.pop("VJ_RUN_USE_ADJACENT_ARTIFACT", None)
    if module.evidence_environment:
        value = evidence / module.evidence_filename
        if not value.suffix:
            value.mkdir(parents=True, exist_ok=True)
        env[module.evidence_environment] = str(value)
    if module.test_lane is not None:
        env["VJBLOG_GA_LANE"] = module.test_lane
    if module.test_case is not None:
        env["VJBLOG_GA_CASE"] = module.test_case
    return env


def command_for(module_id: str, work_root: Path, root: Path | None = None,
                evidence: Path | None = None,
                port_assignments: dict[str, int] | None = None) -> tuple[list[str], dict[str, str]]:
    module = MODULE_MAP[module_id]
    env = isolated_environment(module_id, work_root, root, evidence or work_root / "evidence")
    for variable in module.port_environment:
        if port_assignments is None:
            env[variable] = str(free_port())
        elif variable not in port_assignments:
            raise RuntimeError(f"missing reserved port for {module_id}:{variable}")
        else:
            env[variable] = str(port_assignments[variable])
    if module.executor == "native-artifact-startup":
        package_root = prepare_vjblog_copy(work_root)
        artifacts = work_root / "artifacts"
        env["VJBLOG_API_BINARY"] = str(artifacts / "api")
        env["VJBLOG_MIGRATE_BINARY"] = str(artifacts / "migrate")
        env["VJBLOG_PACKAGE_ROOT"] = str(package_root)
        env["VJ_WORKSPACE_ROOT"] = str(ROOT)
        env["VJBLOG_ARTIFACT_MANIFEST"] = str(artifacts / "artifact-manifest.json")
        if root is None:
            raise RuntimeError("native artifact startup requires a ReleaseFast VJ producer")
        return ["bash", "-c", 'npm --prefix "$1" run build:api && make check-vjblog-native-artifact-startup', "ga-module", str(package_root)], env
    if module.executor == "route-boundary":
        package_root = prepare_vjblog_copy(work_root)
        artifacts = work_root / "artifacts"
        env["VJBLOG_API_BINARY"] = str(artifacts / "api")
        env["VJBLOG_MIGRATE_BINARY"] = str(artifacts / "migrate")
        env["VJBLOG_PACKAGE_ROOT"] = str(package_root)
        env["VJ_WORKSPACE_ROOT"] = str(ROOT)
        return ["bash", "-c",
                'npm --prefix "$1" run build:api && make check-vjblog-route-boundary-reason',
                "ga-module", str(package_root)], env
    if module.executor == "react-client":
        client = prepare_client_copy(work_root)
        client = client / "client"
        check = module.executor_args[0]
        script = ('cd "$1" && npm ci --no-audit --no-fund --fetch-timeout=5000 --fetch-retries=0 && '
                  'case "$2" in '
                  'api-contract) npm run check:api-contract ;; '
                  'runtime-config) npm run check:runtime-config ;; '
                  'build) npm run build ;; '
                  '*) echo "unknown React client check: $2" >&2; exit 2 ;; '
                  'esac')
        return ["bash", "-c", script, "ga-module", str(client), check], env
    if module.executor == "service-correctness":
        if root is None or evidence is None:
            raise RuntimeError("service correctness requires a ReleaseFast producer and private evidence directory")
        lane, workload = module.executor_args
        return [sys.executable, str(ROOT / "scripts/checks/product/check_vj_service_correctness.py"),
                str(root / "bin/vj"), "--evidence", str(evidence / "service-correctness"),
                "--lanes", lane, "--workloads", workload], env
    if module.executor == "service-correctness-equivalence":
        if root is None or evidence is None:
            raise RuntimeError("service correctness comparison requires a ReleaseFast producer and private evidence")
        command = [sys.executable, str(ROOT / "scripts/checks/product/compare_vj_service_correctness_modules.py"),
                   "--evidence", str(evidence / "service-correctness-equivalence")]
        for lane in ("source", "program", "aot"):
            for workload in ("express", "blog"):
                module_id = f"service-correctness-{lane}-{workload}"
                receipt = current_service_module_receipt(module_id, root)
                command.extend([f"--{lane}-{workload}", str(receipt)])
        return command, env
    if module.executor != "make" or module.make_target is None:
        raise RuntimeError(f"GA module has no supported execution contract: {module_id}")
    return ["make", module.make_target], env


def current_service_module_receipt(module_id: str, root: Path) -> Path:
    identity, producer = module_identity(module_id, root)
    fingerprint = module_fingerprint(module_id)
    receipt = receipt_path(module_id, identity, producer, fingerprint)
    if not receipt_is_current(module_id, identity, producer):
        raise RuntimeError(f"service equivalence requires a current accepted module receipt: {module_id}")
    return receipt


def run_selected_module(
    module_id: str, root: Path | None, *, force: bool
) -> tuple[int, int, list[str], list[str]]:
    with module_lock(module_id):
        print(f"== GA module {module_id} ==", flush=True)
        identity, producer = module_identity(module_id, root)
        missing = [dependency for dependency in MODULE_MAP[module_id].depends_on
                   if not receipt_is_current(dependency, *module_identity(dependency, root))]
        if missing:
            print(f"GA module blocked by unaccepted dependencies: {', '.join(missing)}", file=sys.stderr)
            return 0, 0, [], [module_id]

        was_current = receipt_is_current(module_id, identity, producer)
        if not force and was_current:
            print(f"GA module already accepted: {module_id} for {identity}", flush=True)
            return 0, 1, [], []

        passed, _ = run_module(module_id, root)
        if not passed:
            print(f"GA module failed: {module_id}", file=sys.stderr)
            return 0, 0, [module_id], []

        if was_current:
            print(f"GA module receipt refreshed: {module_id} for {identity}", flush=True)
        else:
            print(f"GA module +1: {module_id} for {identity}", flush=True)
        return 1, 0, [], []


def run_module(module_id: str, root: Path | None) -> tuple[bool, Path]:
    fingerprint = module_fingerprint(module_id)
    runtime_root = root if module_id in RUNTIME_MODULES else None
    identity, producer = module_identity(module_id, root)
    run_id = f"{time.strftime('%Y%m%dT%H%M%S', time.gmtime())}-{time.time_ns() % 1_000_000_000:09d}"
    evidence = EVIDENCE / "runs" / identity.replace("/", "--") / (producer or "no-runtime-producer") / f"{run_id}-{module_id}"
    evidence.mkdir(parents=True, exist_ok=False)
    log_path = evidence / "module.log"
    work_root: Path | None = None
    command: list[str] = []
    completed = subprocess.CompletedProcess(command, 127)
    passed = False
    cleanup_error: OSError | None = None
    isolated_ports: dict[str, int] = {}
    try:
        work_root = Path(tempfile.mkdtemp(prefix=f"vjblog-ga-{module_id}-"))
        with module_port_leases(module_id) as isolated_ports:
            command, env = command_for(module_id, work_root, runtime_root, evidence, isolated_ports)
            with log_path.open("wb") as log:
                completed = subprocess.run(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)
        output = log_path.read_text(errors="replace")
        sys.stdout.write(output)
        if output and not output.endswith("\n"):
            sys.stdout.write("\n")
        passed = completed.returncode == 0
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        with log_path.open("a") as log:
            log.write(f"runner error: {type(error).__name__}: {error}\n")
        print(f"GA module {module_id} setup or execution failed: {error}", file=sys.stderr)
        passed = False
    finally:
        if work_root is not None:
            try:
                shutil.rmtree(work_root)
            except OSError as error:
                cleanup_error = error
                passed = False
                with log_path.open("a") as log:
                    log.write(f"scratch cleanup error: {type(error).__name__}: {error}\n")
                print(f"GA module {module_id} scratch cleanup failed: {error}", file=sys.stderr)
    result = {
        "schema": "vjblog-ga-module-result/v1",
        "runnerContractVersion": RUNNER_CONTRACT_VERSION,
        "module": module_id,
        "description": MODULE_MAP[module_id].description,
        "status": "passed" if passed else "failed",
        "exitCode": 1 if cleanup_error else completed.returncode,
        "scratchCleanup": "failed" if cleanup_error else "complete",
        "environmentPolicy": "private-empty-env-file-module-local-home-tmp-cache-and-leased-ports",
        "isolatedPorts": isolated_ports,
        "targetIdentity": identity,
        "producerSha256": producer,
        "moduleSourceFingerprint": fingerprint,
        "command": command,
        "log": str(log_path),
        "completedUtc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
    }
    write_json_atomic(evidence / "result.json", result)
    if passed:
        receipt = receipt_path(module_id, identity, producer, fingerprint)
        write_json_atomic(receipt, {**result, "evidence": str(evidence)})
    else:
        print(f"module failure evidence retained: {evidence}", file=sys.stderr)
    return passed, evidence


def module_lock_path(module_id: str) -> Path:
    return git_common_dir() / f"vjblog-ga-module-{module_id}.lock"


@contextmanager
def module_lock(module_id: str):
    """Serialize duplicate invocations of one acceptance boundary."""
    path = module_lock_path(module_id)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        yield


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--list", action="store_true", help="list the isolated GA acceptance modules")
    group.add_argument("--status", action="store_true", help="show current producer module progress")
    group.add_argument("--module", choices=tuple(MODULE_MAP), help="run one acceptance module")
    parser.add_argument("--force", action="store_true", help="rerun the selected module even when its receipt is current")
    args = parser.parse_args()
    if args.list:
        for module in MODULES:
            print(f"{module.module_id}\t{module.description}")
        return 0
    if args.module is None and not args.status:
        parser.error("--module is required; run exactly one GA acceptance module per invocation")
    return run_catalog(args)


def run_catalog(args: argparse.Namespace) -> int:
    # Each invocation consumes one selected module and the caller's exact
    # immutable producer. Module checks never build or mutate shared products.
    needs_runtime = args.status or bool(args.module and args.module in RUNTIME_MODULES)
    if args.status:
        try:
            root = artifact_root(build=False)
        except RuntimeError:
            root = None
        identity, producer = target_identity(root)
        accepted = accepted_modules(root)
        pending = [module.module_id for module in MODULES if module.module_id not in accepted]
        print(
            f"VJBlog GA module receipts for target {identity}, "
            f"producer {producer or 'not available'} (source-only receipts use source identity)"
        )
        for module_id in accepted:
            print(f"accepted\t{module_id}")
        if pending:
            for module_id in pending:
                print(f"pending\t{module_id}")
        return 0
    if needs_runtime:
        root = artifact_root(build=False)
    else:
        try:
            root = artifact_root(build=False)
        except RuntimeError:
            root = None
    executed, already_accepted, failed, blocked = run_selected_module(args.module, root, force=args.force)
    state = "blocked" if blocked else "failed" if failed else "already accepted" if already_accepted else "accepted"
    print(f"GA module {args.module}: {state}")
    if failed:
        print(f"failed modules: {', '.join(failed)}", file=sys.stderr)
    if blocked:
        print(f"blocked modules: {', '.join(blocked)}", file=sys.stderr)
    return 1 if failed or blocked else 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"vjblog GA module runner: {error}", file=sys.stderr)
        raise SystemExit(1)
