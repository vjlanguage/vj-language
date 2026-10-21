"""Ordinary source-launch freshness oracle; all raw acquisitions remain in evidence."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[3]
MARKER = "MULTI_PACKAGE_OWNER_PASS\n"


def check(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


class Acquisition:
    def __init__(self, binary: Path, evidence: Path, timeout_seconds: float = 120) -> None:
        self.binary = binary.resolve()
        self.producer_digest = hashlib.sha256(self.binary.read_bytes()).hexdigest()
        self.timeout_seconds = timeout_seconds
        self.evidence = evidence.resolve()
        self.evidence.mkdir(parents=True, exist_ok=True)
        self.results: list[dict] = []

    def run(self, label: str, args: list[str], expected: int, lane: str | None,
            expected_output: str | None = None) -> None:
        trace = self.evidence / (label + ".trace.jsonl")
        environment = os.environ.copy()
        environment.pop("VJ_RUN_CACHE", None)
        environment.pop("VJ_RUN_USE_ADJACENT_ARTIFACT", None)
        environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        command = [str(self.binary), *args]
        start = time.monotonic()
        (self.evidence / (label + ".json")).write_text(json.dumps({"command": command, "status": "launching"}) + "\n")
        process = subprocess.Popen(command, cwd=ROOT, env=environment, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, text=True, start_new_session=True)
        timed_out = False
        try:
            stdout, stderr = process.communicate(timeout=self.timeout_seconds)
        except subprocess.TimeoutExpired:
            timed_out = True
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                stdout, stderr = process.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                stdout, stderr = process.communicate()
        (self.evidence / (label + ".stdout")).write_text(stdout)
        (self.evidence / (label + ".stderr")).write_text(stderr)
        record = {"command": command, "exit": process.returncode, "timedOut": timed_out,
                  "producerSha256": self.producer_digest,
                  "secondsDiagnosticOnly": time.monotonic() - start}
        (self.evidence / (label + ".json")).write_text(json.dumps(record, indent=2) + "\n")
        check(not timed_out, f"{label}: timeout, raw output and command retained")
        phases = {json.loads(line).get("phase") for line in trace.read_text().splitlines()}
        record["phases"] = sorted(phase for phase in phases if phase is not None)
        (self.evidence / (label + ".json")).write_text(json.dumps(record, indent=2) + "\n")
        check(process.returncode == expected, f"{label}: wrong exit, see retained raw output")
        if args[0] == "run":
            output = expected_output if expected_output is not None else (MARKER if expected == 0 else "")
            check(stdout == output, f"{label}: wrong output/effect")
            if lane == "artifact":
                check("artifact.execution-image-decode" in phases and "source.parse" not in phases,
                      f"{label}: unchanged package did not use artifact")
            elif lane == "source":
                check("source.parse" in phases and "artifact.execution-image-decode" not in phases,
                      f"{label}: stale package reached artifact execution")
        self.results.append({"label": label, "exit": process.returncode, "lane": lane})

    def fixture(self, name: str) -> Path:
        target = self.evidence / name
        shutil.copytree(ROOT / "tests/integration/multiPackageOwner", target)
        return target

    def build(self, name: str, entry: Path, output: Path | None = None) -> Path:
        artifact = output or entry.with_suffix(".vjp")
        self.run(name + "-build", ["build", str(entry), "--emit", "program", "-o", str(artifact)], 0, None)
        return artifact


def write_manifest(path: Path, value: dict) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n")


def main() -> None:
    acquisition = Acquisition(Path(sys.argv[1]), Path(sys.argv[2]))
    for case in ("dependency", "exports", "version", "name", "nested", "schema"):
        fixture = acquisition.fixture(case)
        entry = fixture / "app/entry.vj"
        manifest = fixture / "app/vj.json"
        if case == "nested":
            entry.parent.joinpath("src").mkdir()
            entry.rename(entry.parent / "src/entry.vj")
            entry = entry.parent / "src/entry.vj"
            data = json.loads(manifest.read_text())
            data["entry"] = data["exports"]["."] = "src/entry.vj"
            write_manifest(manifest, data)
        acquisition.build(case, entry)
        acquisition.run(case + "-before", ["run", str(entry)], 0, "artifact")
        saved = manifest.read_bytes()
        provider = fixture / "blue/vj.json"
        saved_provider = provider.read_bytes()
        if case == "schema":
            data = json.loads(manifest.read_text())
            data["manifestVersion"] = 2
            write_manifest(manifest, data)
        elif case == "dependency":
            data = json.loads(manifest.read_text())
            del data["dependencies"]["blue"]
            write_manifest(manifest, data)
        elif case in ("exports", "version", "name"):
            data = json.loads(provider.read_text())
            if case == "exports":
                data["exports"] = {}
            else:
                data[case] = "2.0.0" if case == "version" else "differentOwner"
            write_manifest(provider, data)
        else:
            write_manifest(entry.parent / "vj.json", {
                "manifestVersion": 1, "name": "nested", "version": "1.0.0",
                "entry": "entry.vj", "exports": {".": "entry.vj"}})
        acquisition.run(case + "-after", ["run", str(entry)], 0 if case == "version" else 1, "source")
        manifest.write_bytes(saved)
        provider.write_bytes(saved_provider)
        if case == "nested":
            (entry.parent / "vj.json").unlink()
        # Restoring bytes can change mtimes: rebuild then prove fresh reuse.
        acquisition.build(case + "-restored", entry)
        acquisition.run(case + "-restored", ["run", str(entry)], 0, "artifact")

    for case in ("dependency-symlink", "export-symlink"):
        fixture = acquisition.fixture(case)
        entry = fixture / "app/entry.vj"
        blue = fixture / "blue"
        entry.write_text(entry.read_text().replace(
            '    let red = redParser()',
            '    let red = redParser()\n    if blue("42", 3) == 43 { io.print("RETARGETED_PATH_PASS") return 0 }'))
        if case == "dependency-symlink":
            shutil.copytree(blue, fixture / "alternateBlue")
            alternate = fixture / "alternateBlue/index.vj"
            alternate.write_text(alternate.read_text().replace("return 42", "return 43"))
            link = fixture / "selectedBlue"
            link.symlink_to(blue, target_is_directory=True)
            manifest = fixture / "app/vj.json"
            data = json.loads(manifest.read_text())
            data["dependencies"]["blue"]["path"] = "../selectedBlue"
            write_manifest(manifest, data)
            destination = fixture / "alternateBlue"
        else:
            (blue / "index.vj").rename(blue / "first.vj")
            (blue / "second.vj").write_text((blue / "first.vj").read_text().replace("return 42", "return 43"))
            link = blue / "index.vj"
            link.symlink_to(blue / "first.vj")
            destination = blue / "second.vj"
        acquisition.build(case, entry)
        acquisition.run(case + "-before", ["run", str(entry)], 0, "artifact")
        link.unlink()
        link.symlink_to(destination, target_is_directory=destination.is_dir())
        acquisition.run(case + "-after", ["run", str(entry)], 0, "source", "RETARGETED_PATH_PASS\n")

    fixture = acquisition.fixture("sidecar")
    entry = fixture / "app/entry.vj"
    artifact = acquisition.build("sidecar", entry)
    sidecar = Path(str(artifact) + ".manifest")
    original = sidecar.read_text()
    malformed = {
        "bad-digest": original.replace(next(line for line in original.splitlines() if line.startswith("artifact\t")).split("\t")[-1], "z" * 64, 1),
        "bad-integer": original.replace("artifact\t", "artifact\t1x", 1),
        "duplicate-empty-count": "resolution-count=\n" + original,
        "oversized-line": "x" * 131073 + "\n" + original,
        "old-format": original.replace("format=vj-checked-package/v4", "format=vj-checked-package/v3", 1),
    }
    for case, text in malformed.items():
        sidecar.write_text(text)
        acquisition.run(case, ["run", str(entry)], 0, "source")
    sidecar.write_text(original)
    acquisition.run("sidecar-restored", ["run", str(entry)], 0, "artifact")

    first_bytes, first_stat = artifact.read_bytes(), artifact.stat()
    source = fixture / "blue/index.vj"
    source_bytes, source_stat = source.read_bytes(), source.stat()
    source.write_text(source.read_text().replace("return 42", "return 43"))
    other = acquisition.build("replacement", entry, fixture / "other.program")
    source.write_bytes(source_bytes)
    os.utime(source, ns=(source_stat.st_atime_ns, source_stat.st_mtime_ns))
    check(other.stat().st_size == len(first_bytes), "replacement oracle needs equal-size valid artifacts")
    artifact.write_bytes(other.read_bytes())
    os.utime(artifact, ns=(first_stat.st_atime_ns, first_stat.st_mtime_ns))
    acquisition.run("valid-artifact-replacement", ["run", str(entry)], 0, "source")
    artifact.write_bytes(first_bytes)
    os.utime(artifact, ns=(first_stat.st_atime_ns, first_stat.st_mtime_ns))
    acquisition.run("valid-artifact-restored", ["run", str(entry)], 0, "artifact")
    check(hashlib.sha256(acquisition.binary.read_bytes()).hexdigest() == acquisition.producer_digest,
          "producer changed during acquisition")
    report = {"status": "passed scoped resolution/artifact identity oracle",
              "producerSha256": acquisition.producer_digest,
              "results": acquisition.results, "performanceMetrics": "unknown", "nodeRatios": "unknown"}
    (acquisition.evidence / "results.json").write_text(json.dumps(report, indent=2) + "\n")
    print(report["status"])


if __name__ == "__main__":
    main()
