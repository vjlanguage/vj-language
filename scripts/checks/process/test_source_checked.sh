#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <installed-bin/vj>" >&2
    exit 2
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_binary="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT
unset VJ_STDLIB_PATH VJ_BYTECODE_AGGREGATE_OUTPUT VJ_STDLIB_SEMANTIC_PACK

expect_exit() {
    local expected="$1"
    local label="$2"
    shift 2
    local actual=0
    "$@" >"$scratch/$label.out" 2>"$scratch/$label.err" || actual=$?
    if [[ "$actual" -ne "$expected" ]]; then
        echo "$label: expected exit $expected, got $actual" >&2
        cat "$scratch/$label.err" >&2
        exit 1
    fi
}

expect_exit 17 source "$vj_binary" run "$repo_root/tests/fixtures/cppProcessSource.vj"
"$vj_binary" build "$repo_root/tests/fixtures/cppProcessSource.vj" --emit program -o "$scratch/process.vjp" >"$scratch/build.out"
expect_exit 17 checked "$vj_binary" run "$scratch/process.vjp"

expect_exit 1 cancelled_source "$vj_binary" run "$repo_root/tests/fixtures/cppProcessCancelSource.vj"
"$vj_binary" build "$repo_root/tests/fixtures/cppProcessCancelSource.vj" --emit program -o "$scratch/cancel.vjp" >"$scratch/cancel_build.out"
expect_exit 1 cancelled_checked "$vj_binary" run "$scratch/cancel.vjp"
for label in cancelled_source cancelled_checked; do
    if ! rg -Fq 'awaited Task was cancelled' "$scratch/$label.err"; then
        echo "$label: missing cancellation diagnostic" >&2
        exit 1
    fi
done

expect_exit 0 post_close_read_source "$vj_binary" run "$repo_root/tests/fixtures/cppProcessPostCloseReadSource.vj"
"$vj_binary" build "$repo_root/tests/fixtures/cppProcessPostCloseReadSource.vj" --emit program -o "$scratch/post-close-read.vjp" >"$scratch/post_close_read_build.out"
expect_exit 0 post_close_read_checked "$vj_binary" run "$scratch/post-close-read.vjp"

expect_exit 0 exchange_example "$vj_binary" run "$repo_root/examples/process/oneShotExchange.vj"
expect_exit 0 cancel_example "$vj_binary" run "$repo_root/examples/process/cancelAndEof.vj"
echo "std.process source, checked, cancellation, EOF, and examples passed"
