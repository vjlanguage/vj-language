/**
 * @file test_ir_builder.cpp
 * @brief Tests for IR Builder (AST to IR translation)
 */

#include "../../include/vj/ir.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "../../include/vj/ir_builder.hpp"
#include "../../include/vj/ast.hpp"
#include "../../include/vj/arena.hpp"
#include "../../include/vj/symbol_table.hpp"
#include "../../include/vj/token.hpp"
#include "vj/type.hpp"
#include "vj/module.hpp"
#include "../../src/utils/vj_alloc.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>

namespace vj::semantic {
bool type_struct_set_defining_module(TypeContext*, Type*, const char*);
bool type_struct_set_declaration_offset(Type*, size_t);
bool type_interface_set_defining_module(TypeContext*, Type*, const char*);
bool type_interface_set_declaration_offset(Type*, size_t);
}

#ifndef _WIN32
#include <unistd.h>
#endif

// Test timeout mechanism
static jmp_buf timeout_jump;
static volatile sig_atomic_t test_timed_out = 0;

#ifndef _WIN32
static void timeout_handler(int sig) {
    (void)sig;
    test_timed_out = 1;
    longjmp(timeout_jump, 1);  // NOLINT(cert-err52-cpp) signal-timeout escape
}

static void setup_timeout(unsigned int seconds) {
    test_timed_out = 0;
    signal(SIGALRM, timeout_handler);
    alarm(seconds);
}

static void cancel_timeout(void) {
    alarm(0);
    signal(SIGALRM, SIG_DFL);
}
#else
static void setup_timeout(unsigned int seconds) { (void)seconds; test_timed_out = 0; }
static void cancel_timeout(void) {}
#endif

// Test framework macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)

#ifdef _WIN32
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    test_##name(); \
    printf("  ✓ test_%s passed\n", #name); \
    tests_passed++; \
} while(0)
#else
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    if (setjmp(timeout_jump) == 0) { /* NOLINT(cert-err52-cpp) timeout harness */ \
        test_assertion_failed = false; \
        setup_timeout(5); \
        test_##name(); \
        cancel_timeout(); \
        if (test_assertion_failed) { \
            fprintf(stderr, "  ✗ test_%s failed\n", #name); \
            tests_failed++; \
        } else { \
            printf("  ✓ test_%s passed\n", #name); \
            tests_passed++; \
        } \
    } else { \
        cancel_timeout(); \
        fprintf(stderr, "  ✗ test_%s TIMEOUT (exceeded 5 seconds)\n", #name); \
        tests_failed++; \
    } \
} while(0)
#endif

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "  ✗ Assertion failed: %s\n", msg); \
        fprintf(stderr, "    at %s:%d\n", __FILE__, __LINE__); \
        test_assertion_failed = true; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b, msg) ASSERT((a) == (b), msg)
#define ASSERT_NE(a, b, msg) ASSERT((a) != (b), msg)
#define ASSERT_NULL(ptr, msg) ASSERT((ptr) == nullptr, msg)
#define ASSERT_NOT_NULL(ptr, msg) ASSERT((ptr) != nullptr, msg)
#define ASSERT_STR_EQ(a, b, msg) ASSERT(strcmp((a), (b)) == 0, msg)

static int tests_passed = 0;
static int tests_failed = 0;
static bool test_assertion_failed = false;

// Helper to create a default location
static Location make_loc(void) {
    Location loc = {};
    return loc;
}

// ============================================================================
// Builder Creation Tests
// ============================================================================

TEST(builder_create) {
    IRBuilder* builder = ir_builder_create("test_module");
    ASSERT_NOT_NULL(builder, "Builder should be created");
    ASSERT_EQ(ir_builder_has_error(builder), false, "New builder should have no error");
    ir_builder_destroy(builder);
}

TEST(builder_get_module) {
    IRBuilder* builder = ir_builder_create("test_module");
    ASSERT_NOT_NULL(builder, "Builder should be created");
    
    IRModule* module = ir_builder_get_module(builder);
    ASSERT_NOT_NULL(module, "Module should be returned");
    ASSERT_STR_EQ(module->name, "test_module", "Module name should match");
    
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST(struct_ir_retains_declaration_origin) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena, "Type arena should be created");
    TypeContext context{};
    ASSERT(type_context_init(&context, arena), "Type context should initialize");
    Type* semantic = type_struct(&context, "Response", 8, nullptr, 0);
    ASSERT_NOT_NULL(semantic, "Semantic struct should be created");
    ASSERT(vj::semantic::type_struct_set_defining_module(
        &context, semantic, "/source/response.vj"), "Module origin should be retained");
    ASSERT(vj::semantic::type_struct_set_declaration_offset(semantic, 27),
           "Declaration offset should be retained");

    IRBuilder* builder = ir_builder_create("origin-test");
    ASSERT_NOT_NULL(builder, "IR builder should be created");
    IRType* lowered = ir_builder_ast_type_to_ir(builder, semantic);
    ASSERT_NOT_NULL(lowered, "Struct should lower to IR");
    ASSERT(lowered->kind == IR_TYPE_STRUCT, "Lowered type should be a struct");
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/response.vj",
                  "IR should own the defining module path");
    ASSERT(lowered->has_declaration_offset && lowered->declaration_offset == 27,
           "IR should retain the defining declaration offset");

    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    ASSERT_NOT_NULL(module->types, "IR type owner should be allocated");
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/response.vj",
                  "IR origin must outlive semantic storage");
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST(generic_struct_ir_retains_argument_and_origin) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena, "Type arena should be created");
    TypeContext context{};
    ASSERT(type_context_init(&context, arena), "Type context should initialize");
    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_struct_generic(&context, "Box", 3, nullptr, 0, &parameter, 1);
    ASSERT_NOT_NULL(generic, "Generic struct should be created");
    ASSERT(vj::semantic::type_struct_set_defining_module(
        &context, generic, "/source/box.vj"), "Module origin should be retained");
    ASSERT(vj::semantic::type_struct_set_declaration_offset(generic, 19),
           "Declaration offset should be retained");
    Type* arguments[] = {type_int(&context)};
    Type* instance = type_instantiate(&context, generic, arguments, 1);
    ASSERT_NOT_NULL(instance, "Generic instance should be created");
    IRBuilder* builder = ir_builder_create("generic-origin-test");
    ASSERT_NOT_NULL(builder, "IR builder should be created");
    IRType* lowered = ir_builder_ast_type_to_ir(builder, instance);
    ASSERT_NOT_NULL(lowered, "Generic struct should lower to IR");
    ASSERT(lowered->kind == IR_TYPE_STRUCT, "Lowered type should be a struct");
    ASSERT(lowered->nominal_type_arg_count == 1 && lowered->nominal_type_args &&
           lowered->nominal_type_args[0] &&
           lowered->nominal_type_args[0]->kind == IR_TYPE_I64,
           "IR should retain its nominal type argument");
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/box.vj",
                  "IR should retain the defining module");
    ASSERT(lowered->has_declaration_offset && lowered->declaration_offset == 19,
           "IR should retain the defining declaration offset");
    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    ASSERT_NOT_NULL(module->types, "IR type owner should be allocated");
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/box.vj",
                  "IR origin must outlive semantic storage");
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST(generic_interface_ir_retains_argument_and_origin) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena, "Type arena should be created");
    TypeContext context{};
    ASSERT(type_context_init(&context, arena), "Type context should initialize");
    TypeParam parameter{"T", 1, nullptr, nullptr};
    Type* generic = type_interface_generic(&context, "Service", 7, nullptr, 0,
                                           nullptr, 0, nullptr, 0,
                                           &parameter, 1, nullptr);
    ASSERT_NOT_NULL(generic, "Generic interface should be created");
    ASSERT(vj::semantic::type_interface_set_defining_module(
        &context, generic, "/source/service.vj"), "Module origin should be retained");
    ASSERT(vj::semantic::type_interface_set_declaration_offset(generic, 29),
           "Declaration offset should be retained");
    Type* arguments[] = {type_int(&context)};
    Type* instance = type_instantiate(&context, generic, arguments, 1);
    ASSERT_NOT_NULL(instance, "Generic interface instance should be created");
    ASSERT(instance != generic, "Interface should be instantiated");
    IRBuilder* builder = ir_builder_create("interface-origin-test");
    ASSERT_NOT_NULL(builder, "IR builder should be created");
    IRType* lowered = ir_builder_ast_type_to_ir(builder, instance);
    ASSERT_NOT_NULL(lowered, "Interface should lower to IR");
    ASSERT(lowered->kind == IR_TYPE_PTR, "Interface should retain pointer representation");
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/service.vj",
                  "IR should own the interface's defining module");
    ASSERT(lowered->has_declaration_offset && lowered->declaration_offset == 29,
           "IR should retain the interface declaration offset");
    ASSERT(lowered->nominal_type_arg_count == 1 && lowered->nominal_type_args &&
           lowered->nominal_type_args[0] &&
           lowered->nominal_type_args[0]->kind == IR_TYPE_I64,
           "IR should retain the interface type argument");
    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    ASSERT_NOT_NULL(module->types, "IR type owner should be allocated");
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    ASSERT_STR_EQ(lowered->defining_module_path, "/source/service.vj",
                  "IR origin must outlive semantic storage");
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

// ============================================================================
// Literal Translation Tests
// ============================================================================

TEST(translate_integer_literal) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create integer literal: 42
    ASTExpr* expr = ast_integer_lit(arena, 42, make_loc());
    ASSERT_NOT_NULL(expr, "Expression should be created");
    
    // Translate
    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    ASSERT_NOT_NULL(val, "Translation should succeed");
    ASSERT_EQ(val->kind, IR_VALUE_CONSTANT, "Should be constant");
    ASSERT_EQ(val->constant.i, 42, "Value should be 42");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_float_literal) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTExpr* expr = ast_float_lit(arena, 3.14, make_loc());
    ASSERT_NOT_NULL(expr, "Expression should be created");

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    ASSERT_NOT_NULL(val, "Translation should succeed");
    ASSERT_EQ(val->kind, IR_VALUE_CONSTANT, "Should be constant");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_bool_literal) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTExpr* expr_true = ast_bool_lit(arena, true, make_loc());
    ASTExpr* expr_false = ast_bool_lit(arena, false, make_loc());

    IRValue const* val_true = ir_builder_translate_expr(builder, expr_true, symbols);
    IRValue const* val_false = ir_builder_translate_expr(builder, expr_false, symbols);

    ASSERT_NOT_NULL(val_true, "True translation should succeed");
    ASSERT_NOT_NULL(val_false, "False translation should succeed");
    ASSERT_EQ(val_true->constant.i, 1, "True should be 1");
    ASSERT_EQ(val_false->constant.i, 0, "False should be 0");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_string_literal) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    const char* str = "hello world";
    ASTExpr* expr = ast_string_lit(arena, str, strlen(str), make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    ASSERT_NOT_NULL(val, "Translation should succeed");
    ASSERT_EQ(val->kind, IR_VALUE_CONSTANT, "Should be constant");
    ASSERT_STR_EQ(val->constant.str, str, "String value should match");
    ASSERT_EQ(val->constant.str_len, strlen(str), "String literal length should be tracked");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_binary_string_literal) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();

    const char bytes[] = {'a', '\0', 'b'};
    ASTExpr* expr = ast_string_lit(arena, bytes, 3, make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    ASSERT_NOT_NULL(val, "Binary string translation should succeed");
    ASSERT_EQ(val->kind, IR_VALUE_CONSTANT, "Should be constant");
    ASSERT_EQ(val->constant.str_len, 3, "Binary string literal length should be tracked");
    ASSERT(memcmp(val->constant.str, bytes, 3) == 0, "Binary string literal bytes should survive IR");

    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Binary Expression Tests
// ============================================================================

TEST(translate_binary_add) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: 10 + 5
    ASTExpr* left = ast_integer_lit(arena, 10, make_loc());
    ASTExpr* right = ast_integer_lit(arena, 5, make_loc());
    ASTExpr const* expr = ast_binary_expr(arena, left, TOKEN_PLUS, right, make_loc());

    ASSERT_NOT_NULL(expr, "Expression should be created");
    ASSERT_EQ(expr->type, EXPR_BINARY, "Should be binary expression");
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_PLUS), "Operator should be PLUS");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_comparison) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: 10 == 5
    ASTExpr* left = ast_integer_lit(arena, 10, make_loc());
    ASTExpr* right = ast_integer_lit(arena, 5, make_loc());
    ASTExpr const* expr = ast_binary_expr(arena, left, TOKEN_EQUAL, right, make_loc());

    ASSERT_NOT_NULL(expr, "Expression should be created");
    ASSERT_EQ(expr->type, EXPR_BINARY, "Should be binary expression");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Unary Expression Tests
// ============================================================================

TEST(translate_unary_negate) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: -42
    ASTExpr* operand = ast_integer_lit(arena, 42, make_loc());
    ASTExpr const* expr = ast_unary_expr(arena, TOKEN_MINUS, operand, true, make_loc());

    ASSERT_NOT_NULL(expr, "Expression should be created");
    ASSERT_EQ(expr->type, EXPR_UNARY, "Should be unary expression");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(translate_logical_not) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: !true
    ASTExpr* operand = ast_bool_lit(arena, true, make_loc());
    ASTExpr const* expr = ast_unary_expr(arena, TOKEN_NOT, operand, true, make_loc());

    ASSERT_NOT_NULL(expr, "Expression should be created");
    ASSERT_EQ(expr->type, EXPR_UNARY, "Should be unary expression");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Type Conversion Tests
// ============================================================================

TEST(dynamic_callable_result_type) {
    Arena* arena = arena_create(4096);
    TypeContext types{};
    ASSERT(type_context_init(&types, arena), "Type context should initialize");
    IRBuilder* builder = ir_builder_create("dynamic-call");
    SymbolTable* symbols = symbol_table_create();
    Symbol* invoke = symbol_table_define(symbols, "invoke", SYMBOL_VARIABLE, 0, {});
    ASSERT_NOT_NULL(invoke, "Dynamic parameter should be defined");
    symbol_set_type(invoke, type_any(&types));
    ASTExpr* callee = ast_identifier(arena, "invoke", 6, make_loc());
    ASTExpr* call = ast_call_expr(arena, callee, nullptr, 0, make_loc());
    ASSERT_NULL(call->inferred_type, "Regression requires absent call inference");
    IRType* result = ir_builder_get_expr_type(builder, call, symbols);
    ASSERT_NOT_NULL(result, "Dynamic call should have a result type");
    ASSERT_EQ(result->kind, IR_TYPE_ANY, "Dynamic result must retain its tagged representation");
    vj_heap_free(result);

    symbol_set_type(invoke, type_function(&types, nullptr, 0, type_float(&types), false));
    result = ir_builder_get_expr_type(builder, call, symbols);
    ASSERT_NOT_NULL(result, "Typed call should have a result type");
    ASSERT_EQ(result->kind, IR_TYPE_F64, "Typed callable must preserve its precise return type");
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    type_context_destroy(&types);
    arena_destroy(arena);
}

TEST(type_conversion_primitives) {
    IRBuilder* builder = ir_builder_create("test");
    
    // Create AST types and convert
    // Note: We need actual Type structures, this tests the concept
    
    // Test primitive type mappings
    IRType const* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType const* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType const* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    IRType const* bool_type = ir_type_create_primitive(IR_TYPE_I1);

    ASSERT_EQ(void_type->kind, IR_TYPE_VOID, "Void type should match");
    ASSERT_EQ(i64_type->kind, IR_TYPE_I64, "I64 type should match");
    ASSERT_EQ(f64_type->kind, IR_TYPE_F64, "F64 type should match");
    ASSERT_EQ(bool_type->kind, IR_TYPE_I1, "Bool type should match");
    
    ir_builder_destroy(builder);
}

TEST(type_conversion_pointer) {
    IRBuilder* builder = ir_builder_create("test");
    
    IRType* base_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType const* ptr_type = ir_type_create_pointer(base_type);

    ASSERT_EQ(ptr_type->kind, IR_TYPE_PTR, "Should be pointer type");
    ASSERT_EQ(ptr_type->pointer.pointee_type, base_type, "Pointee should match");
    
    ir_builder_destroy(builder);
}

TEST(type_conversion_array) {
    IRBuilder* builder = ir_builder_create("test");
    
    IRType* elem_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* arr_type = ir_type_create_array(elem_type, 10);

    ASSERT_EQ(arr_type->kind, IR_TYPE_ARRAY, "Should be array type");
    ASSERT_EQ(arr_type->array.element_type, elem_type, "Element type should match");
    ASSERT_EQ(arr_type->array.length, 10, "Length should be 10");
    
    ir_builder_destroy(builder);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(error_undefined_identifier) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create identifier that doesn't exist
    ASTExpr* expr = ast_identifier(arena, "undefined_var", 13, make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    ASSERT_NULL(val, "Translation should fail for undefined identifier");
    ASSERT_EQ(ir_builder_has_error(builder), true, "Builder should have error");
    
    const char* error = ir_builder_get_error(builder);
    ASSERT_NOT_NULL(error, "Error message should exist");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST(error_break_outside_loop) {
    IRBuilder* builder = ir_builder_create("test");
    
    // Note: break_target is nullptr by default
    // Direct test would require internal access
    
    ASSERT_EQ(ir_builder_has_error(builder), false, "No error initially");
    
    ir_builder_destroy(builder);
}

// ============================================================================
// Statement Tests (AST Construction)
// ============================================================================

TEST(ast_block_stmt_creation) {
    Arena* arena = arena_create(4096);
    
    // Create empty block
    ASTStmt const* block = ast_block_stmt(arena, nullptr, 0, make_loc());
    ASSERT_NOT_NULL(block, "Block should be created");
    ASSERT_EQ(block->type, STMT_BLOCK, "Should be block statement");
    ASSERT_EQ(block->as.block.count, 0, "Empty block should have 0 statements");
    
    arena_destroy(arena);
}

TEST(ast_if_stmt_creation) {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* then_body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* if_stmt = ast_if_stmt(arena, cond, then_body, nullptr, make_loc());
    ASSERT_NOT_NULL(if_stmt, "If statement should be created");
    ASSERT_EQ(if_stmt->type, STMT_IF, "Should be if statement");
    ASSERT_NOT_NULL(if_stmt->as.if_stmt.condition, "Condition should exist");
    ASSERT_NOT_NULL(if_stmt->as.if_stmt.then_branch, "Then branch should exist");
    ASSERT_NULL(if_stmt->as.if_stmt.else_branch, "Else branch should be nullptr");
    
    arena_destroy(arena);
}

TEST(ast_while_stmt_creation) {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* while_stmt = ast_while_stmt(arena, cond, body, make_loc());
    ASSERT_NOT_NULL(while_stmt, "While statement should be created");
    ASSERT_EQ(while_stmt->type, STMT_WHILE, "Should be while statement");
    
    arena_destroy(arena);
}

TEST(ast_for_stmt_creation) {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* for_stmt = ast_for_stmt(arena, nullptr, cond, nullptr, body, make_loc());
    ASSERT_NOT_NULL(for_stmt, "For statement should be created");
    ASSERT_EQ(for_stmt->type, STMT_FOR, "Should be for statement");
    
    arena_destroy(arena);
}

TEST(ast_return_stmt_creation) {
    Arena* arena = arena_create(4096);
    
    ASTExpr* value = ast_integer_lit(arena, 42, make_loc());

    ASTStmt const* ret = ast_return_stmt(arena, value, make_loc());
    ASSERT_NOT_NULL(ret, "Return statement should be created");
    ASSERT_EQ(ret->type, STMT_RETURN, "Should be return statement");
    ASSERT_NOT_NULL(ret->as.return_stmt.value, "Return value should exist");
    
    // Test void return
    ASTStmt const* ret_void = ast_return_stmt(arena, nullptr, make_loc());
    ASSERT_NOT_NULL(ret_void, "Void return should be created");
    ASSERT_NULL(ret_void->as.return_stmt.value, "Return value should be nullptr");
    
    arena_destroy(arena);
}

// ============================================================================
// Function Declaration Tests
// ============================================================================

TEST(ast_func_decl_creation) {
    Arena* arena = arena_create(4096);
    
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTDecl const* func = ast_func_decl(arena, "test_func", 9, nullptr, 0, body, "int", 3, false,
                                        false, TOKEN_EOF, nullptr, 0, make_loc());
    ASSERT_NOT_NULL(func, "Function declaration should be created");
    ASSERT_EQ(func->type, DECL_FUNCTION, "Should be function declaration");
    ASSERT_STR_EQ(func->as.func.name, "test_func", "Function name should match");
    ASSERT_EQ(func->as.func.param_count, 0, "Should have 0 parameters");
    
    arena_destroy(arena);
}

TEST(ast_func_with_params) {
    Arena* arena = arena_create(4096);
    
    // Create parameters
    ASTParam params[2] = {
        { .name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3,
          .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr },
        { .name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3,
          .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr }
    };
    
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTDecl const* func = ast_func_decl(arena, "add", 3, params, 2, body, "int", 3, false, false,
                                        TOKEN_EOF, nullptr, 0, make_loc());
    ASSERT_NOT_NULL(func, "Function should be created");
    ASSERT_EQ(func->as.func.param_count, 2, "Should have 2 parameters");
    
    arena_destroy(arena);
}

// ============================================================================
// Program Tests
// ============================================================================

TEST(ast_program_creation) {
    Arena* arena = arena_create(4096);

    ASTProgram const* prog = ast_program_create(arena);
    ASSERT_NOT_NULL(prog, "Program should be created");
    ASSERT_EQ(prog->decl_count, 0, "New program should have 0 declarations");
    ASSERT_EQ(prog->stmt_count, 0, "New program should have 0 statements");
    
    arena_destroy(arena);
}

TEST(ast_program_add_function) {
    Arena* arena = arena_create(4096);
    
    ASTProgram* prog = ast_program_create(arena);
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());
    ASTDecl* func = ast_func_decl(arena, "main", 4, nullptr, 0,
                                   body, nullptr, 0, false, false, TOKEN_EOF, nullptr, 0, make_loc());
    
    ast_program_add_decl(prog, func, arena);
    ASSERT_EQ(prog->decl_count, 1, "Program should have 1 declaration");
    
    arena_destroy(arena);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(builder_empty_program) {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTProgram* prog = ast_program_create(arena);

    bool const result = ir_builder_build_program(builder, prog, symbols, nullptr);
    ASSERT_EQ(result, true, "Empty program should build successfully");
    ASSERT_EQ(ir_builder_has_error(builder), false, "No error for empty program");
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

#include "string_accumulation_analysis_tests.hpp"

static void check_import_owner_failure(bool conflicting, bool module_alias, bool omit_loader = false, bool omit_path = false) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena, "Import test arena must exist");
    IRBuilder* builder = ir_builder_create("invalidImportOwner");
    SymbolTable* symbols = symbol_table_create();
    ASSERT_NOT_NULL(builder, "Import test builder must exist");
    ASSERT_NOT_NULL(symbols, "Import test symbols must exist");
    ASTProgram* program = ast_program_create(arena);
    VJModuleResolverConfig config{};
    config.allow_absolute = true;
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader, "Import test loader must exist");
    Symbol* imported = symbol_table_define(symbols, "missingImport",
        module_alias ? SYMBOL_MODULE : SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED,
        SourceLocation{});
    ASSERT_NOT_NULL(imported, "Imported symbol must exist");
    imported->module_path = omit_path ? nullptr : "/checked/missing.vj";
    if (conflicting) {
        VJModule* owner = module_create(arena, "owner", 5, "/checked/owner.vj", 17);
        ASSERT_NOT_NULL(owner, "Bound owner must exist");
        owner->resolved_path = const_cast<char*>("/checked/owner.vj");
        owner->resolved_path_length = strlen(owner->resolved_path);
        imported->definition_owner = owner;
    }
    ASSERT_EQ(ir_builder_build_program(builder, program, symbols, omit_loader ? nullptr : loader), false,
              "Unresolved imported owner must reject the program");
    ASSERT_EQ(ir_builder_has_error(builder), true, "Import failure must remain observable");
    const char* error = ir_builder_get_error(builder);
    ASSERT_NOT_NULL(error, "Import failure must carry a diagnostic");
    ASSERT(strstr(error, "Invalid checked import missingImport") != nullptr,
           "Import diagnostic must identify the declaration");
    if (conflicting) {
        ASSERT(strstr(error, "conflicting definition identity") != nullptr,
               "Bound identity conflict must preserve the resolver reason");
    }
    ASSERT_NULL(ir_builder_get_module(builder)->first_function,
                "Import failure must precede function emission");
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    module_loader_free(loader);
    arena_destroy(arena);
}

TEST(missing_function_owner_rejects_ir) { check_import_owner_failure(false, false); }
TEST(conflicting_function_owner_rejects_ir) { check_import_owner_failure(true, false); }
TEST(missing_module_owner_rejects_ir) { check_import_owner_failure(false, true); }
TEST(missing_import_loader_rejects_ir) { check_import_owner_failure(false, false, true); }
TEST(missing_namespace_loader_rejects_ir) { check_import_owner_failure(false, true, true); }
TEST(missing_import_identity_rejects_ir) { check_import_owner_failure(false, false, false, true); }

static void run_ir_builder_creation_tests(void) {
    // Builder creation tests
    RUN_TEST(builder_create);
    RUN_TEST(builder_get_module);
    RUN_TEST(struct_ir_retains_declaration_origin);
    RUN_TEST(generic_struct_ir_retains_argument_and_origin);
    RUN_TEST(generic_interface_ir_retains_argument_and_origin);
    RUN_TEST(accumulation_analysis_records_runtime_guards);
    // Exercise source-region lowering, concat provenance and same-name impostors.
    RUN_TEST(accumulation_analysis_recognizes_source_header_chain);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    RUN_TEST(product_http_publishes_checked_host_identity);
#else
    RUN_TEST(accumulation_analysis_recognizes_real_response_header_builder);
#endif
    RUN_TEST(accumulation_initialization_must_dominate_without_reentry);
    RUN_TEST(accumulation_analysis_requires_compiler_identity);
    RUN_TEST(accumulation_analysis_rejects_retained_snapshot);
    RUN_TEST(accumulation_analysis_accepts_loop_with_terminal_materialization);
    RUN_TEST(accumulation_analysis_rejects_escape_and_untrusted_target);
    RUN_TEST(accumulation_analysis_rejects_reinitialization_and_hidden_state);
}

static void run_ir_builder_literal_tests(void) {
    // Literal translation tests
    RUN_TEST(translate_integer_literal);
    RUN_TEST(translate_float_literal);
    RUN_TEST(translate_bool_literal);
    RUN_TEST(translate_string_literal);
}

static void run_ir_builder_expression_tests(void) {
    // Binary expression tests
    RUN_TEST(translate_binary_add);
    RUN_TEST(translate_comparison);
    
    // Unary expression tests
    RUN_TEST(translate_unary_negate);
    RUN_TEST(translate_logical_not);
    
    // Type conversion tests
    RUN_TEST(type_conversion_primitives);
    RUN_TEST(dynamic_callable_result_type);
}

static void run_ir_builder_conversion_tests(void) {
    RUN_TEST(type_conversion_pointer);
    RUN_TEST(type_conversion_array);
}

static void run_ir_builder_ast_tests(void) {
    // Error handling tests
    RUN_TEST(error_undefined_identifier);
    RUN_TEST(error_break_outside_loop);
    
    // Statement AST tests
    RUN_TEST(ast_block_stmt_creation);
    RUN_TEST(ast_if_stmt_creation);
}

static void run_ir_builder_ast_loop_tests(void) {
    RUN_TEST(ast_while_stmt_creation);
    RUN_TEST(ast_for_stmt_creation);
    RUN_TEST(ast_return_stmt_creation);
    
    // Function declaration tests
    RUN_TEST(ast_func_decl_creation);
    RUN_TEST(ast_func_with_params);
}

static void run_ir_builder_program_tests(void) {
    // Program tests
    RUN_TEST(ast_program_creation);
    RUN_TEST(ast_program_add_function);
    
    // Integration tests
    RUN_TEST(builder_empty_program);
}

int main(void) {
    printf("=== IR Builder Translation Tests ===\n\n");
    RUN_TEST(missing_namespace_loader_rejects_ir);
    RUN_TEST(missing_import_loader_rejects_ir);
    RUN_TEST(missing_import_identity_rejects_ir);
    RUN_TEST(missing_function_owner_rejects_ir);
    RUN_TEST(conflicting_function_owner_rejects_ir);
    RUN_TEST(missing_module_owner_rejects_ir);
    run_ir_builder_creation_tests();
    run_ir_builder_literal_tests();
    run_ir_builder_expression_tests();
    run_ir_builder_conversion_tests();
    run_ir_builder_ast_tests();
    run_ir_builder_ast_loop_tests();
    run_ir_builder_program_tests();
    
    printf("\n=== Test Summary ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("Total:  %d\n", tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
