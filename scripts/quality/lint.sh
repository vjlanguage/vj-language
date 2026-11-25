#!/bin/bash
# lint.sh - Run code quality checks on VJ Language source files

set -e

VJ_ROOT="$(cd "$(dirname "$0")/../../" && pwd)"
INCLUDE_PATH="$VJ_ROOT/include"
VENDOR_PATH="$VJ_ROOT/src/vendor"
VJ_BUILD_SCRIPT="$VJ_ROOT/scripts/maintenance/vj_build.sh"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo "=== VJ Language Code Linter ==="
echo ""

# Check for clang-tidy
CLANG_TIDY=""
if command -v clang-tidy &> /dev/null; then
    CLANG_TIDY="clang-tidy"
elif [ -x "/opt/homebrew/opt/llvm@18/bin/clang-tidy" ]; then
    CLANG_TIDY="/opt/homebrew/opt/llvm@18/bin/clang-tidy"
elif [ -x "/opt/homebrew/opt/llvm/bin/clang-tidy" ]; then
    CLANG_TIDY="/opt/homebrew/opt/llvm/bin/clang-tidy"
elif [ -x "/usr/local/opt/llvm/bin/clang-tidy" ]; then
    CLANG_TIDY="/usr/local/opt/llvm/bin/clang-tidy"
fi

# Check for cppcheck
CPPCHECK=""
if command -v cppcheck &> /dev/null; then
    CPPCHECK="cppcheck"
fi

# Function to run syntax check with Zig's C compiler
run_zig_check() {
    echo -e "${YELLOW}Running Zig build check...${NC}"
    if "$VJ_BUILD_SCRIPT" 2>&1; then
        echo -e "${GREEN}✓ Zig build passed${NC}"
        return 0
    else
        echo -e "${RED}✗ Zig build failed${NC}"
        return 1
    fi
}

# Function to run clang-tidy on C sources
run_clang_tidy() {
    if [ -z "$CLANG_TIDY" ]; then
        echo -e "${YELLOW}⚠ clang-tidy not found, skipping...${NC}"
        echo "  Install with: brew install llvm"
        return 0
    fi

    echo -e "${YELLOW}Running clang-tidy (C sources)...${NC}"

    local files=()
    while IFS= read -r -d '' file; do
        # Skip vendor files
        if [[ "$file" != *"/vendor/"* ]]; then
            files+=("$file")
        fi
    done < <(find "$VJ_ROOT/src" -name "*.c" -print0)

    local errors=0
    for file in "${files[@]}"; do
        echo "  Checking: ${file#$VJ_ROOT/}"
        if ! $CLANG_TIDY "$file" \
            --checks='-*,clang-analyzer-*,bugprone-*,performance-*' \
            --quiet \
            -- -I"$INCLUDE_PATH" -I"$VENDOR_PATH" -std=c11 -D_DARWIN_C_SOURCE 2>/dev/null; then
            ((errors++)) || true
        fi
    done

    if [ $errors -eq 0 ]; then
        echo -e "${GREEN}✓ clang-tidy (C) passed${NC}"
    else
        echo -e "${RED}✗ clang-tidy found issues in $errors C files${NC}"
    fi
}

# Function to run clang-tidy on C++ sources (*.cpp / *.hpp, excluding vendor)
run_clang_tidy_cpp() {
    if [ -z "$CLANG_TIDY" ]; then
        echo -e "${YELLOW}⚠ clang-tidy not found, skipping C++ lint...${NC}"
        return 0
    fi

    echo -e "${YELLOW}Running clang-tidy (C++ migration files)...${NC}"

    # Scope to migration-added C++ files only:
    #   1. C++ interop implementation files in src/ (*_interop.cpp)
    #   2. New module placeholder .hpp stubs in include/vj/<module>/ subdirectories
    # Pre-existing .cpp files (main.cpp, vm_stdlib_*.cpp etc.) are out of scope.
    local files=()
    while IFS= read -r -d '' file; do
        if [[ "$file" != *"/vendor/"* ]]; then
            files+=("$file")
        fi
    done < <(find "$VJ_ROOT/src" -name "*_interop.cpp" -print0;
             find "$VJ_ROOT/include/vj" -mindepth 2 -maxdepth 2 -name "*.hpp" -print0)

    if [ ${#files[@]} -eq 0 ]; then
        echo -e "${GREEN}✓ No C++ migration files to lint yet${NC}"
        return 0
    fi

    local errors=0
    for file in "${files[@]}"; do
        echo "  Checking: ${file#$VJ_ROOT/}"
        if ! $CLANG_TIDY "$file" \
            --checks='-*,clang-analyzer-*,bugprone-*,performance-*,modernize-*' \
            --quiet \
            -- -I"$INCLUDE_PATH" -I"$VENDOR_PATH" -std=c++20 -D_DARWIN_C_SOURCE 2>/dev/null; then
            ((errors++)) || true
        fi
    done

    if [ $errors -eq 0 ]; then
        echo -e "${GREEN}✓ clang-tidy (C++ migration files) passed${NC}"
    else
        echo -e "${RED}✗ clang-tidy found issues in $errors C++ migration files${NC}"
    fi
}

# Function to run cppcheck
run_cppcheck() {
    if [ -z "$CPPCHECK" ]; then
        echo -e "${YELLOW}⚠ cppcheck not found, skipping...${NC}"
        echo "  Install with: brew install cppcheck"
        return 0
    fi

    echo -e "${YELLOW}Running cppcheck...${NC}"

    if $CPPCHECK --enable=warning,performance,portability \
        --suppress=missingIncludeSystem \
        --suppress=unusedFunction \
        -I"$INCLUDE_PATH" \
        -I"$VENDOR_PATH" \
        --std=c11 \
        --quiet \
        "$VJ_ROOT/src" 2>&1; then
        echo -e "${GREEN}✓ cppcheck passed${NC}"
    else
        echo -e "${RED}✗ cppcheck found issues${NC}"
    fi
}

# Function to check for common issues
run_quick_check() {
    echo -e "${YELLOW}Running quick pattern checks...${NC}"

    local issues=0
    local -a project_roots=("$VJ_ROOT/src" "$VJ_ROOT/include" "$VJ_ROOT/stdlib" "$VJ_ROOT/tests")
    local -a exclude_globs=(
        "--glob=!src/vendor/**"
        "--glob=!docs/generated/**"
        "--glob=!tests/vendor/**"
    )

    # Check for TODO comments (exclude vendor files and linter rule definitions)
    local todo_count=$(grep -r "TODO:" "$VJ_ROOT/src" --include="*.c" --include="*.h" 2>/dev/null | grep -v "/vendor/" | grep -v "TODO/FIXME comment" | grep -v '\[VJ_DOC_TAG_TODO\]' | wc -l | tr -d ' ')
    if [ "$todo_count" -gt 0 ]; then
        echo "  ⚠ Found $todo_count TODO comments"
    fi

    # Check for FIXME comments (exclude vendor files and linter rule definitions)
    local fixme_count=$(grep -r "FIXME:" "$VJ_ROOT/src" --include="*.c" --include="*.h" 2>/dev/null | grep -v "/vendor/" | grep -v "TODO/FIXME comment" | wc -l | tr -d ' ')
    if [ "$fixme_count" -gt 0 ]; then
        echo "  ⚠ Found $fixme_count FIXME comments"
    fi

    # Guard the project-owned JSON substrate against fallback regressions.
    if rg -n "VJ_USE_YYJSON|vendor/cJSON|\\bcJSON\\b" "${project_roots[@]}" "${exclude_globs[@]}" > /tmp/vj_lint_forbidden_json_backend_hits.txt; then
        echo -e "${RED}✗ Forbidden JSON-backend fallback references found in project-owned code:${NC}"
        cat /tmp/vj_lint_forbidden_json_backend_hits.txt
        issues=1
    fi

    if [ $issues -eq 0 ]; then
        echo -e "${GREEN}✓ Quick check complete${NC}"
    else
        return 1
    fi
}

run_rust_test_isolation_check() {
    echo -e "${YELLOW}Checking Rust test process isolation...${NC}"
    python3 "$VJ_ROOT/scripts/quality/check_rust_test_isolation.py"
}

run_cpp_test_isolation_check() {
    echo -e "${YELLOW}Checking C++ doctest process isolation...${NC}"
    python3 "$VJ_ROOT/scripts/quality/check_cpp_doctest_isolation.py"
}

# Main
case "${1:-all}" in
    build|zig)
        run_zig_check
        ;;
    tidy|clang-tidy)
        run_clang_tidy
        ;;
    tidy-cpp|clang-tidy-cpp|lint-cpp)
        run_clang_tidy_cpp
        ;;
    cppcheck)
        run_cppcheck
        ;;
    quick)
        run_quick_check
        ;;
    test-isolation)
        run_rust_test_isolation_check
        run_cpp_test_isolation_check
        ;;
    all)
        run_zig_check
        echo ""
        run_quick_check
        echo ""
        run_rust_test_isolation_check
        echo ""
        run_cpp_test_isolation_check
        echo ""
        run_clang_tidy
        echo ""
        run_clang_tidy_cpp
        echo ""
        run_cppcheck
        ;;
    *)
        echo "Usage: $0 [build|tidy|tidy-cpp|cppcheck|quick|test-isolation|all]"
        exit 1
        ;;
esac

echo ""
echo "=== Lint complete ==="
