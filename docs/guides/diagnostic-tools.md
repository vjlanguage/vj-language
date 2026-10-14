# Diagnostic Tools

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the diagnostic tools available in the VJ Language compiler for analyzing, debugging, and understanding code behavior.

## Table of Contents

- [Overview](#overview)
- [CLI Diagnostic Commands](#cli-diagnostic-commands)
- [Compiler Diagnostics](#compiler-diagnostics)
- [Runtime Diagnostics](#runtime-diagnostics)
- [IDE Integration](#ide-integration)
- [Diagnostic Output Formats](#diagnostic-output-formats)
- [Implementation](#implementation)

---

## Overview

### Tool Categories

| Category | Purpose | Examples |
|----------|---------|----------|
| Static | Analyze code without running | Type checker, linter |
| Dynamic | Analyze during execution | Profiler, tracer |
| Visualization | Display information graphically | AST viewer, CFG |
| Debugging | Find and fix problems | Debugger, REPL |

### Diagnostic Levels

```
Error   → Must fix, blocks compilation
Warning → Should fix, allows compilation
Info    → Informational, no action needed
Hint    → Suggestion for improvement
Debug   → Verbose internal information
```

---

## CLI Diagnostic Commands

### Check Command

Analyze code without running:

```bash
# Check for errors and warnings
vj check src/

# Check specific file
vj check main.vj

# Show all diagnostics including hints
vj check --all src/

# Machine-readable output
vj check --format json src/
```

### Explain Command

Get detailed explanation of an error:

```bash
# Explain error code
vj explain E0308

# Example output:
# E0308: mismatched types
# 
# This error occurs when the compiler expected one type but found another.
# 
# Example:
#     let x: i32 = "hello";
#                  ^^^^^^^ expected `i32`, found `str`
# 
# Common causes:
# - Assigning a value of the wrong type to a variable
# - Returning wrong type from function
# - Passing wrong argument type to function
#
# See also: E0307, E0309
```

### AST Dump

View the abstract syntax tree:

```bash
# Print AST
vj ast main.vj

# Output:
# Program
# └── FunctionDecl: main
#     └── Block
#         └── LetStmt: x
#             └── IntLiteral: 42

# Detailed AST with types
vj ast --typed main.vj

# JSON format
vj ast --format json main.vj
```

### IR Dump

View intermediate representation:

```bash
# Print IR
vj ir main.vj

# Output:
# define i32 @main() {
# entry:
#   %0 = alloca i32
#   store i32 42, i32* %0
#   ret i32 0
# }

# After optimization
vj ir --opt-level 2 main.vj
```

### Token Dump

View lexer output:

```bash
# Print tokens
vj tokens main.vj

# Output:
# 1:1  KEYWORD    fn
# 1:4  IDENT      main
# 1:8  LPAREN     (
# 1:9  RPAREN     )
# ...
```

### Type Information

Query type information:

```bash
# Show types for all expressions
vj types main.vj

# Query specific position
vj type-at main.vj:10:15

# Output:
# Expression at line 10, column 15:
#   Type: Vec<String>
#   Inferred from: variable `items` declared at line 5
```

### Call Graph

Generate function call graph:

```bash
# Text output
vj callgraph src/

# DOT format for visualization
vj callgraph --format dot src/ > callgraph.dot
dot -Tpng callgraph.dot -o callgraph.png
```

### Dependencies

Analyze module dependencies:

```bash
# Show import tree
vj deps main.vj

# Output:
# main.vj
# ├── std.io
# │   └── std.sys
# ├── utils.vj
# │   └── std.collections
# └── config.vj

# Check for circular dependencies
vj deps --check-circular src/
```

---

## Compiler Diagnostics

### Verbose Mode

Get detailed compilation information:

```bash
# Show compilation phases
vj build --verbose src/

# Output:
# [1/5] Lexing... 1523 tokens (2.3ms)
# [2/5] Parsing... 342 nodes (5.1ms)
# [3/5] Semantic analysis... (12.4ms)
# [4/5] Optimization... 8 passes (45.2ms)
# [5/5] Code generation... (23.1ms)
# Total: 88.1ms
```

### Time Report

Profile compilation phases:

```bash
vj build --time-report src/

# Output:
# Phase                 Time      %
# ─────────────────────────────────
# Lexing               2.3ms    2.6%
# Parsing              5.1ms    5.8%
# Name resolution      8.2ms    9.3%
# Type checking       12.4ms   14.1%
# IR generation        6.3ms    7.2%
# Optimization        45.2ms   51.3%
# Code generation     23.1ms   26.2%
# ─────────────────────────────────
# Total               88.1ms  100.0%
```

### Memory Report

Profile memory usage:

```bash
vj build --memory-report src/

# Output:
# Arena allocations:
#   AST nodes:     1.2 MB (342 nodes, avg 3.5 KB)
#   Type info:     0.4 MB
#   IR:            2.1 MB
#   Symbol table:  0.3 MB
# Peak memory:     5.2 MB
```

### Optimization Report

See what optimizations were applied:

```bash
vj build --opt-report src/

# Output:
# Optimizations applied:
#   Constant folding:    23 expressions simplified
#   Dead code elimination: 5 blocks removed
#   Inlining:            12 functions inlined
#   Loop unrolling:      3 loops unrolled (2x)
#   Tail call:           4 functions optimized
```

---

## Runtime Diagnostics

### Trace Mode

Trace program execution:

```bash
vj run --trace main.vj

# Output:
# [TRACE] main() called
# [TRACE]   let x = 42
# [TRACE]   calling process(x)
# [TRACE]     process(42) called
# [TRACE]     return 84
# [TRACE]   print(84)
# [TRACE] main() returned 0
```

### Profiler

There is currently no released `vj run --profile` or
`vj run --profile-memory` command. Time and memory profiling remain public C
library APIs while the optional profiler backend and product CLI are under
construction. Do not rely on undocumented CLI flags in automation or release
guidance.

### Coverage

Track code coverage:

```bash
# Run with coverage
vj run --coverage main.vj

# Generate report
vj coverage-report

# Output:
# File           Lines    Covered   %
# ─────────────────────────────────────
# main.vj          100        95   95%
# utils.vj          50        45   90%
# config.vj         30        20   67%
# Total            180       160   89%
```

### Debug Mode

Run with debugger:

```bash
# Start debugger
vj debug main.vj

# Commands:
# (vj) break main.vj:10
# (vj) run
# Breakpoint hit at main.vj:10
# (vj) print x
# x = 42
# (vj) step
# (vj) continue
```

---

## IDE Integration

### Language Server Protocol

VJ Language provides an LSP server for IDE integration:

```bash
# Start LSP server
vj lsp

# Configuration (VS Code settings.json)
{
  "vj.lsp.path": "vj",
  "vj.lsp.args": ["lsp"],
  "vj.diagnostics.enabled": true,
  "vj.diagnostics.level": "hint"
}
```

### LSP Features

| Feature | Description |
|---------|-------------|
| Diagnostics | Real-time error highlighting |
| Hover | Type and documentation on hover |
| Go to Definition | Jump to symbol definition |
| Find References | Find all usages |
| Completion | Code completion suggestions |
| Rename | Rename symbol across files |
| Format | Auto-format code |
| Quick Fix | Apply suggested fixes |

### Diagnostic Publishing

```c
// LSP diagnostic structure
typedef struct {
    Range range;
    DiagnosticSeverity severity;
    const char *code;
    const char *source;
    const char *message;
    DiagnosticRelatedInfo *related;
    size_t related_count;
} LspDiagnostic;

void publish_diagnostics(LspServer *server, const char *uri, 
                         Error *errors, size_t count) {
    LspDiagnostic *diagnostics = array_create(sizeof(LspDiagnostic));
    
    for (size_t i = 0; i < count; i++) {
        Error *e = &errors[i];
        LspDiagnostic *d = array_push(diagnostics, NULL);
        
        d->range = span_to_range(e->span);
        d->severity = level_to_severity(e->level);
        d->code = error_code_string(e->code);
        d->source = "vj";
        d->message = e->message;
    }
    
    lsp_send_notification(server, "textDocument/publishDiagnostics",
                          make_diagnostics_params(uri, diagnostics));
}
```

---

## Diagnostic Output Formats

### Human-Readable (Default)

```
error[E0308]: mismatched types
  --> src/main.vj:42:15
   |
42 | let x: i32 = "hello";
   |        ---   ^^^^^^^ expected `i32`, found `str`
   |        |
   |        expected due to this
   |
   = help: try converting: "hello".parse::<i32>()

warning: unused variable `y`
  --> src/main.vj:43:9
   |
43 |     let y = 10;
   |         ^ help: prefix with underscore: `_y`
```

### JSON Format

```bash
vj check --format json src/
```

```json
{
  "diagnostics": [
    {
      "file": "src/main.vj",
      "line": 42,
      "column": 15,
      "end_line": 42,
      "end_column": 22,
      "severity": "error",
      "code": "E0308",
      "message": "mismatched types",
      "details": "expected `i32`, found `str`",
      "suggestions": [
        {
          "message": "try converting",
          "replacement": "\"hello\".parse::<i32>()"
        }
      ]
    }
  ],
  "error_count": 1,
  "warning_count": 1
}
```

### SARIF Format

Standard format for static analysis tools:

```bash
vj check --format sarif src/ > results.sarif
```

```json
{
  "$schema": "https://raw.githubusercontent.com/oasis-tcs/sarif-spec/master/Schemata/sarif-schema-2.1.0.json",
  "version": "2.1.0",
  "runs": [
    {
      "tool": {
        "driver": {
          "name": "vj",
          "version": "0.3.0",
          "rules": [
            {
              "id": "E0308",
              "shortDescription": {
                "text": "mismatched types"
              }
            }
          ]
        }
      },
      "results": [
        {
          "ruleId": "E0308",
          "level": "error",
          "message": {
            "text": "expected `i32`, found `str`"
          },
          "locations": [
            {
              "physicalLocation": {
                "artifactLocation": {
                  "uri": "src/main.vj"
                },
                "region": {
                  "startLine": 42,
                  "startColumn": 15
                }
              }
            }
          ]
        }
      ]
    }
  ]
}
```

### Compact Format

For CI/build systems:

```bash
vj check --format compact src/
```

```
src/main.vj:42:15: error[E0308]: mismatched types
src/main.vj:43:9: warning: unused variable `y`
```

---

## Implementation

### Diagnostic Context

```c
typedef struct DiagnosticContext {
    Arena *arena;
    Diagnostic *first;
    Diagnostic *last;
    size_t error_count;
    size_t warning_count;
    DiagnosticConfig config;
} DiagnosticContext;

typedef struct {
    DiagnosticLevel min_level;
    bool colored_output;
    OutputFormat format;
    size_t max_errors;
    bool treat_warnings_as_errors;
} DiagnosticConfig;

DiagnosticContext *diag_context_create(Arena *arena) {
    DiagnosticContext *ctx = arena_alloc(arena, sizeof(DiagnosticContext));
    ctx->arena = arena;
    ctx->config = default_config();
    return ctx;
}

void diag_emit(DiagnosticContext *ctx, Diagnostic *diag) {
    // Add to list
    if (ctx->last) {
        ctx->last->next = diag;
    } else {
        ctx->first = diag;
    }
    ctx->last = diag;
    
    // Update counts
    if (diag->level == DIAG_ERROR) {
        ctx->error_count++;
    } else if (diag->level == DIAG_WARNING) {
        ctx->warning_count++;
        if (ctx->config.treat_warnings_as_errors) {
            ctx->error_count++;
        }
    }
}
```

### Diagnostic Rendering

```c
void diag_render(DiagnosticContext *ctx, FILE *out) {
    switch (ctx->config.format) {
        case FORMAT_HUMAN:
            render_human(ctx, out);
            break;
        case FORMAT_JSON:
            render_json(ctx, out);
            break;
        case FORMAT_SARIF:
            render_sarif(ctx, out);
            break;
        case FORMAT_COMPACT:
            render_compact(ctx, out);
            break;
    }
}

void render_human(DiagnosticContext *ctx, FILE *out) {
    for (Diagnostic *d = ctx->first; d; d = d->next) {
        // Level and code
        if (ctx->config.colored_output) {
            fprintf(out, "%s%s[%s]%s: ",
                    level_color(d->level),
                    level_string(d->level),
                    d->code,
                    COLOR_RESET);
        } else {
            fprintf(out, "%s[%s]: ", level_string(d->level), d->code);
        }
        
        // Message
        fprintf(out, "%s\n", d->message);
        
        // Location
        fprintf(out, "  --> %s:%d:%d\n",
                d->span.file->path, d->span.start.line, d->span.start.column);
        
        // Code snippet with underline
        render_snippet(ctx, out, d);
        
        // Notes and suggestions
        for (size_t i = 0; i < d->note_count; i++) {
            fprintf(out, "   = note: %s\n", d->notes[i]);
        }
        for (size_t i = 0; i < d->suggestion_count; i++) {
            fprintf(out, "   = help: %s\n", d->suggestions[i]->message);
        }
        
        fprintf(out, "\n");
    }
}
```

### AST Printer

```c
void ast_print(ASTNode *node, int indent) {
    print_indent(indent);
    
    switch (node->type) {
        case AST_PROGRAM:
            printf("Program\n");
            for (size_t i = 0; i < node->program.count; i++) {
                ast_print(node->program.items[i], indent + 2);
            }
            break;
            
        case AST_FUNCTION:
            printf("Function: %s\n", node->function.name);
            if (node->function.body) {
                ast_print(node->function.body, indent + 2);
            }
            break;
            
        case AST_LET:
            printf("Let: %s", node->let.name);
            if (node->let.type_annotation) {
                printf(" : %s", type_to_string(node->let.type_annotation));
            }
            printf("\n");
            if (node->let.initializer) {
                ast_print(node->let.initializer, indent + 2);
            }
            break;
            
        // ... other node types
    }
}

void print_indent(int indent) {
    for (int i = 0; i < indent; i++) {
        if (i % 2 == 0 && i + 2 <= indent) {
            printf("│ ");
        } else {
            printf("  ");
        }
    }
    printf("└── ");
}
```

---

## Tool Configuration

### Configuration File

`.vj/diagnostics.toml`:

```toml
[diagnostics]
# Minimum level to report
level = "warning"  # error, warning, info, hint

# Treat warnings as errors
warnings_as_errors = false

# Maximum errors before stopping
max_errors = 100

# Enable specific checks
enable = ["unused", "deprecated", "style"]

# Disable specific checks
disable = ["E0505"]  # Specific error code

[format]
# Output format: human, json, sarif, compact
output = "human"

# Colored output
color = "auto"  # auto, always, never

# Show code snippets
snippets = true

# Show suggestions
suggestions = true
```

---

*Last updated: January 2026*
