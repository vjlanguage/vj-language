#include "vj/token.hpp"
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"
#include "vj/lexer.hpp"

#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <cctype>
#include <cstdarg>


#define INITIAL_MACRO_CAPACITY 128
#define INITIAL_ERROR_CAPACITY 16
#define MACRO_TABLE_LOAD_NUMERATOR 7
#define MACRO_TABLE_LOAD_DENOMINATOR 10

// Forward declarations
static const char* skip_whitespace(const char* p);
static const char* parse_identifier(const char* p, char* buf, size_t bufsize);

// Hash function for macro names
static size_t hash_string(const char* str) {
    if (!str) return 0;
    size_t hash = 5381;
    int c;
    while ((c = static_cast<unsigned char>(*str++))) {
        hash = ((hash << 5) + hash) + c; // hash * 33 + c
    }
    return hash;
}

// Helper function to duplicate string in arena
static char* arena_strdup(Arena* arena, const char* str) {
    if (!str) return nullptr;
    size_t const len = strlen(str);
    char* copy = static_cast<char*>(arena_alloc(arena, len + 1));
    if (copy) {
        memcpy(copy, str, len + 1);
    }
    return copy;
}

// Create preprocessor
Preprocessor* preprocessor_create(Arena* arena) {
    Preprocessor* pp = static_cast<Preprocessor*>(arena_alloc(arena, sizeof(Preprocessor)));
    if (!pp) return nullptr;
    
    pp->arena = arena;
    pp->macro_capacity = INITIAL_MACRO_CAPACITY;
    pp->macro_count = 0;
    pp->macros = static_cast<decltype(pp->macros)>(arena_alloc(arena, sizeof(PreprocessorMacro*) * pp->macro_capacity));
    if (!pp->macros) return nullptr;
    
    // Initialize macro table to nullptr
    for (size_t i = 0; i < pp->macro_capacity; i++) {
        pp->macros[i] = nullptr;
    }
    
    pp->conditional_stack = nullptr;
    pp->skip_mode = false;
    pp->current_file = nullptr;
    pp->current_line = 0;
    pp->error_messages = static_cast<decltype(pp->error_messages)>(arena_alloc(arena, sizeof(char*) * INITIAL_ERROR_CAPACITY));
    pp->error_count = 0;
    pp->error_capacity = INITIAL_ERROR_CAPACITY;
    memset(&pp->metrics, 0, sizeof(PreprocessorMetrics));
    
    return pp;
}

// Destroy preprocessor
void preprocessor_destroy(Preprocessor* pp) {
    // Arena-allocated, no explicit cleanup needed
    (void)pp;
}

// Add error message
static void preprocessor_error(Preprocessor* pp, const char* format, ...) { // NOLINT(cert-dcl50-cpp): internal printf-style diagnostic formatter
    if (pp->error_count >= pp->error_capacity) {
        // Reallocate errors array
        size_t const new_capacity = pp->error_capacity * 2;
        char** new_errors = static_cast<char**>(arena_alloc(pp->arena, sizeof(char*) * new_capacity));
        if (!new_errors) return;
        memcpy(reinterpret_cast<void*>(new_errors), reinterpret_cast<const void*>(pp->error_messages),
               sizeof(char*) * pp->error_count);
        pp->error_messages = new_errors;
        pp->error_capacity = new_capacity;
    }
    
    char* buffer = static_cast<char*>(arena_alloc(pp->arena, 512));
    if (!buffer) return;
    
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, 512, format, args);
    va_end(args);
    
    pp->error_messages[pp->error_count++] = buffer;
}

// Find macro by name
static PreprocessorMacro* find_macro(Preprocessor* pp, const char* name) {
    pp->metrics.macro_lookups++;
    
    size_t hash = hash_string(name) % pp->macro_capacity;
    size_t const original_hash = hash;
    size_t collisions = 0;
    
    while (pp->macros[hash] != nullptr) {
        if (strcmp(pp->macros[hash]->name, name) == 0) {
            pp->metrics.macro_collisions += collisions;
            return pp->macros[hash];
        }
        collisions++;
        hash = (hash + 1) % pp->macro_capacity;
        if (hash == original_hash) break; // Full circle
    }
    
    pp->metrics.macro_collisions += collisions;
    return nullptr;
}

static bool resize_macro_table(Preprocessor* pp, size_t new_capacity) {
    if (!pp || new_capacity < INITIAL_MACRO_CAPACITY) {
        return false;
    }

    auto** new_macros = static_cast<PreprocessorMacro**>(
        arena_alloc(pp->arena, sizeof(PreprocessorMacro*) * new_capacity));
    if (!new_macros) {
        return false;
    }
    for (size_t i = 0; i < new_capacity; i++) {
        new_macros[i] = nullptr;
    }

    for (size_t i = 0; i < pp->macro_capacity; i++) {
        PreprocessorMacro* macro = pp->macros[i];
        if (!macro) {
            continue;
        }

        size_t slot = hash_string(macro->name) % new_capacity;
        while (new_macros[slot] != nullptr) {
            slot = (slot + 1) % new_capacity;
        }
        new_macros[slot] = macro;
    }

    pp->macros = new_macros;
    pp->macro_capacity = new_capacity;
    return true;
}

// Insert macro into table
static bool insert_macro(Preprocessor* pp, PreprocessorMacro* macro) {
    // Check if already defined
    if (find_macro(pp, macro->name) != nullptr) {
        return false;
    }

    if ((pp->macro_count + 1) * MACRO_TABLE_LOAD_DENOMINATOR >=
        pp->macro_capacity * MACRO_TABLE_LOAD_NUMERATOR) {
        size_t const new_capacity = pp->macro_capacity * 2;
        if (new_capacity <= pp->macro_capacity || !resize_macro_table(pp, new_capacity)) {
            return false;
        }
    }
    
    // Find empty slot
    size_t hash = hash_string(macro->name) % pp->macro_capacity;
    size_t const original_hash = hash;

    while (pp->macros[hash] != nullptr) {
        hash = (hash + 1) % pp->macro_capacity;
        if (hash == original_hash) {
            size_t const new_capacity = pp->macro_capacity * 2;
            if (new_capacity <= pp->macro_capacity || !resize_macro_table(pp, new_capacity)) {
                return false;
            }
            hash = hash_string(macro->name) % pp->macro_capacity;
            while (pp->macros[hash] != nullptr) {
                hash = (hash + 1) % pp->macro_capacity;
            }
            break;
        }
    }
    
    pp->macros[hash] = macro;
    pp->macro_count++;
    return true;
}

// Define macro
bool preprocessor_define(Preprocessor* pp, const char* name, const char* value) {
    PreprocessorMacro* macro = static_cast<PreprocessorMacro*>(arena_alloc(pp->arena, sizeof(PreprocessorMacro)));
    if (!macro) return false;
    
    macro->name = arena_strdup(pp->arena, name);
    macro->value = value ? arena_strdup(pp->arena, value) : "";
    macro->parameters = nullptr;
    macro->param_count = 0;
    macro->is_function_like = false;
    macro->is_variadic = false;
    macro->line = pp->current_line;
    macro->filename = pp->current_file;
    
    return insert_macro(pp, macro);
}

// Define function-like macro
bool preprocessor_define_function(Preprocessor* pp, const char* name, 
                                  const char* value, const char* const* params,
                                  size_t param_count, bool is_variadic) {
    PreprocessorMacro* macro = static_cast<PreprocessorMacro*>(arena_alloc(pp->arena, sizeof(PreprocessorMacro)));
    if (!macro) return false;
    
    macro->name = arena_strdup(pp->arena, name);
    macro->value = value ? arena_strdup(pp->arena, value) : "";
    macro->parameters = params;
    macro->param_count = param_count;
    macro->is_function_like = true;
    macro->is_variadic = is_variadic;
    macro->line = pp->current_line;
    macro->filename = pp->current_file;
    
    return insert_macro(pp, macro);
}

// Undefine macro
void preprocessor_undef(Preprocessor* pp, const char* name) {
    size_t hash = hash_string(name) % pp->macro_capacity;
    size_t const original_hash = hash;

    while (pp->macros[hash] != nullptr) {
        if (strcmp(pp->macros[hash]->name, name) == 0) {
            pp->macros[hash] = nullptr;
            pp->macro_count--;

            // Rebuild the probe cluster so entries inserted after this slot
            // remain discoverable after deletion.
            size_t next = (hash + 1) % pp->macro_capacity;
            while (pp->macros[next] != nullptr) {
                PreprocessorMacro* displaced = pp->macros[next];
                pp->macros[next] = nullptr;
                pp->macro_count--;
                insert_macro(pp, displaced);
                next = (next + 1) % pp->macro_capacity;
            }
            return;
        }
        hash = (hash + 1) % pp->macro_capacity;
        if (hash == original_hash) break;
    }
}

// Check if macro is defined
bool preprocessor_is_defined(Preprocessor* pp, const char* name) {
    return find_macro(pp, name) != nullptr;
}

// Get macro value
const char* preprocessor_get_macro(Preprocessor* pp, const char* name) {
    PreprocessorMacro const* macro = find_macro(pp, name);
    return macro ? macro->value : nullptr;
}

// Get macro definition struct
PreprocessorMacro* preprocessor_find_macro(Preprocessor* pp, const char* name) {
    return find_macro(pp, name);
}

// Parse macro arguments from invocation
static char** parse_macro_arguments(Arena* arena, const char** text, size_t* arg_count) {
    const char* p = *text;
    p = skip_whitespace(p);
    
    if (*p != '(') {
        *arg_count = 0;
        return nullptr;
    }
    p++; // Skip '('
    
    // Count and parse arguments
    size_t capacity = 8;
    char** args = static_cast<char**>(arena_alloc(arena, sizeof(char*) * capacity));
    *arg_count = 0;
    
    char arg_buffer[1024];
    size_t arg_len = 0;
    int paren_depth = 0;
    
    while (*p) {
        if ((*p == ',' || *p == ')') && paren_depth == 0) {
            // End of argument - trim whitespace from buffer
            // Trim trailing whitespace
            while (arg_len > 0 && isspace(arg_buffer[arg_len - 1])) {
                arg_len--;
            }
            
            // Trim leading whitespace by finding start
            size_t start = 0;
            while (start < arg_len && isspace(arg_buffer[start])) {
                start++;
            }
            
            if (arg_len > start || *arg_count > 0) {
                // Copy trimmed argument
                size_t const trimmed_len = arg_len - start;
                char* trimmed = static_cast<char*>(arena_alloc(arena, trimmed_len + 1));
                if (trimmed_len > 0) {
                    memcpy(trimmed, arg_buffer + start, trimmed_len);
                }
                trimmed[trimmed_len] = '\0';
                args[*arg_count] = trimmed;
                (*arg_count)++;
                arg_len = 0;
                
                if (*arg_count >= capacity) {
                    capacity *= 2;
                    char** new_args = static_cast<char**>(arena_alloc(arena, sizeof(char*) * capacity));
                    memcpy(reinterpret_cast<void*>(new_args), reinterpret_cast<const void*>(args),
                           sizeof(char*) * (*arg_count));
                    args = new_args;
                }
            }
            
            if (*p == ')') {
                p++; // Skip ')'
                *text = p;
                return args;
            }
            p++; // Skip ','
        } else {
            if (*p == '(') paren_depth++;
            if (*p == ')') {
                paren_depth--;
                if (paren_depth < 0) break; // Unbalanced parentheses
            }
            
            if (arg_len < sizeof(arg_buffer) - 1) {
                arg_buffer[arg_len++] = *p;
            }
            p++;
        }
    }
    
    *text = p;
    return args;
}

// Substitute parameters in macro body
static char* substitute_parameters(Arena* arena, const char* body, 
                                   const char* const* params, size_t param_count,
                                   char** args, size_t arg_count) {
    if (!body || param_count != arg_count) return arena_strdup(arena, body);

    size_t capacity = (strlen(body) * 2) + 256;
    char* result = static_cast<char*>(arena_alloc(arena, capacity));
    size_t result_len = 0;
    const char* p = body;
    
    while (*p) {
        if (isalpha(*p) || *p == '_') {
            // Extract identifier
            const char* start = p;
            while (isalnum(*p) || *p == '_') p++;
            size_t const id_len = p - start;

            char identifier[256];
            if (id_len < sizeof(identifier)) {
                memcpy(identifier, start, id_len);
                identifier[id_len] = '\0';
                
                // Check if it's a parameter
                bool found = false;
                for (size_t i = 0; i < param_count; i++) {
                    if (strcmp(identifier, params[i]) == 0) {
                        // Substitute with argument
                        const char* arg = args[i];
                        size_t const arg_len = strlen(arg);

                        if (result_len + arg_len >= capacity) {
                            capacity = (result_len + arg_len + 1) * 2;
                            char* new_result = static_cast<char*>(arena_alloc(arena, capacity));
                            memcpy(new_result, result, result_len);
                            result = new_result;
                        }
                        
                        memcpy(result + result_len, arg, arg_len);
                        result_len += arg_len;
                        found = true;
                        break;
                    }
                }
                
                if (!found) {
                    // Copy identifier as-is
                    if (result_len + id_len >= capacity) {
                        capacity = (result_len + id_len + 1) * 2;
                        char* new_result = static_cast<char*>(arena_alloc(arena, capacity));
                        memcpy(new_result, result, result_len);
                        result = new_result;
                    }
                    memcpy(result + result_len, start, id_len);
                    result_len += id_len;
                }
            } else {
                // Identifier too long, copy as-is
                if (result_len + id_len >= capacity) {
                    capacity = (result_len + id_len + 1) * 2;
                    char* new_result = static_cast<char*>(arena_alloc(arena, capacity));
                    memcpy(new_result, result, result_len);
                    result = new_result;
                }
                memcpy(result + result_len, start, id_len);
                result_len += id_len;
            }
        } else {
            // Copy non-identifier character
            if (result_len + 1 >= capacity) {
                capacity = capacity * 2;
                char* new_result = static_cast<char*>(arena_alloc(arena, capacity));
                memcpy(new_result, result, result_len);
                result = new_result;
            }
            result[result_len++] = *p++;
        }
    }
    
    result[result_len] = '\0';
    return result;
}

// Enhanced macro expansion with function-like macro support
char* preprocessor_expand(Preprocessor* pp, const char* text) {
    if (!text) return nullptr;

    size_t const len = strlen(text);
    size_t capacity = (len * 2) + 1;
    char* result = static_cast<char*>(arena_alloc(pp->arena, capacity));
    if (!result) return nullptr;
    
    size_t result_len = 0;
    const char* p = text;
    
    while (*p) {
        if (isalpha(*p) || *p == '_') {
            // Extract identifier
            const char* start = p;
            while (isalnum(*p) || *p == '_') p++;
            size_t const id_len = p - start;

            char identifier[256];
            if (id_len < sizeof(identifier)) {
                memcpy(identifier, start, id_len);
                identifier[id_len] = '\0';
                
                // Check if it's a macro
                PreprocessorMacro const* macro = find_macro(pp, identifier);
                if (macro) {
                    const char* expanded;
                    
                    if (macro->is_function_like) {
                        // Save position before parsing args
                        const char* saved_p = p;
                        const char* after_ws = skip_whitespace(p);
                        
                        if (*after_ws == '(') {
                            // Function-like macro invocation
                            pp->metrics.function_macro_calls++;
                            size_t arg_count;
                            char** args = parse_macro_arguments(pp->arena, &after_ws, &arg_count);
                            
                            if (arg_count == macro->param_count) {
                                // Substitute parameters
                                expanded = substitute_parameters(pp->arena, macro->value,
                                                                macro->parameters, macro->param_count,
                                                                args, arg_count);
                                p = after_ws; // Update position after arguments
                            } else {
                                // Argument count mismatch, don't expand
                                expanded = identifier;
                            }
                        } else {
                            // Function-like macro without '(' - don't expand
                            expanded = identifier;
                            p = saved_p;
                        }
                    } else {
                        // Object-like macro
                        pp->metrics.macro_expansions++;
                        expanded = macro->value;
                    }
                    
                    // Copy expanded text
                    size_t const exp_len = strlen(expanded);
                    if (result_len + exp_len >= capacity) {
                        capacity = (result_len + exp_len + 1) * 2;
                        char* new_result = static_cast<char*>(arena_alloc(pp->arena, capacity));
                        memcpy(new_result, result, result_len);
                        result = new_result;
                    }
                    memcpy(result + result_len, expanded, exp_len);
                    result_len += exp_len;
                } else {
                    // Not a macro, copy identifier as-is
                    if (result_len + id_len >= capacity) {
                        capacity = (result_len + id_len + 1) * 2;
                        char* new_result = static_cast<char*>(arena_alloc(pp->arena, capacity));
                        memcpy(new_result, result, result_len);
                        result = new_result;
                    }
                    memcpy(result + result_len, start, id_len);
                    result_len += id_len;
                }
            } else {
                // Identifier too long, copy as-is
                if (result_len + id_len >= capacity) {
                    capacity = (result_len + id_len + 1) * 2;
                    char* new_result = static_cast<char*>(arena_alloc(pp->arena, capacity));
                    memcpy(new_result, result, result_len);
                    result = new_result;
                }
                memcpy(result + result_len, start, id_len);
                result_len += id_len;
            }
        } else {
            // Copy non-identifier character
            if (result_len + 1 >= capacity) {
                capacity = capacity * 2;
                char* new_result = static_cast<char*>(arena_alloc(pp->arena, capacity));
                memcpy(new_result, result, result_len);
                result = new_result;
            }
            result[result_len++] = *p++;
        }
    }
    
    result[result_len] = '\0';
    return result;
}

// Skip whitespace in condition string
static const char* skip_whitespace(const char* p) {
    while (*p && isspace(*p)) p++;
    return p;
}

// Parse identifier from condition
static const char* parse_identifier(const char* p, char* buf, size_t bufsize) {
    p = skip_whitespace(p);
    size_t i = 0;
    while (i < bufsize - 1 && (isalnum(*p) || *p == '_')) {
        buf[i++] = *p++;
    }
    buf[i] = '\0';
    return p;
}

// Forward declaration for recursive evaluation
static bool eval_or_expr(Preprocessor* pp, const char** pos);

static const char* skip_ws(const char* p) {
    while (*p && isspace(*p) && *p != '\n') p++;
    return p;
}

// Parse a single primary condition: defined(X), !expr, (expr), number, or macro name
static bool eval_primary(Preprocessor* pp, const char** pos) {
    const char* p = skip_ws(*pos);
    
    // Handle !expr (negation)
    if (*p == '!') {
        p++;
        *pos = p;
        return !eval_primary(pp, pos);
    }
    
    // Handle parenthesized expression
    if (*p == '(') {
        p++;
        *pos = p;
        bool const result = eval_or_expr(pp, pos);
        p = skip_ws(*pos);
        if (*p == ')') p++;
        *pos = p;
        return result;
    }
    
    // Handle defined(MACRO)
    if (strncmp(p, "defined", 7) == 0 && !isalnum(p[7]) && p[7] != '_') {
        p += 7;
        p = skip_ws(p);
        if (*p == '(') {
            p++;
            char macro_name[256];
            p = parse_identifier(p, macro_name, sizeof(macro_name));
            p = skip_ws(p);
            if (*p == ')') p++;
            *pos = p;
            return preprocessor_is_defined(pp, macro_name);
        }
        *pos = p;
        return false;
    }
    
    // Handle numeric literals
    if (isdigit(*p) || ((*p == '-' || *p == '+') && isdigit(p[1]))) {
        errno = 0;
        char* end = nullptr;
        long const parsed_value = strtol(p, &end, 10);
        bool const result = end != p && (parsed_value != 0 || errno == ERANGE);
        if (*p == '-' || *p == '+') p++;
        while (isdigit(*p)) p++;
        *pos = p;
        return result;
    }
    
    // Handle macro name (check if defined)
    if (isalpha(*p) || *p == '_') {
        char macro_name[256];
        const char* after = parse_identifier(p, macro_name, sizeof(macro_name));
        *pos = after;
        return preprocessor_is_defined(pp, macro_name);
    }
    
    // Unrecognized
    *pos = p;
    return false;
}

// Parse && expressions
static bool eval_and_expr(Preprocessor* pp, const char** pos) {
    bool result = eval_primary(pp, pos);
    const char* p = skip_ws(*pos);
    while (p[0] == '&' && p[1] == '&') {
        p += 2;
        *pos = p;
        bool const right = eval_primary(pp, pos);
        result = result && right;
        p = skip_ws(*pos);
    }
    *pos = p;
    return result;
}

// Parse || expressions (lowest precedence)
static bool eval_or_expr(Preprocessor* pp, const char** pos) {
    bool result = eval_and_expr(pp, pos);
    const char* p = skip_ws(*pos);
    while (p[0] == '|' && p[1] == '|') {
        p += 2;
        *pos = p;
        bool const right = eval_and_expr(pp, pos);
        result = result || right;
        p = skip_ws(*pos);
    }
    *pos = p;
    return result;
}

// Evaluate preprocessor condition with support for &&, ||, !, defined(), and parentheses
bool preprocessor_eval_condition(Preprocessor* pp, const char* condition) {
    if (!condition) return false;
    
    condition = skip_whitespace(condition);
    if (*condition == '\0') return false;
    
    const char* pos = condition;
    return eval_or_expr(pp, &pos);
}

// Process #if directive
bool preprocessor_process_if(Preprocessor* pp, const char* condition) {
    pp->metrics.conditional_evaluations++;
    
    ConditionalContext* ctx = static_cast<ConditionalContext*>(arena_alloc(pp->arena, sizeof(ConditionalContext)));
    if (!ctx) return false;
    
    ctx->parent = pp->conditional_stack;
    ctx->line = pp->current_line;
    ctx->has_taken_branch = false;
    
    // If parent is skipping, we skip too
    bool const parent_skipping = pp->skip_mode;

    if (!parent_skipping) {
        bool const result = preprocessor_eval_condition(pp, condition);
        ctx->state = result ? COND_STATE_IF_TRUE : COND_STATE_IF_FALSE;
        ctx->has_taken_branch = result;
        pp->skip_mode = !result;
    } else {
        ctx->state = COND_STATE_IF_FALSE;
        pp->skip_mode = true;
    }
    
    pp->conditional_stack = ctx;
    return true; // Successfully processed directive
}

// Process #elif directive
bool preprocessor_process_elif(Preprocessor* pp, const char* condition) {
    pp->metrics.conditional_evaluations++;
    
    if (!pp->conditional_stack) {
        preprocessor_error(pp, "#elif without #if");
        return false;
    }
    
    ConditionalContext* ctx = pp->conditional_stack;
    
    // If we've already taken a branch, skip this one
    if (ctx->has_taken_branch) {
        ctx->state = COND_STATE_ELIF_FALSE;
        pp->skip_mode = true;
        return true; // Successfully processed, but skipping
    }
    
    // Check if any parent context is skipping
    ConditionalContext const* parent = ctx->parent;
    while (parent) {
        if (parent->state == COND_STATE_IF_FALSE ||
            parent->state == COND_STATE_ELIF_FALSE ||
            parent->state == COND_STATE_ELSE_FALSE) {
            ctx->state = COND_STATE_ELIF_FALSE;
            pp->skip_mode = true;
            return true; // Successfully processed, but parent is skipping
        }
        parent = parent->parent;
    }
    
    // Evaluate condition
    bool const result = preprocessor_eval_condition(pp, condition);
    ctx->state = result ? COND_STATE_ELIF_TRUE : COND_STATE_ELIF_FALSE;
    ctx->has_taken_branch = result;
    pp->skip_mode = !result;
    
    return true; // Successfully processed directive
}

// Process #else directive
bool preprocessor_process_else(Preprocessor* pp) {
    if (!pp->conditional_stack) {
        preprocessor_error(pp, "#else without #if");
        return false;
    }
    
    ConditionalContext* ctx = pp->conditional_stack;
    
    // If we've already taken a branch, skip else
    if (ctx->has_taken_branch) {
        ctx->state = COND_STATE_ELSE_FALSE;
        pp->skip_mode = true;
        return true; // Successfully processed, but skipping
    }
    
    // Check if any parent context is skipping
    ConditionalContext const* parent = ctx->parent;
    while (parent) {
        if (parent->state == COND_STATE_IF_FALSE ||
            parent->state == COND_STATE_ELIF_FALSE ||
            parent->state == COND_STATE_ELSE_FALSE) {
            ctx->state = COND_STATE_ELSE_FALSE;
            pp->skip_mode = true;
            return true; // Successfully processed, but parent is skipping
        }
        parent = parent->parent;
    }
    
    // Else branch is taken
    ctx->state = COND_STATE_ELSE_TRUE;
    ctx->has_taken_branch = true;
    pp->skip_mode = false;
    
    return true;
}

// Process #endif directive
bool preprocessor_process_endif(Preprocessor* pp) {
    if (!pp->conditional_stack) {
        preprocessor_error(pp, "#endif without #if");
        return false;
    }
    
    // Pop conditional stack
    ConditionalContext const* ctx = pp->conditional_stack;
    pp->conditional_stack = ctx->parent;
    
    // Restore skip mode based on parent
    if (pp->conditional_stack) {
        pp->skip_mode = (pp->conditional_stack->state == COND_STATE_IF_FALSE ||
                        pp->conditional_stack->state == COND_STATE_ELIF_FALSE ||
                        pp->conditional_stack->state == COND_STATE_ELSE_FALSE);
    } else {
        pp->skip_mode = false;
    }
    
    return true; // Successfully processed directive
}

// Check if in skip mode
bool preprocessor_is_skipping(Preprocessor* pp) {
    return pp->skip_mode;
}

// Add predefined macros
void preprocessor_add_predefined_macros(Preprocessor* pp, const char* filename) {
    pp->current_file = filename;
    
    // __FILE__
    preprocessor_define(pp, "__FILE__", filename ? filename : "<unknown>");
    
    // __LINE__ (will be updated during processing)
    preprocessor_define(pp, "__LINE__", "1");
    
    // __DATE__ and __TIME__
    time_t const now = time(nullptr);
    struct tm local_tm{};
#ifdef _WIN32
    const bool have_local_time = localtime_s(&local_tm, &now) == 0;
#else
    const bool have_local_time = localtime_r(&now, &local_tm) != nullptr;
#endif
    
    char date_buf[32];
    char time_buf[32];
    if (have_local_time) {
        strftime(date_buf, sizeof(date_buf), "%b %d %Y", &local_tm);
        strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &local_tm);
    } else {
        date_buf[0] = '\0';
        time_buf[0] = '\0';
    }
    
    preprocessor_define(pp, "__DATE__", date_buf);
    preprocessor_define(pp, "__TIME__", time_buf);
    
    // Platform macros
#ifdef __linux__
    preprocessor_define(pp, "VJ_LINUX", "1");
#endif
#ifdef __APPLE__
    preprocessor_define(pp, "VJ_MACOS", "1");
#endif
#ifdef _WIN32
    preprocessor_define(pp, "VJ_WINDOWS", "1");
#endif
#ifdef __x86_64__
    preprocessor_define(pp, "VJ_X86_64", "1");
#endif
#ifdef __aarch64__
    preprocessor_define(pp, "VJ_AARCH64", "1");
#endif
}

// Get error messages
const char** preprocessor_get_errors(Preprocessor* pp, size_t* count) {
    *count = pp->error_count;
    return (const char**)pp->error_messages;
}

// Clear errors
void preprocessor_clear_errors(Preprocessor* pp) {
    pp->error_count = 0;
}

// Process preprocessor directive (integration point with lexer)
bool preprocessor_process_directive(Preprocessor* pp, Lexer* lexer, const Token* token) { // NOLINT(readability-function-size): directive handling is one ordered preprocessing state machine.
    if (!token) return false;
    
    // Update current line
    pp->current_line = token->location.line;
    
    switch (token->type) {
        case TOKEN_PP_IF: {
            // Read condition until end of line
            char condition[512] = {0};
            size_t i = 0;
            // Simple: read rest of line from lexer source
            const char* p = lexer->current;
            while (*p && *p != '\n' && i < sizeof(condition) - 1) {
                condition[i++] = *p++;
            }
            condition[i] = '\0';
            preprocessor_process_if(pp, condition);
            return true;
        }
        
        case TOKEN_PP_ELIF: {
            char condition[512] = {0};
            size_t i = 0;
            const char* p = lexer->current;
            while (*p && *p != '\n' && i < sizeof(condition) - 1) {
                condition[i++] = *p++;
            }
            condition[i] = '\0';
            preprocessor_process_elif(pp, condition);
            return true;
        }
        
        case TOKEN_PP_ELSE:
            preprocessor_process_else(pp);
            return true;
            
        case TOKEN_PP_ENDIF:
            preprocessor_process_endif(pp);
            return true;
            
        case TOKEN_PP_DEFINE: {
            // Read macro name and value
            char name[256] = {0};
            char value[512] = {0};
            const char* p = lexer->current;
            
            // Skip whitespace
            while (*p && isspace(*p) && *p != '\n') p++;
            
            // Read name
            size_t i = 0;
            while (*p && (isalnum(*p) || *p == '_') && i < sizeof(name) - 1) {
                name[i++] = *p++;
            }
            name[i] = '\0';
            
            // Check for function-like macro: '(' immediately after name (no space)
            if (*p == '(') {
                p++; // skip '('
                
                // Parse parameter list
                char** params = static_cast<char**>(arena_alloc(pp->arena, sizeof(char*) * 32)); // max 32 params
                size_t param_count = 0;
                bool is_variadic = false;
                
                // Skip whitespace
                while (*p && isspace(*p) && *p != '\n') p++;
                
                // Parse parameters
                while (*p && *p != ')' && *p != '\n' && param_count < 32) {
                    // Check for variadic (...)
                    if (*p == '.' && *(p+1) == '.' && *(p+2) == '.') {
                        is_variadic = true;
                        p += 3;
                        break;
                    }
                    
                    // Read parameter name
                    char param_name[256] = {0};
                    size_t pi = 0;
                    while (*p && (isalnum(*p) || *p == '_') && pi < sizeof(param_name) - 1) {
                        param_name[pi++] = *p++;
                    }
                    param_name[pi] = '\0';
                    
                    if (pi > 0) {
                        params[param_count] = arena_strdup(pp->arena, param_name);
                        param_count++;
                    }
                    
                    // Skip whitespace and comma
                    while (*p && isspace(*p) && *p != '\n') p++;
                    if (*p == ',') {
                        p++;
                        while (*p && isspace(*p) && *p != '\n') p++;
                    }
                }
                
                // Skip closing ')'
                if (*p == ')') p++;
                
                // Skip whitespace before value
                while (*p && isspace(*p) && *p != '\n') p++;
                
                // Read value (rest of line, handling backslash continuation)
                i = 0;
                while (*p && i < sizeof(value) - 1) {
                    if (*p == '\n') {
                        // Check for backslash continuation
                        if (i > 0 && value[i-1] == '\\') {
                            i--; // remove the backslash
                            p++; // skip newline
                            // Skip leading whitespace on continuation line
                            while (*p && isspace(*p) && *p != '\n') p++;
                            continue;
                        }
                        break;
                    }
                    value[i++] = *p++;
                }
                value[i] = '\0';
                
                // Trim trailing whitespace from value
                while (i > 0 && isspace((unsigned char)value[i-1])) {
                    value[--i] = '\0';
                }
                
                preprocessor_define_function(pp, name, value, params, param_count, is_variadic);
            } else {
                // Object-like macro
                // Skip whitespace
                while (*p && isspace(*p) && *p != '\n') p++;
                
                // Read value (rest of line, handling backslash continuation)
                i = 0;
                while (*p && i < sizeof(value) - 1) {
                    if (*p == '\n') {
                        if (i > 0 && value[i-1] == '\\') {
                            i--; // remove the backslash
                            p++; // skip newline
                            while (*p && isspace(*p) && *p != '\n') p++;
                            continue;
                        }
                        break;
                    }
                    value[i++] = *p++;
                }
                value[i] = '\0';
                
                // Trim trailing whitespace
                while (i > 0 && isspace((unsigned char)value[i-1])) {
                    value[--i] = '\0';
                }
                
                preprocessor_define(pp, name, value);
            }
            return true;
        }
        
        case TOKEN_PP_UNDEF: {
            char name[256] = {0};
            const char* p = lexer->current;
            
            // Skip whitespace
            while (*p && isspace(*p) && *p != '\n') p++;
            
            // Read name
            size_t i = 0;
            while (*p && (isalnum(*p) || *p == '_') && i < sizeof(name) - 1) {
                name[i++] = *p++;
            }
            name[i] = '\0';
            
            preprocessor_undef(pp, name);
            return true;
        }
        
        default:
            return false;
    }
}

// Get performance metrics
const PreprocessorMetrics* preprocessor_get_metrics(Preprocessor* pp) {
    return &pp->metrics;
}

// Print performance metrics
void preprocessor_print_metrics(Preprocessor* pp) {
    printf("\n=== Preprocessor Performance Metrics ===\n");
    printf("Macro expansions:        %zu\n", pp->metrics.macro_expansions);
    printf("Function macro calls:    %zu\n", pp->metrics.function_macro_calls);
    printf("Conditional evaluations: %zu\n", pp->metrics.conditional_evaluations);
    printf("Lines processed:         %zu\n", pp->metrics.lines_processed);
    printf("Lines skipped:           %zu\n", pp->metrics.lines_skipped);
    printf("Macro lookups:           %zu\n", pp->metrics.macro_lookups);
    printf("Hash collisions:         %zu\n", pp->metrics.macro_collisions);
    printf("\nMacro table utilization: %zu/%zu (%.1f%%)\n", pp->macro_count, pp->macro_capacity,
           static_cast<float>(pp->macro_count) / static_cast<float>(pp->macro_capacity) * 100.0F);

    if (pp->metrics.macro_lookups > 0) {
        float const collision_rate =
            static_cast<float>(pp->metrics.macro_collisions) /
                static_cast<float>(pp->metrics.macro_lookups) * 100.0F;
        printf("Hash collision rate:     %.2f%%\n", collision_rate);
    }
    
    if (pp->metrics.lines_processed > 0) {
        float const skip_rate =
            static_cast<float>(pp->metrics.lines_skipped) /
                static_cast<float>(pp->metrics.lines_processed) * 100.0F;
        printf("Lines skipped:           %.1f%%\n", skip_rate);
    }
}

// Reset performance metrics
void preprocessor_reset_metrics(Preprocessor* pp) {
    memset(&pp->metrics, 0, sizeof(PreprocessorMetrics));
}
