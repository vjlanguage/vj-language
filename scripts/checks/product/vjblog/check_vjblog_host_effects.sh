#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
candidate_vj="${VJ_CANDIDATE_BIN:-$artifact_root/bin/vj}"
fixture="$repo_root/vjblog/tests/integration/hostEffectsProductContract.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-host-effects.XXXXXX")"
program="$work_root/host-effects.vjp"
aot="$work_root/host-effects-aot.vjp"
evidence_dir="${VJBLOG_HOST_EFFECTS_EVIDENCE_DIR:-}"

cleanup() {
    trap - INT TERM EXIT
    rm -rf "$work_root"
}
trap cleanup INT TERM EXIT

run_lane() {
    local lane="$1"
    local root="$work_root/$lane"
    mkdir -p "$root"
    local -a command=("$candidate_vj" run "$fixture")
    if [[ "$lane" == "program" ]]; then
        VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" build "$fixture" --emit program -o "$program" \
            >"$work_root/program-build.log"
        command=("$candidate_vj" run "$program")
    elif [[ "$lane" == "aot" ]]; then
        VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" build "$fixture" --emit program --aot -o "$aot" \
            >"$work_root/aot-build.log"
        command=("$candidate_vj" run "$aot")
    fi
    VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test VJBLOG_ROOT="$root" "${command[@]}" >"$work_root/$lane.log"
    grep -Eq '^VJBLOG_HOST_EFFECTS_PASS$' "$work_root/$lane.log"
    [[ ! -e "$root/host-effects/probe.txt" ]]
    if [[ -n "$evidence_dir" ]]; then
        mkdir -p "$evidence_dir"
        cp "$work_root/$lane.log" "$evidence_dir/$lane.log"
    fi
}

run_lane source
run_lane program
run_lane aot
if [[ -n "$evidence_dir" ]]; then
    cp "$fixture" "$evidence_dir/hostEffectsProductContract.vj"
    cp "$work_root/program-build.log" "$evidence_dir/program-build.log"
    cp "$work_root/aot-build.log" "$evidence_dir/aot-build.log"
    python3 - "$candidate_vj" "$fixture" > "$evidence_dir/identities.sha256" <<'PYCODE'
import hashlib
import sys
from pathlib import Path
for name in sys.argv[1:]:
    digest = hashlib.sha256()
    with Path(name).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    print(f"{digest.hexdigest()}  {name}")
PYCODE
    printf '%s\n' '{"schema":"vjblog-host-effects/v2","status":"passed","lanes":["source","program","aot"],"cleanupVerified":true,"nodeComparisons":"not run","performance":"unknown"}' > "$evidence_dir/result.json"
fi
printf '%s\n' 'VJBlog host effects: source/program/AOT async filesystem, crypto signing and cleanup PASS'
