#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../" && pwd)"

# The former single-instance VJ host was retired with the old integration
# architecture. The maintained GA command now owns the complete product
# contract, including the current component runtime, artifact boundary,
# schema lifecycle, worker cancellation, HTTP, JWT, and client gates.
exec bash "$repo_root/scripts/checks/product/vjblog/check_vjblog_ga.sh"
