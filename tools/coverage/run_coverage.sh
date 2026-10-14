#!/bin/bash
# Code Coverage Runner for vjlanguage
# Uses LLVM coverage tools (llvm-cov/llvm-profdata) or gcov/lcov
#
# Usage:
#   ./tools/coverage/run_coverage.sh           # Run all tests with coverage
#   ./tools/coverage/run_coverage.sh --html    # Generate HTML report
#   ./tools/coverage/run_coverage.sh --clean   # Clean coverage data
#   ./tools/coverage/run_coverage.sh --summary # Show summary only

set -e

# Configuration
PROJECT_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
COVERAGE_DIR="${PROJECT_ROOT}/coverage"
BUILD_DIR="${PROJECT_ROOT}/build/coverage"
SRC_DIR="${PROJECT_ROOT}/src"
INCLUDE_DIR="${PROJECT_ROOT}/include"
TESTS_DIR="${PROJECT_ROOT}/tests"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Print colored message
info() { echo -e "${BLUE}[INFO]${NC} $1"; }
success() { echo -e "${GREEN}[SUCCESS]${NC} $1"; }
warn() { echo -e "${YELLOW}[WARNING]${NC} $1"; }
error() { echo -e "${RED}[ERROR]${NC} $1"; exit 1; }

# Check for required tools
check_tools() {
    info "Checking for coverage tools..."
    
    # Check for clang (preferred for LLVM coverage)
    if command -v clang &> /dev/null; then
        CC="clang"
        COVERAGE_TYPE="llvm"
        info "Using clang with LLVM coverage"
    elif command -v gcc &> /dev/null; then
        CC="gcc"
        COVERAGE_TYPE="gcov"
        info "Using gcc with gcov coverage"
    else
        error "No suitable C compiler found (clang or gcc required)"
    fi
    
    # Check for lcov (for HTML reports)
    if command -v lcov &> /dev/null; then
        HAS_LCOV=true
        info "lcov found - HTML reports available"
    else
        HAS_LCOV=false
        warn "lcov not found - install with 'brew install lcov' for HTML reports"
    fi
    
    # Check for llvm-profdata and llvm-cov for LLVM coverage
    if [ "$COVERAGE_TYPE" = "llvm" ]; then
        if ! command -v llvm-profdata &> /dev/null; then
            # Try xcrun on macOS
            if command -v xcrun &> /dev/null; then
                LLVM_PROFDATA="xcrun llvm-profdata"
                LLVM_COV="xcrun llvm-cov"
            else
                warn "llvm-profdata not found, falling back to gcov style"
                COVERAGE_TYPE="gcov-style"
            fi
        else
            LLVM_PROFDATA="llvm-profdata"
            LLVM_COV="llvm-cov"
        fi
    fi
}

# Clean coverage data
clean_coverage() {
    info "Cleaning coverage data..."
    rm -rf "${COVERAGE_DIR}"
    rm -rf "${BUILD_DIR}"
    rm -f "${PROJECT_ROOT}"/*.gcda
    rm -f "${PROJECT_ROOT}"/*.gcno
    rm -f "${PROJECT_ROOT}"/*.profraw
    rm -f "${PROJECT_ROOT}"/*.profdata
    find "${PROJECT_ROOT}" -name "*.gcda" -delete 2>/dev/null || true
    find "${PROJECT_ROOT}" -name "*.gcno" -delete 2>/dev/null || true
    find "${PROJECT_ROOT}" -name "*.profraw" -delete 2>/dev/null || true
    success "Coverage data cleaned"
}

# Compile source files with coverage flags
compile_with_coverage() {
    info "Compiling source files with coverage instrumentation..."
    
    mkdir -p "${BUILD_DIR}"
    
    # Common flags
    COMMON_FLAGS="-std=c11 -Wall -Wextra -g -O0 -I${INCLUDE_DIR} -I${TESTS_DIR}"
    
    if [ "$COVERAGE_TYPE" = "llvm" ]; then
        COV_FLAGS="-fprofile-instr-generate -fcoverage-mapping"
    else
        COV_FLAGS="--coverage -fprofile-arcs -ftest-coverage"
    fi
    
    # Source files to compile
    SOURCE_FILES=(
        "src/lexer/lexer.c"
        "src/lexer/token.c"
        "src/lexer/keywords.c"
        "src/utils/vector.c"
        "src/utils/hashtable.c"
        "src/utils/buffer.c"
        "src/utils/arena.c"
        "src/utils/debug.c"
        "src/utils/profiler.c"
        "src/semantic/symbol_table.c"
        "src/runtime/gc.c"
    )
    
    # Compile each source file
    OBJECTS=""
    for src in "${SOURCE_FILES[@]}"; do
        obj="${BUILD_DIR}/$(basename "${src}" .c).o"
        info "  Compiling ${src}..."
        ${CC} ${COMMON_FLAGS} ${COV_FLAGS} -c "${PROJECT_ROOT}/${src}" -o "${obj}"
        OBJECTS="${OBJECTS} ${obj}"
    done
    
    success "Source files compiled with coverage"
}

# Compile and link test executables
compile_tests() {
    info "Compiling test executables..."
    
    # Ensure build directory exists
    mkdir -p "${BUILD_DIR}"
    
    COMMON_FLAGS="-std=c11 -Wall -Wextra -g -O0 -I${INCLUDE_DIR} -I${TESTS_DIR}"
    
    if [ "$COVERAGE_TYPE" = "llvm" ]; then
        COV_FLAGS="-fprofile-instr-generate -fcoverage-mapping"
    else
        COV_FLAGS="--coverage -fprofile-arcs -ftest-coverage"
    fi
    
    # Test configurations: test_file:required_sources
    declare -a TESTS=(
        "tests/lexer/test_lexer.c:src/lexer/lexer.c,src/lexer/token.c,src/lexer/keywords.c"
        "tests/lexer/test_lexer_comprehensive.c:src/lexer/lexer.c,src/lexer/token.c,src/lexer/keywords.c"
        "tests/utils/test_vector.c:src/utils/vector.c"
        "tests/utils/test_hashtable.c:src/utils/hashtable.c"
        "tests/utils/test_buffer.c:src/utils/buffer.c"
        "tests/utils/test_arena.c:src/utils/arena.c"
        "tests/utils/test_debug.c:src/utils/debug.c"
        "tests/utils/test_profiler.c:src/utils/profiler.c"
        "tests/semantic/test_symbol_table.c:src/semantic/symbol_table.c,src/utils/hashtable.c"
        "tests/runtime/test_gc.c:src/runtime/gc.c"
    )
    
    TEST_EXES=""
    for test_config in "${TESTS[@]}"; do
        test_file="${test_config%%:*}"
        sources="${test_config#*:}"
        
        if [ ! -f "${PROJECT_ROOT}/${test_file}" ]; then
            warn "Test file not found: ${test_file}, skipping..."
            continue
        fi
        
        test_name="$(basename "${test_file}" .c)"
        test_exe="${BUILD_DIR}/${test_name}"
        
        # Build source list
        source_list="${PROJECT_ROOT}/${test_file}"
        IFS=',' read -ra SOURCE_ARRAY <<< "$sources"
        for src in "${SOURCE_ARRAY[@]}"; do
            source_list="${source_list} ${PROJECT_ROOT}/${src}"
        done
        
        info "  Building ${test_name}..."
        ${CC} ${COMMON_FLAGS} ${COV_FLAGS} ${source_list} -o "${test_exe}"
        
        TEST_EXES="${TEST_EXES} ${test_exe}"
    done
    
    success "Test executables compiled"
}

# Run tests and collect coverage data
run_tests() {
    info "Running tests to collect coverage data..."
    
    if [ "$COVERAGE_TYPE" = "llvm" ]; then
        export LLVM_PROFILE_FILE="${BUILD_DIR}/coverage-%p.profraw"
    fi
    
    # Find and run all test executables (exclude .dSYM directories on macOS)
    for test_exe in "${BUILD_DIR}"/test_*; do
        # Skip .dSYM directories
        if [[ "$test_exe" == *.dSYM ]]; then
            continue
        fi
        if [ -x "$test_exe" ] && [ -f "$test_exe" ]; then
            test_name="$(basename "$test_exe")"
            info "  Running ${test_name}..."
            if "$test_exe"; then
                success "    ${test_name} passed"
            else
                warn "    ${test_name} failed (coverage still collected)"
            fi
        fi
    done
    
    success "All tests executed"
}

# Generate coverage report
generate_report() {
    info "Generating coverage report..."
    
    mkdir -p "${COVERAGE_DIR}"
    
    if [ "$COVERAGE_TYPE" = "llvm" ]; then
        generate_llvm_report
    else
        generate_gcov_report
    fi
}

# Generate LLVM-style coverage report
generate_llvm_report() {
    info "Generating LLVM coverage report..."
    
    # Merge profile data
    ${LLVM_PROFDATA} merge -sparse "${BUILD_DIR}"/*.profraw -o "${BUILD_DIR}/coverage.profdata"
    
    # Find all test executables for object list (exclude .dSYM directories)
    OBJECTS=""
    for test_exe in "${BUILD_DIR}"/test_*; do
        # Skip .dSYM directories
        if [[ "$test_exe" == *.dSYM ]]; then
            continue
        fi
        if [ -x "$test_exe" ] && [ -f "$test_exe" ]; then
            if [ -z "$OBJECTS" ]; then
                OBJECTS="$test_exe"
            else
                OBJECTS="$OBJECTS -object=$test_exe"
            fi
        fi
    done
    
    # Generate text report
    ${LLVM_COV} report ${OBJECTS} -instr-profile="${BUILD_DIR}/coverage.profdata" \
        -ignore-filename-regex='tests/.*' \
        > "${COVERAGE_DIR}/coverage.txt"
    
    # Generate detailed report
    ${LLVM_COV} show ${OBJECTS} -instr-profile="${BUILD_DIR}/coverage.profdata" \
        -format=text \
        -ignore-filename-regex='tests/.*' \
        > "${COVERAGE_DIR}/coverage-detailed.txt"
    
    # Generate HTML if requested
    if [ "$GENERATE_HTML" = true ]; then
        ${LLVM_COV} show ${OBJECTS} -instr-profile="${BUILD_DIR}/coverage.profdata" \
            -format=html \
            -output-dir="${COVERAGE_DIR}/html" \
            -ignore-filename-regex='tests/.*'
        success "HTML report generated at ${COVERAGE_DIR}/html/index.html"
    fi
    
    # Print summary
    echo ""
    echo "=== Coverage Summary ==="
    cat "${COVERAGE_DIR}/coverage.txt"
}

# Generate gcov-style coverage report
generate_gcov_report() {
    info "Generating gcov coverage report..."
    
    cd "${BUILD_DIR}"
    
    # Run gcov on all .gcda files
    for gcda in *.gcda; do
        if [ -f "$gcda" ]; then
            gcov "$gcda" > /dev/null 2>&1 || true
        fi
    done
    
    # If lcov is available, generate HTML report
    if [ "$HAS_LCOV" = true ] && [ "$GENERATE_HTML" = true ]; then
        info "Generating lcov HTML report..."
        
        # Capture coverage data
        lcov --capture --directory "${BUILD_DIR}" --output-file "${COVERAGE_DIR}/coverage.info" \
            --ignore-errors source,source 2>/dev/null || true
        
        # Remove test files from coverage
        lcov --remove "${COVERAGE_DIR}/coverage.info" '*/tests/*' \
            --output-file "${COVERAGE_DIR}/coverage-filtered.info" 2>/dev/null || true
        
        # Generate HTML report
        genhtml "${COVERAGE_DIR}/coverage-filtered.info" \
            --output-directory "${COVERAGE_DIR}/html" \
            --title "vjlanguage Code Coverage" 2>/dev/null || true
        
        success "HTML report generated at ${COVERAGE_DIR}/html/index.html"
    fi
    
    # Generate text summary
    echo ""
    echo "=== Coverage Summary ==="
    
    # Parse gcov files for summary
    total_lines=0
    covered_lines=0
    
    for gcov_file in *.gcov; do
        if [ -f "$gcov_file" ]; then
            # Skip test files
            if [[ "$gcov_file" == *"test_"* ]]; then
                continue
            fi
            
            file_total=$(grep -c "^" "$gcov_file" 2>/dev/null || echo 0)
            file_covered=$(grep -c "^[[:space:]]*[0-9]*:" "$gcov_file" 2>/dev/null || echo 0)
            file_uncovered=$(grep -c "^[[:space:]]*#####:" "$gcov_file" 2>/dev/null || echo 0)
            
            if [ "$file_total" -gt 0 ]; then
                file_executable=$((file_covered + file_uncovered))
                if [ "$file_executable" -gt 0 ]; then
                    pct=$((file_covered * 100 / file_executable))
                    printf "%-40s %3d%% (%d/%d lines)\n" "${gcov_file%.gcov}" "$pct" "$file_covered" "$file_executable"
                    total_lines=$((total_lines + file_executable))
                    covered_lines=$((covered_lines + file_covered))
                fi
            fi
        fi
    done
    
    if [ "$total_lines" -gt 0 ]; then
        total_pct=$((covered_lines * 100 / total_lines))
        echo ""
        echo "----------------------------------------"
        printf "%-40s %3d%% (%d/%d lines)\n" "TOTAL" "$total_pct" "$covered_lines" "$total_lines"
    fi
    
    # Copy gcov files to coverage dir
    cp *.gcov "${COVERAGE_DIR}/" 2>/dev/null || true
    
    cd "${PROJECT_ROOT}"
}

# Show summary only
show_summary() {
    if [ -f "${COVERAGE_DIR}/coverage.txt" ]; then
        cat "${COVERAGE_DIR}/coverage.txt"
    elif [ -d "${COVERAGE_DIR}" ]; then
        info "Coverage data found. Run with --html to generate report."
    else
        error "No coverage data found. Run coverage first."
    fi
}

# Main entry point
main() {
    GENERATE_HTML=false
    SUMMARY_ONLY=false
    CLEAN_ONLY=false
    
    # Parse arguments
    while [[ $# -gt 0 ]]; do
        case $1 in
            --html)
                GENERATE_HTML=true
                shift
                ;;
            --clean)
                CLEAN_ONLY=true
                shift
                ;;
            --summary)
                SUMMARY_ONLY=true
                shift
                ;;
            --help|-h)
                echo "Usage: $0 [options]"
                echo ""
                echo "Options:"
                echo "  --html     Generate HTML coverage report"
                echo "  --clean    Clean coverage data"
                echo "  --summary  Show coverage summary only"
                echo "  --help     Show this help message"
                exit 0
                ;;
            *)
                error "Unknown option: $1"
                ;;
        esac
    done
    
    cd "${PROJECT_ROOT}"
    
    if [ "$CLEAN_ONLY" = true ]; then
        clean_coverage
        exit 0
    fi
    
    if [ "$SUMMARY_ONLY" = true ]; then
        show_summary
        exit 0
    fi
    
    echo ""
    echo "========================================"
    echo "  vjlanguage Code Coverage Report"
    echo "========================================"
    echo ""
    
    check_tools
    clean_coverage
    compile_tests
    run_tests
    generate_report
    
    echo ""
    success "Coverage analysis complete!"
    echo ""
    echo "Reports saved to: ${COVERAGE_DIR}/"
    if [ "$GENERATE_HTML" = true ]; then
        echo "Open ${COVERAGE_DIR}/html/index.html in a browser to view the report"
    fi
}

main "$@"
