#!/usr/bin/env bash
# LT-040: Stage Five minimum package ecosystem gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

python3 scripts/checks/stages/check_vj_stage_five_package_ecosystem_contract.py

echo "RUN zig build -Dre2=false test-package"
# Package/lockfile tests do not exercise the optional native RE2 backend. Keep
# this gate independent from the target-matched RE2 archive so a missing
# optional vendor payload cannot masquerade as a package-manager failure.
"$repo_root/scripts/maintenance/vj_build.sh" -Dre2=false test-package

./scripts/checks/stages/check_vj_stage_five_package_clean_env.sh

echo "VJ Stage Five package ecosystem gate passed"
echo "VJ Stage Five: completes VJLANG-LT-040"
