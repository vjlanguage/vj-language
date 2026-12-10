"""Assert ordered routing behavior independently over a real TCP listener."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import time

REGISTRATION_DIAGNOSTICS = {
    "*": "Missing route parameter name",
    "/old/:id?": "Unexpected reserved route character",
    "/old/:id(\\d+)": "Unexpected reserved route character",
    "/old/[page|section]": "Unexpected reserved route character",
    "/old/:id+": "Unexpected reserved route character",
    "/old/:id*": "Missing route parameter name",
    "/old/:": "Missing route parameter name",
    "/old/:1": "Missing route parameter name",
    "/old/:😀": "Missing route parameter name",
    "/old/:\u200cx": "Missing route parameter name",
    '/old/:""': "Missing route parameter name",
    '/old/:"unfinished': "Unterminated route parameter name",
    "/old/{ignored": "Unclosed route group",
    "/old/}": "Unexpected route group terminator",
    "/old/end\\": "Unexpected end after route escape",
    '/old/:a:"b"': "Route captures require separating text",
    '/old/:a{:"b"}': "Route captures require separating text",
    "/old/" + "{a}" * 9: "Too many route path combinations",
    "invalid-alternative": "Unexpected reserved route character",
    "invalid-regexp": "invalid regular expression: expecting ')'",
}


def compare(actual, expected):
    assert actual["status"] == expected["status"]
    if expected["body"] is not None:
        if expected.get("json"):
            assert json.loads(actual["body"]) == json.loads(expected["body"])
        else:
            assert actual["body"] == expected["body"]
    for name, value in expected["headers"].items():
        assert actual["headers"].get(name) == value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--entry", type=Path, default=Path(__file__).with_name("routingService.vj"))
    parser.add_argument("--direct-entry", type=Path, default=Path(__file__).with_name("routingService.vj"))
    parser.add_argument("--oracle", type=Path)
    parser.add_argument("--validation-entry", type=Path, default=Path(__file__).with_name("routingInvalid.vj"))
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    entry = args.entry.resolve()
    direct_entry = args.direct_entry.resolve()
    with socket.socket() as lease:
        lease.bind(("0.0.0.0", 0))
        port = lease.getsockname()[1]
    environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port))
    oracle = json.loads(args.oracle.read_text()) if args.oracle else {"cases": [], "validation": []}

    def emit_program(source, log_prefix):
        artifact = args.evidence.resolve() / f"{source.stem}.vjp"
        build = subprocess.run([str(runtime), "build", str(source), "-o", str(artifact)],
                               env=environment, capture_output=True, text=True, timeout=30)
        (args.evidence / f"{log_prefix}build.stdout.log").write_text(build.stdout)
        (args.evidence / f"{log_prefix}build.stderr.log").write_text(build.stderr)
        assert build.returncode == 0, build.stderr
        return artifact

    if args.program:
        entry = emit_program(entry, "")
        direct_entry = entry if direct_entry == args.entry.resolve() else emit_program(direct_entry, "direct-")
    command = [str(runtime), "run", str(entry)]
    direct_command = [str(runtime), "run", str(direct_entry)]
    record = {"command": command, "program": args.program, "cases": [], "direct": [], "validation": []}
    log_path = args.evidence / "server.log"

    def request(method, path, wire_name="head-response.http"):
        if method == "HEAD":
            with socket.create_connection(("127.0.0.1", port), timeout=3) as connection:
                connection.sendall((f"HEAD {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                    "Connection: close\r\n\r\n").encode())
                chunks = []
                while True:
                    chunk = connection.recv(4096)
                    if not chunk:
                        break
                    chunks.append(chunk)
            wire = b"".join(chunks)
            (args.evidence / wire_name).write_bytes(wire)
            head, separator, body = wire.partition(b"\r\n\r\n")
            assert separator, wire
            lines = head.decode("iso-8859-1").split("\r\n")
            headers = dict(line.split(":", 1) for line in lines[1:])
            return {"status": int(lines[0].split()[1]), "body": body.decode(),
                    "headers": {name.lower(): value.strip() for name, value in headers.items()}}
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        try:
            connection.request(method, path)
            response = connection.getresponse()
            return {"status": response.status, "body": response.read().decode(),
                    "headers": {name.lower(): value for name, value in response.getheaders()}}
        finally:
            connection.close()

    cases = [
        ("GET", "/health", 200, "health", {}),
        ("GET", "/order/fixed", 200, "parameter:fixed", {}),
        ("GET", "/continue/x", 200, "before>first>between>last", {}),
        ("GET", "/late/x", 200, "registered-after-mount", {}),
        ("GET", "/route-position/x", 200, "original-position", {}),
        ("GET", "/skip/x", 200, "next-route", {}),
        ("GET", "/exit/x", 200, "parent-route", {}),
        ("GET", "/scope/acme/v1/items/42?q=1", 200,
         "child:/items/42|/scope/acme/v1|/scope/acme/v1/items/42?q=1|acme|42|child", {}),
        ("GET", "/restore/acme/v1/items/42?q=1", 200, "restored", {}),
        ("GET", "/sub/x", 200, "parent-restored", {}),
        ("GET", "/nested-app/child/x", 200, "nested-child|none|none|nested-child|nested-child", {}),
        ("GET", "/error/x", 503, "explicit-failure", {}),
        ("GET", "/recover/x", 200, "recovered", {}),
        ("GET", "/methods/x", 200, "get", {"x-handler": "get"}),
        ("HEAD", "/methods/x", 200, "", {"x-handler": "get"}),
        ("GET", "/array-verb", 200, "first>second>", {}),
        ("POST", "/array-verb", 404, None, {}),
        ("GET", "/path-array-verb", 200, "first>second>", {}),
        ("POST", "/path-array-verb", 404, None, {}),
        ("GET", "/mixed-mount/child", 200, "first>", {}),
        ("POST", "/mixed-mount/child", 404, None, {}),
        ("GET", "/route-mixed", 200, "first>", {}),
        ("POST", "/route-mixed", 404, None, {}),
        ("OPTIONS", "/methods/x", 200, "GET, HEAD, PUT", {"allow": "GET, HEAD, PUT"}),
        ("POST", "/methods/x", 404, None, {}),
        ("GET", "/boundary/foobar", 404, None, {}),
    ]
    expected = [{"method": method, "path": path, "status": status, "body": body, "headers": headers}
                for method, path, status, body, headers in cases]
    expected.extend(oracle["cases"])
    with log_path.open("w") as log:
        process = subprocess.Popen(command, env=environment, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    if request("GET", "/health")["status"] == 200:
                        break
                except OSError:
                    pass
                assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                time.sleep(0.02)
            mismatches = []
            for number, case in enumerate(expected):
                method, path = case["method"], case["path"]
                wire_name = f"head-{number:03}.http" if case.get("name") else "head-response.http"
                actual = request(method, path, wire_name)
                observed = {"name": case.get("name"), "method": method, "path": path, **actual}
                record["cases"].append(observed)
                try:
                    if case.get("direct"):
                        observed["surface"] = "backendBoot Node target admission"
                        compare(actual, case)
                    else:
                        compare(actual, case)
                except (AssertionError, json.JSONDecodeError):
                    mismatches.append({"expected": case, "actual": observed})
            process.terminate()
            record["exit"] = process.wait(timeout=5)
            assert record["exit"] == 0, record
            for case in expected:
                if not case.get("direct"):
                    continue
                direct = subprocess.run(direct_command, env=dict(environment, VJ_ROUTE_DIRECT_PATH=case["path"],
                                        VJ_ROUTE_DIRECT_METHOD=case["method"]), capture_output=True, text=True, timeout=8)
                observed = {"name": case["name"], "path": case["path"], "surface": "app.handle",
                            "exit": direct.returncode, "stdout": direct.stdout, "stderr": direct.stderr}
                record["direct"].append(observed)
                try:
                    assert direct.returncode == 0
                    observed.update(json.loads(direct.stdout))
                    compare(observed, case)
                except (AssertionError, json.JSONDecodeError):
                    mismatches.append({"expected": case, "actual": observed})
            if oracle["validation"]:
                validation_entry = args.validation_entry.resolve()
                if args.program:
                    validation_entry = emit_program(validation_entry, f"{validation_entry.stem}.")
                for case in oracle["validation"]:
                    result = subprocess.run([str(runtime), "run", str(validation_entry)],
                                            env=dict(environment, VJ_ROUTE_INVALID=case["input"]),
                                            capture_output=True, text=True, timeout=8)
                    registration = {"input": case["input"], "exit": result.returncode,
                                    "stdout": result.stdout, "stderr": result.stderr}
                    record["validation"].append(registration)
                    if case["input"] in {"empty-route-handlers", "empty-route-static-handlers",
                                        "empty-middleware", "empty-middleware-static-handlers",
                                        "invalid-route-handler", "invalid-use-handler"}:
                        expected_output = ["CHECKING_INVALID_REGISTRATION",
                                           "TypeError|" + case["error"]]
                        if case.get("name") != "TypeError" or result.returncode != 0 \
                                or result.stdout.splitlines() != expected_output or result.stderr:
                            mismatches.append({"expected": case, "actual": registration})
                        continue
                    else:
                        expected_error = "Error: " + REGISTRATION_DIAGNOSTICS[case["input"]]
                    if (result.returncode != 1 or result.stdout.splitlines() != ["CHECKING_INVALID_REGISTRATION"]
                            or result.stderr.splitlines() != [expected_error]):
                        mismatches.append({"expected": case, "actual": registration})
            contract_entry = Path(__file__).with_name("methodAliasesContract.vj").resolve()
            if args.program:
                contract_entry = emit_program(contract_entry, "contract-")
            contract = subprocess.run([str(runtime), "run", str(contract_entry)], env=environment,
                                      capture_output=True, text=True, timeout=120)
            record["package_contract"] = {"entry": str(contract_entry), "exit": contract.returncode,
                                           "stdout": contract.stdout, "stderr": contract.stderr}
            assert contract.returncode == 0 and contract.stdout.splitlines() == ["HTTP_METHOD_ALIASES_PASS"], \
                json.dumps(record["package_contract"], ensure_ascii=False, indent=2)
            use_contract_entry = Path(__file__).with_name("useCallShapesContract.vj").resolve()
            if args.program:
                use_contract_entry = emit_program(use_contract_entry, "use-contract-")
            use_contract = subprocess.run([str(runtime), "run", str(use_contract_entry)], env=environment,
                                          capture_output=True, text=True, timeout=120)
            record["use_call_shapes_contract"] = {"entry": str(use_contract_entry),
                                                    "exit": use_contract.returncode,
                                                    "stdout": use_contract.stdout,
                                                    "stderr": use_contract.stderr}
            assert use_contract.returncode == 0 and use_contract.stdout.splitlines() == ["EXPRESS_USE_CALL_SHAPES_PASS"], \
                json.dumps(record["use_call_shapes_contract"], ensure_ascii=False, indent=2)
            normalization_entry = Path(__file__).with_name("variadicNormalizationContract.vj").resolve()
            if args.program:
                normalization_entry = emit_program(normalization_entry, "normalization-contract-")
            normalization_contract = subprocess.run([str(runtime), "run", str(normalization_entry)],
                                                     env=environment, capture_output=True, text=True, timeout=120)
            record["variadic_normalization_contract"] = {
                "entry": str(normalization_entry), "exit": normalization_contract.returncode,
                "stdout": normalization_contract.stdout, "stderr": normalization_contract.stderr,
            }
            assert normalization_contract.returncode == 0 and normalization_contract.stdout.splitlines() == ["EXPRESS_VARIADIC_DYNAMIC_MATCH_PASS"], \
                json.dumps(record["variadic_normalization_contract"], ensure_ascii=False, indent=2)
            record["mismatches"] = mismatches
            assert not mismatches, json.dumps(mismatches, ensure_ascii=False, indent=2)
            record["status"] = "passed"
        except Exception as error:
            record["status"] = "failed"
            record["error"] = repr(error)
            raise
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
            (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    direct_count = len(record["direct"])
    print(f"{len(expected)} TCP routing cases, {direct_count} additional app.handle cases, "
          f"and {len(oracle['validation'])} registration cases passed")


if __name__ == "__main__":
    main()
