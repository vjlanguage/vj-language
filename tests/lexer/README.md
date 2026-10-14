# Lexer Tests

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
Comprehensive test suite for the VJ Language lexer, validating tokenization of all language features.

## Test Files

### Unit Tests - `test_lexer.c`
Complete lexer functionality tests (17 tests):

- **Keywords** - All language keywords (func, let, if, for, etc.)
- **Identifiers** - Variable and function names (camelCase, snake_case)
- **UTF-8 Identifiers** - Unicode identifier support (for example, identifiers
  written in Chinese or Cyrillic)
- **Integer Literals** - Decimal integers with underscore separators (42, 1_000_000)
- **Float Literals** - Floating-point with exponents (3.14, 2.5e10)
- **Hex Numbers** - Hexadecimal format (0xFF, 0x1A2B)
- **Binary Numbers** - Binary format (0b1010, 0b1111_0000)
- **Octal Numbers** - Octal format (0o755, 0o644)
- **String Literals** - Single and double quotes with escape sequences
- **Operators** - All basic operators (+, -, *, /, %, **, ==, !=, <, >, etc.)
- **Compound Operators** - Assignment operators (+=, -=, *=, /=, %=)
- **Delimiters** - Parentheses, braces, brackets, semicolons
- **Line Comments** - Single-line comments (//)
- **Block Comments** - Multi-line comments (/* */)
- **Semicolon Insertion** - Go-style automatic semicolon insertion
- **Location Tracking** - Line and column number accuracy
- **Error Handling** - Unterminated strings and error reporting

### Integration Tests - `test_hello_vj.c`
Feature validation tests for examples/hello.vj (6 tests):

- **Basic Structure** - Token count validation by category
- **Specific Tokens** - Keyword and feature presence checks
- **Function Structure** - Function declaration validation
- **Number Formats** - All number format detection
- **No Errors** - Zero ERROR tokens verification
- **String Detection** - String literal validation

### Sequence Validation - `test_hello_vj_sequence.c`
Jest-style snapshot testing (3 tests):

- **Complete Sequence** - Validates the current hello.vj token-count contract (157 non-NEWLINE tokens)
- **No Unexpected Tokens** - Ensures no ERROR tokens in output
- **Output Format** - Generates readable token dump for debugging (160 total tokens)

## Running Tests

### Run All Tests
```bash
zig build test
```

### Run Specific Test Suites
```bash
# Unit tests only
zig build test-lexer

# Integration tests only  
zig build test-hello

# Sequence validation only
zig build test-sequence
```

### View Detailed Output
```bash
# See all token details
zig build test-sequence

# Run and save output
zig build test 2>&1 | tee test-results.log
```

## Test Statistics

**Total: 26 tests, all passing ✅**

- 17 unit tests (component validation)
- 6 integration tests (feature validation)
- 3 sequence tests (output validation)

## Test Framework

Custom lightweight C test framework ([../test.h](../test.h)):
- `TEST(name)` - Define test function
- `ASSERT(condition, message)` - Basic assertion
- `ASSERT_EQ(actual, expected, message)` - Equality check
- `ASSERT_STR_EQ(actual, expected, message)` - String equality
- `TEST_PASS()` - Mark test as passed
- `RUN_TEST(name)` - Execute test
- Color-coded output (green/red/yellow)

## Example Output

```
Test Suite: Lexer Tests
  Testing: test_keywords ... PASS
  Testing: test_identifiers ... PASS
  Testing: test_utf8_identifiers ... PASS
  ...
Results: 17 total, 17 passed, 0 failed

Test Suite: hello.vj Integration Tests
Results: 6 total, 6 passed, 0 failed

Test Suite: hello.vj Token Sequence Tests
Results: 3 total, 3 passed, 0 failed
```

## Coverage

- **Keywords**: 100% (all 29 keywords tested)
- **Operators**: 100% (all operators including compound)
- **Number Formats**: 100% (integer, float, hex, binary, octal)
- **String Handling**: 100% (both quote styles, escapes)
- **UTF-8 Support**: ✅ Multi-byte character handling
- **Error Cases**: ✅ Unterminated strings, invalid tokens

## Status

✅ **Completed** - Stage 1 lexer fully tested and validated
