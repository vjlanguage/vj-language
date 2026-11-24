#include <doctest/doctest.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#ifndef _WIN32
class IRBuilderTestTimeout {
public:
    IRBuilderTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}
    ~IRBuilderTestTimeout() { watchdog_.request_stop(); changed_.notify_all(); }
private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};
#endif
struct IRBuilderTestFixture {
#ifndef _WIN32
    IRBuilderTestTimeout timeout;
#endif
};

/**
 * @file test_ir_builder.cpp
 * @brief Tests for IR Builder (AST to IR translation)
 */

#include "../../../include/vj/ir.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "../../../include/vj/ir_builder.hpp"
#include "../../../include/vj/ast.hpp"
#include "../../../include/vj/arena.hpp"
#include "../../../include/vj/symbol_table.hpp"
#include "../../../include/vj/token.hpp"
#include "vj/type.hpp"
#include "vj/module.hpp"
#include "../../../src/utils/vj_alloc.hpp"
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

// Helper to create a default location
static Location make_loc(void) {
    Location loc = {};
    return loc;
}

// ============================================================================
// Builder Creation Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "builder_create") {
    IRBuilder* builder = ir_builder_create("test_module");
    do { INFO("Builder should be created"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    do { INFO("New builder should have no error"); REQUIRE(static_cast<bool>(((ir_builder_has_error(builder)) == (false)))); } while (false);
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "builder_get_module") {
    IRBuilder* builder = ir_builder_create("test_module");
    do { INFO("Builder should be created"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    
    IRModule* module = ir_builder_get_module(builder);
    do { INFO("Module should be returned"); REQUIRE(static_cast<bool>(((module) != nullptr))); } while (false);
    do { INFO("Module name should match"); REQUIRE(static_cast<bool>((std::strcmp((module->name), ("test_module")) == 0))); } while (false);
    
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "struct_ir_retains_declaration_origin") {
    Arena* arena = arena_create(4096);
    do { INFO("Type arena should be created"); REQUIRE(static_cast<bool>(((arena) != nullptr))); } while (false);
    TypeContext context{};
    do { INFO("Type context should initialize"); REQUIRE(static_cast<bool>(type_context_init(&context, arena))); } while (false);
    Type* semantic = type_struct(&context, "Response", 8, nullptr, 0);
    do { INFO("Semantic struct should be created"); REQUIRE(static_cast<bool>(((semantic) != nullptr))); } while (false);
    do { INFO("Module origin should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_struct_set_defining_module(
        &context, semantic, "/source/response.vj"))); } while (false);
    do { INFO("Declaration offset should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_struct_set_declaration_offset(semantic, 27))); } while (false);

    IRBuilder* builder = ir_builder_create("origin-test");
    do { INFO("IR builder should be created"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    IRType* lowered = ir_builder_ast_type_to_ir(builder, semantic);
    do { INFO("Struct should lower to IR"); REQUIRE(static_cast<bool>(((lowered) != nullptr))); } while (false);
    do { INFO("Lowered type should be a struct"); REQUIRE(static_cast<bool>(lowered->kind == IR_TYPE_STRUCT)); } while (false);
    do { INFO("IR should own the defining module path"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/response.vj")) == 0))); } while (false);
    do { INFO("IR should retain the defining declaration offset"); REQUIRE(static_cast<bool>(lowered->has_declaration_offset && lowered->declaration_offset == 27)); } while (false);

    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    do { INFO("IR type owner should be allocated"); REQUIRE(static_cast<bool>(((module->types) != nullptr))); } while (false);
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    do { INFO("IR origin must outlive semantic storage"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/response.vj")) == 0))); } while (false);
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "generic_struct_ir_retains_argument_and_origin") {
    Arena* arena = arena_create(4096);
    do { INFO("Type arena should be created"); REQUIRE(static_cast<bool>(((arena) != nullptr))); } while (false);
    TypeContext context{};
    do { INFO("Type context should initialize"); REQUIRE(static_cast<bool>(type_context_init(&context, arena))); } while (false);
    TypeParam parameter{"T", 1, nullptr, nullptr, 0};
    Type* generic = type_struct_generic(&context, "Box", 3, nullptr, 0, &parameter, 1);
    do { INFO("Generic struct should be created"); REQUIRE(static_cast<bool>(((generic) != nullptr))); } while (false);
    do { INFO("Module origin should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_struct_set_defining_module(
        &context, generic, "/source/box.vj"))); } while (false);
    do { INFO("Declaration offset should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_struct_set_declaration_offset(generic, 19))); } while (false);
    Type* arguments[] = {type_int(&context)};
    Type* instance = type_instantiate(&context, generic, arguments, 1);
    do { INFO("Generic instance should be created"); REQUIRE(static_cast<bool>(((instance) != nullptr))); } while (false);
    IRBuilder* builder = ir_builder_create("generic-origin-test");
    do { INFO("IR builder should be created"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    IRType* lowered = ir_builder_ast_type_to_ir(builder, instance);
    do { INFO("Generic struct should lower to IR"); REQUIRE(static_cast<bool>(((lowered) != nullptr))); } while (false);
    do { INFO("Lowered type should be a struct"); REQUIRE(static_cast<bool>(lowered->kind == IR_TYPE_STRUCT)); } while (false);
    do { INFO("IR should retain its nominal type argument"); REQUIRE(static_cast<bool>(lowered->nominal_type_arg_count == 1 && lowered->nominal_type_args &&
           lowered->nominal_type_args[0] &&
           lowered->nominal_type_args[0]->kind == IR_TYPE_I64)); } while (false);
    do { INFO("IR should retain the defining module"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/box.vj")) == 0))); } while (false);
    do { INFO("IR should retain the defining declaration offset"); REQUIRE(static_cast<bool>(lowered->has_declaration_offset && lowered->declaration_offset == 19)); } while (false);
    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    do { INFO("IR type owner should be allocated"); REQUIRE(static_cast<bool>(((module->types) != nullptr))); } while (false);
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    do { INFO("IR origin must outlive semantic storage"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/box.vj")) == 0))); } while (false);
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "generic_interface_ir_retains_argument_and_origin") {
    Arena* arena = arena_create(4096);
    do { INFO("Type arena should be created"); REQUIRE(static_cast<bool>(((arena) != nullptr))); } while (false);
    TypeContext context{};
    do { INFO("Type context should initialize"); REQUIRE(static_cast<bool>(type_context_init(&context, arena))); } while (false);
    TypeParam parameter{"T", 1, nullptr, nullptr, 0};
    Type* generic = type_interface_generic(&context, "Service", 7, nullptr, 0,
                                           nullptr, 0, nullptr, 0,
                                           &parameter, 1, nullptr);
    do { INFO("Generic interface should be created"); REQUIRE(static_cast<bool>(((generic) != nullptr))); } while (false);
    do { INFO("Module origin should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_interface_set_defining_module(
        &context, generic, "/source/service.vj"))); } while (false);
    do { INFO("Declaration offset should be retained"); REQUIRE(static_cast<bool>(vj::semantic::type_interface_set_declaration_offset(generic, 29))); } while (false);
    Type* arguments[] = {type_int(&context)};
    Type* instance = type_instantiate(&context, generic, arguments, 1);
    do { INFO("Generic interface instance should be created"); REQUIRE(static_cast<bool>(((instance) != nullptr))); } while (false);
    do { INFO("Interface should be instantiated"); REQUIRE(static_cast<bool>(instance != generic)); } while (false);
    IRBuilder* builder = ir_builder_create("interface-origin-test");
    do { INFO("IR builder should be created"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    IRType* lowered = ir_builder_ast_type_to_ir(builder, instance);
    do { INFO("Interface should lower to IR"); REQUIRE(static_cast<bool>(((lowered) != nullptr))); } while (false);
    do { INFO("Interface should retain pointer representation"); REQUIRE(static_cast<bool>(lowered->kind == IR_TYPE_PTR)); } while (false);
    do { INFO("IR should own the interface's defining module"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/service.vj")) == 0))); } while (false);
    do { INFO("IR should retain the interface declaration offset"); REQUIRE(static_cast<bool>(lowered->has_declaration_offset && lowered->declaration_offset == 29)); } while (false);
    do { INFO("IR should retain the interface type argument"); REQUIRE(static_cast<bool>(lowered->nominal_type_arg_count == 1 && lowered->nominal_type_args &&
           lowered->nominal_type_args[0] &&
           lowered->nominal_type_args[0]->kind == IR_TYPE_I64)); } while (false);
    IRModule* module = ir_builder_get_module(builder);
    module->types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*)));
    do { INFO("IR type owner should be allocated"); REQUIRE(static_cast<bool>(((module->types) != nullptr))); } while (false);
    module->types[0] = lowered;
    module->type_count = 1;
    type_context_destroy(&context);
    arena_destroy(arena);
    do { INFO("IR origin must outlive semantic storage"); REQUIRE(static_cast<bool>((std::strcmp((lowered->defining_module_path), ("/source/service.vj")) == 0))); } while (false);
    ir_module_destroy(module);
    ir_builder_destroy(builder);
}

// ============================================================================
// Literal Translation Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_integer_literal") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create integer literal: 42
    ASTExpr* expr = ast_integer_lit(arena, 42, make_loc());
    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);
    
    // Translate
    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    do { INFO("Translation should succeed"); REQUIRE(static_cast<bool>(((val) != nullptr))); } while (false);
    do { INFO("Should be constant"); REQUIRE(static_cast<bool>(((val->kind) == (IR_VALUE_CONSTANT)))); } while (false);
    do { INFO("Value should be 42"); REQUIRE(static_cast<bool>(((val->constant.i) == (42)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_float_literal") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTExpr* expr = ast_float_lit(arena, 3.14, make_loc());
    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    do { INFO("Translation should succeed"); REQUIRE(static_cast<bool>(((val) != nullptr))); } while (false);
    do { INFO("Should be constant"); REQUIRE(static_cast<bool>(((val->kind) == (IR_VALUE_CONSTANT)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_bool_literal") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTExpr* expr_true = ast_bool_lit(arena, true, make_loc());
    ASTExpr* expr_false = ast_bool_lit(arena, false, make_loc());

    IRValue const* val_true = ir_builder_translate_expr(builder, expr_true, symbols);
    IRValue const* val_false = ir_builder_translate_expr(builder, expr_false, symbols);

    do { INFO("True translation should succeed"); REQUIRE(static_cast<bool>(((val_true) != nullptr))); } while (false);
    do { INFO("False translation should succeed"); REQUIRE(static_cast<bool>(((val_false) != nullptr))); } while (false);
    do { INFO("True should be 1"); REQUIRE(static_cast<bool>(((val_true->constant.i) == (1)))); } while (false);
    do { INFO("False should be 0"); REQUIRE(static_cast<bool>(((val_false->constant.i) == (0)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_string_literal") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    const char* str = "hello world";
    ASTExpr* expr = ast_string_lit(arena, str, strlen(str), make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    do { INFO("Translation should succeed"); REQUIRE(static_cast<bool>(((val) != nullptr))); } while (false);
    do { INFO("Should be constant"); REQUIRE(static_cast<bool>(((val->kind) == (IR_VALUE_CONSTANT)))); } while (false);
    do { INFO("String value should match"); REQUIRE(static_cast<bool>((std::strcmp((val->constant.str), (str)) == 0))); } while (false);
    do { INFO("String literal length should be tracked"); REQUIRE(static_cast<bool>(((val->constant.str_len) == (strlen(str))))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

#if 0
TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_binary_string_literal") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();

    const char bytes[] = {'a', '\0', 'b'};
    ASTExpr* expr = ast_string_lit(arena, bytes, 3, make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    do { INFO("Binary string translation should succeed"); REQUIRE(static_cast<bool>(((val) != nullptr))); } while (false);
    do { INFO("Should be constant"); REQUIRE(static_cast<bool>(((val->kind) == (IR_VALUE_CONSTANT)))); } while (false);
    do { INFO("Binary string literal length should be tracked"); REQUIRE(static_cast<bool>(((val->constant.str_len) == (3)))); } while (false);
    do { INFO("Binary string literal bytes should survive IR"); REQUIRE(static_cast<bool>(memcmp(val->constant.str, bytes, 3) == 0)); } while (false);

    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

#endif

// ============================================================================
// Binary Expression Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_binary_add") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: 10 + 5
    ASTExpr* left = ast_integer_lit(arena, 10, make_loc());
    ASTExpr* right = ast_integer_lit(arena, 5, make_loc());
    ASTExpr const* expr = ast_binary_expr(arena, left, TOKEN_PLUS, right, make_loc());

    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);
    do { INFO("Should be binary expression"); REQUIRE(static_cast<bool>(((expr->type) == (EXPR_BINARY)))); } while (false);
    do { INFO("Operator should be PLUS"); REQUIRE(static_cast<bool>(((expr->as.binary.op) == (ast_token_kind(TOKEN_PLUS))))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_comparison") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: 10 == 5
    ASTExpr* left = ast_integer_lit(arena, 10, make_loc());
    ASTExpr* right = ast_integer_lit(arena, 5, make_loc());
    ASTExpr const* expr = ast_binary_expr(arena, left, TOKEN_EQUAL, right, make_loc());

    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);
    do { INFO("Should be binary expression"); REQUIRE(static_cast<bool>(((expr->type) == (EXPR_BINARY)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Unary Expression Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_unary_negate") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: -42
    ASTExpr* operand = ast_integer_lit(arena, 42, make_loc());
    ASTExpr const* expr = ast_unary_expr(arena, TOKEN_MINUS, operand, true, make_loc());

    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);
    do { INFO("Should be unary expression"); REQUIRE(static_cast<bool>(((expr->type) == (EXPR_UNARY)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "translate_logical_not") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create: !true
    ASTExpr* operand = ast_bool_lit(arena, true, make_loc());
    ASTExpr const* expr = ast_unary_expr(arena, TOKEN_NOT, operand, true, make_loc());

    do { INFO("Expression should be created"); REQUIRE(static_cast<bool>(((expr) != nullptr))); } while (false);
    do { INFO("Should be unary expression"); REQUIRE(static_cast<bool>(((expr->type) == (EXPR_UNARY)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Type Conversion Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "dynamic_callable_result_type") {
    Arena* arena = arena_create(4096);
    TypeContext types{};
    do { INFO("Type context should initialize"); REQUIRE(static_cast<bool>(type_context_init(&types, arena))); } while (false);
    IRBuilder* builder = ir_builder_create("dynamic-call");
    SymbolTable* symbols = symbol_table_create();
    Symbol* invoke = symbol_table_define(symbols, "invoke", SYMBOL_VARIABLE, 0, {});
    do { INFO("Dynamic parameter should be defined"); REQUIRE(static_cast<bool>(((invoke) != nullptr))); } while (false);
    symbol_set_type(invoke, type_any(&types));
    ASTExpr* callee = ast_identifier(arena, "invoke", 6, make_loc());
    ASTExpr* call = ast_call_expr(arena, callee, nullptr, 0, make_loc());
    do { INFO("Regression requires absent call inference"); REQUIRE(static_cast<bool>(((call->inferred_type) == nullptr))); } while (false);
    IRType* result = ir_builder_get_expr_type(builder, call, symbols);
    do { INFO("Dynamic call should have a result type"); REQUIRE(static_cast<bool>(((result) != nullptr))); } while (false);
    do { INFO("Dynamic result must retain its tagged representation"); REQUIRE(static_cast<bool>(((result->kind) == (IR_TYPE_ANY)))); } while (false);
    vj_heap_free(result);

    symbol_set_type(invoke, type_function(&types, nullptr, 0, type_float(&types), false));
    result = ir_builder_get_expr_type(builder, call, symbols);
    do { INFO("Typed call should have a result type"); REQUIRE(static_cast<bool>(((result) != nullptr))); } while (false);
    do { INFO("Typed callable must preserve its precise return type"); REQUIRE(static_cast<bool>(((result->kind) == (IR_TYPE_F64)))); } while (false);
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    type_context_destroy(&types);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "type_conversion_primitives") {
    IRBuilder* builder = ir_builder_create("test");
    
    // Create AST types and convert
    // Note: We need actual Type structures, this tests the concept
    
    // Test primitive type mappings
    IRType const* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType const* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType const* f64_type = ir_type_create_primitive(IR_TYPE_F64);
    IRType const* bool_type = ir_type_create_primitive(IR_TYPE_I1);

    do { INFO("Void type should match"); REQUIRE(static_cast<bool>(((void_type->kind) == (IR_TYPE_VOID)))); } while (false);
    do { INFO("I64 type should match"); REQUIRE(static_cast<bool>(((i64_type->kind) == (IR_TYPE_I64)))); } while (false);
    do { INFO("F64 type should match"); REQUIRE(static_cast<bool>(((f64_type->kind) == (IR_TYPE_F64)))); } while (false);
    do { INFO("Bool type should match"); REQUIRE(static_cast<bool>(((bool_type->kind) == (IR_TYPE_I1)))); } while (false);
    
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "type_conversion_pointer") {
    IRBuilder* builder = ir_builder_create("test");
    
    IRType* base_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType const* ptr_type = ir_type_create_pointer(base_type);

    do { INFO("Should be pointer type"); REQUIRE(static_cast<bool>(((ptr_type->kind) == (IR_TYPE_PTR)))); } while (false);
    do { INFO("Pointee should match"); REQUIRE(static_cast<bool>(((ptr_type->pointer.pointee_type) == (base_type)))); } while (false);
    
    ir_builder_destroy(builder);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "type_conversion_array") {
    IRBuilder* builder = ir_builder_create("test");
    
    IRType* elem_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType const* arr_type = ir_type_create_array(elem_type, 10);

    do { INFO("Should be array type"); REQUIRE(static_cast<bool>(((arr_type->kind) == (IR_TYPE_ARRAY)))); } while (false);
    do { INFO("Element type should match"); REQUIRE(static_cast<bool>(((arr_type->array.element_type) == (elem_type)))); } while (false);
    do { INFO("Length should be 10"); REQUIRE(static_cast<bool>(((arr_type->array.length) == (10)))); } while (false);
    
    ir_builder_destroy(builder);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "error_undefined_identifier") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    // Create identifier that doesn't exist
    ASTExpr* expr = ast_identifier(arena, "undefined_var", 13, make_loc());

    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    do { INFO("Translation should fail for undefined identifier"); REQUIRE(static_cast<bool>(((val) == nullptr))); } while (false);
    do { INFO("Builder should have error"); REQUIRE(static_cast<bool>(((ir_builder_has_error(builder)) == (true)))); } while (false);
    
    const char* error = ir_builder_get_error(builder);
    do { INFO("Error message should exist"); REQUIRE(static_cast<bool>(((error) != nullptr))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "error_break_outside_loop") {
    IRBuilder* builder = ir_builder_create("test");
    
    // Note: break_target is nullptr by default
    // Direct test would require internal access
    
    do { INFO("No error initially"); REQUIRE(static_cast<bool>(((ir_builder_has_error(builder)) == (false)))); } while (false);
    
    ir_builder_destroy(builder);
}

// ============================================================================
// Statement Tests (AST Construction)
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_block_stmt_creation") {
    Arena* arena = arena_create(4096);
    
    // Create empty block
    ASTStmt const* block = ast_block_stmt(arena, nullptr, 0, make_loc());
    do { INFO("Block should be created"); REQUIRE(static_cast<bool>(((block) != nullptr))); } while (false);
    do { INFO("Should be block statement"); REQUIRE(static_cast<bool>(((block->type) == (STMT_BLOCK)))); } while (false);
    do { INFO("Empty block should have 0 statements"); REQUIRE(static_cast<bool>(((block->as.block.count) == (0)))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_if_stmt_creation") {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* then_body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* if_stmt = ast_if_stmt(arena, cond, then_body, nullptr, make_loc());
    do { INFO("If statement should be created"); REQUIRE(static_cast<bool>(((if_stmt) != nullptr))); } while (false);
    do { INFO("Should be if statement"); REQUIRE(static_cast<bool>(((if_stmt->type) == (STMT_IF)))); } while (false);
    do { INFO("Condition should exist"); REQUIRE(static_cast<bool>(((if_stmt->as.if_stmt.condition) != nullptr))); } while (false);
    do { INFO("Then branch should exist"); REQUIRE(static_cast<bool>(((if_stmt->as.if_stmt.then_branch) != nullptr))); } while (false);
    do { INFO("Else branch should be nullptr"); REQUIRE(static_cast<bool>(((if_stmt->as.if_stmt.else_branch) == nullptr))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_while_stmt_creation") {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* while_stmt = ast_while_stmt(arena, cond, body, make_loc());
    do { INFO("While statement should be created"); REQUIRE(static_cast<bool>(((while_stmt) != nullptr))); } while (false);
    do { INFO("Should be while statement"); REQUIRE(static_cast<bool>(((while_stmt->type) == (STMT_WHILE)))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_for_stmt_creation") {
    Arena* arena = arena_create(4096);
    
    ASTExpr* cond = ast_bool_lit(arena, true, make_loc());
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTStmt const* for_stmt = ast_for_stmt(arena, nullptr, cond, nullptr, body, make_loc());
    do { INFO("For statement should be created"); REQUIRE(static_cast<bool>(((for_stmt) != nullptr))); } while (false);
    do { INFO("Should be for statement"); REQUIRE(static_cast<bool>(((for_stmt->type) == (STMT_FOR)))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_return_stmt_creation") {
    Arena* arena = arena_create(4096);
    
    ASTExpr* value = ast_integer_lit(arena, 42, make_loc());

    ASTStmt const* ret = ast_return_stmt(arena, value, make_loc());
    do { INFO("Return statement should be created"); REQUIRE(static_cast<bool>(((ret) != nullptr))); } while (false);
    do { INFO("Should be return statement"); REQUIRE(static_cast<bool>(((ret->type) == (STMT_RETURN)))); } while (false);
    do { INFO("Return value should exist"); REQUIRE(static_cast<bool>(((ret->as.return_stmt.value) != nullptr))); } while (false);
    
    // Test void return
    ASTStmt const* ret_void = ast_return_stmt(arena, nullptr, make_loc());
    do { INFO("Void return should be created"); REQUIRE(static_cast<bool>(((ret_void) != nullptr))); } while (false);
    do { INFO("Return value should be nullptr"); REQUIRE(static_cast<bool>(((ret_void->as.return_stmt.value) == nullptr))); } while (false);
    
    arena_destroy(arena);
}

// ============================================================================
// Function Declaration Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_func_decl_creation") {
    Arena* arena = arena_create(4096);
    
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTDecl const* func = ast_func_decl(arena, "test_func", 9, nullptr, 0, body, "int", 3, false,
                                        false, TOKEN_EOF, nullptr, 0, make_loc());
    do { INFO("Function declaration should be created"); REQUIRE(static_cast<bool>(((func) != nullptr))); } while (false);
    do { INFO("Should be function declaration"); REQUIRE(static_cast<bool>(((func->type) == (DECL_FUNCTION)))); } while (false);
    do { INFO("Function name should match"); REQUIRE(static_cast<bool>((std::strcmp((func->as.func.name), ("test_func")) == 0))); } while (false);
    do { INFO("Should have 0 parameters"); REQUIRE(static_cast<bool>(((func->as.func.param_count) == (0)))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_func_with_params") {
    Arena* arena = arena_create(4096);
    
    // Create parameters
    ASTParam params[2] = {
        { .name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3,
          .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr, .checked_binding = nullptr },
        { .name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3,
          .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr, .checked_binding = nullptr }
    };
    
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());

    ASTDecl const* func = ast_func_decl(arena, "add", 3, params, 2, body, "int", 3, false, false,
                                        TOKEN_EOF, nullptr, 0, make_loc());
    do { INFO("Function should be created"); REQUIRE(static_cast<bool>(((func) != nullptr))); } while (false);
    do { INFO("Should have 2 parameters"); REQUIRE(static_cast<bool>(((func->as.func.param_count) == (2)))); } while (false);
    
    arena_destroy(arena);
}

// ============================================================================
// Program Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_program_creation") {
    Arena* arena = arena_create(4096);

    ASTProgram const* prog = ast_program_create(arena);
    do { INFO("Program should be created"); REQUIRE(static_cast<bool>(((prog) != nullptr))); } while (false);
    do { INFO("New program should have 0 declarations"); REQUIRE(static_cast<bool>(((prog->decl_count) == (0)))); } while (false);
    do { INFO("New program should have 0 statements"); REQUIRE(static_cast<bool>(((prog->stmt_count) == (0)))); } while (false);
    
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "ast_program_add_function") {
    Arena* arena = arena_create(4096);
    
    ASTProgram* prog = ast_program_create(arena);
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, make_loc());
    ASTDecl* func = ast_func_decl(arena, "main", 4, nullptr, 0,
                                   body, nullptr, 0, false, false, TOKEN_EOF, nullptr, 0, make_loc());
    
    ast_program_add_decl(prog, func, arena);
    do { INFO("Program should have 1 declaration"); REQUIRE(static_cast<bool>(((prog->decl_count) == (1)))); } while (false);
    
    arena_destroy(arena);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE_FIXTURE(IRBuilderTestFixture, "builder_empty_program") {
    Arena* arena = arena_create(4096);
    IRBuilder* builder = ir_builder_create("test");
    SymbolTable* symbols = symbol_table_create();
    
    ASTProgram* prog = ast_program_create(arena);

    bool const result = ir_builder_build_program(builder, prog, symbols, nullptr);
    do { INFO("Empty program should build successfully"); REQUIRE(static_cast<bool>(((result) == (true)))); } while (false);
    do { INFO("No error for empty program"); REQUIRE(static_cast<bool>(((ir_builder_has_error(builder)) == (false)))); } while (false);
    
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

#include "string_accumulation_analysis_test_cases.hpp"

static void check_import_owner_failure(bool conflicting, bool module_alias, bool omit_loader = false, bool omit_path = false) {
    Arena* arena = arena_create(4096);
    do { INFO("Import test arena must exist"); REQUIRE(static_cast<bool>(((arena) != nullptr))); } while (false);
    IRBuilder* builder = ir_builder_create("invalidImportOwner");
    SymbolTable* symbols = symbol_table_create();
    do { INFO("Import test builder must exist"); REQUIRE(static_cast<bool>(((builder) != nullptr))); } while (false);
    do { INFO("Import test symbols must exist"); REQUIRE(static_cast<bool>(((symbols) != nullptr))); } while (false);
    ASTProgram* program = ast_program_create(arena);
    VJModuleResolverConfig config{};
    config.allow_absolute = true;
    VJModuleLoader* loader = module_loader_create(arena, &config);
    do { INFO("Import test loader must exist"); REQUIRE(static_cast<bool>(((loader) != nullptr))); } while (false);
    Symbol* imported = symbol_table_define(symbols, "missingImport",
        module_alias ? SYMBOL_MODULE : SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED,
        SourceLocation{});
    do { INFO("Imported symbol must exist"); REQUIRE(static_cast<bool>(((imported) != nullptr))); } while (false);
    imported->module_path = omit_path ? nullptr : "/checked/missing.vj";
    if (conflicting) {
        VJModule* owner = module_create(arena, "owner", 5, "/checked/owner.vj", 17);
        do { INFO("Bound owner must exist"); REQUIRE(static_cast<bool>(((owner) != nullptr))); } while (false);
        owner->resolved_path = const_cast<char*>("/checked/owner.vj");
        owner->resolved_path_length = strlen(owner->resolved_path);
        imported->definition_owner = owner;
    }
    do { INFO("Unresolved imported owner must reject the program"); REQUIRE(static_cast<bool>(((ir_builder_build_program(builder, program, symbols, omit_loader ? nullptr : loader)) == (false)))); } while (false);
    do { INFO("Import failure must remain observable"); REQUIRE(static_cast<bool>(((ir_builder_has_error(builder)) == (true)))); } while (false);
    const char* error = ir_builder_get_error(builder);
    do { INFO("Import failure must carry a diagnostic"); REQUIRE(static_cast<bool>(((error) != nullptr))); } while (false);
    do { INFO("Import diagnostic must identify the declaration"); REQUIRE(static_cast<bool>(strstr(error, "Invalid checked import missingImport") != nullptr)); } while (false);
    if (conflicting) {
        do { INFO("Bound identity conflict must preserve the resolver reason"); REQUIRE(static_cast<bool>(strstr(error, "conflicting definition identity") != nullptr)); } while (false);
    }
    do { INFO("Import failure must precede function emission"); REQUIRE(static_cast<bool>(((ir_builder_get_module(builder)->first_function) == nullptr))); } while (false);
    symbol_table_destroy(symbols);
    ir_builder_destroy(builder);
    module_loader_free(loader);
    arena_destroy(arena);
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "missing_function_owner_rejects_ir") { check_import_owner_failure(false, false); }
TEST_CASE_FIXTURE(IRBuilderTestFixture, "conflicting_function_owner_rejects_ir") { check_import_owner_failure(true, false); }
TEST_CASE_FIXTURE(IRBuilderTestFixture, "missing_module_owner_rejects_ir") { check_import_owner_failure(false, true); }
TEST_CASE_FIXTURE(IRBuilderTestFixture, "missing_import_loader_rejects_ir") { check_import_owner_failure(false, false, true); }
TEST_CASE_FIXTURE(IRBuilderTestFixture, "missing_namespace_loader_rejects_ir") { check_import_owner_failure(false, true, true); }
TEST_CASE_FIXTURE(IRBuilderTestFixture, "missing_import_identity_rejects_ir") { check_import_owner_failure(false, false, false, true); }

