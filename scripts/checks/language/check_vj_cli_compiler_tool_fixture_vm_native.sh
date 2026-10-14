#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-020.5: durable compiler-tool CLI convention fixture (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-cli-tool-fixture.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

python3 scripts/checks/language/check_vj_cli_argument_help_contract.py
python3 scripts/checks/language/check_vj_cli_subcommand_env_config_contract.py
python3 scripts/checks/language/check_vj_cli_exit_code_contract.py
python3 scripts/checks/language/check_vj_cli_completion_diagnostics_contract.py

fixture=tests/misc/testCliCompilerToolFixture.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" \
    >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

if ! grep -q "cli compiler tool fixture ok" "$smoke_root/vm.log"; then
    echo "ERROR: VM fixture missing success marker"
    exit 1
fi
if ! grep -q "cli compiler tool fixture ok" "$smoke_root/native.log"; then
    echo "ERROR: native fixture missing success marker"
    exit 1
fi

echo "VJ CLI compiler-tool fixture VM-native matrix passed"
