#!/usr/bin/env python3
"""
Lock the current Express/web performance claim boundary to internal-only until
release evidence exists.

This Stage 9 check keeps Express/web performance wording tied to:
- the canonical release policy section in docs/project/RELEASE.md
- the Express product contract in docs/express/vj-express-framework.md
- the maintainer guidance in docs/CONTRIBUTING.md

It prevents perf-lab router/keep-alive scripts and manifests from quietly
turning into public throughput, latency, or capacity claims before one exact
release lane is promoted with archived evidence.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-express-web-performance-claims:",
    "\t@python3 scripts/checks/release/check_release_express_web_performance_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Express, Web, And Perf-Lab Performance Claims",
    "For Stage 9, there is no public Express/web performance claim surface yet.",
    "Treat latency, throughput, concurrency, keep-alive, router-scaling, and deployment-shape statements for VJ Express as internal-only until one exact release lane records archived evidence for the same claim with hardware, build, commit, and pass-threshold metadata.",
    'Do not let public docs or release notes imply web-server competitiveness, route-dispatch scalability, production gateway capacity, or generic "fast Express backend" positioning from perf-lab artifacts alone.',
    "Treat `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, `benchmarks/express/routerProfile.vj`, `examples/express/benchRadixRouter.vj`, and similar keep-alive/router profile paths as perf-lab or maintainer-only tooling; they do not define public performance claims until a future change promotes one exact lane together with release evidence and an explicit support statement.",
    'If a public-facing document must mention Express/web performance before that promotion exists, limit the wording to "experimental/perf-lab measurement exists" and point back to this section instead of implying a supported public baseline.',
    "Run `make check-release-express-web-performance-claims` after editing this section, `docs/express/vj-express-framework.md`, perf-lab benchmark manifests/scripts, or any public Express/web performance wording so the internal-only boundary stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-express-web-performance-claims` after editing public Express/web performance docs, `docs/express/vj-express-framework.md`, or perf-lab benchmark manifests/scripts such as `scripts/benchmarks/express_perf.sh`.",
    "- Treat `docs/project/RELEASE.md#public-express-web-and-perf-lab-performance-claims` as the canonical owner for the current Stage 9 Express/web performance boundary: there is no public Express/web performance claim surface yet, and perf-lab router/keep-alive scripts plus benchmark manifests remain internal-only until one exact lane is promoted with archived release evidence and an explicit support statement.",
)

REQUIRED_EXPRESS_LINES: tuple[str, ...] = (
    "- Stage 9 keeps Express/web performance positioning below the public GA contract for now: router/keep-alive/profile scripts and manifests are perf-lab or maintainer-only until one exact release lane is promoted with archived evidence, so public docs must not imply throughput, latency, or capacity claims from those artifacts alone.",
)

REQUIRED_PERF_SCRIPT_LINES: tuple[str, ...] = (
    "# Express perf-lab timing (macOS/Linux).",
    "# Stage 9C Express surface. It profiles the router-focused perf-lab test",
    "# instead of pretending the GA quick/stress batches are benchmark reports.",
    'echo "=== VJ Express perf-lab ==="',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    express_text = (repo_root / "docs/express/vj-express-framework.md").read_text(encoding="utf-8", errors="ignore")
    perf_script_text = (repo_root / "scripts/benchmarks/express_perf.sh").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Express/web performance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release Express/web performance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing Express/web performance line: {line}")

    for line in REQUIRED_EXPRESS_LINES:
        print(f"required_express={line}")
        if line not in express_text:
            failures.append(f"missing Express framework performance line: {line}")

    for line in REQUIRED_PERF_SCRIPT_LINES:
        print(f"required_perf_script={line}")
        if line not in perf_script_text:
            failures.append(f"missing Express perf script line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
