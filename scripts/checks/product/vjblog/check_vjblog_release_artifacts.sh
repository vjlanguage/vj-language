#!/usr/bin/env bash
set -euo pipefail

failures=0

fail() {
    printf 'release-artifact violation: %s\n' "$1" >&2
    failures=$((failures + 1))
}

require_ignore_rule() {
    local rule="$1"
    if ! rg -F -x -- "$rule" .gitignore >/dev/null; then
        fail "missing .gitignore rule: ${rule}"
    fi
}

require_ignore_rule '/vjblog/data/'
require_ignore_rule '/vjblog/media/uploads/'
require_ignore_rule '/vjblog/media/derived/'
require_ignore_rule '/vjblog/.env'
require_ignore_rule '/vjblog/.env.*'

while IFS= read -r -d '' path; do
    case "$path" in
        vjblog/data/*|vjblog/media/uploads/*|vjblog/media/derived/*|vjblog/.env|vjblog/.env.*|*.db|*.sqlite|*.sqlite3)
            fail "runtime-private path is tracked: ${path}"
            ;;
    esac
done < <(git ls-files -z -- vjblog)

if (( failures > 0 )); then
    exit 1
fi

printf 'vjblog release-artifact boundary: passed\n'
