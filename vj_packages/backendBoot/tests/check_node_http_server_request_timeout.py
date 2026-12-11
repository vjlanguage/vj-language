"""Compare incomplete request body timeouts with Express on Node's TCP server."""

import argparse
import filecmp
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = Path(__file__).with_name("nodeRequestTimeoutService.vj")
CONSUMER = Path(__file__).with_name("check_node_http_server_request_timeout.cjs")
EXPECTED_VERSIONS = {
    "express": "5.3.0",
    "router": "2.3.0",
    "path-to-regexp": "8.4.2",
}


def validate_target():
    current_os = platform.system()
    machine = platform.machine().lower()
    if current_os != "Darwin" or machine not in {"arm64", "aarch64"}:
        raise RuntimeError(
            "requestTimeout qualification requires native ARM64 macOS; "
            f"found {current_os}/{platform.machine()}"
        )


def require_fresh_evidence(path):
    outputs = (
        "inputs",
        "run-manifest.json",
        "preflight.log",
        "vjp-build.log",
        "source.stdout.log",
        "source.stderr.log",
        "vjp.stdout.log",
        "vjp.stderr.log",
        "nodeRequestTimeoutService.vjp",
    )
    existing = [name for name in outputs if (path / name).exists()]
    if existing:
        raise FileExistsError(f"evidence directory contains previous run outputs: {existing!r}")


def command_output(command, records, cwd):
    result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, check=False)
    records.append(
        f"$ {' '.join(command)}\nexit_code={result.returncode}\n"
        f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
    )
    if result.returncode != 0:
        raise RuntimeError(f"preflight failed ({result.returncode}): {' '.join(command)}")
    return result.stdout.strip()


def package_versions(reference_root, records):
    versions = {}
    package_root = reference_root / "node_modules"
    for name, expected in EXPECTED_VERSIONS.items():
        package_file = package_root / name / "package.json"
        version = json.loads(package_file.read_text())["version"]
        versions[name] = version
        records.append(f"package {name}: {version} ({package_file})")
        if version != expected:
            raise AssertionError(f"{name} must be pinned to {expected}, found {version}")
    return versions


def run_lane(args, mode, environment):
    stdout_log = args.evidence / f"{mode}.stdout.log"
    stderr_log = args.evidence / f"{mode}.stderr.log"
    command = [
        "node",
        str(CONSUMER.resolve()),
        mode,
        str(args.addon),
        str(FIXTURE.resolve()),
        str(args.vjp),
        str(args.runtime),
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
        stdout_log.write_text(error.stdout or "")
        stderr_log.write_text(error.stderr or "")
        raise
    stdout_log.write_text(result.stdout)
    stderr_log.write_text(result.stderr)
    if result.returncode != 0:
        raise AssertionError(
            f"{mode} requestTimeout consumer failed with exit {result.returncode}; "
            f"see {stdout_log} and {stderr_log}"
        )
    output = json.loads(result.stdout)
    if output.get("mode") != mode or output.get("serverBehaviorMismatches") != 0:
        raise AssertionError(f"{mode} returned incomplete evidence: {output!r}")
    if output.get("pairedComparisons") != 5 or output.get("listenerProbes") != 10:
        raise AssertionError(f"{mode} did not complete the planned matrix: {output!r}")
    if (output.get("bodyTaskErrorIdentityComparisons") != 5 or
            output.get("bodyTaskErrorIdentityDifferences") != 0):
        raise AssertionError(f"{mode} did not preserve every original Node request Error: {output!r}")
    return {
        "command": command,
        "exitCode": result.returncode,
        "stdout": stdout_log.name,
        "stderr": stderr_log.name,
        "pairedComparisons": output["pairedComparisons"],
        "listenerProbes": output["listenerProbes"],
        "serverBehaviorMismatches": output["serverBehaviorMismatches"],
        "bodyTaskErrorIdentityComparisons": output["bodyTaskErrorIdentityComparisons"],
        "bodyTaskErrorIdentityDifferences": output["bodyTaskErrorIdentityDifferences"],
        "probeResults": output["probes"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("addon", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--repository", type=Path, default=ROOT)
    parser.add_argument("--reuse-vjp", type=Path)
    parser.add_argument("--reuse-vjp-source", type=Path)
    args = parser.parse_args()
    args.repository = args.repository.resolve()
    args.runtime = args.runtime.resolve()
    args.addon = args.addon.resolve()
    args.reference = args.reference.resolve()
    args.evidence = args.evidence.resolve()
    if args.reuse_vjp is not None:
        args.reuse_vjp = args.reuse_vjp.resolve()
    if args.reuse_vjp_source is not None:
        args.reuse_vjp_source = args.reuse_vjp_source.resolve()
    if (args.reuse_vjp is None) != (args.reuse_vjp_source is None):
        raise ValueError("--reuse-vjp and --reuse-vjp-source must be provided together")
    validate_target()
    require_fresh_evidence(args.evidence)
    args.evidence.mkdir(parents=True, exist_ok=True)
    args.vjp = args.evidence / "nodeRequestTimeoutService.vjp"

    manifest = {
        "objective": "Compare backendBoot request body Task rejection identity with Node async iteration on Node 26.13.0",
        "status": "running",
        "owner": [
            "vj_packages/backendBoot/node/index.cjs#createHost.liveApp.listen",
            "vj_packages/backendBoot/node/index.cjs#live request body lifecycle",
            "engine/cpp/src/http_transport.cpp::HttpTransportRequestBodyStream::abort",
            "engine/cpp/include/vj/component_http_job_coordinator.hpp::settle_request_body_reads",
            "engine/cpp/include/vj/component_service_task.hpp::ComponentServiceTask::reject_value",
            "engine/cpp/src/node_vj_host.cpp::host_abort_live_request_body",
            "Node.js v26.13.0 lib/internal/streams/readable.js async iterator",
            "Node.js v26.13.0 src/node_http_parser.cc#ConnectionsList::Expired",
            "Node.js v26.13.0 lib/_http_server.js#checkConnections",
            "Node.js v26.13.0 lib/_http_server.js#onRequestTimeout",
            "Express 5.3.0 lib/application.js#app.listen",
        ],
        "target": {
            "os": platform.platform(),
            "architecture": platform.machine(),
            "windowsRuns": 0,
            "node": None,
            "runtimeBinary": str(args.runtime),
            "runtimeVersion": None,
            "nodeAddon": str(args.addon),
            "profile": "ReleaseFast+LLVM",
        },
        "versions": {},
        "budget": {
            "fixtureVjpBuilds": 1,
            "sourceProcesses": 1,
            "vjpProcesses": 1,
            "scenarios": 2,
            "repetitionsPerScenarioAndMode": 2,
            "acceptedListenerProbes": 20,
            "matrixAttempts": 1,
            "focusedReproductions": 0,
            "acceptedMatrices": 1,
            "instrumentedDiagnostics": 0,
            "consumerTimeoutSeconds": 90,
        },
        "failurePredicate": (
            "Any source/VJP difference from Node/Express in raw response bytes, request dispatch, body Task "
            "terminal state, strict identity with the original IncomingMessage Error, its name/code/message, "
            "Node request/response/socket events, ERR_HTTP_REQUEST_TIMEOUT, accepted socket closure, "
            "server close, or timeout bound fails the requestTimeout Task rejection gate."
        ),
        "inputs": [
            str(FIXTURE),
            str(CONSUMER),
            str(Path(__file__).resolve()),
            "Node.js 26.13.0",
            "pinned Express dependency tree",
            "native ARM64 ReleaseFast+LLVM VJ runtime and Node-API addon",
        ],
        "retirement": "retain fixture, CJS consumer, VJP, logs, manifest, and result; close all listeners and hosts",
        "firstPartySources": [
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "doc/api/http.md",
                "url": "https://nodejs.org/docs/v26.13.0/api/http.html#serverrequesttimeout",
                "symbols": ["server.requestTimeout", "server.headersTimeout"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "lib/internal/streams/readable.js",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/lib/internal/streams/readable.js",
                "symbols": ["Readable.prototype[Symbol.asyncIterator]", "createReadableStreamAsyncIterator"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "src/node_http_parser.cc",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/src/node_http_parser.cc",
                "symbols": ["Parser::on_message_begin", "Parser::on_headers_complete", "ConnectionsList::Expired"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "lib/_http_server.js",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/lib/_http_server.js",
                "symbols": ["checkConnections", "onRequestTimeout", "socketOnError", "parserOnIncoming"],
            },
            {
                "project": "Express",
                "version": "5.3.0",
                "file": "lib/application.js",
                "url": "https://github.com/expressjs/express/blob/v5.3.0/lib/application.js",
                "symbols": ["app.listen"],
            },
            {
                "project": "Express",
                "version": "5.x",
                "file": "API documentation",
                "url": "https://expressjs.com/en/5x/api.html#app.listen",
                "symbols": ["app.listen"],
            },
        ],
        "runs": {},
    }
    if args.reuse_vjp is not None:
        manifest["vjpReuse"] = {
            "artifact": str(args.reuse_vjp),
            "sourceFixture": str(args.reuse_vjp_source),
        }

    records = []
    try:
        (args.evidence / "inputs").mkdir()
        for source in (FIXTURE, CONSUMER, Path(__file__).resolve()):
            shutil.copy2(source, args.evidence / "inputs" / source.name)
        manifest["target"]["node"] = command_output(["node", "--version"], records, args.repository)
        manifest["target"]["runtimeVersion"] = command_output([str(args.runtime), "--version"], records, args.repository)
        manifest["versions"] = package_versions(args.reference, records)
        records.append(f"git revision: {subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=args.repository, text=True).strip()}")
        environment = dict(
            os.environ,
            VJ_REPOSITORY_ROOT=str(args.repository),
            VJ_ENV_FILE=os.devnull,
            VJ_DISABLE_INSTALLED_PACKAGES="1",
            VJ_RUN_USE_ADJACENT_ARTIFACT="0",
            VJ_STDLIB_PATH=str(args.repository / "engine/vj/rust/std"),
        )
        with (args.evidence / "vjp-build.log").open("w") as output:
            if args.reuse_vjp is not None:
                if not args.reuse_vjp.is_file() or not args.reuse_vjp_source.is_file():
                    raise FileNotFoundError("reused VJP artifact and source fixture must exist")
                if not filecmp.cmp(FIXTURE, args.reuse_vjp_source, shallow=False):
                    raise AssertionError("reused VJP was built from a different requestTimeout fixture")
                shutil.copy2(args.reuse_vjp, args.vjp)
                reused_manifest = Path(f"{args.reuse_vjp}.manifest")
                if reused_manifest.is_file():
                    shutil.copy2(reused_manifest, Path(f"{args.vjp}.manifest"))
                output.write(
                    f"Reused checked VJP: {args.reuse_vjp}\n"
                    f"Fixture byte comparison passed: {args.reuse_vjp_source}\n"
                )
            else:
                subprocess.run(
                    [str(args.runtime), "build", "--no-env", str(FIXTURE), "-o", str(args.vjp)],
                    cwd=args.repository,
                    env=environment,
                    stdout=output,
                    stderr=subprocess.STDOUT,
                    check=True,
                    timeout=120,
                )
        manifest["vjp"] = str(args.vjp)
        manifest["runs"]["source"] = run_lane(args, "source", environment)
        manifest["runs"]["vjp"] = run_lane(args, "vjp", environment)
        body_task_error_identity_differences = sum(
            run["bodyTaskErrorIdentityDifferences"] for run in manifest["runs"].values()
        )
        manifest["status"] = "passed" if body_task_error_identity_differences == 0 else "partial"
        manifest["result"] = {
            "sourcePairedComparisons": manifest["runs"]["source"]["pairedComparisons"],
            "vjpPairedComparisons": manifest["runs"]["vjp"]["pairedComparisons"],
            "acceptedListenerProbes": (
                manifest["runs"]["source"]["listenerProbes"] +
                manifest["runs"]["vjp"]["listenerProbes"]
            ),
            "serverBehaviorMismatches": sum(
                run["serverBehaviorMismatches"] for run in manifest["runs"].values()
            ),
            "bodyTaskErrorIdentityComparisons": sum(
                run["bodyTaskErrorIdentityComparisons"] for run in manifest["runs"].values()
            ),
            "bodyTaskErrorIdentityDifferences": body_task_error_identity_differences,
        }
    except Exception as error:
        manifest["status"] = "failed"
        manifest["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "preflight.log").write_text("\n\n".join(records) + "\n")
        (args.evidence / "run-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")

    print(
        "PASS: Node requestTimeout wire/lifecycle behavior and original body Task Error identity "
        "matched in source and VJP; "
        f"{manifest['result']['bodyTaskErrorIdentityComparisons']} identity comparisons passed"
    )


if __name__ == "__main__":
    main()
