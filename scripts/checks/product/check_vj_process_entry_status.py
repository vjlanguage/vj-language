#!/usr/bin/env python3
"""Validate standalone exit status and pre-effect admission on ordinary paths."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import signal

from check_vj_service_correctness import Process, REPOSITORY_ROOT as ROOT, digest, require, write_json
from check_vjblog_worker_ownership import inputs, interrupted


def cases() -> list[tuple[str, str, str, int, str]]:
    rows = [("syncVoid", "", "", 0, ""), ("asyncVoid", "async ", "", 0, "")]
    for value in (0, 1, 7, 255, -1, 256, 4294967296, 9223372036854775807):
        rows.append(("integer" + str(value).replace("-", "Negative"), "", "int", value if 0 <= value <= 255 else 1,
                     str(value)))
    rows.extend([("asyncInteger", "async ", "int", 7, "7"),
                 ("boolean", "", "bool", 1, "false"), ("float", "", "float", 1, "0.0"),
                 ("string", "", "string", 1, '"wrong"'), ("nullable", "", "int?", 1, "null"),
                 ("asyncString", "async ", "string", 1, '"wrong"')])
    return rows


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, directory = args.binary.resolve(), args.evidence.resolve()
    directory.mkdir(parents=True, exist_ok=False)
    before = inputs(binary)
    before[str(Path(__file__).resolve())] = digest(Path(__file__))
    write_json(directory / "inputs.json", before)
    report = {"status": "running", "nodeComparisons": "not run", "performance": "unknown",
              "plannedRuntimeChecks": len(cases()) * 4, "rows": []}
    environment = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}
    generated = {}
    try:
        for name, asynchronous, result_type, status, value in cases():
            fixture = directory / name
            fixture.mkdir()
            source = fixture / (name + ".vj")
            declaration = " -> " + result_type if result_type else ""
            body = ('await clock.sleep(1); ' if asynchronous else '') + 'io.print("ENTRY_READY");'
            if value:
                body += " return " + value + ";"
            source.write_text('import io from "std.io";\nimport clock from "std.clock";\n'
                              'func initialize() -> int { io.print("INIT_READY"); return 1; }\n'
                              'let state: int = initialize();\n' + asynchronous + 'func main()' + declaration + ' { ' + body + ' }\n')
            source_sha = digest(source)
            generated[str(source)] = source_sha
            write_json(directory / "generated-inputs.json", generated)
            rejected_shape = result_type not in ("", "int")
            error = "process entry must complete with void or int" if rejected_shape else (
                "process entry integer status must be in [0, 255]" if value and result_type == "int" and not 0 <= int(value) <= 255 else "")
            expected_stdout = b"" if rejected_shape else b"INIT_READY\nENTRY_READY\n"
            artifacts = []
            for lane in ("source", "program", "adjacent", "aot"):
                program = source
                if lane in ("program", "aot"):
                    program = source.with_suffix(".vjp") if lane == "program" else fixture / (name + "Aot.vjp")
                    command = [str(binary), "build", str(source), "--emit", "program", "-o", str(program)]
                    if lane == "aot":
                        command.append("--aot")
                    with Process(fixture / (lane + "-build"), command, environment) as build:
                        build.finish(120)
                    artifacts.append((program, digest(program)))
                    for item in fixture.glob("*.vjp*"):
                        if item.is_file():
                            identity = digest(item)
                            require(str(item) not in generated or generated[str(item)] == identity,
                                    "later build changed a previously captured program/sidecar")
                            generated[str(item)] = identity
                    write_json(directory / "generated-inputs.json", generated)
                elif lane == "source":
                    require(not source.with_suffix(".vjp").exists(), "source-cold case already has an adjacent program")
                with Process(fixture / lane, [str(binary), "run", str(program)], environment) as run:
                    run.finish(30, expected_exit=status)
                require((run.directory / "stdout").read_bytes() == expected_stdout, name + ": effect/output mismatch")
                stderr = (run.directory / "stderr").read_text()
                require(stderr == ("Error: " + error + "\n" if error else ""), name + ": diagnostic mismatch: " + stderr)
                phases = {json.loads(line).get("phase") for line in (run.directory / "trace.jsonl").read_text().splitlines()}
                if lane == "source":
                    require({"source.parse", "cpp.checked-program-lowering"} <= phases and "artifact.file-read.digest" not in phases,
                            "source-cold lane did not execute the source owner")
                else:
                    require("artifact.file-read.digest" in phases and not {"source.parse", "cpp.checked-program-lowering"} & phases,
                            "artifact lane fell back to source")
                    require(("artifact.native-image-decode" in phases) == (lane == "aot"), "AOT admission mismatch")
                if rejected_shape:
                    require(not {"vm.execute.begin", "cpp.initializers.complete", "cpp.component-session-admission"} & phases,
                            "rejected entry admitted a runtime")
                elif lane == "aot":
                    require("cpp.component-runtime.aot" in phases, "AOT package did not admit native execution")
                require(digest(source) == source_sha, "source changed")
                require(all(digest(path) == sha for path, sha in artifacts), "generated program changed")
                report["rows"].append({"case": name, "lane": lane, "exit": status,
                                       "preEffectShapeRejection": rejected_shape, "sourceSha256": source_sha, "passed": True})
                write_json(directory / "acceptance.json", report)
        require(inputs(binary) == {key: value for key, value in before.items() if key != str(Path(__file__).resolve())}, "consumed closure changed")
        require(digest(Path(__file__)) == before[str(Path(__file__).resolve())], "checker changed")
        require(all(digest(Path(path)) == sha for path, sha in generated.items()), "generated source/program population changed")
        require(len(report["rows"]) == report["plannedRuntimeChecks"], "runtime population incomplete")
        report["status"] = "passed-scoped"
    except BaseException as error:
        report.update(status="failed", error=repr(error))
        raise
    finally:
        write_json(directory / "acceptance.json", report)


if __name__ == "__main__":
    for name in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(name, interrupted)
    main()
