#!/usr/bin/env bash
# LT-044: Stage Five continuous quality gates (fail closed).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-five-quality-gates-2026-07-30.md
if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing quality gates contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-044.1" \
    "VJLANG-LT-044.2" \
    "VJLANG-LT-044.3" \
    "VJLANG-LT-044.4" \
    "VJLANG-LT-044.5" \
    "check-vj-stage-four-acceptance" \
    "check-vj-stage-five-clean-install" \
    "Fail closed" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: quality gates contract missing: $phrase"
        exit 1
    fi
done

run() {
    echo "RUN $*"
    "$@"
}

echo "=== 044.1 foundation / syntax / package ==="
run python3 scripts/checks/language/check_vj_language_foundation_contract.py
run python3 scripts/checks/language/check_vj_syntax_inventory.py
run "$repo_root/scripts/maintenance/vj_build.sh" test-package

echo "=== 044.2 product / CLI / compatibility ==="
run make check-vj-stage-five-cli-inventory
run make check-vj-stage-five-compatibility-migration
run make check-vj-stage-five-product-docs
run make check-vj-stage-five-change-proposal-process
run make check-vj-stage-five-package-ecosystem
# Stage Four acceptance is heavy; keep as required product lane.
run make check-vj-stage-four-acceptance

echo "=== 044.3 perf / observability / clean install ==="
run python3 scripts/checks/language/check_vj_runtime_observability_reference_contract.py
run make check-vj-product-perf-gate
run make check-vj-stage-five-clean-install

echo "VJ Stage Five continuous quality gates passed"
echo "VJ Stage Five: completes VJLANG-LT-044"
