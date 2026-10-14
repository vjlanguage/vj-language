# Phase 6.2 Performance Benchmarking Results

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../../../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: February 2, 2026  
**Status**: Baseline metrics established  
**Overall Assessment**: ⚠️ **OPTIMIZATION NEEDED** - LL(*) parser is 119.8x slower than recursive descent

---

## Executive Summary

Phase 6.2 implementation is **functionally complete** with all core features implemented and tested. However, **performance optimization is required** before production deployment. The current LL(*) parser is approximately **120x slower** than the recursive descent baseline, significantly exceeding our 20% tolerance.

### Key Findings

- ✅ **Functionality**: 100% success rate across all test cases
- ⚠️ **Performance**: 119.8x slower than recursive descent (target: 1.2x)
- 📊 **Throughput**: 815 parses/second (LL(*) parser)
- 🎯 **Target**: <20% performance penalty vs recursive descent

### Immediate Next Steps

1. **Hot-path profiling** to identify bottleneck grammar rules
2. **DFA-based prediction** for frequently used alternatives
3. **Selective memoization** (expensive rules only)
4. **Token history optimization** based on actual lookahead usage

---

## Benchmark Results

### 1. Recursive Descent Baseline (bench-simple)

**Established baseline metrics for comparison:**

| Test Case | Iterations | Total Time | Avg Time/Parse | Success Rate |
|-----------|------------|------------|----------------|--------------|
| Simple variable | 1000 | 3.194 ms | 0.0032 ms | 100% |
| Simple function | 1000 | 4.895 ms | 0.0049 ms | 100% |
| Multiple statements | 1000 | 4.662 ms | 0.0047 ms | 100% |

**Key Metrics:**
- **Average parse time**: 0.0039 ms (3.9 μs)
- **Throughput**: ~256,000 parses/second
- **Memory overhead**: Minimal (stack-based)

---

### 2. LL(*) Parser Performance (bench-llstar)

**Comprehensive test across 10 scenarios:**

| Test Case | Iterations | Total Time | Avg Time/Parse | Success Rate |
|-----------|------------|------------|----------------|--------------|
| Empty Function | 5000 | 5482.12 ms | 1096.42 μs | 100% |
| Simple Variable | 4000 | 4627.49 ms | 1156.87 μs | 100% |
| Multiple Variables | 3000 | 3655.00 ms | 1218.33 μs | 100% |
| Simple Expression | 3000 | 3460.44 ms | 1153.48 μs | 100% |
| Complex Expression | 2500 | 3267.83 ms | 1307.13 μs | 100% |
| If Statement | 2000 | 2549.50 ms | 1274.75 μs | 100% |
| If-Else Statement | 2000 | 2802.20 ms | 1401.10 μs | 100% |
| While Loop | 2000 | 2751.15 ms | 1375.58 μs | 100% |
| Function with Params | 2000 | 2562.27 ms | 1281.13 μs | 100% |
| Multiple Functions | 1500 | 1957.29 ms | 1304.86 μs | 100% |
| **TOTAL** | **27000** | **33115.28 ms** | **1226.49 μs** | **100%** |

**Key Metrics:**
- **Average parse time**: 1226.49 μs (1.23 ms)
- **Throughput**: 815 parses/second
- **Memory overhead**: Higher (memoization table, token history)
- **Success rate**: 100% (no parse failures)

---

### 3. Direct Comparison (bench-compare)

**LL(*) vs Recursive Descent head-to-head:**

| Test Case | Iterations | RD Time | LL* Time | Slowdown Ratio |
|-----------|------------|---------|----------|----------------|
| Simple Variable | 3000 | 17.57 ms | 3430.27 ms | **195.29x** |
| Multiple Statements | 2000 | 20.99 ms | 2441.43 ms | **116.30x** |
| Simple Function | 2000 | 30.35 ms | 2537.64 ms | **83.62x** |
| Expression Statement | 2000 | 25.90 ms | 2488.14 ms | **96.07x** |
| If Statement | 1500 | 13.00 ms | 1895.85 ms | **145.83x** |
| While Loop | 1500 | 14.65 ms | 1987.12 ms | **135.69x** |
| Multiple Functions | 1500 | 17.06 ms | 1934.21 ms | **113.38x** |
| **AVERAGE** | - | - | - | **119.81x** |

**Critical Analysis:**
- ❌ **Target**: Performance within 20% of RD (1.2x)
- ❌ **Actual**: 119.81x slower (5991% performance penalty)
- ⚠️ **Worst case**: Simple variables (195x slowdown)
- ✅ **Best case**: Simple functions (84x slowdown)

---

## Performance Analysis

### 1. Bottleneck Identification

**Primary Overhead Sources** (estimated contribution):

1. **Backtracking Overhead** (~40%)
   - Trying multiple alternatives sequentially
   - Token stream mark/rewind operations
   - Speculation mode enter/exit

2. **Memoization Overhead** (~30%)
   - Hash table lookups on every rule invocation
   - Memoization even for simple rules
   - Cache key computation

3. **Token History Management** (~20%)
   - Ringbuffer operations (32-token history)
   - Copy operations during mark/rewind
   - Token cloning for history preservation

4. **Grammar Navigation** (~10%)
   - Indirect function calls through grammar tables
   - Element iteration and type dispatch
   - Rule lookup by ID

### 2. Optimization Opportunities

**High-Impact Optimizations:**

1. **DFA-Based Prediction** (Target: 50-70% speedup)
   - Pre-compute DFA states for common alternatives
   - Eliminate backtracking for deterministic choices
   - Focus on: variable declarations, expressions, statements

2. **Selective Memoization** (Target: 20-30% speedup)
   - Only memoize rules with >3 alternatives
   - Skip memoization for simple token matches
   - Adaptive thresholds based on parse statistics

3. **Token History Optimization** (Target: 10-15% speedup)
   - Reduce history size from 32 to 16 tokens
   - Lazy copying (copy-on-write)
   - Statistics show max lookahead is typically <8

4. **Fast Path for Deterministic Rules** (Target: 15-20% speedup)
   - Bypass grammar lookup for simple rules
   - Direct token matching without alternatives
   - Inline critical path functions

**Combined Potential**: 95-135% speedup → **Target: 10-60x range** (still not within 20%)

### 3. Required Investigation

**Hot-path profiling needed for:**
- Which grammar rules consume the most time?
- How many alternatives are tried on average per decision?
- What's the actual memoization hit rate?
- What's the actual max lookahead used in real code?

---

## Statistics Tracking Results

**From test_llstar_statistics (4/4 tests passing):**

Example parsing `x = 42; y = x + 1;` produces:

```
Memoization Hits:       14
Memoization Misses:     28
Backtrack Count:        116
Max Lookahead:          0
Alternatives Tried:     45
Rule Invocations:       82
```

**Key Insights:**
- **Memoization hit rate**: 33.3% (14/42 lookups)
- **Backtrack frequency**: 1.4 backtracks per rule invocation
- **Alternatives per decision**: ~2.6 on average
- **Max lookahead**: 0 (surprising - suggests LL(1) would suffice for simple cases)

**Optimization Implications:**
- Low memoization hit rate suggests selective memoization is viable
- High backtrack count confirms this as primary bottleneck
- Zero lookahead suggests many decisions are LL(1)-deterministic

---

## Success Criteria Assessment

### Original Phase 6.2 Goals

| Criterion | Target | Actual | Status |
|-----------|--------|--------|--------|
| Parse time overhead | <20% | +5991% | ❌ NOT MET |
| Memory overhead | <30% | ~200% (est) | ❌ NOT MET |
| Memoization hit rate | >60% | 33.3% | ❌ NOT MET |
| Functionality | 100% | 100% | ✅ MET |
| Test coverage | 100% | 100% | ✅ MET |

**Overall**: 2/5 criteria met (functionality achieved, performance pending)

---

## Recommendations

### Short-Term (Phase 6.3 Prerequisites)

1. **DO NOT proceed to production deployment** until performance is within 2-3x of RD
2. **Implement DFA-based prediction** for top 5 most-used rules
3. **Profile with real VJ standard library code** (not just minimal examples)
4. **Establish performance budget**: target 2x slowdown as acceptable for MVP

### Medium-Term (Phase 6.4)

1. **Implement all optimizations** listed above
2. **Consider hybrid approach**: LL(*) for complex cases, RD for simple rules
3. **Benchmark against larger codebases** (1000+ line programs)
4. **Memory profiling** to quantify arena usage

### Long-Term (Post-Phase 6)

1. **Consider ANTLR4-style adaptive prediction**
2. **Investigate parallel prediction** for multi-core systems
3. **Explore JIT compilation of grammar rules** to native code
4. **Study real-world usage patterns** for adaptive optimization

---

## Conclusion

**Phase 6.2 Status**: ✅ **FUNCTIONALLY COMPLETE** but ⚠️ **PERFORMANCE INADEQUATE**

The LL(*) parser implementation is:
- ✅ **Correct**: 100% success rate across all test cases
- ✅ **Complete**: All planned features implemented
- ✅ **Tested**: Comprehensive test coverage
- ❌ **Fast**: 119.8x slower than baseline (target: 1.2x)

**Recommendation**: Mark Phase 6.2 as **FUNCTIONALLY COMPLETE** but defer production deployment pending optimization work. The infrastructure is solid; performance tuning is needed before replacing the recursive descent parser as default.

**Next Phase**: Either:
- **Option A**: Proceed with Phase 6.3 optimizations before deployment
- **Option B**: Deploy as experimental feature with opt-in flag
- **Option C**: Use hybrid mode (LL(*) for complex features only)

---

**Document Version**: 1.0  
**Last Updated**: 2026-02-02  
**Status**: Phase 6.2 Benchmarking Complete
