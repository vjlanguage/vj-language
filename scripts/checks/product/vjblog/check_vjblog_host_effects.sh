#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
candidate_vj="${VJ_CANDIDATE_BIN:-$artifact_root/bin/vj}"
fixture="$repo_root/vjblog/tests/integration/hostEffectsProductContract.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-host-effects.XXXXXX")"
program="$work_root/host-effects.vjp"

run_lane() {
    local lane="$1"
    local root="$work_root/$lane"
    mkdir -p "$root"
    local -a command=("$candidate_vj" run "$fixture")
    if [[ "$lane" == "program" ]]; then
        VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" build "$fixture" --emit program -o "$program" \
            >"$work_root/program-build.log"
        command=("$candidate_vj" run "$program")
    fi
    VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test VJBLOG_ROOT="$root" "${command[@]}" >"$work_root/$lane.log"
    rg -q '^VJBLOG_HOST_EFFECTS_PASS$' "$work_root/$lane.log"
    [[ ! -e "$root/host-effects/probe.txt" ]]
}

run_lane source
run_lane program
printf '%s\n' 'VJBlog host effects: source/program async filesystem, crypto signing and cleanup PASS'
