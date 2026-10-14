# Phase 6.3: Production Deployment & Optimization Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../../../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../../../../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: February 2, 2026  
**Status**: 🚀 READY TO START  
**Dependencies**: Phase 6.2 Complete ✅  
**Priority**: HIGH - Critical path to production

---

## Executive Summary

Phase 6.3 focuses on **optimizing the LL(*) parser for production deployment**. Based on Phase 6.2 benchmarking, the parser is functionally complete but needs significant performance improvements before becoming the default parser.

**Current Performance**: 119.8x slower than recursive descent  
**Target Performance**: <2x slower (MVP acceptance threshold)  
**Stretch Goal**: <1.5x slower (production quality)

---

## Performance Gap Analysis

### Current State
- ✅ Functionality: 100% success rate
- ❌ Performance: 119.8x slower than baseline
- ⚠️ Memory: ~200% overhead (estimated)

### Root Causes (from benchmarking)
1. **Backtracking overhead** (40%): Trying alternatives sequentially
2. **Memoization overhead** (30%): Hash lookups on every rule
3. **Token history management** (20%): 32-token ringbuffer operations
4. **Grammar navigation** (10%): Indirect calls and element iteration

---

## Phase 6.3 Tasks

### Task 1: DFA-Based Prediction for Hot Paths (Priority: CRITICAL)

**Objective**: Eliminate backtracking for deterministic choices using pre-computed DFA states.

**Estimated Impact**: 50-70% speedup

**Subtasks**:
1. ✅ Add DFA framework to `llstar_parser.c` (Phase 6.2)
2. Profile top 5 most-invoked grammar rules
3. Build DFA states for identified hot-path rules
4. Integrate DFA prediction into `llstar_predict_alternative()`
5. Benchmark improvements

**Target Rules** (estimated based on grammar frequency):
- `statement` - Hub for all statement types
- `expression` - Expression parsing entry point
- `primary_expr` - Literal/identifier/parentheses
- `var_decl` - Variable declarations
- `type_annotation` - Type specifications

**Implementation Files**:
- `src/parser/llstar_parser.c` - Integrate DFA prediction
- `src/parser/lookahead_dfa.c` - DFA construction
- `include/vj/llstar_parser.hpp` - DFA state cache

**Success Criteria**:
- [ ] Top 5 rules use DFA prediction
- [ ] Backtrack count reduced by >60%
- [ ] Overall performance improvement >50%

---

### Task 2: Selective Memoization (Priority: HIGH)

**Objective**: Only memoize expensive rules to reduce hash table overhead.

**Estimated Impact**: 20-30% speedup

**Subtasks**:
1. Analyze memoization statistics (from Phase 6.2 tracking)
2. Identify rules with low hit rates (<40%)
3. Implement selective memoization policy
4. Add `memo_worthy` flag to grammar rules
5. Update `llstar_memo_lookup()` to respect policy
6. Benchmark improvements

**Memoization Policy** (adaptive):
- **Always memoize**: Rules with >3 alternatives
- **Never memoize**: Simple token matches
- **Conditional**: Rules based on runtime statistics (adaptive threshold)

**Implementation Files**:
- `src/parser/llstar_parser.c` - Selective memoization logic
- `src/parser/memo_table.c` - Policy enforcement
- `include/vj/grammar.hpp` - Add `memo_worthy` field

**Success Criteria**:
- [ ] Memoization overhead reduced by 50%
- [ ] Hit rate improved (>50% for memoized rules)
- [ ] Overall performance improvement >20%

---

### Task 3: Token History Optimization (Priority: MEDIUM)

**Objective**: Reduce token history overhead based on actual lookahead usage.

**Estimated Impact**: 10-15% speedup

**Subtasks**:
1. Analyze max lookahead statistics (currently 0 in simple cases)
2. Reduce history size from 32 to 16 tokens
3. Implement lazy copy-on-write for token history
4. Profile memory allocations during mark/rewind
5. Benchmark improvements

**Implementation Files**:
- `src/parser/llstar_parser.c` - History size constant
- `src/parser/token_stream.c` - Copy-on-write implementation
- `include/vj/llstar_parser.hpp` - TOKEN_HISTORY_SIZE constant

**Success Criteria**:
- [ ] History size reduced to 16 (or adaptive)
- [ ] Copy operations reduced by >50%
- [ ] Overall performance improvement >10%

---

### Task 4: Fast Path for Simple Rules (Priority: MEDIUM)

**Objective**: Bypass grammar lookup for deterministic single-token rules.

**Estimated Impact**: 15-20% speedup

**Subtasks**:
1. Identify simple rules (single token, no alternatives)
2. Generate fast-path functions for common patterns
3. Add inline dispatch in `llstar_parse_with_rule()`
4. Eliminate speculation mode for deterministic rules
5. Benchmark improvements

**Fast-Path Candidates**:
- Literal values (numbers, strings, booleans)
- Simple identifiers
- Keywords (true, false, null)
- Single-token statements (break, continue)

**Implementation Files**:
- `src/parser/llstar_parser.c` - Fast-path dispatch
- `src/parser/vj_grammar_actions.c` - Optimized action functions

**Success Criteria**:
- [ ] Fast path for >10 common patterns
- [ ] Grammar lookup overhead reduced >30%
- [ ] Overall performance improvement >15%

---

### Task 5: Hot-Path Profiling (Priority: CRITICAL)

**Objective**: Identify actual bottlenecks with real-world VJ code.

**Subtasks**:
1. ~~Create profiling tool (`tools/profile_llstar.c`)~~ ✅ Done (Phase 6.2)
2. Fix grammar initialization bug causing profiler crash
3. Profile VJ standard library code
4. Profile large example programs (>500 lines)
5. Generate hotspot report (functions, rules, decisions)
6. Prioritize optimizations based on data

**Test Cases**:
- VJ standard library (JSON, HTTP, etc.)
- All example programs (basic + advanced)
- Synthetic stress tests (deeply nested, highly ambiguous)

**Implementation Files**:
- `tools/profile_llstar.c` - Fix and enhance profiler
- `docs/plan/refactor/current-20260131/HOTSPOT_REPORT.md` - Results

**Success Criteria**:
- [ ] Profiler runs successfully on stdlib code
- [ ] Top 10 bottleneck rules identified
- [ ] Optimization priorities ranked by impact

---

### Task 6: Integration Testing (Priority: HIGH)

**Objective**: Validate LL(*) parser with full compiler pipeline.

**Subtasks**:
1. Run all existing tests with LL(*) as default parser
2. Parse all example programs (basic + advanced)
3. Parse VJ standard library source code
4. Test error recovery on invalid code
5. Validate AST correctness vs recursive descent
6. Performance regression testing

**Test Coverage**:
- ✅ Unit tests (15/15 LL(*) tests passing)
- ✅ Parser bridge tests (14/14 passing)
- 🔜 Integration tests (semantic, IR, codegen)
- 🔜 End-to-end tests (compile + run)
- 🔜 Error recovery tests

**Implementation Files**:
- `tests/integration/` - New integration test suite
- `tests/e2e/` - End-to-end compilation tests

**Success Criteria**:
- [ ] All tests pass with LL(*) parser
- [ ] No AST differences vs recursive descent
- [ ] All examples compile and run correctly

---

### Task 7: Make LL(*) the Default Parser (Priority: HIGH)

**Objective**: Switch default parser from recursive descent to LL(*).

**Prerequisites**:
- [ ] Performance within 2x of recursive descent
- [ ] All integration tests passing
- [ ] Error recovery working reliably

**Subtasks**:
1. Update `parser_bridge.c` to default to LL(*)
2. Add command-line flag `--parser=rd` for fallback
3. Update documentation (README, language reference)
4. Add deprecation notice for recursive descent
5. Create migration guide for users

**Implementation Files**:
- `src/parser/parser_bridge.c` - Change default
- `src/main.c` - Add command-line flag
- `docs/MIGRATION.md` - Migration guide

**Success Criteria**:
- [ ] LL(*) is default parser
- [ ] Recursive descent available via flag
- [ ] Documentation updated

---

## Optimization Strategy

### Phased Approach

**Phase 6.3A: Critical Path** (2-3 days)
1. Hot-path profiling (Task 5)
2. DFA-based prediction (Task 1)
3. Selective memoization (Task 2)
4. **Target**: 3-5x slowdown (from 120x)

**Phase 6.3B: Additional Optimizations** (2-3 days)
1. Token history optimization (Task 3)
2. Fast-path for simple rules (Task 4)
3. **Target**: 1.5-2x slowdown (production quality)

**Phase 6.3C: Validation & Deployment** (1-2 days)
1. Integration testing (Task 6)
2. Make LL(*) default (Task 7)
3. **Target**: Production deployment

**Total Estimated Time**: 5-8 days

---

## Risk Assessment

### High-Risk Areas

1. **Performance Gap Too Large**
   - Risk: Optimizations don't achieve 2x target
   - Mitigation: Hybrid approach (LL(*) for complex features only)
   - Fallback: Keep recursive descent as default, LL(*) opt-in

2. **Regression in Functionality**
   - Risk: Optimizations introduce bugs
   - Mitigation: Comprehensive test suite, gradual rollout
   - Fallback: Revert optimizations, keep functional baseline

3. **Memory Usage Explosion**
   - Risk: DFA construction consumes excessive memory
   - Mitigation: Lazy DFA construction, LRU cache
   - Fallback: Selective DFA (only for hot paths)

### Medium-Risk Areas

1. **Integration Test Failures**
   - Risk: LL(*) produces different AST than RD
   - Mitigation: Extensive AST comparison testing
   - Fallback: Fix discrepancies, align parsers

2. **Complex Grammar Rules**
   - Risk: Some rules too complex for DFA prediction
   - Mitigation: Fallback to backtracking for complex rules
   - Fallback: Maintain backtracking path

---

## Success Criteria

### Mandatory (MVP)
- [ ] Performance within 2x of recursive descent
- [ ] All tests passing (unit, integration, e2e)
- [ ] All examples compile correctly
- [ ] Error recovery functional

### Stretch Goals
- [ ] Performance within 1.5x of recursive descent
- [ ] Memory overhead <50%
- [ ] Memoization hit rate >50%
- [ ] DFA coverage >60% of decisions

---

## Deliverables

### Code
- [ ] Optimized `llstar_parser.c` with DFA prediction
- [ ] Updated `memo_table.c` with selective memoization
- [ ] Enhanced profiling tools
- [ ] Integration test suite

### Documentation
- [ ] `PHASE_6_3_SUMMARY.md` - Completion summary
- [ ] `HOTSPOT_REPORT.md` - Profiling results
- [ ] `OPTIMIZATION_GUIDE.md` - Techniques used
- [ ] `MIGRATION.md` - User migration guide

### Benchmarks
- [ ] Updated performance comparison
- [ ] Memory usage report
- [ ] Optimization impact breakdown

---

## Next Steps

**Immediate Actions**:
1. ✅ Create Phase 6.3 plan (this document)
2. 🔜 Fix grammar bug in profiler tool
3. 🔜 Run profiler on VJ standard library
4. 🔜 Begin DFA-based prediction implementation

**Owner**: VJ Language Development Team  
**Timeline**: Start 2026-02-02, Complete by 2026-02-10  
**Status**: 🚀 READY TO START

---

**Document Version**: 1.0  
**Last Updated**: 2026-02-02  
**Next Review**: Upon Phase 6.3 completion
