#!/usr/bin/env python3
"""Qualify canonical cross-package publication on ordinary product paths."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--stdlib", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    stdlib = (args.stdlib or binary.parent.parent / "cpp-runtime/stdlib").resolve(strict=True)
    environment = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    environment["VJ_STDLIB_PATH"] = str(stdlib)
    producer = digest(binary)
    checker = Path(__file__).resolve()
    checker_identity = digest(checker)
    shutil.copy2(binary, evidence / "producer")
    shutil.copy2(checker, evidence / "checker.py")
    standard_inputs = {str(path): digest(path) for path in sorted(stdlib.rglob("*"))
                       if path.is_file() and path.suffix in (".vj", ".json")}
    (evidence / "stdlib-inputs.json").write_text(json.dumps(standard_inputs, indent=2) + "\n")
    fixture = evidence / "fixture"
    fixture.mkdir()
    results: list[dict] = []

    def finish(status: str, failure: str | None = None) -> None:
        (evidence / "acceptance.json").write_text(json.dumps({
            "status": status, "failure": failure, "producerSha256": producer,
            "checkerSha256": checker_identity, "cases": results,
            "scope": "package body/reference publication and manifest freshness; no performance acceptance",
        }, indent=2) + "\n")

    def run(label: str, arguments: list[str], expected: bytes | None = None,
            extra: dict[str, str] | None = None, reject: bool = False,
            rejection_diagnostic: bytes | None = None) -> None:
        command = [str(binary), *arguments]
        inputs = {str(path): digest(path) for path in fixture.rglob("*")
                  if path.is_file() and path.suffix in (".vj", ".json", ".vjp", ".vjsi")}
        snapshot = evidence / (label + "-inputs")
        for name in inputs:
            source = Path(name)
            target = snapshot / source.relative_to(fixture)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
        record = {"command": command, "state": "launching", "inputSha256": inputs,
                  "environment": {key: value for key, value in {**environment, **(extra or {})}.items()
                                  if key.startswith("VJ_")},
                  "producerSha256": producer, "checkerSha256": checker_identity}
        path = evidence / (label + ".json")
        path.write_text(json.dumps(record, indent=2) + "\n")
        timed_out = False
        with (evidence / (label + ".stdout")).open("wb") as stdout, \
                (evidence / (label + ".stderr")).open("wb") as stderr:
            try:
                process = subprocess.Popen(command, env={**environment, **(extra or {})},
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
        output = (evidence / (label + ".stdout")).read_bytes()
        error = (evidence / (label + ".stderr")).read_bytes()
        if timed_out or process.returncode is None:
            raise AssertionError(f"{label}: watchdog expired")
        if digest(binary) != producer or digest(checker) != checker_identity:
            raise AssertionError(f"{label}: producer/checker changed")
        for name, identity in {**standard_inputs, **inputs}.items():
            if digest(Path(name)) != identity:
                raise AssertionError(f"{label}: admitted input changed: {name}")
        if reject:
            diagnostic_matches = (error == rejection_diagnostic if rejection_diagnostic is not None
                                  else b"Error: authenticated application semantic pack rejected: " in error)
            if process.returncode != 1 or output or not diagnostic_matches:
                raise AssertionError(f"{label}: stale manifest did not reject before output")
        elif process.returncode != 0 or error or (expected is not None and output != expected):
            raise AssertionError(f"{label}: invalid exit/output; acquisition retained")
        results.append({"label": label, "exit": process.returncode, "rejected": reject})

    finish("running")
    try:
        for folder, value in (("blue", "OLD"), ("red", "NEW")):
            package = fixture / folder
            package.mkdir()
            (package / "vj.json").write_text(json.dumps({
                "manifestVersion": 1, "name": "service", "version": "1.0.0",
                "entry": "value.vj", "exports": {".": "value.vj"}}) + "\n")
            (package / "value.vj").write_text(
                'export func value() -> string { return "' + value + '"; }\n')
        manifest = {"manifestVersion": 1, "name": "publication", "version": "1.0.0",
                    "entry": "factory.vj", "exports": {".": "helper.vj"},
                    "dependencies": {"service": {"path": "./blue"}}}
        manifest_path = fixture / "vj.json"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        (fixture / "helper.vj").write_text(
            'import service from "service";\n'
            'mut counter = 40;\n'
            'export func next() -> int { counter = counter + 1; return counter; }\n'
            'export func value() -> string { return service.value(); }\n')
        factory = fixture / "factory.vj"
        consumer = fixture / "consumer.vj"
        source = ('import helper from "./helper.vj";\nimport io from "std.io";\n'
                  'func main() { io.print(helper.value()); }\n')
        factory.write_text(source)
        consumer.write_text(source)
        run("source", ["run", "--no-env", str(consumer)], b"OLD\n")
        products: dict[str, Path] = {}
        for lane, flags in (("program", []), ("aot", ["--aot"])):
            artifact = fixture / (lane + ".vjp")
            run(lane + "-build", ["build", "--no-env", str(factory), "--emit", "program",
                                 *flags, "-o", str(artifact)])
            run(lane + "-run", ["run", "--no-env", str(artifact)], b"OLD\n")
            products[lane] = artifact
        # This provider has no standard-library import. The consumer composes
        # its executable package with the ordinary installed standard provider.
        provider_factory = fixture / "providerFactory.vj"
        provider_factory.write_text('import helper from "./helper.vj";\n'
                                    'func main() -> string { helper.next(); return helper.value(); }\n')
        provider_product = fixture / "provider.vjp"
        provider_interface = fixture / "provider.vjsi"
        run("provider-build", ["build", "--no-env", str(provider_factory), "--emit", "program",
                               "-o", str(provider_product)])
        run("provider-interface", ["build", "--no-env", str(provider_factory),
                                   "--emit", "semantic-interface", "-o", str(provider_interface)],
            extra={"VJ_BYTECODE_AGGREGATE_OUTPUT": str(provider_product)})
        provider_environment = {"VJ_APPLICATION_SEMANTIC_PACK": str(provider_interface)}
        variants = {
            "providerDirect": source,
            "providerNamedValue": (
                'import { value as fetch } from "./helper.vj";\nimport io from "std.io";\n'
                'func main() { let operation: func() -> string = fetch; io.print(operation()); }\n'),
            "providerMutableState": (
                'import helper from "./helper.vj";\nimport io from "std.io";\n'
                'func main() { let first = helper.next(); let second = helper.next(); '
                'if first == 41 && second == 42 { io.print("STATE"); } else { io.print("INVALID"); } }\n'),
            "providerGlobalValue": (
                'import helper from "./helper.vj";\nimport io from "std.io";\n'
                'let operation: func() -> string = helper.value;\n'
                'func main() { io.print(operation()); }\n'),
        }
        for label, text in variants.items():
            expected = b"STATE\n" if label == "providerMutableState" else b"OLD\n"
            variant = fixture / (label + ".vj")
            variant.write_text(text)
            run(label + "-source", ["run", "--no-env", str(variant)], expected, provider_environment)
            for lane, flags in (("program", []), ("aot", ["--aot"])):
                product = fixture / (label + "-" + lane + ".vjp")
                run(label + "-" + lane + "-build", ["build", "--no-env", str(variant),
                                                   "--emit", "program", *flags, "-o", str(product)],
                    extra=provider_environment)
                run(label + "-" + lane + "-run", ["run", "--no-env", str(product)], expected,
                    provider_environment)
        for basename in ("json", "string"):
            # Standard-looking user basenames confer no executable std owner.
            collision_factory = fixture / (basename + ".vj")
            collision_factory.write_text(provider_factory.read_text())
            collision_product = fixture / (basename + ".vjp")
            collision_interface = fixture / (basename + ".vjsi")
            run(basename + "-provider-build", ["build", "--no-env", str(collision_factory),
                                              "--emit", "program", "-o", str(collision_product)])
            run(basename + "-provider-interface", ["build", "--no-env", str(collision_factory),
                                                  "--emit", "semantic-interface", "-o", str(collision_interface)],
                extra={"VJ_BYTECODE_AGGREGATE_OUTPUT": str(collision_product)})
            run(basename + "-provider-compose", ["run", "--no-env", str(fixture / "providerDirect.vj")],
                b"OLD\n", {"VJ_APPLICATION_SEMANTIC_PACK": str(collision_interface)})
        # Equal metadata cannot authorize an obsolete checked source generation.
        for label, changed_source, old, new, affected_consumer, expected in (
            ("transitive-content", fixture / "blue/value.vj", b'"OLD"', b'"NEW"',
             consumer, b"NEW\n"),
            ("direct-content", fixture / "helper.vj", b"counter = 40", b"counter = 30",
             fixture / "providerMutableState.vj", b"INVALID\n"),
        ):
            original_source = changed_source.read_bytes()
            original_stat = changed_source.stat()
            if original_source.count(old) != 1 or len(old) != len(new):
                raise AssertionError("mutation must change exactly one equal-size source value")
            changed_source.write_bytes(original_source.replace(old, new))
            os.utime(changed_source, ns=(original_stat.st_atime_ns, original_stat.st_mtime_ns))
            if (changed_source.stat().st_size != original_stat.st_size or
                    changed_source.stat().st_mtime_ns != original_stat.st_mtime_ns):
                raise AssertionError("source mutation did not preserve metadata")
            run(label + "-source", ["run", "--no-env", str(affected_consumer)], expected)
            run(label + "-provider", ["run", "--no-env", str(affected_consumer)],
                extra=provider_environment, reject=True)
            for lane, flags in (("program", []), ("aot", ["--aot"])):
                product = fixture / (label + "-invalid-" + lane + ".vjp")
                run(label + "-" + lane, ["build", "--no-env", str(affected_consumer),
                                         "--emit", "program", *flags, "-o", str(product)],
                    extra=provider_environment, reject=True)
                if product.exists() or Path(str(product) + ".manifest").exists():
                    raise AssertionError("stale provider published an executable artifact")
            changed_source.write_bytes(original_source)
            os.utime(changed_source, ns=(original_stat.st_atime_ns, original_stat.st_mtime_ns))
            restored = b"STATE\n" if label == "direct-content" else b"OLD\n"
            run(label + "-restored", ["run", "--no-env", str(affected_consumer)],
                restored, provider_environment)
            os.utime(changed_source, ns=(original_stat.st_atime_ns,
                                        original_stat.st_mtime_ns + 1_000_000_000))
            run(label + "-touched", ["run", "--no-env", str(affected_consumer)],
                restored, provider_environment)
            os.utime(changed_source, ns=(original_stat.st_atime_ns, original_stat.st_mtime_ns))
        manifest["version"] = "1.0.1"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        run("provider-version-source", ["run", "--no-env", str(consumer)], b"OLD\n")
        run("provider-version-stale", ["run", "--no-env", str(consumer)],
            extra=provider_environment, reject=True)
        manifest["version"] = "1.0.0"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        dependency_manifest = fixture / "blue/vj.json"
        dependency_manifest_bytes = dependency_manifest.read_bytes()
        dependency_manifest.unlink()
        run("provider-missing-owner", ["run", "--no-env", str(consumer)],
            extra=provider_environment, reject=True)
        dependency_manifest.write_bytes(dependency_manifest_bytes)
        manifest_path.write_text("{\n")
        run("provider-malformed-owner", ["run", "--no-env", str(consumer)],
            extra=provider_environment, reject=True,
            rejection_diagnostic=("Error: authenticated application semantic pack rejected: " + str(provider_interface) + "\n").encode())
        manifest_path.write_text(json.dumps(manifest) + "\n")
        # Exercise manifest freshness independently of the known shared-owner
        # case below; a different failing gate must not hide stale execution.
        manifest["dependencies"]["service"]["path"] = "./red"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        run("provider-changed-manifest-source", ["run", "--no-env", str(consumer)], b"NEW\n")
        run("provider-stale-interface", ["run", "--no-env", str(consumer)],
            extra=provider_environment, reject=True)
        refreshed_product = fixture / "providerRed.vjp"
        refreshed_interface = fixture / "providerRed.vjsi"
        run("provider-red-build", ["build", "--no-env", str(provider_factory), "--emit", "program",
                                   "-o", str(refreshed_product)])
        run("provider-red-interface", ["build", "--no-env", str(provider_factory),
                                       "--emit", "semantic-interface", "-o", str(refreshed_interface)],
            extra={"VJ_BYTECODE_AGGREGATE_OUTPUT": str(refreshed_product)})
        renewed_environment = {"VJ_APPLICATION_SEMANTIC_PACK": str(refreshed_interface)}
        run("provider-red-source", ["run", "--no-env", str(consumer)], b"NEW\n", renewed_environment)
        for lane, flags in (("program", []), ("aot", ["--aot"])):
            product = fixture / ("providerRed-" + lane + ".vjp")
            run("provider-red-" + lane + "-build", ["build", "--no-env", str(consumer),
                                                   "--emit", "program", *flags, "-o", str(product)],
                extra=renewed_environment)
            run("provider-red-" + lane + "-run", ["run", "--no-env", str(product)], b"NEW\n",
                renewed_environment)
        manifest["dependencies"]["service"]["path"] = "./blue"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        library = fixture / "library"
        library.mkdir()
        (library / "nestedValue.vj").write_text('export func value() -> string { return "OWNED"; }\n')
        nested_factory = fixture / "nestedFactory.vj"
        nested_consumer = fixture / "nestedConsumer.vj"
        nested_factory.write_text('import helper from "./library/nestedValue.vj";\n'
                                  'func main() -> string { return helper.value(); }\n')
        nested_consumer.write_text('import helper from "./library/nestedValue.vj";\n'
                                   'import io from "std.io";\nfunc main() { io.print(helper.value()); }\n')
        nested_product = fixture / "nested.vjp"
        nested_interface = fixture / "nested.vjsi"
        run("nested-provider-build", ["build", "--no-env", str(nested_factory), "--emit", "program",
                                      "-o", str(nested_product)])
        run("nested-provider-interface", ["build", "--no-env", str(nested_factory),
                                          "--emit", "semantic-interface", "-o", str(nested_interface)],
            extra={"VJ_BYTECODE_AGGREGATE_OUTPUT": str(nested_product)})
        nested_environment = {"VJ_APPLICATION_SEMANTIC_PACK": str(nested_interface)}
        run("nested-provider-source", ["run", "--no-env", str(nested_consumer)], b"OWNED\n", nested_environment)
        nested_manifest = library / "vj.json"
        nested_manifest.write_text(json.dumps({"manifestVersion": 1, "name": "nested", "version": "1.0.0",
                                               "entry": "nestedValue.vj", "exports": {".": "nestedValue.vj"}}) + "\n")
        run("nested-new-owner-stale", ["run", "--no-env", str(nested_consumer)],
            extra=nested_environment, reject=True,
            rejection_diagnostic=b"Error: package discovery failed: Package discovery could not resolve import: ./library/nestedValue.vj\n")
        nested_manifest.unlink()
        interface = fixture / "application.vjsi"
        run("interface-build", ["build", "--no-env", str(factory), "--emit", "semantic-interface",
                                "-o", str(interface)],
            extra={"VJ_BYTECODE_AGGREGATE_OUTPUT": str(products["program"])})
        package_environment = {"VJ_APPLICATION_SEMANTIC_PACK": str(interface)}
        run("interface-source", ["run", "--no-env", str(consumer)], b"OLD\n", package_environment)
        manifest["dependencies"]["service"]["path"] = "./red"
        manifest_path.write_text(json.dumps(manifest) + "\n")
        run("changed-manifest-source", ["run", "--no-env", str(consumer)], b"NEW\n")
        run("stale-interface", ["run", "--no-env", str(consumer)],
            extra=package_environment, reject=True)
        finish("passed-scoped")
        print(f"Artifact reference publication passed: {len(results)} CLI acquisitions")
    except BaseException as failure:
        finish("failed", str(failure))
        raise


if __name__ == "__main__":
    main()
