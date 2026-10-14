#!/bin/bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

PASSED=0
FAILED=0
TIMEOUT=0
TOTAL=0

echo "╔════════════════════════════════════════════╗"
echo "║  VJ Language Example Test Suite           ║"
echo "╚════════════════════════════════════════════╝"
echo ""

test_file() {
    local file="$1"
    local basename=$(basename "$file")
    TOTAL=$((TOTAL + 1))
    
    # Use Perl for timeout (works on macOS)
    output=$(perl -e 'alarm shift @ARGV; exec @ARGV' 3 $VJ_ARTIFACT_ROOT/bin/vj "$file" 2>&1)
    exit_code=$?
    
    if [ $exit_code -eq 142 ] || [ $exit_code -eq 124 ]; then
        echo -e "${YELLOW}⏱  TIMEOUT${NC} $basename"
        TIMEOUT=$((TIMEOUT + 1))
    elif [ $exit_code -eq 0 ] && echo "$output" | grep -q "successfully"; then
        echo -e "${GREEN}✓ PASS${NC} $basename"
        PASSED=$((PASSED + 1))
    else
        echo -e "${RED}✗ FAIL${NC} $basename"
        echo "$output" | head -3 | sed 's/^/    /'
        FAILED=$((FAILED + 1))
    fi
}

echo -e "${BLUE}═══ Testing Basic Examples ═══${NC}"
echo ""
for file in examples/basic/*.vj; do
    [ -f "$file" ] && test_file "$file"
done
echo ""

if [ -d "examples/advanced" ]; then
    echo -e "${BLUE}═══ Testing Advanced Examples ═══${NC}"
    echo ""
    for file in examples/advanced/*.vj; do
        [ -f "$file" ] && test_file "$file"
    done
    echo ""
fi

if [ -d "examples/modules" ]; then
    echo -e "${BLUE}═══ Testing Module Examples ═══${NC}"
    echo ""
    for file in examples/modules/*.vj; do
        [ -f "$file" ] && test_file "$file"
    done
    echo ""
fi

# Summary
SUCCESS_RATE=0
if [ $TOTAL -gt 0 ]; then
    SUCCESS_RATE=$((PASSED * 100 / TOTAL))
fi

echo "╔════════════════════════════════════════════╗"
echo "║             Test Summary                   ║"
echo "╚════════════════════════════════════════════╝"
echo ""
echo -e "Total Tests:    $TOTAL"
echo -e "${GREEN}Passed:${NC}         $PASSED"
echo -e "${RED}Failed:${NC}         $FAILED"
echo -e "${YELLOW}Timeout:${NC}        $TIMEOUT"
echo -e "Success Rate:   ${SUCCESS_RATE}%"
echo ""

if [ $FAILED -gt 0 ] || [ $TIMEOUT -gt 0 ]; then
    exit 1
fi
