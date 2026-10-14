#!/usr/bin/env python3
"""Run vjfmt's source-corpus round-trip and idempotence gate."""

from __future__ import annotations

import shutil
import re
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
CORPUS_ROOTS = (ROOT / "tests", ROOT / "examples", ROOT / "stdlib")

# These files are intentionally parser-rejected negative, historical, or
# legacy-syntax inputs. They remain in the repository for diagnostics or
# migration tracking and must not be silently promoted into the formatter's
# positive source corpus. The full tracked-corpus gate still enumerates them
# and fails if any other tracked VJ file becomes parser-rejected.
EXPECTED_REJECTED = frozenset(
    {
        "examples/advanced/debugReleaseConfig.vj",
        "examples/advanced/functionMacros.vj",
        "examples/advanced/preprocessorDemo.vj",
        "examples/tests/test.vj",
        "examples/tests/testMemoryLimit2.vj",
        "tests/bugs/testEnumEmptyTupleVariantInvalid.vj",
        "tests/bugs/testGenericFunctionTypeArgumentInvalid.vj",
        "tests/bugs/testGenericTypeInvalid.vj",
        "tests/bugs/testPointerTypeMissingPointeeInvalid.vj",
        "tests/bugs/testReferenceTypeMissingPointeeInvalid.vj",
        "tests/lsp/corpus/syntaxError.vj",
        "tests/lsp/corpus/workflowOnceIdempotencyInvalid.vj",
        "tests/lsp/corpus/workflowFanoutInputInvalid.vj",
        "tests/lsp/corpus/workflowFanoutDurableInvalid.vj",
        "tests/lsp/corpus/workflowTryWithoutHandlerInvalid.vj",
        "tests/lsp/corpus/workflowRetryExponentialJitterInvalid.vj",
        "tests/misc/testComposedLiteralParserInvalid.vj",
        "tests/misc/testCrossModuleGenericEnumMixedPatternRangeInvalid.vj",
        "tests/misc/testCrossModuleGenericEnumMixedPatternRestInvalid.vj",
        "tests/misc/testDeleteExpressionReservedInvalid.vj",
        "tests/misc/testInstanceofExpressionReservedInvalid.vj",
        "tests/misc/testLanguageMacroBodyInvalid.vj",
        "tests/misc/testMapAnnotationDeferredInvalid.vj",
        "tests/misc/testNamedArgumentsInvalid.vj",
        "tests/misc/testNullLeadingUnionAliasForbidden.vj",
        "tests/misc/testReservedKeywordExpressionInvalid.vj",
        "tests/misc/testTypeofExpressionReservedInvalid.vj",
        "tests/misc/testUseReservedInvalid.vj",
        "tests/workflow/workflowOnceIdempotencyInvalid.vj",
        "docs/plan/vjTaskApiPrototype.vj",
        "github-linguist/samples/VJ/hello.vj",
        "github-linguist/samples/VJ/preprocessor.vj",
    }
)

IF_LET_BINDING = re.compile(r"\bif\s*\(\s*let\s+([A-Za-z_][A-Za-z0-9_]*)\s*=")


def fail(message: str) -> None:
    print(f"vjfmt source corpus: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def run(command: list[str], *, timeout: float = 10.0) -> subprocess.CompletedProcess[str]:
    try:
        return subprocess.run(
            command,
            cwd=ROOT,
            text=True,
            capture_output=True,
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        fail(f"command timed out: {' '.join(command)} ({error.timeout}s)")


def extract_comments(source: str) -> list[str]:
    """Return source comments in lexical order, excluding comment-like text in literals."""

    comments: list[str] = []
    index = 0
    length = len(source)
    while index < length:
        character = source[index]
        if character in {'"', "'", "`"}:
            quote = character
            index += 1
            while index < length:
                if source[index] == "\\":
                    index += 2
                    continue
                if source[index] == quote:
                    index += 1
                    break
                index += 1
            continue
        if source.startswith("//", index):
            end = source.find("\n", index)
            if end < 0:
                end = length
            comments.append(source[index:end])
            index = end
            continue
        if source.startswith("/*", index):
            end = source.find("*/", index + 2)
            if end < 0:
                fail("unterminated block comment in source corpus")
            end += 2
            comments.append(source[index:end])
            index = end
            continue
        index += 1
    return comments


def tracked_vj_files() -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--", "*.vj"],
        cwd=ROOT,
        text=False,
        capture_output=True,
        check=False,
    )
    if result.returncode != 0:
        fail("cannot enumerate tracked VJ files: " + result.stderr.decode(errors="replace"))
    return sorted(
        path
        for item in result.stdout.decode().split("\0")
        if item
        for path in (ROOT / item,)
        if path.is_file()
    )


def main() -> int:
    if len(sys.argv) not in {3, 4}:
        raise SystemExit(
            "usage: check_vjfmt_source_corpus.py <vj> <vjfmt> [--all-tracked]"
        )

    vj, vjfmt = sys.argv[1:3]
    all_tracked = len(sys.argv) == 4 and sys.argv[3] == "--all-tracked"
    if len(sys.argv) == 4 and not all_tracked:
        raise SystemExit("unknown option: " + sys.argv[3])
    files = tracked_vj_files() if all_tracked else sorted(
        path
        for corpus_root in CORPUS_ROOTS
        for path in corpus_root.rglob("*.vj")
    )
    if not files:
        fail("source corpus is empty")

    label = "vjfmt tracked source corpus" if all_tracked else "vjfmt source corpus"
    print(f"{label}: START ({len(files)} files)", flush=True)

    relative_files = {path.relative_to(ROOT).as_posix() for path in files}
    # The default corpus intentionally covers only maintained roots.  Negative
    # fixtures outside those roots belong to the full tracked-corpus gate and
    # must not make the maintained-root audit fail merely because they are not
    # in its input set.  In --all-tracked mode this still detects stale entries
    # in the repository-wide negative-fixture inventory.
    expected_rejected = EXPECTED_REJECTED & relative_files
    missing_expected = sorted(EXPECTED_REJECTED - relative_files) if all_tracked else []
    if missing_expected:
        fail("expected-rejected fixture is missing: " + ", ".join(missing_expected))

    unexpected_failures: list[str] = []
    unexpected_rejections: list[str] = []
    passed = 0
    rejected = 0

    with tempfile.TemporaryDirectory(prefix="vjfmt-source-corpus-") as temp_dir:
        temp_root = Path(temp_dir)
        for index, source in enumerate(files):
            relative = source.relative_to(ROOT).as_posix()
            if index == 0 or (index + 1) % 25 == 0 or index + 1 == len(files):
                print(
                    f"{label}: [{index + 1}/{len(files)}] {relative} "
                    f"(passed={passed}, rejected={rejected})",
                    flush=True,
                )
            candidate = temp_root / f"fixture-{index}.vj"
            shutil.copyfile(source, candidate)

            original_ast = run([vj, "dump", "--ast-json", str(candidate)])
            if original_ast.returncode != 0:
                if relative in expected_rejected:
                    rejected += 1
                    continue
                unexpected_failures.append(f"{relative}: source does not parse")
                continue

            formatted = run([vjfmt, str(candidate)])
            if formatted.returncode != 0:
                if relative in expected_rejected:
                    continue
                unexpected_failures.append(relative)
                continue

            if relative in expected_rejected:
                unexpected_rejections.append(relative)
                continue

            output = candidate.read_text(encoding="utf-8")
            if "/* unsupported " in output:
                unexpected_failures.append(f"{relative}: formatter emitted unsupported node")
                continue
            original_comments = extract_comments(source.read_text(encoding="utf-8"))
            formatted_comments = extract_comments(output)
            if formatted_comments != original_comments:
                unexpected_failures.append(
                    f"{relative}: formatter changed comments "
                    f"(original={len(original_comments)}, formatted={len(formatted_comments)})"
                )
                continue
            original_if_let = IF_LET_BINDING.findall(source.read_text(encoding="utf-8"))
            formatted_if_let = IF_LET_BINDING.findall(output)
            if formatted_if_let != original_if_let:
                unexpected_failures.append(
                    f"{relative}: formatter changed if-let bindings "
                    f"(original={original_if_let!r}, formatted={formatted_if_let!r})"
                )
                continue

            parsed = run([vj, "dump", "--ast", str(candidate)])
            if parsed.returncode != 0:
                unexpected_failures.append(f"{relative}: formatted output does not parse")
                continue

            formatted_ast = run([vj, "dump", "--ast-json", str(candidate)])
            if formatted_ast.returncode != 0:
                unexpected_failures.append(f"{relative}: formatted output has no AST JSON")
                continue
            if formatted_ast.stdout != original_ast.stdout:
                unexpected_failures.append(f"{relative}: formatter changed the AST")
                continue

            first_pass = output
            second = run([vjfmt, str(candidate)])
            if second.returncode != 0 or candidate.read_text(encoding="utf-8") != first_pass:
                unexpected_failures.append(f"{relative}: formatter is not idempotent")
                continue

            passed += 1

    if unexpected_failures:
        fail("unexpected positive-corpus failures:\n" + "\n".join(unexpected_failures))
    if unexpected_rejections:
        fail("expected-rejected fixture became accepted:\n" + "\n".join(unexpected_rejections))

    print(
        f"{label}: PASS ({passed} passed, {rejected} expected rejected, {len(files)} total)",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
