#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-040.5: Stage Five package clean-environment smoke (staged local + fail-closed).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

vjpm="$VJ_ARTIFACT_ROOT/bin/vjpm"
if [[ ! -x "$vjpm" ]]; then
    echo "ERROR: missing $vjpm (build vjpm first)"
    exit 1
fi

work="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage5-package.XXXXXX")"
cleanup() { rm -rf "$work"; }
trap cleanup EXIT

mkdir -p "${work}/home" "${work}/cache" "${work}/project/vj_packages/demo-pkg"

cat >"${work}/project/vj.json" <<'EOF'
{
  "name": "stage5-pkg-smoke",
  "version": "1.0.0",
  "dependencies": {
    "demo-pkg": "*"
  }
}
EOF

cat >"${work}/project/vj_packages/demo-pkg/vj.json" <<'EOF'
{
  "name": "demo-pkg",
  "version": "1.2.3",
  "description": "staged local package demo-pkg",
  "main": "src/main.vj"
}
EOF

run_clean() {
    /usr/bin/env -i \
        HOME="${work}/home" \
        PATH=/nonexistent \
        VJ_CACHE="${work}/cache" \
        "$@"
}

(
    cd "${work}/project"
    run_clean "$vjpm" install >"${work}/install.out"
)

grep -Fq "demo-pkg@1.2.3" "${work}/install.out"
test -f "${work}/project/vj.lock"
grep -Fq 'name = "demo-pkg"' "${work}/project/vj.lock"
grep -Fq 'source = "vj_packages/demo-pkg"' "${work}/project/vj.lock"

# Fail closed: non-file registry must not invent packages.
bad_project="${work}/bad"
mkdir -p "$bad_project"
cat >"${bad_project}/vj.json" <<'EOF'
{
  "name": "stage5-pkg-bad",
  "version": "1.0.0",
  "dependencies": {
    "missing-pkg": "*"
  }
}
EOF

set +e
(
    cd "$bad_project"
    /usr/bin/env -i \
        HOME="${work}/home" \
        PATH=/nonexistent \
        VJ_CACHE="${work}/cache" \
        VJPM_REGISTRY="https://example.invalid/registry" \
        "$vjpm" install >"${work}/bad.out" 2>"${work}/bad.err"
)
bad_rc=$?
set -e
if [[ "$bad_rc" -eq 0 ]]; then
    echo "ERROR: non-file registry install must fail closed"
    exit 1
fi
if [[ -d "${bad_project}/vj_packages/missing-pkg" ]]; then
    echo "ERROR: fail-closed path must not create placeholder package"
    exit 1
fi

echo "VJ Stage Five package clean-environment smoke passed"
