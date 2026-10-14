# Quality Metrics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document defines the quality metrics tracked for the VJ Language project. These metrics help maintain code quality, identify areas for improvement, and measure progress over time.

## Table of Contents

- [Overview](#overview)
- [Code Quality Metrics](#code-quality-metrics)
- [Testing Metrics](#testing-metrics)
- [Performance Metrics](#performance-metrics)
- [Process Metrics](#process-metrics)
- [Reliability Metrics](#reliability-metrics)
- [Tracking and Reporting](#tracking-and-reporting)
- [Improvement Process](#improvement-process)

---

## Overview

### Purpose

Quality metrics provide:
1. **Visibility**: Current state of the project
2. **Trends**: Direction of change over time
3. **Goals**: Targets to work toward
4. **Accountability**: Measurable standards

### Metric Categories

| Category | Focus |
|----------|-------|
| Code Quality | Static code analysis results |
| Testing | Test coverage and pass rates |
| Performance | Compilation and runtime speed |
| Process | Development workflow efficiency |
| Reliability | Bug rates and stability |

---

## Code Quality Metrics

### Lines of Code (LOC)

Track codebase size over time.

| Component | Current | Target |
|-----------|---------|--------|
| Lexer | ~2,500 | - |
| Parser | ~4,000 | - |
| Semantic | ~3,500 | - |
| IR | ~2,000 | - |
| Codegen | ~1,500 | - |
| VM | ~3,000 | - |
| **Total** | ~16,500 | < 25,000 |

**Measurement:**
```bash
find src -name '*.c' | xargs wc -l
cloc src/ include/
```

### Cyclomatic Complexity

Measure code complexity.

| Threshold | Rating | Action |
|-----------|--------|--------|
| 1-10 | Low | Ideal |
| 11-20 | Moderate | Review |
| 21-50 | High | Refactor |
| 51+ | Very High | Must refactor |

**Target:** Average complexity < 10, no function > 25

**Measurement:**
```bash
# Using lizard
lizard src/ -l c -x "*/test*"
```

### Code Duplication

Identify copy-pasted code.

| Metric | Target | Current |
|--------|--------|---------|
| Duplicate blocks | < 3% | - |
| Duplicate lines | < 5% | - |

**Measurement:**
```bash
# Using CPD (PMD)
cpd --minimum-tokens 50 --files src/ --language c
```

### Static Analysis Issues

Track linter warnings.

| Category | Target | Current |
|----------|--------|---------|
| Critical (bugs) | 0 | - |
| High (security) | 0 | - |
| Medium (style) | < 10 | - |
| Low (info) | < 50 | - |

**Measurement:**
```bash
clang-tidy src/**/*.c -- -Iinclude 2>&1 | grep -c "warning:"
cppcheck --enable=all src/ 2>&1 | grep -c "\[.*\]"
```

### Technical Debt

Time to fix all known issues.

| Category | Estimated Hours | Priority |
|----------|-----------------|----------|
| Critical bugs | 0 | Immediate |
| Known issues | < 40 | Current sprint |
| Nice to have | < 100 | Backlog |

---

## Testing Metrics

### Test Coverage

Percentage of code covered by tests.

| Component | Target | Minimum |
|-----------|--------|---------|
| Lexer | 95% | 90% |
| Parser | 90% | 85% |
| Semantic | 90% | 85% |
| IR | 85% | 80% |
| Codegen | 85% | 80% |
| VM | 90% | 85% |
| **Overall** | 85% | 80% |

**Measurement:**
```bash
zig build test -Dcoverage=true
# View: coverage/index.html
```

### Coverage Types

| Type | Description | Target |
|------|-------------|--------|
| Line | Lines executed | 85% |
| Branch | Decision paths | 75% |
| Function | Functions called | 90% |

### Test Pass Rate

| Metric | Target |
|--------|--------|
| All platforms pass | 100% |
| No flaky tests | 100% |
| First-time pass rate | > 98% |

**Measurement:**
```bash
# Track in CI dashboard
# GitHub Actions: Check run history
```

### Test Execution Time

| Test Suite | Target | Current |
|------------|--------|---------|
| Unit tests | < 30s | - |
| Integration tests | < 2m | - |
| Full suite | < 5m | - |

### Test Distribution

Maintain healthy test pyramid.

| Level | Percentage |
|-------|------------|
| Unit | 70% |
| Integration | 20% |
| E2E | 10% |

---

## Performance Metrics

### Compilation Speed

| Operation | Target | Current |
|-----------|--------|---------|
| Incremental build | < 2s | - |
| Full build (debug) | < 30s | - |
| Full build (release) | < 60s | - |
| Test build | < 45s | - |

**Measurement:**
```bash
time zig build
time zig build -Doptimize=ReleaseFast
```

### Lexer Performance

| Metric | Target |
|--------|--------|
| Tokens/second | > 1M |
| Memory/token | < 100 bytes |

**Measurement:**
```bash
$VJ_ARTIFACT_ROOT/bin/benchmark_lexer
```

### Parser Performance

| Metric | Target |
|--------|--------|
| Lines/second | > 100K |
| Memory/AST node | < 200 bytes |

### VM Performance

| Metric | Target |
|--------|--------|
| Instructions/second | > 10M |
| GC pause time | < 10ms |

### Benchmark Comparisons

Track relative performance vs. similar tools:

| Benchmark | vs. Target |
|-----------|------------|
| Fibonacci(40) | Within 2x of C |
| JSON parsing | Within 3x of native |
| String ops | Within 2x of Python |

---

## Process Metrics

### Development Velocity

| Metric | Target |
|--------|--------|
| PRs merged/week | 5-10 |
| Issues closed/week | 10-20 |
| Features/month | 2-3 major |

### Code Review

| Metric | Target | Current |
|--------|--------|---------|
| Time to first review | < 24h | - |
| Review cycle time | < 72h | - |
| PRs with comments | 80% | - |
| PR rejection rate | < 10% | - |

### CI/CD

| Metric | Target | Current |
|--------|--------|---------|
| Build success rate | > 95% | - |
| Average build time | < 5m | - |
| Deploy frequency | Weekly | - |

### Issue Metrics

| Metric | Target |
|--------|--------|
| Bug fix time (critical) | < 24h |
| Bug fix time (high) | < 1 week |
| Bug fix time (medium) | < 1 month |
| Issue response time | < 48h |

---

## Reliability Metrics

### Bug Rate

| Metric | Target |
|--------|--------|
| Bugs per 1000 LOC | < 0.5 |
| Bugs per release | < 5 |
| Regression rate | < 5% |

### Bug Categories

Track bugs by type:

| Category | Count | Trend |
|----------|-------|-------|
| Memory | - | - |
| Logic | - | - |
| Performance | - | - |
| Security | - | - |
| Crash | - | - |

### Mean Time Metrics

| Metric | Target |
|--------|--------|
| MTBF (Mean Time Between Failures) | > 1000 hours |
| MTTR (Mean Time To Recovery) | < 2 hours |
| MTTD (Mean Time To Detect) | < 1 hour |

### Availability

| Metric | Target |
|--------|--------|
| CI uptime | 99.9% |
| Release success rate | 100% |
| Rollback rate | < 5% |

---

## Tracking and Reporting

### Dashboard

Metrics displayed in project dashboard:
- GitHub Actions summary
- Code coverage badges
- Performance trend charts

### README Badges

```markdown
![Build](https://github.com/org/vj-language/actions/workflows/ci.yml/badge.svg)
![Coverage](https://codecov.io/gh/org/vj-language/branch/main/graph/badge.svg)
![License](https://img.shields.io/github/license/org/vj-language)
```

### Weekly Report

Automated weekly summary:
- Tests: X passed, Y failed
- Coverage: X% (±Y% from last week)
- Issues: X opened, Y closed
- PRs: X merged

### Monthly Review

Detailed monthly analysis:
- Trend charts for all metrics
- Performance regression analysis
- Technical debt status
- Quality improvement areas

---

## Improvement Process

### Setting Goals

1. Review current metrics
2. Identify problem areas
3. Set SMART goals:
   - **S**pecific: Clear target
   - **M**easurable: Numeric value
   - **A**chievable: Realistic
   - **R**elevant: Meaningful impact
   - **T**ime-bound: Clear deadline

### Example Goals

```markdown
## Q1 2026 Quality Goals

1. **Test Coverage**: Increase from 78% to 85%
   - Add tests for parser edge cases
   - Add integration tests for error handling

2. **Build Time**: Reduce from 45s to 30s
   - Optimize build configuration
   - Add incremental compilation

3. **Bug Rate**: Reduce bugs per release from 8 to 5
   - Improve code review process
   - Add fuzz testing
```

### Continuous Improvement

```
┌─────────────────────────────────────────────┐
│                                             │
│         Plan → Do → Check → Act             │
│           ↑                   │             │
│           └───────────────────┘             │
│                                             │
└─────────────────────────────────────────────┘
```

1. **Plan**: Set quality goals
2. **Do**: Implement changes
3. **Check**: Measure results
4. **Act**: Adjust based on data

---

## Metric Collection Scripts

### Coverage Script

```bash
#!/bin/bash
# scripts/coverage.sh

zig build test -Dcoverage=true

COVERAGE=$(lcov --summary coverage/lcov.info 2>&1 | grep "lines" | awk '{print $2}')
echo "Coverage: $COVERAGE"

if (( $(echo "$COVERAGE < 80" | bc -l) )); then
    echo "❌ Coverage below minimum (80%)"
    exit 1
fi
```

### Complexity Script

```bash
#!/bin/bash
# scripts/complexity.sh

lizard src/ -l c --warnings_only -t cyclomatic_complexity=25

if [ $? -ne 0 ]; then
    echo "❌ Functions with complexity > 25 found"
    exit 1
fi
```

### Performance Baseline

```bash
#!/bin/bash
# scripts/perf-baseline.sh

echo "Running performance benchmarks..."

# Lexer benchmark
LEXER_RESULT=$($VJ_ARTIFACT_ROOT/bin/benchmark_lexer | grep "tokens/sec")
echo "Lexer: $LEXER_RESULT"

# Parser benchmark  
PARSER_RESULT=$($VJ_ARTIFACT_ROOT/bin/benchmark_parser | grep "lines/sec")
echo "Parser: $PARSER_RESULT"

# Save to history
echo "$(date +%Y-%m-%d),$LEXER_RESULT,$PARSER_RESULT" >> perf-history.csv
```

---

## Thresholds and Alerts

### Quality Gates

PRs are blocked if:
- [ ] Test coverage drops below 80%
- [ ] Any test fails
- [ ] Critical static analysis issues
- [ ] Build time exceeds 10 minutes

### Alerts

Notify team when:
- Coverage drops by > 5%
- Build failure rate > 5%
- Critical bug not fixed in 24h
- Performance regression > 10%

---

## Metrics Summary

| Category | Key Metric | Target | Status |
|----------|------------|--------|--------|
| Quality | Complexity avg | < 10 | 🟢 |
| Quality | Lint issues | 0 critical | 🟢 |
| Testing | Coverage | > 85% | 🟡 |
| Testing | Pass rate | 100% | 🟢 |
| Performance | Build time | < 30s | 🟡 |
| Performance | Test time | < 5m | 🟢 |
| Process | Review time | < 24h | 🟡 |
| Reliability | Bug rate | < 0.5/kLOC | 🟢 |

**Legend:**
- 🟢 Meeting target
- 🟡 Needs improvement
- 🔴 Below minimum

---

*Last updated: January 2026*
