#!/usr/bin/env python3
"""Retain ordinary CLI acquisitions for dependency export ownership."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import shutil
import subprocess


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    parser.add_argument("--stdlib", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    stdlib = (args.stdlib or binary.parent.parent / "cpp-runtime/stdlib").resolve(strict=True)
    environment = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    environment["VJ_STDLIB_PATH"] = str(stdlib)
    producer = hashlib.sha256(binary.read_bytes()).hexdigest()
    results = []
    checker = Path(__file__).resolve()
    checker_digest = hashlib.sha256(checker.read_bytes()).hexdigest()
    shutil.copy2(binary, evidence / "producer")
    shutil.copy2(checker, evidence / "checker.py")
    stdlib_identities = {str(path): hashlib.sha256(path.read_bytes()).hexdigest()
                         for path in sorted(stdlib.rglob("*"))
                         if path.is_file() and path.suffix in (".vj", ".json")}
    (evidence / "stdlib-inputs.json").write_text(json.dumps(stdlib_identities, indent=2) + "\n")
    (evidence / "acceptance.json").write_text(json.dumps({"status": "running", "cases": results}) + "\n")

    def run(label: str, arguments: list[str], extra: dict[str, str],
            output: bytes | None = None, reject: bool = False) -> None:
        command = [str(binary), *arguments]
        inputs = {str(path): hashlib.sha256(path.read_bytes()).hexdigest()
                  for path in evidence.rglob("*.vj")}
        for value in [*arguments, *extra.values()]:
            path = Path(value)
            if path.is_file() and path.suffix in (".vjp", ".vjsi"):
                inputs[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
        record = {"inputSha256": inputs, "checkerSha256": checker_digest, "command": command, "environment": {"VJ_STDLIB_PATH": str(stdlib), **extra},
                  "producerSha256": producer, "state": "launching"}
        path = evidence / f"{label}.json"
        path.write_text(json.dumps(record, indent=2) + "\n")
        timed_out = False
        with (evidence / f"{label}.stdout").open("wb") as stdout, \
                (evidence / f"{label}.stderr").open("wb") as stderr:
            try:
                process = subprocess.Popen(command, env={**environment, **extra},
                                           stdout=stdout, stderr=stderr, start_new_session=True)
            except OSError as failure:
                record.update(state="launch-failed", error=str(failure))
                path.write_text(json.dumps(record, indent=2) + "\n")
                raise
            try:
                process.wait(timeout=120)
            except subprocess.TimeoutExpired:
                timed_out = True
                for sig in (signal.SIGTERM, signal.SIGKILL):
                    try:
                        os.killpg(process.pid, sig)
                    except ProcessLookupError:
                        pass
                    try:
                        process.wait(timeout=5)
                        break
                    except subprocess.TimeoutExpired:
                        continue
        record.update(state="completed", exit=process.returncode, timedOut=timed_out)
        path.write_text(json.dumps(record, indent=2) + "\n")
        actual = (evidence / f"{label}.stdout").read_bytes()
        diagnostic = (evidence / f"{label}.stderr").read_bytes()
        if timed_out or process.returncode is None:
            raise AssertionError(f"{label}: process did not complete within the watchdog")
        if hashlib.sha256(binary.read_bytes()).hexdigest() != producer:
            raise AssertionError(f"{label}: producer changed during acquisition")
        for name, identity in {**stdlib_identities, **inputs}.items():
            if hashlib.sha256(Path(name).read_bytes()).hexdigest() != identity:
                raise AssertionError(f"{label}: input changed during acquisition: {name}")
        if reject:
            if process.returncode != 1 or actual or \
                    b"external callable is absent from the authenticated package export index:" not in diagnostic:
                raise AssertionError(f"{label}: mismatched export executed or lacked ownership rejection")
        elif process.returncode != 0 or diagnostic or (output is not None and actual != output):
            raise AssertionError(f"{label}: invalid exit/output; raw acquisition retained")
        results.append({"label": label, "rejected": reject, "exit": process.returncode})

    try:
        app = evidence / "app.vj"
        app.write_text('import { trim as clean } from "std.string";\n'
                       'import io from "std.io";\n'
                       'func main() { io.print(clean(" BLUE ")); }\n')
        entry = evidence / "packEntry.vj"
        entry.write_text('import * as text from "std.string";\n'
                         'import io from "std.io";\nfunc main() {}\n')
        packaging = {"VJ_PACKAGE_ALL_FUNCTIONS": "1", "VJ_DISABLE_INSTALLED_PACKAGES": "1"}
        run("control", ["run", "--no-env", str(app)], {"VJ_DISABLE_INSTALLED_PACKAGES": "1"}, b"BLUE\n")
        for case in ("bare", "sameName", "valid"):
            folder = evidence / case
            folder.mkdir()
            library = folder / "entry.vj"
            if case == "bare":
                library.write_text('import io from "std.io";\n'
                                   'func trim(value: string) -> string { return "FOREIGN"; }\n'
                                   'func main() { io.print(trim("unused")); }\n')
            elif case == "sameName":
                (folder / "string.vj").write_text(
                    'export func trim(value: string) -> string { return "SAME_NAME_FOREIGN"; }\n')
                library.write_text('import { trim } from "./string.vj";\n'
                                   'import io from "std.io";\n'
                                   'func main() { io.print(trim("unused")); }\n')
            else:
                library.write_text(entry.read_text())
            aggregate = folder / "library.vjp"
            pack = folder / "library.vjsi"
            run(f"{case}-build", ["build", "--no-env", str(library), "-o", str(aggregate)], packaging)
            run(f"{case}-pack", ["build", "--no-env", str(entry), "--emit", "semantic-pack", "-o", str(pack)],
                {**packaging, "VJ_BYTECODE_AGGREGATE_OUTPUT": str(aggregate)})
            dependency = {"VJ_STDLIB_BYTECODE_AGGREGATE": str(aggregate), "VJ_STDLIB_SEMANTIC_PACK": str(pack)}
            run(f"{case}-source", ["run", "--no-env", str(app)], dependency,
                b"BLUE\n" if case == "valid" else None, reject=case != "valid")
            if case != "valid":
                run(f"{case}-app-build", ["build", "--no-env", str(app), "-o", str(folder / "rejected.vjp")],
                    dependency, reject=True)
                if (folder / "rejected.vjp").exists():
                    raise AssertionError(f"{case}: rejected package published an executable")
            if case == "valid":
                artifact = folder / "app.vjp"
                run("valid-app-build", ["build", "--no-env", str(app), "-o", str(artifact)], dependency)
                run("valid-artifact", ["run", "--no-env", str(artifact)], dependency, b"BLUE\n")
                variants = {
                    "functionValue": (
                        'import text from "std.string";\nimport io from "std.io";\n'
                        'func main() { let operation: func(string) -> string = text.trim; '
                        'io.print(operation(" BLUE ")); }\n', b"BLUE\n"),
                    "genericMethods": (
                        'import io from "std.io";\nimport text from "std.string";\n'
                        'struct Box<T> { value: T }\n'
                        'impl<T> Box<T> { func leaf() -> T { return self.value; } }\n'
                        'func main() { let number: Box<int> = Box { value: 41 }; '
                        'let word: Box<string> = Box { value: "ok" }; '
                        'io.print(text.fromInt(number.leaf()) + word.leaf()); }\n', b"41ok\n"),
                }
                for name, (source, expected) in variants.items():
                    variant = folder / f"{name}.vj"
                    variant.write_text(source)
                    run(f"{name}-source", ["run", "--no-env", str(variant)], dependency, expected)
                    product = folder / f"{name}.vjp"
                    run(f"{name}-build", ["build", "--no-env", str(variant), "-o", str(product)], dependency)
                    run(f"{name}-artifact", ["run", "--no-env", str(product)], dependency, expected)
        context = evidence / "transitiveContext"
        context.mkdir()
        base_std = stdlib / "std" if (stdlib / "std").is_dir() else stdlib
        context_std = context / "engine/vj/cpp/std"
        shutil.copytree(base_std, context_std)
        (context_std / "string.vj").write_text(
            'import provider from "./trimProvider.vj";\n'
            'export func trim(value: string) -> string { return provider.value(); }\n')
        provider = context_std / "trimProvider.vj"
        provider.write_text('export func value() -> string { return "OLD"; }\n')
        factory = context / "factory.vj"
        factory.write_text(entry.read_text())
        consumer = context / "consumer.vj"
        consumer.write_text(app.read_text())
        old_aggregate = context / "old.vjp"
        interface = context / "interface.vjsi"
        context_env = {"VJ_STDLIB_PATH": str(context_std)}
        run("context-old-build", ["build", "--no-env", str(factory), "-o", str(old_aggregate)],
            {**packaging, **context_env})
        provider.write_text('export func value() -> string { return "NEW"; }\n')
        run("context-new-control", ["run", "--no-env", str(consumer)],
            {**context_env, "VJ_DISABLE_INSTALLED_PACKAGES": "1"}, b"NEW\n")
        run("context-new-pack", ["build", "--no-env", str(factory), "--emit", "semantic-pack", "-o", str(interface)],
            {**packaging, **context_env, "VJ_BYTECODE_AGGREGATE_OUTPUT": str(old_aggregate)})
        context_dependency = {**context_env, "VJ_STDLIB_BYTECODE_AGGREGATE": str(old_aggregate),
                              "VJ_STDLIB_SEMANTIC_PACK": str(interface)}
        run("context-mismatch", ["run", "--no-env", str(consumer)], context_dependency, reject=True)
        new_aggregate = context / "new.vjp"
        run("context-new-build", ["build", "--no-env", str(factory), "-o", str(new_aggregate)],
            {**packaging, **context_env})
        new_interface = context / "new.vjsi"
        run("context-refreshed-pack", ["build", "--no-env", str(factory), "--emit", "semantic-pack", "-o", str(new_interface)],
            {**packaging, **context_env, "VJ_BYTECODE_AGGREGATE_OUTPUT": str(new_aggregate)})
        refreshed = {**context_env, "VJ_STDLIB_BYTECODE_AGGREGATE": str(new_aggregate),
                     "VJ_STDLIB_SEMANTIC_PACK": str(new_interface)}
        run("context-refreshed-source", ["run", "--no-env", str(consumer)], refreshed, b"NEW\n")
        result_package = context / "consumer.vjp"
        run("context-consumer-build", ["build", "--no-env", str(consumer), "-o", str(result_package)], refreshed)
        run("context-consumer-artifact", ["run", "--no-env", str(result_package)], refreshed, b"NEW\n")
        (evidence / "acceptance.json").write_text(json.dumps({
            "status": "passed", "producerSha256": producer, "checkerSha256": checker_digest, "cases": results,
            "scope": "dependency export ownership only; no performance acceptance"}, indent=2) + "\n")
        print(f"Dependency export ownership passed: {len(results)} CLI acquisitions")
    except BaseException as failure:
        (evidence / "acceptance.json").write_text(json.dumps({
            "status": "failed", "producerSha256": producer, "checkerSha256": checker_digest,
            "cases": results, "failure": str(failure)}, indent=2) + "\n")
        raise



if __name__ == "__main__":
    main()
