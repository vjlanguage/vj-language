#!/usr/bin/env bash
set -euo pipefail

# Resolve one product namespace after a build. Ambiguity is an error: callers
# must not guess between target/configuration-owned artifacts.
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
product="${1:?usage: find_root.sh <product-name> [executable-name]}"
executable_name="${2:-$product}"
mapfile -t roots < <(find "$repo_root/zig-out/targets" -type f -path "*/bin/$executable_name" -perm -111 -print | sed "s#/bin/$executable_name$##" | sort -u)
if [[ "${#roots[@]}" -ne 1 ]]; then
    printf 'expected exactly one isolated artifact root for %s, found %s:\n' "$product" "${#roots[@]}" >&2
    printf '  %s\n' "${roots[@]}" >&2
    exit 1
fi
printf '%s\n' "${roots[0]}"
