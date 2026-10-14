#!/usr/bin/env python3
"""Compare focused Workflow VM/native terminal and diagnostic contracts."""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
POSITIVE_CASES = (
    (ROOT / "tests/lsp/corpus/workflowComposition.vj", ("prepare", "publish")),
    (ROOT / "tests/lsp/corpus/workflowChoose.vj", ("accepted",)),
    (ROOT / "tests/lsp/corpus/workflowControls.vj", ("7", "published")),
    (ROOT / "tests/lsp/corpus/workflowChooseActivityResultEvaluator.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowChooseNamespacedDecision.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowChooseEvaluatorArguments.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowChooseImportedEvaluatorArguments.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowCompensationExecution.vj", ("1", "3")),
    (ROOT / "tests/lsp/corpus/workflowIntegerGreaterEqualWithActivity.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowIntegerGreaterThanWithActivity.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowIntegerLessEqualWithActivity.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowIntegerLessThanWithActivity.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowArrayAggregateWithActivityArgumentLocal.vj", ()),
    (ROOT / "tests/lsp/corpus/workflowStaticAggregateWithActivityArgumentLocal.vj", ()),
)
NEGATIVE_CASES = (
    (
        ROOT / "tests/workflow/workflowDynamicSchemaResultMemberKeyInvalid.vj",
        ("Workflow entry 'release' cannot be lowered",),
    ),
    (
        ROOT / "tests/workflow/workflowDynamicSchemaResultKeyIndexesSinksInvalid.vj",
        ("Array index must be integer", "Expression is not indexable"),
    ),
    (
        ROOT / "tests/lsp/corpus/workflowChooseInvalid.vj",
        ("Choose condition must be boolean",),
    ),
    (
        ROOT / "tests/lsp/corpus/workflowFanoutInputInvalid.vj",
        ("parallelFor requires an explicit positive limit",),
    ),
    (
        ROOT / "tests/lsp/corpus/workflowCompensationExecutionInvalid.vj",
        ("Workflow entry 'release' cannot be lowered",),
    ),
)


def run(command: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=ROOT,
        text=True,
        capture_output=True,
        timeout=30,
        check=False,
    )


def combined(result: subprocess.CompletedProcess[str]) -> str:
    return f"{result.stdout}\n{result.stderr}"


def fail(message: str) -> None:
    print(f"workflow VM/native terminal parity: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def check_positive(vj: Path, source: Path, markers: tuple[str, ...], temp: Path) -> None:
    vm = run([str(vj), "run", "--workflow", "release", str(source)])
    if vm.returncode != 0:
        fail(f"VM rejected positive fixture {source.name}: {combined(vm)}")
    native_binary = temp / f"{source.stem}-native"
    build = run([str(vj), "build", "--workflow", "release", str(source), "-o", str(native_binary)])
    if build.returncode != 0:
        fail(f"native build rejected positive fixture {source.name}: {combined(build)}")
    native = run([str(native_binary)])
    if native.returncode != 0:
        fail(f"native execution failed for {source.name}: {combined(native)}")
    for marker in markers:
        if marker not in vm.stdout or marker not in native.stdout:
            fail(f"terminal observable {marker!r} missing from both paths for {source.name}")


def check_negative(vj: Path, source: Path, temp: Path) -> None:
    vm = run([str(vj), "run", "--workflow", "release", str(source)])
    build = run(
        [
            str(vj),
            "build",
            "--workflow",
            "release",
            "--emit",
            "obj",
            str(source),
            "-o",
            str(temp / f"{source.stem}.o"),
        ]
    )
    if vm.returncode == 0 or build.returncode == 0:
        fail(f"negative fixture was accepted by one path: {source.name}")
    vm_text = combined(vm)
    build_text = combined(build)
    expected = next(
        case[1] for case in NEGATIVE_CASES if case[0] == source
    )
    for marker in expected:
        if marker not in vm_text or marker not in build_text:
            fail(f"diagnostic owner {marker!r} did not appear in both paths for {source.name}")


def main() -> int:
    if len(sys.argv) > 1:
        vj = Path(sys.argv[1])
    else:
        artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
        if not artifact_root:
            raise SystemExit("VJ_ARTIFACT_ROOT is required when vj is not passed explicitly")
        vj = Path(artifact_root) / "bin/vj"
    if not vj.is_file():
        fail(f"missing VJ executable: {vj}")
    with tempfile.TemporaryDirectory(prefix="vj-m14-parity-") as temp_dir:
        temp = Path(temp_dir)
        for source, markers in POSITIVE_CASES:
            check_positive(vj, source, markers, temp)
        for source, _ in NEGATIVE_CASES:
            check_negative(vj, source, temp)
    print(
        "workflow VM/native terminal parity: PASS "
        f"({len(POSITIVE_CASES)} positive terminal cases, "
        f"{len(NEGATIVE_CASES)} negative diagnostic cases)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
