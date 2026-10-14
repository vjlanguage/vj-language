#!/usr/bin/env bash
# LT-036.2: Stage Four tool module/package/FFI acceptance cases.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-tool-module-package-2026-07-30.md
fixture=tests/misc/testStageFourToolProduct.vj
helper=tests/misc/stageFourToolScan.vj

if [[ ! -f "$contract" || ! -f "$fixture" || ! -f "$helper" ]]; then
    echo "ERROR: missing 036.2 inputs"
    exit 1
fi

for phrase in \
    "VJLANG-LT-036.2" \
    "stageFourToolScan.vj" \
    "test-package" \
    "test-ffi" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 036.2 contract missing: $phrase"
        exit 1
    fi
done

for phrase in \
    'from "./stageFourToolScan"' \
    "036.2 module export toolDiagCode" \
    "036.2 module export formatToolExit"
do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: fixture missing 036.2 case: $phrase"
        exit 1
    fi
done

for phrase in "export func scanOne" "export func formatToolExit" "export func toolDiagCode"; do
    if ! grep -Fq "$phrase" "$helper"; then
        echo "ERROR: helper missing export: $phrase"
        exit 1
    fi
done

./scripts/checks/stages/check_vj_stage_four_tool_vm_native_compare.sh

echo "RUN zig build test-package"
"$repo_root/scripts/maintenance/vj_build.sh" test-package

echo "RUN zig build test-ffi"
"$repo_root/scripts/maintenance/vj_build.sh" test-ffi

echo "VJ Stage Four tool module/package/FFI cases passed"
