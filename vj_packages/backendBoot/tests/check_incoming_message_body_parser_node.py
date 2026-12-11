"""Compare Express and VJ parser ordering on a staged Node TCP request."""

import argparse
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = Path(__file__).with_name("incomingMessageBodyParserNodeService.vj")
CONSUMER = Path(__file__).with_name("check_incoming_message_body_parser_node.cjs")
EXPECTED_EVENTS = [
    "request:first-chunk",
    "request:final-bytes",
    "request:end",
    "parser:verify",
    "route:handler",
    "response:finish",
]
EVENT = re.compile(r"^EVENT\|(express|vj)\|round=(\d+)\|(.+)$")


def package_versions(reference_root, records):
    package_root = reference_root / "node_modules"
    names = ("express", "router", "path-to-regexp", "body-parser", "raw-body", "finalhandler", "iconv-lite")
    expected = {
        "express": "5.3.0",
        "router": "2.3.0",
        "path-to-regexp": "8.4.2",
        "body-parser": "2.4.0",
        "raw-body": "3.0.2",
        "finalhandler": "2.1.1",
        "iconv-lite": "0.7.3",
    }
    versions = {}
    failures = []
    for name in names:
        package_file = package_root / name / "package.json"
        try:
            version = json.loads(package_file.read_text())["version"]
        except Exception as error:
            version = None
            failures.append(f"{name}: {error!r}")
        versions[name] = version
        records.append(f"package {name}: {version!r} ({package_file})")
    if versions != expected:
        failures.append(f"expected versions {expected!r}; got {versions!r}")
    if failures:
        records.extend(f"version preflight failure: {failure}" for failure in failures)
        raise AssertionError("pinned package version preflight failed: " + "; ".join(failures))
    return versions


def command_output(command, records, cwd):
    result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, check=False)
    records.append(f"$ {' '.join(command)}\nexit_code={result.returncode}")
    records.append(f"stdout:\n{result.stdout}")
    records.append(f"stderr:\n{result.stderr}")
    if result.returncode != 0:
        raise RuntimeError(f"preflight command failed ({result.returncode}): {' '.join(command)}")
    return result.stdout.strip()


def check_events(output, mode):
    events = {(lane, round_number): [] for lane in ("express", "vj") for round_number in range(1, 4)}
    for line in output.splitlines():
        match = EVENT.match(line.strip())
        if match:
            lane, round_number, event = match.groups()
            events[(lane, int(round_number))].append(event)
    for key, actual in events.items():
        if actual != EXPECTED_EVENTS:
            raise AssertionError(
                f"{mode} {key[0]} round {key[1]} event order differs: "
                f"expected {EXPECTED_EVENTS!r}; got {actual!r}"
            )
    return events


def run_mode(args, mode, environment):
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
            cwd=args.repository.resolve(),
            env=environment,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=90,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        def captured_text(value):
            if value is None:
                return ""
            return value.decode("utf-8", errors="replace") if isinstance(value, bytes) else value

        stdout_log.write_text(captured_text(error.stdout))
        stderr_log.write_text(captured_text(error.stderr))
        raise
    stdout_log.write_text(result.stdout)
    stderr_log.write_text(result.stderr)
    if result.returncode != 0:
        raise AssertionError(
            f"{mode} Node consumer failed with exit {result.returncode}; "
            f"see {stdout_log.name} and {stderr_log.name}"
        )
    events = check_events(result.stdout, mode)
    return {
        "command": command,
        "exit_code": result.returncode,
        "stdout_log": stdout_log.name,
        "stderr_log": stderr_log.name,
        "rounds_per_lane": 3,
        "events_per_round": EXPECTED_EVENTS,
        "express_events_match": all(events[("express", round_number)] == EXPECTED_EVENTS
                                     for round_number in range(1, 4)),
        "vj_events_match": all(events[("vj", round_number)] == EXPECTED_EVENTS
                               for round_number in range(1, 4)),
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
    args.evidence.mkdir(parents=True, exist_ok=True)
    args.vjp = args.evidence / "incomingMessageBodyParserNodeService.vjp"

    manifest = {
        "status": "running",
        "owner": "backendBoot body parser and Node adapter contract",
        "target": {"os": platform.platform(), "machine": platform.machine()},
        "versions": {},
        "first_party_sources": [
            {
                "project": "Express",
                "version": "5.x",
                "url": "https://expressjs.com/en/5x/api.html#express.json",
                "symbols": ["express.json"],
            },
            {
                "project": "body-parser",
                "version": "2.4.0",
                "file": "lib/read.js",
                "url": "https://github.com/expressjs/body-parser/blob/v2.4.0/lib/read.js",
                "symbols": ["read", "getBody callback", "verify", "parse", "next"],
            },
            {
                "project": "body-parser",
                "version": "2.4.0",
                "file": "lib/types/json.js",
                "url": "https://github.com/expressjs/body-parser/blob/v2.4.0/lib/types/json.js",
                "symbols": ["json", "read"],
            },
            {
                "project": "raw-body",
                "version": "3.0.2",
                "file": "index.js",
                "url": "https://github.com/stream-utils/raw-body/blob/v3.0.2/index.js",
                "symbols": ["readStream", "onData", "onEnd", "done", "cleanup"],
            },
            {
                "project": "Node.js",
                "version": "26.13.0",
                "file": "doc/api/http.md",
                "url": "https://nodejs.org/download/release/v26.13.0/docs/api/http.html#class-httpincomingmessage",
                "symbols": ["IncomingMessage", "end", "complete"],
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
                "file": "lib/internal/streams/readable.js",
                "url": "https://github.com/nodejs/node/blob/v26.13.0/lib/internal/streams/readable.js",
                "symbols": ["Readable.prototype.read", "onEofChunk", "endReadable"],
            },
        ],
        "repository_head": None,
        "budget": {
            "source_compile": 1,
            "vjp_build": 1,
            "consumer_runs": "one source and one VJP process; 3 staged uploads per lane in each process",
            "failure_directed_retries": 2,
        },
        "inputs": [
            "incomingMessageBodyParserNodeService.vj",
            "check_incoming_message_body_parser_node.cjs",
            "pinned Express package tree",
            "current Node adapter and native addon",
        ],
        "retirement": "retain fixture, generated VJP, raw logs, manifest, and result; stop only temporary TCP listeners/processes",
        "preflight_log": "preflight.log",
        "windows_tests": 0,
        "runs": {},
    }
    preflight_records = []
    try:
        (args.evidence / "inputs").mkdir(exist_ok=True)
        for source in (FIXTURE, CONSUMER, Path(__file__).resolve()):
            shutil.copy2(source, args.evidence / "inputs" / source.name)

        manifest["target"]["node"] = command_output(["node", "--version"], preflight_records, args.repository)
        manifest["target"]["runtime"] = command_output(
            [str(args.runtime), "--version"], preflight_records, args.repository
        )
        manifest["versions"] = package_versions(args.reference, preflight_records)
        manifest["repository_head"] = command_output(
            ["git", "rev-parse", "HEAD"], preflight_records, args.repository
        )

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
        manifest["vjp"] = str(args.vjp.relative_to(args.evidence))
        manifest["runs"]["source"] = run_mode(args, "source", environment)
        manifest["runs"]["vjp"] = run_mode(args, "vjp", environment)
        manifest["status"] = "passed"
        manifest["finding"] = (
            "Express, source, and VJP preserve staged request completion ordering: "
            "final request bytes, request end, parser verify, downstream route, response finish."
        )
    except Exception as error:
        manifest["status"] = "failed"
        manifest["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "preflight.log").write_text("\n\n".join(preflight_records) + "\n")
        (args.evidence / "run-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("PASS: staged parser ordering matched Express in source and VJP (3 rounds per lane)")


if __name__ == "__main__":
    main()
