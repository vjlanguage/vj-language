#!/usr/bin/env bash
set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Normal product checks consume the guarded build namespace.  A clean-machine
# acquisition may instead pass an externally staged runtime; in that case the
# staged root is the product under test and must be used for both the binary
# and its standard-library/package lookup.  Treating the staged root as the
# canonical build namespace would mix two generations and can produce false
# checked-package relocation failures.
candidate_root="${VJ_CANDIDATE_ROOT:-${VJ_ARTIFACT_ROOT:-}}"
if [[ -z "${VJ_CANDIDATE_ROOT:-}" ]]; then
    source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
    candidate_root="$VJ_ARTIFACT_ROOT"
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../" && pwd)"
candidate_vj="${VJ_CANDIDATE_BIN:-$candidate_root/bin/vj}"

if [[ ! -x "$candidate_vj" ]]; then
    echo "candidate VJ binary is not executable: $candidate_vj" >&2
    exit 1
fi

run_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-clean-machine.XXXXXX")"
runtime_root="$run_root/runtime"
home_dir="$run_root/home"
package_root="$run_root/project"
staged_vjblog="$package_root/vjblog"
output_file="$run_root/vjblog.log"

cleanup() {
    rm -rf "$run_root"
}
trap cleanup EXIT

mkdir -p "$runtime_root" "$home_dir" "$package_root"
runtime_root="$(cd "$runtime_root" && pwd -P)"

# Exercise the published package layout from a clean temporary project.  The
# checkout's vjblog source is the complete package under test; its HTTP surface
# is provided by the current standard library and component runtime.
mkdir -p "$staged_vjblog"
rsync -a --delete \
    --exclude '.vjbuild/' \
    --exclude 'data/' \
    "$repo_root/vjblog/" "$staged_vjblog/"

if ! (
    cd "$package_root"
    HOME="$home_dir" VJ_ARTIFACT_ROOT="$candidate_root" VJ_ENV=test VJBLOG_ROOT="$runtime_root" \
        VJBLOG_PACKAGE_ROOT="$staged_vjblog" "$candidate_vj" run "$staged_vjblog/migrate.vj"
    HOME="$home_dir" VJ_ARTIFACT_ROOT="$candidate_root" VJ_ENV=test VJBLOG_ROOT="$runtime_root" \
        VJBLOG_PACKAGE_ROOT="$staged_vjblog" "$candidate_vj" run "$staged_vjblog/api.vj"
) >"$output_file" 2>&1; then
    cat "$output_file"
    echo "vjblog clean-machine onboarding candidate exited nonzero" >&2
    exit 1
fi

cat "$output_file"
rg -F "VJBlog schema ready:" "$output_file"
test -d "$runtime_root/data"
test -d "$runtime_root/content"
test -d "$runtime_root/media/uploads"
test -d "$runtime_root/media/derived"
test -f "$runtime_root/data/vjblog.db"

printf 'vjblog_clean_machine_runtime_root=%s\n' "$runtime_root"
printf 'vjblog_clean_machine_status=OK\n'
