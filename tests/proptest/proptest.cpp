/**
 * VJ Language Property-Based Testing Implementation
 */

#include "proptest.h"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include <cstdint>
#include <_string.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

// ============================================================================
// RNG Implementation (xoshiro256**)
// ============================================================================

struct PropTestRng {
    uint64_t s[4];
};

static inline uint64_t rotl(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

PropTestRng* proptest_rng_create(uint64_t seed) {
    PropTestRng* rng = static_cast<PropTestRng*>(calloc(1, sizeof(PropTestRng)));
    if (!rng) return nullptr;
    
    // Simple seed expansion
    rng->s[0] = seed;
    rng->s[1] = seed ^ 0x9E3779B97F4A7C15ULL;
    rng->s[2] = seed ^ 0x6A09E667F3BCC908ULL;
    rng->s[3] = seed ^ 0xBB67AE8584CAA73BULL;
    
    // Warm up
    for (int i = 0; i < 20; i++) {
        proptest_rng_u64(rng);
    }
    
    return rng;
}

void proptest_rng_destroy(PropTestRng* rng) {
    free(rng);
}

uint64_t proptest_rng_u64(PropTestRng* rng) {
    const uint64_t result = rotl(rng->s[1] * 5, 7) * 9;
    const uint64_t t = rng->s[1] << 17;
    
    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];
    
    rng->s[2] ^= t;
    rng->s[3] = rotl(rng->s[3], 45);
    
    return result;
}

uint32_t proptest_rng_u32(PropTestRng* rng) {
    return (uint32_t)(proptest_rng_u64(rng) >> 32);
}

double proptest_rng_f64(PropTestRng* rng) {
    return static_cast<double>(proptest_rng_u64(rng) >> 11) * 0x1.0p-53;
}

bool proptest_rng_bool(PropTestRng* rng) {
    return (proptest_rng_u64(rng) & 1) != 0U;
}

uint64_t proptest_rng_range(PropTestRng* rng, uint64_t min, uint64_t max) {
    if (min >= max) return min;
    uint64_t const range = max - min;
    return min + (proptest_rng_u64(rng) % range);
}

// ============================================================================
// Globals
// ============================================================================

static PropTestConfig g_config = {};
static PropTestRng* g_rng = nullptr;
static bool g_initialized = false;

// ============================================================================
// Configuration
// ============================================================================

PropTestConfig proptest_config_default(void) {
    return (PropTestConfig){
        .num_tests = 100,
        .max_shrink_steps = 100,
        .seed = 0,
        .max_size = 1024,
        .verbose = false,
        .print_counterexample = true
    };
}

// ============================================================================
// Initialization
// ============================================================================

bool proptest_init(const PropTestConfig* config) {
    if (g_initialized) return true;
    
    if (config) {
        g_config = *config;
    } else {
        g_config = proptest_config_default();
    }
    
    if (g_config.seed == 0) {
        g_config.seed = (uint64_t)time(nullptr);
    }
    
    g_rng = proptest_rng_create(g_config.seed);
    if (!g_rng) return false;
    
    g_initialized = true;
    return true;
}

void proptest_shutdown(void) {
    if (g_rng) {
        proptest_rng_destroy(g_rng);
        g_rng = nullptr;
    }
    g_initialized = false;
}

// ============================================================================
// Primitive Generators
// ============================================================================

void gen_bool(PropTestRng* rng, bool* out) {
    *out = proptest_rng_bool(rng);
}

void gen_u8(PropTestRng* rng, uint8_t* out) {
    *out = (uint8_t)proptest_rng_u32(rng);
}

void gen_u16(PropTestRng* rng, uint16_t* out) {
    *out = (uint16_t)proptest_rng_u32(rng);
}

void gen_u32(PropTestRng* rng, uint32_t* out) {
    *out = proptest_rng_u32(rng);
}

void gen_u64(PropTestRng* rng, uint64_t* out) {
    *out = proptest_rng_u64(rng);
}

void gen_i8(PropTestRng* rng, int8_t* out) {
    *out = (int8_t)proptest_rng_u32(rng);
}

void gen_i16(PropTestRng* rng, int16_t* out) {
    *out = (int16_t)proptest_rng_u32(rng);
}

void gen_i32(PropTestRng* rng, int32_t* out) {
    *out = (int32_t)proptest_rng_u32(rng);
}

void gen_i64(PropTestRng* rng, int64_t* out) {
    *out = (int64_t)proptest_rng_u64(rng);
}

void gen_f32(PropTestRng* rng, float* out) {
    *out = (float)proptest_rng_f64(rng);
}

void gen_f64(PropTestRng* rng, double* out) {
    *out = proptest_rng_f64(rng);
}

void gen_char(PropTestRng* rng, char* out) {
    *out = (char)proptest_rng_range(rng, 0, 256);
}

void gen_ascii_char(PropTestRng* rng, char* out) {
    *out = (char)proptest_rng_range(rng, 32, 127);
}

// ============================================================================
// String Generators
// ============================================================================

void gen_string(PropTestRng* rng, GenString* out, size_t max_len) {
    size_t const len = proptest_rng_range(rng, 0, max_len + 1);
    out->data = static_cast<decltype(out->data)>(malloc(len + 1));
    out->len = len;
    
    for (size_t i = 0; i < len; i++) {
        out->data[i] = (char)proptest_rng_range(rng, 1, 256);
    }
    out->data[len] = '\0';
}

void gen_ascii_string(PropTestRng* rng, GenString* out, size_t max_len) {
    size_t const len = proptest_rng_range(rng, 0, max_len + 1);
    out->data = static_cast<decltype(out->data)>(malloc(len + 1));
    out->len = len;
    
    for (size_t i = 0; i < len; i++) {
        out->data[i] = (char)proptest_rng_range(rng, 32, 127);
    }
    out->data[len] = '\0';
}

void gen_string_free(GenString* s) {
    if (s) free(s->data);
}

// ============================================================================
// Bytes Generators
// ============================================================================

void gen_bytes(PropTestRng* rng, GenBytes* out, size_t max_len) {
    size_t const len = proptest_rng_range(rng, 0, max_len + 1);
    out->data = len == 0 ? nullptr : static_cast<decltype(out->data)>(malloc(len));
    out->len = len;
    
    for (size_t i = 0; i < len; i++) {
        out->data[i] = (uint8_t)proptest_rng_u32(rng);
    }
}

void gen_bytes_free(GenBytes* b) {
    if (b) free(b->data);
}

// ============================================================================
// VJ-Specific Generators
// ============================================================================

void gen_vj_identifier(PropTestRng* rng, GenString* out) {
    static const char first_chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
    static const char rest_chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";

    size_t const len = proptest_rng_range(rng, 1, 32);
    out->data = static_cast<decltype(out->data)>(malloc(len + 1));
    out->len = len;
    
    out->data[0] = first_chars[proptest_rng_range(rng, 0, sizeof(first_chars) - 1)];
    for (size_t i = 1; i < len; i++) {
        out->data[i] = rest_chars[proptest_rng_range(rng, 0, sizeof(rest_chars) - 1)];
    }
    out->data[len] = '\0';
}

void gen_vj_number(PropTestRng* rng, GenVjNumber* out) {
    out->kind = static_cast<GenVjNumberKind>(proptest_rng_range(rng, 0, 5));
    
    switch (out->kind) {
        case VJ_NUM_INT:
            out->int_val = (int64_t)proptest_rng_range(rng, 0, 1000000);
            snprintf(out->repr, sizeof(out->repr), "%lld", (long long)out->int_val);
            break;
            
        case VJ_NUM_FLOAT:
            out->float_val = proptest_rng_f64(rng) * 1000.0;
            snprintf(out->repr, sizeof(out->repr), "%.6f", out->float_val);
            break;
            
        case VJ_NUM_HEX:
            out->int_val = (int64_t)proptest_rng_range(rng, 0, 0xFFFF);
            snprintf(out->repr, sizeof(out->repr), "0x%llX", (long long)out->int_val);
            break;
            
        case VJ_NUM_BIN:
            out->int_val = (int64_t)proptest_rng_range(rng, 0, 255);
            snprintf(out->repr, sizeof(out->repr), "0b");
            for (int i = 7; i >= 0; i--) {
                out->repr[2 + (7 - i)] = ((out->int_val >> i) & 1) ? '1' : '0';
            }
            out->repr[10] = '\0';
            break;
            
        case VJ_NUM_OCT:
            out->int_val = (int64_t)proptest_rng_range(rng, 0, 0777);
            snprintf(out->repr, sizeof(out->repr), "0o%llo", (long long)out->int_val);
            break;
    }
}

void gen_vj_string_literal(PropTestRng* rng, GenString* out) {
    size_t const len = proptest_rng_range(rng, 0, 64);
    out->data = static_cast<decltype(out->data)>(malloc(len + 3));  // quotes + null
    out->len = len + 2;
    
    out->data[0] = '"';
    for (size_t i = 0; i < len; i++) {
        char c = (char)proptest_rng_range(rng, 32, 127);
        if (c == '"' || c == '\\') c = 'x';  // Avoid escapes for simplicity
        out->data[i + 1] = c;
    }
    out->data[len + 1] = '"';
    out->data[len + 2] = '\0';
}

void gen_vj_expr(PropTestRng* rng, GenVjExpr* out, int max_depth) {
    if (max_depth <= 0) {
        // Base case: literal or identifier
        if (proptest_rng_bool(rng)) {
            out->kind = VJ_EXPR_LITERAL;
            GenVjNumber num;
            gen_vj_number(rng, &num);
            strncpy(out->repr, num.repr, sizeof(out->repr) - 1);
        } else {
            out->kind = VJ_EXPR_IDENT;
            GenString id;
            gen_vj_identifier(rng, &id);
            strncpy(out->repr, id.data, sizeof(out->repr) - 1);
            gen_string_free(&id);
        }
        return;
    }
    
    out->kind = static_cast<GenVjExprKind>(proptest_rng_range(rng, 0, 5));
    
    switch (out->kind) {
        case VJ_EXPR_LITERAL: {
            GenVjNumber num;
            gen_vj_number(rng, &num);
            strncpy(out->repr, num.repr, sizeof(out->repr) - 1);
            break;
        }
        
        case VJ_EXPR_IDENT: {
            GenString id;
            gen_vj_identifier(rng, &id);
            strncpy(out->repr, id.data, sizeof(out->repr) - 1);
            gen_string_free(&id);
            break;
        }
        
        case VJ_EXPR_BINARY: {
            static const char* const ops[] = {
                "+", "-", "*", "/", "%", "==", "!=", "<", ">", "<=", ">="};
            GenVjExpr left;
            GenVjExpr right;
            gen_vj_expr(rng, &left, max_depth - 1);
            gen_vj_expr(rng, &right, max_depth - 1);
            const char* op = ops[proptest_rng_range(rng, 0, sizeof(ops)/sizeof(ops[0]))];
            snprintf(out->repr, sizeof(out->repr), "(%s %s %s)", left.repr, op, right.repr);
            break;
        }
        
        case VJ_EXPR_UNARY: {
            static const char* const ops[] = {"-", "!", "~"};
            GenVjExpr inner;
            gen_vj_expr(rng, &inner, max_depth - 1);
            const char* op = ops[proptest_rng_range(rng, 0, sizeof(ops)/sizeof(ops[0]))];
            snprintf(out->repr, sizeof(out->repr), "(%s%s)", op, inner.repr);
            break;
        }
        
        case VJ_EXPR_CALL: {
            GenString fn;
            gen_vj_identifier(rng, &fn);
            GenVjExpr arg;
            gen_vj_expr(rng, &arg, max_depth - 1);
            snprintf(out->repr, sizeof(out->repr), "%s(%s)", fn.data, arg.repr);
            gen_string_free(&fn);
            break;
        }
        
        default:
            out->kind = VJ_EXPR_LITERAL;
            strcpy(out->repr, "42");
            break;
    }
}

void gen_vj_stmt(PropTestRng* rng, GenVjStmt* out, int max_depth) {
    out->kind = static_cast<GenVjStmtKind>(proptest_rng_range(rng, 0, 6));
    
    switch (out->kind) {
        case VJ_STMT_LET: {
            GenString id;
            gen_vj_identifier(rng, &id);
            GenVjExpr expr;
            gen_vj_expr(rng, &expr, max_depth);
            snprintf(out->repr, sizeof(out->repr), "let %s = %s;", id.data, expr.repr);
            gen_string_free(&id);
            break;
        }
        
        case VJ_STMT_ASSIGN: {
            GenString id;
            gen_vj_identifier(rng, &id);
            GenVjExpr expr;
            gen_vj_expr(rng, &expr, max_depth);
            snprintf(out->repr, sizeof(out->repr), "%s = %s;", id.data, expr.repr);
            gen_string_free(&id);
            break;
        }
        
        case VJ_STMT_IF: {
            GenVjExpr cond;
            gen_vj_expr(rng, &cond, max_depth);
            snprintf(out->repr, sizeof(out->repr), "if %s { }", cond.repr);
            break;
        }
        
        case VJ_STMT_WHILE: {
            GenVjExpr cond;
            gen_vj_expr(rng, &cond, max_depth);
            snprintf(out->repr, sizeof(out->repr), "while %s { }", cond.repr);
            break;
        }
        
        case VJ_STMT_RETURN: {
            GenVjExpr expr;
            gen_vj_expr(rng, &expr, max_depth);
            snprintf(out->repr, sizeof(out->repr), "return %s;", expr.repr);
            break;
        }
        
        case VJ_STMT_EXPR: {
            GenVjExpr expr;
            gen_vj_expr(rng, &expr, max_depth);
            snprintf(out->repr, sizeof(out->repr), "%s;", expr.repr);
            break;
        }
    }
}

void gen_vj_type(PropTestRng* rng, GenVjType* out, int max_depth) {
    if (max_depth <= 0) {
        out->kind = VJ_TYPE_PRIMITIVE;
        static const char* const prims[] = {"i32", "i64", "f32", "f64", "bool", "u8", "void"};
        snprintf(out->repr, sizeof(out->repr), "%s",
                 prims[proptest_rng_range(rng, 0, sizeof(prims) / sizeof(prims[0]))]);
        return;
    }
    
    out->kind = static_cast<GenVjTypeKind>(proptest_rng_range(rng, 0, 5));
    
    switch (out->kind) {
        case VJ_TYPE_PRIMITIVE: {
            static const char* const prims[] = {"i32",  "i64", "f32", "f64",
                                                      "bool", "u8",  "void"};
            snprintf(out->repr, sizeof(out->repr), "%s",
                     prims[proptest_rng_range(rng, 0, sizeof(prims) / sizeof(prims[0]))]);
            break;
        }
        
        case VJ_TYPE_ARRAY: {
            GenVjType inner;
            gen_vj_type(rng, &inner, max_depth - 1);
            snprintf(out->repr, sizeof(out->repr), "[%s]", inner.repr);
            break;
        }
        
        case VJ_TYPE_POINTER: {
            GenVjType inner;
            gen_vj_type(rng, &inner, max_depth - 1);
            snprintf(out->repr, sizeof(out->repr), "*%s", inner.repr);
            break;
        }
        
        case VJ_TYPE_FUNCTION: {
            GenVjType ret;
            gen_vj_type(rng, &ret, max_depth - 1);
            snprintf(out->repr, sizeof(out->repr), "fn() -> %s", ret.repr);
            break;
        }
        
        case VJ_TYPE_NAMED: {
            GenString id;
            gen_vj_identifier(rng, &id);
            strncpy(out->repr, id.data, sizeof(out->repr) - 1);
            gen_string_free(&id);
            break;
        }
    }
}

void gen_vj_program(PropTestRng* rng, GenVjProgram* out, size_t max_functions) {
    size_t const num_funcs = proptest_rng_range(rng, 1, max_functions + 1);

    // Estimate size
    size_t const buffer_size = num_funcs * 256;
    out->source = static_cast<decltype(out->source)>(malloc(buffer_size));
    out->len = 0;
    
    for (size_t i = 0; i < num_funcs; i++) {
        GenString name;
        gen_vj_identifier(rng, &name);
        GenVjType ret;
        gen_vj_type(rng, &ret, 1);
        
        int written = snprintf(out->source + out->len, buffer_size - out->len,
                               "fn %s() -> %s {\n", name.data, ret.repr);
        out->len += written;
        
        // Add some statements
        size_t const num_stmts = proptest_rng_range(rng, 0, 5);
        for (size_t j = 0; j < num_stmts; j++) {
            GenVjStmt stmt;
            gen_vj_stmt(rng, &stmt, 2);
            written = snprintf(out->source + out->len, buffer_size - out->len,
                               "    %s\n", stmt.repr);
            out->len += written;
        }
        
        written = snprintf(out->source + out->len, buffer_size - out->len, "}\n\n");
        out->len += written;
        
        gen_string_free(&name);
    }
}

void gen_vj_program_free(GenVjProgram* p) {
    if (p) free(p->source);
}

// ============================================================================
// Shrinking
// ============================================================================

void shrink_u64(uint64_t input, uint64_t* output) {
    if (input == 0) {
        *output = 0;
    } else {
        *output = input / 2;
    }
}

void shrink_i64(int64_t input, int64_t* output) {
    if (input == 0) {
        *output = 0;
    } else {
        *output = input / 2;
    }
}

void shrink_string(const GenString* input, GenString* output) {
    if (input->len <= 1) {
        output->data = strdup("");
        output->len = 0;
        return;
    }
    
    // Remove one character from the middle
    output->len = input->len - 1;
    output->data = static_cast<decltype(output->data)>(malloc(output->len + 1));
    size_t const mid = input->len / 2;
    memcpy(output->data, input->data, mid);
    memcpy(output->data + mid, input->data + mid + 1, input->len - mid - 1);
    output->data[output->len] = '\0';
}

void shrink_bytes(const GenBytes* input, GenBytes* output) {
    if (input->len <= 1) {
        output->data = nullptr;
        output->len = 0;
        return;
    }
    
    output->len = input->len - 1;
    output->data = static_cast<decltype(output->data)>(malloc(output->len));
    size_t const mid = input->len / 2;
    memcpy(output->data, input->data, mid);
    memcpy(output->data + mid, input->data + mid + 1, input->len - mid - 1);
}

void shrink_vj_expr(const GenVjExpr* input, GenVjExpr* output) {
    // Simplify to a literal
    output->kind = VJ_EXPR_LITERAL;
    strcpy(output->repr, "0");
    (void)input;
}

// ============================================================================
// Core Test Runner
// ============================================================================

PropTestResult proptest_run(
    const char* name,
    PropertyFn property,
    GeneratorType gen_type,
    size_t input_size
) {
    PropTestResult result = {
        .passed = true,
        .tests_run = 0,
        .tests_passed = 0,
        .failure_reason = nullptr,
        .counterexample = nullptr,
        .counterexample_size = 0,
        .shrink_steps = 0
    };
    
    if (!g_initialized) {
        result.passed = false;
        result.failure_reason = "Property testing not initialized";
        return result;
    }
    
    if (g_config.verbose) {
        printf("Running property: %s\n", name);
    }

    void* input = malloc(input_size);
    if (!input) {
        result.passed = false;
        result.failure_reason = "Out of memory";
        return result;
    }
    
    for (size_t i = 0; i < g_config.num_tests; i++) {
        // Generate input based on type
        switch (gen_type) {
            case GEN_BOOL: gen_bool(g_rng, (bool*)input); break;
            case GEN_U8: gen_u8(g_rng, (uint8_t*)input); break;
            case GEN_U16: gen_u16(g_rng, (uint16_t*)input); break;
            case GEN_U32: gen_u32(g_rng, (uint32_t*)input); break;
            case GEN_U64: gen_u64(g_rng, (uint64_t*)input); break;
            case GEN_I8: gen_i8(g_rng, (int8_t*)input); break;
            case GEN_I16: gen_i16(g_rng, (int16_t*)input); break;
            case GEN_I32: gen_i32(g_rng, (int32_t*)input); break;
            case GEN_I64: gen_i64(g_rng, (int64_t*)input); break;
            case GEN_F32: gen_f32(g_rng, (float*)input); break;
            case GEN_F64: gen_f64(g_rng, (double*)input); break;
            default:
                // For complex types, just use random bytes
                for (size_t j = 0; j < input_size; j++) {
                    ((uint8_t*)input)[j] = (uint8_t)proptest_rng_u32(g_rng);
                }
                break;
        }
        
        result.tests_run++;
        
        // Test property
        if (property(input, input_size)) {
            result.tests_passed++;
        } else {
            result.passed = false;
            result.failure_reason = "Property failed";
            
            // Save counterexample
            result.counterexample = malloc(input_size);
            memcpy(result.counterexample, input, input_size);
            result.counterexample_size = input_size;
            
            if (g_config.print_counterexample) {
                printf("Counterexample found for %s at test %zu\n", name, i);
            }
            
            break;
        }
    }
    
    free(input);
    
    if (g_config.verbose) {
        printf("  %zu/%zu tests passed\n", result.tests_passed, result.tests_run);
    }
    
    return result;
}

PropTestResult proptest_run_custom(
    const char* name,
    PropertyFn property,
    GeneratorFn generator,
    ShrinkFn shrinker,
    size_t input_size
) {
    PropTestResult result = {
        .passed = true,
        .tests_run = 0,
        .tests_passed = 0,
        .failure_reason = nullptr,
        .counterexample = nullptr,
        .counterexample_size = 0,
        .shrink_steps = 0
    };
    
    if (!g_initialized) {
        result.passed = false;
        result.failure_reason = "Property testing not initialized";
        return result;
    }

    void* input = malloc(input_size);
    void* shrunk = (shrinker ? malloc(input_size) : nullptr);

    if (!input) {
        free(shrunk);
        result.passed = false;
        result.failure_reason = "Out of memory";
        return result;
    }
    
    for (size_t i = 0; i < g_config.num_tests; i++) {
        generator(g_rng, input);
        result.tests_run++;
        
        if (property(input, input_size)) {
            result.tests_passed++;
        } else {
            result.passed = false;
            result.failure_reason = "Property failed";
            
            // Try to shrink
            if (shrinker && shrunk) {
                for (size_t s = 0; s < g_config.max_shrink_steps; s++) {
                    shrinker(input, shrunk);
                    if (!property(shrunk, input_size)) {
                        memcpy(input, shrunk, input_size);
                        result.shrink_steps++;
                    } else {
                        break;
                    }
                }
            }
            
            // Save counterexample
            result.counterexample = malloc(input_size);
            memcpy(result.counterexample, input, input_size);
            result.counterexample_size = input_size;
            
            if (g_config.print_counterexample) {
                printf("Counterexample found for %s (shrunk %zu steps)\n", 
                       name, result.shrink_steps);
            }
            
            break;
        }
    }
    
    free(input);
    free(shrunk);
    
    return result;
}

void proptest_result_free(PropTestResult* result) {
    if (result && result->counterexample) {
        free(result->counterexample);
        result->counterexample = nullptr;
    }
}

// ============================================================================
// Combinators
// ============================================================================

void gen_one_of(PropTestRng* rng, const void** choices, size_t count, void** out) {
    size_t const idx = proptest_rng_range(rng, 0, count);
    *out = (void*)choices[idx];
}

void gen_option(PropTestRng* rng, GeneratorFn inner, void* out, bool* present) {
    *present = proptest_rng_bool(rng);
    if (*present) {
        inner(rng, out);
    }
}

void gen_array(PropTestRng* rng, GeneratorFn elem_gen, void* out,
               size_t elem_size, size_t max_len, size_t* actual_len) {
    *actual_len = proptest_rng_range(rng, 0, max_len + 1);
    uint8_t* ptr = (uint8_t*)out;
    
    for (size_t i = 0; i < *actual_len; i++) {
        elem_gen(rng, ptr + (i * elem_size));
    }
}

bool gen_filter(PropTestRng* rng, GeneratorFn gen, bool (*pred)(const void*),
                void* out, size_t max_attempts) {
    for (size_t i = 0; i < max_attempts; i++) {
        gen(rng, out);
        if (pred(out)) {
            return true;
        }
    }
    return false;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
