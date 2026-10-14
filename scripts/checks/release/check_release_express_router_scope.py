#!/usr/bin/env python3
"""
Lock the mounted-router support boundary to the current supported scope.

This focused checker keeps the Stage 9 product todo, the Stage 9C owner doc,
the public framework contract doc, and the stdlib README aligned on one rule:
distinct mounted parent/child param names are supported by default, duplicate
names shadow inner-most, and the unsupported piece is only the separate
Express-style `mergeParams` configuration switch.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] align router caveat wording with current supported scope",
    "`./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj` and `./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterDuplicateParamShadowing.vj` both still pass",
    "Those docs now say the same supported scope explicitly: distinct parent/child param names are flattened together by default on the canonical mounted-router path, duplicate-name reads shadow inner-most, and the unsupported/deferred part is only the separate Express-style `mergeParams` configuration switch.",
    "New focused checker `scripts/checks/release/check_release_express_router_scope.py` plus `Makefile` target `check-release-express-router-scope` now keep that router-scope boundary executable across the product todo, framework contract docs, Stage 9C owner, and stdlib README.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-express-router-scope:",
    "\t@python3 scripts/checks/release/check_release_express_router_scope.py",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "Mounted router params with distinct names are part of the supported GA router contract.",
    "This is the fixed mounted-router behavior on VJ Express, not an opt-in `mergeParams` compatibility mode.",
    "VJ Express does not expose a separate `mergeParams` switch. The current mounted-router scope is fixed instead: distinct parent/child param names flatten together by default, while duplicate param names resolve to the most specific occurrence so inner mounted routes shadow outer mount params deterministically.",
)

REQUIRED_FRAMEWORK_LINES: tuple[str, ...] = (
    "VJ Express now matches the mini-app direction and the `res.links(...)` relation-array contract, but still diverges on two deliberate points: mounted parent/child params with distinct names are flattened together by default with no separate `mergeParams` switch, and `req.route` is still a typed minimal object rather than a clone of Express internals.",
    "This is the fixed mounted-router behavior on the canonical path, not an opt-in `mergeParams` compatibility mode.",
    "VJ does not currently expose a separate `mergeParams` switch; the fixed mounted-router scope is that distinct parent/child params flatten together by default.",
    "| `mergeParams` flag behavior | supported when requested | no separate opt-in/opt-out flag; distinct names flatten by default and duplicate names shadow inner-most | **GA: unsupported as a separate compatibility switch (explicitly deferred)** |",
)

REQUIRED_STAGE9C_LINES: tuple[str, ...] = (
    "VJ keeps one fixed mounted-router scope where distinct parent/child params flatten together by default, there is no separate `mergeParams` switch, duplicate-name shadowing now has a deterministic inner-most-wins rule, and broader request/response lifecycle parity still needs closure",
    "mounted routers already support the fixed VJ contract where distinct parent/child param names flatten together by default and duplicate names shadow inner-most; the unsupported part is the separate Express-style `mergeParams` configuration switch",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def require_lines(label: str, text: str, lines: tuple[str, ...], failures: list[str]) -> None:
    for line in lines:
        print(f"required_{label}={line}")
        if line not in text:
            failures.append(f"missing {label} line: {line}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    readme_text = (repo_root / "stdlib/express/README.md").read_text(encoding="utf-8", errors="ignore")
    framework_text = (repo_root / "docs/express/vj-express-framework.md").read_text(encoding="utf-8", errors="ignore")
    stage9c_text = (repo_root / "docs/stages/stage9c-express-commercial-readiness.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    require_lines("makefile", makefile_text, REQUIRED_MAKE_LINES, failures)
    require_lines("todo", todo_text, REQUIRED_TODO_LINES, failures)
    require_lines("readme", readme_text, REQUIRED_README_LINES, failures)
    require_lines("framework", framework_text, REQUIRED_FRAMEWORK_LINES, failures)
    require_lines("stage9c", stage9c_text, REQUIRED_STAGE9C_LINES, failures)

    if "mergeparams is intentionally absent" in stage9c_text.lower():
        failures.append("Stage 9C still uses the older ambiguous `mergeParams is intentionally absent` caveat wording")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
