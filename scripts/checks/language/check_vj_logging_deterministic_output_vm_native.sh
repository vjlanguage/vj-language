#!/usr/bin/env bash
# Verify LT-016.5 deterministic golden log lines and failure diagnostics.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-logging-deterministic.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

golden_fixture=tests/misc/testLoggingDeterministicOutput.vj
diag_fixture=tests/misc/testLoggingFailureDiagnostics.vj

expected1='info|server|request admitted|correlationId=req-1;route=/users;status=200;token=[REDACTED];'
expected2='error|server|auth failed|correlationId=req-2;password=[REDACTED];route=/login;status=401;'
expected3='warn|game|asset missing|apiKey=[REDACTED];'

assert_goldens() {
    local log_file=$1
    local label=$2
    for expected in "$expected1" "$expected2" "$expected3"; do
        if ! grep -Fxq "$expected" "$log_file"; then
            echo "ERROR: ${label} missing golden line: ${expected}" >&2
            cat "$log_file" >&2
            exit 1
        fi
    done
}

$VJ_ARTIFACT_ROOT/bin/vj run "$golden_fixture" --no-cache >"$smoke_root/vm.golden"
$VJ_ARTIFACT_ROOT/bin/vj build "$golden_fixture" --emit exe -o "$smoke_root/native-golden" \
    >"$smoke_root/build-golden.log"
"$smoke_root/native-golden" >"$smoke_root/native.golden"

assert_goldens "$smoke_root/vm.golden" "VM"
assert_goldens "$smoke_root/native.golden" "native"

$VJ_ARTIFACT_ROOT/bin/vj run "$diag_fixture" --no-cache >"$smoke_root/vm.diag"
$VJ_ARTIFACT_ROOT/bin/vj build "$diag_fixture" --emit exe -o "$smoke_root/native-diag" \
    >"$smoke_root/build-diag.log"
"$smoke_root/native-diag" >"$smoke_root/native.diag"

echo "VJ logging deterministic output and failure diagnostics VM-native passed"
