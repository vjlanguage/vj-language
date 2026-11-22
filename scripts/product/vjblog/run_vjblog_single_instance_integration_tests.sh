#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../" && pwd)"
runner="$repo_root/scripts/checks/product/vjblog/run_ga_module.py"
failures=()
modules="$(python3 "$runner" --list)"

while IFS=$'\t' read -r module description; do
    [[ -n "$module" ]] || continue
    printf 'Running VJBlog integration module: %s — %s\n' "$module" "$description"
    if ! python3 "$runner" --module "$module"; then
        failures+=("$module")
    fi
done <<< "$modules"

if ((${#failures[@]} > 0)); then
    printf 'VJBlog integration modules failed: %s\n' "${failures[*]}" >&2
    exit 1
fi

printf 'All VJBlog integration modules passed.\n'
