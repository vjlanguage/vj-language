# Lambda Expression Implementation Status

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Historical archive only. This document preserves pre-GA implementation context, including historical VJ `snake_case` snippet names, and is not current VJ naming guidance. Use `docs/project/RELEASE.md` for Stage 9 release truth and `docs/standards/vj-style-guide.md` for the current VJ naming contract.

## Current State: 85% Complete

### What Works ✅
1. **Parsing**: Lambdas parse in all contexts
   - Single parameter: `(x) => expr`
   - Multi-parameter: `(x, y) => expr`
   - No parameter: `() => expr`
   - Block body: `() => { stmts }`
   - Expression body: `(x) => x + 1`

2. **Type Annotation**: Function parameter types work
   - `func apply(f: func(i32) -> i32, x: i32) -> i32`
   - Function types parse correctly

3. **Semantic Analysis**: Basic lambda analysis exists
   - Lambda capture tracking
   - Basic type checking

### What's Missing ❌ (15%)

#### 1. Lambda Parameter Type Inference
**Issue**: When lambda is passed as argument, parameter types aren't inferred from function signature

**Example**:
```vj
func map(arr: i32[], f: func(i32) -> i32) -> i32[] { ... }

let result = map(arr, (x) => x + 1);  // ERROR: Can't infer x is i32
```

**Fix needed**: When analyzing lambda arguments, propagate expected function type to lambda to infer parameter types

**Location**: `src/semantic/semantic_analyzer.c` - `semantic_analyze_lambda()`

---

#### 2. Lambda Call Through Variables
**Issue**: Lambda values stored in variables aren't callable

**Example**:
```vj
let f = (x) => x + 1;
let result = f(5);  // ERROR: Expression is not callable
```

**Fix needed**: Properly handle calling lambda-typed variables in expression evaluation

**Location**: `src/semantic/semantic_analyzer.c` - `semantic_resolve_expr_types()` for call expressions

---

#### 3. Lambda Return Type Inference
**Issue**: Lambda return types not inferred from body expression

**Example**:
```vj
let f = (x) => x * 2;  // Return type should be inferred as i32
```

**Fix needed**: Analyze lambda body and infer return type

**Location**: `src/semantic/semantic_analyzer.c` - type checking phase

---

#### 4. Implicit Return Values
**Issue**: Functions with lambda returns don't work without explicit `return`

**Example**:
```vj
func make_adder(n: i32) -> func(i32) -> i32 {
    (x) => x + n  // Should work without explicit return
}
```

**Fix needed**: Allow implicit returns for expression-only function bodies

**Location**: `src/semantic/semantic_analyzer.c` - function body validation

---

#### 5. Advanced Lambda Contexts
Currently missing implementation for:
- Lambdas as event handlers (callbacks)
- Lambdas in higher-order operations (`map`, `filter`, `reduce`)
- Lambdas in collection initializers
- Lambdas in trait/interface method implementations

**Fix needed**: Example implementations and library support

**Location**: `examples/advanced/` - comprehensive examples

---

## Implementation Priority

1. **High**: Lambda parameter type inference (fixes most errors)
2. **High**: Lambda call through variables (essential feature)
3. **Medium**: Lambda return type inference (code cleanup)
4. **Medium**: Implicit returns (syntax improvement)
5. **Low**: Advanced examples (documentation)

## Test Results

### Current: 12/12 Parsing Tests Pass ✅
- All lambda parsing contexts work
- Advanced parsing contexts (currying, nested, etc.) verified

### Current: Implementation Gaps
- Type checking for lambda parameters: FAILING
- Type checking for lambda variables: FAILING
- Lambda invocation: FAILING
- Type inference: PARTIAL

## Next Steps

1. **Fix lambda parameter type inference**
   - When lambda passed as argument, use expected function type
   - Update `semantic_analyze_lambda()` to accept expected type

2. **Fix lambda call through variables**
   - In `expr_parse_call()`, check if callee is lambda-typed variable
   - Generate proper call with captured variables

3. **Test results with working examples**
   - Create basic examples that only use working features
   - Document limitations in examples

## Files to Modify

- `src/semantic/semantic_analyzer.c` (3-4 functions)
- `src/semantic/type_checker.c` (call expression handling)
- `src/semantic/type.c` (lambda type utilities)
- `include/vj/semantic_analyzer.hpp` (function signature updates)

---

## Completion Estimate

- **Parameter type inference**: 2-3 hours
- **Lambda variable calls**: 2-3 hours
- **Return type inference**: 1-2 hours
- **Testing & examples**: 1-2 hours

**Total remaining**: ~6-10 hours of focused work to reach 100%
