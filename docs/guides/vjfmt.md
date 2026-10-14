# vjfmt - VJ Code Formatter

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Scope: source/developer tool.** `vjfmt` is available from a VJ checkout
> for formatter development and evaluation. It is not currently eligible for
> the formal public portable bundle; this guide describes its source-build
> surface, not a download-and-run release promise. See
> [`../plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).

**Version**: 1.0.0  
**Status**: Beta (Known Limitations)  
**Date**: 2026-02-09

## Overview

`vjfmt` is a VJ formatter under public-tool promotion review. It formats the
current parser-accepted VJ source surface. The audit combines structural
ownership checks for every current grammar rule with formatter round-trip
checks over the maintained and tracked source corpora. The remaining boundary
is finite composition coverage: no formatter test can enumerate every possible
nesting, trivia placement, or future grammar extension.

## Full Syntax Audit (2026-08-08)

The current audit gives `vjfmt` this verified status:

| Surface | Evidence | Result |
|---|---|---|
| Canonical formatter fixtures | `scripts/checks/language/check_vjfmt_contract.py` | 66/66 pass |
| Maintained parseable source corpus | `tests/`, `examples/`, `stdlib/` | 1,330/1,330 pass |
| Full tracked `.vj` corpus | `git ls-files '*.vj'` | 1,620/1,620 parseable files pass |
| Parser-rejected corpus entries | Explicit negative/historical allowlist | 28 remain rejected |
| AST formatter dispatch | 93 classified AST/type kinds | No missing formatter case found |
| Grammar inventory | 125 tokens, 83 grammar rules | Contract checks pass |

For every positive corpus file, the gate formats a copy, reparses the result,
and formats it a second time to verify idempotence. It also rejects formatter
output containing an `unsupported` placeholder. The full tracked gate is:

```bash
python3 scripts/checks/language/check_vjfmt_source_corpus.py \
  $VJ_ARTIFACT_ROOT/bin/vj $VJ_ARTIFACT_ROOT/bin/vjfmt --all-tracked
```

The 28 rejected files are explicitly inventoried invalid, reserved, or
historical fixtures; they are not formatter failures. Unreferenced legacy
source that used retired syntax is removed instead of being treated as a
formatter compatibility target.

This is strong evidence for the maintained, parseable language surface. It is
not yet an assertion that every possible composition of grammar productions,
comment/trivia placement, or future syntax is covered. Such a claim requires a
generated grammar-composition corpus and dedicated comment-preservation checks.

## Installation

`vjfmt` is built from a VJ source checkout with:

```bash
zig build
```

The executable is installed to `$VJ_ARTIFACT_ROOT/bin/vjfmt`.

## Usage

### Basic Commands

```bash
# Format a file in-place
vjfmt source.vj

# Check if files are formatted (CI mode)
vjfmt --check source.vj

# Show what would change (preview mode)
vjfmt --diff source.vj

# Format a directory recursively
vjfmt -r src/

# Format multiple files
vjfmt file1.vj file2.vj file3.vj

# Verbose output
vjfmt -v source.vj
```

### Options

| Option | Description |
|--------|-------------|
| `-c, --check` | Check if files are formatted (exit 1 if not). Useful for CI/CD pipelines. |
| `-d, --diff` | Show formatting diff without modifying files. |
| `-r, --recursive` | Format directories recursively. |
| `--config <file>` | Use custom configuration file (`.vjfmt.toml`). |
| `-v, --verbose` | Enable verbose output. |
| `-h, --help` | Show help message. |
| `--version` | Show version information. |

### Exit Codes

- `0`: Success (all files formatted or already formatted)
- `1`: Error (in `--check` mode, files need formatting; or formatting failed)

## Configuration

`vjfmt` supports configuration via `.vjfmt.toml` files:

```toml
# .vjfmt.toml
indent_size = 4
use_tabs = false
max_line_width = 100
space_before_brace = true
space_after_comma = true
space_around_operators = true
space_after_colon = true
brace_style = "same_line"  # or "next_line"
```

### Default Configuration

```c
indent_size = 4
use_tabs = false
max_line_width = 100
space_before_paren = false
space_before_brace = true
space_after_comma = true
space_around_operators = true
space_after_colon = true
brace_on_next_line = false
```

## Examples

### Example 1: Format a Single File

```bash
vjfmt src/main.vj
```

**Before:**
```vj
func  test( )  {
let   mut   x=42;
if x>10{
println("big");
}
}
```

**After:**
```vj
func test() {
    let mut x = 42;
    if x > 10 {
        println("big");
    }
}
```

### Example 2: Check Formatting in CI

```bash
# In CI pipeline
vjfmt --check src/**/*.vj
if [ $? -ne 0 ]; then
    echo "Code is not formatted. Run 'vjfmt src/' to fix."
    exit 1
fi
```

### Example 3: Preview Changes

```bash
vjfmt --diff src/main.vj
```

Output:
```
=== src/main.vj ===
--- original
+++ formatted
func main() {
    let mut x = 42;
    println(x);
}
```

### Example 4: Format Entire Project

```bash
# Format all VJ files in src/ recursively
vjfmt -r src/

# Alternative: using find
find src/ -name "*.vj" -exec vjfmt {} \;
```

## Integration

### VS Code

Add to `.vscode/settings.json`:

```json
{
    "[vj]": {
        "editor.defaultFormatter": "vj-lang.vjfmt",
        "editor.formatOnSave": true
    }
}
```

### Git Pre-commit Hook

Create `.git/hooks/pre-commit`:

```bash
#!/bin/bash
# Format staged VJ files
STAGED_FILES=$(git diff --cached --name-only --diff-filter=ACM | grep "\.vj$")

if [ -n "$STAGED_FILES" ]; then
    echo "Formatting VJ files..."
    vjfmt --check $STAGED_FILES
    if [ $? -ne 0 ]; then
        echo "Error: Some files are not formatted. Run 'vjfmt' to fix."
        exit 1
    fi
fi
```

### GitHub Actions

```yaml
name: Format Check

on: [push, pull_request]

jobs:
  format:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Check formatting
        run: |
          zig build vjfmt
          $VJ_ARTIFACT_ROOT/bin/vjfmt --check src/
```

## Features

### ✅ Implemented

- [x] AST-based code formatting
- [x] Configurable formatting rules
- [x] Check mode for CI/CD
- [x] Diff mode for previewing changes
- [x] Recursive directory formatting
- [x] Multiple file support
- [x] Cross-platform (Linux, macOS, Windows)
- [x] Handles the currently gated VJ constructs:
  - Functions (including generics)
  - Structs and interfaces
  - Variable declarations (`let`, `mut`)
  - Control flow (`if`, `for`, `while`, `match`)
  - Expressions (binary, unary, function calls, lambdas)
  - Pattern matching
  - Type expressions
  - Structured workflow controls (`parallel`, `join`, `race`, `retry`,
    `timeout`, `choose`, `foreach`, `parallelFor`, `map`, and `reduce`)

### 🔧 In Progress

- [x] Configuration file parsing (`.vjfmt.toml`) (DONE: `vj_formatter_load_config` in `src/format/formatter.cpp` — simple TOML key=value parser)
- [x] Unified diff output format (DONE: LCS-based unified diff with context in `print_unified_diff` — `src/tools/vjfmt.cpp`)
- [x] Comment preservation (DONE: emit_leading_comments/emit_trailing_comments + ast_attach_comments recurses into DECL_EXPORT)

## Known Limitations

### Other Limitations

1. **AST-only numeric spelling**: The CLI preserves radix prefixes and numeric
   separators when formatting from source. AST-only API calls without the
   original source fall back to normalized decimal spelling; this is a known
   API boundary, not a source-file formatting failure.

2. **Finite composition boundary**: The current audit has structural ownership
   for all 83 grammar rules, 93 AST/type kinds, 66 canonical fixtures, five
   cross-family merged-AST cases, and full source-corpus round-trip checks.
   The maintained roots contain 1,355 files: 1,330 pass and 25 are explicitly
   parser-rejected. The full tracked corpus contains 1,648 files: 1,620 pass
   and 28 are explicitly parser-rejected. Every positive file is checked for
   formatting success, reparsing, AST equality, lexical comment-sequence
   preservation, if-let binding preservation, and idempotence. This is strong
   evidence that the current real source surface is formatter-safe; it is not
   a mathematical proof of every possible grammar combination or trivia
   placement. New syntax must add a fixture and rerun these gates.

3. **Source-tool distribution**: `vjfmt` is a source-checkout/developer tool,
   not part of the current public portable bundle.

## Troubleshooting

### Issue: "Format is different from what I want"

**Solution:** Use `.vjfmt.toml` to set the supported formatting options, or
inspect the proposed change with `--diff` before applying it.

## Development

### Building from Source

```bash
zig build vjfmt
```

The formatter acceptance gate is:

```bash
zig build test-vjfmt-contract
```

It requires successful formatting, rejects `unsupported` output, reparses the
formatted source, and verifies two-pass idempotence for every canonical fixture.

The full maintained source-corpus gate is:

```bash
zig build test-vjfmt-source-corpus
```

It applies the same checks to every `.vj` file under `tests/`, `examples/`,
and `stdlib/`. Parser-rejected negative or historical fixtures are listed in
the gate explicitly; any new rejection or any accepted expected-rejected
fixture fails the build.

### Running Tests

```bash
# Test on example files
$VJ_ARTIFACT_ROOT/bin/vjfmt --check examples/*.vj

# Test with verbose output
$VJ_ARTIFACT_ROOT/bin/vjfmt -v --diff examples/hello.vj
```

### Architecture

**Files:**
- `src/format/formatter.cpp`: Core formatting engine
- `src/tools/vjfmt.cpp`: CLI wrapper
- `include/vj/formatter.hpp`: Public API

**Key Components:**
1. **VjFormatterBuffer**: Dynamic string buffer with arena allocation
2. **VjFormatterConfig**: Configuration structure
3. **format_expr/format_stmt/format_decl**: AST node formatters
4. **vj_formatter_format_program**: Top-level formatter

**Memory Management:**
- Arena allocation for AST and internal buffers
- String copying for post-arena lifetime
- Careful cleanup ordering to prevent use-after-free

## See Also

- [VJ Build Tool (vjbuild)](vjbuild.md)
- [VJ Package Manager (vjpm)](../features/package-manager.md)
- [VJ Documentation Generator (vjdoc)](DOCUMENTATION.md)

## Contributing

See [CONTRIBUTING.md](../CONTRIBUTING.md) for guidelines on contributing to `vjfmt`.

### Priority Issues

1. **Nested comment surfaces**: Enum variant fields / interface members / match
   arms if a reproduction shows lost trivia (struct fields are covered).

## License

Copyright © 2026 VJ Language Team. See [LICENSE](../../LICENSE) for details.
