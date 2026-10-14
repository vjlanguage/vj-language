# vjlanguage Grammar Specification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Extended Backus-Naur Form (EBNF) Grammar

**Version**: 1.2  
**Last Updated**: February 4, 2026  
**Status**: Checked EBNF reference; not executable grammar source

**Authority**: The executable grammar source of truth is the rule ID contract in
`include/vj/vj_grammar.hpp`, the grammar graph constructors in
`src/parser/vj_grammar_*.cpp`, and the default LL(*) parser in
`src/parser/llstar_parser.cpp`. This document is reference material checked by
`scripts/checks/language/check_vj_language_grammar_contract.py`; it must not be treated as a
second executable grammar implementation.

**Honesty (VLDD-010):** A closed grammar-contract audit does **not** imply the
language is design-defect free. Track design / ABI / DX closure in
[`docs/plan/vj-language-design-defect-closure-plan-2026-07-27.md`](../plan/vj-language-design-defect-closure-plan-2026-07-27.md).

**Recent Updates**:
- ✅ Enum declarations with variants (implemented)
- ✅ Impl blocks for methods (implemented)
- ✅ Pattern matching syntax (match expressions) (implemented)
- ✅ Scope resolution operator (::) (implemented)
- ✅ fn keyword as alias for func (implemented)
- ✅ Module system with `import`, `export`, and `mod` (implemented)
- ℹ️ `use` remains a reserved keyword but declarations are rejected; bindings
  use `import` and re-exports use `export ... from`.
- ✅ defer statement (implemented)
- ⚠️ The grammar-builder rule graph is verified for reachability and action
  ownership. The executable LL(*) parser is the sole source of accepted
  syntax; exception capability coverage (`try`/`throw`) is audited separately.

### Keyword capability status

| Status | Keywords | Contract |
|--------|-----------|----------|
| Implemented | `macro`, `comptime`, `operator`, `readonly` | Accepted by the active grammar/parser path, represented in AST metadata, checked semantically, and covered by formatter and VM/native tests. Preprocessor directives are expanded before the language parser and are not VJ AST declarations. |
| Contextual declaration names | `get`, `set`, `new`, `delete` | These spellings may be function or member names after `func` and after `.`, but they are not accessor declarations and do not enable the reserved expression forms. |
| Reserved/rejected | `use`, accessor `get`/`set`, declaration `static`, expression `new`/`delete` | No active semantic/runtime owner exists for these forms. The parser rejects them before code generation. |
| Planned | None of the above | A future change must add lexer, parser, semantic, runtime, and documentation ownership together. |

Metaprogramming has three separate owners. Preprocessor directives transform the
token/source stream before language parsing. A language `macro` declaration has a
single-expression body and is invoked with `@name(...)`; its declaration and call
locations remain attached to the AST. `comptime` is an expression or statement
that is evaluated by the compile-time evaluator and materialized before IR
execution. These forms are parsed only by the maintained LL(*) parser.
Unsupported compile-time inputs are rejected during semantic analysis,
before code generation.
- Integer arithmetic, including division and remainder, has matching VM/native semantics.
- Mixed `int`/`float` arithmetic promotes the integer operand to `float`.

The user-facing syntax guide in `docs/reference/language-reference.md` is also
reference documentation and examples, not an executable grammar definition.

---

## Notation

This grammar uses the following EBNF notation:

| Symbol | Meaning |
|--------|---------|
| `=` | Definition |
| `;` | End of rule |
| `\|` | Alternation (or) |
| `( )` | Grouping |
| `[ ]` | Optional (0 or 1) |
| `{ }` | Repetition (0 or more) |
| `" "` | Terminal string |
| `' '` | Terminal string (alternative) |
| `(* *)` | Comment |
| `?` | Special sequence |

---

## 1. Lexical Grammar

### 1.1 Characters and Whitespace

```ebnf
(* Character classes *)
letter          = "a" | "b" | ... | "z" | "A" | "B" | ... | "Z" | "_" ;
digit           = "0" | "1" | "2" | "3" | "4" | "5" | "6" | "7" | "8" | "9" ;
hex_digit       = digit | "a" | "b" | "c" | "d" | "e" | "f" 
                        | "A" | "B" | "C" | "D" | "E" | "F" ;
octal_digit     = "0" | "1" | "2" | "3" | "4" | "5" | "6" | "7" ;
binary_digit    = "0" | "1" ;

(* Unicode support *)
unicode_letter  = ? any Unicode letter category ? ;
unicode_digit   = ? any Unicode digit category ? ;

(* Whitespace *)
whitespace      = " " | "\t" | "\r" ;
newline         = "\n" ;
line_terminator = newline | "\r\n" ;
```

### 1.2 Comments

```ebnf
comment         = line_comment | block_comment ;
line_comment    = "//" , { ? any character except newline ? } , newline ;
block_comment   = "/*" , { ? any character ? } , "*/" ;
```

### 1.3 Identifiers

```ebnf
identifier      = identifier_start , { identifier_continue } ;
identifier_start = letter | unicode_letter | "_" ;
identifier_continue = identifier_start | digit | unicode_digit ;
```

### 1.4 Keywords

```ebnf
keyword         = "if" | "else" | "elif" | "while" | "for" | "break" 
                | "continue" | "return" | "func" | "fn" | "struct" | "enum" 
                | "impl" | "interface" | "type" | "let" | "mut" | "const" 
                | "true" | "false" | "null" | "undefined" 
                | "import" | "export" | "from" | "as" 
                | "pub" | "mod" | "use" | "in"
                | "try" | "catch" | "finally" | "throw" 
                | "typeof" | "instanceof" | "new" | "delete" 
                | "this" | "super" | "match" 
                | "operator" | "comptime" | "macro" 
                | "get" | "set" | "static" | "readonly" | "defer" ;
```

### 1.5 Literals

```ebnf
(* Numeric literals *)
integer_literal = decimal_literal | hex_literal | binary_literal | octal_literal ;
decimal_literal = digit , { digit | "_" } ;
hex_literal     = "0" , ( "x" | "X" ) , hex_digit , { hex_digit | "_" } ;
binary_literal  = "0" , ( "b" | "B" ) , binary_digit , { binary_digit | "_" } ;
octal_literal   = "0" , ( "o" | "O" ) , octal_digit , { octal_digit | "_" } ;

float_literal   = decimal_literal , "." , decimal_literal , [ exponent ]
                | decimal_literal , exponent ;
exponent        = ( "e" | "E" ) , [ "+" | "-" ] , decimal_literal ;

(* String literals — double, single, and backtick template quotes.
   All three support `${ expression }` interpolation via EXPR_INTERPOLATED. *)
string_literal  = double_string | single_string | backtick_string ;
double_string   = '"' , { string_char | escape_sequence | "'" | interp_part } , '"' ;
single_string   = "'" , { string_char | escape_sequence | '"' | interp_part } , "'" ;
backtick_string = "`" , { string_char | escape_sequence | interp_part } , "`" ;
interp_part     = "${" , expression , "}" ;
string_char     = ? any character except quote, backslash, or newline ? ;

(* Character literal *)
char_literal    = "'" , ( string_char | escape_sequence ) , "'" ;

(* Escape sequences *)
escape_sequence = "\\" , ( "n" | "r" | "t" | "\\" | "'" | '"' | "0" 
                         | "x" , hex_digit , hex_digit 
                         | "u" , hex_digit , hex_digit , hex_digit , hex_digit
                         | "u{" , hex_digit , { hex_digit } , "}" ) ;

(* Boolean literals *)
boolean_literal = "true" | "false" ;

(* Null literals *)
null_literal    = "null" | "undefined" ;
```

### 1.6 Operators and Punctuation

```ebnf
(* Arithmetic operators *)
arithmetic_op   = "+" | "-" | "*" | "/" | "%" | "**" ;

(* Comparison operators *)
comparison_op   = "==" | "!=" | "<" | ">" | "<=" | ">=" ;

(* Logical operators *)
logical_op      = "&&" | "||" | "!" ;

(* Bitwise operators *)
bitwise_op      = "&" | "|" | "^" | "~" | "<<" | ">>" ;

(* Assignment operators *)
assign_op       = "=" | "+=" | "-=" | "*=" | "/=" | "%=" ;

(* Increment/Decrement *)
inc_dec_op      = "++" | "--" ;

(* Member access *)
member_op       = "." | "->" | "::" ;

(* Punctuation *)
punctuation     = "(" | ")" | "{" | "}" | "[" | "]" 
                | ";" | ":" | "," | "?" | "@" ;
```

---

## 2. Syntactic Grammar

### 2.1 Program Structure

```ebnf
program         = { declaration } ;

declaration     = import_decl
                | export_decl
                | function_decl
                | struct_decl
                | enum_decl
                | impl_decl
                | interface_decl
                | type_alias_decl
                | macro_decl
                | variable_decl
                | module_decl
                | statement ;

macro_decl      = "macro" , identifier , "(" , [ identifier_list ] , ")"
                , "{" , expression , [ ";" ] , "}" ;
identifier_list = identifier , { "," , identifier } ;

(* Language macros are module-local, expression-only AST transforms. Arguments
   are structurally substituted parsed expressions, never source text. Duplicate
   parameters and statement/declaration bodies are rejected. A template may use
   only its parameters and lexically bound lambda/match names; external values
   and callables must be explicit parameters. Macro declarations cannot be
   imported or exported. *)

(* `#define`/`#if` directives are an earlier token-preprocessing phase. Their
   replacement output is lexed before this grammar runs, then language macros
   expand the resulting AST. The identifier immediately after `macro` and `@`
   is a language-macro name slot and is never replaced by a `#define`. *)
```

### 2.2 Import and Export

```ebnf
import_decl     = "import" , ( named_import
                | namespace_import
                | module_alias_import
                | bare_import ) ;
named_import    = "{" , import_list , "}" , "from" , module_path ;
namespace_import = "*" , "as" , identifier , "from" , module_path ;
module_alias_import = identifier , "from" , module_path ;
bare_import     = module_path , [ "as" , identifier ] ;
module_path     = string_literal | module_qualified_name ;
module_qualified_name = identifier , { "." , identifier } ;

import_list     = import_item , { "," , import_item } , [ "," ] ;
import_item     = identifier , [ "as" , identifier ] ;

export_decl     = "export" , ( exportable_decl
                | "{" , export_item , { "," , export_item } , [ "," ] , "}"
                  , [ "from" , string_literal ]
                | "*" , [ "as" , identifier ] , "from" , string_literal ) ;
exportable_decl = function_decl | struct_decl | enum_decl | interface_decl
                | type_alias_decl | variable_decl ;
export_item     = identifier , [ "as" , identifier ] ;

(* Named export lists are non-empty. Bare `export name`, `export default`, and
   exporting imports, modules, impl blocks, macros, or statements are invalid. *)

(* Module visibility *)
visibility      = [ "pub" , [ "(" , visibility_scope , ")" ] ] ;
visibility_scope = "crate" | "super" | "in" , visibility_path ;
visibility_path  = identifier , { "::" , identifier } ;

(* Canonical import patterns *)
(* import { PI, E, sqrt } from "std.math"; *)
(* import json from "std.json"; *)
(* import "startup/hooks"; *)

(* Legacy accepted spelling: import * as string from "std.string"; *)
```

### 2.3 Variable Declarations

```ebnf
variable_decl   = visibility , ( "let" | "mut" | "const" ) , var_binding , ";" ;
var_binding     = identifier , [ ":" , type_expr ] , [ "=" , expression ] ;

(* const requires an initializer and creates an immutable binding. *)
```

### 2.4 Function Declarations

```ebnf
function_decl   = visibility , ( "func" | "fn" ) , identifier , 
                  [ generic_params ] , param_list , 
                  [ "->" , type_expr ] , block ;

param_list      = "(" , [ parameter , { "," , parameter } , [ "," ] ] , ")" ;
parameter       = identifier , ":" , type_expr , [ "=" , expression ] ;

(* Generic parameters are parsed, resolved, and monomorphized by the active
   semantic/codegen pipeline. Backend-specific capability differences remain
   tracked by the language contract gates. *)
generic_params  = "<" , type_param , { "," , type_param } , ">" ;
type_param      = identifier , [ ":" , type_expr ] ;
```

### 2.5 Struct Declarations

```ebnf
struct_decl     = visibility , "struct" , identifier , [ generic_params ] , 
                  "{" , { struct_field } , "}" ;
struct_field    = visibility , identifier , ":" , type_expr , [ "," ] ;

(* Note: Methods can be added via impl blocks - see section 2.7 *)
```

### 2.6 Enum Declarations

```ebnf
enum_decl       = visibility , "enum" , identifier , [ generic_params ] , 
                  "{" , [ enum_members ] , "}" ;
enum_members    = enum_variant , { "," , enum_variant } , [ "," ] ;
enum_variant    = identifier , [ enum_variant_data ] ;
enum_variant_data = "(" , type_list , ")"  (* tuple payload *)
                  | "{" , field_list , "}" ; (* struct payload *)
field_list      = struct_field , { "," , struct_field } , [ "," ] ;
type_list       = type_expr , { "," , type_expr } ;
```

`enum_variant` is the executable grammar/AST ownership boundary for a unit,
tuple-payload, or struct-payload variant. `()` is not an empty tuple payload;
use the bare variant name for a unit variant. Payload type lists are non-empty.

### 2.7 Impl Blocks

```ebnf
impl_decl       = "impl" , [ generic_params ] , identifier , 
                  [ "<" , type_list , ">" ] , 
                  "{" , { method_decl } , "}" ;

method_decl     = visibility , ( "func" | "fn" ) , identifier , 
                  param_list , [ "->" , type_expr ] , block ;
```

### 2.8 Interface Declarations

```ebnf
interface_decl  = "interface" , identifier , [ generic_params ] , 
                  [ ":" , type_list ] , interface_body ;
interface_body  = "{" , { interface_member } , "}" ;
interface_member = method_sig | field_sig ;
method_sig      = ( "func" | "fn" ) , identifier , "(" , [ param_list ] , ")" , 
                  [ "->" , type_expr ] , ";" ;
field_sig       = identifier , ":" , type_expr , ";" ;
```

### 2.9 Type Alias

```ebnf
type_alias_decl = "type" , identifier , [ generic_params ] , "=" , type_expr , ";" ;
```

### 2.10 Module Declarations

```ebnf
module_decl     = "mod" , identifier , "{" , { declaration } , "}" ;
```

`mod` declares a nested namespace inside the current source unit; it is not a
file-loading form and does not replace `import`. The body contains declarations
only, nested modules are allowed, and members are resolved through qualified
scope names such as `math::add` and `math::nested::twice`. Runtime-bearing child
functions and globals are emitted into the current IR unit while retaining the
qualified semantic ownership used for lookup and collision checking.

### 2.11 Type Expressions

```ebnf
type_expr       = type ;

type            = function_type , [ "?" ]
                | nullable_primary , { "|" , nullable_primary } ;
nullable_primary = optional_type | type_primary ;
type_primary    = identifier
                | builtin_type
                | array_type
                | pointer_type
                | "&" , type_expr
                | generic_type
                | "(" , type_expr , ")" ;

builtin_type    = "int" | "float" | "string" | "bool" | "void" | "any" ;

array_type      = "[" , type_expr , [ ";" , integer_literal ] , "]" ;
function_type   = ( "func" | "fn" ) , "(" , [ type_list ] , ")" , "->" , type_expr ;
pointer_type    = "*" , type_expr ;
optional_type   = type_primary , "?" ;
generic_type    = type_qualified_name , generic_args ;
generic_args    = "<" , type_expr , { "," , type_expr } , ">" ;
type_qualified_name = identifier , { "::" , identifier } ;

(* Generic arguments are attached to a qualified named type as `Name<T>`;
   postfix array and non-null assertion type suffixes are not part of VJ syntax.
   `T?` is the optional form represented by `optional_type`; pointer and
   reference prefixes consume the complete type expression on their right. *)

(* Prefix pointer/reference operators consume the complete type expression to
   their right. `*T?` is pointer-to-nullable-T; nullable pointers/references and
   nullable function or union types require grouping, e.g. `(*T)?`. *)

Generic arguments consume complete `type_expr` values, so function types are
valid generic arguments, for example `CallbackBox<fn(int) -> int>`. The
function type's arrow and return type are mandatory; `fn(int)` is rejected.

```

---

## 3. Statements

### 3.1 Statement Types

```ebnf
statement       = block
                | expression_stmt
                | if_stmt
                | while_stmt
                | for_stmt
                | return_stmt
                | break_stmt
                | continue_stmt
                | defer_stmt
                | try_stmt
                | throw_stmt
                | empty_stmt ;

empty_stmt      = ";" ;
```

### 3.2 Block Statement

```ebnf
block           = "{" , { declaration } , "}" ;
```

### 3.3 Expression Statement

```ebnf
expression_stmt = expression , ";" ;
```

### 3.4 If Statement

```ebnf
if_stmt         = "if" , expression , block , 
                  { "elif" , expression , block } , 
                  [ "else" , block ] ;
```

### 3.5 While Statement

```ebnf
while_stmt      = "while" , expression , block ;
```

### 3.6 For Statement

```ebnf
for_stmt        = "for" , for_clause , block ;

for_clause      = for_c_style | for_in ;

(* C-style for: for i = 0; i < 10; i++ *)
for_c_style     = [ for_init ] , ";" , [ expression ] , ";" , [ expression ] ;
for_init        = variable_decl_no_semi | expression ;
variable_decl_no_semi = ( "let" | "const" ) , [ "mut" ] , var_binding ;

(* For-in: for item in collection *)
for_in          = identifier , "in" , expression ;

```

The condition and increment expressions in `for_c_style` are independently
optional. The two semicolon separators remain mandatory, so `for (;;)` and
`for (let i = 0; ; i++)` are valid while a missing separator is a syntax error.

### 3.7 Return Statement

```ebnf
return_stmt     = "return" , [ expression ] , ";" ;
```

### 3.8 Break and Continue

```ebnf
break_stmt      = "break" , [ identifier ] , ";" ;
continue_stmt   = "continue" , [ identifier ] , ";" ;
```

### 3.9 Try-Catch Statement

```ebnf
try_stmt        = "try" , block , 
                  { "catch" , "(" , identifier , [ ":" , type_expr ] , ")" , block } ,
                  [ "finally" , block ] ;

throw_stmt      = "throw" , expression , ";" ;
```

### 3.10 Match Expression

```ebnf
match_expr      = "match" , expression , "{" , { match_arm } , "}" ;
match_arm       = pattern , "=>" , ( expression | block ) , [ "," ] ;

pattern         = or_pattern , [ "if" , expression ] ;
or_pattern      = pattern_primary , { "|" , pattern_primary } ;
pattern_primary = wildcard_pattern
                | literal_or_range_pattern
                | identifier_pattern
                | tuple_pattern
                | array_pattern
                | struct_pattern
                | enum_pattern
                | "(" , pattern , ")" ;

wildcard_pattern = "_" ;
literal_or_range_pattern = literal , [ ( ".." | "..=" ) , literal ] ;
identifier_pattern = [ "mut" ] , identifier ;
tuple_pattern    = "(" , pattern , "," , pattern , { "," , pattern } , [ "," ] , ")" ;
array_pattern    = "[" , [ pattern , { "," , pattern } , [ "," , "..." , identifier ]
                   | "..." , identifier ] , [ "," ] , "]" ;
struct_pattern   = [ pattern_qualified_name ] , "{" , [ field_pattern , { "," , field_pattern } , [ "," ] ] , "}" ;
field_pattern    = identifier , [ ":" , pattern ] ;
enum_pattern     = pattern_qualified_name , [ "(" , [ pattern , { "," , pattern } ] , ")"
                                  | "{" , [ field_pattern , { "," , field_pattern } ] , "}" ] ;
pattern_qualified_name = identifier , { "::" , identifier } ;
```

`match` is an expression and may appear in a declaration initializer, return
value, nested arm value, or expression statement. A parser-internal wrapper may
share the match-arm implementation, but it is not part of this surface grammar
and is not documented as a second statement-level form.

`identifier @ pattern` is not VJ syntax. Pattern bindings are introduced by
identifier, tuple, array, struct, or enum payload patterns and are represented
explicitly in the pattern AST.

### 3.11 Defer Statement

```ebnf
defer_stmt      = "defer" , ( expression_stmt | block ) ;
```

---

## 4. Expressions

### 4.1 Expression Precedence (Lowest to Highest)

```ebnf
expression      = assignment_expr ;

(* Precedence 1: Assignment (right-to-left) *)
assignment_expr = conditional_expr , [ assign_op , assignment_expr ] ;

(* Precedence 2: Ternary conditional (right-to-left) *)
conditional_expr = or_expr , [ "?" , expression , ":" , conditional_expr ] ;

(* Precedence 3: Logical OR *)
or_expr         = and_expr , { "||" , and_expr } ;

(* Precedence 4: Logical AND *)
and_expr        = bitor_expr , { "&&" , bitor_expr } ;

(* Precedence 5: Bitwise OR *)
bitor_expr      = bitxor_expr , { "|" , bitxor_expr } ;

(* Precedence 6: Bitwise XOR *)
bitxor_expr     = bitand_expr , { "^" , bitand_expr } ;

(* Precedence 7: Bitwise AND *)
bitand_expr     = equality_expr , { "&" , equality_expr } ;

(* Precedence 8: Equality *)
equality_expr   = relational_expr , { ( "==" | "!=" ) , relational_expr } ;

(* Precedence 9: Relational *)
relational_expr = shift_expr , { ( "<" | ">" | "<=" | ">=" ) , shift_expr } ;

(* Precedence 10: Shift *)
shift_expr      = additive_expr , { ( "<<" | ">>" ) , additive_expr } ;

(* Precedence 11: Additive *)
additive_expr   = multiplicative_expr , { ( "+" | "-" ) , multiplicative_expr } ;

(* Precedence 12: Multiplicative *)
multiplicative_expr = power_expr , { ( "*" | "/" | "%" ) , power_expr } ;

(* Precedence 13: Exponentiation (right-to-left) *)
power_expr      = unary_expr , [ "**" , power_expr ] ;

(* Precedence 14: Unary (right-to-left) *)
unary_expr      = ( "!" | "-" | "+" | "~" | "++" | "--" ) , unary_expr
                | postfix_expr ;

(* Precedence 15: Postfix *)
postfix_expr    = primary_expr , { postfix_op } ;
postfix_op      = "++" | "--"
                | "(" , [ arg_list ] , ")"      (* function call *)
                | "[" , expression , "]"         (* index access *)
                | "." , identifier               (* member access *)
                | "::" , identifier ;            (* scope resolution *)
```

`typeof`, `instanceof`, `new`, `delete`, and value-level pointer operators are
reserved tokens. They are intentionally excluded from the executable expression
productions until their semantic and runtime owners are implemented.

### 4.2 Primary Expressions

```ebnf
primary_expr    = identifier
                | literal
                | "this"
                | grouping_expr
                | tuple_literal
                | array_literal
                | object_literal
                | comptime_expr
                | match_expr
                | macro_call
                | lambda_expr ;

grouping_expr   = "(" , expression , ")" ;
comptime_expr   = "comptime" , expression ;
macro_call      = "@" , identifier , [ "(" , [ arg_list ] , ")" ] ;

tuple_literal   = "(" , ")"
                | "(" , expression , "," , [ expression , { "," , expression } , [ "," ] ] , ")" ;
```

`(expr)` is always a grouping expression. `()` is the zero-element tuple literal.
A non-empty tuple literal starts only after the parser sees a comma inside the
parentheses, so `(value,)` and `(left, right)` are tuples while `(value)` is not.

`this` aliases the explicitly typed first receiver parameter required by a
struct method (`self: OwnerType`). `super` is reserved exclusively for the
`pub(super)` visibility scope; VJ has no class inheritance or `super`
expression. Interface conformance uses `impl Interface for Type`.

The parenthesized literal boundary is deterministic: `()` is the zero-element
tuple, `(expression)` is grouping, `(expression,)` is a one-element tuple, and
`(expression, expression)` is a tuple. `(,)` is invalid and is rejected during
parsing. Square brackets always introduce an array literal; `[a, b]` is never
reinterpreted as a tuple or grouping expression.

`comptime` accepts a pure expression. A leading object literal must be grouped,
for example `comptime ({ retries: 3, enabled: true })`, because an ungrouped
`comptime { ... }` is reserved as block syntax and is currently rejected during
semantic analysis. Compile-time statement blocks and compile-time control flow
are not part of the executable language contract yet.

### 4.3 Literals

```ebnf
literal         = integer_literal
                | float_literal
                | string_literal
                | char_literal
                | boolean_literal
                | null_literal ;
```

### 4.4 Array and Object Literals

```ebnf
array_literal   = "[" , [ element_list ] , "]" ;
element_list    = array_element , { "," , array_element } , [ "," ] ;
array_element   = expression | "..." , expression ;  (* spread requires an array *)

Array literals preserve their native array storage when passed through `any`.
`std.json.arrayGetValue` returns the stored element for native VJ arrays, so
reference values retain their alias; `std.json.clone` provides deep isolation.
`arrayPushValue`, `arraySetValue`, and `arrayLength` apply to both literal-backed
VJ arrays and JSON array handles. Array literal spread (`[...values]`) copies
elements from an array source left-to-right; non-array spread operands are
rejected during type checking.
Array equality is recursive value equality: lengths and elements must match,
including nested arrays; this rule is shared by VM and native lowering.

object_literal  = "{" , [ property_list ] , "}" ;
property_list   = property , { "," , property } , [ "," ] ;
property        = ( identifier | string_literal ) , ":" , expression
                | identifier   (* shorthand: { x } means { x: x } *)
                | "..." , expression ;  (* object spread; later keys win *)
```

`object_literal` creates an anonymous runtime object value. It is distinct from
typed struct and enum-variant literals such as `Point { x: 1 }` or
`Result::Ok { value: 1 }`, which require an explicit type or variant owner
before the `{ ... }`. JSON-style examples in the documentation use
`object_literal` syntax; they do not imply a separate JSON-only grammar branch.
Passing an object literal through a generic value parameter preserves the same
anonymous object contract; generic inference does not turn it into a typed
struct. The value may be wrapped in `any` and serialized through `std.json`,
while typed struct fields remain subject to the explicit struct boundary.
Object keys preserve source insertion order, and duplicate keys are rejected
during semantic analysis. A missing dynamic member evaluates to `null`.
`undefined` is an accepted spelling of the same null literal and serializes as
JSON `null`. `std.json.objectGet` returns an owned detached value; mutating it
does not mutate the source object. Use a direct object path or `objectSet` to
publish a replacement. `std.json.clone` is a deep copy with the same isolation
guarantee. Anonymous object literals have the standalone open type `object`
(a subtype of `any`). Implicit `any → T` assignment and bare `any` member
access are rejected; use `value as T` or `asObject`. There is still no separate
JSON literal grammar: parse,
stringify, clone, and wire conversion remain `std.json` APIs, while open-object
CRUD prefers `std.object`.

### 4.5 Lambda Expressions

```ebnf
lambda_expr     = "(" , [ param_list ] , ")" , "=>" , ( expression | block ) ;
```

### 4.6 Function Call and Arguments

```ebnf
arg_list        = argument , { "," , argument } , [ "," ] ;
argument        = [ identifier , "=" ] , expression ;  (* named argument *)
```

---

## 5. Operator Precedence Table

| Precedence | Operators | Associativity | Description |
|------------|-----------|---------------|-------------|
| 1 (lowest) | `= += -= *= /= %=` | Right | Assignment |
| 2 | `? :` | Right | Ternary conditional |
| 3 | `??` | Right | Nullish coalescing |
| 4 | `\|\|` | Left | Logical OR |
| 5 | `&&` | Left | Logical AND |
| 6 | `\|` | Left | Bitwise OR |
| 7 | `^` | Left | Bitwise XOR |
| 8 | `&` | Left | Bitwise AND |
| 9 | `== !=` | Left | Equality |
| 10 | `< > <= >=` | Left | Relational |
| 11 | `<< >>` | Left | Bitwise shift |
| 12 | `+ -` | Left | Addition/Subtraction |
| 13 | `* / %` | Left | Multiplication/Division |
| 14 | `**` | Right | Exponentiation |
| 15 | `! - ~ ++ --` | Right | Unary |
| 16 (highest) | `() [] . ?. ::` | Left | Postfix/Member access |

`??` and `?:` select the right-hand side only when the left is null/undefined
(not for `0`, `false`, or `""`). `?.` short-circuits member access when the
receiver is null/undefined and yields null. `..` and `..=` remain reserved
outside for-in range contexts until general range values exist. `instanceof`,
expression `typeof`, `new`, and `delete` are not part of the active expression
contract.

---

## 6. Automatic Semicolon Insertion

vjlanguage supports optional semicolons with automatic semicolon insertion (ASI):

1. A semicolon is automatically inserted when:
   - A line terminator is followed by an illegal token
   - A `}` is encountered
   - The end of file is reached

2. Semicolons are NOT inserted:
   - Before `else`, `elif`, `catch`, `finally`
   - Inside `for` clause (between `;`)
   - Before `.` or `[` on the next line

3. Tokens that trigger ASI when followed by newline:
   - Identifiers
   - Literals (numbers, strings, booleans)
   - `return`, `break`, `continue`, `throw`
   - `++`, `--`
   - `)`, `]`, `}`

---

## 7. Reserved Words

### 7.1 Current Keywords

```
as        break     catch     comptime  const     continue  defer
delete    elif      else      enum      export    false     finally
fn        for       from      func      get       if        impl
import    in        instanceof interface let       macro     match
mod       mut       new       null      operator  pub       readonly
return    set       static    struct    super     this      throw
true      try       type      typeof    undefined use       while
```

### 7.2 Future Keyword Candidates

These names are currently legal identifiers. They are design candidates, not
reserved words, until a complete lexer/parser/semantic contract is adopted.

```
abstract  async     await     class     debugger  default
do        extends   final     goto      implements override
package   private   protected public    switch     trait
virtual   volatile  with
yield
```

---

## 8. Grammar Examples

### 8.1 Hello World

```vj
func main() {
    println("Hello, vjlanguage!")
}
```

Parses as:
```
program
└── function_decl
    ├── identifier: "main"
    ├── param_list: []
    └── block
        └── expression_stmt
                └── call expression (AST node)
                ├── identifier: "println"
                └── arg_list
                    └── string_literal: "Hello, vjlanguage!"
```

### 8.2 Variable Declaration

```vj
func main() {
    let x: int = 42
    let mut name = "Alice"
    const PI = 3.14159
    println(x)
    println(name)
    println(PI)
}
```

### 8.3 Function with Parameters

```vj
func add(a: int, b: int) -> int {
    return a + b
}

func main() {
    println(add(2, 3))
}
```

### 8.4 Control Flow

```vj
func main() {
    let x = 1
    if x > 0 {
        println("positive")
    } elif x < 0 {
        println("negative")
    } else {
        println("zero")
    }
}
```

### 8.5 Loops

```vj
func main() {
    // C-style for
    for (mut i = 0; i < 3; i++) {
        println(i)
    }

    // For-in
    let collection = [3, 4]
    for item in collection {
        println(item)
    }

    // While
    mut running = true
    while running {
        println("running")
        running = false
    }
}
```

### 8.6 Struct Definition

```vj
import { sqrt } from "std.math"

struct Point {
    x: float
    y: float
    
    func distance(self: Point, other: Point) -> float {
        let dx = this.x - other.x
        let dy = this.y - other.y
        return sqrt(dx * dx + dy * dy)
    }
}

func main() {
    let origin = Point { x: 0.0, y: 0.0 }
    println(origin.distance(origin))
}
```

### 8.7 Lambda Expressions

```vj
func main() {
    let add = (a: int, b: int) => a + b
    let square = (x: int) => x * x
    let greet = (name: string) => {
        println("Hello, " + name)
    }
    println(add(2, 3))
    println(square(4))
    greet("VJ")
}
```

### 8.8 Enum and Pattern Matching

```vj
enum Option {
    Some(int),
    None
}

enum Result {
    Ok { value: int },
    Err { message: string }
}

func process(opt: Option) -> int {
    return match opt {
        Option::Some(x) => x * 2,
        Option::None => 0
    }
}

func main() {
    println(process(Option::Some(3)))
}
```

### 8.9 Numeric Division

```vj
func integerAverage(a: int, b: int) -> int {
    return (a + b) / 2
}

func floatingAverage(a: int, b: int) -> float {
    return (a + b) / 2.0
}

func main() {
    println(integerAverage(5, 2))
    println(floatingAverage(5, 2))
}
```

Division of two `int` operands returns `int` and truncates toward zero. If either
operand is `float`, the integer operand is promoted and the result is `float`.

### 8.10 Module Imports

```vj
// Named import
import { PI, E, sqrt, sin, cos } from "std.math"
import { len } from "std.string"

// Module alias import (canonical namespace binding)
import math from "std.math"

// Side-effect-only import
import "std.json"

// `import * as name from path` remains parser-compatible legacy syntax.
// New VJ code must use `import name from path` instead.

func main() {
    println(PI)  // Use imported constant
    let root = sqrt(16.0)
    let length = len("Hello")
    println(math.sqrt(root) + sin(0.0) + cos(0.0) + E * 0.0 + length * 0.0)
}
```

Historical dotted-brace forms such as `import std.math.{ PI }` are not part of
the current executable grammar contract.

---

## 9. Differences from Similar Languages

### vs JavaScript
- No `var`, only `let` and `mut` (not `let mut` but separate)
- `func` or `fn` instead of `function`
- Static typing with type annotations
- No automatic type coercion
- `elif` instead of `else if`
- Pattern matching with `match` expression

### vs TypeScript
- Different type annotation syntax
- `struct` for data structures (similar to interfaces)
- Native `enum` with variants
- `impl` blocks for methods (like Rust)
- No classes, use structs + impl instead

### vs Go
- `func`/`fn` with return type arrow (`->`)
- Generics with `<T>` syntax
- `let`/`mut` instead of `:=`
- Pattern matching
- More expression-oriented

### vs Rust
- Simpler ownership model (garbage collected)
- No borrow checker
- More familiar C-like syntax
- Implicit returns in expressions
- Module system similar but simpler

---

## 10. Known Limitations and Issues

### 10.1 Module System

The module system is owned by `import`, `export`, `from`, `as`, `pub`, and
`mod`. Current status:
- ✅ `import` / `export` / `from` / `as` - active binding and re-export forms
- ✅ `pub` visibility modifier - parsed and checked
- ✅ `mod` nested declaration - parser, semantic qualified-symbol ownership, receiver dispatch, and IR lowering are explicit; combined VM/native coverage includes nested `::` access and `pub(super)` visibility
- ❌ `use` declarations - reserved and rejected; use `import` for bindings

### 10.3 Generics

Generic parameters are parsed and monomorphization is implemented:
- ✅ Generic syntax parsing: `func foo<T>(x: T) -> T`
- ✅ Type parameter constraints
- ✅ Full monomorphization (`src/codegen/monomorph.cpp` — resolves type expressions, instantiates concrete types)

### 10.4 Pattern Matching

Pattern matching is implemented across the parser, semantic, VM, and native paths:
- ✅ Basic patterns: literals, identifiers, wildcards
- ✅ Unit, tuple-payload, and struct-payload enum variant matching
- ✅ Tuple and array patterns
- ✅ Guard expressions (`if` conditions) with boolean validation and binding scope
- ✅ OR-pattern binding consistency and branch-specific runtime values
- ✅ Enum exhaustiveness diagnostics distinguish full payload coverage from literal/guarded subsets

---

## 11. Changelog

- **v1.2** (2026-02-04): Implementation-verified update
  - Added known limitations section
  - Updated keywords to match actual implementation (pub, mod, use, defer, etc.)
  - Corrected variable declaration syntax (let/mut instead of let/const)
  - Added match statement grammar
  - Added defer statement
  - Added pattern matching details
  - Documented the historical division/coercion limitation (removed after the numeric contract fix)
- **v1.1** (2026-01-29): Stage 1 specification
  - Added enum, impl, and pattern matching
- **v1.0** (2026-01-09): Initial EBNF grammar specification
  - Complete lexical grammar
  - Full syntactic grammar
  - Operator precedence table
  - ASI rules
  - Grammar examples
