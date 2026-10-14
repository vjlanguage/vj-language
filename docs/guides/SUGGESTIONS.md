# Suggestion System

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the suggestion system used by the VJ Language compiler to provide helpful fix suggestions when errors are encountered.

## Table of Contents

- [Overview](#overview)
- [Suggestion Types](#suggestion-types)
- [Algorithms](#algorithms)
- [Implementation](#implementation)
- [Machine-Applicable Fixes](#machine-applicable-fixes)
- [Testing Suggestions](#testing-suggestions)

---

## Overview

### Goals

1. **Helpful**: Suggest likely solutions to problems
2. **Accurate**: Don't suggest incorrect fixes
3. **Ranked**: Show best suggestions first
4. **Actionable**: Provide concrete code changes

### Suggestion Flow

```
Error Detected
      ↓
Analyze Context
      ↓
Generate Candidates
      ↓
Rank by Relevance
      ↓
Format Suggestion
      ↓
Display to User
```

---

## Suggestion Types

### 1. Name Suggestions

Suggest similar names when a name is not found.

```vj
// Error: cannot find value `usernane`
// Suggestion: did you mean `username`?

let name = usernane;
//         ^^^^^^^^ help: a local variable with a similar name exists: `username`
```

**Triggers:**
- Undefined variable
- Undefined function
- Unknown type
- Unknown module

### 2. Type Suggestions

Suggest type conversions or annotations.

```vj
// Error: expected `i32`, found `str`
// Suggestion: try parsing the string

let x: i32 = "42";
//           ^^^^ help: try: `"42".parse::<i32>()?`
```

**Triggers:**
- Type mismatch
- Missing type annotation
- Invalid cast

### 3. Syntax Suggestions

Suggest syntax fixes.

```vj
// Error: expected `;` after statement
// Suggestion: add semicolon

let x = 42
//        ^ help: add `;` here
```

**Triggers:**
- Missing delimiter
- Wrong operator
- Incorrect ordering

### 4. Import Suggestions

Suggest adding imports.

```vj
// Error: cannot find type `HashMap`
// Suggestion: add import

let map = HashMap::new();
//        ^^^^^^^ help: add `import std.collections.HashMap;`
```

**Triggers:**
- Unknown type that exists in std
- Unknown function from importable module

### 5. Lifetime Suggestions

Suggest ownership/borrowing fixes.

```vj
// Error: cannot move out of borrowed content
// Suggestion: use clone or reference

fn process(data: &Vec<i32>) -> Vec<i32> {
    data.clone()  // help: consider cloning instead of moving
}
```

**Triggers:**
- Move out of borrow
- Lifetime mismatch
- Ownership conflicts

### 6. API Suggestions

Suggest correct API usage.

```vj
// Error: method `len` not found for `str`
// Suggestion: use correct method

let n = text.len();
//           ^^^ help: `str` has method `length()`, not `len()`
```

**Triggers:**
- Unknown method with similar alternative
- Deprecated API with replacement
- Wrong argument count

---

## Algorithms

### String Similarity

#### Levenshtein Distance

```c
int levenshtein_distance(const char *s1, const char *s2) {
    size_t len1 = strlen(s1);
    size_t len2 = strlen(s2);
    
    // Create distance matrix
    int *matrix = calloc((len1 + 1) * (len2 + 1), sizeof(int));
    
    // Initialize first row and column
    for (size_t i = 0; i <= len1; i++) matrix[i * (len2 + 1)] = i;
    for (size_t j = 0; j <= len2; j++) matrix[j] = j;
    
    // Fill matrix
    for (size_t i = 1; i <= len1; i++) {
        for (size_t j = 1; j <= len2; j++) {
            int cost = (s1[i-1] == s2[j-1]) ? 0 : 1;
            int above = matrix[(i-1) * (len2+1) + j] + 1;
            int left = matrix[i * (len2+1) + (j-1)] + 1;
            int diag = matrix[(i-1) * (len2+1) + (j-1)] + cost;
            matrix[i * (len2+1) + j] = min3(above, left, diag);
        }
    }
    
    int result = matrix[len1 * (len2 + 1) + len2];
    free(matrix);
    return result;
}
```

#### Damerau-Levenshtein (with transposition)

```c
int damerau_levenshtein(const char *s1, const char *s2) {
    // Like Levenshtein but also considers transpositions
    // "ab" -> "ba" has distance 1, not 2
    // Better for typo detection
}
```

#### Jaro-Winkler Similarity

```c
double jaro_winkler_similarity(const char *s1, const char *s2) {
    // Good for short strings
    // Gives higher scores to strings with matching prefixes
    // Returns 0.0-1.0 (1.0 = identical)
}
```

### Name Matching

```c
typedef struct {
    const char *name;
    double score;
} NameMatch;

NameMatch *find_similar_names(Scope *scope, const char *target, size_t max_results) {
    NameMatch *matches = array_create(sizeof(NameMatch));
    
    for (Symbol *sym = scope_first(scope); sym; sym = scope_next(scope)) {
        double score = calculate_similarity(target, sym->name);
        
        // Threshold: only suggest if reasonably similar
        if (score > 0.6) {
            array_push(matches, &(NameMatch){ sym->name, score });
        }
    }
    
    // Sort by score descending
    array_sort(matches, compare_score_desc);
    
    // Return top N
    if (array_length(matches) > max_results) {
        array_truncate(matches, max_results);
    }
    
    return matches;
}

double calculate_similarity(const char *s1, const char *s2) {
    size_t len1 = strlen(s1);
    size_t len2 = strlen(s2);
    size_t max_len = max(len1, len2);
    
    if (max_len == 0) return 1.0;
    
    int distance = damerau_levenshtein(s1, s2);
    return 1.0 - ((double)distance / max_len);
}
```

### Type Matching

```c
typedef struct {
    Type *target_type;
    Type *source_type;
    const char *conversion;
    int cost;
} TypeConversion;

TypeConversion *find_conversion(Type *from, Type *to) {
    // Check for implicit conversions
    if (types_implicitly_convertible(from, to)) {
        return &(TypeConversion){ to, from, NULL, 0 };
    }
    
    // Check for explicit conversions
    const char *method = find_conversion_method(from, to);
    if (method) {
        return &(TypeConversion){ to, from, method, 1 };
    }
    
    // Check for parsing
    if (type_is_string(from) && type_is_numeric(to)) {
        return &(TypeConversion){ to, from, "parse()", 2 };
    }
    
    // Check for string conversion
    if (type_is_numeric(from) && type_is_string(to)) {
        return &(TypeConversion){ to, from, "to_string()", 2 };
    }
    
    return NULL;
}
```

### Context-Aware Suggestions

```c
Suggestion *suggest_for_context(ErrorContext *ctx, Error *error) {
    switch (error->code) {
        case E0301:  // Name not found
            return suggest_similar_name(ctx, error);
            
        case E0308:  // Type mismatch
            return suggest_type_conversion(ctx, error);
            
        case E0061:  // Wrong argument count
            return suggest_argument_fix(ctx, error);
            
        case E0412:  // Type not found
            return suggest_import(ctx, error);
            
        default:
            return NULL;
    }
}

Suggestion *suggest_similar_name(ErrorContext *ctx, Error *error) {
    const char *name = error->data.undefined_name;
    Scope *scope = ctx->current_scope;
    
    NameMatch *matches = find_similar_names(scope, name, 3);
    
    if (array_length(matches) == 0) {
        // No similar names - check imports
        return suggest_import_for_name(ctx, name);
    }
    
    // Build suggestion
    Suggestion *s = suggestion_create(SUGGESTION_REPLACE);
    s->span = error->primary_span;
    
    if (array_length(matches) == 1) {
        s->message = format("did you mean `%s`?", matches[0].name);
        s->replacement = matches[0].name;
    } else {
        s->message = format("possible matches: `%s`, `%s`", 
                           matches[0].name, matches[1].name);
    }
    
    return s;
}
```

---

## Implementation

### Suggestion Structure

```c
typedef enum {
    SUGGESTION_INSERT,    // Insert code at position
    SUGGESTION_DELETE,    // Delete code span
    SUGGESTION_REPLACE,   // Replace code span
    SUGGESTION_MULTI,     // Multiple changes
} SuggestionKind;

typedef struct {
    SuggestionKind kind;
    SourceSpan span;          // Location for change
    const char *message;      // Human-readable description
    const char *replacement;  // New code (for replace/insert)
    int confidence;           // 0-100, higher = more confident
    bool machine_applicable;  // Safe to auto-apply?
} Suggestion;

typedef struct {
    Suggestion **items;
    size_t count;
} SuggestionList;
```

### Suggestion API

```c
// Add suggestion to error
Error *error_with_suggestion(Error *error, Suggestion *suggestion) {
    array_push(&error->suggestions, suggestion);
    return error;
}

// Create common suggestion types
Suggestion *suggest_insert(SourceSpan at, const char *text) {
    Suggestion *s = suggestion_create(SUGGESTION_INSERT);
    s->span = at;
    s->replacement = text;
    s->message = format("insert `%s`", text);
    return s;
}

Suggestion *suggest_replace(SourceSpan span, const char *old, const char *new) {
    Suggestion *s = suggestion_create(SUGGESTION_REPLACE);
    s->span = span;
    s->replacement = new;
    s->message = format("replace `%s` with `%s`", old, new);
    return s;
}

Suggestion *suggest_delete(SourceSpan span) {
    Suggestion *s = suggestion_create(SUGGESTION_DELETE);
    s->span = span;
    s->message = "remove this";
    return s;
}
```

### Integration with Errors

```c
void emit_undefined_error(Semantic *sem, const char *name, SourceSpan span) {
    Error *error = error_create(E0301, span)
        ->with_message("cannot find value `%s` in this scope", name);
    
    // Generate suggestion
    Suggestion *suggestion = suggest_similar_name(sem, name, span);
    if (suggestion) {
        error_with_suggestion(error, suggestion);
    }
    
    // Check for common mistakes
    if (is_keyword(name)) {
        error_with_note(error, "`%s` is a reserved keyword", name);
    }
    
    emit_error(sem->ctx, error);
}
```

### Formatting Suggestions

```c
void print_suggestion(FILE *out, Suggestion *s, SourceFile *file) {
    if (s->machine_applicable) {
        fprintf(out, "   = help: %s\n", s->message);
        
        // Show before/after
        if (s->kind == SUGGESTION_REPLACE) {
            SourceSpan span = s->span;
            int line = span.start.line;
            const char *line_text = source_get_line(file, line);
            
            // Show original
            fprintf(out, "   |     %s\n", line_text);
            
            // Show with replacement
            char *modified = apply_replacement(line_text, span, s->replacement);
            fprintf(out, "   |     %s\n", modified);
        }
    } else {
        fprintf(out, "   = help: %s\n", s->message);
    }
}
```

---

## Machine-Applicable Fixes

### Criteria

A suggestion is machine-applicable if:
1. The fix is unambiguous
2. The fix preserves intended behavior
3. The fix is syntactically correct
4. High confidence score (> 90%)

### Auto-Fix Mode

```bash
# Apply all safe fixes
vj fix --apply src/

# Show what would be fixed
vj fix --dry-run src/

# Apply specific error codes only
vj fix --apply --only E0101,E0102 src/
```

### Implementation

```c
typedef struct {
    SourceSpan span;
    const char *replacement;
} Edit;

typedef struct {
    const char *file_path;
    Edit *edits;
    size_t edit_count;
} FileEdits;

FileEdits *collect_machine_fixes(ErrorContext *ctx) {
    FileEdits *result = array_create(sizeof(FileEdits));
    
    for (Error *e = ctx->first_error; e; e = e->next) {
        for (size_t i = 0; i < e->suggestion_count; i++) {
            Suggestion *s = e->suggestions[i];
            
            if (s->machine_applicable && s->confidence >= 90) {
                add_edit(result, e->span.file, s->span, s->replacement);
            }
        }
    }
    
    // Sort and deduplicate edits
    sort_edits_by_position(result);
    merge_overlapping_edits(result);
    
    return result;
}

void apply_fixes(FileEdits *edits) {
    for (size_t i = 0; i < array_length(edits); i++) {
        apply_file_edits(&edits[i]);
    }
}

void apply_file_edits(FileEdits *fe) {
    char *content = read_file(fe->file_path);
    
    // Apply edits in reverse order to preserve positions
    for (int i = fe->edit_count - 1; i >= 0; i--) {
        Edit *edit = &fe->edits[i];
        content = splice_string(content, edit->span, edit->replacement);
    }
    
    write_file(fe->file_path, content);
}
```

---

## Testing Suggestions

### Test Framework

```c
// Test that correct suggestion is generated
TEST(suggest_typo_correction) {
    const char *source = 
        "let username = \"alice\";\n"
        "print(usernane);\n";
    
    Semantic *sem = analyze(source);
    
    ASSERT_EQ(1, error_count(sem));
    
    Error *e = first_error(sem);
    ASSERT_EQ(E0301, e->code);
    ASSERT_EQ(1, e->suggestion_count);
    
    Suggestion *s = e->suggestions[0];
    ASSERT_STR_EQ("username", s->replacement);
    ASSERT_TRUE(s->machine_applicable);
}

// Test suggestion ranking
TEST(suggest_closest_match_first) {
    const char *source =
        "let user = 1;\n"
        "let username = 2;\n" 
        "let user_name = 3;\n"
        "print(usernme);\n";  // Typo
    
    Semantic *sem = analyze(source);
    Error *e = first_error(sem);
    
    // username should be suggested first (closest match)
    ASSERT_STR_EQ("username", e->suggestions[0]->replacement);
}

// Test that bad suggestions are not generated
TEST(no_suggestion_for_unrelated_names) {
    const char *source =
        "let apple = 1;\n"
        "print(zebra);\n";  // Completely different
    
    Semantic *sem = analyze(source);
    Error *e = first_error(sem);
    
    // Should not suggest "apple" as it's too different
    ASSERT_EQ(0, e->suggestion_count);
}
```

### Suggestion Quality Metrics

Track suggestion quality:

| Metric | Target |
|--------|--------|
| Suggestions per error | > 50% |
| Correct suggestion in top 3 | > 90% |
| Machine-applicable fixes | > 30% |
| False suggestion rate | < 5% |

---

*Last updated: January 2026*
