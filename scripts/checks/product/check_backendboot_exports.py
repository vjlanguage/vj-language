#!/usr/bin/env python3
"""Check every declared backendBoot export in an installed source-free package."""

import argparse
import json
from pathlib import Path
import subprocess


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--consumer", required=True, type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.vj.resolve(strict=True)
    consumer = args.consumer.resolve(strict=True)
    package = consumer / "vj_packages/backendBoot"
    if list(package.rglob("*.vj")):
        parser.error("installed backendBoot package still contains source files")
    manifest = json.loads((package / "vj.json").read_text())
    exports = manifest["exports"]
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    rows = []

    def run(label: str, *argv: str) -> int:
        result = subprocess.run([str(binary), *argv], cwd=consumer,
                                capture_output=True, text=True, timeout=120, check=False)
        rows.append({"label": label, "argv": list(argv), "exit": result.returncode,
                     "stdout": result.stdout, "stderr": result.stderr})
        (evidence / "commands.json").write_text(json.dumps(rows, indent=2) + "\n")
        return result.returncode

    calls = {
        ".": "provider.createApp()",
        "./request": "provider.trustHops(1)",
        "./response": "provider.statusMessage(200)",
        "./body": "provider.jsonParser()",
        "./files": "provider.fileOptions()",
        "./proxy": 'provider.settingInteger("5", 0)',
        "./mime": 'provider.mimeType("json")',
    }
    for export in exports:
        name = "root" if export == "." else export.removeprefix("./")
        specifier = "backendBoot" if export == "." else f"backendBoot/{name}"
        source = consumer / f"export-{name}.vj"
        statement = f"let value = {calls[export]}; " if export in calls else ""
        source.write_text(f'import provider from "{specifier}"; '
                          f'func main() -> int {{ {statement}return 0; }}\n')
        if run(f"{name}-source", "run", str(source)):
            continue
        checked = consumer / f"export-{name}.vjp"
        if run(f"{name}-build", "build", str(source), "--emit", "program",
               "-o", str(checked)):
            continue
        run(f"{name}-checked", "run", str(checked))
    expected = len(exports) * 3
    accepted = len(rows) == expected and all(row["exit"] == 0 for row in rows)
    (evidence / "result.json").write_text(json.dumps({
        "accepted": accepted, "declaredExports": list(exports),
        "commands": len(rows), "expectedCommands": expected}, indent=2) + "\n")
    return 0 if accepted else 1


if __name__ == "__main__":
    raise SystemExit(main())
