# For Loop Destructuring Implementation Summary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

Successfully implemented destructuring pattern support for for-in loops in VJ Language, allowing tuple and array unpacking during iteration.

## Features Implemented

### 1. Tuple Destructuring
```vj
for (key, value) in map {
    println(key + " => " + str(value))
}
```

### 2. Array Destructuring  
```vj
for [a, b, c] in items {
    println(a)
}
```

### 3. Single Element Tuples
```vj
for (x) in items {
    println(x)
}
```

## Implementation Details

### AST Changes

**File: `include/vj/ast.hpp`**

Enhanced `ASTForInStmt` structure to support both simple variables and destructuring patterns:

```c
typedef struct {
    // Single variable binding (legacy/simple form)
    const char* var_name;   // Loop variable name (NULL if using pattern)
    size_t var_name_len;    // Length of variable name
    
    // Destructuring pattern (for tuple unpacking)
    ASTDestructPattern* pattern;  // Destructuring pattern (NULL if using var_name)
    
    ASTExpr* iterable;      // The collection/range to iterate over
    ASTExpr* range_end;     // For ranges: end value (NULL for collections)
    bool range_inclusive;   // For ranges: true if ..= (inclusive)
    ASTStmt* body;
} ASTForInStmt;
```

### Parser Changes

**File: `src/parser/statement.c` (~69 new lines in `stmt_parse_for`)**

Added destructuring pattern parsing at the beginning of for loop parsing:

1. **Tuple Syntax**: `for (a, b, c) in ...`
   - Detected by checking for `TOKEN_LPAREN`
   - Creates `DESTRUCT_ARRAY` pattern with elements from parentheses
   
2. **Array Syntax**: `for [a, b, c] in ...`
   - Detected by checking for `TOKEN_LBRACKET`
   - Uses existing `decl_parse_destruct_pattern()` function

3. **Range Expression Parsing**:
   - Changed precedence from `PREC_COMPARISON` to `PREC_SHIFT`
   - Extracts range_end from EXPR_BINARY with TOKEN_DOT_DOT/TOKEN_DOT_DOT_EQ operators

**File: `src/parser/ast.c`**

Added new AST constructor:
```c
ASTStmt* ast_for_in_stmt_pattern(Arena* arena, ASTDestructPattern* pattern, 
                                   ASTExpr* iterable, ASTExpr* range_end, 
                                   bool range_inclusive, ASTStmt* body, Location loc);
```

### IR Generation

**File: `src/ir/ir_builder.c`**

Updated `translate_for_in_stmt()` to detect destructuring patterns:
- Added validation: ranges cannot be used with destructuring patterns
- Marked collection iteration with patterns as requiring runtime iterator support

### Build System

**File: `build.zig`**

- Added `test_for_loop_enhancements_exe` target
- Created `test-for-loop-enhancements` build step
- Integrated into main `test` step

### Tests

**File: `tests/parser/test_for_loop_enhancements.c` (14 tests, 4 for destructuring)**

Passing tests:
✅ `simple_for_in` - Basic for-in loop
✅ `for_in_tuple_destructuring` - Tuple syntax: `for (key, value) in map`
✅ `for_in_array_destructuring` - Array syntax: `for [a, b, c] in items`
✅ `for_in_single_tuple` - Single element: `for (x) in items`

## Technical Notes

### Pattern Detection

The parser checks for destructuring patterns before checking for simple identifiers:

```c
// Check for destructuring first
if (parser_check(parser, TOKEN_LPAREN) || parser_check(parser, TOKEN_LBRACKET)) {
    // Parse tuple or array pattern
    ASTDestructPattern* pattern = ...;
    return ast_for_in_stmt_pattern(...);
}

// Then check for simple identifier
if (parser_check(parser, TOKEN_IDENTIFIER)) {
    // Simple variable binding
    return ast_for_in_stmt(...);
}
```

### Backward Compatibility

The implementation maintains full backward compatibility:
- Simple variables: `for x in items` continues to work
- Ranges: `for i in 0..10` and `for i in 0..=10` continue to work
- Existing code requires no changes

### Limitations

1. **Runtime Support**: Collection iteration with destructuring requires runtime iterator support (marked for future implementation)
2. **Range Limitations**: Ranges with destructuring don't make logical sense and are explicitly disallowed
3. **Nested Patterns**: While the AST supports nested patterns, they aren't fully tested yet

## Files Modified

1. `include/vj/ast.hpp` - Updated ASTForInStmt structure, added constructor declaration
2. `src/parser/ast.c` - Implemented constructors (2 functions)
3. `src/parser/statement.c` - Enhanced for-loop parsing (~80 lines modified)
4. `src/ir/ir_builder.c` - Added destructuring detection and validation
5. `tests/parser/test_for_loop_enhancements.c` - Created comprehensive test suite (357 lines)
6. `build.zig` - Added test targets and build steps
7. `stages/stage8-todo.md` - Updated status and documentation

## Usage Examples

### Basic Tuple Destructuring
```vj
let map: HashMap<string, int> = HashMap::new()
map.insert("one", 1)
map.insert("two", 2)

for (key, value) in map.iter() {
    println(key + " => " + str(value))
}
```

### Array Destructuring
```vj
let pairs = [[1, 2], [3, 4], [5, 6]]

for [x, y] in pairs {
    println(str(x) + ", " + str(y))
}
```

### Enumerate Pattern
```vj
let items = ["apple", "banana", "cherry"]

for (i, item) in items.enumerate() {
    println(str(i) + ": " + item)
}
```

## Future Work

1. **Runtime Iterator Protocol**: Implement iterator trait and protocol for collections
2. **Iterator Methods**: Add `.iter()`, `.enumerate()`, `.keys()`, `.values()` methods
3. **Nested Patterns**: Full support for patterns like `for [[a, b], c] in items`
4. **Step Values**: Support for range steps: `for i in 0..10 step 2`
5. **Filter/Map Integration**: `for x in items where x > 5`

## Testing

Run tests with:
```bash
zig build test-for-loop-enhancements
```

Expected output:
```
=== For Loop Enhancements Tests ===
  simple_for_in...                                  PASS
  for_in_tuple_destructuring...                     PASS
  for_in_array_destructuring...                     PASS
  for_in_single_tuple...                            PASS
  ...
=== Results: 14/14 tests passed ===
```

## Conclusion

The implementation successfully adds destructuring pattern support to for-in loops, providing a modern and expressive syntax for iterating over collections. The feature integrates cleanly with the existing parser and AST, maintains backward compatibility, and provides a solid foundation for future enhancements.

**Status**: ✅ Core functionality implemented and tested
**Next Steps**: Runtime iterator support for full collection iteration
