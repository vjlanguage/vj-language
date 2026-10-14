#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
set -euo pipefail

repo_root=$(CDPATH= cd -- "$artifact_script_dir/../../.." && pwd)
cd "$repo_root"

build_stdout=$(mktemp "${TMPDIR:-/tmp}/vj-l5-worker-build-stdout.XXXXXX")
build_stderr=$(mktemp "${TMPDIR:-/tmp}/vj-l5-worker-build-stderr.XXXXXX")
cleanup() {
    rm -f "$build_stdout" "$build_stderr"
}
trap cleanup EXIT INT TERM

if ! "$repo_root/scripts/maintenance/vj_build.sh" \
    -Dl5_worker_only=true -Dtarget=x86_64-windows-gnu l5-worker-only \
    >"$build_stdout" 2>"$build_stderr"; then
    cat "$build_stdout"
    cat "$build_stderr" >&2
    exit 1
fi
cat "$build_stdout"
cat "$build_stderr" >&2

worker_root=$(awk '/^Artifact root: / { root = substr($0, 16) } END { print root }' \
    "$build_stdout" "$build_stderr")
if [[ -z "$worker_root" ]]; then
    echo "missing artifact root in Windows L5 worker build output" >&2
    exit 1
fi

worker_path="$worker_root/bin/vj_l5_native_worker.exe"
if [[ ! -f "$worker_path" ]]; then
    echo "missing Windows L5 worker artifact: $worker_path" >&2
    exit 1
fi

worker_type=$(file -b "$worker_path")
case "$worker_type" in
    *"PE32+ executable"*"x86-64"*) ;;
    *)
        echo "unexpected Windows L5 worker artifact type: $worker_type" >&2
        exit 1
        ;;
esac

echo "Windows L5 worker cross-build: $worker_type"
