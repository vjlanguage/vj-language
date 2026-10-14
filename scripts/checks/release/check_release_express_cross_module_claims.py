#!/usr/bin/env python3
"""
Lock Stage 9 Express cross-module fix claims to the current remaining caveat owner.

This focused checker ensures the historical Express archive, the historical Stage 9C
checkpoint note, and the current launch-gate owner all describe the same boundary:
cross-module Express API regressions are fixed, while the remaining lower-layer caveat
lives in the deterministic module / IR launch-gate item.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] align cross-module fix claims with current remaining caveats",
    "`./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj` failed with `IR generation failed: Variable not in IR: last_org_param_value`.",
    "Root cause landed in `src/ir/ir_builder.cpp`: current-program globals are now predeclared before local/exported helper precompile, and inferred globals now reuse semantic symbol types instead of falling back to a placeholder `i64` lane, so helper bodies that mutate module-level Express regression state no longer lose those globals during early IR generation.",
    "New focused checker `scripts/checks/release/check_release_express_cross_module_claims.py` plus `Makefile` target `check-release-express-cross-module-claims` now lock that boundary across the archive log, the historical Stage 9C checkpoint note, and the current launch-gate owner; focused regressions `./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCrossModuleFix.vj` and `./$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj` both pass again on the rebuilt compiler, and the next child in document order is `align router caveat wording with current supported scope`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-express-cross-module-claims:",
    "\t@python3 scripts/checks/release/check_release_express_cross_module_claims.py",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "### 2. Cross-Module Struct Field Access Bug — **FIXED** (2026-06)",
    "### 6. `express/mod` Aggregate Wrapper Blocker Was Closed (historical, fixed)",
    "- treat the remaining lower-layer caveat as the deterministic module / IR compile-ordering item in `docs/stages/stage9-ga-launch-gate.md`, not as an open cross-module Express API blocker",
)

REQUIRED_STAGE9C_LINES: tuple[str, ...] = (
    "- At that 2026-06-21 checkpoint, the remaining WP4 blockers were narrower still:",
    "- Those bullets are historical checkpoint context only, not the current open Stage 9C caveat list: the next execution refinement below closes the mounted/nested `req.params` loss, and the remaining lower-layer cross-module caveat moved to the deterministic module / IR launch-gate owner once the Express surface turned green again.",
)

REQUIRED_LAUNCH_GATE_LINES: tuple[str, ...] = (
    "- [ ] Recent fixes made cross-module flows pass, but the actual compile ordering is still encoded through patch-shaped logic around imported functions and module support compilation.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    known_issues_text = (repo_root / "docs/express/KNOWN_ISSUES.md").read_text(encoding="utf-8", errors="ignore")
    stage9c_text = (repo_root / "docs/stages/stage9c-express-commercial-readiness.md").read_text(encoding="utf-8", errors="ignore")
    launch_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile cross-module-claims line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 product todo cross-module-claims line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing KNOWN_ISSUES cross-module alignment line: {line}")

    for line in REQUIRED_STAGE9C_LINES:
        print(f"required_stage9c={line}")
        if line not in stage9c_text:
            failures.append(f"missing Stage 9C cross-module alignment line: {line}")

    for line in REQUIRED_LAUNCH_GATE_LINES:
        print(f"required_launch_gate={line}")
        if line not in launch_gate_text:
            failures.append(f"missing launch-gate remaining-caveat line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
