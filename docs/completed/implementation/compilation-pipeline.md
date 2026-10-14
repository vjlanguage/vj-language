# Compilation Pipeline Updates

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
The VJ compiler uses a multi-pass pipeline architecture converting source code through lexical analysis, parsing, semantic analysis, IR generation, and bytecode emission. Stage 8 updates include module system integration, exception handling, interface checking, type aliases, and enhanced type checking.

**Status**: ✅ **Parsing Complete, Semantic Analysis Partial** - All syntax features parsed, semantic passes partially integrated

## Pipeline Architecture

```
Source Code (.vj)
    ↓
[1] Preprocessor → Macro expansion, conditional compilation
    ↓
[2] Lexer → Token stream
    ↓
[3] Parser → Abstract Syntax Tree (AST)
    ↓
[4] Semantic Analysis (3 passes):
    Pass 1: Declaration Collection
    Pass 2: Type Resolution
    Pass 3: Validation & Type Checking
    ↓
[5] IR Builder → Intermediate Representation (SSA form)
    ↓
[6] IR Optimizer → Optimization passes (optional)
    ↓
[7] Bytecode Emitter → VM bytecode
    ↓
[8] VM Execution → Runtime execution
```

## Stage Details

### 1. Preprocessor (`src/lexer/preprocessor.c`)

**Purpose**: Macro expansion, conditional compilation, predefined macros

**Features Added in Stage 8:**
- Complete `#define` / `#undef` support
- Conditional compilation (`#if` / `#elif` / `#else` / `#endif`)
- Nested conditionals (stack-based tracking)
- `defined()` operator
- Predefined macros: `__FILE__`, `__LINE__`, `__DATE__`, `__TIME__`, platform detection

**Data Flow:**
```
Raw Source → Preprocessor Context → Macro Table → Expanded Source
```

**Key Functions:**
- `preprocessor_create()` - Initialize preprocessor
- `preprocessor_define()` - Define macro
- `preprocessor_expand()` - Expand macro references
- `preprocessor_process_directive()` - Handle #directives

**Performance:**
- Hash-table macro storage (O(1) lookup)
- Single-pass expansion
- Arena allocation (no fragmentation)

### 2. Lexer (`src/lexer/lexer.c`)

**Purpose**: Convert source text into token stream

**Tokens Added in Stage 8:**
- `import`, `export`, `from`, `as`, `mod`, `use`, `pub`
- `try`, `catch`, `finally`, `throw`
- `interface`, `impl`
- `type` (type alias)
- `::` (namespace resolution operator)

**Data Flow:**
```
Source Text → Character Stream → Token Stream → Parser
```

**Key Functions:**
- `lexer_create()` - Initialize lexer
- `lexer_next_token()` - Get next token
- `lexer_peek_token()` - Look ahead without consuming

**Performance:**
- Linear time O(n) where n = source length
- Zero-copy token references (lexeme points into source)
- Lazy evaluation (tokens generated on demand)

### 3. Parser (`src/parser/*.c`)

**Purpose**: Build Abstract Syntax Tree from tokens

**Major Components:**
- `src/parser/parser.c` - Main parser driver
- `src/parser/expression.c` - Expression parsing (Pratt parser)
- `src/parser/statement.c` - Statement parsing
- `src/parser/declaration.c` - Declaration parsing

**Grammar Extensions in Stage 8:**

**Module System:**
```vj
import { a, b } from "module"
import * as mod from "module"
export func foo() { ... }
export { a, b }
mod name { ... }
use module::item
```

**Exception Handling:**
```vj
try {
    // code
} catch (e: TypeError) {
    // handle
} finally {
    // cleanup
}
throw expression
```

**Interfaces:**
```vj
interface Drawable {
    func draw(): void
    let x: int
}

impl Drawable for MyStruct {
    func draw(): void { ... }
}
```

**Type Aliases:**
```vj
type MyInt = int
type Vec<T> = Array<T>
type Callback = (int) -> void
```

**Data Flow:**
```
Token Stream → Recursive Descent Parser → AST Nodes → ASTProgram
```

**AST Node Types Added:**
- `DECL_IMPORT` / `DECL_EXPORT` / `DECL_MODULE` / `DECL_USE`
- `STMT_TRY` / `STMT_THROW`
- `DECL_INTERFACE` / `DECL_IMPL`
- `DECL_TYPE_ALIAS`
- `EXPR_NAMESPACE` (for `::` operator)

**Performance:**
- Recursive descent (O(n) tokens)
- Pratt parser for expressions (efficient precedence)
- Arena allocation for AST nodes (no per-node malloc)
- Zero-copy name references

### 4. Semantic Analysis (`src/semantic/semantic_analyzer.c`)

**Purpose**: Multi-pass analysis for type checking, symbol resolution, validation

#### Pass 1: Declaration Collection (Lines 1258-1380)

**Purpose**: Register all declarations in symbol table before resolving types

**Operations:**
- Collect function signatures
- Register struct/enum/interface names
- Register global variables
- Register type aliases
- Register module declarations
- Build dependency graph

**Key Functions:**
- `semantic_collect_decl()` - Process single declaration
- Symbol table: `symbol_table_insert()`

**Module System Integration:**
```c
case DECL_IMPORT:
    // Register imported symbols for name resolution
    module_loader_load(analyzer->module_loader, import->module_path);
    register_imported_symbols(analyzer, import);
    break;

case DECL_MODULE:
    // Create module scope
    push_module_scope(analyzer, module->name);
    for (size_t i = 0; i < module->decl_count; i++) {
        semantic_collect_decl(analyzer, module->declarations[i]);
    }
    pop_module_scope(analyzer);
    break;
```

**Interface Collection:**
```c
case DECL_INTERFACE:
    // Register interface type
    Type* interface_type = type_interface_create(analyzer->type_ctx, 
                                                 interface->name,
                                                 interface->name_length);
    symbol_table_insert(analyzer->symbols, interface->name, interface_type);
    break;
```

**Type Alias Collection:**
```c
case DECL_TYPE_ALIAS:
    // Register alias name (target resolved in Pass 2)
    Type* alias_type = type_alias_create(analyzer->type_ctx,
                                         alias->name,
                                         alias->name_length,
                                         NULL);  // Target NULL initially
    symbol_table_insert(analyzer->symbols, alias->name, alias_type);
    break;
```

#### Pass 2: Type Resolution (Lines 1790-2400)

**Purpose**: Resolve all type references and build complete type information

**Operations:**
- Resolve function parameter/return types
- Resolve struct field types
- Resolve type alias targets
- Resolve interface method signatures
- Resolve base interface types
- Resolve generic constraints
- Resolve import/export types

**Key Functions:**
- `semantic_resolve_decl()` - Resolve declaration types
- `semantic_resolve_expr_types()` - Resolve expression types
- `resolve_type_reference()` - Convert AST type to Type*

**Type Alias Resolution:**
```c
case DECL_TYPE_ALIAS:
    // Resolve target type
    Type* target_type = resolve_type_reference(analyzer, alias->target_type_ast);
    if (!target_type) {
        semantic_error(analyzer, "Undefined type", line, col);
        break;
    }
    
    // Update alias type
    alias->type->as.alias.target_type = target_type;
    
    // Resolve generic parameters if present
    if (alias->type_param_count > 0) {
        for (size_t i = 0; i < alias->type_param_count; i++) {
            resolve_type_param_constraint(analyzer, &alias->type_params[i]);
        }
    }
    break;
```

**Interface Resolution:**
```c
case DECL_INTERFACE:
    TypeInterface* iface = &interface_type->as.interface;
    
    // Resolve base interface types
    for (size_t i = 0; i < interface->base_count; i++) {
        Type* base_type = resolve_type_reference(analyzer, interface->bases[i]);
        if (!base_type || base_type->kind != TYPE_INTERFACE) {
            semantic_error(analyzer, "Base must be an interface", line, col);
            continue;
        }
        iface->base_interfaces[i] = base_type;
    }
    
    // Resolve method signatures
    for (size_t i = 0; i < interface->method_count; i++) {
        resolve_method_signature(analyzer, &interface->methods[i]);
    }
    
    // Resolve field types
    for (size_t i = 0; i < interface->field_count; i++) {
        iface->fields[i].type = resolve_type_reference(analyzer, 
                                                       interface->fields[i].type_ast);
    }
    break;
```

**Generic Constraint Resolution:**
```c
static void resolve_type_param_constraint(SemanticAnalyzer* analyzer, 
                                         TypeParam* param) {
    if (param->constraint_ast) {
        param->constraint = resolve_type_reference(analyzer, param->constraint_ast);
        
        // Validate constraint is an interface or union
        if (param->constraint->kind != TYPE_INTERFACE &&
            param->constraint->kind != TYPE_UNION) {
            semantic_error(analyzer, 
                          "Constraint must be an interface or union", 
                          line, col);
        }
    }
}
```

#### Pass 3: Validation & Type Checking (Lines 2425-5876)

**Purpose**: Validate semantics, check types, enforce constraints

**Operations:**
- Type check expressions
- Validate function calls
- Check interface implementations
- Validate generic instantiations
- Check circular dependencies (interfaces, type aliases)
- Validate exception handling
- Check exhaustiveness (pattern matching, enums)

**Key Functions:**
- `semantic_validate_decl()` - Validate declaration
- `semantic_validate_stmt()` - Validate statement
- `semantic_validate_expr()` - Validate expression
- `type_checker_check_expr()` - Type check expression

**Interface Implementation Validation:**
```c
case DECL_IMPL:
    // Resolve interface type
    Type* interface_type = resolve_type_reference(analyzer, impl->interface_ast);
    Type* struct_type = resolve_type_reference(analyzer, impl->struct_ast);
    
    if (!interface_type || interface_type->kind != TYPE_INTERFACE) {
        semantic_error(analyzer, "Not an interface", line, col);
        break;
    }
    
    if (!struct_type || struct_type->kind != TYPE_STRUCT) {
        semantic_error(analyzer, "Not a struct", line, col);
        break;
    }
    
    // Verify all interface methods are implemented
    if (!verify_impl_methods(analyzer, impl, interface_type, line, col)) {
        semantic_error(analyzer, "Missing interface methods", line, col);
    }
    
    // Add interface to struct's implementation list
    type_struct_add_interface(struct_type, interface_type);
    break;
```

**Generic Constraint Validation:**
```c
static bool validate_generic_instantiation(SemanticAnalyzer* analyzer,
                                          Type* generic_type,
                                          Type** type_args,
                                          size_t arg_count) {
    TypeFunction* fn = &generic_type->as.function;
    
    if (arg_count != fn->type_param_count) {
        semantic_error(analyzer, "Wrong number of type arguments", line, col);
        return false;
    }
    
    for (size_t i = 0; i < arg_count; i++) {
        Type* constraint = fn->type_params[i].constraint;
        if (constraint && !type_satisfies_constraint(analyzer->type_ctx, 
                                                     type_args[i], 
                                                     constraint)) {
            semantic_error(analyzer, 
                          "Type does not satisfy constraint",
                          line, col);
            return false;
        }
    }
    
    return true;
}
```

**Circular Dependency Detection:**
```c
static bool check_circular_interface_inheritance(SemanticAnalyzer* analyzer,
                                                Type* interface_type,
                                                Type* base_type) {
    // DFS with visited set
    bool visited[32] = {0};  // Max 32 levels deep
    return check_circular_helper(interface_type, base_type, visited, 0);
}
```

**Exception Handling Validation:**
```c
case STMT_TRY:
    // Validate try block
    semantic_validate_stmt(analyzer, try_stmt->try_body);
    
    // Validate catch clauses
    for (size_t i = 0; i < try_stmt->catch_count; i++) {
        ASTCatchClause* catch_clause = &try_stmt->catch_clauses[i];
        
        // Resolve exception type
        if (catch_clause->type_name) {
            Type* exception_type = resolve_type_reference(analyzer, 
                                                         catch_clause->type_ast);
            if (!exception_type) {
                semantic_error(analyzer, "Undefined exception type", line, col);
            }
        }
        
        // Push catch variable into scope
        push_scope(analyzer);
        symbol_table_insert(analyzer->symbols, 
                          catch_clause->var_name,
                          exception_type);
        
        semantic_validate_stmt(analyzer, catch_clause->body);
        pop_scope(analyzer);
    }
    
    // Validate finally block
    if (try_stmt->finally_body) {
        semantic_validate_stmt(analyzer, try_stmt->finally_body);
    }
    break;
```

### 5. IR Builder (`src/ir/ir_builder.c`)

**Purpose**: Convert AST to SSA-form Intermediate Representation

**IR Extensions in Stage 8:**

**Exception Handling IR:**
```c
IR_TRY_BEGIN       // Mark try block entry
IR_TRY_END         // Mark try block exit
IR_LANDINGPAD      // Exception landing pad (receives exception)
IR_CATCH_BEGIN     // Mark catch block entry
IR_CATCH_END       // Mark catch block exit
IR_FINALLY_BEGIN   // Mark finally block entry
IR_FINALLY_END     // Mark finally block exit
IR_THROW           // Throw exception
```

**Exception Handler Tables:**
```c
typedef struct IRExceptionHandler {
    IRBasicBlock* try_begin;
    IRBasicBlock* try_end;
    IRBasicBlock** catch_blocks;
    IRType** catch_types;
    size_t catch_count;
    IRBasicBlock* finally_block;
} IRExceptionHandler;
```

**Module System IR:**
- Module initialization functions
- Import resolution at IR level
- Cross-module symbol references

**Interface Method Dispatch:**
- Virtual dispatch tables (vtables) for interfaces
- Method lookup by interface ID

### 6. Bytecode Emitter (`src/codegen/bytecode_emitter.c`)

**Purpose**: Convert IR to VM bytecode

**Bytecode Instructions Added:**
```c
BC_TRY             // [catch_offset:2] [finally_offset:2]
BC_TRY_END         // End try block
BC_CATCH           // Start catch (pushes exception)
BC_FINALLY         // Start finally
BC_FINALLY_END     // End finally
BC_THROW           // Throw (pops exception value)
```

**Offset Patching:**
```c
// Try blocks emit with placeholder offsets
bc_emit_op(ctx->module, BC_TRY);
uint32_t catch_pos = bc_get_code_pos(ctx->module);
emit_u16(ctx->module, 0);  // Placeholder catch offset
uint32_t finally_pos = bc_get_code_pos(ctx->module);
emit_u16(ctx->module, 0);  // Placeholder finally offset

// Later: patch with actual offsets
patch_u16(ctx->module, catch_pos, catch_block_offset);
patch_u16(ctx->module, finally_pos, finally_block_offset);
```

### 7. VM Execution (`src/vm/vm.c`)

**Purpose**: Execute bytecode

**VM Extensions:**
- Exception handler stack
- Stack unwinding on throw
- Finally block execution during unwinding
- Stack trace generation

**Exception Handler Stack:**
```c
typedef struct VjExceptionHandler {
    uint32_t handler_pc;
    uint32_t finally_pc;
    uint32_t stack_size;
    struct VjExceptionHandler* next;
} VjExceptionHandler;
```

## Memory Management

**Arena Allocation:**
- All compilation data structures use arena allocation
- No per-object malloc/free overhead
- Automatic bulk deallocation after compilation
- Cache-friendly sequential allocation

**Memory Limits:**
- Default: 2GB (configurable via `VJ_MEMORY_LIMIT_MB`)
- Checked after each major pass
- Prevents runaway memory usage
- Useful for detecting infinite loops in macros

## Error Handling & Reporting

**Error Categories:**
- Lexer errors: Invalid tokens, unterminated strings
- Parser errors: Syntax errors, unexpected tokens
- Semantic errors: Type mismatches, undefined symbols, circular dependencies
- Constraint errors: Generic constraint violations
- Import errors: Module not found, circular imports

**Error Recovery:**
- Parser: Synchronization at statement boundaries
- Semantic: Continue analysis after errors (collect all errors)
- Configurable: Stop on first error vs. show all errors

**Error Reporting Format:**
```
Error: Type mismatch
  at example.vj:42:15
  | func foo(x: int) -> string {
  |     return x + 1;
  |            ^
  | Expected: string
  | Got: int
```

## Performance Characteristics

### Compilation Time Complexity

| Phase | Complexity | Notes |
|-------|-----------|-------|
| Preprocessing | O(n) | n = source size |
| Lexing | O(n) | Linear scan |
| Parsing | O(n) | Recursive descent |
| Semantic (Pass 1) | O(d) | d = declarations |
| Semantic (Pass 2) | O(d × t) | t = avg type complexity |
| Semantic (Pass 3) | O(e) | e = expressions |
| IR Generation | O(n) | n = AST nodes |
| Bytecode Emission | O(i) | i = IR instructions |

### Memory Usage

| Phase | Memory | Notes |
|-------|--------|-------|
| Source | n bytes | Original source text |
| Tokens | O(n) | Token array |
| AST | O(n) | Tree structure |
| Symbol Table | O(d) | Hash table |
| Type System | O(t) | Type cache |
| IR | O(n) | SSA form |
| Bytecode | O(i) | Instruction array |

**Peak Memory**: Typically 3-5x source file size for all structures combined

## Optimization Opportunities

### Current Optimizations
- Type cache (avoid duplicate types)
- Symbol table hash lookup (O(1) average)
- Arena allocation (bulk deallocation)
- Zero-copy token references
- Lazy type resolution

### Future Optimizations
- Incremental compilation (recompile only changed modules)
- Parallel semantic analysis (analyze independent modules concurrently)
- Type inference caching
- Dead code elimination
- Constant folding
- Inline expansion

## Testing & Validation

### Test Coverage by Pipeline Stage

| Stage | Coverage | Test Files |
|-------|---------|-----------|
| Preprocessor | 100% | test_preprocessor.c (14 tests) |
| Lexer | 95% | Various lexer tests |
| Parser (modules) | 95% | test_module_coverage.c (16 tests) |
| Parser (exceptions) | 95% | testException_parsing.c (15 tests) |
| Parser (operators) | 95% | test_operators.c (38 tests) |
| Parser (type aliases) | 95% | test_type_alias_coverage.c (11 tests) |
| Semantic (interfaces) | 30% | Basic tests, needs expansion |
| Type System | 90% | Various semantic tests |
| IR Generation | 70% | Integration tests |
| Bytecode | 85% | VM tests |

## Known Issues & Future Work

### Current Limitations
1. **Semantic analysis incomplete for modules**
   - Parsing complete, runtime loading partial
   - Cross-module type resolution needs work

2. **Interface implementation checking basic**
   - Structural checking works
   - Need better error messages

3. **Type inference partial**
   - Local variables inferred
   - Full Hindley-Milner not implemented

4. **IR optimization minimal**
   - No dead code elimination
   - No constant folding
   - No inline expansion

### Future Enhancements
1. Incremental compilation
2. Parallel semantic analysis
3. Better error recovery
4. More optimization passes
5. Debug info generation
6. Source maps

## Configuration

### Environment Variables
- `VJ_MEMORY_LIMIT_MB` - Memory limit (default: 2048)
- `VJ_VERBOSE_MEMORY` - Show memory usage per stage
- `VJ_STOP_ON_ERROR` - Stop after first error
- `VJ_SHOW_TIMINGS` - Show compilation timings

### Semantic Config
```c
typedef struct {
    bool run_declaration_collection;
    bool run_type_resolution;
    bool run_validation;
    bool stop_on_first_error;
    bool warnings_as_errors;
    bool show_all_errors;
    bool enable_profiling;
} SemanticConfig;
```

## Files Modified/Created

### Core Pipeline
- `src/main.c` - Compiler driver (667 lines)
- `src/lexer/preprocessor.c` - Preprocessing (complete)
- `src/lexer/lexer.c` - Lexical analysis
- `src/parser/*.c` - Parsing (statement.c, expression.c, declaration.c)
- `src/semantic/semantic_analyzer.c` - Semantic analysis (5876 lines, 3-pass)
- `src/semantic/type_checker.c` - Type checking (3600+ lines)
- `src/semantic/type_compat.c` - Type compatibility (2100+ lines)
- `src/ir/ir_builder.c` - IR generation
- `src/codegen/bytecode_emitter.c` - Bytecode emission (1404 lines)
- `src/vm/vm.c` - VM execution

### New Headers
- `include/vj/preprocessor.hpp` - Preprocessor API
- `include/vj/module.hpp` - Module system API (557 lines)
- `include/vj/exceptions.hpp` - Exception runtime API (210 lines)
- `include/vj/type_compat.hpp` - Type compatibility API (516 lines)

## References

### Design Documents
- `docs/stages/stage8-todo.md` - Stage 8 requirements
- `docs/implementation/module-loader-architecture.md` - Module system details
- `docs/implementation/exception-handling-implementation.md` - Exception handling details
- `docs/implementation/type-system-internals.md` - Type system details

## Summary

The VJ compilation pipeline provides a robust multi-stage architecture:
- ✅ Complete preprocessing (macros, conditionals)
- ✅ Full lexing with Stage 8 tokens
- ✅ Complete parsing (all Stage 8 syntax)
- ✅ Three-pass semantic analysis (declaration collection, type resolution, validation)
- ✅ Exception handling IR and bytecode generation
- ✅ Type system with generics, interfaces, aliases
- ⚠️ Module system runtime loading partial
- ⚠️ Interface checking needs more tests
- ⚠️ IR optimizations minimal

The architecture is extensible and supports future enhancements like incremental compilation, parallel analysis, and advanced optimizations.
