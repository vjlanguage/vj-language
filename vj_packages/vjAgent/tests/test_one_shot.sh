#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <installed-bin/vj>" >&2
    exit 2
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_binary="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT

export VJ_FAKE_ACP_PYTHON="$(command -v python3)"
export VJ_FAKE_ACP_AGENT="$repo_root/vj_packages/vjAgent/tests/fake_acp_agent.py"
export VJ_FAKE_ACP_CWD="$scratch"

run_with_timeout() {
    python3 - "$@" <<'PY'
import subprocess
import sys

try:
    completed = subprocess.run(sys.argv[1:], timeout=20)
except subprocess.TimeoutExpired:
    print("vjAgent ACP test exceeded 20 seconds", file=sys.stderr)
    raise SystemExit(124)
raise SystemExit(completed.returncode)
PY
}

"$vj_binary" build "$repo_root/vj_packages/vjAgent/tests/oneShot.vj" --emit program -o "$scratch/oneShot.vjp"
for mode in normal split-utf8 stderr-flood permission permission-reject-always permission-no-reject wrong-version malformed wrong-id early-exit; do
    VJ_FAKE_ACP_MODE="$mode" run_with_timeout "$vj_binary" run "$repo_root/vj_packages/vjAgent/tests/oneShot.vj"
    VJ_FAKE_ACP_MODE="$mode" run_with_timeout "$vj_binary" run "$scratch/oneShot.vjp"
done
run_with_timeout "$vj_binary" run "$repo_root/vj_packages/vjAgent/tests/oneShot.vj"
run_with_timeout "$vj_binary" run "$scratch/oneShot.vjp"
echo "vjAgent ACP v1 one-shot source and checked tests passed"
