#!/usr/bin/env python3
"""Run a compiled two-export package without provider source files."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


def write(path: Path, contents: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(contents, encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    commands: list[dict[str, object]] = []

    def run(label: str, cwd: Path, *arguments: str) -> subprocess.CompletedProcess[str]:
        result = subprocess.run([str(binary), *arguments], cwd=cwd, text=True,
                                capture_output=True, timeout=120, check=False)
        commands.append({"label": label, "cwd": str(cwd), "arguments": list(arguments),
                         "exit": result.returncode, "stdout": result.stdout,
                         "stderr": result.stderr})
        return result

    with tempfile.TemporaryDirectory(prefix="vj-binary-package-") as temporary:
        root = Path(temporary)
        producer = root / "producer"
        consumer = root / "consumer"
        package = consumer / "vj_packages" / "provider"
        manifest = {
            "manifestVersion": 1,
            "name": "provider",
            "version": "1.0.0",
            "entry": "src/factory.vj",
            "exports": {".": "src/core.vj", "./extras": "src/extras.vj"},
            "checked": {"interface": "interfaces/provider.vjsi",
                        "program": "programs/provider.vjp"},
        }
        write(producer / "vj.json", json.dumps(manifest) + "\n")
        write(producer / "src/core.vj",
              'import extras from "./extras.vj"; '
              'export func rootValue() -> string { return extras.extraValue(); }\n')
        write(producer / "src/extras.vj", 'export func extraValue() -> string { return "EXTRA"; }\n')
        write(producer / "src/factory.vj",
              'import core from "./core.vj"; import extras from "./extras.vj"; '
              'func main() -> int { return 0; }\n')
        program = producer / manifest["checked"]["program"]
        interface = producer / manifest["checked"]["interface"]
        program.parent.mkdir(parents=True)
        interface.parent.mkdir(parents=True)
        result = run("producer-program", producer, "build", str(producer / "src/factory.vj"),
                     "--emit", "program", "-o", str(program))
        if result.returncode:
            (evidence / "commands.json").write_text(json.dumps(commands, indent=2) + "\n")
            return 1
        result = run("producer-interface", producer, "build", str(producer / "src/factory.vj"),
                     "--emit", "semantic-interface", "-o", str(interface))
        if result.returncode:
            (evidence / "commands.json").write_text(json.dumps(commands, indent=2) + "\n")
            return 1

        package.mkdir(parents=True)
        for relative in ("vj.json", manifest["checked"]["program"],
                         manifest["checked"]["interface"]):
            target = package / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(producer / relative, target)
        write(package / "LICENSE", "Private fixture license.\n")
        write(consumer / "vj.json", json.dumps({
            "manifestVersion": 1, "name": "consumer", "version": "1.0.0",
            "entry": "root.vj", "exports": {".": "root.vj"},
            "dependencies": {"provider": {"path": "vj_packages/provider"}},
        }) + "\n")
        write(consumer / "root.vj",
              'import provider from "provider"; import io from "std.io"; '
              'func main() { io.print(provider.rootValue()); }\n')
        write(consumer / "subpath.vj",
              'import extras from "provider/extras"; import io from "std.io"; '
              'func main() { io.print(extras.extraValue()); }\n')
        for relative in ("src/factory.vj", "src/core.vj", "src/extras.vj"):
            target = package / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(producer / relative, target)
        source_root = run("source-backed-root", consumer, "run", str(consumer / "root.vj"))
        source_subpath = run("source-backed-subpath", consumer, "run",
                             str(consumer / "subpath.vj"))
        for relative in ("src/factory.vj", "src/core.vj", "src/extras.vj"):
            (package / relative).unlink()
        (package / "src").rmdir()
        source_files = sorted(str(path.relative_to(package)) for path in package.rglob("*.vj"))
        results = {
            "providerSourceFiles": source_files,
            "root": run("consumer-root", consumer, "run", str(consumer / "root.vj")),
            "subpath": run("consumer-subpath", consumer, "run", str(consumer / "subpath.vj")),
        }
        root_program = consumer / "root.vjp"
        subpath_program = consumer / "subpath.vjp"
        root_build = run("consumer-root-build", consumer, "build", str(consumer / "root.vj"),
                         "--emit", "program", "-o", str(root_program))
        subpath_build = run("consumer-subpath-build", consumer, "build",
                            str(consumer / "subpath.vj"), "--emit", "program", "-o",
                            str(subpath_program))
        root_checked = run("consumer-root-checked", consumer, "run", str(root_program)) \
            if root_build.returncode == 0 else None
        subpath_checked = run("consumer-subpath-checked", consumer, "run", str(subpath_program)) \
            if subpath_build.returncode == 0 else None
        write(consumer / "undeclared.vj",
              'import private from "provider/private"; func main() -> int { return 0; }\n')
        undeclared = run("undeclared-subpath", consumer, "run", str(consumer / "undeclared.vj"))
        installed_program = package / manifest["checked"]["program"]
        installed_program.unlink()
        missing_program = run("missing-program", consumer, "run", str(consumer / "root.vj"))
        shutil.copy2(program, installed_program)
        installed_program.write_bytes(b"invalid checked program")
        altered_program = run("altered-program", consumer, "run", str(consumer / "root.vj"))
        shutil.copy2(program, installed_program)
        installed_interface = package / manifest["checked"]["interface"]
        installed_interface.write_bytes(b"invalid checked interface")
        altered_interface = run("altered-interface", consumer, "run", str(consumer / "root.vj"))
        accepted = (source_root.returncode == 0 and source_root.stdout == "EXTRA\n" and
                    source_subpath.returncode == 0 and source_subpath.stdout == "EXTRA\n" and
                    not source_files and results["root"].returncode == 0 and
                    results["root"].stdout == "EXTRA\n" and
                    results["subpath"].returncode == 0 and
                    results["subpath"].stdout == "EXTRA\n" and
                    root_checked is not None and root_checked.returncode == 0 and
                    root_checked.stdout == "EXTRA\n" and
                    subpath_checked is not None and subpath_checked.returncode == 0 and
                    subpath_checked.stdout == "EXTRA\n" and
                    undeclared.returncode != 0 and missing_program.returncode != 0 and
                    altered_program.returncode != 0 and altered_interface.returncode != 0)
        (evidence / "commands.json").write_text(json.dumps(commands, indent=2) + "\n")
        (evidence / "result.json").write_text(json.dumps({"accepted": accepted,
             "providerSourceFiles": source_files}, indent=2) + "\n")
        return 0 if accepted else 1


if __name__ == "__main__":
    raise SystemExit(main())
