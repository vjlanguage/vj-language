#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
cd "$repo_root"

test_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-cpp-create-directory-contract.XXXXXX")"
cleanup() { rm -rf "$test_root"; }
trap cleanup EXIT

compiler="${CXX:-c++}"
"$compiler" -std=c++20 -Wall -Wextra -Wpedantic -isystem third_party/vendor/doctest -Isrc \
    tests/doctest/doctest_main.cpp tests/doctest/runtime/test_fs_create_directory.cpp -o "$test_root/test_fs_create_directory" \
    >"$test_root/compile.stdout.log" 2>"$test_root/compile.stderr.log"
"$test_root/test_fs_create_directory" >"$test_root/test.stdout.log" \
    2>"$test_root/test.stderr.log"

echo "C++ filesystem createDirectory contract passed in an isolated process"
