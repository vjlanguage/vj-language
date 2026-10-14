#!/usr/bin/env bash
# Regression tests for dependency registration without network access.
set -euo pipefail

checker="$(cd "$(dirname "$0")" && pwd)/check_third_party_submodules.sh"
fixture=$(mktemp -d)
trap 'rm -rf "$fixture"' EXIT
mkdir -p "$fixture/scripts/checks/general"
cp "$checker" "$fixture/scripts/checks/general/"
cd "$fixture"
git init -q
touch .gitmodules
git add .gitmodules

expect_result() {
    local expected=$1 actual=0
    bash scripts/checks/general/check_third_party_submodules.sh >result.log 2>error.log || actual=$?
    if [[ "$actual" != "$expected" ]]; then
        cat result.log error.log
        echo "Expected status $expected, got $actual" >&2
        exit 1
    fi
}

expect_result 0
mkdir -p 'third_party/vendor/copied library'
echo source >'third_party/vendor/copied library/source.cpp'
expect_result 1
grep -q 'untracked third-party directory' error.log
git add 'third_party/vendor/copied library'
expect_result 1
git rm -rfq 'third_party/vendor/copied library'

mkdir -p src/vendor/nested/copied
echo source >src/vendor/nested/copied/source.cpp
expect_result 1
rm -rf src/vendor/nested

# Provenance metadata and ignored generated output are not source dependencies.
echo '{}' >src/vendor/example-source-identity.json
echo 'src/vendor/generated/' >.gitignore
mkdir -p src/vendor/generated
echo generated >src/vendor/generated/output.h
expect_result 0

# A gitlink and matching GitHub registration pass without a populated checkout.
tree=$(git write-tree)
commit=$(GIT_AUTHOR_NAME=Test GIT_AUTHOR_EMAIL=test@example.com GIT_COMMITTER_NAME=Test GIT_COMMITTER_EMAIL=test@example.com git commit-tree "$tree" -m fixture)
git update-index --add --cacheinfo "160000,$commit,third_party/vendor/registered"
git config -f .gitmodules submodule.third_party/vendor/registered.path third_party/vendor/registered
git config -f .gitmodules submodule.third_party/vendor/registered.url https://github.com/example/registered.git
expect_result 0
git config -f .gitmodules submodule.third_party/vendor/registered.url https://example.com/registered.git
expect_result 1
echo 'third-party submodule regression tests: PASS'
