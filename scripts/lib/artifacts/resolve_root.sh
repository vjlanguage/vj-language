#!/usr/bin/env bash
set -euo pipefail

# Resolve the single canonical host artifact root for local developer commands.
# CI and release scripts may still provide VJ_ARTIFACT_ROOT explicitly.
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_configuration="${VJ_ARTIFACT_CONFIGURATION:-}"

# Runtime artifact selection is host-ISA specific.  Cross-target builds may
# produce other namespaces, but a normal runtime/benchmark command must never
# consume them implicitly or through an explicit path typo.
host_target_prefix=""
case "$(uname -s):$(uname -m)" in
    Darwin:arm64|Darwin:aarch64)
        host_target_prefix="aarch64-macos."
        ;;
    Darwin:x86_64|Darwin:amd64)
        host_target_prefix="x86_64-macos."
        ;;
    Linux:aarch64|Linux:arm64)
        host_target_prefix="aarch64-linux."
        ;;
    Linux:x86_64|Linux:amd64)
        host_target_prefix="x86_64-linux."
        ;;
    *)
        echo "Unsupported host platform for automatic VJ artifact selection: $(uname -s) $(uname -m). Provide VJ_ARTIFACT_ROOT explicitly." >&2
        exit 1
        ;;
esac

if [[ -n "${VJ_ARTIFACT_ROOT:-}" ]]; then
    case "$VJ_ARTIFACT_ROOT" in
        */zig-out/targets/*/*) ;;
        *)
            echo "VJ_ARTIFACT_ROOT is not a canonical target/configuration namespace: $VJ_ARTIFACT_ROOT" >&2
            exit 1
            ;;
    esac
    explicit_target_namespace="${VJ_ARTIFACT_ROOT%/*}"
    explicit_target_name="${explicit_target_namespace##*/}"
    if [[ "$explicit_target_name" != "$host_target_prefix"* ]]; then
        echo "VJ_ARTIFACT_ROOT target is not isolated to the host ISA/OS ($host_target_prefix): $VJ_ARTIFACT_ROOT" >&2
        exit 1
    fi
    if [[ ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
        echo "VJ artifact is missing: $VJ_ARTIFACT_ROOT/bin/vj" >&2
        exit 1
    fi
    printf '%s\n' "$VJ_ARTIFACT_ROOT"
    exit 0
fi

roots=()
while IFS= read -r binary; do
    root="${binary%/bin/vj}"
    target="${root%/*}"
    target_name="${target##*/}"
    if [[ "$target_name" != "$host_target_prefix"* ]]; then
        continue
    fi
    if [[ -n "$artifact_configuration" ]]; then
        configuration="${root##*/}"
        if [[ "$configuration" != "$artifact_configuration" &&
              "$configuration" != "$artifact_configuration-"* ]]; then
            continue
        fi
    fi
    roots+=("$root")
# Only the canonical host root is eligible for implicit runtime selection:
# zig-out/targets/<target>/<configuration>/bin/vj. Isolated experiment builds
# live below zig-out/targets/vj-release-*/targets/<target>/<configuration>
# and must be selected explicitly by their owning acquisition.
done < <(find "$repo_root/zig-out/targets" -mindepth 4 -maxdepth 4 -type f -path '*/bin/vj' -perm -111 -print 2>/dev/null)

if [[ "${#roots[@]}" -eq 0 ]]; then
    if [[ -n "$artifact_configuration" ]]; then
        echo "No $artifact_configuration host VJ artifact found. Run the matching build first." >&2
    else
        echo "No host VJ artifact found. Run: zig build" >&2
    fi
    exit 1
fi

if [[ "${#roots[@]}" -ne 1 ]]; then
    # Artifact roots are immutable, so old roots may legitimately remain while
    # a service still has them mapped. For local selection, use the newest
    # executable within the requested configuration instead of deleting or
    # guessing from an unrelated directory. An explicit VJ_ARTIFACT_ROOT above
    # remains the authoritative choice for release and CI workflows.
    selected_root=""
    selected_mtime=-1
    selection_tie="false"
    for root in "${roots[@]}"; do
        binary="$root/bin/vj"
        if [[ ! -x "$binary" ]]; then
            continue
        fi
        if [[ "$(uname -s)" == "Darwin" ]]; then
            stat_mtime="$(stat -f '%m' "$binary" 2>/dev/null || true)"
        else
            stat_mtime="$(stat -c '%Y' "$binary" 2>/dev/null || true)"
        fi
        if [[ ! "$stat_mtime" =~ ^[0-9]+$ ]]; then
            continue
        fi
        if (( stat_mtime > selected_mtime )); then
            selected_root="$root"
            selected_mtime="$stat_mtime"
            selection_tie="false"
        elif (( stat_mtime == selected_mtime )); then
            selection_tie="true"
        fi
    done
    if [[ -n "$selected_root" && "$selection_tie" != "true" ]]; then
        echo "VJ artifact resolver: selected newest compatible root $selected_root" >&2
        printf '%s\n' "$selected_root"
        exit 0
    fi
    echo "Multiple VJ artifact roots found with no unique newest candidate; provide VJ_ARTIFACT_ROOT explicitly:" >&2
    printf '  %s\n' "${roots[@]}" >&2
    exit 1
fi

printf '%s\n' "${roots[0]}"
