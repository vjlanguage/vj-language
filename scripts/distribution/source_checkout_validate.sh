#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: scripts/distribution/source_checkout_validate.sh

Run the canonical Stage 9 source-checkout helper validation sequence:
1. source-checkout helper policy checks
2. clean temp-home install through make install-user
3. helper-owned --version proof from a clean temp cwd
4. hello-world and basic-module-import smoke from that same clean temp cwd

This lane validates the repo-dev helper contract only. It does not claim public
release installation; public install proof stays on make release-validate.
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

repo_root="$(cd "$(dirname "$0")/../../" && pwd)"
tmp_home="$(mktemp -d "${TMPDIR:-/tmp}/vj-source-checkout-home.XXXXXX")"
tmp_cwd="$(mktemp -d "${TMPDIR:-/tmp}/vj-source-checkout-cwd.XXXXXX")"
helper_bin="${tmp_home}/.local/bin/vj"
hello_smoke="${repo_root}/examples/tutorial/01HelloWorld.vj"
module_import_smoke="${repo_root}/examples/tutorial/13BasicModuleImportSmoke.vj"

cleanup() {
    rm -rf "${tmp_home}" "${tmp_cwd}"
}
trap cleanup EXIT

run_cmd() {
    echo "+ $*"
    "$@"
}

run_cmd_in_dir() {
    local dir="$1"
    shift
    echo "+ (cd $dir && $*)"
    (
        cd "$dir"
        "$@"
    )
}

echo "source_checkout_repo_root=${repo_root}"
echo "source_checkout_temp_home=${tmp_home}"
echo "source_checkout_temp_cwd=${tmp_cwd}"
echo "source_checkout_helper_bin=${helper_bin}"

run_cmd make -C "${repo_root}" check-release-local-user-install
run_cmd make -C "${repo_root}" check-release-system-install
run_cmd make -C "${repo_root}" check-release-install-helper-prerequisites
run_cmd make -C "${repo_root}" check-release-source-checkout-validation-sequence

run_cmd env HOME="${tmp_home}" make -C "${repo_root}" install-user
run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" --version
run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" run "${hello_smoke}"
run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" run "${module_import_smoke}"
