#!/usr/bin/env bash
set -euo pipefail

selected_lane="${VJBLOG_GA_LANE:-}"
case "$selected_lane" in source|program|aot) ;; *) echo "VJBLOG_GA_LANE must select source, program or aot" >&2; exit 2 ;; esac

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
candidate_vj="${VJ_CANDIDATE_BIN:-$artifact_root/bin/vj}"
fixture="$repo_root/vjblog/worker.vj"
migrate="$repo_root/vjblog/migrate.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-publish-worker-loop.XXXXXX")"
program="$work_root/worker.vjp"
aot_program="$work_root/worker-aot.vjp"
worker_pid=""
cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$worker_pid" ]] && kill -0 "$worker_pid" 2>/dev/null; then
        kill -TERM "$worker_pid" 2>/dev/null || true
        wait "$worker_pid" 2>/dev/null || true
    fi
    rm -rf "$work_root"
}
trap cleanup INT TERM EXIT

if [[ ! -x "$candidate_vj" ]]; then
    echo "candidate VJ binary is not executable: $candidate_vj" >&2
    exit 1
fi

run_lane() {
    local lane="$1"
    local root="$work_root/$lane"
    mkdir -p "$root"
    VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" run "$migrate" >"$work_root/$lane-migrate.log"
    sqlite3 "$root/data/vjblog.db" \
        "UPDATE posts SET status = 'scheduled', published_at = '2000-01-01 00:00:00' WHERE slug = 'hello-vjblog';"
    local -a command=("$candidate_vj" run "$fixture")
    if [[ "$lane" == "program" || "$lane" == "aot" ]]; then
        VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" build "$fixture" --emit program -o "$program" \
            >"$work_root/program-build.log"
        command=("$candidate_vj" run "$program")
        if [[ "$lane" == "aot" ]]; then
            VJ_ENV=test VJBLOG_ROOT="$root" "$candidate_vj" build "$fixture" --emit program --aot -o "$aot_program" \
                >"$work_root/aot-build.log"
            command=("$candidate_vj" run "$aot_program")
        fi
    fi
    VJ_ENV=test VJBLOG_ROOT="$root" VJBLOG_WORKER_INTERVAL_MS=1000 \
        "${command[@]}" >"$work_root/$lane.log" 2>"$work_root/$lane.stderr" &
    worker_pid=$!
    local published=0
    for _attempt in $(seq 1 100); do
        if [[ "$(sqlite3 "$root/data/vjblog.db" "SELECT status FROM posts WHERE slug='hello-vjblog';")" == "published" ]]; then
            published=1
            break
        fi
        if ! kill -0 "$worker_pid" 2>/dev/null; then
            cat "$work_root/$lane.log" "$work_root/$lane.stderr" >&2 || true
            echo "$lane worker exited before publishing" >&2
            return 1
        fi
        sleep 0.1
    done
    if [[ "$published" != 1 ]]; then
        cat "$work_root/$lane.log" "$work_root/$lane.stderr" >&2 || true
        echo "$lane worker did not publish the due post" >&2
        return 1
    fi
    kill -TERM "$worker_pid"
    set +e
    wait "$worker_pid"
    local exit_code=$?
    set -e
    worker_pid=""
    if [[ "$exit_code" -ne 0 ]]; then
        cat "$work_root/$lane.log" "$work_root/$lane.stderr" >&2 || true
        echo "$lane worker did not shut down cleanly: $exit_code" >&2
        return 1
    fi
}

run_lane "$selected_lane"
printf '%s\n' "VJBlog publish worker loop ($selected_lane): database and timer effects, SIGTERM cancellation and clean shutdown PASS"
