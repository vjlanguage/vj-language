#!/usr/bin/env bash
# Enforce the repository's third-party dependency boundary.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

failures=0
# Untracked vendor directories never appear in the index check below. Inspect
# them separately so a copied dependency cannot silently pass this policy.
# Standalone provenance files are metadata, not dependency directories.
while IFS= read -r -d '' path; do
    case "$path" in
        src/vendor/*/*|third_party/vendor/*/*)
            echo "ERROR: untracked third-party directory contains source outside a registered Git submodule: $path" >&2
            failures=1
            break
            ;;
    esac
done < <(git ls-files --others --exclude-standard -z -- src/vendor/ third_party/vendor/)

while IFS= read -r -d '' entry; do
    mode=${entry%% *}
    path=${entry#*$'\t'}
    case "$path" in
        src/vendor/*|third_party/vendor/*)
            if [[ "$mode" != 160000 ]]; then
                echo "ERROR: third-party path is not a Git submodule: $path" >&2
                failures=1
            fi
            ;;
    esac
done < <(git ls-files --stage -z)

while IFS= read -r url; do
    if [[ "$url" != https://github.com/* ]]; then
        echo "ERROR: third-party submodule is not hosted on GitHub: $url" >&2
        failures=1
    fi
done < <(git config --file .gitmodules --get-regexp '^submodule\..*\.url$' | awk '{print $2}')

if git ls-files --error-unmatch src/vendor/release-targets >/dev/null 2>&1; then
    echo "ERROR: generated release artifacts must not be tracked under src/vendor/release-targets" >&2
    failures=1
fi

if (( failures != 0 )); then
    exit 1
fi

echo "third-party submodule policy: PASS"
