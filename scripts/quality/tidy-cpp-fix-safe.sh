#!/usr/bin/env bash
# Apply only clang-tidy fixes with deterministic source-level semantics.
#
# Usage:
#   ./scripts/quality/tidy-cpp-fix-safe.sh src/codegen/llvm_backend.cpp
#   ./scripts/quality/tidy-cpp-fix-safe.sh --all
#   ./scripts/quality/tidy-cpp-fix-safe.sh --all --includes
#
# Structural refactors, pointer casts, C varargs, and function splitting remain
# report-only. Include-cleaner is opt-in and report-only because it needs each
# target's complete compile definition; clang-tidy may otherwise add incorrect
# platform or transitive headers when a compilation database is unavailable.

set -euo pipefail

VJ_ROOT="$(cd "$(dirname "$0")/../../" && pwd)"
cd "$VJ_ROOT"

if [[ $# -eq 0 || "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    echo "Usage: $0 path/to/file.cpp [path/to/another.cpp ...]"
    echo "       $0 --all"
    echo "       $0 --all --includes"
    echo "Applies safe source fixes; --includes audits header diagnostics without editing."
    [[ $# -eq 0 ]] && exit 2 || exit 0
fi

INCLUDES=0
ARGS=()
for arg in "$@"; do
    if [[ "$arg" == "--includes" ]]; then
        INCLUDES=1
    else
        ARGS+=("$arg")
    fi
done

FILES=()
if [[ "${ARGS[0]:-}" == "--all" ]]; then
    [[ ${#ARGS[@]} -eq 1 ]] || { echo "--all cannot be combined with file paths" >&2; exit 2; }
    while IFS= read -r file; do
        FILES+=("$file")
    done < <(rg --files -g '*.cpp' -g '*.hpp' include/vj src tests | rg -v '/(vendor|third_party)/')
else
    [[ ${#ARGS[@]} -gt 0 ]] || { echo "No source files specified" >&2; exit 2; }
    FILES=("${ARGS[@]}")
fi

CLANG_TIDY="${CLANG_TIDY:-}"
if [[ -z "$CLANG_TIDY" ]]; then
    for candidate in \
        "$(command -v clang-tidy 2>/dev/null || true)" \
        /opt/homebrew/opt/llvm@18/bin/clang-tidy \
        /opt/homebrew/opt/llvm/bin/clang-tidy \
        /usr/local/opt/llvm/bin/clang-tidy; do
        if [[ -n "$candidate" && -x "$candidate" ]]; then
            CLANG_TIDY="$candidate"
            break
        fi
    done
fi

if [[ -z "$CLANG_TIDY" || ! -x "$CLANG_TIDY" ]]; then
    echo "clang-tidy not found. Install: brew install llvm" >&2
    exit 1
fi

# The repository contains large C-linkage implementation regions. The
# anonymous-namespace check is not applicable there; keep structural fixes
# limited to rules that preserve the existing ABI boundaries.
SAFE_CHECKS='-*,readability-braces-around-statements,readability-math-missing-parentheses,misc-const-correctness,readability-implicit-bool-conversion,readability-simplify-boolean-expr,readability-else-after-return,readability-uppercase-literal-suffix,modernize-use-nullptr'
FIX_ARGS=(--fix)
if [[ "$INCLUDES" == "1" ]]; then
    SAFE_CHECKS='-*,misc-include-cleaner'
    FIX_ARGS=()
fi
FAILED_FILES=()
COMMON_ARGS=(
    -std=c++20
    -Wall
    -Wextra
    -Wno-nested-anon-types
    -I"$VJ_ROOT/include"
    -I"$VJ_ROOT/src"
    -I"$VJ_ROOT/third_party/vendor/fmt/include"
    -DVJ_DISPATCH_HOOK=1
    -D_DARWIN_C_SOURCE
)

for file in "${FILES[@]}"; do
    if [[ ! -f "$file" ]]; then
        echo "Missing source file: $file" >&2
        exit 2
    fi

    EXTRA_ARGS=()
    if [[ "$file" == "src/codegen/llvm_backend.cpp" ]]; then
        LLVM_INCLUDE=""
        for candidate in /opt/homebrew/opt/llvm@18/include /opt/homebrew/opt/llvm/include /usr/local/opt/llvm/include; do
            if [[ -d "$candidate" ]]; then
                LLVM_INCLUDE="$candidate"
                break
            fi
        done
        if [[ -n "$LLVM_INCLUDE" ]]; then
            EXTRA_ARGS+=("-DVJ_HAS_LLVM=1" "-I$LLVM_INCLUDE")
        fi
    fi

    echo "Applying safe clang-tidy fixes: $file"
    TIDY_ARGS=(
        --config-file="$VJ_ROOT/.clang-tidy"
        --checks="$SAFE_CHECKS"
        --header-filter='^(include/vj|src)/(?!.*/vendor/).*'
        "${FIX_ARGS[@]}"
        --format-style=file
    )
    if [[ -f "$VJ_ROOT/compile_commands.json" && ( "$INCLUDES" == "1" || "$file" == *.cpp ) ]]; then
        "$CLANG_TIDY" -p "$VJ_ROOT" "${TIDY_ARGS[@]}" "$file"
    else
        "$CLANG_TIDY" "${TIDY_ARGS[@]}" "$file" -- "${COMMON_ARGS[@]}" "${EXTRA_ARGS[@]}"
    fi || {
            echo "clang-tidy failed for $file; continuing with remaining files" >&2
            FAILED_FILES+=("$file")
        }
done

echo "Safe clang-tidy fixes complete. Files processed: ${#FILES[@]}"
if [[ ${#FAILED_FILES[@]} -gt 0 ]]; then
    echo "Files blocked by incomplete compile flags: ${#FAILED_FILES[@]}" >&2
    printf '  %s\n' "${FAILED_FILES[@]}" >&2
    exit 1
fi
echo "Run git diff --check and a focused build before keeping the changes."
