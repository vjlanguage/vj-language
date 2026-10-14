# Plan: Add `vj dump` CLI Command

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Add a unified `vj dump <option> <file>` command to inspect compiler internals at each pipeline stage.

### Usage

```
vj dump --tokens <file>         # Dump lexer tokens
vj dump --ast <file>            # Dump AST (colored tree, default)
vj dump --ast-json <file>       # Dump AST as JSON
vj dump --ast-dot <file>        # Dump AST as Graphviz DOT
vj dump --ir <file>             # Dump IR
vj dump --bc <file>             # Dump bytecode disassembly
vj dump --all <file>            # Dump all stages
```

## Current State

### Existing Infrastructure (already implemented)

| Component | Location | Functions |
|-----------|----------|-----------|
| AST text printer | src/parser/ast_visualizer.c (unavailable retained target: `../../src/parser/ast_visualizer.c#L1419`) | `ast_print_tree(program)` |
| AST JSON printer | src/parser/ast_visualizer.c (unavailable retained target: `../../src/parser/ast_visualizer.c#L1432`) | `ast_print_json(program)` |
| AST DOT (Graphviz) | src/parser/ast_visualizer.c (unavailable retained target: `../../src/parser/ast_visualizer.c#L1426`) | `ast_print_dot(program)` |
| AST expr printer | src/parser/ast.c (unavailable retained target: `../../src/parser/ast.c#L1247`) | `ast_print_expr(expr, indent)` |
| IR module printer | src/ir/ir.c (unavailable retained target: `../../src/ir/ir.c#L608`) | `ir_print_module(module)` |
| IR function printer | src/ir/ir.c (unavailable retained target: `../../src/ir/ir.c#L580`) | `ir_print_function(func)` |
| IR instruction printer | src/ir/ir.c (unavailable retained target: `../../src/ir/ir.c#L523`) | `ir_print_instruction(inst)` |
| BC disassembler | src/codegen/bytecode.c (unavailable retained target: `../../src/codegen/bytecode.c#L906`) | `bc_print_disassembly(module)` |
| BC function disasm | src/codegen/bytecode.c (unavailable retained target: `../../src/codegen/bytecode.c#L818`) | `bc_disassemble_function(module, idx, fn, ctx)` |
| BC instruction disasm | src/codegen/bytecode.c (unavailable retained target: `../../src/codegen/bytecode.c#L772`) | `bc_disassemble_instruction(code, offset, buf, size)` |
| BC stats printer | src/codegen/bytecode.c (unavailable retained target: `../../src/codegen/bytecode.c#L715`) | `bc_print_stats(stats)` |

### Current CLI Commands

```
vj run <file>       — Full pipeline: parse → semantic → IR → bytecode → VM
vj lex <file>       — Lexer only: show tokens
vj debug <file>     — Debug server
vj help / version   — Info
```

**Missing**: No way to dump AST, IR, or bytecode from the CLI.

## Implementation Plan

### Step 1: Parse `dump` subcommand and options

Add a single `dump` handler in `main()` that parses options:

```c
// Handle dump subcommand
if (strcmp(argv[1], "dump") == 0) {
    if (argc < 4) {
        fprintf(stderr, "Usage: vj dump <option> <filename>\n");
        fprintf(stderr, "Options:\n");
        fprintf(stderr, "  --tokens     Dump lexer tokens\n");
        fprintf(stderr, "  --ast        Dump AST (colored tree)\n");
        fprintf(stderr, "  --ast-json   Dump AST as JSON\n");
        fprintf(stderr, "  --ast-dot    Dump AST as Graphviz DOT\n");
        fprintf(stderr, "  --ir         Dump IR\n");
        fprintf(stderr, "  --bc         Dump bytecode disassembly\n");
        fprintf(stderr, "  --all        Dump all stages\n");
        return 1;
    }

    const char* option = argv[2];
    const char* filename = argv[3];

    typedef enum {
        DUMP_TOKENS,
        DUMP_AST, DUMP_AST_JSON, DUMP_AST_DOT,
        DUMP_IR,
        DUMP_BC,
        DUMP_ALL
    } DumpMode;

    DumpMode mode;
    if (strcmp(option, "--tokens") == 0)        mode = DUMP_TOKENS;
    else if (strcmp(option, "--ast") == 0)      mode = DUMP_AST;
    else if (strcmp(option, "--ast-json") == 0) mode = DUMP_AST_JSON;
    else if (strcmp(option, "--ast-dot") == 0)  mode = DUMP_AST_DOT;
    else if (strcmp(option, "--ir") == 0)       mode = DUMP_IR;
    else if (strcmp(option, "--bc") == 0)       mode = DUMP_BC;
    else if (strcmp(option, "--all") == 0)      mode = DUMP_ALL;
    else {
        fprintf(stderr, "Error: Unknown dump option '%s'\n", option);
        return 1;
    }

    // Run pipeline up to the required stage, then print
    // ...
}
```

### Step 2: Run pipeline to the required depth

Each option stops the pipeline at a different phase:

| Option | Lex | Parse | Semantic | IR | Bytecode | Print function |
|--------|-----|-------|----------|----|----------|----------------|
| `--tokens` | ✓ | — | — | — | — | `print_token()` (existing loop) |
| `--ast` | ✓ | ✓ | — | — | — | `ast_print_tree(ast)` |
| `--ast-json` | ✓ | ✓ | — | — | — | `ast_print_json(ast)` |
| `--ast-dot` | ✓ | ✓ | — | — | — | `ast_print_dot(ast)` |
| `--ir` | ✓ | ✓ | ✓ | ✓ | — | `ir_print_module(module)` |
| `--bc` | ✓ | ✓ | ✓ | ✓ | ✓ | `bc_print_disassembly(module)` |
| `--all` | ✓ | ✓ | ✓ | ✓ | ✓ | all of the above |

Pipeline logic:

```c
char* source = read_file(filename);

// Tokens
if (mode == DUMP_TOKENS || mode == DUMP_ALL) {
    printf("=== Tokens ===\n");
    Lexer lex; lexer_init(&lex, source);
    while (true) { Token t = lexer_next_token(&lex); print_token(&t); if (t.type == TOKEN_EOF) break; }
    if (mode == DUMP_TOKENS) { free(source); return 0; }
}

// Parse
Arena* arena = arena_create(16 * 1024 * 1024);
Lexer lexer; lexer_init(&lexer, source);
Preprocessor* pp = preprocessor_create(arena);
if (pp) preprocessor_add_predefined_macros(pp, filename);
Parser parser; parser_init_with_preprocessor(&parser, &lexer, arena, pp);
ASTProgram* ast = parser_parse(&parser);
if (parser_had_error(&parser) || !ast) { /* print errors, cleanup, return 1 */ }

if (mode == DUMP_AST || mode == DUMP_ALL) {
    printf("=== AST ===\n");
    ast_print_tree(ast);
}
if (mode == DUMP_AST_JSON) { ast_print_json(ast); free(source); arena_destroy(arena); return 0; }
if (mode == DUMP_AST_DOT)  { ast_print_dot(ast);  free(source); arena_destroy(arena); return 0; }
if (mode == DUMP_AST)      { free(source); arena_destroy(arena); return 0; }

// Semantic analysis
// ... (reuse existing code from run path) ...

if (mode == DUMP_IR || mode == DUMP_ALL) {
    printf("=== IR ===\n");
    ir_print_module(ir_module);
}
if (mode == DUMP_IR) { /* cleanup, return 0 */ }

// Bytecode
// ... (reuse existing code from run path) ...

if (mode == DUMP_BC || mode == DUMP_ALL) {
    printf("=== Bytecode ===\n");
    bc_print_disassembly(bc_module);
}
// cleanup, return 0
```

### Step 3: Update help text

```
COMMANDS:
  run <file>                Compile and run file
  lex <file>                Show tokens from file
  dump <option> <file>      Dump compiler internals
  debug <file>              Start debug server
  help                      Show this help message
  version                   Show version information

DUMP OPTIONS:
  --tokens     Lexer tokens
  --ast        AST (colored tree)
  --ast-json   AST as JSON
  --ast-dot    AST as Graphviz DOT
  --ir         IR (intermediate representation)
  --bc         Bytecode disassembly
  --all        All stages
```

### Step 4: Deprecate standalone `lex` command (optional)

`vj lex <file>` is now equivalent to `vj dump --tokens <file>`. Keep `lex` as an alias for backward compatibility but document `dump --tokens` as the canonical form.

## Implementation Details

### File to modify

Only one file: **src/main.c (unavailable retained target: `../../src/main.c`)**

### Headers needed

Already included in `main.c`:
- `vj/parser.h` — for AST types
- `vj/ir_builder.hpp` — for IR types

May need to add:
```c
#include "vj/ast_visualizer.hpp"  // for ast_print_tree, ast_print_json, ast_print_dot
```

## Estimated Effort

~100 lines of code in `src/main.c`. All printer functions already exist. This is purely CLI wiring.

## Testing

```bash
# Tokens
vj dump --tokens examples/hello.vj

# AST formats
vj dump --ast examples/hello.vj
vj dump --ast-json examples/hello.vj
vj dump --ast-dot examples/hello.vj > hello.dot && dot -Tpng hello.dot -o hello.png

# IR
vj dump --ir examples/hello.vj

# Bytecode disassembly
vj dump --bc examples/hello.vj

# All stages at once
vj dump --all examples/hello.vj

# Verify existing commands still work
vj run examples/hello.vj
vj lex examples/hello.vj
```
