#!/usr/bin/env python3
"""Compare benchmark JSON results against a baseline; flag >threshold regressions."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def load_benchmarks(path: Path) -> dict[str, dict]:
    data = json.loads(path.read_text(encoding="utf-8"))
    return {entry["name"]: entry for entry in data.get("benchmarks", [])}


def main() -> int:
    parser = argparse.ArgumentParser(description="Compare benchmark JSON to baseline")
    parser.add_argument("current", type=Path, help="Current benchmark JSON")
    parser.add_argument("baseline", type=Path, help="Baseline benchmark JSON")
    parser.add_argument(
        "--threshold",
        type=float,
        default=5.0,
        help="Regression threshold in percent (mean_ns increase)",
    )
    parser.add_argument(
        "--markdown",
        type=Path,
        help="Optional markdown report output path",
    )
    args = parser.parse_args()

    current = load_benchmarks(args.current)
    baseline = load_benchmarks(args.baseline)

    rows: list[tuple[str, float, float, float, str]] = []
    regressions: list[tuple[str, float]] = []
    missing: list[str] = []

    for name, base in sorted(baseline.items()):
        if name not in current:
            missing.append(name)
            continue
        cur = current[name]
        base_ns = float(base["mean_ns"])
        cur_ns = float(cur["mean_ns"])
        if base_ns <= 0:
            continue
        delta_pct = ((cur_ns - base_ns) / base_ns) * 100.0
        status = "OK"
        if delta_pct > args.threshold:
            status = "REGRESSION"
            regressions.append((name, delta_pct))
        elif delta_pct < -args.threshold:
            status = "IMPROVED"
        rows.append((name, base_ns, cur_ns, delta_pct, status))

    lines = [
        "# Benchmark Comparison",
        "",
        f"- Current: `{args.current}`",
        f"- Baseline: `{args.baseline}`",
        f"- Regression threshold: **{args.threshold:.1f}%** (higher `mean_ns` is worse)",
        "",
        "| Benchmark | Baseline ns | Current ns | Delta % | Status |",
        "|-----------|-------------|------------|---------|--------|",
    ]
    for name, base_ns, cur_ns, delta_pct, status in rows:
        lines.append(
            f"| `{name}` | {base_ns:.2f} | {cur_ns:.2f} | {delta_pct:+.2f} | {status} |"
        )

    if missing:
        lines.extend(["", "## Missing in current run", ""])
        for name in missing:
            lines.append(f"- `{name}`")

    if regressions:
        lines.extend(["", "## Regressions (> threshold)", ""])
        for name, delta_pct in sorted(regressions, key=lambda x: -x[1]):
            lines.append(f"- `{name}`: **+{delta_pct:.2f}%**")
    else:
        lines.extend(["", "## Regressions", "", "None above threshold."])

    report = "\n".join(lines) + "\n"
    print(report)

    if args.markdown:
        args.markdown.write_text(report, encoding="utf-8")

    return 1 if regressions else 0


if __name__ == "__main__":
    sys.exit(main())
