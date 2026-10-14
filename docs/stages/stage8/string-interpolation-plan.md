# String Interpolation Implementation Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical stage record.** This document preserves pre-C++20-convergence planning and evidence. It does not define current source paths, grammar status, product priority, or release scope; use the current product and grammar authorities instead.

## Overview
Implement string interpolation syntax `"Hello ${name}"` to allow embedding expressions in string literals.

## Syntax Design

```vj
// Basic interpolation
let name = "World";
let msg = "Hello ${name}!";  // "Hello World!"

// Expression interpolation
let x = 10;
let y = 20;
let result = "Sum: ${x + y}";  // "Sum: 30"

// Nested interpolation
let template = "Result: ${ compute(${x}) }";

// Method calls
let user = User { name: "Alice" };
let greeting = "Hello, ${user.name}!";

// Complex expressions
let formatted = "Value: ${x * 2 + y / 2}";
```

## Implementation Steps

### 1. Lexer Modifications

**File**: `src/lexer/lexer.c`

**Current State**: Tokens defined but not used
- `TOKEN_STRING_PART` - String fragment between interpolations
- `TOKEN_INTERP_START` - `${` marker
- `TOKEN_INTERP_END` - `}` marker

**Required Changes**:
```c
// In lexer_scan_string():
// When we see '${' inside a string:
// 1. Emit TOKEN_STRING_PART for text before ${
// 2. Emit TOKEN_INTERP_START
// 3. Switch to expression mode
// 4. When we see '}', emit TOKEN_INTERP_END
// 5. Continue scanning string
// 6. Emit TOKEN_STRING when string closes

typedef struct {
    bool in_interpolation;
    int brace_depth;
} InterpolationState;
```

### 2. AST Modifications

**File**: `include/vj/ast.hpp`

```c
/**
 * @brief String interpolation expression
 * Represents: "prefix${expr1}infix${expr2}suffix"
 */
typedef struct {
    const char** parts;      // String fragments ["prefix", "infix", "suffix"]
    size_t part_count;       // 3 in above example
    ASTExpr** expressions;   // Interpolated expressions [expr1, expr2]
    size_t expr_count;       // 2 in above example
} ASTStringInterp;

// Add to ASTExpr union:
typedef struct ASTExpr {
    ASTExprType type;
    Location location;
    union {
        // ... existing ...
        ASTStringInterp string_interp;
    } as;
} ASTExpr;

// Add to ASTExprType enum:
EXPR_STRING_INTERP,
```

**File**: `src/parser/ast.c`

```c
ASTExpr* ast_string_interp(Arena* arena, const char** parts, size_t part_count,
                           ASTExpr** expressions, size_t expr_count,
                           Location loc) {
    ASTExpr* expr = ALLOC_NODE(arena, ASTExpr);
    if (!expr) return NULL;
    
    expr->type = EXPR_STRING_INTERP;
    expr->location = loc;
    expr->as.string_interp.parts = parts;
    expr->as.string_interp.part_count = part_count;
    expr->as.string_interp.expressions = expressions;
    expr->as.string_interp.expr_count = expr_count;
    
    return expr;
}
```

### 3. Parser Modifications

**File**: `src/parser/expression.c`

```c
/**
 * Parse string interpolation:
 * "prefix${expr}infix${expr}suffix"
 */
static ASTExpr* expr_parse_string_interpolation(Parser* parser) {
    Location start_loc = current_location(parser);
    
    // Collect string parts and expressions
    const char** parts = NULL;
    size_t part_count = 0;
    ASTExpr** expressions = NULL;
    size_t expr_count = 0;
    
    while (true) {
        // Expect a string part
        if (match(parser, TOKEN_STRING_PART)) {
            Token part_token = previous(parser);
            // Add string part to array
            part_count++;
            parts = arena_realloc(parser->arena, parts, part_count * sizeof(char*));
            parts[part_count - 1] = part_token.lexeme;
        }
        
        // Check for interpolation start
        if (match(parser, TOKEN_INTERP_START)) {
            // Parse the interpolated expression
            ASTExpr* expr = expr_parse(parser);
            if (!expr) {
                error_at_current(parser, "Expected expression in interpolation");
                return NULL;
            }
            
            // Add expression to array
            expr_count++;
            expressions = arena_realloc(parser->arena, expressions, 
                                       expr_count * sizeof(ASTExpr*));
            expressions[expr_count - 1] = expr;
            
            // Expect closing }
            if (!match(parser, TOKEN_INTERP_END)) {
                error_at_current(parser, "Expected '}' after interpolation");
                return NULL;
            }
            
            continue;
        }
        
        // If we see final STRING token, we're done
        if (match(parser, TOKEN_STRING)) {
            Token final_part = previous(parser);
            part_count++;
            parts = arena_realloc(parser->arena, parts, part_count * sizeof(char*));
            parts[part_count - 1] = final_part.lexeme;
            break;
        }
        
        break;
    }
    
    return ast_string_interp(parser->arena, parts, part_count,
                            expressions, expr_count, start_loc);
}

// Update expr_parse_primary() to detect interpolated strings:
static ASTExpr* expr_parse_primary(Parser* parser) {
    // ... existing cases ...
    
    if (check(parser, TOKEN_STRING_PART) || check(parser, TOKEN_INTERP_START)) {
        return expr_parse_string_interpolation(parser);
    }
    
    // ... rest ...
}
```

### 4. Semantic Analysis

**File**: `src/semantic/semantic_analyzer.c`

```c
static bool semantic_analyze_string_interp(SemanticAnalyzer* analyzer, 
                                           ASTExpr* expr) {
    ASTStringInterp* interp = &expr->as.string_interp;
    
    // Analyze each interpolated expression
    for (size_t i = 0; i < interp->expr_count; i++) {
        if (!semantic_analyze_expr(analyzer, interp->expressions[i])) {
            return false;
        }
        
        // Ensure expression has a type (will be converted to string)
        if (!interp->expressions[i]->resolved_type) {
            semantic_error(analyzer, expr->location,
                          "Expression in string interpolation has no type");
            return false;
        }
    }
    
    // Result type is always string
    expr->resolved_type = analyzer->string_type;
    return true;
}

// Add to semantic_analyze_expr() switch:
case EXPR_STRING_INTERP:
    return semantic_analyze_string_interp(analyzer, expr);
```

### 5. IR Generation

**File**: `src/ir/ir_builder.c`

```c
/**
 * Generate IR for string interpolation:
 * "prefix${expr1}infix${expr2}suffix"
 * 
 * Becomes:
 * 1. Allocate string buffer
 * 2. Append "prefix"
 * 3. Convert expr1 to string, append
 * 4. Append "infix"
 * 5. Convert expr2 to string, append
 * 6. Append "suffix"
 * 7. Return final string
 */
static IRValue* translate_string_interp(IRBuilder* builder, ASTExpr* expr) {
    ASTStringInterp* interp = &expr->as.string_interp;
    
    // Create string builder call
    IRValue* result = build_alloca(builder, builder->ptr_type, "str_builder");
    build_call(builder, "string_builder_new", 0, NULL, result);
    
    // Interleave parts and expressions
    size_t part_idx = 0;
    size_t expr_idx = 0;
    
    while (part_idx < interp->part_count || expr_idx < interp->expr_count) {
        // Append string part if available
        if (part_idx < interp->part_count) {
            IRValue* part_str = build_string_literal(builder, 
                                                     interp->parts[part_idx]);
            IRValue* args[2] = { result, part_str };
            build_call(builder, "string_builder_append", 2, args, NULL);
            part_idx++;
        }
        
        // Append converted expression if available
        if (expr_idx < interp->expr_count) {
            IRValue* expr_val = translate_expr(builder, interp->expressions[expr_idx]);
            
            // Convert to string
            IRValue* str_val = build_call(builder, "to_string", 1, &expr_val, NULL);
            
            // Append
            IRValue* args[2] = { result, str_val };
            build_call(builder, "string_builder_append", 2, args, NULL);
            expr_idx++;
        }
    }
    
    // Build final string
    IRValue* final_str = build_call(builder, "string_builder_build", 1, &result, NULL);
    return final_str;
}

// Add to translate_expr() switch:
case EXPR_STRING_INTERP:
    return translate_string_interp(builder, expr);
```

### 6. Runtime Support

**File**: `src/runtime/string_ops.c` (NEW)

```c
/**
 * @file string_ops.c
 * @brief String operations for interpolation
 */

#include "vj/value.hpp"
#include "vj/vm.hpp"

/**
 * Convert value to string representation
 */
VjString* vj_to_string(VM* vm, VjValue value) {
    switch (value.type) {
        case VJ_VAL_INT:
            return vj_int_to_string(vm, value.as.integer);
        case VJ_VAL_FLOAT:
            return vj_float_to_string(vm, value.as.floating);
        case VJ_VAL_BOOL:
            return value.as.boolean ? 
                   vj_string_from_cstr(vm, "true") :
                   vj_string_from_cstr(vm, "false");
        case VJ_VAL_OBJ:
            if (IS_STRING(value)) {
                return AS_STRING(value);
            }
            // Call toString() method if available
            return vj_object_to_string(vm, AS_OBJ(value));
        case VJ_VAL_NULL:
            return vj_string_from_cstr(vm, "null");
        default:
            return vj_string_from_cstr(vm, "<unknown>");
    }
}

/**
 * String builder for efficient concatenation
 */
typedef struct {
    char* buffer;
    size_t capacity;
    size_t length;
} StringBuilder;

StringBuilder* string_builder_new(Arena* arena) {
    StringBuilder* sb = arena_alloc(arena, sizeof(StringBuilder));
    sb->capacity = 256;
    sb->length = 0;
    sb->buffer = arena_alloc(arena, sb->capacity);
    return sb;
}

void string_builder_append(StringBuilder* sb, const char* str, size_t len, Arena* arena) {
    // Grow if needed
    while (sb->length + len >= sb->capacity) {
        sb->capacity *= 2;
        char* new_buf = arena_alloc(arena, sb->capacity);
        memcpy(new_buf, sb->buffer, sb->length);
        sb->buffer = new_buf;
    }
    
    // Append
    memcpy(sb->buffer + sb->length, str, len);
    sb->length += len;
}

VjString* string_builder_build(VM* vm, StringBuilder* sb) {
    return vj_string_from_chars(vm, sb->buffer, sb->length);
}
```

### 7. Bytecode Support

**File**: `include/vj/bytecode.hpp`

```c
// Add new opcodes:
BC_STRING_BUILDER_NEW    = 0xC0,  // Create string builder
BC_STRING_BUILDER_APPEND = 0xC1,  // Append to builder
BC_STRING_BUILDER_BUILD  = 0xC2,  // Build final string
BC_TO_STRING             = 0xC3,  // Convert value to string
```

**File**: `src/vm/interpreter.c`

```c
// In interpreter loop:
case BC_STRING_BUILDER_NEW: {
    StringBuilder* sb = string_builder_new(vm->arena);
    push(vm, OBJ_VAL((VjObject*)sb));
    break;
}

case BC_STRING_BUILDER_APPEND: {
    VjString* str = AS_STRING(pop(vm));
    StringBuilder* sb = AS_BUILDER(peek(vm, 0));
    string_builder_append(sb, str->chars, str->length, vm->arena);
    break;
}

case BC_STRING_BUILDER_BUILD: {
    StringBuilder* sb = AS_BUILDER(pop(vm));
    VjString* result = string_builder_build(vm, sb);
    push(vm, OBJ_VAL((VjObject*)result));
    break;
}

case BC_TO_STRING: {
    VjValue val = pop(vm);
    VjString* str = vj_to_string(vm, val);
    push(vm, OBJ_VAL((VjObject*)str));
    break;
}
```

## Testing Strategy

### Test Cases

```c
// tests/parser/testStringInterp.c

TEST(test_basic_interpolation) {
    const char* code = "let msg = \"Hello ${name}!\";";
    // Assert: Parses to EXPR_STRING_INTERP
    // Assert: 2 parts, 1 expression
}

TEST(test_multiple_interpolations) {
    const char* code = "let msg = \"${a} + ${b} = ${a + b}\";";
    // Assert: 4 parts, 3 expressions
}

TEST(test_expression_interpolation) {
    const char* code = "let msg = \"Result: ${x * 2 + y}\";";
    // Assert: Expression parsed correctly
}

TEST(test_method_call_interpolation) {
    const char* code = "let msg = \"Hello, ${user.getName()}!\";";
    // Assert: Method call in interpolation
}

TEST(test_nested_interpolation) {
    const char* code = "let msg = \"Nested: ${ \"inner: ${x}\" }\";";
    // Assert: Nested string interpolation
}

TEST(test_empty_interpolation) {
    const char* code = "let msg = \"Empty: ${}\";";
    // Assert: Error - empty interpolation
}
```

### Runtime Tests

```c
// tests/runtime/testStringInterp_runtime.c

TEST(test_int_interpolation) {
    // "Value: ${42}" => "Value: 42"
}

TEST(test_float_interpolation) {
    // "Pi: ${3.14}" => "Pi: 3.14"
}

TEST(test_bool_interpolation) {
    // "Flag: ${true}" => "Flag: true"
}

TEST(test_expression_evaluation) {
    // "Sum: ${10 + 20}" => "Sum: 30"
}

TEST(test_object_to_string) {
    // "User: ${user}" => "User: User { name: Alice }"
}
```

## Performance Considerations

1. **String Builder**: Use efficient buffer growth strategy
2. **Caching**: Cache toString() results for immutable objects
3. **Optimization**: Constant-fold compile-time known interpolations
4. **Memory**: Reuse string builders across interpolations

## Migration Path

**Before** (concatenation):
```vj
let msg = "Hello " + name + "!";
```

**After** (interpolation):
```vj
let msg = "Hello ${name}!";
```

Both syntaxes remain valid. Interpolation is sugar for concatenation.

## Success Criteria

- ✅ Parser handles all interpolation syntax
- ✅ Semantic analysis validates expressions
- ✅ IR generation creates efficient code
- ✅ Runtime correctly converts all types
- ✅ 20+ tests passing
- ✅ Performance comparable to manual concatenation
- ✅ Clear error messages for invalid interpolations

## Timeline

- **Day 1-2**: Lexer implementation
- **Day 3-4**: Parser and AST
- **Day 5-6**: Semantic analysis
- **Day 7-8**: IR generation
- **Day 9-10**: Runtime support
- **Day 11-12**: Testing and debugging
- **Day 13-14**: Documentation and polish

**Total**: 2 weeks
