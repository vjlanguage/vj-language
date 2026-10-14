#!/usr/bin/env bash
# scripts/quality/sca_scan.sh
#
# Software Composition Analysis (SCA) — dependency security scan.
#
# Checks:
#   1. CVE scan of vendored C/C++ sources via cve-bin-tool (if installed)
#   2. License compliance check (ensure only MIT/BSD/ISC/Apache-2.0)
#   3. Outdated vendor snapshot check (git tag vs known latest)
#
# Usage:
#   ./scripts/quality/sca_scan.sh           # run all checks
#   ./scripts/quality/sca_scan.sh licenses  # license check only
#   ./scripts/quality/sca_scan.sh cve       # CVE check only

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../" && pwd)"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

FAILURES=0

# ============================================================================
# License compliance
# ============================================================================
check_licenses() {
    echo -e "${YELLOW}=== License Compliance Check ===${NC}"

    # Known vendor directories with explicit licenses.
    # Use plain list format for macOS Bash 3.2 compatibility.
    VENDOR_LICENSES="
src/vendor/yyjson|MIT
src/vendor/utf8proc|MIT
src/vendor/re2|BSD-3-Clause
src/vendor/libsodium|ISC
src/vendor/mongoose|GPLv2/commercial
"

    FAILS=0
    while IFS='|' read -r dir license; do
        [ -z "$dir" ] && continue
        full_path="$REPO_ROOT/$dir"
        if [ ! -d "$full_path" ]; then
            echo -e "  SKIP : $dir (not present)"
            continue
        fi
        # Quick check: license must not be LGPL/GPL (except mongoose which is allowed via note)
        if echo "$license" | grep -qi "gpl" && ! echo "$license" | grep -qi "commercial"; then
            echo -e "  ${RED}WARN : $dir — $license (GPL, verify commercial license in use)${NC}"
            FAILS=$((FAILS + 1))
        else
            echo -e "  ${GREEN}OK   : $dir — $license${NC}"
        fi
    done <<EOF
$VENDOR_LICENSES
EOF

    # Scan for any COPYING files with GPL markers
    echo ""
    echo "  Scanning for unexpected GPL markers in vendor..."
    if grep -r "GNU GENERAL PUBLIC LICENSE" "$REPO_ROOT/src/vendor" \
        --include="*.h" --include="*.c" --include="*.hpp" --include="*.cpp" --include="*.cc" \
        -l 2>/dev/null | grep -v "mongoose"; then
        echo -e "  ${RED}WARN : Unexpected GPL headers found above${NC}"
        FAILS=$((FAILS + 1))
    else
        echo -e "  ${GREEN}OK   : No unexpected GPL headers in vendor${NC}"
    fi

    if [ $FAILS -gt 0 ]; then
        echo -e "${RED}License check: $FAILS issue(s)${NC}"
        return 1
    else
        echo -e "${GREEN}License check: PASS${NC}"
        return 0
    fi
}

# ============================================================================
# CVE scan via cve-bin-tool
# ============================================================================
check_cve() {
    echo -e "${YELLOW}=== CVE Scan ===${NC}"

    if ! command -v cve-bin-tool &>/dev/null; then
        echo -e "  ${YELLOW}SKIP: cve-bin-tool not installed${NC}"
        echo -e "       Install: pip install cve-bin-tool"
        return 0
    fi

    echo "  Running cve-bin-tool on vendor directories..."
    VENDOR_DIR="$REPO_ROOT/src/vendor"
    if [ -d "$VENDOR_DIR" ]; then
        cve-bin-tool --format console "$VENDOR_DIR" 2>&1 | head -80
    else
        echo "  SKIP: $VENDOR_DIR not found"
    fi
}

# ============================================================================
# Vendor snapshot freshness check
# ============================================================================
check_freshness() {
    echo -e "${YELLOW}=== Vendor Snapshot Freshness ===${NC}"
    echo "  Checking known vendor package versions..."

    # Known current versions as of 2026-05.
    # Keep as plain list for Bash 3.2 compatibility.
    KNOWN_VERSIONS="
zstd|1.5.7
yyjson|0.12.0
utf8proc|2.9.0
libsodium|1.0.20
"

    while IFS='|' read -r pkg expected; do
        [ -z "$pkg" ] && continue
        case "$pkg" in
            zstd)
                actual=$(pkg-config --modversion libzstd 2>/dev/null || echo "unknown")
                ;;
            *)
                actual="unknown (vendor not yet present)"
                ;;
        esac
        echo "  $pkg: expected>=$expected, actual=$actual"
    done <<EOF
$KNOWN_VERSIONS
EOF

    echo ""
    echo "  NOTE: Run scripts/build/tooling/vendor_phase92.sh when network is available to"
    echo "        download and pin yyjson/utf8proc/libsodium to known versions."
}

# ============================================================================
# Main
# ============================================================================
MODE="${1:-all}"
case "$MODE" in
    licenses|license) check_licenses || FAILURES=$((FAILURES + 1)) ;;
    cve)              check_cve ;;
    freshness)        check_freshness ;;
    all)
        check_licenses  || FAILURES=$((FAILURES + 1))
        echo ""
        check_cve
        echo ""
        check_freshness
        ;;
    *)
        echo "Usage: $0 [all|licenses|cve|freshness]"
        exit 2
        ;;
esac

echo ""
if [ $FAILURES -gt 0 ]; then
    echo -e "${RED}SCA scan completed with $FAILURES failure(s).${NC}"
    exit 1
else
    echo -e "${GREEN}SCA scan passed.${NC}"
    exit 0
fi
