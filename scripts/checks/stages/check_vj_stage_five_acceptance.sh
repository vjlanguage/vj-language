#!/usr/bin/env bash
# LT-045: Stage Five final acceptance.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

record=docs/completed/vj-language-stage-five-acceptance-2026-07-30.md
if [[ ! -f "$record" ]]; then
    echo "ERROR: missing Stage Five acceptance record"
    exit 1
fi

for phrase in \
    "VJLANG-LT-045.5" \
    "VJLANG-LT-038" \
    "VJLANG-LT-045" \
    "check-vj-stage-five-quality-gates" \
    "Next bounded language scope" \
    "Explicit Non-claims" \
    "Stage exit goal check"
do
    if ! grep -Fq "$phrase" "$record"; then
        echo "ERROR: acceptance record missing: $phrase"
        exit 1
    fi
done

echo "=== 045.1–045.4 quality + product evidence ==="
make check-vj-stage-five-quality-gates

echo "PASS: Stage Five acceptance record present"
echo "VJ Stage Five acceptance gates passed"
echo "VJ Stage Five: completes VJLANG-LT-045"
