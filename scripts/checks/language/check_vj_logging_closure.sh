#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-016.5: aggregate logging contract, examples, deterministic output, formatter.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

python3 scripts/checks/language/check_vj_logging_levels_fields_context_contract.py
python3 scripts/checks/language/check_vj_logging_sinks_ownership_contract.py
python3 scripts/checks/language/check_vj_logging_redaction_secrets_contract.py
python3 scripts/checks/language/check_vj_product_logging_examples_contract.py

./scripts/checks/language/check_vj_product_logging_examples_vm_native.sh
./scripts/checks/language/check_vj_logging_deterministic_output_vm_native.sh

$VJ_ARTIFACT_ROOT/bin/vjfmt --check \
    tests/misc/testProductLoggingExamples.vj \
    tests/misc/testLoggingDeterministicOutput.vj \
    tests/misc/testLoggingFailureDiagnostics.vj

python3 - <<'PY'
from pathlib import Path
root = Path(".")
docs = [
    root / "docs/plan/vj-language-logging-levels-fields-context-2026-07-30.md",
    root / "docs/plan/vj-language-logging-sinks-ownership-2026-07-30.md",
    root / "docs/plan/vj-language-logging-redaction-secrets-2026-07-30.md",
    root / "docs/plan/vj-language-product-logging-examples-2026-07-30.md",
    root / "docs/plan/vj-language-logging-deterministic-output-2026-07-30.md",
]
for path in docs:
    if not path.is_file():
        raise SystemExit(f"missing {path}")
print("VJ logging docs: 016.1–016.5 plan contracts present")
PY

echo "VJ logging LT-016 closure passed"
