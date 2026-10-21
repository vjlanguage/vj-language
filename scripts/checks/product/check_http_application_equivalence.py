#!/usr/bin/env python3
"""Capture ordinary HTTP behavior; never produce performance scores."""
from __future__ import annotations

import argparse
import base64
import hashlib
import http.client
import json
from pathlib import Path
import shutil
import socket
import sys
import time
from correctness_admission import require_candidate_correctness, require_current_admission

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_vj_service_correctness import Process, Client, free_port, json_equal, write_json, strict_json, CheckFailure

ROOT = Path(__file__).resolve().parents[3]


def input_inventory(base_inputs, dependency_directories):
    paths = set(base_inputs)
    for directory in dependency_directories:
        if directory.is_symlink():
            raise RuntimeError("dependency directory symlinks are unsupported: " + str(directory))
        for path in directory.rglob("*"):
            if path.is_symlink() and path.is_dir():
                raise RuntimeError("dependency directory symlinks are unsupported: " + str(path))
            if path.is_file():
                paths.add(path)
    return {str(path): {"sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                        "symlinkTarget": str(path.readlink()) if path.is_symlink() else None}
            for path in sorted(paths)}


def basic_cases():
    yield "health", "GET", "/health", None, "application/json"
    for path in ["/api/items/a%20b", "/api/items/a%2Fb", "/api/items/%ZZ",
                 "/api/items/", "/api/items/a/b", "/health/", "/HEALTH", "/missing"]:
        yield path, "GET", path, None, "application/json"
    for method in ["POST", "PUT", "OPTIONS", "HEAD"]:
        yield method + "-health", method, "/health", None, "application/json"
    for value in [{"name": "Alice"}, {}, {"name": 42}, {"name": None},
                  {"name": {"nested": True}}, [], None, True, 42, "text"]:
        yield "echo-" + json.dumps(value), "POST", "/api/echo", json.dumps(value).encode(), "application/json"
    for body in [b"", b"{", b"{\"name\":\"a\",\"name\":\"b\"}"]:
        yield "raw-" + repr(body), "POST", "/api/echo", body, "application/json"
    yield "text-body", "POST", "/api/echo", b'{"name":"Alice"}', "text/plain"
    yield "large-body", "POST", "/api/echo", json.dumps({"name": "x" * 110000}).encode(), "application/json"
    yield "over-limit", "POST", "/api/echo", b"x" * 1048577, "application/json"
    yield "unknown-invalid-body", "POST", "/missing", b"{", "application/json"
    yield "method-invalid-body", "GET", "/api/echo", b"{", "application/json"
    for label, body in [
        ("invalid-utf8-input", b'{"name":"\xff"}'),
        ("overlong-utf8-input", b'{"name":"\xc0\xaf"}'),
        ("lone-high-surrogate", b'{"name":"\\ud800"}'),
        ("lone-low-surrogate", b'{"name":"\\udc00"}'),
        ("lone-surrogate-key", b'{"\\ud800":1}'),
        ("nonfinite-number", b'{"number":1e999}'),
        ("utf8-bom", b'\xef\xbb\xbf{"name":"Alice"}'),
        ("valid-surrogate-pair", b'{"name":"\\ud83d\\ude80"}'),
        ("literal-surrogate-escape", b'{"name":"\\\\ud800"}'),
        ("shadowed-lone-surrogate", b'{"name":"\\ud800","name":"valid"}'),
        ("shadowed-nonfinite-number", b'{"number":1e999,"number":0}'),
    ]:
        yield label, "POST", "/api/echo", body, "application/json"


def cases():
    for case in basic_cases():
        yield (*case, {})
    for method, path in [("GET", "/health"), ("POST", "/api/echo")]:
        yield "encoded-" + method, method, path, b"{}", "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-unframed", "GET", "/health", None, "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-HEAD", "HEAD", "/health", None, "application/json", {"Content-Encoding": "gzip"}
    yield "encoded-persistent", "GET", "/health", None, "application/json", {"Content-Encoding": "gzip", "Connection": "keep-alive"}
    for coding in ["", "br", "identity, identity", "identity", "\tIdEnTiTy \t"]:
        yield "coding-" + repr(coding), "POST", "/api/echo", b"{}", "application/json", {"Content-Encoding": coding}
    yield "repeated-coding", "POST", "/api/echo", b"{}", "application/json", [("Content-Encoding", "identity"), ("Content-Encoding", "identity")]


def wire_response(port, method, path, body, headers):
    """Observe actual HEAD bytes and EOF; HTTPResponse suppresses HEAD bytes."""
    wire = bytearray()
    record = {"closedAfterResponse": False}
    deadline = time.monotonic() + 10
    request = f"{method} {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
    request += "".join(f"{name}: {value}\r\n" for name, value in headers) + "\r\n"
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=10) as connection:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("raw response deadline")
            connection.settimeout(remaining)
            connection.sendall(request.encode("latin1") + (body or b""))
            while True:
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise TimeoutError("raw response deadline")
                connection.settimeout(remaining)
                chunk = connection.recv(65536)
                if not chunk:
                    record["closedAfterResponse"] = True
                    break
                wire.extend(chunk)
                if len(wire) > 2 * 1024 * 1024:
                    record["error"] = "raw response exceeds bounded capture limit"
                    break
    except OSError as error:
        record["error"] = str(error)
    record["wireBase64"] = base64.b64encode(wire).decode()
    head, separator, raw = bytes(wire).partition(b"\r\n\r\n")
    record["bodyBase64"] = base64.b64encode(raw).decode()
    try:
        if not separator:
            raise ValueError("incomplete HTTP headers")
        lines = head.decode("latin1").split("\r\n")
        record["status"] = int(lines[0].split(" ", 2)[1])
        record["headers"] = []
        for line in lines[1:]:
            name, colon, value = line.partition(":")
            if not colon:
                raise ValueError("malformed HTTP header")
            record["headers"].append((name, value.strip(" \t")))
    except (ValueError, IndexError) as error:
        record["headerError"] = str(error)
        record.setdefault("error", str(error))
    return record


def response(port, method, path, body, content_type, extra_headers):
    extra = list(extra_headers.items()) if isinstance(extra_headers, dict) else extra_headers
    headers = [("Content-Type", content_type)]
    persistent = any(name.lower() == "connection" and value == "keep-alive" for name, value in extra)
    if not any(name.lower() == "connection" for name, value in extra):
        headers.append(("Connection", "close"))
    if body is not None:
        headers.append(("Content-Length", str(len(body))))
    if method == "HEAD" or persistent:
        record = wire_response(port, method, path, body, headers + extra)
        if "status" not in record or "headers" not in record:
            return record
        raw = base64.b64decode(record["bodyBase64"])
    else:
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        try:
            conn.putrequest(method, path, skip_accept_encoding=True)
            for name, value in headers + extra:
                conn.putheader(name, value)
            conn.endheaders(body)
            reply = conn.getresponse()
            record = {"status": reply.status, "headers": reply.getheaders()}
            try:
                raw = reply.read()
            except http.client.IncompleteRead as error:
                raw = error.partial
                record["error"] = str(error)
            record["bodyBase64"] = base64.b64encode(raw).decode()
        finally:
            conn.close()
    headers = record["headers"]
    media = ", ".join(value for key, value in headers if key.lower() == "content-type").lower()
    record["contentType"] = media
    codings = [value for name, value in extra if name.lower() == "content-encoding"]
    rejected_coding = bool(codings) and (len(codings) != 1 or codings[0].strip(" \t").lower() != "identity")
    # 415 has two product meanings: identity-coding rejection (plain text) and
    # application validation (JSON). Classify it using the request cause.
    coding_rejection = record["status"] == 415 and rejected_coding
    record["codingContractValid"] = (record["status"] == 415) if rejected_coding else True
    lengths = [value for key, value in headers if key.lower() == "content-length"]
    record["validLength"] = (not raw) if method == "HEAD" else not lengths or lengths == [str(len(raw))]
    if record["status"] == 415 and coding_rejection:
        advertised = [value for key, value in headers if key.lower() == "accept-encoding"]
        record["requiredHeadersValid"] = advertised == ["identity"] and lengths == ["28"] and not any(key.lower() == "content-type" for key, value in headers)
        record["validRejectionBody"] = raw == (b"" if method == "HEAD" else b"unsupported content encoding")
        if persistent:
            connections = [value.lower() for key, value in headers if key.lower() == "connection"]
            record["requiredHeadersValid"] &= record.get("closedAfterResponse") is True and connections == ["close"]
    elif record["status"] == 415:
        record["requiredHeadersValid"] = bool(media.startswith("application/json")) and lengths == [str(len(raw))]
        record["validRejectionBody"] = True
    else:
        record["requiredHeadersValid"] = True
        record["validRejectionBody"] = True
    try:
        record["payload"] = strict_json(raw) if raw and media.startswith("application/json") else raw.decode("utf-8")
    except (CheckFailure, UnicodeError) as error:
        record["decodeError"] = str(error)
        record.setdefault("error", str(error))
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--correctness-gate", type=Path)
    parser.add_argument("--vj-only", action="store_true",
                        help="capture only the current VJ product path without starting Node or admitting a comparison")
    args = parser.parse_args()
    if not args.vj_only:
        if args.correctness_gate is None:
            raise RuntimeError("--correctness-gate is required unless --vj-only is selected")
        require_candidate_correctness(args.correctness_gate)
    args.output.mkdir(parents=True, exist_ok=False)
    gate = None
    node = None
    manifest = None
    if not args.vj_only:
        gate = json.loads(args.correctness_gate.read_text())
        current_full_gate = (gate.get("status") == "passed-full-replacement-correctness" and
                             gate.get("fullReplacementGate") is True)
        if current_full_gate:
            require_current_admission(args.correctness_gate)
            admission = json.loads(
                (ROOT / "docs/plan/metrics/active-correctness-admission.json").read_text())
            producer_hash = hashlib.sha256(args.vj.resolve().read_bytes()).hexdigest()
            if admission.get("producerSha256") != producer_hash:
                raise RuntimeError("active correctness admission producer differs from VJ binary")
        else:
            current_full_gate = False
        if not current_full_gate and gate.get("replacementCorrectnessGate") not in {
                "passed-current-declared-contract",
                "passed-current-producer-full-replacement-correctness",
                "candidate-current-producer-correctness-acquisition",
        }:
            raise RuntimeError("current replacement correctness gate has not passed or been explicitly marked as a candidate")
        if not current_full_gate:
            producer_hash = hashlib.sha256(args.vj.resolve().read_bytes()).hexdigest()
            if gate.get("qualifiedProducers", {}).get(str(args.vj.resolve())) != producer_hash:
                raise RuntimeError("producer is outside the passed correctness gate")
            prefix = args.vj.resolve().parent.parent
            required_installed = {str(prefix / name) for name in ["bin/vj", "stdlib/stdlib.vjp", "stdlib/stdlib.vjsi", "CPP-BUILD.json"]}
            for directory in [prefix / "stdlib", prefix / "cpp-runtime/stdlib"]:
                if not directory.is_dir():
                    raise RuntimeError("qualified stdlib directory missing")
                required_installed.update(str(path) for path in directory.rglob("*") if path.is_file())
            if not required_installed.issubset(gate["installedInputs"]):
                raise RuntimeError("correctness gate lacks consumed installed input identity")
            for name, sha in gate["installedInputs"].items():
                if hashlib.sha256(Path(name).read_bytes()).hexdigest() != sha:
                    raise RuntimeError("qualified installed input changed: " + name)
            manifest = Path(gate["sourceManifest"])
            if hashlib.sha256(manifest.read_bytes()).hexdigest() != gate["sourceManifestSha256"]:
                raise RuntimeError("correctness source manifest identity differs")
            for name, row in json.loads(manifest.read_text()).items():
                source = ROOT / name
                if row.get("absent"):
                    if source.exists():
                        raise RuntimeError("retired correctness input returned")
                elif hashlib.sha256(source.read_bytes()).hexdigest() != row["sha256"]:
                    raise RuntimeError("correctness input changed: " + name)
        node = shutil.which("node")
        if node is None:
            raise RuntimeError("Node.js is missing")
    inputs = [args.vj.resolve(), Path(__file__).resolve(),
              ROOT / "scripts/checks/product/check_vj_service_correctness.py",
              ROOT / "benchmarks/http/nodeExpressBenchmarkServer.mjs",
              ROOT / "benchmarks/http/strictJsonDocument.mjs",
              ROOT / "benchmarks/http/httpIdentityCoding.mjs",
              ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj",
              ROOT / "benchmarks/http/package.json", ROOT / "benchmarks/http/package-lock.json",
              Path(node) if node else ROOT / "scripts/checks/product/check_vj_service_correctness.py"]
    if not args.vj_only:
        inputs.append(args.correctness_gate.resolve())
        if manifest is not None:
            inputs.append(manifest.resolve())
    # Bind installed code, not just a requested dependency lockfile. Include
    # all package files so transitive imports cannot escape the recorded tree.
    dependency_directories = [ROOT / "benchmarks/http/node_modules", args.vj.resolve().parent.parent / "stdlib",
                              args.vj.resolve().parent.parent / "cpp-runtime/stdlib"]
    for directory in dependency_directories:
        if not directory.is_dir():
            if directory.name == "node_modules" or directory == args.vj.resolve().parent.parent / "stdlib":
                raise RuntimeError("required installed dependency directory missing: " + str(directory))
            continue
    identities = input_inventory(inputs, dependency_directories)
    write_json(args.output / "identities.json", identities)
    for name in identities:
        source = Path(name)
        if source.suffix in {".py", ".mjs", ".vj", ".json"}:
            target = args.output / "inputs" / str(source).lstrip("/")
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
    results = {}
    owners = [("vj", [str(args.vj.resolve()), "run", str(ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj")])]
    if not args.vj_only:
        owners.append(("node", [node, str(ROOT / "benchmarks/http/nodeExpressBenchmarkServer.mjs")]))
    for owner, command in owners:
        if owner == "node":
            require_candidate_correctness(args.correctness_gate)
        port = free_port()
        directory = args.output / owner
        with Process(directory, command, {"BENCHMARK_PORT": str(port), "VJ_ARTIFACT_ROOT": str(args.vj.resolve().parent.parent)}) as server:
            Client(server, port, blog=False).ready(lambda value: json_equal(value, {"status": "ok"}))
            results[owner] = []
            for label, method, path, body, content_type, extra_headers in cases():
                if owner == "node":
                    require_candidate_correctness(args.correctness_gate)
                record = {"label": label, "method": method, "path": path, "requestContentType": content_type,
                          "requestExtraHeaders": extra_headers, "inputBase64": base64.b64encode(body or b"").decode()}
                try:
                    record.update(response(port, method, path, body, content_type, extra_headers))
                except (OSError, ValueError, http.client.HTTPException) as error:
                    record["error"] = str(error)
                results[owner].append(record)
                write_json(directory / f"case-{len(results[owner]):03d}.json", record)
    mismatches = []
    if not args.vj_only:
        for a, b in zip(results["vj"], results["node"], strict=True):
            keys = ["status", "contentType", "payload", "validLength", "requiredHeadersValid", "validRejectionBody", "codingContractValid"]
            valid = all(row.get(key) is True for row in (a, b) for key in keys[3:])
            if "error" in a or "error" in b or not valid or any(not json_equal(a.get(key), b.get(key)) for key in keys):
                mismatches.append({"label": a["label"], "vj": {key: a.get(key) for key in keys + ["error"]},
                                   "node": {key: b.get(key) for key in keys + ["error"]}})
    if input_inventory(inputs, dependency_directories) != identities:
        raise RuntimeError("inputs changed during acquisition")
    report = {"casesPerRuntime": len(results["vj"]), "mismatchCount": len(mismatches), "mismatches": mismatches,
              "performance": "unknown", "scope": "VJ-only bounded HTTP behavior" if args.vj_only else "bounded HTTP behavior only; no Blog, active cancellation, or complete equivalence acceptance",
              "nodeComparisons": "not run" if args.vj_only else "acquired"}
    write_json(args.output / "result.json", report)
    print(json.dumps({key: value for key, value in report.items() if key != "mismatches"}))
    return 0 if not mismatches else 1


if __name__ == "__main__":
    raise SystemExit(main())
