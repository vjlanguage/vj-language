#!/bin/bash
#
# vjlanguage Static Analysis Script
#
# This script runs various static analysis tools on the codebase:
# - clang-tidy: Modern C/C++ linter with extensive checks
# - cppcheck: Static analysis for C/C++
# - scan-build: Clang static analyzer
#
# Usage:
#   ./run_analysis.sh [options] [files...]
#
# Options:
#   -t, --tool <tool>     Tool to use (all, clang-tidy, cppcheck, scan-build)
#   -f, --fix             Apply automatic fixes (clang-tidy only)
#   -q, --quiet           Only show errors and warnings
#   -o, --output <dir>    Output directory for reports
#   -h, --help            Show this help message
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

# Default values
TOOL="all"
FIX_MODE=false
QUIET_MODE=false
OUTPUT_DIR="${PROJECT_ROOT}/analysis-reports"
FILES=""

# Helper functions
info() {
    if [ "$QUIET_MODE" = false ]; then
        echo -e "${BLUE}[INFO]${NC} $1"
    fi
}

success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

error() {
    echo -e "${RED}[ERROR]${NC} $1" >&2
}

header() {
    if [ "$QUIET_MODE" = false ]; then
        echo ""
        echo -e "${CYAN}════════════════════════════════════════════════════════════════${NC}"
        echo -e "${CYAN}  $1${NC}"
        echo -e "${CYAN}════════════════════════════════════════════════════════════════${NC}"
    fi
}

usage() {
    cat << EOF
vjlanguage Static Analysis Script

Usage:
    $(basename "$0") [options] [files...]

Options:
    -t, --tool <tool>     Tool to use:
                          all         - Run all available tools (default)
                          clang-tidy  - Modern C/C++ linter
                          cppcheck    - Static analysis tool
                          scan-build  - Clang static analyzer
    -f, --fix             Apply automatic fixes (clang-tidy only)
    -q, --quiet           Only show errors and warnings
    -o, --output <dir>    Output directory for reports
    --summary             Show summary only (no individual warnings)
    -h, --help            Show this help message

Examples:
    # Run all tools on entire codebase
    $(basename "$0")

    # Run clang-tidy with auto-fix
    $(basename "$0") -t clang-tidy -f

    # Run cppcheck on specific files
    $(basename "$0") -t cppcheck src/lexer/*.c

    # Generate reports in custom directory
    $(basename "$0") -o ./my-reports

EOF
}

# Check if a command exists
command_exists() {
    command -v "$1" >/dev/null 2>&1
}

# Get all source files
get_source_files() {
    if [ -n "$FILES" ]; then
        echo "$FILES"
    else
        find "${PROJECT_ROOT}/src" -name "*.c" -type f 2>/dev/null
    fi
}

# Get all header files
get_header_files() {
    find "${PROJECT_ROOT}/include" -name "*.h" -type f 2>/dev/null
}

# Run clang-tidy
run_clang_tidy() {
    header "Running clang-tidy"
    
    if ! command_exists clang-tidy; then
        warn "clang-tidy not found. Install with:"
        warn "  macOS: brew install llvm"
        warn "  Linux: sudo apt install clang-tidy"
        return 1
    fi
    
    local version
    version=$(clang-tidy --version 2>&1 | head -1)
    info "Version: $version"
    
    local fix_flag=""
    if [ "$FIX_MODE" = true ]; then
        fix_flag="--fix"
        info "Fix mode enabled - will apply automatic fixes"
    fi
    
    local sources
    sources=$(get_source_files)
    
    if [ -z "$sources" ]; then
        warn "No source files found"
        return 0
    fi
    
    local report_file="${OUTPUT_DIR}/clang-tidy-report.txt"
    mkdir -p "${OUTPUT_DIR}"
    
    local error_count=0
    local warning_count=0
    local file_count=0
    
    info "Analyzing source files..."
    
    for src in $sources; do
        if [ -f "$src" ]; then
            ((file_count++)) || true
            local rel_path="${src#${PROJECT_ROOT}/}"
            
            if [ "$QUIET_MODE" = false ]; then
                printf "  Checking: %s ... " "$rel_path"
            fi
            
            local output
            output=$(clang-tidy \
                --config-file="${PROJECT_ROOT}/.clang-tidy" \
                -p "${PROJECT_ROOT}" \
                $fix_flag \
                "$src" \
                -- \
                -std=c11 \
                -I"${PROJECT_ROOT}/include" \
                -I"${PROJECT_ROOT}/tests" \
                2>&1) || true
            
            echo "$output" >> "$report_file"
            
            local file_errors
            file_errors=$(echo "$output" | grep -c "error:" || true)
            local file_warnings
            file_warnings=$(echo "$output" | grep -c "warning:" || true)
            
            ((error_count += file_errors)) || true
            ((warning_count += file_warnings)) || true
            
            if [ "$QUIET_MODE" = false ]; then
                if [ "$file_errors" -gt 0 ]; then
                    echo -e "${RED}${file_errors} errors${NC}"
                elif [ "$file_warnings" -gt 0 ]; then
                    echo -e "${YELLOW}${file_warnings} warnings${NC}"
                else
                    echo -e "${GREEN}OK${NC}"
                fi
            elif [ "$file_errors" -gt 0 ] || [ "$file_warnings" -gt 0 ]; then
                echo "$output" | grep -E "(error:|warning:)"
            fi
        fi
    done
    
    echo ""
    info "clang-tidy Summary:"
    info "  Files analyzed: $file_count"
    if [ "$error_count" -gt 0 ]; then
        error "  Errors: $error_count"
    else
        success "  Errors: 0"
    fi
    if [ "$warning_count" -gt 0 ]; then
        warn "  Warnings: $warning_count"
    else
        success "  Warnings: 0"
    fi
    info "  Full report: $report_file"
    
    return 0
}

# Run cppcheck
run_cppcheck() {
    header "Running cppcheck"
    
    if ! command_exists cppcheck; then
        warn "cppcheck not found. Install with:"
        warn "  macOS: brew install cppcheck"
        warn "  Linux: sudo apt install cppcheck"
        return 1
    fi
    
    local version
    version=$(cppcheck --version 2>&1)
    info "Version: $version"
    
    mkdir -p "${OUTPUT_DIR}"
    local report_file="${OUTPUT_DIR}/cppcheck-report.xml"
    local text_report="${OUTPUT_DIR}/cppcheck-report.txt"
    
    info "Analyzing source files..."
    
    local sources
    sources=$(get_source_files | tr '\n' ' ')
    
    # Run cppcheck with XML output
    cppcheck \
        --enable=all \
        --std=c11 \
        --language=c \
        --platform=native \
        --suppress=missingIncludeSystem \
        --suppress=unusedFunction \
        --suppress=unmatchedSuppression \
        --inline-suppr \
        --force \
        --xml \
        --xml-version=2 \
        -I"${PROJECT_ROOT}/include" \
        -I"${PROJECT_ROOT}/tests" \
        --output-file="$report_file" \
        $sources 2>&1 | tee "$text_report"
    
    # Count issues from XML
    local error_count=0
    local warning_count=0
    local style_count=0
    
    if [ -f "$report_file" ]; then
        error_count=$(grep -c 'severity="error"' "$report_file" || true)
        warning_count=$(grep -c 'severity="warning"' "$report_file" || true)
        style_count=$(grep -c 'severity="style"' "$report_file" || true)
    fi
    
    echo ""
    info "cppcheck Summary:"
    if [ "$error_count" -gt 0 ]; then
        error "  Errors: $error_count"
    else
        success "  Errors: 0"
    fi
    if [ "$warning_count" -gt 0 ]; then
        warn "  Warnings: $warning_count"
    else
        success "  Warnings: 0"
    fi
    info "  Style issues: $style_count"
    info "  XML report: $report_file"
    info "  Text report: $text_report"
    
    return 0
}

# Run Clang scan-build
run_scan_build() {
    header "Running scan-build (Clang Static Analyzer)"
    
    if ! command_exists scan-build; then
        warn "scan-build not found. Install with:"
        warn "  macOS: brew install llvm"
        warn "  Linux: sudo apt install clang-tools"
        return 1
    fi
    
    mkdir -p "${OUTPUT_DIR}/scan-build"
    
    info "Building project with static analysis..."
    
    cd "${PROJECT_ROOT}"
    
    # Create a simple Makefile for scan-build if needed
    local temp_makefile="${PROJECT_ROOT}/.scan-build-makefile"
    
    cat > "$temp_makefile" << 'MAKEFILE'
CC = cc
CFLAGS = -std=c11 -Wall -Wextra -I./include -I./tests
SOURCES = $(wildcard src/*.c src/**/*.c)
OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean

all: $(OBJECTS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS)
MAKEFILE
    
    # Run scan-build
    scan-build \
        --status-bugs \
        -o "${OUTPUT_DIR}/scan-build" \
        -enable-checker alpha.core.BoolAssignment \
        -enable-checker alpha.core.CastSize \
        -enable-checker alpha.core.CastToStruct \
        -enable-checker alpha.core.IdenticalExpr \
        -enable-checker alpha.core.PointerArithm \
        -enable-checker alpha.core.PointerSub \
        -enable-checker alpha.core.SizeofPtr \
        -enable-checker alpha.security.ArrayBoundV2 \
        -enable-checker alpha.security.MallocOverflow \
        -enable-checker alpha.security.ReturnPtrRange \
        -enable-checker alpha.security.taint.TaintPropagation \
        make -f "$temp_makefile" clean all 2>&1 || true
    
    rm -f "$temp_makefile"
    
    # Clean up object files
    find "${PROJECT_ROOT}/src" -name "*.o" -delete 2>/dev/null || true
    
    info "scan-build report available at: ${OUTPUT_DIR}/scan-build/"
    
    # Check for latest report
    local latest_report
    latest_report=$(find "${OUTPUT_DIR}/scan-build" -type d -name "20*" | sort -r | head -1)
    if [ -n "$latest_report" ]; then
        info "Open in browser: open '$latest_report/index.html'"
    fi
    
    return 0
}

# Generate summary report
generate_summary() {
    header "Analysis Summary"
    
    local summary_file="${OUTPUT_DIR}/summary.txt"
    
    {
        echo "vjlanguage Static Analysis Summary"
        echo "=================================="
        echo "Date: $(date)"
        echo ""
        
        if [ -f "${OUTPUT_DIR}/clang-tidy-report.txt" ]; then
            echo "clang-tidy:"
            local ct_errors
            ct_errors=$(grep -c "error:" "${OUTPUT_DIR}/clang-tidy-report.txt" || true)
            local ct_warnings
            ct_warnings=$(grep -c "warning:" "${OUTPUT_DIR}/clang-tidy-report.txt" || true)
            echo "  Errors: $ct_errors"
            echo "  Warnings: $ct_warnings"
            echo ""
        fi
        
        if [ -f "${OUTPUT_DIR}/cppcheck-report.xml" ]; then
            echo "cppcheck:"
            local cp_errors
            cp_errors=$(grep -c 'severity="error"' "${OUTPUT_DIR}/cppcheck-report.xml" || true)
            local cp_warnings
            cp_warnings=$(grep -c 'severity="warning"' "${OUTPUT_DIR}/cppcheck-report.xml" || true)
            echo "  Errors: $cp_errors"
            echo "  Warnings: $cp_warnings"
            echo ""
        fi
        
    } > "$summary_file"
    
    cat "$summary_file"
    
    success "Reports saved to: ${OUTPUT_DIR}/"
}

# Parse arguments
SUMMARY_ONLY=false

while [[ $# -gt 0 ]]; do
    case $1 in
        -t|--tool)
            TOOL="$2"
            shift 2
            ;;
        -f|--fix)
            FIX_MODE=true
            shift
            ;;
        -q|--quiet)
            QUIET_MODE=true
            shift
            ;;
        -o|--output)
            OUTPUT_DIR="$2"
            shift 2
            ;;
        --summary)
            SUMMARY_ONLY=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        -*)
            error "Unknown option: $1"
            usage
            exit 1
            ;;
        *)
            FILES="$FILES $1"
            shift
            ;;
    esac
done

# Main execution
cd "${PROJECT_ROOT}"

info "vjlanguage Static Analysis"
info "Project root: ${PROJECT_ROOT}"
info "Output directory: ${OUTPUT_DIR}"

mkdir -p "${OUTPUT_DIR}"

case "$TOOL" in
    all)
        run_clang_tidy || true
        run_cppcheck || true
        # run_scan_build || true  # Commented out - can be slow
        generate_summary
        ;;
    clang-tidy)
        run_clang_tidy
        ;;
    cppcheck)
        run_cppcheck
        ;;
    scan-build)
        run_scan_build
        ;;
    *)
        error "Unknown tool: $TOOL"
        usage
        exit 1
        ;;
esac

success "Static analysis complete!"
