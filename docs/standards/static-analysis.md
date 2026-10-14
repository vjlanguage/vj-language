# Static Analysis Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the static analysis tools and configuration used in the VJ Language project.

## Table of Contents

- [Overview](#overview)
- [Tools](#tools)
- [Configuration](#configuration)
- [Running Analysis](#running-analysis)
- [CI Integration](#ci-integration)
- [Interpreting Results](#interpreting-results)
- [Suppressing Warnings](#suppressing-warnings)
- [Custom Checks](#custom-checks)

---

## Overview

Static analysis helps catch bugs, security vulnerabilities, and code quality issues before runtime. The VJ Language project uses multiple analysis tools for comprehensive coverage.

### Analysis Pipeline

```
Source Code
    ↓
┌─────────────────┐
│  Compile Check  │  (Zig/C compiler warnings)
└─────────────────┘
    ↓
┌─────────────────┐
│   clang-tidy    │  (Linting & style)
└─────────────────┘
    ↓
┌─────────────────┐
│    cppcheck     │  (Security & bugs)
└─────────────────┘
    ↓
┌─────────────────┐
│ AddressSanitizer│  (Runtime checks, optional)
└─────────────────┘
    ↓
Clean Code ✓
```

---

## Tools

### 1. Compiler Warnings

The Zig build system enables comprehensive C compiler warnings:

```c
// Compiler flags used
-Wall -Wextra -Wpedantic -Werror
-Wformat=2
-Wformat-security
-Wnull-dereference
-Wstack-protector
-Wstrict-aliasing=2
```

All warnings are treated as errors (`-Werror`).

### 2. clang-tidy

[clang-tidy](https://clang.llvm.org/extra/clang-tidy/) is our primary linting tool.

**Checks Enabled:**
- `bugprone-*`: Common bug patterns
- `cert-*`: CERT C Coding Standard
- `clang-analyzer-*`: Clang static analyzer checks
- `concurrency-*`: Thread safety issues
- `misc-*`: Miscellaneous checks
- `performance-*`: Performance anti-patterns
- `portability-*`: Portability issues
- `readability-*`: Code readability

**Checks Disabled:**
- `bugprone-easily-swappable-parameters`: Too noisy for low-level ABI adapters
- `readability-identifier-length`: Short names are fine in context
- `readability-magic-numbers`: We use pragma/comment exceptions
- `misc-no-recursion`: Recursive parsers are acceptable

### 3. cppcheck

[cppcheck](http://cppcheck.net/) provides additional bug detection:

**Features:**
- Null pointer dereference detection
- Buffer overflow checking
- Memory leak detection
- Uninitialized variable checks
- Dead code detection

### 4. AddressSanitizer (ASan)

Runtime analysis tool for memory errors:

```bash
# Build with ASan
zig build -Doptimize=Debug -Dsanitize=true

# Run tests with sanitizer
$VJ_ARTIFACT_ROOT/bin/test_all
```

**Detects:**
- Buffer overflows
- Use-after-free
- Memory leaks
- Stack buffer overflow
- Global buffer overflow

### 5. Undefined Behavior Sanitizer (UBSan)

Catches undefined behavior at runtime:

**Detects:**
- Integer overflow
- Null pointer dereference
- Type confusion
- Invalid shifts
- Unaligned access

---

## Configuration

### .clang-tidy

Configuration is in `.clang-tidy` at the project root:

```yaml
# Key settings
Checks: >
  -*,
  bugprone-*,
  cert-*,
  clang-analyzer-*,
  performance-*,
  readability-*,

HeaderFilterRegex: 'include/vj/.*\.hpp$'
WarningsAsErrors: ''

CheckOptions:
  # Naming conventions
  - key: readability-identifier-naming.FunctionCase
    value: lower_case
  - key: readability-identifier-naming.StructCase
    value: CamelCase
  - key: readability-identifier-naming.MacroDefinitionCase
    value: UPPER_CASE
```

### cppcheck Configuration

Create `cppcheck.cfg` for project-specific settings:

```xml
<?xml version="1.0"?>
<project>
    <root name="."/>
    <includedir name="include"/>
    <define name="VJ_DEBUG"/>
    <undefine name="NDEBUG"/>
    
    <exclude>
        <path name="build/"/>
        <path name="zig-out/"/>
        <path name="zig-cache/"/>
    </exclude>
    
    <paths>
        <dir name="src"/>
    </paths>
    
    <suppressions>
        <suppression>unusedFunction</suppression>
    </suppressions>
</project>
```

### Compiler Configuration

In `build.zig`, warnings are configured:

```zig
const cflags = &[_][]const u8{
    "-std=c++20",
    "-Wall",
    "-Wextra",
    "-Wpedantic",
    "-Werror",
    "-D_XOPEN_SOURCE=500",
    "-D_POSIX_C_SOURCE=200809L",
};
```

---

## Running Analysis

### Quick Analysis

```bash
# Build (includes compiler warnings)
zig build

# Run clang-tidy on all source files
make lint

# Or manually
clang-tidy src/**/*.cpp -- -Iinclude -std=c++20
```

### Comprehensive Analysis

```bash
# Full analysis suite
make analyze

# This runs:
# 1. zig build (compiler warnings)
# 2. clang-tidy (linting)
# 3. cppcheck (additional checks)
```

### Individual Tools

#### clang-tidy

```bash
# Analyze single file
clang-tidy src/parser/parser.cpp -- -Iinclude -std=c++20

# Analyze with fixes (careful!)
clang-tidy --fix src/parser/parser.cpp -- -Iinclude -std=c++20

# Generate fix suggestions
clang-tidy --export-fixes=fixes.yaml src/**/*.cpp -- -Iinclude -std=c++20

# Apply fixes from file
clang-apply-replacements .
```

#### cppcheck

```bash
# Basic analysis
cppcheck --enable=all --inconclusive src/

# With project file
cppcheck --project=cppcheck.cfg

# Generate XML report
cppcheck --xml --xml-version=2 src/ 2> report.xml

# Generate HTML report
cppcheck-htmlreport --source-dir=. --file=report.xml --report-dir=cppcheck-report
```

#### AddressSanitizer

```bash
# Build with sanitizers
export CFLAGS="-fsanitize=address -g"
zig build -Doptimize=Debug

# Run tests
$VJ_ARTIFACT_ROOT/bin/test_all

# Set sanitizer options
export ASAN_OPTIONS="detect_leaks=1:strict_string_checks=1"
$VJ_ARTIFACT_ROOT/bin/test_all
```

### Makefile Targets

```makefile
# Available targets
make lint          # Run clang-tidy
make analyze       # Run all analysis tools
make check         # Build + test + lint
make sanitize      # Build with sanitizers
make coverage      # Generate coverage report
```

---

## CI Integration

Static analysis runs automatically on every PR.

### GitHub Actions

```yaml
# .github/workflows/ci.yml
jobs:
  lint:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      
      - name: Install tools
        run: |
          sudo apt-get update
          sudo apt-get install -y clang-tidy cppcheck
      
      - name: Run clang-tidy
        run: |
          clang-tidy src/**/*.cpp -- -Iinclude -std=c++20
      
      - name: Run cppcheck
        run: |
          cppcheck --enable=all --error-exitcode=1 src/
```

### PR Requirements

All PRs must:
- Pass all compiler warnings
- Pass clang-tidy with no errors
- Pass cppcheck with no errors
- Have no new warnings (blocking)

---

## Interpreting Results

### Warning Severity

| Level | Action | Example |
|-------|--------|---------|
| Error | Must fix | Null pointer dereference |
| Warning | Should fix | Unused variable |
| Note | Consider | Style suggestion |
| Remark | Informational | Performance hint |

### Common Issues

#### Memory Issues

```c
// Detected: memory leak
char* str = malloc(100);
return;  // str not freed

// Fix:
char* str = malloc(100);
// ... use str ...
free(str);
return;
```

#### Null Pointer

```c
// Detected: potential null dereference
char* str = get_string();
printf("%s", str);  // str might be NULL

// Fix:
char* str = get_string();
if (str) {
    printf("%s", str);
}
```

#### Buffer Overflow

```c
// Detected: buffer overflow
char buf[10];
strcpy(buf, long_string);  // might overflow

// Fix:
char buf[10];
strncpy(buf, long_string, sizeof(buf) - 1);
buf[sizeof(buf) - 1] = '\0';
```

#### Uninitialized Variable

```c
// Detected: uninitialized variable
int x;
if (condition) x = 1;
return x;  // x might be uninitialized

// Fix:
int x = 0;  // initialize
if (condition) x = 1;
return x;
```

---

## Suppressing Warnings

### When to Suppress

Suppress warnings only when:
1. The warning is a false positive
2. The code is intentional and documented
3. Fixing would harm readability significantly

### Suppression Methods

#### clang-tidy NOLINT

```c
// Suppress specific check
int x;  // NOLINT(readability-identifier-naming)

// Suppress all checks on line
int x;  // NOLINT

// Suppress for next line
// NOLINTNEXTLINE(bugprone-*)
risky_operation();

// Suppress block
// NOLINTBEGIN(performance-*)
// ... code ...
// NOLINTEND(performance-*)
```

#### cppcheck Suppress

```c
// Inline suppression
// cppcheck-suppress nullPointer
ptr->field = value;

// In configuration
<suppressions>
    <suppression>nullPointer:src/legacy.cpp:42</suppression>
</suppressions>
```

#### Pragma

```c
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"
int unused_but_intentional;
#pragma clang diagnostic pop
```

### Documentation

Always document suppressions:

```c
// NOLINTNEXTLINE(bugprone-sizeof-expression)
// Intentional: sizeof used on pointer for portability check
size_t ptr_size = sizeof(void*);
```

---

## Custom Checks

### Adding Project-Specific Checks

#### Check Script

```bash
#!/bin/bash
# tools/custom_check.sh

# Check for banned functions
if grep -rn "gets\|sprintf\|strcpy" src/; then
    echo "ERROR: Banned function found"
    exit 1
fi

# Check for TODO in production code
if grep -rn "TODO" src/ | grep -v "test"; then
    echo "WARNING: TODO found in production code"
fi

echo "Custom checks passed"
```

#### Integration

```makefile
check: lint custom-checks

custom-checks:
    @./tools/custom_check.sh
```

### Banned Functions

The following functions are banned (use alternatives):

| Banned | Alternative | Reason |
|--------|-------------|--------|
| `gets` | `fgets` | Buffer overflow |
| `sprintf` | `snprintf` | Buffer overflow |
| `strcpy` | `strncpy` | Buffer overflow |
| `strcat` | `strncat` | Buffer overflow |
| `scanf` | Custom parser | Format string attacks |
| `system` | `exec*` | Command injection |

---

## Troubleshooting

### clang-tidy Not Finding Headers

```bash
# Generate compilation database
zig build --verbose 2>&1 | grep -o -- '-I[^ ]*' > includes.txt

# Or use bear to generate compile_commands.json
bear -- zig build
```

### Too Many Warnings

```bash
# Focus on specific check category
clang-tidy --checks='-*,bugprone-*' src/**/*.c

# Fix one category at a time
clang-tidy --checks='-*,readability-braces-around-statements' --fix src/**/*.c
```

### False Positives

1. Verify it's actually a false positive
2. Check if code can be restructured to avoid
3. If necessary, use NOLINT with documentation
4. Report to tool maintainers if bug

---

## Best Practices

1. **Run analysis locally** before pushing
2. **Fix warnings immediately** - don't accumulate technical debt
3. **Understand warnings** before suppressing
4. **Keep tools updated** for latest checks
5. **Review suppression** comments in code review
6. **Track metrics** on warning counts over time

---

## Resources

- [clang-tidy Checks](https://clang.llvm.org/extra/clang-tidy/checks/list.html)
- [cppcheck Manual](http://cppcheck.net/manual.pdf)
- [CERT C Coding Standard](https://wiki.sei.cmu.edu/confluence/display/c)
- [AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html)
- [UndefinedBehaviorSanitizer](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html)

---

*Last updated: January 2026*
