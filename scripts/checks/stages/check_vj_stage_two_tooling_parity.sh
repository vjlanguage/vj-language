#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-021.3: naming, editor, formatter, documentation, and VM/native parity.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

python3 scripts/checks/stages/check_vj_stage_two_tooling_parity_contract.py
python3 scripts/checks/stages/check_vj_stage_two_docs_contract.py
python3 scripts/checks/language/check_vj_serialization_config_docs_contract.py
python3 scripts/checks/language/check_vj_editor_grammar_contract.py

python3 scripts/checks/language/check_vj_camelcase.py \
    --scope launch-stdlib \
    --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt \
    --fail-on-new-violations

fmt_files=(
    tests/misc/testFsProductFixtures.vj
    tests/misc/testProductConfigFixtures.vj
    tests/misc/testProductLoggingExamples.vj
    tests/misc/testCliCompilerToolFixture.vj
    tests/misc/testStageTwoPromotedCapabilityUsers.vj
    tests/parser/fixtures/task042FormatterRoundtrip.vj
)
$VJ_ARTIFACT_ROOT/bin/vjfmt --check "${fmt_files[@]}"

python3 scripts/checks/language/check_vj_vm_native_parity.py

echo "VJ Stage Two naming/editor/formatter/docs/parity lane passed"
