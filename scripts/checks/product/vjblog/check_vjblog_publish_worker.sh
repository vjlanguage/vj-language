#!/usr/bin/env bash
set -euo pipefail

selected_lane="${VJBLOG_GA_LANE:-}"
case "$selected_lane" in source|program|aot) ;; *) echo "VJBLOG_GA_LANE must select source, program or aot" >&2; exit 2 ;; esac

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
candidate_vj="${VJ_CANDIDATE_BIN:-$artifact_root/bin/vj}"
fixture="$repo_root/vjblog/tests/integration/publishWorkerProductContract.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-publish-worker.XXXXXX")"
program="$work_root/publish-worker.vjp"
aot_program="$work_root/publish-worker-aot.vjp"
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

case "$selected_lane" in
    source) run_lane source "$fixture" ;;
esac
if [[ "$selected_lane" == program ]]; then
    VJ_ENV=test VJBLOG_ROOT="$work_root/program-build" "$candidate_vj" build "$fixture" --emit program -o "$program"
    run_lane program "$program"
fi
if [[ "$selected_lane" == aot ]]; then
    VJ_ENV=test VJBLOG_ROOT="$work_root/aot-build" "$candidate_vj" build "$fixture" --emit program --aot -o "$aot_program"
    run_lane aot "$aot_program"
fi

printf '%s\n' "VJBlog publish worker ($selected_lane): due scheduling, future retention, idempotence and reconnect PASS"
