#!/usr/bin/env python3
"""
Lock the public runtime/stdlib performance claim boundary to the canonical
 runtime and allocator benchmark graph.

This Stage 9 check keeps public runtime/stdlib performance wording tied to:
- the canonical `build/tests/midend_backend_runtime.zig` `bench-runtime` benchmark lane
- the canonical `build/benchmarks.zig` `bench-memory` benchmark lane
- explicitly scoped stdlib-heavy benchmark commands only when the claim stays
  on that exact named lane

It prevents public docs from quietly promoting broad runtime competitiveness,
generic stdlib speed promises, JSON benchmark snapshots, shell wrappers, or
ad-hoc perf notes into product-facing claims before release evidence exists.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_memory_step = b.step("bench-memory",',
    'const bench_runtime_step = b.step("bench-runtime",',
    'bench_runtime_step.dependOn(&run_runtime_bench.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-runtime-stdlib-performance-claims:",
    "\t@python3 scripts/checks/release/check_release_runtime_stdlib_performance_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Runtime And Stdlib Performance Claims",
    "For Stage 9, the public runtime/stdlib performance contract is intentionally narrower than the broader implementation story until named baseline targets and archived release evidence exist.",
    "The current public claim surface includes only three maintained lanes: `zig build bench-runtime` for runtime throughput/startup behavior on the canonical C++ runtime surfaces in `src/runtime/*.cpp` and `src/vm/*.cpp`; `zig build -Dmimalloc=true bench-memory` for allocator and RSS claims on the shipped allocator facade; and one explicitly named stdlib-heavy benchmark or smoke lane only when the surrounding claim stays scoped to that exact command and module family.",
    "Do not turn those lanes into generic product-wide promises: no public doc or release note may claim low startup overhead, low memory usage, fast JSON/package/config/stdlib throughput, or broad runtime competitiveness unless the exact statement points at recorded evidence from the matching owned benchmark lane.",
    "Treat `benchmarks/benchmark_cpp20.json`, `benchmarks/benchmark_dispatch.json`, `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, and ad-hoc local perf notes as maintainer evidence or internal comparison material only; they do not define public runtime/stdlib performance claims until a future change promotes them together with release evidence and an explicit support statement.",
    "If a public-facing document needs one concrete runtime/stdlib performance example before broader baselines exist, point at `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, or one explicitly named stdlib-heavy benchmark command whose scope matches the claim exactly.",
    "Run `make check-release-runtime-stdlib-performance-claims` after editing this section, `build.zig` runtime/memory benchmark ownership, public runtime/stdlib performance wording, or the related README/FAQ claim surfaces so the public claim boundary stays tied to the real canonical benchmark graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-runtime-stdlib-performance-claims` after editing public runtime/stdlib performance docs, `build.zig` runtime or memory benchmark ownership, or README/FAQ performance wording.",
    "- Treat `docs/project/RELEASE.md#public-runtime-and-stdlib-performance-claims` as the canonical owner for the current Stage 9 public runtime/stdlib performance boundary: the public claim surface is limited to `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, and explicitly scoped stdlib-heavy benchmark commands, while benchmark JSON snapshots, shell wrappers, and ad-hoc perf notes remain internal-only until promoted with release evidence.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "A systems-oriented scripting language designed for game development, web development, and typed application/runtime workflows.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "Stage 9 keeps public performance claims intentionally narrow:",
    "- **`zig build bench-runtime`** is the owned runtime throughput/startup lane",
    "- **`zig build bench-memory`** is the owned allocator and memory/RSS lane",
    "- **Explicitly named stdlib-heavy benchmark commands** are public only when the claim stays scoped to that exact command",
    "Do not treat generic language-comparison claims as release-ready proof yet. Exact performance depends on the specific use case and the named benchmark lane behind the claim. See [docs/project/RELEASE.md#public-runtime-and-stdlib-performance-claims](../project/RELEASE.md#public-runtime-and-stdlib-performance-claims).",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (
        (repo_root / "build/benchmarks.zig").read_text(encoding="utf-8", errors="ignore")
        + (repo_root / "build/tests/midend_backend_runtime.zig").read_text(encoding="utf-8", errors="ignore")
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig runtime/stdlib performance anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile runtime/stdlib performance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release runtime/stdlib performance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing runtime/stdlib performance line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README runtime/stdlib performance line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ runtime/stdlib performance line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
