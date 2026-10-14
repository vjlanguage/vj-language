#!/usr/bin/env bash
set -euo pipefail

# Conservative developer resource guard. It only removes explicitly named,
# rebuildable VJ temporary trees after checking that no process has them open.

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
tmp_root="${TMPDIR:-/tmp}"
min_free_kb="${VJ_DEV_MIN_FREE_KB:-36700160}"
max_age_days="${VJ_DEV_TMP_MAX_AGE_DAYS:--1}"
max_project_cache_kb="${VJ_DEV_ZIG_CACHE_MAX_KB:-20971520}"
max_vj_native_cache_kb="${VJ_DEV_NATIVE_CACHE_MAX_KB:-20971520}"

usage() {
    cat <<'EOF'
usage: vj_dev_resource_guard.sh report|check|prune|throttle|docker-prune

Environment:
  VJ_DEV_MIN_FREE_KB       Refuse new heavy work below this free-space watermark.
  VJ_BUILD_MIN_FREE_KB      Guarded builds default to a 35 GiB admission watermark.
  VJ_BUILD_STOP_FREE_KB     Guarded builds stop below a 20 GiB reserve.
  VJ_DEV_TMP_MAX_AGE_DAYS  Negative means prune matching temp roots immediately;
                            otherwise prune roots older than this many days (default: all).
  VJ_DEV_ZIG_CACHE_MAX_KB  Compiler-cache size threshold (default: 20 GiB).
  VJ_DEV_PRUNE_ZIG_CACHE    Set to 1 to clear the entire idle compiler cache
                            when it exceeds the threshold. Partial object
                            deletion invalidates Zig dependency records.
  VJ_DEV_NATIVE_CACHE_MAX_KB
                            Prune old .vj-cache/native entries above this size (default: 20 GiB).
  VJ_DEV_RESOURCE_QUIET    Suppress the post-prune report when set to 1.
  VJ_DEV_DOCKER_CACHE_PRUNE Explicitly confirm deletion of dangling VJ Docker
                            cache volumes by setting this to CONFIRM.
EOF
}

free_kb() {
    df -Pk "$repo_root" | awk 'NR==2 {print $4}'
}

check() {
    local available
    available="$(free_kb)"
    printf 'free space: %s KB (minimum: %s KB)\n' "$available" "$min_free_kb"
    if (( available < min_free_kb )); then
        printf 'resource guard: BLOCK heavy VJ/Zig work\n' >&2
        return 75
    fi
}

report() {
    printf 'VJ resource report\n'
    df -h "$repo_root"
    printf '\nTracked cache roots:\n'
    du -sh "$repo_root/.zig-cache" "$repo_root/.vj-cache" "$repo_root/.benchmark-native" \
        "$repo_root/zig-out" "$HOME/.cache/zig" 2>/dev/null || true
    printf '\nRepository generated/review-only data:\n'
    du -sh "$repo_root/dist" "$repo_root/.docker-cache" "$repo_root/.vj-run-cache" \
        "$repo_root/.cache" "$repo_root/.git" 2>/dev/null || true
    printf '\nUser-level rebuildable caches (review only):\n'
    du -sh "$HOME/.cache/uv" "$HOME/.cache/codex-runtimes" "$HOME/.gradle/caches" "$HOME/.npm/_cacache" 2>/dev/null || true
    printf '\nApple development data (review only):\n'
    du -sh "$HOME/Library/Developer/Xcode/DerivedData" \
        "$HOME/Library/Developer/CoreSimulator" \
        "$HOME/Library/Developer/Xcode/iOS DeviceSupport" 2>/dev/null || true
    printf '\nVJ temporary roots:\n'
    du -sh "$tmp_root"/vj-* "$tmp_root"/google-play-* "$tmp_root"/linkworld-* 2>/dev/null \
        | sort -hr || true
    printf '\nVJ/Zig processes:\n'
    ps -axo pid=,ppid=,%cpu=,%mem=,rss=,etime=,state=,command= \
        | awk 'index($0, "a" "wk") == 0 && $0 ~ /\/bin\/vj |\/vj (run|compiler-service)|zig build|zig build-exe|zig build-lib/ {print}' \
        | sort -k3,3nr || true
    printf '\nLive build ownership:\n'
    /usr/bin/python3 "$repo_root/scripts/checks/maintenance/check_vj_live_build_ownership.py" || true
    printf '\nDocker reclaim report (read-only):\n'
    if command -v docker >/dev/null 2>&1; then
        docker system df || true
    else
        printf 'docker: unavailable\n'
    fi
    printf '\nNative cache handles:\n'
    if [[ -d "$repo_root/.vj-cache/native" ]] && command -v lsof >/dev/null 2>&1; then
        lsof +D "$repo_root/.vj-cache/native" 2>/dev/null \
            | awk 'NR > 1 {count++} END {printf "open handles: %d\n", count + 0}' || true
    else
        printf 'open handles: check unavailable\n'
    fi
    printf '\nDeleted-open VJ/project files by root:\n'
    if command -v lsof >/dev/null 2>&1; then
        lsof -nP +L1 2>/dev/null \
            | awk -v repo_root="$repo_root" 'NR > 1 {
                path = $NF
                group = ""
                if (index(path, repo_root "/.git/") == 1) group = ".git checkpoints/metadata"
                else if (index(path, repo_root "/.vj-cache/") == 1) group = ".vj-cache"
                else if (index(path, repo_root "/zig-out/") == 1) group = "zig-out"
                else if (index(path, repo_root "/.vj-run-cache/") == 1) group = ".vj-run-cache"
                else if (index(path, repo_root "/.cache/") == 1) group = ".cache"
                else if (path ~ /^\/private\/tmp\/vj-/) group = "/tmp/vj-*"
                if (group != "") {
                    key = $1 " pid=" $2 " root=" group
                    count[key]++
                    bytes[key] += $7
                }
            }
            END {
                for (key in count) {
                    printf "%.2fMiB records=%d %s\n", bytes[key] / 1024 / 1024, count[key], key
                }
            }' \
            | sort -nr || true
    else
        printf 'deleted-open check unavailable\n'
    fi
}

has_open_handles() {
    command -v lsof >/dev/null 2>&1 || return 0
    local handles_file lsof_status
    handles_file="$(mktemp "${TMPDIR:-/tmp}/vj-handle-check.XXXXXX")"
    lsof_status=0
    if [[ -d "$1" ]]; then
        lsof +D "$1" >"$handles_file" 2>/dev/null || lsof_status=$?
    else
        lsof "$1" >"$handles_file" 2>/dev/null || lsof_status=$?
    fi
    if [[ -s "$handles_file" || "$lsof_status" -gt 1 ]]; then
        rm -f "$handles_file"
        return 0
    fi
    rm -f "$handles_file"
    return 1
}

has_active_build() {
    local pid comm args
    while read -r pid comm args; do
        [[ -n "$pid" && "$pid" != "$$" ]] || continue
        comm="${comm##*/}"
        [[ "$comm" == "zig" ]] || continue
        [[ "$args" =~ (^|[[:space:]])build([[:space:]]|$) ]] || continue
        # Zig does not keep every cache object open while it compiles. A
        # scheduled prune must honor the live build process itself, including
        # periods between compiler/linker children, or it can delete objects
        # that the same build will read later.
        return 0
    done < <(ps -axo pid=,comm=,command=)
    return 1
}

prune_project_cache() {
    local cache_root="$repo_root/.zig-cache"
    local cache_size_kb handles_file lsof_status
    [[ "${VJ_DEV_PRUNE_ZIG_CACHE:-0}" == "1" ]] || return 0
    [[ -d "$cache_root/o" ]] || return 0
    cache_size_kb="$(du -sk "$cache_root" 2>/dev/null | awk 'NR==1 {print $1}')"
    [[ -n "$cache_size_kb" && "$cache_size_kb" -gt "$max_project_cache_kb" ]] || return 0

    if has_active_build; then
        printf 'project Zig cache: skip pruning while VJ/Zig work is running\n'
        return 0
    fi
    if ! command -v lsof >/dev/null 2>&1; then
        printf 'project Zig cache: skip pruning while files are open\n'
        return 0
    fi
    handles_file="$(mktemp "${TMPDIR:-/tmp}/vj-zig-cache-handles.XXXXXX")"
    lsof_status=0
    lsof -nP +D "$cache_root" >"$handles_file" 2>/dev/null || lsof_status=$?
    if (( lsof_status > 1 )); then
        printf 'project Zig cache: skip pruning because open-handle state is uncertain\n'
        rm -f "$handles_file"
        return 0
    fi
    if [[ -s "$handles_file" ]]; then
        printf 'project Zig cache: skip pruning while cache files are open\n'
        rm -f "$handles_file"
        return 0
    fi

    # Zig's h/ and z/ records reference paths in o/. Removing individual o/
    # directories leaves apparently valid records pointing to missing files.
    # Preserve unrelated overlays and clear compiler-owned state as one unit.
    rm -f "$handles_file"
    rm -rf -- "$cache_root/args" "$cache_root/h" "$cache_root/o" \
        "$cache_root/tmp" "$cache_root/z"
    printf 'cleared idle Zig compiler cache (%s KB)\n' "$cache_size_kb"
}

prune_native_cache() {
    local cache_root="$repo_root/.vj-cache/native"
    local cache_size_kb
    [[ -d "$cache_root" ]] || return 0
    cache_size_kb="$(du -sk "$cache_root" 2>/dev/null | awk 'NR==1 {print $1}')"
    [[ -n "$cache_size_kb" && "$cache_size_kb" -gt "$max_vj_native_cache_kb" ]] || return 0

    if ! command -v lsof >/dev/null 2>&1; then
        printf 'native VJ cache: skip pruning because lsof is unavailable\n'
        return 0
    fi
    if has_open_handles "$cache_root"; then
        printf 'native VJ cache: skip pruning while files are open or handle check is uncertain\n'
        return 0
    fi

    local candidate size_kb total_kb candidate_file
    local -a cache_roots=()
    total_kb="$cache_size_kb"
    [[ -d "$cache_root/artifacts" ]] && cache_roots+=("$cache_root/artifacts")
    [[ -d "$cache_root/objects" ]] && cache_roots+=("$cache_root/objects")
    if (( ${#cache_roots[@]} == 0 )); then
        printf 'native VJ cache: skip pruning because cache subdirectories are absent\n'
        return 0
    fi
    candidate_file="$(mktemp "${TMPDIR:-/tmp}/vj-native-cache-candidates.XXXXXX")"
    find "${cache_roots[@]}" -type f \
        -exec stat -f '%m %z %N' {} + 2>/dev/null | sort -n >"$candidate_file"
    while IFS=' ' read -r _ size_bytes candidate; do
        (( total_kb <= max_vj_native_cache_kb )) && break
        [[ -f "$candidate" ]] || continue
        size_kb=$(( (size_bytes + 1023) / 1024 ))
        rm -f "$candidate"
        total_kb=$((total_kb - size_kb))
        printf 'removed oldest native VJ cache file %s (%s KB)\n' "$candidate" "$size_kb"
    done <"$candidate_file"
    rm -f "$candidate_file"
}

prune_benchmark_cache() {
    local cache_root="$repo_root/.benchmark-native"
    [[ -d "$cache_root" ]] || return 0

    if ! command -v lsof >/dev/null 2>&1; then
        printf 'benchmark cache: skip pruning because lsof is unavailable\n'
        return 0
    fi
    if has_open_handles "$cache_root"; then
        printf 'benchmark cache: skip pruning while files are open or handle check is uncertain\n'
        return 0
    fi

    find "$cache_root" -mindepth 1 -depth -delete
    printf 'removed idle benchmark cache: %s\n' "$cache_root"
}

prune() {
    local removed_count=0
    local candidate

    if (( $(free_kb) < min_free_kb )); then
        printf 'free-space watermark: below %s KB; pruning rebuildable VJ temp trees\n' "$min_free_kb"
    fi

    if has_active_build; then
        printf 'temporary VJ cleanup: defer while an active repository build is running\n'
        return 0
    fi

    local temp_root open_handles_file lsof_status candidate_file
    for temp_root in "$tmp_root" /private/tmp; do
        [[ -d "$temp_root" ]] || continue
        [[ "$temp_root" == "$tmp_root" && "$temp_root" == "/private/tmp" ]] && continue
        candidate_file="$(mktemp "${TMPDIR:-/tmp}/vj-temp-candidates.XXXXXX")"
        if (( max_age_days < 0 )); then
            find "$temp_root" -mindepth 1 -maxdepth 1 -type d \
                \( -name 'vj-*' -o -name 'vj_native_pipeline_*' -o -name 'google-play-*' -o -name 'linkworld-*' \) -print0 >"$candidate_file"
            find "$temp_root" -mindepth 1 -maxdepth 1 -type f \
                \( -name 'vj-*' -o -name 'vj_native_pipeline_*' -o -name 'google-play-*' -o -name 'linkworld-*' \) \
                ! -name 'vj-build-*.lock' -print0 >>"$candidate_file"
        else
            find "$temp_root" -mindepth 1 -maxdepth 1 -type d -mtime +"$max_age_days" \
                \( -name 'vj-*' -o -name 'vj_native_pipeline_*' -o -name 'google-play-*' -o -name 'linkworld-*' \) -print0 >"$candidate_file"
            find "$temp_root" -mindepth 1 -maxdepth 1 -type f -mtime +"$max_age_days" \
                \( -name 'vj-*' -o -name 'vj_native_pipeline_*' -o -name 'google-play-*' -o -name 'linkworld-*' \) \
                ! -name 'vj-build-*.lock' -print0 >>"$candidate_file"
        fi
        [[ -s "$candidate_file" ]] || { rm -f "$candidate_file"; continue; }
        open_handles_file="$(mktemp "${TMPDIR:-/tmp}/vj-temp-handles.XXXXXX")"
        lsof_status=0
        if command -v lsof >/dev/null 2>&1; then
            lsof +D "$temp_root" >"$open_handles_file" 2>/dev/null || lsof_status=$?
        else
            lsof_status=2
        fi
        if (( lsof_status > 1 )); then
            printf 'skip %s: cannot establish open-handle safety state\n' "$temp_root" >&2
            rm -f "$open_handles_file"
            rm -f "$candidate_file"
            continue
        fi
        while IFS= read -r -d '' candidate; do
            [[ "$candidate" == "$temp_root/vj-zig-cache."* ]] && continue
            if ! grep -Fq "$candidate" "$open_handles_file"; then
                rm -rf -- "$candidate"
                removed_count=$((removed_count + 1))
                if [[ "${VJ_DEV_RESOURCE_QUIET:-0}" != "1" ]]; then
                    printf 'removed %s\n' "$candidate"
                fi
            fi
        done <"$candidate_file"
        rm -f "$open_handles_file"
        rm -f "$candidate_file"
    done

    prune_benchmark_cache
    prune_project_cache
    prune_native_cache

    printf 'removed temporary roots: %s\n' "$removed_count"
    if [[ "${VJ_DEV_RESOURCE_QUIET:-0}" != "1" ]]; then
        report
    fi
}

throttle() {
    local pid command
    while read -r pid command; do
        [[ -n "$pid" ]] || continue
        [[ "$pid" == "$$" ]] && continue
        if renice +15 -p "$pid" >/dev/null 2>&1; then
            printf 'lowered priority: pid=%s %s\n' "$pid" "$command"
        fi
    done < <(
        ps -axo pid=,command= \
            | awk 'index($0, "a" "wk") == 0 && $0 ~ /\/bin\/vj |\/vj (run|compiler-service)|zig build|zig build-exe|zig build-lib/ {print $1, $2}'
    )
}

prune_docker_cache_volumes() {
    if [[ "${VJ_DEV_DOCKER_CACHE_PRUNE:-}" != "CONFIRM" ]]; then
        printf 'docker cache prune: refused; set VJ_DEV_DOCKER_CACHE_PRUNE=CONFIRM for explicit approval\n'
        return 2
    fi
    command -v docker >/dev/null 2>&1 || {
        printf 'docker cache prune: docker is unavailable\n'
        return 1
    }

    local volume
    while IFS= read -r volume; do
        [[ -n "$volume" ]] || continue
        case "$volume" in
            vj-choice-*|vj-race-*|vj-linux-release-cache)
                docker volume rm "$volume"
                printf 'removed dangling VJ Docker cache volume: %s\n' "$volume"
                ;;
        esac
    done < <(docker volume ls -qf dangling=true)
}

case "${1:-}" in
    report) report ;;
    check) check ;;
    prune) prune ;;
    throttle) throttle ;;
    docker-prune) prune_docker_cache_volumes ;;
    *) usage >&2; exit 2 ;;
esac
