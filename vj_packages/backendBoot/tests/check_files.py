"""Compare backendBoot file responses and on-disk ownership against Express over TCP."""

import argparse
import base64
import hashlib
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
FIXTURES = {
    "data.bin": bytes(range(256)) * 512,
    "index.html": b"<main>top</main>",
    "dir/index.html": b"<main>directory</main>",
    "landing.html": b"<main>landing</main>",
    "a+b.txt": b"plus",
    "a/b.txt": b"slash",
    "界.txt": b"utf8",
    ".hidden": b"hidden",
}
TIMESTAMP = 1700000000
TIMESTAMP_NS = TIMESTAMP * 1_000_000_000 + 789_000_000


def populate(root):
    root.mkdir()
    for name, contents in FIXTURES.items():
        target = root / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(contents)
        os.utime(target, ns=(TIMESTAMP_NS, TIMESTAMP_NS))
    private = root.parent / "private.txt"
    private.write_bytes(b"private")
    os.utime(private, ns=(TIMESTAMP_NS, TIMESTAMP_NS))
    (root / "external.txt").symlink_to(private)


def get(port, method, path, headers, fields):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
    try:
        connection.request(method, path, headers=headers)
        response = connection.getresponse()
        return {
            "status": response.status,
            "headers": {field: response.getheader(field) for field in fields},
            "body": base64.b64encode(response.read()).decode(),
        }
    finally:
        connection.close()


def summarize(response):
    contents = base64.b64decode(response["body"])
    return {
        **{key: value for key, value in response.items() if key != "body"},
        "bodyLength": len(contents),
        "bodySha256": hashlib.sha256(contents).hexdigest(),
        "bodyPreview": repr(contents[:160]),
    }


def exercise(args, root, record):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    environment = dict(os.environ, VJ_FILES_TEST_ROOT=str(root), VJ_ROUTE_TEST_PORT=str(port),
                       EXPRESS_REFERENCE_NODE_MODULES=str(args.node_modules.resolve()))
    node = subprocess.run(["node", str(HERE / "filesReference.cjs")], env=environment,
                          capture_output=True, text=True, timeout=30, check=True)
    oracle = json.loads(node.stdout)
    record["oracle"] = oracle["versions"]
    cases = [case for case in oracle["cases"] if not args.full_files_only or not case.get("range")]
    entry = HERE / "filesService.vj"
    runtime = str(args.runtime.resolve())
    if args.program:
        artifact = args.evidence / "filesService.vjp"
        build = subprocess.run([runtime, "build", "--no-env", str(entry), "-o", str(artifact)],
                               env=environment, capture_output=True, text=True, timeout=30)
        (args.evidence / "build.stdout.log").write_text(build.stdout)
        (args.evidence / "build.stderr.log").write_text(build.stderr)
        assert build.returncode == 0, build.stderr
        entry = artifact
    command = [runtime, "run", "--no-env", str(entry)]
    record["command"] = command
    log_path = args.evidence / "server.log"
    with log_path.open("w") as log:
        process = subprocess.Popen(command, env=environment, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    health = get(port, "GET", "/health", {}, [])
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                    time.sleep(0.02)
                else:
                    assert health["status"] == 200 and base64.b64decode(health["body"]) == b"ok"
                    break
            for case in cases:
                actual = get(port, case["method"], case["path"], case["requestHeaders"], oracle["fields"])
                expected = {key: case[key] for key in actual}
                identity = {key: case[key] for key in ("method", "path", "requestHeaders")}
                record["cases"].append({**identity, **summarize(actual)})
                if actual != expected:
                    record["mismatches"].append({**identity, "expected": summarize(expected), "actual": summarize(actual)})
            malformed = get(port, "GET", "/strict/%GG", {}, [])
            assert malformed["status"] == 400
            record["invalidTargetRejected"] = True
            for name, contents in FIXTURES.items():
                assert (root / name).read_bytes() == contents, name
            record["fixturesPreserved"] = True
            process.terminate()
            record["exit"] = process.wait(timeout=5)
            assert record["exit"] == 0, record["exit"]
            assert not record["mismatches"], json.dumps(record["mismatches"], indent=2)
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--node-modules", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    parser.add_argument("--full-files-only", action="store_true")
    args = parser.parse_args()
    args.evidence = args.evidence.resolve()
    args.evidence.mkdir(parents=True, exist_ok=False)
    record = {"runtime": str(args.runtime.resolve()), "program": args.program,
              "fullFilesOnly": args.full_files_only, "cases": [], "mismatches": [], "passed": False}
    try:
        with tempfile.TemporaryDirectory(prefix="backend-files-") as scratch:
            root = Path(scratch) / "public"
            populate(root)
            exercise(args, root, record)
        record["passed"] = True
    except Exception as failure:
        record["failure"] = repr(failure)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(record['cases'])} Express file cases passed over TCP")


if __name__ == "__main__":
    main()
