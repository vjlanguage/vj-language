#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify LT-025.3 retention/release fixtures on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-retention-release-fixtures-2026-07-30.md
fixture=tests/misc/testRetentionReleaseFixtures.vj

for path in "$contract" "$fixture"; do
    if [[ ! -f "$path" ]]; then
        echo "ERROR: missing $path" >&2
        exit 1
    fi
done

for phrase in \
    "VJLANG-LT-025.3" \
    "025.1" \
    "025.2" \
    "025.4" \
    "typedMapFree" \
    "task.close" \
    "RETENTION_RELEASE_OK" \
    "FOUNDATION-012" \
    "testRetentionReleaseFixtures.vj"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: contract missing: $phrase" >&2
        exit 1
    fi
done

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-retention-release.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
for marker in \
    RETENTION_MAP_FREED \
    RETENTION_SET_FREED \
    RETENTION_TASK_CLOSED \
    RETENTION_ABANDONED_CLOSED \
    RETENTION_RELEASE_OK
do
    if ! grep -Fq "$marker" "$smoke_root/vm.log"; then
        echo "ERROR: VM missing marker: $marker" >&2
        cat "$smoke_root/vm.log" >&2
        exit 1
    fi
done

$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"
for marker in \
    RETENTION_MAP_FREED \
    RETENTION_SET_FREED \
    RETENTION_TASK_CLOSED \
    RETENTION_ABANDONED_CLOSED \
    RETENTION_RELEASE_OK
do
    if ! grep -Fq "$marker" "$smoke_root/native.log"; then
        echo "ERROR: native missing marker: $marker" >&2
        cat "$smoke_root/native.log" >&2
        exit 1
    fi
done

echo "VJ retention/release fixtures VM-native gate passed"
