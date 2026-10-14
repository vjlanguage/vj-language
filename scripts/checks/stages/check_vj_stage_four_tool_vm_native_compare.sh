#!/usr/bin/env bash
# LT-036.1: compare Stage Four tool VM vs native observables and exits.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-tool-vm-native-compare-2026-07-30.md

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 036.1 compare contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-036.1" \
    "STAGE4_TOOL" \
    "STAGE4_TOOL_CLI" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 036.1 contract missing: $phrase"
        exit 1
    fi
done

./scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh
./scripts/checks/stages/check_vj_stage_four_tool_cli_vm_native.sh

echo "VJ Stage Four tool VM-native compare passed"
