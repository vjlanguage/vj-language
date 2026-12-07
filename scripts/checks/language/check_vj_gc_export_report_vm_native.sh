#!/usr/bin/env bash
# Verify LT-023.4 std.gc structured export on VM and native.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-gc-structured-export-2026-07-30.md
fixture=tests/misc/testGcExportReport.vj
mod=engine/vj/cpp/std/gc.vj

for path in "$contract" "$fixture" "$mod"; do
    if [[ ! -f "$path" ]]; then
        echo "ERROR: missing $path" >&2
        exit 1
    fi
done

for phrase in \
    "VJLANG-LT-023.4" \
    "vj.gc.diagnostic.v1" \
    "exportReport" \
    "_gc_export_report" \
    "vj_gc_diagnostics_format_json" \
    "hard-real-time"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: contract missing: $phrase" >&2
        exit 1
    fi
done

if ! grep -Fq "export func exportReport" "$mod"; then
    echo "ERROR: std.gc missing exportReport" >&2
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-gc-export.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
for marker in GC_EXPORT_LEN= GC_EXPORT_SCHEMA=vj.gc.diagnostic.v1 GC_EXPORT_OK; do
    if ! grep -Fq "$marker" "$smoke_root/vm.log"; then
        echo "ERROR: VM missing marker: $marker" >&2
        cat "$smoke_root/vm.log" >&2
        exit 1
    fi
done

$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"
for marker in GC_EXPORT_LEN= GC_EXPORT_SCHEMA=vj.gc.diagnostic.v1 GC_EXPORT_OK; do
    if ! grep -Fq "$marker" "$smoke_root/native.log"; then
        echo "ERROR: native missing marker: $marker" >&2
        cat "$smoke_root/native.log" >&2
        exit 1
    fi
done

echo "VJ GC structured export VM-native gate passed"
