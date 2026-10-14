#!/bin/bash
# check-namespaces.sh — enforce VJ C++ namespace conventions (Week 18 Day 87)
#
# Usage:
#   ./scripts/lib/maintenance/check-namespaces.sh
#   ./scripts/lib/maintenance/check-namespaces.sh --quiet
#
# Fails on:
#   - `using namespace` in project C++ sources (src/, include/vj/, tests/)
#   - `namespace std {` user extensions in project headers

set -euo pipefail

VJ_ROOT="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$VJ_ROOT"

QUIET=false
[[ "${1:-}" == "--quiet" ]] && QUIET=true

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

SCAN_DIRS=(src include/vj tests)
EXCLUDE_GLOB='(vendor|third_party)'

violations=0

log_fail() {
    echo -e "${RED}[FAIL]${NC} $*"
    violations=$((violations + 1))
}

log_ok() {
    [[ "$QUIET" == true ]] || echo -e "${GREEN}[OK]${NC} $*"
}

# using namespace in project code (not vendor)
while IFS= read -r hit; do
    [[ -z "$hit" ]] && continue
    log_fail "Global using-namespace: $hit"
done < <(
    rg -n '^\s*using namespace ' "${SCAN_DIRS[@]}" \
        -g '*.cpp' -g '*.hpp' \
        --glob '!**/vendor/**' --glob '!**/third_party/**' 2>/dev/null || true
)

# extending namespace std (undefined behavior)
while IFS= read -r hit; do
    [[ -z "$hit" ]] && continue
    log_fail "namespace std extension: $hit"
done < <(
    rg -n 'namespace std\s*\{' include/vj tests \
        -g '*.hpp' -g '*.cpp' 2>/dev/null || true
)

if [[ $violations -gt 0 ]]; then
    echo ""
    echo -e "${RED}Namespace check failed${NC}: $violations violation(s)"
    echo "Convention: implementations in vj::<module>; no global using-namespace."
    exit 1
fi

log_ok "No using-namespace pollution or namespace std extensions in project C++"
exit 0
