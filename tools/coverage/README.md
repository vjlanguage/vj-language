# Code Coverage for vjlanguage

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory contains tools for generating code coverage reports for the vjlanguage project.

## Quick Start

```bash
# Run coverage analysis
./tools/coverage/run_coverage.sh

# Generate HTML report
./tools/coverage/run_coverage.sh --html

# Clean coverage data
./tools/coverage/run_coverage.sh --clean

# Show summary only
./tools/coverage/run_coverage.sh --summary
```

## Prerequisites

The coverage tools automatically detect and use available compilers:

### macOS
```bash
# Clang is included with Xcode Command Line Tools
xcode-select --install

# Install lcov for HTML reports (optional)
brew install lcov
```

### Linux
```bash
# Install GCC and lcov
sudo apt-get install gcc lcov

# Or install Clang
sudo apt-get install clang llvm
```

## Coverage Reports

### Text Report
After running coverage, a text summary is displayed and saved to:
- `coverage/coverage.txt` - Summary report
- `coverage/coverage-detailed.txt` - Line-by-line coverage

### HTML Report
With `--html` flag, an interactive HTML report is generated at:
- `coverage/html/index.html`

## How It Works

1. **Instrumentation**: Source files are compiled with coverage flags:
   - Clang: `-fprofile-instr-generate -fcoverage-mapping`
   - GCC: `--coverage -fprofile-arcs -ftest-coverage`

2. **Test Execution**: All test executables are run, generating coverage data

3. **Report Generation**: Coverage data is processed to generate reports:
   - LLVM: Uses `llvm-profdata` and `llvm-cov`
   - GCC: Uses `gcov` and optionally `lcov`/`genhtml`

## Configuration

Edit `coverage.conf` to customize:
- Coverage thresholds
- Files to exclude
- Report settings

## Integration with CI/CD

### GitHub Actions
```yaml
- name: Run Coverage
  run: ./tools/coverage/run_coverage.sh --html

- name: Upload Coverage
  uses: codecov/codecov-action@v3
  with:
    files: coverage/coverage.info
```

### GitLab CI
```yaml
coverage:
  script:
    - ./tools/coverage/run_coverage.sh --html
  coverage: '/TOTAL.*?(\d+)%/'
  artifacts:
    paths:
      - coverage/
```

## Understanding Coverage Metrics

| Metric | Description |
|--------|-------------|
| Line Coverage | Percentage of lines executed |
| Function Coverage | Percentage of functions called |
| Branch Coverage | Percentage of branches taken |

## Troubleshooting

### "lcov not found"
Install lcov for HTML reports:
```bash
brew install lcov  # macOS
sudo apt-get install lcov  # Linux
```

### Low coverage numbers
- Ensure all test files are included
- Check that tests exercise all code paths
- Review uncovered lines in detailed report

### Build errors
- Ensure clean build: `./tools/coverage/run_coverage.sh --clean`
- Check compiler availability: `which clang` or `which gcc`
