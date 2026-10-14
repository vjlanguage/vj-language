#!/bin/bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"

# VJ Language Example Test Script
# Tests all example files and reports results

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Counters
TOTAL=0
PASSED=0
FAILED=0
TIMEOUT=0

# Arrays to store results
declare -a FAILED_FILES
declare -a TIMEOUT_FILES

# Test timeout in seconds
TEST_TIMEOUT=3

echo "╔════════════════════════════════════════════╗"
echo "║  VJ Language Example Test Suite           ║"
echo "╚════════════════════════════════════════════╝"
echo ""

# Function to test a single file
test_file() {
    local file="$1"
    local basename=$(basename "$file")
    
    TOTAL=$((TOTAL + 1))
    
    # Create unique temp file
    local temp_output="/tmp/vj_test_output_$$_${TOTAL}.txt"
    
    # Run with timeout using background process
    $VJ_ARTIFACT_ROOT/bin/vj "$file" > "$temp_output" 2>&1 &
    local pid=$!
    
    # Wait for process with timeout (in seconds, checking every 0.5s)
    local elapsed=0
    
    while [ $elapsed -lt $TEST_TIMEOUT ]; do
        if ! ps -p $pid > /dev/null 2>&1; then
            # Process finished
            wait $pid 2>/dev/null
            local exit_code=$?
            
            # Check result
            if [ $exit_code -eq 0 ] && grep -q "successfully" "$temp_output" 2>/dev/null; then
                echo -e "${GREEN}✓ PASS${NC} $basename"
                PASSED=$((PASSED + 1))
                rm -f "$temp_output"
                return 0
            else
                echo -e "${RED}✗ FAIL${NC} $basename"
                if [ -f "$temp_output" ]; then
                    echo "  Error details:"
                    head -3 "$temp_output" | sed 's/^/    /'
                fi
                FAILED=$((FAILED + 1))
                FAILED_FILES+=("$file")
                rm -f "$temp_output"
                return 1
            fi
        fi
        sleep 0.5
        elapsed=$((elapsed + 1))
    done
    
    # Timeout reached
    kill -9 $pid 2>/dev/null
    wait $pid 2>/dev/null
    echo -e "${YELLOW}⏱  TIMEOUT${NC} $basename"
    TIMEOUT=$((TIMEOUT + 1))
    TIMEOUT_FILES+=("$file")
    rm -f "$temp_output"
    return 2
}

# Test basic examples
if [ -d "examples/basic" ]; then
    echo -e "${BLUE}═══ Testing Basic Examples ═══${NC}"
    echo ""
    
    for file in examples/basic/*.vj; do
        if [ -f "$file" ]; then
            test_file "$file"
        fi
    done
    echo ""
fi

# Test advanced examples
if [ -d "examples/advanced" ]; then
    echo -e "${BLUE}═══ Testing Advanced Examples ═══${NC}"
    echo ""
    
    for file in examples/advanced/*.vj; do
        if [ -f "$file" ]; then
            test_file "$file"
        fi
    done
    echo ""
fi

# Test module examples
if [ -d "examples/modules" ]; then
    echo -e "${BLUE}═══ Testing Module Examples ═══${NC}"
    echo ""
    
    for file in examples/modules/*.vj; do
        if [ -f "$file" ]; then
            test_file "$file"
        fi
    done
    echo ""
fi

# Test root examples
echo -e "${BLUE}═══ Testing Root Examples ═══${NC}"
echo ""

for file in examples/*.vj; do
    if [ -f "$file" ]; then
        test_file "$file"
    fi
done
echo ""

# Print summary
echo "╔════════════════════════════════════════════╗"
echo "║  Test Summary                              ║"
echo "╚════════════════════════════════════════════╝"
echo ""
echo "Total tests:    $TOTAL"
echo -e "${GREEN}Passed:${NC}        $PASSED"
echo -e "${RED}Failed:${NC}        $FAILED"
echo -e "${YELLOW}Timeout:${NC}       $TIMEOUT"
echo ""

# Show failed files
if [ $FAILED -gt 0 ]; then
    echo -e "${RED}Failed files:${NC}"
    for file in "${FAILED_FILES[@]}"; do
        echo "  - $file"
    done
    echo ""
fi

# Show timeout files
if [ $TIMEOUT -gt 0 ]; then
    echo -e "${YELLOW}Timeout files:${NC}"
    for file in "${TIMEOUT_FILES[@]}"; do
        echo "  - $file"
    done
    echo ""
fi

# Calculate success rate
if [ $TOTAL -gt 0 ]; then
    SUCCESS_RATE=$((PASSED * 100 / TOTAL))
    echo "Success rate:  ${SUCCESS_RATE}%"
    echo ""
    
    if [ $SUCCESS_RATE -eq 100 ]; then
        echo -e "${GREEN}🎉 All tests passed!${NC}"
    elif [ $SUCCESS_RATE -ge 80 ]; then
        echo -e "${YELLOW}⚠️  Most tests passed${NC}"
    else
        echo -e "${RED}❌ Many tests failed${NC}"
    fi
fi

echo ""

# Exit with appropriate code
if [ $FAILED -gt 0 ] || [ $TIMEOUT -gt 0 ]; then
    exit 1
else
    exit 0
fi
