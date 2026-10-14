#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-028.2: Stage Four durable server product fixture on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

requirements=docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md
fixture=tests/misc/testStageFourServerProduct.vj

if [[ ! -f "$requirements" ]]; then
    echo "ERROR: missing 028.1 requirements contract"
    exit 1
fi
if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing Stage Four server fixture"
    exit 1
fi

for phrase in \
    "VJLANG-LT-028.2" \
    "028.3" \
    "std.socket" \
    "std.db" \
    "std.task" \
    "listenTcp" \
    "request admitted" \
    "[REDACTED]" \
    "ERR 500" \
    "accept timeout observation returns null" \
    "listener survives accept timeout" \
    "shutdown closes pending/ready task after failure" \
    "shutdown closes listener" \
    "shutdown closes database"
do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: Stage Four server fixture missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-server.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

echo "VJ Stage Four server product VM-native gate passed"
