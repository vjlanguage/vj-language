#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"

# These are generated VJBlog/client outputs only. Runtime data under .tmp is
# intentionally preserved because it may contain the developer's local posts.
rm -rf -- \
    "$repo_root/vjblog/client/dist" \
    "$repo_root/vjblog/client/.vite" \
    "$repo_root/vjblog/client/node_modules/.vite"

echo "vjblog local generated cache cleaned"
