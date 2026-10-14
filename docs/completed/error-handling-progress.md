# Error Handling Implementation Progress

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Date: 2026-01-29

### 🎯 Goal
Implement error handling features to support Result/Option types and advanced pattern matching.

---

## ✅ Completed Features

### 1. **Guard Pattern IR Generation** ✅ COMPLETE
**Files Modified**: `src/ir/ir_builder.c`

Added support for guard patterns in match expressions:
- Pattern matching with conditions: `Some(n) if n > 0 => ...`
- Guard blocks created in IR for testing conditions
- Works with all pattern types (wildcard, identifier, variant, literal)
- Proper control flow: test pattern → test guard → execute arm

**Implementation**:
- Extract guard condition from `PATTERN_GUARD` wrapper
- Create separate guard test block after pattern match succeeds
- Branch to arm if guard passes, next test if guard fails
- Guards work on wildcards, identifiers, variants, and literals

**Test**: `examples/tutorial/11GuardPatternsTest.vj` ✅ PASSING

### 2. **Enum Variants with Tuple Data Parsing** ✅ COMPLETE
**Files Modified**: `src/parser/statement.c`

Parser now correctly parses enum variants with associated data:
- Tuple variants: `NotFound(string)`, `Some(int)`, `Err(Error)`
- Multiple fields: `Color(int, int, int)`
- Struct variants still TODO (separate implementation)

**Implementation**:
- Parse tuple types in parentheses after variant name
- Store type expressions in `ASTEnumVariant.tuple_types`
- Track type count in `tuple_type_count`
- Set `has_data = true` for variants with payloads

**Test**: `examples/tests/12EnumWithDataTest.vj` ✅ PASSING (parser only)

---

## ⏳ In Progress

### 3. **Enum Variant Construction & Destructuring** 🚧 NEXT
**Status**: Parser complete, IR generation needed

Need to implement:
- **Construction**: `Result::Err(error)` creates tagged union value
- **Destructuring**: Pattern matching extracts payload from variants
- **Runtime**: Tagged union memory layout (discriminant + union of payloads)

**Required IR Operations**:
```c
IR_ENUM_CONSTRUCT  // Create enum with payload: Result::Ok(42)
IR_ENUM_EXTRACT    // Extract field from enum: match Ok(x) => use x
IR_ENUM_DISCRIMINANT // Get variant index (already working)
```

**Memory Layout**:
```c
struct EnumValue {
    int64_t discriminant;  // Which variant (0, 1, 2...)
    union {
        void* ptr;         // For reference types
        int64_t i;         // For int/bool
        double f;          // For float
        uint8_t data[24];  // Inline storage for small types
    } payload;
};
```

---

## 📋 TODO (Ordered by Dependency)

### Phase 1: Complete Enum Data Variants
4. **Enum Variant IR Construction** - Create variants with payloads
5. **Pattern Binding in Match** - Extract bound variables from patterns
6. **Runtime Tagged Union** - Memory representation for enum values

### Phase 2: Type System Additions
7. ~~**Type Aliases** - `type Result<T> = ...`~~ ✅ DONE (src/parser/statement.c, src/semantic/semantic_analyzer.c, src/semantic/type.c)
8. ~~**Generic Type Instantiation** - Monomorphization or erasure~~ ✅ DONE (src/codegen/monomorph.c - 960 lines)
9. **Builtin Result/Option Types** - Standard library enum definitions

### Phase 3: Error Handling Operators
10. **? Operator Parsing** - Recognize `expr?` as error propagation
11. **? Operator IR** - Desugar to match/early return
12. **Result/Option Methods** - `.unwrap()`, `.map()`, `.and_then()`, etc.

### Phase 4: Standard Library
13. **String Methods** - `.starts_with()`, `.parse_int()`, etc.
14. **Collection Methods** - `.push()`, `.map()`, `.collect()`

---

## 📊 Feature Status Matrix

| Feature | Parser | Semantic | IR | Runtime | Status |
|---------|--------|----------|----|---------| -------|
| Simple enums | ✅ | ✅ | ✅ | ✅ | **COMPLETE** |
| Enum discriminants | ✅ | ✅ | ✅ | ✅ | **COMPLETE** |
| Match expressions | ✅ | ✅ | ✅ | ✅ | **COMPLETE** |
| Guard patterns | ✅ | ✅ | ✅ | ✅ | **COMPLETE** |
| Enum tuple variants (parse) | ✅ | ⚠️ | ❌ | ❌ | **PARSING ONLY** |
| Enum struct variants | ⚠️ | ❌ | ❌ | ❌ | **SKIPPED** |
| Type aliases | ✅ | ✅ | ✅ | ✅ | **COMPLETE** |
| Generic types | ✅ | ✅ | ✅ | ✅ | **COMPLETE** (monomorph.c) |
| ? operator | ❌ | ❌ | ❌ | ❌ | **NOT STARTED** |
| Result<T,E> type | ❌ | ❌ | ❌ | ❌ | **NOT STARTED** |
| Option<T> type | ❌ | ❌ | ❌ | ❌ | **NOT STARTED** |

---

## 🔧 Implementation Strategy

### Current Focus: Enum Data Variants IR

**Next Steps**:
1. Add IR opcodes for enum construction/extraction
2. Modify `translate_member_expr()` to handle variant construction
3. Extend `translate_match_expr()` to bind pattern variables
4. Update value representation to support tagged unions
5. Test with simple Result-like enum

**Example to Support**:
```vj
enum Result {
    Ok(int),
    Err(string)
}

let r = Result::Ok(42)  // ← Needs IR_ENUM_CONSTRUCT
match r {
    Result::Ok(value) => println(str(value)),  // ← Needs binding
    Result::Err(msg) => println(msg)
}
```

---

## 📝 Notes

- **Guard patterns** now generate correct IR but need boolean expressions from guards to actually test
- **Enum parsing** is complete but semantic validation of tuple types is minimal
- **Memory representation** decision needed: stack allocation vs heap for large payloads
- **Generic instantiation** strategy needed before Result<T,E> can work
- **Method call syntax** needs resolution (UFCS vs true methods)

---

## 🎉 Summary

**This Session**:
- ✅ Implemented guard pattern IR generation (match expressions with conditions)
- ✅ Implemented enum tuple variant parsing (NotFound(string), Some(int), etc.)
- ✅ All tests passing for implemented features

**Remaining for Full Error Handling**:
- Enum variant construction/destructuring (critical path)
- Type aliases
- Result/Option standard types
- ? operator
- Standard library methods

**Estimated Completion**: 
- Basic error handling (Result/Option with match): ~3-4 more sessions
- Full feature set (?, methods, stdlib): ~6-8 sessions
