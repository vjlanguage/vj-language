#!/usr/bin/env bash
set -euo pipefail

selected_lane="${VJBLOG_GA_LANE:-}"
case "$selected_lane" in source|program) ;; *) echo "VJBLOG_GA_LANE must select source or program" >&2; exit 2 ;; esac

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
candidate_vj="${VJ_CANDIDATE_BIN:-$artifact_root/bin/vj}"
fixture="$repo_root/vjblog/tests/integration/schemaLifecycleProductContract.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-schema-lifecycle.XXXXXX")"
program="$work_root/schema-lifecycle.vjp"
trap 'rm -rf "$work_root"' EXIT

if [[ ! -x "$candidate_vj" ]]; then
    echo "candidate VJ binary is not executable: $candidate_vj" >&2
    exit 1
fi

run_lane() {
    local lane="$1"
    shift
    local root="$work_root/$lane"
    mkdir -p "$root"
    VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" run "$@" >"$work_root/$lane.log"
    cat "$work_root/$lane.log"
}

if [[ "$selected_lane" == source ]]; then
    run_lane source "$fixture"
fi
if [[ "$selected_lane" == program ]]; then
    VJ_ENV=test VJBLOG_ROOT="$work_root/program-build" "$candidate_vj" build "$fixture" --emit program -o "$program"
    run_lane program "$program"
fi

printf '%s\n' "VJBlog schema lifecycle ($selected_lane): bootstrap, idempotence, transaction recovery and reconnect PASS"
