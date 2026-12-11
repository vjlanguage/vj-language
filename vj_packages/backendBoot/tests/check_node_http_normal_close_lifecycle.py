"""Compare normal request, response, and accepted TCP socket closure with Express."""

import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = Path(__file__).with_name("nodeCallableAppFactory.vj")
CONSUMER = Path(__file__).with_name("check_node_http_normal_close_lifecycle.cjs")
EXPECTED_VERSIONS = {
    "express": "5.3.0",
    "router": "2.3.0",
    "path-to-regexp": "8.4.2",
    "body-parser": "2.4.0",
    "raw-body": "3.0.2",
    "finalhandler": "2.1.1",
    "iconv-lite": "0.7.3",
}


def validate_target():
    current_os = platform.system()
    machine = platform.machine().lower()
    if current_os != "Darwin" or machine not in {"arm64", "aarch64"}:
        raise RuntimeError(
            "normal-close qualification requires native ARM64 macOS; "
            f"found {current_os}/{platform.machine()}"
        )


def require_fresh_evidence(path):
    attempt_outputs = (
        "inputs",
        "run-manifest.json",
        "preflight.log",
        "vjp-build.log",
        "source.stdout.log",
        "source.stderr.log",
        "vjp.stdout.log",
        "vjp.stderr.log",
        "nodeCallableAppFactory.vjp",
    )
    existing = [name for name in attempt_outputs if (path / name).exists()]
    if existing:
        raise FileExistsError(
            f"evidence directory already contains attempt outputs {existing!r}; "
            "choose a fresh directory to preserve prior evidence"
        )


def package_versions(reference_root, records):
    versions = {}
    for name in EXPECTED_VERSIONS:
        package_file = reference_root / "node_modules" / name / "package.json"
        versions[name] = json.loads(package_file.read_text())["version"]
        records.append(f"package {name}: {versions[name]} ({package_file})")
    if versions != EXPECTED_VERSIONS:
        raise AssertionError(f"pinned package versions differ: expected {EXPECTED_VERSIONS!r}; got {versions!r}")
    return versions


def command_output(command, records, cwd):
    result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, check=False)
    records.append(f"$ {' '.join(command)}\nexit_code={result.returncode}\nstdout:\n{result.stdout}\nstderr:\n{result.stderr}")
    if result.returncode != 0:
        raise RuntimeError(f"preflight failed ({result.returncode}): {' '.join(command)}")
    return result.stdout.strip()


def run_lane(args, mode, environment):
    stdout_log = args.evidence / f"{mode}.stdout.log"
    stderr_log = args.evidence / f"{mode}.stderr.log"
    command = [
        "node", str(CONSUMER.resolve()), mode, str(args.addon.resolve()),
        str(FIXTURE.resolve()), str(args.vjp.resolve()), str(args.runtime.resolve()),
        str(args.reference.resolve()),
    ]
    try:
        result = subprocess.run(
            command,
            cwd=args.repository,
            env=environment,
            capture_output=True,
            text=True,
            timeout=90,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        def as_text(value):
            if value is None:
                return ""
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value

        stdout_log.write_text(as_text(error.stdout))
        stderr_log.write_text(as_text(error.stderr))
        raise
    stdout_log.write_text(result.stdout)
    stderr_log.write_text(result.stderr)
    if result.returncode != 0:
        raise AssertionError(f"{mode} consumer failed with exit {result.returncode}; see {stdout_log} and {stderr_log}")
    output = json.loads(result.stdout)
    if output.get("status") != "passed" or len(output.get("rounds", [])) != 3:
        raise AssertionError(f"{mode} consumer produced incomplete evidence: {output!r}")
    return {
        "command": command,
        "exit_code": result.returncode,
        "stdout_log": stdout_log.name,
        "stderr_log": stderr_log.name,
        "rounds": len(output["rounds"]),
        "all_response_comparisons_passed": all(item["responseMatchesExpress"] for item in output["rounds"]),
        "all_per_object_lifecycle_comparisons_passed": all(item["perObjectLifecycleMatches"] for item in output["rounds"]),
        "cross_object_event_interleaving_compared": output["crossObjectEventInterleavingCompared"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("addon", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--repository", type=Path, default=ROOT)
    args = parser.parse_args()
    args.repository = args.repository.resolve()
    args.runtime = args.runtime.resolve()
    args.addon = args.addon.resolve()
    args.reference = args.reference.resolve()
    args.evidence = args.evidence.resolve()
    validate_target()
    require_fresh_evidence(args.evidence)
    args.evidence.mkdir(parents=True, exist_ok=True)
    args.vjp = args.evidence / "nodeCallableAppFactory.vjp"

    manifest = {
        "status": "running",
        "owner": "backendBoot HTTP-1 request/connection close contract",
        "independent_review": {
            "status": "passed",
            "scope": "CJS consumer and run plan validity; read-only; no tests run by reviewer",
            "findings": 0,
        },
        "target": {"os": platform.platform(), "machine": platform.machine(), "windows_runs": 0},
        "versions": {},
        "repository_head": None,
        "budget": {
            "fixture_vjp_builds": 1,
            "source_processes": 1,
            "vjp_processes": 1,
            "rounds_per_lane": 3,
            "tcp_connections_per_lane": 3,
            "timeouts_seconds": {"consumer": 90, "per_lifecycle": 5},
        },
        "failure_predicate": (
            "Any Express/source/VJP response status, ordered raw headers, or body bytes differ; "
            "request end/close completion, response finish/close completion, accepted socket close, "
            "socket identity, or close error state differs or times out. Cross-object event ordering is recorded only."
        ),
        "inputs": [
            "nodeCallableAppFactory.vj",
            "check_node_http_normal_close_lifecycle.cjs",
            "pinned Express dependency tree",
            "current ReleaseFast Node-API addon and runtime",
        ],
        "retirement": "retain fixture copy, generated VJP, logs, manifest, and result; close temporary listeners and processes",
        "first_party_sources": [
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "doc/api/http.md",
                "url": "https://nodejs.org/download/release/v26.13.0/docs/api/http.html#class-httpincomingmessage",
                "symbols": ["IncomingMessage 'close'", "IncomingMessage.complete", "IncomingMessage.socket"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "doc/api/http.md",
                "url": "https://nodejs.org/download/release/v26.13.0/docs/api/http.html#class-httpserverresponse",
                "symbols": ["ServerResponse 'close'", "ServerResponse 'finish'", "ServerResponse.writableFinished", "ServerResponse.socket"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "doc/api/net.md",
                "url": "https://nodejs.org/download/release/v26.13.0/docs/api/net.html#event-close_1",
                "symbols": ["net.Socket 'close'", "hadError"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "lib/_http_incoming.js",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/lib/_http_incoming.js",
                "symbols": ["IncomingMessage", "IncomingMessage.prototype._read", "IncomingMessage.prototype._destroy"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "lib/_http_server.js",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/lib/_http_server.js",
                "symbols": ["ServerResponse", "onServerResponseClose", "ServerResponse.prototype.assignSocket"],
            },
            {
                "project": "Express",
                "version": "5.3.0",
                "file": "lib/application.js",
                "url": "https://github.com/expressjs/express/blob/v5.3.0/lib/application.js",
                "symbols": ["app.handle", "app.listen"],
            },
        ],
        "runs": {},
    }
    records = []
    try:
        (args.evidence / "inputs").mkdir(exist_ok=True)
        for source in (FIXTURE, CONSUMER, Path(__file__).resolve()):
            shutil.copy2(source, args.evidence / "inputs" / source.name)
        manifest["target"]["node"] = command_output(["node", "--version"], records, args.repository)
        manifest["target"]["runtime"] = command_output([str(args.runtime), "--version"], records, args.repository)
        manifest["versions"] = package_versions(args.reference, records)
        manifest["repository_head"] = command_output(["git", "rev-parse", "HEAD"], records, args.repository)
        environment = dict(
            os.environ,
            VJ_REPOSITORY_ROOT=str(args.repository),
            VJ_ENV_FILE=os.devnull,
            VJ_DISABLE_INSTALLED_PACKAGES="1",
            VJ_RUN_USE_ADJACENT_ARTIFACT="0",
            VJ_STDLIB_PATH=str(args.repository / "engine/vj/rust/std"),
        )
        with (args.evidence / "vjp-build.log").open("w") as output:
            subprocess.run(
                [str(args.runtime), "build", "--no-env", str(FIXTURE), "-o", str(args.vjp)],
                cwd=args.repository,
                env=environment,
                stdout=output,
                stderr=subprocess.STDOUT,
                check=True,
                timeout=120,
            )
        manifest["vjp"] = args.vjp.name
        manifest["runs"]["source"] = run_lane(args, "source", environment)
        manifest["runs"]["vjp"] = run_lane(args, "vjp", environment)
        manifest["status"] = "passed"
        manifest["finding"] = (
            "Express, source, and VJP matched for normal request completion, response completion, "
            "accepted socket closure, exact response bytes, and close-state observations."
        )
    except Exception as error:
        manifest["status"] = "failed"
        manifest["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "preflight.log").write_text("\n\n".join(records) + "\n")
        (args.evidence / "run-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("PASS: normal request, response, and accepted socket close matched Express in source and VJP (3 rounds per lane)")


if __name__ == "__main__":
    main()
