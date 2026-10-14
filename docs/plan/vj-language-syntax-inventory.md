# VJ Language Syntax Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This inventory is source-checked by `scripts/checks/language/check_vj_language_grammar_contract.py`.
The lexer token enum and `VJRuleID` enum are authoritative; this document records
the implementation classification and owner for each item.

## Classification

The authoritative per-item classification is generated in
`docs/plan/vj-language-syntax-inventory-generated.md`. It intentionally avoids
family-level labels such as `partial` and `planned`; every token and grammar
rule has an explicit status, capability, owner, test evidence, and definition
source. Run `python3 scripts/checks/language/check_vj_syntax_inventory.py` to validate it.

## Token Inventory

The following tables classify every token in `include/vj/token.hpp`. Individual names
are listed so the checker can reject a newly added token until it is reviewed.

### Keywords

`TOKEN_KW_IF` `TOKEN_KW_ELSE` `TOKEN_KW_ELIF` `TOKEN_KW_WHILE` `TOKEN_KW_FOR`
`TOKEN_KW_IN` `TOKEN_KW_BREAK` `TOKEN_KW_CONTINUE` `TOKEN_KW_RETURN`
`TOKEN_KW_FUNC` `TOKEN_KW_FN` `TOKEN_KW_STRUCT` `TOKEN_KW_ENUM` `TOKEN_KW_IMPL`
`TOKEN_KW_INTERFACE` `TOKEN_KW_TYPE` `TOKEN_KW_LET` `TOKEN_KW_MUT` `TOKEN_KW_CONST`
`TOKEN_KW_TRUE` `TOKEN_KW_FALSE` `TOKEN_KW_NULL` `TOKEN_KW_UNDEFINED`
`TOKEN_KW_IMPORT` `TOKEN_KW_EXPORT` `TOKEN_KW_FROM` `TOKEN_KW_AS` `TOKEN_KW_PUB`
`TOKEN_KW_MOD` `TOKEN_KW_USE` `TOKEN_KW_TRY` `TOKEN_KW_CATCH` `TOKEN_KW_FINALLY`
`TOKEN_KW_THROW` `TOKEN_KW_TYPEOF` `TOKEN_KW_INSTANCEOF` `TOKEN_KW_NEW`
`TOKEN_KW_DELETE` `TOKEN_KW_THIS` `TOKEN_KW_SUPER` `TOKEN_KW_OPERATOR`
`TOKEN_KW_COMPTIME` `TOKEN_KW_MACRO` `TOKEN_KW_MATCH` `TOKEN_KW_GET` `TOKEN_KW_SET`
`TOKEN_KW_STATIC` `TOKEN_KW_READONLY` `TOKEN_KW_DEFER` `TOKEN_KW_ASYNC`
`TOKEN_KW_AWAIT` `TOKEN_KW_ACTIVITY` `TOKEN_KW_EFFECT`

Per-keyword status is recorded row-by-row in the generated inventory.

### Preprocessor

`TOKEN_PP_IF` `TOKEN_PP_ELSE` `TOKEN_PP_ELIF` `TOKEN_PP_ENDIF`
`TOKEN_PP_DEFINE` `TOKEN_PP_UNDEF`

Classification: **implemented**, with macro expansion and conditional-compilation
coverage. Capacity growth is tracked by `VJLANG-GRAMMAR-023`.

### Operators and Delimiters

`TOKEN_PLUS` `TOKEN_MINUS` `TOKEN_STAR` `TOKEN_SLASH` `TOKEN_MODULO` `TOKEN_POWER`
`TOKEN_EQUAL` `TOKEN_NOT_EQUAL` `TOKEN_LESS` `TOKEN_GREATER` `TOKEN_LESS_EQUAL`
`TOKEN_GREATER_EQUAL` `TOKEN_AND` `TOKEN_OR` `TOKEN_NOT` `TOKEN_BIT_AND`
`TOKEN_BIT_OR` `TOKEN_BIT_XOR` `TOKEN_BIT_NOT` `TOKEN_LEFT_SHIFT` `TOKEN_RIGHT_SHIFT`
`TOKEN_ASSIGN` `TOKEN_PLUS_ASSIGN` `TOKEN_MINUS_ASSIGN` `TOKEN_STAR_ASSIGN`
`TOKEN_SLASH_ASSIGN` `TOKEN_MODULO_ASSIGN` `TOKEN_INCREMENT` `TOKEN_DECREMENT`
`TOKEN_DOT` `TOKEN_DOT_DOT` `TOKEN_DOT_DOT_EQ` `TOKEN_ELLIPSIS` `TOKEN_ARROW`
`TOKEN_FAT_ARROW` `TOKEN_SCOPE` `TOKEN_LPAREN` `TOKEN_RPAREN` `TOKEN_LBRACE`
`TOKEN_RBRACE` `TOKEN_LBRACKET` `TOKEN_RBRACKET` `TOKEN_SEMICOLON` `TOKEN_COLON`
`TOKEN_COMMA` `TOKEN_QUESTION` `TOKEN_QUESTION_DOT` `TOKEN_QUESTION_QUESTION`
`TOKEN_QUESTION_COLON` `TOKEN_AT` `TOKEN_INDENT` `TOKEN_DEDENT`

Per-token status and operator capability are recorded row-by-row in the generated
inventory and the operator capability matrix.

### Literals, Comments, and Special Tokens

`TOKEN_INTEGER` `TOKEN_FLOAT` `TOKEN_HEX` `TOKEN_BINARY` `TOKEN_OCTAL`
`TOKEN_STRING` `TOKEN_STRING_PART` `TOKEN_INTERP_START` `TOKEN_INTERP_END`
`TOKEN_CHAR` `TOKEN_IDENTIFIER` `TOKEN_LINE_COMMENT` `TOKEN_BLOCK_COMMENT`
`TOKEN_NEWLINE` `TOKEN_EOF` `TOKEN_ERROR`

Literal and diagnostic token status is recorded row-by-row in the generated
inventory; malformed literal and ASI follow-up work remains explicitly tracked
by the relevant GAP tasks.

## Grammar Rule Inventory

Every `VJRuleID` is listed below. The checker verifies the corresponding
`vj_rule_<name>` constructor exists and is registered by `vj_grammar_create()`.

### Top-Level, Declarations, and Statements

`RULE_PROGRAM` `RULE_STATEMENT` `RULE_VAR_DECL` `RULE_VAR_DECL_NO_SEMI`
`RULE_FUNC_DECL` `RULE_STRUCT_DECL` `RULE_ENUM_DECL` `RULE_TRAIT_DECL`
`RULE_IMPL_DECL` `RULE_TYPE_ALIAS` `RULE_CONST_DECL` `RULE_IMPORT_DECL`
`RULE_MODULE_DECL` `RULE_EXPORT_DECL` `RULE_MACRO_DECL`
`RULE_IF_STMT` `RULE_WHILE_STMT` `RULE_FOR_STMT`
`RULE_MATCH_STMT` `RULE_RETURN_STMT` `RULE_BREAK_STMT` `RULE_CONTINUE_STMT`
`RULE_DEFER_STMT` `RULE_EXPR_STMT` `RULE_BLOCK` `RULE_COMPTIME_STMT`
`RULE_TRY_STMT` `RULE_THROW_STMT` `RULE_EMPTY_STMT`

Rule status is recorded independently in the generated inventory; downstream
coverage gaps remain attached to their individual rule rows.

### Expressions

`RULE_EXPR` `RULE_ASSIGN_EXPR` `RULE_LOGIC_OR` `RULE_LOGIC_AND` `RULE_EQUALITY`
`RULE_COMPARISON` `RULE_BIT_OR` `RULE_BIT_XOR` `RULE_BIT_AND` `RULE_SHIFT`
`RULE_ADDITIVE` `RULE_MULTIPLICATIVE` `RULE_UNARY` `RULE_POSTFIX` `RULE_PRIMARY`
`RULE_LITERAL` `RULE_ARRAY_LITERAL` `RULE_TUPLE_LITERAL` `RULE_STRUCT_LITERAL`
`RULE_OBJECT_LITERAL` `RULE_GROUPING_EXPR` `RULE_LAMBDA_EXPR`
`RULE_INTERPOLATED_STRING` `RULE_MATCH_EXPR` `RULE_COMPTIME_EXPR`
`RULE_MACRO_CALL`
Expression rule status is recorded independently in the generated inventory;
array/object/JSON and collection follow-up work is tracked by GAP-027 through
GAP-029.

### Patterns and Types

`RULE_PATTERN` `RULE_PATTERN_PRIMARY` `RULE_TUPLE_PATTERN` `RULE_ARRAY_PATTERN`
`RULE_STRUCT_PATTERN` `RULE_ENUM_PATTERN` `RULE_OR_PATTERN` `RULE_TYPE`
`RULE_TYPE_PRIMARY` `RULE_FUNC_TYPE` `RULE_ARRAY_TYPE`
`RULE_POINTER_TYPE` `RULE_OPTIONAL_TYPE` `RULE_GENERIC_TYPE`

Pattern and type rule status is recorded independently in the generated inventory;
composition and downstream ownership gaps remain tracked by the GAP tasks.

### Components and Miscellaneous Rules

`RULE_FOR_INIT` `RULE_MATCH_ARM` `RULE_PARAM_LIST` `RULE_PARAM`
`RULE_GENERIC_PARAMS` `RULE_GENERIC_ARGS` `RULE_STRUCT_MEMBER` `RULE_STRUCT_FIELD` `RULE_ENUM_VARIANT`
`RULE_TRAIT_ITEM` `RULE_IMPL_ITEM` `RULE_IDENTIFIER` `RULE_QUALIFIED_NAME`
`RULE_VISIBILITY`

Each component rule has an explicit generated status; no family-level completion
claim is made here.
`RULE_GENERIC_PARAMS` and `RULE_GENERIC_ARGS` now return arena-owned list
payloads, while `RULE_TRAIT_ITEM` and `RULE_IMPL_ITEM` return canonical
interface-item and function AST payloads. RD and LL(*) preserve nested `>>`,
generic impl targets, static methods, readonly fields, generic impl methods,
contextual method names, and operators with AST parity. Generic interface
methods remain explicitly unsupported because `ASTInterfaceMethod` has no type
parameter owner; the default parser rejects them deterministically. Clone,
visitor, formatter, and other downstream AST capabilities remain tracked by
`VJLANG-GRAMMAR-021` and `VJLANG-GRAMMAR-024`.

Unsupported struct accessors and static members are not registered as grammar
rules. They remain negative parser contracts until semantic and execution owners
are implemented.

## Canonical Decisions Pending Implementation

- Lambda expression: `=>`; `->` remains the function return/type arrow.
- Array type: `[T]` is canonical; postfix `T[]` is rejected by both parser
  implementations and is not part of the active language contract.
- Imports: named, namespace, module-alias, and side-effect/bare imports are
  distinct. `import name from path` binds the module namespace; it is not a
  JavaScript-style default export. Dotted and slash module paths normalize to
  one cache identity. `export default` is explicitly unsupported and rejected;
  public values use declaration exports, named exports, or re-exports.
- Declarations: `let x`, `let mut x`, and `const x` have distinct AST and semantic
  identities. Plain `let` and `const` are immutable; `const` additionally requires a
  compile-time initializer. Bare `mut x` remains convergence syntax and is tracked
  separately from the canonical `let mut x` spelling.
