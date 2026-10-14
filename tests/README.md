# Tests Directory

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Comprehensive test suite for vjlanguage.

## Structure

### `/lexer` - Lexer Tests
Unit tests for tokenization.

### `/parser` - Parser Tests
Unit tests for syntax analysis and AST generation.

### `/integration` - Integration Tests
Tests for complete compilation pipeline.

## Running Tests

```bash
# Build tests
cd build
cmake .. -DBUILD_TESTS=ON
make

# Run all tests
make test

# Or use ctest
ctest --verbose

# Run specific test suite
./tests/lexer_tests
./tests/parser_tests
```

## Writing Tests

Follow these guidelines:

1. One test file per source file
2. Test both success and error cases
3. Include edge cases
4. Use descriptive test names
5. Keep tests independent

## Test Coverage

Target: 85%+ code coverage

Check coverage:
```bash
cmake .. -DENABLE_COVERAGE=ON
make
make test
# Generate coverage report
lcov --capture --directory . --output-file coverage.info
genhtml coverage.info --output-directory coverage_html
```

## Development Status

🚧 Tests will be added as components are implemented.
