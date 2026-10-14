#!/usr/bin/env bash
# LT-037: Stage Four acceptance — server, game, and tool product gates.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-acceptance-commands-2026-07-30.md
if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing Stage Four acceptance commands contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-037.1" \
    "VJLANG-LT-037.2" \
    "check-vj-stage-four-server" \
    "check-vj-stage-four-game" \
    "check-vj-stage-four-tool-acceptance" \
    "check_vj_stage_four_acceptance.sh" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: acceptance contract missing: $phrase"
        exit 1
    fi
done

echo "=== 037.1/037.2 server ==="
make check-vj-stage-four-server
make check-vj-stage-four-server-concurrency-gc
./scripts/checks/stages/check_vj_stage_four_server_acceptance.sh

echo "=== 037.1/037.2 game ==="
make check-vj-stage-four-game
make check-vj-stage-four-game-runtime
make check-vj-stage-four-game-host

echo "=== 037.1/037.2 tool ==="
make check-vj-stage-four-tool
make check-vj-stage-four-tool-cli
make check-vj-stage-four-tool-acceptance

echo "=== 037.3 durability ==="
python3 scripts/checks/stages/check_vj_stage_four_regression_durability_contract.py

echo "=== 037.4 root-cause log ==="
python3 scripts/checks/stages/check_vj_stage_four_root_cause_log_contract.py

echo "=== 037.5 change record ==="
python3 scripts/checks/stages/check_vj_stage_four_acceptance_record_contract.py

echo "VJ Stage Four acceptance gates passed"
echo "VJ Stage Four: completes VJLANG-LT-037"
