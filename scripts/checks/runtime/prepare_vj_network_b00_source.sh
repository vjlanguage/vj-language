#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
baseline_commit="${VJ_NETWORK_B00_BASELINE_COMMIT:-2a6312a9015378827126a09737dc6e31b600e861}"

if [[ $# -ne 1 ]]; then
    echo "usage: $0 ABSOLUTE_EMPTY_DESTINATION" >&2
    exit 2
fi

destination="$1"
case "$destination" in
    /*) ;;
    *)
        echo "destination must be absolute: $destination" >&2
        exit 2
        ;;
esac
if [[ "$destination" == "/" || "$destination" == "$repo_root" || "$destination" == "${HOME:-}" ]]; then
    echo "refusing unsafe destination: $destination" >&2
    exit 2
fi
if [[ -e "$destination" ]]; then
    echo "destination already exists: $destination" >&2
    exit 2
fi

git -C "$repo_root" cat-file -e "$baseline_commit^{commit}"
git -C "$repo_root" worktree add --detach "$destination" "$baseline_commit"

while IFS= read -r line; do
    revision="${line:1:40}"
    remainder="${line:42}"
    path="${remainder%% *}"
    source="$repo_root/$path"
    target="$destination/$path"
    if [[ ! -d "$source" ]]; then
        echo "initialized source submodule is missing: $path" >&2
        exit 1
    fi
    git -C "$source" cat-file -e "$revision^{commit}"
    mkdir -p "$target"
    git -C "$source" archive "$revision" | tar -x -C "$target"
done < <(git -C "$repo_root" submodule status --recursive)

if [[ -n "$(git -C "$destination" status --porcelain --untracked-files=no)" ]]; then
    echo "prepared baseline has tracked modifications" >&2
    git -C "$destination" status --short >&2
    exit 1
fi

printf '%s\n' "$destination"
