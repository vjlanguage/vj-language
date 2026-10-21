#!/usr/bin/env python3
"""Summarize attributed phase costs from a current VJ service acquisition."""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import tarfile
from collections import defaultdict
from pathlib import Path
from typing import Any


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class TraceSource:
    """Read traces from an expanded cohort or an authenticated archive."""

    def __init__(self, root: Path) -> None:
        self.root = root
        self.archive: tarfile.TarFile | None = None
        self.members: dict[str, dict[str, Any]] = {}
        if root.is_file() and root.name.endswith((".tar.gz", ".tgz")):
            manifest_path = root.with_name(root.name.removesuffix(".tar.gz") + ".manifest.json")
            if not manifest_path.is_file():
                raise SystemExit(f"phase cost report: missing archive manifest {manifest_path}")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            expected_archive = manifest.get("archiveSha256")
            digest = hashlib.file_digest(root.open("rb"), "sha256").hexdigest()
            if digest != expected_archive:
                raise SystemExit(f"phase cost report: archive digest mismatch {root}")
            self.members = {entry["path"]: entry for entry in manifest.get("entries", [])}
            self.archive = tarfile.open(root, "r:gz")

    def read(self, relative: str) -> tuple[str, bytes]:
        if self.archive is None:
            path = self.root / relative
            if not path.is_file():
                raise SystemExit(f"phase cost report: missing trace {path}")
            return str(path), path.read_bytes()
        entry = self.members.get(relative)
        if entry is None:
            raise SystemExit(f"phase cost report: archive manifest missing {relative}")
        member = self.archive.getmember(relative)
        payload = self.archive.extractfile(member)
        if payload is None:
            raise SystemExit(f"phase cost report: cannot read archive member {relative}")
        data = payload.read()
        if len(data) != entry["bytes"] or sha256_bytes(data) != entry["sha256"]:
            raise SystemExit(f"phase cost report: member digest mismatch {relative}")
        return f"{self.root.name}:{relative}", data

    def close(self) -> None:
        if self.archive is not None:
            self.archive.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = args.evidence.resolve()
    source = TraceSource(root)
    report: dict[str, Any] = {
        "schema": "vj.startup-cost-attribution.v1",
        "scope": "current ReleaseFast VJ-only Blog API trace attribution",
        "sourceEvidence": str(root),
        "nodeComparisons": "not run",
        "ratios": "unknown",
        "performanceAcceptance": "unknown",
        "lanes": {},
    }
    phases = (
        "cpp.package-discovery",
        "cpp.package-admission.total",
        "artifact.load",
        "artifact.complete-unit-decode",
        "artifact.complete-unit.catalog-decode",
        "artifact.complete-unit.storage-link",
        "artifact.complete-unit.optimized-publish",
        "artifact.complete-unit.tables-reencode",
        "artifact.complete-unit.tables-encode",
        "artifact.complete-unit.tables-compare",
        "artifact.optimized.publish-pass",
        "artifact.optimized.metadata-rebuild",
        "artifact.optimized.baseline-republish",
        "cpp.admission.initial",
        "cpp.admission.forwarding-rewrite",
        "cpp.admission.forwarding-recheck",
        "cpp.admission.leaf-rewrite",
        "cpp.admission.leaf-recheck",
        "cpp.admission.region-rewrite",
        "cpp.admission.region-recheck",
        "cpp.admission.functions",
        "cpp.scheduler.advance",
        "cpp.component-gc.collect.complete",
    )
    for lane in ("source", "program", "aot"):
        trace_name, trace_bytes = source.read(f"{lane}/blog/api/trace.jsonl")
        sums: defaultdict[str, float] = defaultdict(float)
        counts: defaultdict[str, int] = defaultdict(int)
        for line in trace_bytes.decode("utf-8").splitlines():
            record = json.loads(line)
            phase = record.get("phase")
            value = record.get("duration_ms")
            if phase in phases and isinstance(value, (int, float)):
                sums[phase] += value
                counts[phase] += 1
        report["lanes"][lane] = {
            "trace": trace_name,
            "attributedPhases": {
                phase: {"sumMs": round(sums[phase], 3), "samples": counts[phase]}
                for phase in phases
                if phase in sums
            },
        }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    source.close()
    print(json.dumps(report, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
