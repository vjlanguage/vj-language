#!/usr/bin/env python3
"""Replay one receipt-owned HTTP equivalence module from raw responses."""
from __future__ import annotations

import argparse
import base64
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from acquire_correctness_receipt import verify_receipt
from http_case_catalog import cases
from check_vj_service_correctness import CheckFailure, digest, json_equal, require, strict_json, write_json
from correctness_evidence import _retirement, verify_producer_target
from correctness_module_pins import input_identity

COLLECTOR = ROOT / "scripts/checks/product/acquire_http_equivalence_module.py"


def option(command: list[str], name: str) -> str:
    indexes = [i for i, value in enumerate(command) if value == name]
    require(len(indexes) == 1 and indexes[0] + 1 < len(command), "HTTP command option differs: " + name)
    return command[indexes[0] + 1]


def normalize(record: dict, selected: tuple) -> dict:
    label, method, path, body, content_type, extra = selected
    require(record.get("label") == label and record.get("method") == method and
            record.get("path") == path and record.get("requestContentType") == content_type and
            json_equal(record.get("requestExtraHeaders"), json.loads(json.dumps(extra))) and
            base64.b64decode(record["inputBase64"], validate=True) == (body or b"") and
            "error" not in record and type(record.get("status")) is int,
            "HTTP request or response identity differs")
    raw = base64.b64decode(record["bodyBase64"], validate=True)
    headers = record["headers"]
    require(isinstance(headers, list) and all(isinstance(row, list) and len(row) == 2 and
            all(isinstance(value, str) for value in row) for row in headers), "HTTP headers differ")
    if "wireBase64" in record:
        wire = base64.b64decode(record["wireBase64"], validate=True)
        head, separator, wire_body = wire.partition(b"\r\n\r\n")
        require(bool(separator) and wire_body == raw, "HTTP wire body differs")
        lines = head.decode("latin1").split("\r\n")
        require(int(lines[0].split(" ", 2)[1]) == record["status"], "HTTP wire status differs")
        actual_headers = []
        for line in lines[1:]:
            name, colon, value = line.partition(":")
            require(bool(colon), "HTTP wire header differs")
            actual_headers.append([name, value.strip(" \t")])
        require(actual_headers == headers, "HTTP wire headers differ")
    media = ", ".join(value for key, value in headers if key.lower() == "content-type").lower()
    lengths = [value for key, value in headers if key.lower() == "content-length"]
    require((not raw if method == "HEAD" else not lengths or lengths == [str(len(raw))]),
            "HTTP content length differs")
    pairs = list(extra.items()) if isinstance(extra, dict) else extra
    codings = [value for key, value in pairs if key.lower() == "content-encoding"]
    rejected = bool(codings) and (len(codings) != 1 or codings[0].strip(" \t").lower() != "identity")
    require(not rejected or record["status"] == 415, "HTTP content coding rejection differs")
    if record["status"] == 415 and rejected:
        require([value for key, value in headers if key.lower() == "accept-encoding"] == ["identity"] and
                lengths == ["28"] and not media and
                raw == (b"" if method == "HEAD" else b"unsupported content encoding"),
                "HTTP coding rejection response differs")
        if any(key.lower() == "connection" and value == "keep-alive" for key, value in pairs):
            require(record.get("closedAfterResponse") is True and
                    [value.lower() for key, value in headers if key.lower() == "connection"] == ["close"],
                    "HTTP persistent rejection did not close")
    elif record["status"] == 415:
        require(media.startswith("application/json") and lengths == [str(len(raw))],
                "HTTP application rejection differs")
    payload = strict_json(raw) if raw and media.startswith("application/json") else raw.decode("utf-8")
    require(record.get("contentType") == media and json_equal(record.get("payload"), payload),
            "HTTP retained response interpretation differs")
    return {"status": record["status"], "contentType": media, "payload": payload}


def verify(binary: Path, receipt_path: Path, case: str, target: str, snapshots: Path,
           *, evidence=None) -> dict:
    binary, receipt_path = binary.resolve(strict=True), receipt_path.resolve(strict=True)
    retained = strict_json(snapshots.read_bytes())
    verify_receipt(receipt_path, binary, retained_tool_snapshots=retained, evidence=evidence)
    receipt = strict_json(receipt_path.read_bytes())
    root = Path(receipt["payloadRoot"])
    command = strict_json((receipt_path.parent / "process/command.json").read_bytes())["command"]
    require((ROOT / command[1]).resolve() == COLLECTOR and option(command, "--case") == case and
            Path(option(command, "--vj")).resolve() == binary and
            Path(option(command, "--evidence")).resolve() == root and
            "--candidate-correctness" in command, "HTTP acquisition owner differs")
    if "--prerequisite-lease" in command:
        lease = Path(option(command, "--prerequisite-lease")).resolve(strict=True)
        gate = Path(option(command, "--correctness-gate")).resolve(strict=True)
        pinned = getattr(evidence, "verified_http_leases", set()) if evidence is not None else set()
        if (lease, gate) not in pinned:
            from prerequisite_lease import verify as verify_prerequisite_lease
            verify_prerequisite_lease(lease, binary, gate, snapshots=retained)
    require(target.startswith("aarch64-macos."), "HTTP target is not native ARM64 macOS")
    verify_producer_target(binary, target, evidence)
    selected = [row for row in cases() if row[0] == case]
    require(len(selected) == 1, "HTTP case is missing or ambiguous")
    identities = strict_json((root / "identities.json").read_bytes())
    for directory in (ROOT / "benchmarks/http/node_modules", binary.parent.parent / "stdlib",
                      binary.parent.parent / "cpp-runtime/stdlib"):
        if not directory.is_dir():
            continue
        expected_entries = {Path(name).relative_to(directory).as_posix() for name in identities
                            if Path(name).is_relative_to(directory)}
        tracked = getattr(evidence, "http_input_trees", {}) if evidence is not None else {}
        if directory in tracked:
            require(tracked[directory] == expected_entries, "HTTP dependency population changed")
            continue
        paths = list(directory.rglob("*"))
        require(not directory.is_symlink() and not any(path.is_symlink() and path.is_dir() for path in paths),
                "HTTP dependency directory contains a symbolic link")
        require({path.relative_to(directory).as_posix() for path in paths if path.is_file()} == expected_entries,
                "HTTP dependency population changed")
    for name, identity in identities.items():
        path = input_identity(name, identity, retained, getattr(evidence, 'owned_module_inputs', set()), evidence)
        if path is None:
            continue
        if (evidence is not None and evidence.dependencies.get(path) == identity["sha256"] and
                path in evidence.links and evidence.links[path] == identity["symlinkTarget"]):
            continue
        require(path.is_file() and digest(path) == identity["sha256"] and
                (str(path.readlink()) if path.is_symlink() else None) == identity["symlinkTarget"],
                "HTTP input changed: " + name)
    node_command = strict_json((root / "node/command.json").read_bytes())["command"]
    node = Path(node_command[0]).resolve(strict=True)
    require(node_command == [str(node), str(ROOT / "benchmarks/http/nodeExpressBenchmarkServer.mjs")],
            "Node HTTP command differs")
    vj_command = strict_json((root / "vj/command.json").read_bytes())["command"]
    require(vj_command == [str(binary), "run", "--no-env", str(ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj")],
            "VJ HTTP command differs")
    for executable in (binary, node):
        with executable.open("rb") as stream:
            header = stream.read(8)
        require(header[:4] == b"\xcf\xfa\xed\xfe" and int.from_bytes(header[4:8], "little") == 0x0100000c,
                "HTTP runtime is not ARM64 Mach-O")
    records = {}
    for owner in ("vj", "node"):
        _retirement(strict_json((root / owner / "exit.json").read_bytes()), owner)
        records[owner] = normalize(strict_json((root / owner / "case.json").read_bytes()), selected[0])
    require(json_equal(records["vj"], records["node"]), "HTTP runtimes differ")
    return {"status": "passed-isolated-http-pair", "case": case, "target": target,
            "producerSha256": digest(binary), "receipt": {"path": str(receipt_path),
            "sha256": digest(receipt_path)}, "response": records["vj"], "scoreIncrement": 0,
            "performance": "not measured"}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("binary", "receipt", "snapshots", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--case", required=True)
    parser.add_argument("--target", required=True)
    args = parser.parse_args()
    result = verify(args.binary, args.receipt, args.case, args.target, args.snapshots)
    require(not args.output.exists(), "HTTP result already exists")
    write_json(args.output, result)
    print(json.dumps({"status": result["status"], "case": args.case}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
