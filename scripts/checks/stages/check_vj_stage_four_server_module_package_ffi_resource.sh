#!/usr/bin/env bash
# LT-029.3: Stage Four server module/package/FFI/resource acceptance cases.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-server-module-package-ffi-resource-2026-07-30.md
fixture=tests/misc/testStageFourServerProduct.vj
helper=tests/misc/stageFourServerRoutes.vj

if [[ ! -f "$contract" || ! -f "$fixture" || ! -f "$helper" ]]; then
    echo "ERROR: missing 029.3 inputs"
    exit 1
fi

for phrase in \
    "VJLANG-LT-029.3" \
    "stageFourServerRoutes.vj" \
    "test-package" \
    "test-ffi" \
    "use-after-close" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 029.3 contract missing: $phrase"
        exit 1
    fi
done

for phrase in \
    'from "./stageFourServerRoutes"' \
    "029.3 module export" \
    "db connection int is not a TcpListener" \
    "use-after-close accept fails closed" \
    "use-after-close db query fails closed" \
    "second listener close remains defined/idempotent"
do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: fixture missing 029.3 case: $phrase"
        exit 1
    fi
done

for phrase in "export func usersRoute" "export func formatOk" "export func formatErr"; do
    if ! grep -Fq "$phrase" "$helper"; then
        echo "ERROR: helper missing export: $phrase"
        exit 1
    fi
done

./scripts/checks/stages/check_vj_stage_four_server_vm_native_compare.sh

echo "RUN zig build test-package"
"$repo_root/scripts/maintenance/vj_build.sh" test-package

echo "RUN zig build test-ffi"
"$repo_root/scripts/maintenance/vj_build.sh" test-ffi

echo "VJ Stage Four 029.3: module/package/FFI/resource cases passed"
