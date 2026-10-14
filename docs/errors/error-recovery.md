# Error Recovery

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the error recovery strategies used in the VJ Language compiler to provide better diagnostics and continue parsing after encountering errors.

## Table of Contents

- [Overview](#overview)
- [Recovery Strategies](#recovery-strategies)
- [Parser Error Recovery](#parser-error-recovery)
- [Semantic Error Recovery](#semantic-error-recovery)
- [Type Inference Recovery](#type-inference-recovery)
- [Implementation](#implementation)
- [Testing Recovery](#testing-recovery)

---

## Overview

### Goals of Error Recovery

1. **Continue Processing**: Report multiple errors in a single compilation
2. **Avoid Cascades**: Prevent one error from causing many false errors
3. **Maintain Context**: Keep enough state to provide good suggestions
4. **User Experience**: Show all relevant issues at once

### Recovery Philosophy

```
Single Error Mode:
  source → parse → ERROR → stop
  
Error Recovery Mode:
  source → parse → error1 → recover → continue → error2 → recover → ...
                                                         → report all
```

---

## Recovery Strategies

### 1. Panic Mode Recovery

Skip tokens until a synchronization point is found.

```c
// Synchronization tokens
typedef enum {
    SYNC_SEMICOLON,    // ;
    SYNC_BRACE_CLOSE,  // }
    SYNC_KEYWORD,      // fn, let, if, while, etc.
    SYNC_EOF,          // End of file
} SyncPoint;

void panic_recover(Parser *parser, SyncPoint sync) {
    while (!parser_at_end(parser)) {
        // Found sync point
        if (is_sync_point(parser, sync)) {
            if (sync == SYNC_SEMICOLON) {
                parser_advance(parser);  // Consume the semicolon
            }
            return;
        }
        parser_advance(parser);
    }
}
```

**Example:**
```vj
let x = 42
let y = "hello";  // Error on previous line, recover at 'let'
```

### 2. Phrase-Level Recovery

Insert or delete tokens to repair the parse.

```c
// Missing semicolon - insert it
if (parser_check(parser, TOKEN_LET) && 
    parser_previous(parser).type != TOKEN_SEMICOLON) {
    emit_error(parser, "expected `;` after statement");
    // Continue as if semicolon was present
}

// Extra token - skip it
if (parser_check(parser, TOKEN_COMMA) &&
    parser_peek_next(parser).type == TOKEN_RPAREN) {
    emit_warning(parser, "trailing comma in argument list");
    parser_advance(parser);  // Skip the comma
}
```

### 3. Error Productions

Add grammar rules that match common errors.

```c
// Normal: if (condition) { ... }
// Error:  if condition { ... }   (missing parens)
ASTNode *parse_if_statement(Parser *parser) {
    parser_consume(parser, TOKEN_IF);
    
    bool has_paren = parser_match(parser, TOKEN_LPAREN);
    if (!has_paren) {
        emit_error(parser, "expected `(` after `if`");
        // Continue anyway - try to parse condition
    }
    
    ASTNode *condition = parse_expression(parser);
    
    if (has_paren) {
        parser_expect(parser, TOKEN_RPAREN, "expected `)` after condition");
    }
    
    // ... continue parsing
}
```

### 4. Context-Based Recovery

Use surrounding context to determine recovery action.

```c
ASTNode *parse_block(Parser *parser) {
    parser_consume(parser, TOKEN_LBRACE);
    
    ASTNodeList *statements = list_create();
    
    while (!parser_check(parser, TOKEN_RBRACE) && 
           !parser_at_end(parser)) {
        
        ASTNode *stmt = parse_statement(parser);
        
        if (stmt == NULL) {
            // Parse failed - determine recovery
            if (parser_check(parser, TOKEN_RBRACE)) {
                break;  // Found closing brace
            }
            
            // Skip to next statement boundary
            synchronize_to_statement(parser);
            continue;
        }
        
        list_append(statements, stmt);
    }
    
    if (!parser_match(parser, TOKEN_RBRACE)) {
        emit_error(parser, "expected `}` to close block");
        // Insert virtual closing brace
    }
    
    return make_block(statements);
}
```

### 5. Lookahead Recovery

Look ahead to determine the best recovery action.

```c
void recover_expression(Parser *parser) {
    // Look ahead to determine context
    Token next = parser_peek(parser);
    Token after = parser_peek_next(parser);
    
    if (next.type == TOKEN_SEMICOLON) {
        // Expression followed by semicolon - likely statement end
        return;  // Let statement parser handle it
    }
    
    if (next.type == TOKEN_IDENTIFIER && after.type == TOKEN_COLON) {
        // Looks like start of new declaration
        return;  // Stop expression parsing
    }
    
    // Skip unknown token and try again
    parser_advance(parser);
    parse_expression(parser);
}
```

---

## Parser Error Recovery

### Statement-Level Recovery

```c
ASTNode *parse_statement(Parser *parser) {
    // Mark position for recovery
    size_t start_pos = parser->current;
    
    ASTNode *result = NULL;
    
    switch (parser_peek(parser).type) {
        case TOKEN_LET:
            result = parse_let_statement(parser);
            break;
        case TOKEN_FN:
            result = parse_function(parser);
            break;
        case TOKEN_IF:
            result = parse_if_statement(parser);
            break;
        // ... other statement types
        default:
            result = parse_expression_statement(parser);
            break;
    }
    
    if (result == NULL) {
        // Parsing failed - recover
        synchronize(parser);
        
        // Create error node to maintain AST structure
        result = make_error_node(parser, start_pos);
    }
    
    return result;
}

void synchronize(Parser *parser) {
    parser_advance(parser);
    
    while (!parser_at_end(parser)) {
        // Synchronize after statement terminator
        if (parser_previous(parser).type == TOKEN_SEMICOLON) {
            return;
        }
        
        // Synchronize at statement-starting keywords
        switch (parser_peek(parser).type) {
            case TOKEN_FN:
            case TOKEN_LET:
            case TOKEN_CONST:
            case TOKEN_IF:
            case TOKEN_WHILE:
            case TOKEN_FOR:
            case TOKEN_RETURN:
            case TOKEN_STRUCT:
            case TOKEN_ENUM:
            case TOKEN_IMPORT:
                return;
            default:
                break;
        }
        
        parser_advance(parser);
    }
}
```

### Expression-Level Recovery

```c
ASTNode *parse_binary_expression(Parser *parser, int min_prec) {
    ASTNode *left = parse_unary(parser);
    
    if (left == NULL) {
        // Primary expression failed
        emit_error(parser, "expected expression");
        left = make_error_node(parser, parser->current);
        
        // Try to recover by finding an operator
        while (!parser_at_end(parser) && !is_expression_terminator(parser)) {
            if (is_binary_operator(parser_peek(parser))) {
                break;  // Found operator, try to continue
            }
            parser_advance(parser);
        }
    }
    
    while (!parser_at_end(parser)) {
        Token op = parser_peek(parser);
        int prec = get_precedence(op);
        
        if (prec < min_prec) break;
        
        parser_advance(parser);
        
        ASTNode *right = parse_binary_expression(parser, prec + 1);
        
        if (right == NULL) {
            emit_error(parser, "expected expression after operator");
            right = make_error_node(parser, parser->current);
        }
        
        left = make_binary(left, op, right);
    }
    
    return left;
}
```

### Delimiter Matching

```c
typedef struct {
    TokenType open;
    TokenType close;
    int depth;
} DelimiterStack;

void track_delimiters(Parser *parser, Token token) {
    switch (token.type) {
        case TOKEN_LPAREN:
            stack_push(&parser->delim_stack, DELIM_PAREN);
            break;
        case TOKEN_LBRACKET:
            stack_push(&parser->delim_stack, DELIM_BRACKET);
            break;
        case TOKEN_LBRACE:
            stack_push(&parser->delim_stack, DELIM_BRACE);
            break;
        case TOKEN_RPAREN:
        case TOKEN_RBRACKET:
        case TOKEN_RBRACE:
            check_delimiter_match(parser, token);
            break;
    }
}

void check_delimiter_match(Parser *parser, Token close) {
    if (stack_empty(&parser->delim_stack)) {
        emit_error(parser, "unexpected closing `%s`", token_to_string(close));
        return;
    }
    
    DelimType expected = stack_pop(&parser->delim_stack);
    DelimType actual = close_to_delim(close.type);
    
    if (expected != actual) {
        emit_error(parser, "mismatched delimiter: expected `%s`, found `%s`",
                   delim_to_string(expected), token_to_string(close));
    }
}
```

---

## Semantic Error Recovery

### Name Resolution Recovery

```c
Symbol *resolve_name(Semantic *sem, const char *name, SourceSpan span) {
    Symbol *symbol = scope_lookup(sem->scope, name);
    
    if (symbol == NULL) {
        // Name not found - try recovery
        
        // 1. Check for typos
        const char *suggestion = find_similar_name(sem->scope, name);
        if (suggestion) {
            emit_error_with_help(sem, span,
                "cannot find value `%s` in this scope",
                "did you mean `%s`?",
                name, suggestion);
        } else {
            emit_error(sem, span, "cannot find value `%s` in this scope", name);
        }
        
        // 2. Create error symbol to prevent cascading errors
        symbol = create_error_symbol(name, span);
        scope_insert(sem->scope, name, symbol);
    }
    
    return symbol;
}

const char *find_similar_name(Scope *scope, const char *name) {
    const char *best_match = NULL;
    int best_distance = INT_MAX;
    
    for (Symbol *sym = scope_first(scope); sym; sym = scope_next(scope)) {
        int distance = levenshtein_distance(name, sym->name);
        
        // Only suggest if reasonably close
        if (distance < 3 && distance < best_distance) {
            best_distance = distance;
            best_match = sym->name;
        }
    }
    
    return best_match;
}
```

### Type Error Recovery

```c
Type *check_binary_expr(Semantic *sem, ASTNode *expr) {
    Type *left_type = check_expr(sem, expr->binary.left);
    Type *right_type = check_expr(sem, expr->binary.right);
    
    // Check if either operand had an error
    if (type_is_error(left_type) || type_is_error(right_type)) {
        // Don't report additional errors - propagate error type
        return type_error();
    }
    
    Type *result = get_binary_result_type(expr->binary.op, left_type, right_type);
    
    if (result == NULL) {
        emit_error(sem, expr->span,
            "cannot apply operator `%s` to types `%s` and `%s`",
            op_to_string(expr->binary.op),
            type_to_string(left_type),
            type_to_string(right_type));
        
        // Return error type to prevent cascading
        return type_error();
    }
    
    return result;
}
```

### Function Call Recovery

```c
Type *check_call_expr(Semantic *sem, ASTNode *call) {
    Type *callee_type = check_expr(sem, call->call.callee);
    
    if (type_is_error(callee_type)) {
        return type_error();
    }
    
    if (!type_is_function(callee_type)) {
        emit_error(sem, call->span,
            "cannot call non-function type `%s`",
            type_to_string(callee_type));
        return type_error();
    }
    
    FunctionType *fn = callee_type->as_function;
    size_t expected = fn->param_count;
    size_t actual = call->call.arg_count;
    
    if (expected != actual) {
        emit_error(sem, call->span,
            "this function takes %zu argument%s but %zu %s supplied",
            expected, expected == 1 ? "" : "s",
            actual, actual == 1 ? "was" : "were");
        // Continue checking arguments that do exist
    }
    
    // Check each argument
    size_t check_count = min(expected, actual);
    for (size_t i = 0; i < check_count; i++) {
        Type *param_type = fn->param_types[i];
        Type *arg_type = check_expr(sem, call->call.args[i]);
        
        if (!type_is_error(arg_type) && !types_compatible(param_type, arg_type)) {
            emit_error(sem, call->call.args[i]->span,
                "argument %zu: expected `%s`, found `%s`",
                i + 1, type_to_string(param_type), type_to_string(arg_type));
        }
    }
    
    return fn->return_type;
}
```

---

## Type Inference Recovery

### Inference with Incomplete Information

```c
Type *infer_type(Semantic *sem, ASTNode *expr) {
    switch (expr->type) {
        case AST_IDENTIFIER: {
            Symbol *sym = resolve_name(sem, expr->identifier.name, expr->span);
            if (sym->type_status == TYPE_UNKNOWN) {
                // Type not yet inferred - defer
                add_constraint(sem, sym, expr);
                return type_unknown();
            }
            return sym->type;
        }
        
        case AST_BINARY: {
            Type *left = infer_type(sem, expr->binary.left);
            Type *right = infer_type(sem, expr->binary.right);
            
            if (type_is_unknown(left) || type_is_unknown(right)) {
                // Can't determine result yet - add constraint
                add_binary_constraint(sem, expr, left, right);
                return type_unknown();
            }
            
            return compute_binary_type(expr->binary.op, left, right);
        }
        
        // ... other cases
    }
}

void resolve_constraints(Semantic *sem) {
    bool changed = true;
    int max_iterations = 100;
    
    while (changed && max_iterations-- > 0) {
        changed = false;
        
        for (Constraint *c = sem->constraints; c; c = c->next) {
            if (try_resolve_constraint(sem, c)) {
                changed = true;
            }
        }
    }
    
    // Report unresolved types
    for (Constraint *c = sem->constraints; c; c = c->next) {
        if (!c->resolved) {
            emit_error(sem, c->span,
                "cannot infer type - add type annotation");
        }
    }
}
```

---

## Implementation

### Error Node

```c
// AST node for representing errors
typedef struct {
    ASTNodeBase base;
    const char *message;
    SourceSpan original_span;
} ASTErrorNode;

ASTNode *make_error_node(Parser *parser, size_t start_pos) {
    ASTErrorNode *node = arena_alloc(parser->arena, sizeof(ASTErrorNode));
    node->base.type = AST_ERROR;
    node->base.span = span_from_positions(start_pos, parser->current);
    node->message = parser->last_error;
    return (ASTNode *)node;
}

// Error type for type checking
Type *type_error(void) {
    static Type error_type = { .kind = TYPE_ERROR };
    return &error_type;
}

bool type_is_error(Type *type) {
    return type != NULL && type->kind == TYPE_ERROR;
}
```

### Recovery State Machine

```c
typedef enum {
    RECOVERY_NONE,
    RECOVERY_STATEMENT,    // Recovering to next statement
    RECOVERY_EXPRESSION,   // Recovering within expression
    RECOVERY_BLOCK,        // Recovering to block end
    RECOVERY_TOPLEVEL,     // Recovering to next top-level item
} RecoveryMode;

typedef struct {
    RecoveryMode mode;
    int brace_depth;
    int paren_depth;
    int bracket_depth;
} RecoveryState;

void enter_recovery(Parser *parser, RecoveryMode mode) {
    parser->recovery.mode = mode;
    parser->recovery.brace_depth = parser->brace_depth;
    parser->recovery.paren_depth = parser->paren_depth;
}

void exit_recovery(Parser *parser) {
    parser->recovery.mode = RECOVERY_NONE;
}

bool in_recovery(Parser *parser) {
    return parser->recovery.mode != RECOVERY_NONE;
}
```

---

## Testing Recovery

### Test Cases

```c
// Test: Recovery after missing semicolon
TEST(parser_recovery_missing_semicolon) {
    const char *source = 
        "let x = 1\n"      // Missing semicolon
        "let y = 2;\n";    // Should still parse
    
    Parser *parser = parser_create(source);
    ASTNode *program = parser_parse(parser);
    
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(2, program->program.statement_count);
    ASSERT_TRUE(parser_had_error(parser));
    ASSERT_EQ(1, parser_error_count(parser));
}

// Test: Recovery after invalid expression
TEST(parser_recovery_invalid_expression) {
    const char *source =
        "let x = @invalid;\n"
        "let y = 42;\n";
    
    Parser *parser = parser_create(source);
    ASTNode *program = parser_parse(parser);
    
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(2, program->program.statement_count);
    ASSERT_EQ(AST_ERROR, program->program.statements[0]->type);
    ASSERT_EQ(AST_LET, program->program.statements[1]->type);
}

// Test: Cascading error prevention
TEST(semantic_no_cascade_on_undefined) {
    const char *source =
        "let x = undefined_var;\n"
        "let y = x + 1;\n"
        "let z = y * 2;\n";
    
    Semantic *sem = semantic_create(source);
    semantic_analyze(sem);
    
    // Should only report one error (undefined_var)
    // Not cascade to x, y, z being unknown
    ASSERT_EQ(1, semantic_error_count(sem));
}
```

---

*Last updated: January 2026*
