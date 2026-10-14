#!/usr/bin/env bash
# Run all foundation product fixtures through VM and native execution.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

scripts/checks/language/check_vj_server_product_fixture.sh
scripts/checks/language/check_vj_game_product_fixture.sh
scripts/checks/language/check_vj_tool_product_fixture.sh

echo "VJ foundation product fixtures VM-native gate passed"
