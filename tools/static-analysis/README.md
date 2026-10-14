# Static Analysis Tools

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Static analysis tools for finding bugs, code quality issues, and potential security vulnerabilities in vjlanguage source code.

## Quick Start

```bash
# Run all analysis tools
./tools/static-analysis/run_analysis.sh

# Run clang-tidy with auto-fix
./tools/static-analysis/run_analysis.sh -t clang-tidy -f

# Run cppcheck only
./tools/static-analysis/run_analysis.sh -t cppcheck
```

## Tools

### clang-tidy
Modern C/C++ linter with extensive checks for:
- Bug-prone patterns
- Performance issues
- Readability improvements
- Security vulnerabilities

Configuration: `.clang-tidy` in project root.

**Install:**
```bash
# macOS
brew install llvm

# Linux (Ubuntu/Debian)
sudo apt install clang-tidy
```

### cppcheck
Static analysis tool focusing on:
- Undefined behavior
- Memory leaks
- Buffer overflows
- Null pointer dereferences

**Install:**
```bash
# macOS
brew install cppcheck

# Linux (Ubuntu/Debian)
sudo apt install cppcheck
```

### scan-build (Clang Static Analyzer)
Deep analysis using symbolic execution:
- Complex bug detection
- Path-sensitive analysis
- Security checks

**Install:**
```bash
# macOS
brew install llvm

# Linux (Ubuntu/Debian)
sudo apt install clang-tools
```

## Usage

### Command Line Options
```bash
./run_analysis.sh [options] [files...]

Options:
    -t, --tool <tool>     Tool to use (all, clang-tidy, cppcheck, scan-build)
    -f, --fix             Apply automatic fixes (clang-tidy only)
    -q, --quiet           Only show errors and warnings
    -o, --output <dir>    Output directory for reports
    --summary             Show summary only
    -h, --help            Show help message
```

### Examples

```bash
# Full analysis with reports
./tools/static-analysis/run_analysis.sh -o ./reports

# Quick check on specific files
./tools/static-analysis/run_analysis.sh -t clang-tidy src/lexer/*.c

# Auto-fix code style issues
./tools/static-analysis/run_analysis.sh -t clang-tidy -f

# Quiet mode - only show issues
./tools/static-analysis/run_analysis.sh -q
```

## Configuration Files

### .clang-tidy
Located in project root. Configures:
- Enabled checks (bugprone, performance, readability, etc.)
- Naming conventions
- Warning thresholds

### cppcheck-suppressions.xml
Located in `tools/static-analysis/`. Configures:
- Suppressed warnings
- File-specific exceptions

## CI Integration

Add to your CI pipeline:

```yaml
# GitHub Actions example
static-analysis:
  runs-on: ubuntu-latest
  steps:
    - uses: actions/checkout@v3
    
    - name: Install tools
      run: |
        sudo apt-get update
        sudo apt-get install -y clang-tidy cppcheck
    
    - name: Run static analysis
      run: ./tools/static-analysis/run_analysis.sh -q
```

## Reports

Reports are saved to `analysis-reports/` by default:
- `clang-tidy-report.txt` - Full clang-tidy output
- `cppcheck-report.xml` - cppcheck XML report
- `cppcheck-report.txt` - cppcheck text output
- `scan-build/` - HTML reports from scan-build
- `summary.txt` - Combined summary

## Inline Suppressions

### clang-tidy
```c
// NOLINT(check-name)
int x = 10;

// NOLINTNEXTLINE(check-name)
int y = 20;
```

### cppcheck
```c
// cppcheck-suppress warningId
int x = 10;
```

## Common Issues and Fixes

### "Missing include" warnings
System headers may trigger this. Add to suppressions or use:
```c
// cppcheck-suppress missingInclude
#include <system_header.h>
```

### Unused function warnings
Public API functions may appear unused. Suppress with:
```c
// cppcheck-suppress unusedFunction
void public_api_function(void) { }
```

### Naming convention violations
Fix by following project naming conventions:
- Variables: `lower_case`
- Functions: `lower_case`
- Macros: `UPPER_CASE`
- Types: `CamelCase`
