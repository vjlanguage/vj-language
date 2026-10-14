# LL(*) Grammar Bug #6: Parse Failures on Valid Programs

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: February 1, 2026
**Status**: ✅ RESOLVED (See [LLSTAR_BUG_6_FIX.md](llstar-bug-6-fix.md))
**Severity**: High (was CRITICAL)

## Summary

~~The LL(*) parser fails to parse valid VJ programs that the recursive descent parser handles correctly. All test cases in the benchmark return "No alternative matched" errors, despite using complete valid VJ program syntax.~~

**RESOLUTION**: This was NOT a grammar completeness issue. The problem was spurious error reporting during normal backtracking operations. Fixed by suppressing error messages when in speculation mode. See [LLSTAR_BUG_6_FIX.md](llstar-bug-6-fix.md) for full details.

## Evidence

### Working Recursive Descent
```bash
$ $VJ_ARTIFACT_ROOT/bin/vj examples/tutorial/01HelloWorld.vj
[✓] Parsed successfully (1 declarations)
```

### Failing LL(*) Benchmark
```bash
$ zig build bench-compare
Parse error: No alternative matched
  [WARNING] LL(*): 0/3000 successful  # Simple Variable test
  [WARNING] LL(*): 0/2000 successful  # Multiple Statements test
... (all 7 test cases fail 100%)
```

### Test Cases Failing
All test cases use complete valid VJ syntax:
```vj
func main() {
    let x = 42;
}
```

## Root Cause Analysis

### Hypothesis 1: Grammar Definition Incomplete
The LL(*) grammar may not fully implement all VJ language constructs. While the recursive descent parser uses hand-coded parsing logic that handles the full language, the LL(*) grammar definitions may be missing:

1. **Block statements** - `RULE_BLOCK` may not be fully implemented
2. **Let declarations** - `RULE_VAR_DECL` inside blocks
3. **Expression statements** - Expression handling in statements
4. **Parameter lists** - Empty `()` for parameterless functions

### Hypothesis 2: Lexer Token Mismatch
The lexer may tokenize differently between parsers. Need to verify:
- `func` vs `fn` keyword handling
- Newline/whitespace handling
- Block delimiter matching `{}`
- Semicolon requirements

### Hypothesis 3: Action Function Issues
Grammar action functions (`action_build_*`) may not be constructing AST correctly:
- `action_build_program` - Collecting statements
- `action_build_func_decl` - Building function declarations
- `action_build_var_decl` - Building variable declarations
- `action_build_block` - Building block statements

## Investigation Steps

### ✅ Fixed TOKEN_KW_FN → TOKEN_KW_FUNC
Changed grammar to use `TOKEN_KW_FUNC` instead of `TOKEN_KW_FN` to match examples.
**Result**: Still fails - not the root cause.

### ⏳ TODO: Test Minimal Cases
Create absolute minimum test cases:
```c
// Test 1: Empty program
const char* test1 = "";  // Should parse as empty statement list

// Test 2: Single empty function
const char* test2 = "func main() { }";

// Test 3: Single variable
const char* test3 = "let x = 42;";
```

### ⏳ TODO: Debug LL(*) Parsing Step-by-Step
Add detailed logging to track:
1. Which rule is being parsed
2. Which alternative is being tried
3. What tokens are being matched
4. Where prediction fails
5. What token caused "No alternative matched"

### ⏳ TODO: Compare Lexer Output
Compare token streams between parsers:
```c
// Recursive Descent
Lexer lexer1;
lexer_init(&lexer1, "func main() { }");
// Print all tokens...

// LL(*)
LLStarParser* parser = llstar_parser_create("func main() { }", arena);
// Print all tokens...
```

### ⏳ TODO: Verify Grammar Rules Exist
Check all referenced rules are implemented:
- `RULE_PROGRAM` ✅ (exists)
- `RULE_STATEMENT` ✅ (exists)
- `RULE_FUNC_DECL` ✅ (exists)
- `RULE_BLOCK` ❓ (needs verification)
- `RULE_VAR_DECL` ✅ (exists)
- `RULE_PARAM_LIST` ❓ (needs verification)
- `RULE_IDENTIFIER` ❓ (needs verification)

## Impact

**Critical blocker for Phase 6.2**:
- Cannot measure LL(*) vs RD performance
- Cannot identify optimization targets
- Cannot proceed with DFA-based prediction
- Production readiness questionable

**Test Results**:
- Unit tests: ~80% pass (but may not test full programs)
- Integration tests: 0% pass for complete programs
- Examples: Work with RD parser, fail with LL(*) parser

## Temporary Workaround

Until fixed, use alternative performance profiling:
1. **Profile RD parser** on examples to establish baseline
2. **Profile LL(*) parser** on individual rules (not full programs)
3. **Focus on unit-level performance** instead of end-to-end

## Next Actions

1. **HIGH PRIORITY**: Create minimal failing test case
2. **HIGH PRIORITY**: Add debug logging to LL(*) parser to see where it fails
3. **MEDIUM**: Verify all grammar rules are fully implemented
4. **MEDIUM**: Compare lexer token streams between parsers
5. **LOW**: Review all grammar action functions

## Related Files

- benchmarks/bench_llstar_vs_recursive.c (unavailable retained target: `../../benchmarks/bench_llstar_vs_recursive.c`) - Failing benchmark
- src/parser/llstar_parser.c (unavailable retained target: `../../src/parser/llstar_parser.c`) - LL(*) parser implementation
- src/parser/vj_grammar_decls.c (unavailable retained target: `../../src/parser/vj_grammar_decls.c`) - Grammar declarations
- src/parser/vj_grammar_core.c (unavailable retained target: `../../src/parser/vj_grammar_core.c`) - Core grammar rules
- [docs/bugs/LLSTAR_BUG_FIXES.md](llstar-bug-fixes.md) - Previous bug fixes

## Notes

This is the **6th critical bug** discovered in the LL(*) parser implementation. While the previous 5 bugs were successfully fixed, this one is more fundamental - it suggests the grammar definitions may not be complete enough to handle real VJ programs yet.

The fact that unit tests pass ~80% but integration tests fail 100% suggests:
- Unit tests may be testing individual rules in isolation
- Full program parsing requires interaction between many rules
- The grammar may work for fragments but not complete programs
- There may be issues with rule composition or action functions

**Recommendation**: Before investing more time in fixing this bug, consider:
1. Is the LL(*) grammar complete enough for production?
2. Should we focus on completing the grammar before optimizing?
3. Can we ship with RD parser and LL(*) as experimental feature?
