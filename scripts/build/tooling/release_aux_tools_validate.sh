#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_build_script="${repo_root}/scripts/maintenance/vj_build.sh"

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

usage() {
    cat <<'EOF'
Usage: scripts/build/tooling/release_aux_tools_validate.sh

Run the canonical Stage 9 maintainer/developer auxiliary-tool install lane:
1. auxiliary-tool policy checks
2. opt-in auxiliary-tool install build
3. installed-binary existence checks
4. dedicated auxiliary-tool proof commands

This lane is intentionally separate from shipped `release-*` bundle evidence.
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

run_cmd() {
    echo "+ $*"
    if [[ "${1:-}" == "zig" && "${2:-}" == "build" ]]; then
        shift 2
        "$vj_build_script" "$@"
        return
    fi
    "$@"
}

aux_tools_bin_dir="$VJ_ARTIFACT_ROOT/bin"

tool_path() {
    local tool_name="$1"
    printf '%s/%s' "${aux_tools_bin_dir}" "${tool_name}"
}

require_file() {
    local path="$1"
    if [[ ! -f "${path}" ]]; then
        echo "missing required auxiliary-tool artifact: ${path}" >&2
        exit 1
    fi
}

require_absent() {
    local path="$1"
    if [[ -e "${path}" ]]; then
        echo "unexpected excluded auxiliary/test artifact present: ${path}" >&2
        exit 1
    fi
}

policy_checks=(
    "check-release-aux-tools"
    "check-release-aux-tools-install-lane"
    "check-release-aux-tools-default-location"
)

for target in "${policy_checks[@]}"; do
    run_cmd make "${target}"
done

run_cmd zig build -Dinstall_aux_tools=true

echo "aux_tools_bin_dir=${aux_tools_bin_dir}"

require_file "$(tool_path "vj")"
require_file "$(tool_path "vjpm")"
require_file "$(tool_path "vjc")"
require_file "$(tool_path "vjbuild")"
require_file "$(tool_path "vjfmt")"
require_file "$(tool_path "vjdoc")"
require_absent "$(tool_path "test_runner")"
require_absent "$(tool_path "test_test_runner")"

run_cmd "$(tool_path "vjpm")" --version
run_cmd "$(tool_path "vjc")" --help
run_cmd "$(tool_path "vjbuild")" --version
run_cmd "$(tool_path "vjfmt")" --help
run_cmd "$(tool_path "vjdoc")" --version
