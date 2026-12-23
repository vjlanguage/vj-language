#!/usr/bin/env python3
"""Build and verify an unpublished source-free backendBoot package archive."""

from __future__ import annotations

import argparse
from contextlib import nullcontext
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile


def write(path: Path, value: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(value, encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--license", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    parser.add_argument("--keep-dir", type=Path)
    args = parser.parse_args()

    vj = args.vj.resolve(strict=True)
    source = args.source.resolve(strict=True)
    license_file = args.license.resolve(strict=True)
    output = args.output.resolve()
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    if output.exists():
        parser.error(f"archive already exists: {output}")
    kept = args.keep_dir.resolve() if args.keep_dir else None
    if kept:
        if kept.exists():
            parser.error(f"retained work directory already exists: {kept}")
        kept.mkdir(parents=True)
    manifest = json.loads((source / "vj.json").read_text(encoding="utf-8"))
    if manifest.get("name") != "backendBoot" or manifest.get("manifestVersion") != 1:
        parser.error("source is not the v1 backendBoot package")
    exports = manifest["exports"]
    if exports.get(".") != manifest.get("entry"):
        parser.error("backendBoot root export must match its entry")
    manifest["checked"] = {
        "interface": "interfaces/backendBoot.vjsi",
        "program": "programs/backendBoot.vjp",
    }
    commands: list[dict[str, object]] = []

    def run(label: str, cwd: Path, *argv: str) -> subprocess.CompletedProcess[str]:
        result = subprocess.run([str(vj), *argv], cwd=cwd, capture_output=True,
                                text=True, timeout=600, check=False)
        commands.append({"label": label, "cwd": str(cwd), "argv": list(argv),
                         "exit": result.returncode, "stdout": result.stdout,
                         "stderr": result.stderr})
        write(evidence / "commands.json", json.dumps(commands, indent=2) + "\n")
        return result

    workspace = nullcontext(str(kept)) if kept else tempfile.TemporaryDirectory(
        prefix="vj-backendboot-binary-")
    with workspace as temporary:
        root = Path(temporary)
        producer = root / "producer"
        producer.mkdir()
        for original in (source / "src").rglob("*.vj"):
            destination = producer / original.relative_to(source)
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(original, destination)
        write(producer / "vj.json", json.dumps(manifest, indent=2) + "\n")
        factory = producer / "privateFactory.vj"
        imports = [f'import module{index} from "./{target}";'
                   for index, target in enumerate(dict.fromkeys(exports.values()))]
        write(factory, "\n".join(imports) + "\nfunc main() -> int { return 0; }\n")
        program = producer / manifest["checked"]["program"]
        interface = producer / manifest["checked"]["interface"]
        program.parent.mkdir(parents=True)
        interface.parent.mkdir(parents=True)
        if run("producer-program", producer, "build", str(factory), "--emit", "program",
               "-o", str(program)).returncode:
            return 1
        if run("producer-interface", producer, "build", str(factory), "--emit",
               "semantic-interface", "-o", str(interface)).returncode:
            return 1

        files = {
            "vj.json": producer / "vj.json",
            manifest["checked"]["program"]: program,
            manifest["checked"]["interface"]: interface,
            "licenses/LICENSE": license_file,
            "licenses/THIRD_PARTY_LICENSES.txt": source / "src/THIRD_PARTY_LICENSES.txt",
            "licenses/MIME-LICENSE.txt": source / "src/MIME-LICENSE.txt",
        }
        output.parent.mkdir(parents=True, exist_ok=True)
        with tarfile.open(output, "w:gz") as archive:
            for relative, path in files.items():
                archive.add(path, arcname=f"backendBoot/{relative}", recursive=False)
        if not kept:
            shutil.rmtree(producer)

        consumer = root / "consumer"
        package = consumer / "vj_packages" / "backendBoot"
        with tarfile.open(output, "r:gz") as archive:
            entries = archive.getmembers()
            expected = {f"backendBoot/{relative}" for relative in files}
            actual = {entry.name for entry in entries}
            if actual != expected or any(not entry.isfile() for entry in entries):
                write(evidence / "inventory.json", json.dumps(sorted(actual), indent=2) + "\n")
                return 1
            for entry in entries:
                relative = Path(entry.name).relative_to("backendBoot")
                destination = package / relative
                destination.parent.mkdir(parents=True, exist_ok=True)
                with archive.extractfile(entry) as original, destination.open("wb") as target:
                    shutil.copyfileobj(original, target)
        write(evidence / "inventory.json", json.dumps(sorted(actual), indent=2) + "\n")
        if list(package.rglob("*.vj")):
            return 1
        write(consumer / "vj.json", json.dumps({
            "manifestVersion": 1, "name": "consumer", "version": "1.0.0",
            "entry": "root.vj", "exports": {".": "root.vj"},
            "dependencies": {"backendBoot": {"path": "vj_packages/backendBoot"}},
        }) + "\n")
        write(consumer / "root.vj",
              'import boot from "backendBoot"; import io from "std.io"; '
              'func main() { let app = boot.createApp(); io.print("BOOT"); }\n')
        write(consumer / "subpath.vj",
              'import mime from "backendBoot/mime"; import io from "std.io"; '
              'func main() { io.print(mime.mimeType("json") ?? ""); }\n')
        checks: dict[str, bool] = {}
        for label, filename, expected_text in (("root", "root.vj", "BOOT\n"),
                                                ("subpath", "subpath.vj", "application/json\n")):
            entry = consumer / filename
            source_result = run(f"consumer-{label}", consumer, "run", str(entry))
            checks[f"{label}Source"] = (source_result.returncode == 0 and
                                        source_result.stdout == expected_text)
            checked = consumer / f"{label}.vjp"
            build_result = run(f"consumer-{label}-build", consumer, "build", str(entry),
                               "--emit", "program", "-o", str(checked))
            checks[f"{label}Build"] = build_result.returncode == 0
            if checks[f"{label}Build"]:
                run_result = run(f"consumer-{label}-checked", consumer, "run", str(checked))
                checks[f"{label}Checked"] = (run_result.returncode == 0 and
                                             run_result.stdout == expected_text)
        accepted = all(checks.values())
        write(evidence / "result.json", json.dumps({"accepted": accepted,
              "checks": checks, "archive": str(output)}, indent=2) + "\n")
        return 0 if accepted else 1


if __name__ == "__main__":
    raise SystemExit(main())
