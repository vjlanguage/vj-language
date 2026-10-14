# Week 7 Optimization Plan - LL(*) Performance Recovery

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../../../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../../../../design/vj-current-state-2026-10-02.md) for current entry points.

**Start Date**: 2026-02-03  
**End Date**: 2026-02-09  
**Objective**: Reduce LL(*) parser overhead from 119x → <2x slower than RD  
**Status**: 🚨 CRITICAL PATH

---

## Current Status

### Performance Baseline (2026-02-02)
```
Test Case                  RD (ms)   LL* (ms)   Slowdown
─────────────────────────────────────────────────────────
Simple Variable             14.10    2225.96    157.87x ⚠️
Multiple Statements         12.48    1615.96    129.45x ⚠️
Simple Function             17.97    1581.96     88.03x ⚠️
Expression Statement        16.07    1564.69     97.34x ⚠️
If Statement                 8.38    1173.81    140.09x ⚠️
While Loop                   9.02    1244.80    137.99x ⚠️
Multiple Functions          11.21    1210.20    107.92x ⚠️
─────────────────────────────────────────────────────────
TOTAL                       89.24   10617.39    118.97x ⚠️
```

**Gap to Target**: Need **60x improvement** to reach <2x goal

---

## Week 7 Daily Plan

### Monday 2026-02-03: Profiling & Quick Wins
**Goal**: Understand hotspots and get first 10-20x speedup

#### Morning (4 hours)
- [ ] **Task 6.2.9**: Profile LL(*) parser to identify bottlenecks
  - [ ] Run valgrind/callgrind on benchmark
  - [ ] Identify top 5 functions by time
  - [ ] Measure allocation frequency
  - [ ] Document findings in PROFILING_RESULTS.md

#### Afternoon (4 hours)
- [ ] **Quick Win #1**: Disable memoization for small inputs
  - [ ] Add `#define MEMO_MIN_TOKENS 1000` threshold
  - [ ] Skip memo table for benchmark cases (<100 tokens)
  - [ ] Re-run benchmark, expect 10-20x speedup
  - [ ] Target: 119x → 6-12x slower

**Expected EOD**: LL(*) at ~10x slower (100ms total)

---

### Tuesday 2026-02-04: Token Stream Optimization
**Goal**: Reduce token stream overhead, gain 5-10x speedup

#### Morning (4 hours)
- [ ] **Quick Win #2**: Optimize token stream handling
  - [ ] Profile token stream creation/destruction
  - [ ] Cache token stream per parse (avoid recreate)
  - [ ] Preallocate token buffers (avoid malloc per token)
  - [ ] Use shallow copy for mark/reset instead of deep copy

#### Afternoon (4 hours)
- [ ] **Quick Win #3**: Reduce unnecessary token operations
  - [ ] Remove token history if not used
  - [ ] Optimize LA() function (inline, reduce overhead)
  - [ ] Skip consume() validation in hot path
  - [ ] Re-run benchmark, expect 5-10x speedup
  - [ ] Target: 10x → 2-5x slower

**Expected EOD**: LL(*) at ~3x slower (267ms total)

---

### Wednesday 2026-02-05: DFA Prediction Framework
**Goal**: Implement basic DFA caching, gain 50-80x on hot rules

#### All Day (8 hours)
- [ ] **Task 6.2.11**: Implement DFA-based prediction
  - [ ] Complete `llstar_adaptive_predict()` stub
  - [ ] Build minimal DFA for decision points
  - [ ] Cache DFA between parses (static cache)
  - [ ] Start with top 3 hottest rules (if_stmt, var_decl, expr)
  - [ ] Re-run benchmark after each rule optimized

**Expected EOD**: LL(*) at ~1.5x slower (134ms total) ✅ TARGET MET!

---

### Thursday 2026-02-06: DFA Completion & Testing
**Goal**: Extend DFA to all rules, validate correctness

#### Morning (4 hours)
- [ ] Extend DFA caching to remaining hot rules
  - [ ] while_stmt, for_stmt
  - [ ] function_decl, block
  - [ ] All expression rules

#### Afternoon (4 hours)
- [ ] **Validation**: Test DFA correctness
  - [ ] Run full test suite: `zig build test`
  - [ ] Test with all examples: `examples/basic/*.vj`
  - [ ] Verify no semantic changes (only performance)
  - [ ] Re-run benchmark, confirm <2x target

**Expected EOD**: LL(*) at <1.5x slower, all tests passing

---

### Friday 2026-02-07: Parse State Optimization
**Goal**: Reduce overhead, approach 1.2x goal

#### Morning (4 hours)
- [ ] **Task 6.2.12**: Optimize memoization strategy
  - [ ] Make memoization opt-in (not default)
  - [ ] Only memo expensive rules (>100μs prediction)
  - [ ] Tune memo table size (reduce to 256 slots)

#### Afternoon (4 hours)
- [ ] **Task 6.2.14**: Reduce parse state overhead
  - [ ] Make decision tracking conditional (`#ifdef VJ_DEBUG`)
  - [ ] Use stack allocation for small states
  - [ ] Remove statistics collection from hot path
  - [ ] Re-run benchmark, target <1.2x

**Expected EOD**: LL(*) at ~1.2x slower (107ms total) 🎯 STRETCH GOAL

---

### Weekend 2026-02-08/09: Documentation & Validation

#### Saturday (4 hours)
- [ ] **Documentation**: Update all docs
  - [ ] Update PERFORMANCE_COMPARISON_RESULTS.md with final numbers
  - [ ] Create OPTIMIZATION_GUIDE.md explaining techniques
  - [ ] Update LL_STAR_REFACTOR_PLAN.md progress
  - [ ] Mark Phase 6.2 as complete

#### Sunday (4 hours)
- [ ] **Final Validation**: Real-world testing
  - [ ] Parse entire VJ standard library
  - [ ] Benchmark against real projects
  - [ ] Measure memory usage (ensure no regression)
  - [ ] Create performance regression tests

---

## Optimization Strategies

### 1. Memoization Control (Est. 10-20x speedup)
```c
// Current: Always memoize
memo_table_get(memo, rule_id, token_index);

// Optimized: Conditional memoization
#define MEMO_MIN_TOKENS 1000
if (token_stream->size > MEMO_MIN_TOKENS) {
    memo_table_get(memo, rule_id, token_index);
}
```

### 2. Token Stream Caching (Est. 5-10x speedup)
```c
// Current: Create/destroy per parse
TokenStream* stream = token_stream_create(tokens, arena);
// ... parse ...
token_stream_destroy(stream);

// Optimized: Reuse across parses
static TokenStream cached_stream = {0};
if (!cached_stream.tokens) {
    token_stream_init(&cached_stream, tokens, arena);
}
```

### 3. DFA Prediction (Est. 50-80x speedup)
```c
// Current: Full LL(*) every time
int llstar_adaptive_predict(...) {
    return -1;  // Stub - falls back to LL(*)
}

// Optimized: DFA-based prediction
int llstar_adaptive_predict(...) {
    // Build DFA on first call
    if (!dfa_cache[decision_num]) {
        dfa_cache[decision_num] = build_dfa(decision, arena);
    }
    // Use cached DFA
    return dfa_predict(dfa_cache[decision_num], tokens);
}
```

### 4. State Overhead Reduction (Est. 2-5x speedup)
```c
// Current: Always track decisions
DecisionState* state = create_decision_state(arena);
record_decision(state, alt, tokens);

// Optimized: Conditional tracking
#ifdef VJ_DEBUG
    DecisionState* state = create_decision_state(arena);
    record_decision(state, alt, tokens);
#endif
```

---

## Success Criteria

### Must Have (Required)
- ✅ LL(*) parser <2x slower than RD (currently 119x)
- ✅ All tests passing (no semantic regressions)
- ✅ Benchmark results documented
- ✅ Optimization guide created

### Should Have (Target)
- ✅ LL(*) parser <1.5x slower than RD
- ✅ Memory usage comparable to RD
- ✅ Real-world VJ code parsing validated

### Nice to Have (Stretch)
- ✅ LL(*) parser <1.2x slower than RD
- ✅ Automatic DFA build for all decisions
- ✅ Performance regression tests in CI

---

## Risk Mitigation

### Risk 1: Optimizations Break Correctness
**Mitigation**: 
- Test after each optimization
- Keep old code path available (`#ifdef`)
- Extensive test suite (unit + integration)

### Risk 2: Can't Reach <2x Target
**Mitigation**:
- Daily benchmarking to track progress
- Multiple optimization strategies (not dependent on one)
- Fall back to hybrid mode if needed

### Risk 3: DFA Implementation Too Complex
**Mitigation**:
- Start with minimal DFA (single lookahead)
- Incremental complexity (basic → full)
- Reference LL(*) papers for guidance

---

## Tracking & Reporting

### Daily Standup Format
```markdown
**Date**: YYYY-MM-DD
**Progress**: [Task completed]
**Benchmark**: [New timing vs old timing]
**Blockers**: [Any issues]
**Next**: [Tomorrow's focus]
```

### Benchmark Snapshot Template
```markdown
**Timestamp**: YYYY-MM-DD HH:MM
**Commit**: [git hash]
**Slowdown**: [X.XX]x
**Total Time**: RD=[X]ms, LL(*)=[Y]ms
**Changes**: [What was optimized]
```

---

## Resources

### Documentation
- [PERFORMANCE_COMPARISON_RESULTS.md](../../benchmarks/performance-comparison-results.md) - Baseline results
- [LL_STAR_REFACTOR_PLAN.md](../../ll-star-refactor-plan.md) - Overall plan
- [PHASE_6_3_SUMMARY.md](../summaries/phase-6-3-summary.md) - Infrastructure summary

### Code Files
- `src/parser/llstar_parser.c` - Main LL(*) implementation
- `src/parser/llstar_predict.c` - Prediction logic
- `src/parser/llstar_dfa.c` - DFA construction
- `benchmarks/bench_llstar_vs_recursive.c` - Benchmark tool

### Build Targets
```bash
# Run benchmark
zig build bench-compare

# Run with profiling
valgrind --tool=callgrind $VJ_ARTIFACT_ROOT/bin/bench_llstar_vs_recursive

# View profile
kcachegrind callgrind.out.XXX
```

---

## Success Metrics

| Day | Target Slowdown | Expected Total (LL*) | Actions |
|-----|----------------|---------------------|---------|
| Mon | <10x | ~900ms | Profile + disable memo |
| Tue | <5x | ~450ms | Token optimization |
| Wed | <2x | ~180ms | DFA implementation ✅ |
| Thu | <1.5x | ~134ms | DFA completion |
| Fri | <1.2x | ~107ms | Final tuning 🎯 |

**Current**: 118.97x (10617ms)  
**Target**: <2x (178ms)  
**Stretch**: <1.2x (107ms)

---

**Last Updated**: 2026-02-02  
**Next Review**: 2026-02-03 (Monday standup)
