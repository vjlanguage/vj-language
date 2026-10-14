# Error Reporting Infrastructure

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the error reporting system used throughout the VJ Language compiler, including collection, formatting, and output of diagnostics.

## Table of Contents

- [Overview](#overview)
- [Error Context Architecture](#error-context-architecture)
- [Diagnostic Types](#diagnostic-types)
- [Error Collection](#error-collection)
- [Formatting System](#formatting-system)
- [Output Channels](#output-channels)
- [Error Aggregation](#error-aggregation)
- [Telemetry and Analytics](#telemetry-and-analytics)
- [API Reference](#api-reference)

---

## Overview

The error reporting system provides a unified infrastructure for:

1. **Collection** - Gathering diagnostics from all compiler phases
2. **Enrichment** - Adding context, suggestions, and related information
3. **Formatting** - Rendering diagnostics for various output targets
4. **Delivery** - Outputting to terminal, files, IDE, or services

### Design Principles

- **Rich Context**: Every error includes source location, code snippet, and helpful notes
- **Machine Readable**: Support JSON/SARIF for tooling integration
- **Extensible**: Easy to add new diagnostic types and outputs
- **Performant**: Minimal overhead during error-free compilation

---

## Error Context Architecture

### ErrorContext Structure

```c
typedef struct ErrorContext {
    Arena* arena;                    // Memory allocator
    DiagnosticList* diagnostics;     // Collected diagnostics
    size_t error_count;              // Number of errors
    size_t warning_count;            // Number of warnings
    size_t note_count;               // Number of notes
    SourceManager* source_manager;   // Access to source files
    DiagnosticConfig config;         // Output configuration
    bool suppress_warnings;          // Warning suppression flag
    bool treat_warnings_as_errors;   // Werror mode
    size_t max_errors;               // Error limit (0 = unlimited)
} ErrorContext;
```

### Creating Error Context

```c
// Create with default configuration
ErrorContext* ctx = error_context_create(arena);

// Create with custom configuration
DiagnosticConfig config = {
    .output_format = DIAG_FORMAT_RICH,
    .color_enabled = true,
    .source_context_lines = 3,
    .max_errors = 50,
    .treat_warnings_as_errors = false,
};
ErrorContext* ctx = error_context_create_with_config(arena, &config);
```

---

## Diagnostic Types

### Severity Levels

```c
typedef enum DiagnosticSeverity {
    DIAG_NOTE,      // Informational
    DIAG_WARNING,   // Should fix
    DIAG_ERROR,     // Must fix
    DIAG_ICE,       // Internal compiler error
} DiagnosticSeverity;
```

### Diagnostic Structure

```c
typedef struct Diagnostic {
    DiagnosticSeverity severity;
    ErrorCode code;                  // E0308, W0101, etc.
    char* message;                   // Primary message
    SourceLocation location;         // Primary location
    SpanList* spans;                 // Additional labeled spans
    NoteList* notes;                 // Additional notes
    SuggestionList* suggestions;     // Fix suggestions
    Diagnostic* related;             // Related diagnostics
} Diagnostic;
```

### Labeled Spans

Highlight multiple locations in source:

```c
typedef struct LabeledSpan {
    SourceSpan span;
    char* label;
    SpanStyle style;  // PRIMARY, SECONDARY, SUGGESTION
} LabeledSpan;
```

### Suggestions

Machine-applicable fixes:

```c
typedef struct Suggestion {
    char* message;           // Description
    SuggestionPart* parts;   // Text replacements
    Applicability level;     // How safe to auto-apply
} Suggestion;

typedef enum Applicability {
    APPLY_MACHINE,        // Always safe
    APPLY_MAYBE_CORRECT,  // Usually safe
    APPLY_HAS_PLACEHOLDERS, // Needs user input
    APPLY_UNSPECIFIED,    // Manual only
} Applicability;
```

---

## Error Collection

### Emitting Diagnostics

#### Simple Errors

```c
// Basic error
error_emit(ctx, E0301, location, "cannot find value `%s` in this scope", name);

// With note
error_emit_note(ctx, E0301, location,
    "cannot find value `%s` in this scope", name,
    "did you mean `%s`?", suggestion);

// Warning
warning_emit(ctx, W0101, location, "unused variable `%s`", name);
```

#### Rich Diagnostics

```c
// Create diagnostic builder
DiagnosticBuilder* builder = diag_builder_create(ctx, DIAG_ERROR, E0308);

// Set primary message and location
diag_builder_message(builder, "mismatched types");
diag_builder_primary_span(builder, expr_span, "expected `%s`, found `%s`", 
                          expected_type, actual_type);

// Add secondary spans
diag_builder_secondary_span(builder, decl_span, "return type declared here");

// Add notes
diag_builder_note(builder, "expected type `%s`", expected_type);
diag_builder_note(builder, "   found type `%s`", actual_type);

// Add suggestion
SuggestionPart parts[] = {
    { .span = expr_span, .replacement = suggested_code }
};
diag_builder_suggest(builder, "try casting the expression", 
                     parts, 1, APPLY_MAYBE_CORRECT);

// Emit
diag_builder_emit(builder);
```

### Error Limits

```c
// Check if error limit reached
if (error_context_should_stop(ctx)) {
    note_emit(ctx, NO_LOCATION, 
              "aborting due to %zu previous errors", ctx->error_count);
    return;
}
```

### Deferred Errors

Collect errors without immediately emitting:

```c
// Create deferred context
ErrorContext* deferred = error_context_create_deferred(ctx);

// Collect potential errors
analyze_speculative(node, deferred);

// Check and decide
if (error_context_has_errors(deferred)) {
    // Discard - not a real error
    error_context_discard(deferred);
} else {
    // Merge into main context
    error_context_merge(ctx, deferred);
}
```

---

## Formatting System

### Format Types

```c
typedef enum DiagnosticFormat {
    DIAG_FORMAT_HUMAN,      // Human-readable terminal output
    DIAG_FORMAT_RICH,       // Rich terminal with colors
    DIAG_FORMAT_SHORT,      // Compact one-line format
    DIAG_FORMAT_JSON,       // JSON for tooling
    DIAG_FORMAT_SARIF,      // SARIF for CI integration
} DiagnosticFormat;
```

### Human Format Output

```
error[E0308]: mismatched types
  --> src/main.vj:42:12
   |
40 | fn calculate() -> i32 {
   |                   --- expected due to this return type
41 |     let result = compute();
42 |     return result;
   |            ^^^^^^ expected `i32`, found `str`
   |
   = note: expected type `i32`
              found type `str`
   = help: try calling `.parse()` on the string

error: aborting due to 1 previous error

For more information about this error, try `vj explain E0308`
```

### Rich Format (with colors)

```c
// ANSI color codes
#define ANSI_RED     "\x1b[31m"
#define ANSI_YELLOW  "\x1b[33m"
#define ANSI_CYAN    "\x1b[36m"
#define ANSI_BOLD    "\x1b[1m"
#define ANSI_RESET   "\x1b[0m"

// Error header
fprintf(out, ANSI_BOLD ANSI_RED "error" ANSI_RESET);
fprintf(out, ANSI_BOLD "[%s]" ANSI_RESET, error_code);
fprintf(out, ANSI_BOLD ": %s" ANSI_RESET "\n", message);
```

### JSON Format

```json
{
  "diagnostics": [
    {
      "severity": "error",
      "code": "E0308",
      "message": "mismatched types",
      "location": {
        "file": "src/main.vj",
        "line": 42,
        "column": 12
      },
      "spans": [
        {
          "start": { "line": 42, "column": 12 },
          "end": { "line": 42, "column": 18 },
          "label": "expected `i32`, found `str`",
          "style": "primary"
        }
      ],
      "notes": [
        "expected type `i32`",
        "   found type `str`"
      ],
      "suggestions": [
        {
          "message": "try calling `.parse()` on the string",
          "replacements": [
            {
              "span": { "start": 42, "end": 48 },
              "text": "result.parse::<i32>()"
            }
          ],
          "applicability": "maybe_correct"
        }
      ]
    }
  ],
  "summary": {
    "errors": 1,
    "warnings": 0
  }
}
```

### SARIF Format

Static Analysis Results Interchange Format for CI tools:

```json
{
  "$schema": "https://raw.githubusercontent.com/oasis-tcs/sarif-spec/master/Schemata/sarif-schema-2.1.0.json",
  "version": "2.1.0",
  "runs": [
    {
      "tool": {
        "driver": {
          "name": "vj",
          "version": "0.1.0",
          "rules": [
            {
              "id": "E0308",
              "name": "TypeMismatch",
              "shortDescription": {
                "text": "Mismatched types"
              },
              "helpUri": "https://vj-lang.org/errors/E0308"
            }
          ]
        }
      },
      "results": [
        {
          "ruleId": "E0308",
          "level": "error",
          "message": {
            "text": "mismatched types: expected `i32`, found `str`"
          },
          "locations": [
            {
              "physicalLocation": {
                "artifactLocation": {
                  "uri": "src/main.vj"
                },
                "region": {
                  "startLine": 42,
                  "startColumn": 12,
                  "endLine": 42,
                  "endColumn": 18
                }
              }
            }
          ],
          "fixes": [
            {
              "description": {
                "text": "try calling `.parse()` on the string"
              },
              "artifactChanges": [
                {
                  "artifactLocation": { "uri": "src/main.vj" },
                  "replacements": [
                    {
                      "deletedRegion": {
                        "startLine": 42, "startColumn": 12,
                        "endLine": 42, "endColumn": 18
                      },
                      "insertedContent": {
                        "text": "result.parse::<i32>()"
                      }
                    }
                  ]
                }
              ]
            }
          ]
        }
      ]
    }
  ]
}
```

---

## Output Channels

### Terminal Output

```c
// Configure output
DiagnosticOutput output = {
    .stream = stderr,
    .format = DIAG_FORMAT_RICH,
    .color = isatty(fileno(stderr)),
};

// Print diagnostics
error_context_print(ctx, &output);
```

### File Output

```c
// Write to file
FILE* error_log = fopen("errors.json", "w");
DiagnosticOutput output = {
    .stream = error_log,
    .format = DIAG_FORMAT_JSON,
    .color = false,
};
error_context_print(ctx, &output);
fclose(error_log);
```

### LSP Output

For IDE integration:

```c
// Convert to LSP diagnostics
LSPDiagnosticList* lsp_diags = error_context_to_lsp(ctx);

// Send to client
for (size_t i = 0; i < lsp_diags->count; i++) {
    lsp_publish_diagnostic(client, &lsp_diags->items[i]);
}
```

---

## Error Aggregation

### Grouping Related Errors

```c
// Create error group
DiagnosticGroup* group = diag_group_create(ctx, "trait resolution");

// Add related errors
diag_group_add(group, E0210, span1, "conflicting implementation for `Foo`");
diag_group_add(group, E0210, span2, "first implementation here");
diag_group_add(group, E0210, span3, "conflicting implementation here");

// Emit as group
diag_group_emit(group);
```

Output:

```
error[E0210]: conflicting implementations of trait `Display` for type `Foo`
  --> src/lib.vj:10:1
   |
10 | impl Display for Foo { }
   | ^^^^^^^^^^^^^^^^^^^^^^^^ first implementation here
...
25 | impl Display for Foo { }
   | ^^^^^^^^^^^^^^^^^^^^^^^^ conflicting implementation here
```

### Deduplication

```c
// Enable deduplication
ctx->config.deduplicate = true;
ctx->config.dedup_threshold = 5;

// Many similar errors will be collapsed
for (int i = 0; i < 100; i++) {
    error_emit(ctx, E0301, locs[i], "undefined variable");
}
// Output: "...and 95 more similar errors"
```

### Error Summary

```c
void error_context_print_summary(ErrorContext* ctx, FILE* out) {
    if (ctx->error_count == 0 && ctx->warning_count == 0) {
        fprintf(out, "Finished with no diagnostics.\n");
        return;
    }
    
    if (ctx->error_count > 0) {
        fprintf(out, "error: aborting due to ");
        if (ctx->error_count == 1) {
            fprintf(out, "previous error");
        } else {
            fprintf(out, "%zu previous errors", ctx->error_count);
        }
    }
    
    if (ctx->warning_count > 0) {
        if (ctx->error_count > 0) fprintf(out, "; ");
        fprintf(out, "%zu warning%s emitted", 
                ctx->warning_count,
                ctx->warning_count == 1 ? "" : "s");
    }
    
    fprintf(out, "\n");
}
```

---

## Telemetry and Analytics

### Error Statistics

```c
typedef struct ErrorStats {
    size_t by_code[ERROR_CODE_MAX];   // Count by error code
    size_t by_file[MAX_FILES];        // Count by file
    size_t by_phase[PHASE_COUNT];     // Count by compiler phase
    double compilation_time;           // Total time
} ErrorStats;

// Collect statistics
void error_context_update_stats(ErrorContext* ctx, ErrorStats* stats) {
    for (Diagnostic* d = ctx->diagnostics->head; d; d = d->next) {
        stats->by_code[d->code]++;
        stats->by_file[d->location.file_id]++;
        stats->by_phase[d->phase]++;
    }
}
```

### Crash Reporting

```c
// On ICE (Internal Compiler Error)
void report_ice(ErrorContext* ctx, const char* message, 
                const char* file, int line) {
    fprintf(stderr, "\n");
    fprintf(stderr, "=== INTERNAL COMPILER ERROR ===\n");
    fprintf(stderr, "Message: %s\n", message);
    fprintf(stderr, "Location: %s:%d\n", file, line);
    fprintf(stderr, "\n");
    fprintf(stderr, "This is a bug in the VJ compiler.\n");
    fprintf(stderr, "Please report it at: https://github.com/vjlanguage/vj/issues\n");
    fprintf(stderr, "\n");
    
    // Dump context
    fprintf(stderr, "=== Diagnostic Context ===\n");
    error_context_print(ctx, &(DiagnosticOutput){ 
        .stream = stderr, 
        .format = DIAG_FORMAT_SHORT 
    });
    
    // Generate crash report file
    generate_crash_report(ctx, message, file, line);
}
```

### Anonymous Telemetry

Opt-in error pattern collection:

```c
typedef struct TelemetryData {
    char* error_code;
    char* phase;
    bool has_suggestion;
    bool suggestion_applied;
} TelemetryData;

// Only if opted in
if (config.telemetry_enabled) {
    telemetry_send(server, &(TelemetryData){
        .error_code = error_code_str(diag->code),
        .phase = phase_name(current_phase),
        .has_suggestion = diag->suggestions != NULL,
        .suggestion_applied = false,  // updated if applied
    });
}
```

---

## API Reference

### Error Context Functions

```c
// Creation and destruction
ErrorContext* error_context_create(Arena* arena);
ErrorContext* error_context_create_with_config(Arena* arena, DiagnosticConfig* config);
void error_context_destroy(ErrorContext* ctx);

// Emission
void error_emit(ErrorContext* ctx, ErrorCode code, SourceLocation loc, 
                const char* fmt, ...);
void warning_emit(ErrorContext* ctx, ErrorCode code, SourceLocation loc,
                  const char* fmt, ...);
void note_emit(ErrorContext* ctx, SourceLocation loc, const char* fmt, ...);

// Queries
bool error_context_has_errors(ErrorContext* ctx);
bool error_context_should_stop(ErrorContext* ctx);
size_t error_context_error_count(ErrorContext* ctx);
size_t error_context_warning_count(ErrorContext* ctx);

// Output
void error_context_print(ErrorContext* ctx, DiagnosticOutput* output);
void error_context_print_all(ErrorContext* ctx);
void error_context_print_summary(ErrorContext* ctx, FILE* out);

// Management
void error_context_clear(ErrorContext* ctx);
void error_context_merge(ErrorContext* dest, ErrorContext* src);
ErrorContext* error_context_create_deferred(ErrorContext* parent);
void error_context_discard(ErrorContext* deferred);
```

### Diagnostic Builder Functions

```c
// Creation
DiagnosticBuilder* diag_builder_create(ErrorContext* ctx, 
                                       DiagnosticSeverity severity,
                                       ErrorCode code);

// Building
void diag_builder_message(DiagnosticBuilder* b, const char* fmt, ...);
void diag_builder_primary_span(DiagnosticBuilder* b, SourceSpan span,
                               const char* fmt, ...);
void diag_builder_secondary_span(DiagnosticBuilder* b, SourceSpan span,
                                 const char* fmt, ...);
void diag_builder_note(DiagnosticBuilder* b, const char* fmt, ...);
void diag_builder_help(DiagnosticBuilder* b, const char* fmt, ...);
void diag_builder_suggest(DiagnosticBuilder* b, const char* message,
                          SuggestionPart* parts, size_t count,
                          Applicability applicability);

// Emission
void diag_builder_emit(DiagnosticBuilder* b);
void diag_builder_cancel(DiagnosticBuilder* b);
```

### Format Functions

```c
// String formatting
char* diagnostic_format_string(Diagnostic* diag, DiagnosticFormat format);

// File output
void diagnostic_write_file(Diagnostic* diag, const char* path, 
                           DiagnosticFormat format);

// Conversion
LSPDiagnostic* diagnostic_to_lsp(Diagnostic* diag);
char* diagnostic_to_json(Diagnostic* diag);
char* diagnostic_to_sarif(DiagnosticList* diags);
```

---

## Configuration Options

### DiagnosticConfig

```c
typedef struct DiagnosticConfig {
    DiagnosticFormat output_format;   // Output format
    bool color_enabled;               // Use ANSI colors
    size_t source_context_lines;      // Lines of context (default: 2)
    size_t max_errors;                // Error limit (0 = unlimited)
    bool treat_warnings_as_errors;    // -Werror mode
    bool suppress_warnings;           // -w mode
    bool deduplicate;                 // Collapse similar errors
    size_t dedup_threshold;           // Dedup threshold count
    bool show_error_numbers;          // Show E0xxx codes
    bool show_notes;                  // Show note messages
    bool show_help;                   // Show help messages  
    bool show_suggestions;            // Show fix suggestions
    bool telemetry_enabled;           // Anonymous telemetry
} DiagnosticConfig;
```

### Default Configuration

```c
DiagnosticConfig diag_config_default(void) {
    return (DiagnosticConfig){
        .output_format = DIAG_FORMAT_RICH,
        .color_enabled = true,
        .source_context_lines = 2,
        .max_errors = 50,
        .treat_warnings_as_errors = false,
        .suppress_warnings = false,
        .deduplicate = true,
        .dedup_threshold = 10,
        .show_error_numbers = true,
        .show_notes = true,
        .show_help = true,
        .show_suggestions = true,
        .telemetry_enabled = false,
    };
}
```

---

*Last updated: January 2026*
