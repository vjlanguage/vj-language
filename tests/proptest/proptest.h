/**
 * VJ Language Property-Based Testing Framework
 * 
 * Provides QuickCheck-style property testing for VJ components.
 */

#ifndef VJ_PROPTEST_H
#define VJ_PROPTEST_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Generator Types
// ============================================================================

typedef struct PropTestRng PropTestRng;
typedef struct PropTestGen PropTestGen;

typedef void (*GeneratorFn)(PropTestRng* rng, void* output);
typedef bool (*PropertyFn)(const void* input, size_t size);
typedef void (*ShrinkFn)(const void* input, void* output);

// Built-in generators
typedef enum {
    GEN_BOOL,
    GEN_U8, GEN_U16, GEN_U32, GEN_U64,
    GEN_I8, GEN_I16, GEN_I32, GEN_I64,
    GEN_F32, GEN_F64,
    GEN_CHAR, GEN_ASCII_CHAR,
    GEN_STRING, GEN_ASCII_STRING,
    GEN_BYTES,
    GEN_VJ_IDENTIFIER,
    GEN_VJ_STRING_LITERAL,
    GEN_VJ_EXPR,
    GEN_VJ_STMT,
    GEN_VJ_TYPE,
    GEN_VJ_PROGRAM
} GeneratorType;

// ============================================================================
// Configuration
// ============================================================================

typedef struct {
    size_t num_tests;           // Number of test cases to generate
    size_t max_shrink_steps;    // Max shrinking iterations
    uint64_t seed;              // Random seed (0 = random)
    size_t max_size;            // Max size hint for generators
    bool verbose;               // Print progress
    bool print_counterexample;  // Print failing input
} PropTestConfig;

PropTestConfig proptest_config_default(void);

// ============================================================================
// Test Results
// ============================================================================

typedef struct {
    bool passed;
    size_t tests_run;
    size_t tests_passed;
    const char* failure_reason;
    void* counterexample;
    size_t counterexample_size;
    size_t shrink_steps;
} PropTestResult;

// ============================================================================
// Core API
// ============================================================================

/**
 * Initialize property testing subsystem
 */
bool proptest_init(const PropTestConfig* config);

/**
 * Shutdown property testing subsystem
 */
void proptest_shutdown(void);

/**
 * Run a property test
 */
PropTestResult proptest_run(
    const char* name,
    PropertyFn property,
    GeneratorType gen_type,
    size_t input_size
);

/**
 * Run a property test with custom generator
 */
PropTestResult proptest_run_custom(
    const char* name,
    PropertyFn property,
    GeneratorFn generator,
    ShrinkFn shrinker,
    size_t input_size
);

/**
 * Free result resources
 */
void proptest_result_free(PropTestResult* result);

// ============================================================================
// Random Number Generator
// ============================================================================

/**
 * Create RNG with seed
 */
PropTestRng* proptest_rng_create(uint64_t seed);

/**
 * Destroy RNG
 */
void proptest_rng_destroy(PropTestRng* rng);

/**
 * Generate random values
 */
uint64_t proptest_rng_u64(PropTestRng* rng);
uint32_t proptest_rng_u32(PropTestRng* rng);
double proptest_rng_f64(PropTestRng* rng);  // [0.0, 1.0)
bool proptest_rng_bool(PropTestRng* rng);
uint64_t proptest_rng_range(PropTestRng* rng, uint64_t min, uint64_t max);

// ============================================================================
// Built-in Generators
// ============================================================================

// Primitive generators
void gen_bool(PropTestRng* rng, bool* out);
void gen_u8(PropTestRng* rng, uint8_t* out);
void gen_u16(PropTestRng* rng, uint16_t* out);
void gen_u32(PropTestRng* rng, uint32_t* out);
void gen_u64(PropTestRng* rng, uint64_t* out);
void gen_i8(PropTestRng* rng, int8_t* out);
void gen_i16(PropTestRng* rng, int16_t* out);
void gen_i32(PropTestRng* rng, int32_t* out);
void gen_i64(PropTestRng* rng, int64_t* out);
void gen_f32(PropTestRng* rng, float* out);
void gen_f64(PropTestRng* rng, double* out);
void gen_char(PropTestRng* rng, char* out);
void gen_ascii_char(PropTestRng* rng, char* out);

// String generators
typedef struct {
    char* data;
    size_t len;
} GenString;

void gen_string(PropTestRng* rng, GenString* out, size_t max_len);
void gen_ascii_string(PropTestRng* rng, GenString* out, size_t max_len);
void gen_string_free(GenString* s);

// Byte generators
typedef struct {
    uint8_t* data;
    size_t len;
} GenBytes;

void gen_bytes(PropTestRng* rng, GenBytes* out, size_t max_len);
void gen_bytes_free(GenBytes* b);

// ============================================================================
// VJ-Specific Generators
// ============================================================================

// Identifier generator (valid VJ identifiers)
void gen_vj_identifier(PropTestRng* rng, GenString* out);

// Number literal generator
typedef enum {
    VJ_NUM_INT,
    VJ_NUM_FLOAT,
    VJ_NUM_HEX,
    VJ_NUM_BIN,
    VJ_NUM_OCT,
} GenVjNumberKind;

typedef struct {
    GenVjNumberKind kind;
    union {
        int64_t int_val;
        double float_val;
    };
    char repr[64];
} GenVjNumber;

void gen_vj_number(PropTestRng* rng, GenVjNumber* out);

// String literal generator
void gen_vj_string_literal(PropTestRng* rng, GenString* out);

// Expression generator
typedef struct GenVjExpr GenVjExpr;
typedef enum {
    VJ_EXPR_LITERAL,
    VJ_EXPR_IDENT,
    VJ_EXPR_BINARY,
    VJ_EXPR_UNARY,
    VJ_EXPR_CALL,
    VJ_EXPR_INDEX,
    VJ_EXPR_FIELD,
} GenVjExprKind;

struct GenVjExpr {
    GenVjExprKind kind;
    char repr[256];
};

void gen_vj_expr(PropTestRng* rng, GenVjExpr* out, int max_depth);

// Statement generator
typedef enum {
    VJ_STMT_LET,
    VJ_STMT_ASSIGN,
    VJ_STMT_IF,
    VJ_STMT_WHILE,
    VJ_STMT_RETURN,
    VJ_STMT_EXPR,
} GenVjStmtKind;

typedef struct {
    GenVjStmtKind kind;
    char repr[512];
} GenVjStmt;

void gen_vj_stmt(PropTestRng* rng, GenVjStmt* out, int max_depth);

// Type generator
typedef enum {
    VJ_TYPE_PRIMITIVE,
    VJ_TYPE_ARRAY,
    VJ_TYPE_POINTER,
    VJ_TYPE_FUNCTION,
    VJ_TYPE_NAMED,
} GenVjTypeKind;

typedef struct {
    GenVjTypeKind kind;
    char repr[128];
} GenVjType;

void gen_vj_type(PropTestRng* rng, GenVjType* out, int max_depth);

// Full program generator
typedef struct {
    char* source;
    size_t len;
} GenVjProgram;

void gen_vj_program(PropTestRng* rng, GenVjProgram* out, size_t max_functions);
void gen_vj_program_free(GenVjProgram* p);

// ============================================================================
// Shrinking
// ============================================================================

// Shrink integers towards zero
void shrink_u64(uint64_t input, uint64_t* output);
void shrink_i64(int64_t input, int64_t* output);

// Shrink strings (remove characters)
void shrink_string(const GenString* input, GenString* output);

// Shrink bytes (remove bytes)
void shrink_bytes(const GenBytes* input, GenBytes* output);

// Shrink VJ expressions (simplify)
void shrink_vj_expr(const GenVjExpr* input, GenVjExpr* output);

// ============================================================================
// Combinators
// ============================================================================

// One of many choices
void gen_one_of(PropTestRng* rng, const void** choices, size_t count, void** out);

// Optional value
void gen_option(PropTestRng* rng, GeneratorFn inner, void* out, bool* present);

// Array of values
void gen_array(PropTestRng* rng, GeneratorFn elem_gen, void* out, 
               size_t elem_size, size_t max_len, size_t* actual_len);

// Filtered generator
bool gen_filter(PropTestRng* rng, GeneratorFn gen, bool (*pred)(const void*),
                void* out, size_t max_attempts);

// ============================================================================
// Property Macros
// ============================================================================

#define PROP_ASSERT(cond) \
    do { if (!(cond)) return false; } while(0)

#define PROP_ASSERT_EQ(a, b) \
    do { if ((a) != (b)) return false; } while(0)

// Define a property test
#define PROPERTY(name, input_type) \
    static bool prop_##name(const input_type* input)

// Run a property
#define CHECK_PROPERTY(name, gen_type, size) \
    proptest_run(#name, (PropertyFn)prop_##name, gen_type, size)

#endif // VJ_PROPTEST_H
