#include "../parser/llstar_test_helpers.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/workflow_artifact.hpp"
#include "vj/workflow_compiler.hpp"

#include <cassert>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

ASTProgram* parse(Arena* arena, const char* source) {
    Lexer lexer{};
    lexer_init(&lexer, source);
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

void expect_parse_error(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    (void)llstar_parse_program(parser);
    assert(llstar_has_errors(parser));
    llstar_parser_destroy(parser);
}

bool analyze(Arena* arena, ASTProgram* program) {
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    const bool result = semantic_analyze(analyzer, program) && !analyzer->has_errors;
    semantic_analyzer_destroy(analyzer);
    return result;
}

void expect_activity(const VjWorkflowIr* workflow, size_t index, const char* binding) {
    const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, 1, index);
    VjWorkflowOperationSpec operation{};
    assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
    assert(operation.kind == VJ_WORKFLOW_OPERATION_TASK);
    assert(operation.binding_length == std::strlen(binding));
    assert(std::memcmp(operation.binding, binding, operation.binding_length) == 0);
}

struct ExpectedDynamicSelector {
    VjWorkflowDynamicSelectorKind kind;
    const char* name;
    const char* path;
};

void expect_dynamic_input(const VjWorkflowArgumentSpec& argument,
                          std::initializer_list<ExpectedDynamicSelector> expected,
                          const char* member_path = nullptr,
                          const char* suffix_path = nullptr) {
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT);
    assert(argument.dynamic_input_selectors != nullptr);
    assert(argument.dynamic_input_selector_count == expected.size());
    assert((argument.member_path == nullptr) == (member_path == nullptr));
    if (member_path != nullptr) {
        assert(std::string(argument.member_path, argument.member_path_length) == member_path);
    }
    assert((argument.dynamic_member_suffix_path == nullptr) == (suffix_path == nullptr));
    if (suffix_path != nullptr) {
        assert(std::string(argument.dynamic_member_suffix_path,
                           argument.dynamic_member_suffix_path_length) == suffix_path);
    }
    size_t index = 0;
    for (const ExpectedDynamicSelector& item : expected) {
        const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_input_selectors[index++];
        assert(selector.kind == item.kind);
        assert(selector.input_name_length == std::strlen(item.name));
        assert(std::memcmp(selector.input_name, item.name, selector.input_name_length) == 0);
        assert((selector.member_path == nullptr) == (item.path == nullptr));
        if (item.path != nullptr) {
            assert(std::string(selector.member_path, selector.member_path_length) == item.path);
        }
    }
}

void expect_iteration_activity(const VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
                               const char* binding, uint64_t concurrency,
                               VjWorkflowOperationKind expected_kind = VJ_WORKFLOW_OPERATION_FOR_EACH,
                               const char* task_binding = "process") {
    VjWorkflowOperationSpec operation{};
    assert(vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) == VJ_WORKFLOW_IR_OK);
    assert(operation.kind == expected_kind);
    assert(operation.binding_length == std::strlen(binding));
    assert(std::memcmp(operation.binding, binding, operation.binding_length) == 0);
    assert(operation.numeric_value == concurrency);
    assert(operation.argument_count == 0);
    assert(vj_workflow_ir_operation_child_count(workflow, operation_id) == 1);
    VjWorkflowChildBlock child{};
    assert(vj_workflow_ir_operation_child_at(workflow, operation_id, 0, &child) == VJ_WORKFLOW_IR_OK);
    assert(child.role == VJ_WORKFLOW_CHILD_BODY);
    assert(vj_workflow_ir_block_operation_count(workflow, child.block_id) == 1);
    const VjWorkflowOperationId task_id = vj_workflow_ir_block_operation_at(workflow, child.block_id, 0);
    VjWorkflowOperationSpec task{};
    assert(vj_workflow_ir_get_operation_spec(workflow, task_id, &task) == VJ_WORKFLOW_IR_OK);
    assert(task.kind == VJ_WORKFLOW_OPERATION_TASK);
    assert(task.binding_length == std::strlen(task_binding));
    assert(std::memcmp(task.binding, task_binding, task.binding_length) == 0);
    assert(task.argument_count == 1);
    assert(task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM);
}

void expect_dynamic_result_selector(const VjWorkflowArgumentSpec& argument, size_t index,
                                    VjWorkflowDynamicSelectorKind kind, const char* input_name,
                                    const char* member_path = nullptr) {
    assert(argument.dynamic_result_selectors != nullptr &&
           index < argument.dynamic_result_selector_count);
    const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_result_selectors[index];
    assert(selector.kind == kind && selector.input_name != nullptr &&
           selector.input_name_length == std::strlen(input_name) &&
           std::memcmp(selector.input_name, input_name, selector.input_name_length) == 0);
    if (member_path == nullptr) {
        assert(selector.member_path == nullptr && selector.member_path_length == 0);
    } else {
        assert(selector.member_path != nullptr &&
               selector.member_path_length == std::strlen(member_path) &&
               std::memcmp(selector.member_path, member_path, selector.member_path_length) == 0);
    }
}

} // namespace

int main() {
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);

    ASTProgram* input_program = parse(arena,
        "activity publish(value: int) effect local { return value }\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  publish(orderId)\n"
        "}\n");
    assert(input_program->decl_count == 2);
    const ASTFuncDecl& input_function = input_program->declarations[1]->as.func;
    assert(input_function.body != nullptr && input_function.body->type == STMT_BLOCK);
    assert(input_function.body->as.block.count == 2);
    const ASTStmt* input_statement = input_function.body->as.block.statements[0];
    assert(input_statement != nullptr && input_statement->type == STMT_DECL);
    const ASTDecl* input_decl = input_statement->as.decl_stmt.decl;
    assert(input_decl != nullptr && input_decl->type == DECL_VARIABLE);
    assert(input_decl->as.var.is_workflow_input);
    assert(input_decl->as.var.type_name_length == std::strlen("int") &&
           std::memcmp(input_decl->as.var.type_name, "int", input_decl->as.var.type_name_length) == 0);
    assert(analyze(arena, input_program));
    VjWorkflowCompileResult input_result{};
    VjWorkflowIr* input_workflow = vj_workflow_compile_program(
        input_program, "release", 7, &input_result);
    assert(input_workflow != nullptr && input_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(input_workflow, 1) == 1);
    const VjWorkflowOperationId input_operation_id =
        vj_workflow_ir_block_operation_at(input_workflow, 1, 0);
    VjWorkflowOperationSpec input_operation{};
    assert(vj_workflow_ir_get_operation_spec(input_workflow, input_operation_id, &input_operation) ==
           VJ_WORKFLOW_IR_OK);
    assert(input_operation.argument_count == 1 &&
           input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           input_operation.arguments[0].string_length == std::strlen("orderId") &&
           std::memcmp(input_operation.arguments[0].string_value, "orderId",
                       input_operation.arguments[0].string_length) == 0 &&
           input_operation.arguments[0].input_type_name_length == std::strlen("int") &&
           std::memcmp(input_operation.arguments[0].input_type_name, "int",
                       input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(input_workflow);

    ASTProgram* member_input_program = parse(arena,
        "struct Address { city: string; }\n"
        "type AddressAlias = Address;\n"
        "struct Customer { id: int; address: AddressAlias; }\n"
        "type CustomerAlias = Customer;\n"
        "activity consume(value: int) effect external;\n"
        "activity consumeText(value: string) effect external;\n"
        "func release() {\n"
        "  input customer: CustomerAlias\n"
        "  consume(customer.id)\n"
        "  consumeText(customer.address.city)\n"
        "}\n");
    assert(analyze(arena, member_input_program));
    VjWorkflowCompileResult member_input_result{};
    VjWorkflowIr* member_input_workflow = vj_workflow_compile_program(
        member_input_program, "release", 7, &member_input_result);
    assert(member_input_workflow != nullptr &&
           member_input_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(member_input_workflow, 1) == 2);
    for (size_t index = 0; index < 2; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(member_input_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(member_input_workflow, operation_id,
                                                 &operation) == VJ_WORKFLOW_IR_OK);
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT &&
               operation.arguments[0].string_length == std::strlen("customer") &&
               std::memcmp(operation.arguments[0].string_value, "customer",
                           operation.arguments[0].string_length) == 0 &&
               operation.arguments[0].input_type_name_length == std::strlen("CustomerAlias") &&
               std::memcmp(operation.arguments[0].input_type_name, "CustomerAlias",
                           operation.arguments[0].input_type_name_length) == 0 &&
               operation.arguments[0].canonical_input_type_name_length ==
                   std::strlen("CustomerAlias") &&
               std::memcmp(operation.arguments[0].canonical_input_type_name, "CustomerAlias",
                           operation.arguments[0].canonical_input_type_name_length) == 0 &&
               operation.arguments[0].member_path_length != 0 &&
               operation.arguments[0].member_type_name_length != 0);
    }
    VjWorkflowOperationSpec nested_member_operation{};
    const VjWorkflowOperationId nested_member_id =
        vj_workflow_ir_block_operation_at(member_input_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(member_input_workflow, nested_member_id,
                                             &nested_member_operation) == VJ_WORKFLOW_IR_OK);
    assert(nested_member_operation.arguments[0].member_path_length ==
               std::strlen("address.city") &&
           std::memcmp(nested_member_operation.arguments[0].member_path, "address.city",
                       nested_member_operation.arguments[0].member_path_length) == 0 &&
           nested_member_operation.arguments[0].member_type_name_length ==
               std::strlen("string") &&
           std::memcmp(nested_member_operation.arguments[0].member_type_name, "string",
                       nested_member_operation.arguments[0].member_type_name_length) == 0);
    vj_workflow_ir_destroy(member_input_workflow);

    ASTProgram* unsupported_array_member_program = parse(arena,
        "struct Customer { tags: [string]; }\n"
        "activity consume(value: [string]) effect external;\n"
        "func release() {\n"
        "  input customer: Customer\n"
        "  consume(customer.tags)\n"
        "}\n");
    assert(analyze(arena, unsupported_array_member_program));
    VjWorkflowCompileResult unsupported_array_member_result{};
    VjWorkflowIr* unsupported_array_member_workflow = vj_workflow_compile_program(
        unsupported_array_member_program, "release", 7, &unsupported_array_member_result);
    assert(unsupported_array_member_workflow == nullptr &&
           unsupported_array_member_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);

    ASTProgram* binary_expression_program = parse(arena,
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  consume(orderId / 2 + 1 * 2 + 5 % 2)\n"
        "}\n");
    assert(analyze(arena, binary_expression_program));
    VjWorkflowCompileResult binary_expression_result{};
    VjWorkflowIr* binary_expression_workflow = vj_workflow_compile_program(
        binary_expression_program, "release", 7, &binary_expression_result);
    assert(binary_expression_workflow != nullptr &&
           binary_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(binary_expression_workflow, 1) == 6);
    VjWorkflowOperationSpec divide_operation{};
    const VjWorkflowOperationId divide_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, divide_id,
                                             &divide_operation) == VJ_WORKFLOW_IR_OK &&
           divide_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           divide_operation.binding_length ==
               std::strlen("__vj.workflow.binary.int.div") &&
           std::memcmp(divide_operation.binding, "__vj.workflow.binary.int.div",
                       divide_operation.binding_length) == 0);
    VjWorkflowOperationSpec multiply_operation{};
    const VjWorkflowOperationId multiply_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, multiply_id,
                                             &multiply_operation) == VJ_WORKFLOW_IR_OK &&
           multiply_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           multiply_operation.binding_length ==
               std::strlen("__vj.workflow.binary.int.mul") &&
           std::memcmp(multiply_operation.binding, "__vj.workflow.binary.int.mul",
                       multiply_operation.binding_length) == 0);
    VjWorkflowOperationSpec add_operation{};
    const VjWorkflowOperationId add_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, add_id,
                                             &add_operation) == VJ_WORKFLOW_IR_OK &&
           add_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           add_operation.binding_length ==
               std::strlen("__vj.workflow.binary.int.add") &&
           add_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           add_operation.arguments[0].integer_value ==
               static_cast<int64_t>(divide_id) &&
           add_operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           add_operation.arguments[1].integer_value ==
               static_cast<int64_t>(multiply_id));
    VjWorkflowOperationSpec modulo_operation{};
    const VjWorkflowOperationId modulo_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 3);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, modulo_id,
                                             &modulo_operation) == VJ_WORKFLOW_IR_OK &&
           modulo_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           modulo_operation.binding_length ==
               std::strlen("__vj.workflow.binary.int.mod") &&
           std::memcmp(modulo_operation.binding, "__vj.workflow.binary.int.mod",
                       modulo_operation.binding_length) == 0);
    VjWorkflowOperationSpec outer_add_operation{};
    const VjWorkflowOperationId outer_add_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 4);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, outer_add_id,
                                             &outer_add_operation) == VJ_WORKFLOW_IR_OK &&
           outer_add_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           outer_add_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           outer_add_operation.arguments[0].integer_value ==
               static_cast<int64_t>(add_id) &&
           outer_add_operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           outer_add_operation.arguments[1].integer_value ==
               static_cast<int64_t>(modulo_id));
    VjWorkflowOperationSpec binary_consume_operation{};
    const VjWorkflowOperationId consume_id =
        vj_workflow_ir_block_operation_at(binary_expression_workflow, 1, 5);
    assert(vj_workflow_ir_get_operation_spec(binary_expression_workflow, consume_id,
                                             &binary_consume_operation) == VJ_WORKFLOW_IR_OK &&
           binary_consume_operation.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           binary_consume_operation.arguments[0].integer_value ==
               static_cast<int64_t>(outer_add_id));
    vj_workflow_ir_destroy(binary_expression_workflow);

    ASTProgram* float_binary_program = parse(arena,
        "activity consume(value: float) effect external;\n"
        "func release() {\n"
        "  input ratio: float\n"
        "  consume(ratio / 2 + 1.5 * 2.0 + 5 % 2.0)\n"
        "}\n");
    assert(analyze(arena, float_binary_program));
    VjWorkflowCompileResult float_binary_result{};
    VjWorkflowIr* float_binary_workflow = vj_workflow_compile_program(
        float_binary_program, "release", 7, &float_binary_result);
    assert(float_binary_workflow != nullptr &&
           float_binary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(float_binary_workflow, 1) == 8);
    VjWorkflowOperationSpec float_division_cast{};
    const VjWorkflowOperationId float_division_cast_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_division_cast_id, &float_division_cast) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(float_division_cast.binding, float_division_cast.binding_length) ==
               "__vj.workflow.cast.int_to_float" &&
           float_division_cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           float_division_cast.arguments[0].integer_value == 2);
    VjWorkflowOperationSpec float_division{};
    const VjWorkflowOperationId float_division_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_division_id, &float_division) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(float_division.binding, float_division.binding_length) ==
               "__vj.workflow.binary.float.div" &&
           float_division.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_division.arguments[1].integer_value ==
               static_cast<int64_t>(float_division_cast_id));
    VjWorkflowOperationSpec float_multiply{};
    const VjWorkflowOperationId float_multiply_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_multiply_id, &float_multiply) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(float_multiply.binding, float_multiply.binding_length) ==
               "__vj.workflow.binary.float.mul");
    VjWorkflowOperationSpec float_add{};
    const VjWorkflowOperationId float_add_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 3);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_add_id, &float_add) == VJ_WORKFLOW_IR_OK &&
           std::string(float_add.binding, float_add.binding_length) ==
               "__vj.workflow.binary.float.add" &&
           float_add.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_add.arguments[0].integer_value == static_cast<int64_t>(float_division_id) &&
           float_add.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_add.arguments[1].integer_value == static_cast<int64_t>(float_multiply_id));
    VjWorkflowOperationSpec float_modulo_cast{};
    const VjWorkflowOperationId float_modulo_cast_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 4);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_modulo_cast_id, &float_modulo_cast) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(float_modulo_cast.binding, float_modulo_cast.binding_length) ==
               "__vj.workflow.cast.int_to_float" &&
           float_modulo_cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           float_modulo_cast.arguments[0].integer_value == 5);
    VjWorkflowOperationSpec float_modulo{};
    const VjWorkflowOperationId float_modulo_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 5);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_modulo_id, &float_modulo) == VJ_WORKFLOW_IR_OK &&
           std::string(float_modulo.binding, float_modulo.binding_length) ==
               "__vj.workflow.binary.float.mod" &&
           float_modulo.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_modulo.arguments[0].integer_value ==
               static_cast<int64_t>(float_modulo_cast_id) &&
           float_modulo.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_FLOAT);
    VjWorkflowOperationSpec float_outer_add{};
    const VjWorkflowOperationId float_outer_add_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 6);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_outer_add_id, &float_outer_add) == VJ_WORKFLOW_IR_OK &&
           std::string(float_outer_add.binding, float_outer_add.binding_length) ==
               "__vj.workflow.binary.float.add" &&
           float_outer_add.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_outer_add.arguments[0].integer_value == static_cast<int64_t>(float_add_id) &&
           float_outer_add.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_outer_add.arguments[1].integer_value == static_cast<int64_t>(float_modulo_id));
    VjWorkflowOperationSpec float_consume{};
    const VjWorkflowOperationId float_consume_id =
        vj_workflow_ir_block_operation_at(float_binary_workflow, 1, 7);
    assert(vj_workflow_ir_get_operation_spec(
               float_binary_workflow, float_consume_id, &float_consume) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(float_consume.binding, float_consume.binding_length) ==
               "consume" &&
           float_consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           float_consume.arguments[0].integer_value == static_cast<int64_t>(float_outer_add_id));
    vj_workflow_ir_destroy(float_binary_workflow);

    ASTProgram* boolean_binary_program = parse(arena,
        "activity consume(value: bool) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  consume(enabled && true || false)\n"
        "}\n");
    assert(analyze(arena, boolean_binary_program));
    VjWorkflowCompileResult boolean_binary_result{};
    VjWorkflowIr* boolean_binary_workflow = vj_workflow_compile_program(
        boolean_binary_program, "release", 7, &boolean_binary_result);
    assert(boolean_binary_workflow != nullptr &&
           boolean_binary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(boolean_binary_workflow, 1) == 3);
    VjWorkflowOperationSpec boolean_and{};
    const VjWorkflowOperationId boolean_and_id =
        vj_workflow_ir_block_operation_at(boolean_binary_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_binary_workflow, boolean_and_id, &boolean_and) == VJ_WORKFLOW_IR_OK &&
           std::string(boolean_and.binding, boolean_and.binding_length) ==
               "__vj.workflow.binary.bool.and" &&
           boolean_and.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           boolean_and.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
           boolean_and.arguments[1].boolean_value);
    VjWorkflowOperationSpec boolean_or{};
    const VjWorkflowOperationId boolean_or_id =
        vj_workflow_ir_block_operation_at(boolean_binary_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_binary_workflow, boolean_or_id, &boolean_or) == VJ_WORKFLOW_IR_OK &&
           std::string(boolean_or.binding, boolean_or.binding_length) ==
               "__vj.workflow.binary.bool.or" &&
           boolean_or.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           boolean_or.arguments[0].integer_value == static_cast<int64_t>(boolean_and_id) &&
           boolean_or.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
           !boolean_or.arguments[1].boolean_value);
    VjWorkflowOperationSpec boolean_consume{};
    const VjWorkflowOperationId boolean_consume_id =
        vj_workflow_ir_block_operation_at(boolean_binary_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_binary_workflow, boolean_consume_id, &boolean_consume) ==
               VJ_WORKFLOW_IR_OK &&
           boolean_consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           boolean_consume.arguments[0].integer_value == static_cast<int64_t>(boolean_or_id));
    vj_workflow_ir_destroy(boolean_binary_workflow);

    ASTProgram* boolean_not_program = parse(arena,
        "activity consume(value: bool) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  consume(!(enabled && false))\n"
        "}\n");
    assert(analyze(arena, boolean_not_program));
    VjWorkflowCompileResult boolean_not_result{};
    VjWorkflowIr* boolean_not_workflow = vj_workflow_compile_program(
        boolean_not_program, "release", 7, &boolean_not_result);
    assert(boolean_not_workflow != nullptr &&
           boolean_not_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(boolean_not_workflow, 1) == 3);
    VjWorkflowOperationSpec boolean_not_and{};
    const VjWorkflowOperationId boolean_not_and_id =
        vj_workflow_ir_block_operation_at(boolean_not_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_not_workflow, boolean_not_and_id, &boolean_not_and) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(boolean_not_and.binding, boolean_not_and.binding_length) ==
               "__vj.workflow.binary.bool.and");
    VjWorkflowOperationSpec boolean_not_operation{};
    const VjWorkflowOperationId boolean_not_id =
        vj_workflow_ir_block_operation_at(boolean_not_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_not_workflow, boolean_not_id, &boolean_not_operation) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(boolean_not_operation.binding, boolean_not_operation.binding_length) ==
               "__vj.workflow.unary.bool.not" &&
           boolean_not_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           boolean_not_operation.arguments[0].integer_value ==
               static_cast<int64_t>(boolean_not_and_id));
    VjWorkflowOperationSpec boolean_not_consume{};
    const VjWorkflowOperationId boolean_not_consume_id =
        vj_workflow_ir_block_operation_at(boolean_not_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(
               boolean_not_workflow, boolean_not_consume_id, &boolean_not_consume) ==
               VJ_WORKFLOW_IR_OK &&
           boolean_not_consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           boolean_not_consume.arguments[0].integer_value == static_cast<int64_t>(boolean_not_id));
    vj_workflow_ir_destroy(boolean_not_workflow);

    ASTProgram* numeric_unary_program = parse(arena,
        "activity consumeInt(value: int) effect external;\n"
        "activity consumeFloat(value: float) effect external;\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  input ratio: float\n"
        "  consumeInt(-orderId)\n"
        "  consumeFloat(-ratio)\n"
        "}\n");
    assert(analyze(arena, numeric_unary_program));
    VjWorkflowCompileResult numeric_unary_result{};
    VjWorkflowIr* numeric_unary_workflow = vj_workflow_compile_program(
        numeric_unary_program, "release", 7, &numeric_unary_result);
    assert(numeric_unary_workflow != nullptr &&
           numeric_unary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(numeric_unary_workflow, 1) == 4);
    VjWorkflowOperationSpec numeric_int_negation{};
    const VjWorkflowOperationId numeric_int_negation_id =
        vj_workflow_ir_block_operation_at(numeric_unary_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               numeric_unary_workflow, numeric_int_negation_id, &numeric_int_negation) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(numeric_int_negation.binding, numeric_int_negation.binding_length) ==
               "__vj.workflow.unary.int.neg" && numeric_int_negation.argument_count == 1 &&
           numeric_int_negation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           std::string(numeric_int_negation.arguments[0].string_value,
                       numeric_int_negation.arguments[0].string_length) == "orderId");
    VjWorkflowOperationSpec numeric_int_activity{};
    assert(vj_workflow_ir_get_operation_spec(
               numeric_unary_workflow,
               vj_workflow_ir_block_operation_at(numeric_unary_workflow, 1, 1),
               &numeric_int_activity) == VJ_WORKFLOW_IR_OK &&
           numeric_int_activity.kind == VJ_WORKFLOW_OPERATION_TASK &&
           numeric_int_activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           numeric_int_activity.arguments[0].integer_value ==
               static_cast<int64_t>(numeric_int_negation_id));
    VjWorkflowOperationSpec numeric_float_negation{};
    const VjWorkflowOperationId numeric_float_negation_id =
        vj_workflow_ir_block_operation_at(numeric_unary_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(
               numeric_unary_workflow, numeric_float_negation_id, &numeric_float_negation) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(numeric_float_negation.binding, numeric_float_negation.binding_length) ==
               "__vj.workflow.unary.float.neg" && numeric_float_negation.argument_count == 1 &&
           numeric_float_negation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           std::string(numeric_float_negation.arguments[0].string_value,
                       numeric_float_negation.arguments[0].string_length) == "ratio");
    VjWorkflowOperationSpec numeric_float_activity{};
    assert(vj_workflow_ir_get_operation_spec(
               numeric_unary_workflow,
               vj_workflow_ir_block_operation_at(numeric_unary_workflow, 1, 3),
               &numeric_float_activity) == VJ_WORKFLOW_IR_OK &&
           numeric_float_activity.kind == VJ_WORKFLOW_OPERATION_TASK &&
           numeric_float_activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           numeric_float_activity.arguments[0].integer_value ==
               static_cast<int64_t>(numeric_float_negation_id) &&
           vj_workflow_ir_validate(numeric_unary_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(numeric_unary_workflow);

    ASTProgram* invalid_numeric_unary_program = parse(arena,
        "activity consume(value: bool) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  consume(-enabled)\n"
        "}\n");
    assert(!analyze(arena, invalid_numeric_unary_program));

    ASTProgram* mixed_boolean_program = parse(arena,
        "activity consume(value: bool) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  consume(enabled && 1)\n"
        "}\n");
    assert(!analyze(arena, mixed_boolean_program));

    ASTProgram* mixed_binary_program = parse(arena,
        "activity consume(value: float) effect external;\n"
        "func release() {\n"
        "  input ratio: float\n"
        "  consume(ratio + 1)\n"
        "}\n");
    assert(analyze(arena, mixed_binary_program));
    VjWorkflowCompileResult mixed_binary_result{};
    VjWorkflowIr* mixed_binary_workflow = vj_workflow_compile_program(
        mixed_binary_program, "release", 7, &mixed_binary_result);
    assert(mixed_binary_workflow != nullptr &&
           mixed_binary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(mixed_binary_workflow, 1) == 3);
    VjWorkflowOperationSpec mixed_cast{};
    const VjWorkflowOperationId mixed_cast_id =
        vj_workflow_ir_block_operation_at(mixed_binary_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               mixed_binary_workflow, mixed_cast_id, &mixed_cast) == VJ_WORKFLOW_IR_OK &&
           std::string(mixed_cast.binding, mixed_cast.binding_length) ==
               "__vj.workflow.cast.int_to_float" &&
           mixed_cast.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           mixed_cast.arguments[0].integer_value == 1);
    VjWorkflowOperationSpec mixed_add{};
    const VjWorkflowOperationId mixed_add_id =
        vj_workflow_ir_block_operation_at(mixed_binary_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               mixed_binary_workflow, mixed_add_id, &mixed_add) == VJ_WORKFLOW_IR_OK &&
           std::string(mixed_add.binding, mixed_add.binding_length) ==
               "__vj.workflow.binary.float.add" &&
           mixed_add.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           mixed_add.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           mixed_add.arguments[1].integer_value == static_cast<int64_t>(mixed_cast_id));
    VjWorkflowOperationSpec mixed_consume{};
    const VjWorkflowOperationId mixed_consume_id =
        vj_workflow_ir_block_operation_at(mixed_binary_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(
               mixed_binary_workflow, mixed_consume_id, &mixed_consume) ==
               VJ_WORKFLOW_IR_OK &&
           mixed_consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           mixed_consume.arguments[0].integer_value == static_cast<int64_t>(mixed_add_id));
    vj_workflow_ir_destroy(mixed_binary_workflow);

    ASTProgram* mixed_float_modulo_program = parse(arena,
        "activity consume(value: float) effect external;\n"
        "func release() {\n"
        "  input ratio: float\n"
        "  consume(ratio % 1)\n"
        "}\n");
    assert(analyze(arena, mixed_float_modulo_program));
    VjWorkflowCompileResult mixed_float_modulo_result{};
    VjWorkflowIr* mixed_float_modulo_workflow = vj_workflow_compile_program(
        mixed_float_modulo_program, "release", 7, &mixed_float_modulo_result);
    assert(mixed_float_modulo_workflow != nullptr &&
           mixed_float_modulo_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(mixed_float_modulo_workflow, 1) == 3);
    VjWorkflowOperationSpec mixed_modulo_cast{};
    const VjWorkflowOperationId mixed_modulo_cast_id =
        vj_workflow_ir_block_operation_at(mixed_float_modulo_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               mixed_float_modulo_workflow, mixed_modulo_cast_id, &mixed_modulo_cast) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(mixed_modulo_cast.binding, mixed_modulo_cast.binding_length) ==
               "__vj.workflow.cast.int_to_float");
    VjWorkflowOperationSpec mixed_modulo{};
    const VjWorkflowOperationId mixed_modulo_id =
        vj_workflow_ir_block_operation_at(mixed_float_modulo_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               mixed_float_modulo_workflow, mixed_modulo_id, &mixed_modulo) ==
               VJ_WORKFLOW_IR_OK &&
           std::string(mixed_modulo.binding, mixed_modulo.binding_length) ==
               "__vj.workflow.binary.float.mod" &&
           mixed_modulo.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           mixed_modulo.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           mixed_modulo.arguments[1].integer_value == static_cast<int64_t>(mixed_modulo_cast_id));
    vj_workflow_ir_destroy(mixed_float_modulo_workflow);

    ASTProgram* unsupported_binary_program = parse(arena,
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  consume(orderId & 2)\n"
        "}\n");
    assert(analyze(arena, unsupported_binary_program));
    VjWorkflowCompileResult unsupported_binary_result{};
    VjWorkflowIr* unsupported_binary_workflow = vj_workflow_compile_program(
        unsupported_binary_program, "release", 7, &unsupported_binary_result);
    assert(unsupported_binary_workflow == nullptr &&
           unsupported_binary_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);

    ASTProgram* array_input_program = parse(arena,
        "activity consumeItems(value: [any]) effect local {}\n"
        "func release() {\n"
        "  input items: [any]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, array_input_program));
    VjWorkflowCompileResult array_input_result{};
    VjWorkflowIr* array_input_workflow = vj_workflow_compile_program(
        array_input_program, "release", 7, &array_input_result);
    assert(array_input_workflow != nullptr &&
           array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId array_input_operation_id =
        vj_workflow_ir_block_operation_at(array_input_workflow, 1, 0);
    VjWorkflowOperationSpec array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               array_input_workflow, array_input_operation_id, &array_input_operation) ==
           VJ_WORKFLOW_IR_OK);
    assert(array_input_operation.argument_count == 1 &&
           array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[any]") &&
           std::memcmp(array_input_operation.arguments[0].input_type_name, "[any]",
                       array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(array_input_workflow);

    ASTProgram* int_array_input_program = parse(arena,
        "activity consumeItems(value: [int]) effect local {}\n"
        "func release() {\n"
        "  input items: [int]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, int_array_input_program));
    VjWorkflowCompileResult int_array_input_result{};
    VjWorkflowIr* int_array_input_workflow = vj_workflow_compile_program(
        int_array_input_program, "release", 7, &int_array_input_result);
    assert(int_array_input_workflow != nullptr &&
           int_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId int_array_input_operation_id =
        vj_workflow_ir_block_operation_at(int_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec int_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               int_array_input_workflow, int_array_input_operation_id,
               &int_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(int_array_input_operation.argument_count == 1 &&
           int_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           int_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[int]") &&
           std::memcmp(int_array_input_operation.arguments[0].input_type_name, "[int]",
                       int_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(int_array_input_workflow);

    ASTProgram* float_array_input_program = parse(arena,
        "activity consumeItems(value: [float]) effect local {}\n"
        "func release() {\n"
        "  input items: [float]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, float_array_input_program));
    VjWorkflowCompileResult float_array_input_result{};
    VjWorkflowIr* float_array_input_workflow = vj_workflow_compile_program(
        float_array_input_program, "release", 7, &float_array_input_result);
    assert(float_array_input_workflow != nullptr &&
           float_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId float_array_input_operation_id =
        vj_workflow_ir_block_operation_at(float_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec float_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               float_array_input_workflow, float_array_input_operation_id,
               &float_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(float_array_input_operation.argument_count == 1 &&
           float_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           float_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[float]") &&
           std::memcmp(float_array_input_operation.arguments[0].input_type_name, "[float]",
                       float_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(float_array_input_workflow);

    ASTProgram* bool_array_input_program = parse(arena,
        "activity consumeItems(value: [bool]) effect local {}\n"
        "func release() {\n"
        "  input items: [bool]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, bool_array_input_program));
    VjWorkflowCompileResult bool_array_input_result{};
    VjWorkflowIr* bool_array_input_workflow = vj_workflow_compile_program(
        bool_array_input_program, "release", 7, &bool_array_input_result);
    assert(bool_array_input_workflow != nullptr &&
           bool_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId bool_array_input_operation_id =
        vj_workflow_ir_block_operation_at(bool_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec bool_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               bool_array_input_workflow, bool_array_input_operation_id,
               &bool_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(bool_array_input_operation.argument_count == 1 &&
           bool_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           bool_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[bool]") &&
           std::memcmp(bool_array_input_operation.arguments[0].input_type_name, "[bool]",
                       bool_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(bool_array_input_workflow);

    ASTProgram* string_array_input_program = parse(arena,
        "activity consumeItems(value: [string]) effect local {}\n"
        "func release() {\n"
        "  input items: [string]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, string_array_input_program));
    VjWorkflowCompileResult string_array_input_result{};
    VjWorkflowIr* string_array_input_workflow = vj_workflow_compile_program(
        string_array_input_program, "release", 7, &string_array_input_result);
    assert(string_array_input_workflow != nullptr &&
           string_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId string_array_input_operation_id =
        vj_workflow_ir_block_operation_at(string_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec string_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               string_array_input_workflow, string_array_input_operation_id,
               &string_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(string_array_input_operation.argument_count == 1 &&
           string_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           string_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[string]") &&
           std::memcmp(string_array_input_operation.arguments[0].input_type_name, "[string]",
                       string_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(string_array_input_workflow);

    ASTProgram* object_array_input_program = parse(arena,
        "activity consumeItems(value: [object]) effect local {}\n"
        "func release() {\n"
        "  input items: [object]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, object_array_input_program));
    VjWorkflowCompileResult object_array_input_result{};
    VjWorkflowIr* object_array_input_workflow = vj_workflow_compile_program(
        object_array_input_program, "release", 7, &object_array_input_result);
    assert(object_array_input_workflow != nullptr &&
           object_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId object_array_input_operation_id =
        vj_workflow_ir_block_operation_at(object_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec object_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               object_array_input_workflow, object_array_input_operation_id,
               &object_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(object_array_input_operation.argument_count == 1 &&
           object_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           object_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[object]") &&
           std::memcmp(object_array_input_operation.arguments[0].input_type_name, "[object]",
                       object_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(object_array_input_workflow);

    ASTProgram* null_array_input_program = parse(arena,
        "activity consumeNulls(value: [null]) effect local {}\n"
        "func release() {\n"
        "  input items: [null]\n"
        "  consumeNulls(items)\n"
        "}\n");
    assert(analyze(arena, null_array_input_program));
    VjWorkflowCompileResult null_array_input_result{};
    VjWorkflowIr* null_array_input_workflow = vj_workflow_compile_program(
        null_array_input_program, "release", 7, &null_array_input_result);
    assert(null_array_input_workflow != nullptr &&
           null_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId null_array_input_operation_id =
        vj_workflow_ir_block_operation_at(null_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec null_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               null_array_input_workflow, null_array_input_operation_id,
               &null_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(null_array_input_operation.argument_count == 1 &&
           null_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           null_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[null]") &&
           std::memcmp(null_array_input_operation.arguments[0].input_type_name, "[null]",
                       null_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(null_array_input_workflow);

    ASTProgram* nested_array_input_program = parse(arena,
        "activity consumeItems(value: [[int]]) effect local {}\n"
        "func release() {\n"
        "  input items: [[int]]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, nested_array_input_program));
    VjWorkflowCompileResult nested_array_input_result{};
    VjWorkflowIr* nested_array_input_workflow = vj_workflow_compile_program(
        nested_array_input_program, "release", 7, &nested_array_input_result);
    assert(nested_array_input_workflow != nullptr &&
           nested_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId nested_array_input_operation_id =
        vj_workflow_ir_block_operation_at(nested_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec nested_array_input_operation{};
    assert(vj_workflow_ir_get_operation_spec(
               nested_array_input_workflow, nested_array_input_operation_id,
               &nested_array_input_operation) == VJ_WORKFLOW_IR_OK);
    assert(nested_array_input_operation.argument_count == 1 &&
           nested_array_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           nested_array_input_operation.arguments[0].input_type_name_length ==
               std::strlen("[[int]]") &&
           std::memcmp(nested_array_input_operation.arguments[0].input_type_name, "[[int]]",
                       nested_array_input_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(nested_array_input_workflow);

    ASTProgram* named_array_input_program = parse(arena,
        "export struct Customer { value: int }\n"
        "activity consumeItems(value: [Customer]) effect local {}\n"
        "func release() {\n"
        "  input items: [Customer]\n"
        "  consumeItems(items)\n"
        "}\n");
    assert(analyze(arena, named_array_input_program));
    VjWorkflowCompileResult named_array_input_result{};
    VjWorkflowIr* named_array_input_workflow = vj_workflow_compile_program(
        named_array_input_program, "release", 7, &named_array_input_result);
    assert(named_array_input_workflow != nullptr &&
           named_array_input_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_schema_count(named_array_input_workflow) == 1);
    VjWorkflowSchemaSpec customer_schema{};
    assert(vj_workflow_ir_find_schema(named_array_input_workflow, "Customer",
                                      std::strlen("Customer"), &customer_schema) ==
           VJ_WORKFLOW_IR_OK);
    assert(customer_schema.field_count == 1 &&
           customer_schema.fields[0].name_length == std::strlen("value") &&
           std::memcmp(customer_schema.fields[0].name, "value",
                       customer_schema.fields[0].name_length) == 0 &&
           customer_schema.fields[0].type_name_length == std::strlen("int") &&
           std::memcmp(customer_schema.fields[0].type_name, "int",
                       customer_schema.fields[0].type_name_length) == 0);
    const VjWorkflowOperationId named_array_operation_id =
        vj_workflow_ir_block_operation_at(named_array_input_workflow, 1, 0);
    VjWorkflowOperationSpec named_array_operation{};
    assert(vj_workflow_ir_get_operation_spec(named_array_input_workflow,
                                              named_array_operation_id,
                                              &named_array_operation) == VJ_WORKFLOW_IR_OK);
    assert(named_array_operation.argument_count == 1 &&
           named_array_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           named_array_operation.arguments[0].input_type_name_length ==
               std::strlen("[Customer]") &&
           std::memcmp(named_array_operation.arguments[0].input_type_name, "[Customer]",
                       named_array_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(named_array_input_workflow);

    const char* imported_schema_source =
        "import { ImportedCustomer as Customer } from \"./importedCustomerSchema\";\n"
        "struct Address { city: int }\n"
        "activity normalizeCustomer(customer: Customer) -> Customer effect external;\n"
        "func release() {\n"
        "  input customer: Customer\n"
        "  input localAddress: Address\n"
        "  map item in records as normalized:\n"
        "    normalizeCustomer(customer)\n"
        "}\n";
    ASTProgram* imported_schema_program = parse(arena, imported_schema_source);
    TypeContext* imported_schema_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(imported_schema_types != nullptr && type_context_init(imported_schema_types, arena));
    SemanticAnalyzer* imported_schema_analyzer =
        semantic_analyzer_create(nullptr, imported_schema_types, arena);
    assert(imported_schema_analyzer != nullptr &&
           semantic_register_builtins(imported_schema_analyzer));
    imported_schema_analyzer->source_path =
        "tests/workflow/workflowImportedSchemaActivity.vj";
    assert(semantic_analyze(imported_schema_analyzer, imported_schema_program) &&
           !imported_schema_analyzer->has_errors);
    VjWorkflowCompileResult missing_context_result{};
    VjWorkflowIr* missing_context_workflow = vj_workflow_compile_program(
        imported_schema_program, "release", 7, &missing_context_result);
    assert(missing_context_workflow == nullptr &&
           missing_context_result.error == VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS);
    const VjWorkflowCompileContext imported_schema_context{
        static_cast<VJModuleLoader*>(imported_schema_analyzer->module_loader),
        imported_schema_analyzer->source_path};
    VjWorkflowCompileResult imported_schema_result{};
    VjWorkflowIr* imported_schema_workflow = vj_workflow_compile_program_with_context(
        imported_schema_program, "release", 7, &imported_schema_context,
        &imported_schema_result);
    assert(imported_schema_workflow != nullptr &&
           imported_schema_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_schema_count(imported_schema_workflow) == 3);
    VjWorkflowSchemaSpec imported_customer_schema{};
    assert(vj_workflow_ir_find_schema(imported_schema_workflow, "Customer",
                                      std::strlen("Customer"),
                                      &imported_customer_schema) == VJ_WORKFLOW_IR_OK);
    assert(imported_customer_schema.field_count == 4);
    assert(imported_customer_schema.fields[0].name_length == std::strlen("id") &&
           std::memcmp(imported_customer_schema.fields[0].name, "id",
                       imported_customer_schema.fields[0].name_length) == 0 &&
           imported_customer_schema.fields[0].type_name_length == std::strlen("int") &&
           std::memcmp(imported_customer_schema.fields[0].type_name, "int",
                       imported_customer_schema.fields[0].type_name_length) == 0);
    assert(imported_customer_schema.fields[1].name_length == std::strlen("active") &&
           imported_customer_schema.fields[1].type_name_length == std::strlen("bool"));
    assert(imported_customer_schema.fields[2].name_length == std::strlen("address") &&
           imported_customer_schema.fields[2].type_name_length ==
               std::strlen("Customer::Address") &&
           std::memcmp(imported_customer_schema.fields[2].type_name,
                       "Customer::Address",
                       imported_customer_schema.fields[2].type_name_length) == 0);
    assert(imported_customer_schema.fields[3].name_length == std::strlen("tags") &&
           imported_customer_schema.fields[3].type_name_length == std::strlen("[string]") &&
           std::memcmp(imported_customer_schema.fields[3].type_name, "[string]",
                       imported_customer_schema.fields[3].type_name_length) == 0);
    VjWorkflowSchemaSpec imported_address_schema{};
    assert(vj_workflow_ir_find_schema(imported_schema_workflow,
                                      "Customer::Address",
                                      std::strlen("Customer::Address"),
                                      &imported_address_schema) == VJ_WORKFLOW_IR_OK);
    assert(imported_address_schema.field_count == 1 &&
           imported_address_schema.fields[0].name_length == std::strlen("city") &&
           imported_address_schema.fields[0].type_name_length == std::strlen("string"));
    VjWorkflowSchemaSpec local_address_schema{};
    assert(vj_workflow_ir_find_schema(imported_schema_workflow, "Address",
                                      std::strlen("Address"),
                                      &local_address_schema) == VJ_WORKFLOW_IR_OK);
    assert(local_address_schema.field_count == 1 &&
           local_address_schema.fields[0].type_name_length == std::strlen("int") &&
           std::memcmp(local_address_schema.fields[0].type_name, "int",
                       local_address_schema.fields[0].type_name_length) == 0);
    vj_workflow_ir_destroy(imported_schema_workflow);
    semantic_analyzer_destroy(imported_schema_analyzer);

    const char* namespace_schema_source =
        "import * as schemas from \"./importedCustomerSchema\";\n"
        "activity normalizeNamespaced(customer: schemas.ImportedCustomer) "
        "-> schemas.ImportedCustomer effect external;\n"
        "func release() {\n"
        "  input customer: schemas.ImportedCustomer\n"
        "  map item in records as normalized:\n"
        "    normalizeNamespaced(customer)\n"
        "}\n";
    ASTProgram* namespace_schema_program = parse(arena, namespace_schema_source);
    TypeContext* namespace_schema_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(namespace_schema_types != nullptr &&
           type_context_init(namespace_schema_types, arena));
    SemanticAnalyzer* namespace_schema_analyzer =
        semantic_analyzer_create(nullptr, namespace_schema_types, arena);
    assert(namespace_schema_analyzer != nullptr &&
           semantic_register_builtins(namespace_schema_analyzer));
    namespace_schema_analyzer->source_path =
        "tests/workflow/workflowImportedSchemaActivity.vj";
    assert(semantic_analyze(namespace_schema_analyzer, namespace_schema_program) &&
           !namespace_schema_analyzer->has_errors);
    const VjWorkflowCompileContext namespace_schema_context{
        static_cast<VJModuleLoader*>(namespace_schema_analyzer->module_loader),
        namespace_schema_analyzer->source_path};
    VjWorkflowCompileResult namespace_schema_result{};
    VjWorkflowIr* namespace_schema_workflow = vj_workflow_compile_program_with_context(
        namespace_schema_program, "release", 7, &namespace_schema_context,
        &namespace_schema_result);
    assert(namespace_schema_workflow != nullptr &&
           namespace_schema_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(namespace_schema_workflow) == 2);
    VjWorkflowSchemaSpec namespace_customer_schema{};
    assert(vj_workflow_ir_find_schema(namespace_schema_workflow,
                                      "schemas.ImportedCustomer",
                                      std::strlen("schemas.ImportedCustomer"),
                                      &namespace_customer_schema) == VJ_WORKFLOW_IR_OK &&
           namespace_customer_schema.field_count == 4 &&
           namespace_customer_schema.fields[2].type_name_length ==
               std::strlen("schemas.ImportedCustomer::Address") &&
           std::memcmp(namespace_customer_schema.fields[2].type_name,
                       "schemas.ImportedCustomer::Address",
                       namespace_customer_schema.fields[2].type_name_length) == 0);
    vj_workflow_ir_destroy(namespace_schema_workflow);
    semantic_analyzer_destroy(namespace_schema_analyzer);

    const char* namespace_choice_source =
        "import * as sourceNamespace from \"./importedNamespaceWorkflowHelper\";\n"
        "activity prepare() effect local {}\n"
        "activity publish() effect local {}\n"
        "func release() {\n"
        "  choose:\n"
        "    when sourceNamespace::isApproved():\n"
        "      prepare\n"
        "    else:\n"
        "      publish\n"
        "  choose:\n"
        "    when sourceNamespace::isApprovedFor(7):\n"
        "      prepare\n"
        "    else:\n"
        "      publish\n"
        "}\n";
    ASTProgram* namespace_choice_program = parse(arena, namespace_choice_source);
    TypeContext* namespace_choice_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(namespace_choice_types != nullptr && type_context_init(namespace_choice_types, arena));
    SemanticAnalyzer* namespace_choice_analyzer =
        semantic_analyzer_create(nullptr, namespace_choice_types, arena);
    assert(namespace_choice_analyzer != nullptr &&
           semantic_register_builtins(namespace_choice_analyzer));
    namespace_choice_analyzer->source_path =
        "tests/workflow/workflowChooseNamespacedDecision.vj";
    assert(semantic_analyze(namespace_choice_analyzer, namespace_choice_program) &&
           !namespace_choice_analyzer->has_errors);
    const VjWorkflowCompileContext namespace_choice_context{
        static_cast<VJModuleLoader*>(namespace_choice_analyzer->module_loader),
        namespace_choice_analyzer->source_path};
    VjWorkflowCompileResult namespace_choice_result{};
    VjWorkflowIr* namespace_choice_workflow = vj_workflow_compile_program_with_context(
        namespace_choice_program, "release", 7, &namespace_choice_context,
        &namespace_choice_result);
    assert(namespace_choice_workflow != nullptr &&
           namespace_choice_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(namespace_choice_workflow, 1) == 3);
    const VjWorkflowOperationId namespace_choice_id =
        vj_workflow_ir_block_operation_at(namespace_choice_workflow, 1, 0);
    VjWorkflowOperationSpec namespace_choice_operation{};
    assert(vj_workflow_ir_get_operation_spec(namespace_choice_workflow, namespace_choice_id,
                                             &namespace_choice_operation) == VJ_WORKFLOW_IR_OK &&
           namespace_choice_operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE &&
           vj_workflow_ir_choice_arm_count(namespace_choice_workflow, namespace_choice_id) == 2);
    VjWorkflowChoiceArm namespace_choice_arm{};
    assert(vj_workflow_ir_choice_arm_at(namespace_choice_workflow, namespace_choice_id, 0,
                                        &namespace_choice_arm) == VJ_WORKFLOW_IR_OK);
    assert(!namespace_choice_arm.is_else && namespace_choice_arm.condition_operation_id == 0 &&
           namespace_choice_arm.binding != nullptr &&
           namespace_choice_arm.binding_length > std::strlen("::isApproved") &&
           std::strstr(namespace_choice_arm.binding, "::isApproved") != nullptr &&
           std::memcmp(namespace_choice_arm.binding, "sourceNamespace::isApproved",
                       std::strlen("sourceNamespace::isApproved")) != 0);
    const VjWorkflowOperationId imported_evaluator_id =
        vj_workflow_ir_block_operation_at(namespace_choice_workflow, 1, 1);
    VjWorkflowOperationSpec imported_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(namespace_choice_workflow, imported_evaluator_id,
                                             &imported_evaluator) == VJ_WORKFLOW_IR_OK &&
           imported_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           imported_evaluator.binding != nullptr &&
           std::strstr(imported_evaluator.binding, "::isApprovedFor") != nullptr &&
           imported_evaluator.argument_count == 1 &&
           imported_evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           imported_evaluator.arguments[0].integer_value == 7);
    const VjWorkflowOperationId imported_choose_id =
        vj_workflow_ir_block_operation_at(namespace_choice_workflow, 1, 2);
    VjWorkflowOperationSpec imported_choose{};
    assert(vj_workflow_ir_get_operation_spec(namespace_choice_workflow, imported_choose_id,
                                             &imported_choose) == VJ_WORKFLOW_IR_OK &&
           imported_choose.kind == VJ_WORKFLOW_OPERATION_CHOOSE);
    VjWorkflowChoiceArm imported_choose_arm{};
    assert(vj_workflow_ir_choice_arm_at(namespace_choice_workflow, imported_choose_id, 0,
                                        &imported_choose_arm) == VJ_WORKFLOW_IR_OK &&
           !imported_choose_arm.is_else &&
           imported_choose_arm.condition_operation_id == imported_evaluator_id);
    vj_workflow_ir_destroy(namespace_choice_workflow);
    semantic_analyzer_destroy(namespace_choice_analyzer);

    ASTProgram* generic_schema_program = parse(arena,
        "struct Order { id: int }\n"
        "struct Envelope<T> { value: T; history: [T]; }\n"
        "activity normalizeEnvelope(value: Envelope<Order>) -> Envelope<Order> "
        "effect external;\n"
        "func release() {\n"
        "  input payload: Envelope<Order>\n"
        "  map item in records as normalized:\n"
        "    normalizeEnvelope(payload)\n"
        "}\n");
    assert(analyze(arena, generic_schema_program));
    VjWorkflowCompileResult generic_schema_result{};
    VjWorkflowIr* generic_schema_workflow = vj_workflow_compile_program(
        generic_schema_program, "release", 7, &generic_schema_result);
    assert(generic_schema_workflow != nullptr &&
           generic_schema_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(generic_schema_workflow) == 2);
    VjWorkflowSchemaSpec envelope_schema{};
    assert(vj_workflow_ir_find_schema(generic_schema_workflow, "Envelope<Order>",
                                      std::strlen("Envelope<Order>"),
                                      &envelope_schema) == VJ_WORKFLOW_IR_OK &&
           envelope_schema.field_count == 2 &&
           envelope_schema.fields[0].type_name_length == std::strlen("Order") &&
           std::memcmp(envelope_schema.fields[0].type_name, "Order",
                       envelope_schema.fields[0].type_name_length) == 0 &&
           envelope_schema.fields[1].type_name_length == std::strlen("[Order]") &&
           std::memcmp(envelope_schema.fields[1].type_name, "[Order]",
                       envelope_schema.fields[1].type_name_length) == 0);
    vj_workflow_ir_destroy(generic_schema_workflow);

    ASTProgram* imported_generic_program = parse(arena,
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\";\n"
        "struct Order { id: int }\n"
        "activity normalizeEnvelope(value: Envelope<Order>) -> Envelope<Order> "
        "effect external;\n"
        "func release() {\n"
        "  input payload: Envelope<Order>\n"
        "  map item in records as normalized:\n"
        "    normalizeEnvelope(payload)\n"
        "}\n");
    TypeContext* imported_generic_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(imported_generic_types != nullptr &&
           type_context_init(imported_generic_types, arena));
    SemanticAnalyzer* imported_generic_analyzer =
        semantic_analyzer_create(nullptr, imported_generic_types, arena);
    assert(imported_generic_analyzer != nullptr &&
           semantic_register_builtins(imported_generic_analyzer));
    imported_generic_analyzer->source_path =
        "tests/workflow/workflowImportedGenericSchemaActivity.vj";
    assert(semantic_analyze(imported_generic_analyzer, imported_generic_program) &&
           !imported_generic_analyzer->has_errors);
    const VjWorkflowCompileContext imported_generic_context{
        static_cast<VJModuleLoader*>(imported_generic_analyzer->module_loader),
        imported_generic_analyzer->source_path};
    VjWorkflowCompileResult imported_generic_result{};
    VjWorkflowIr* imported_generic_workflow = vj_workflow_compile_program_with_context(
        imported_generic_program, "release", 7, &imported_generic_context,
        &imported_generic_result);
    assert(imported_generic_workflow != nullptr &&
           imported_generic_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(imported_generic_workflow) == 2);
    VjWorkflowSchemaSpec imported_envelope_schema{};
    assert(vj_workflow_ir_find_schema(imported_generic_workflow, "ImportedEnvelope<Order>",
                                      std::strlen("ImportedEnvelope<Order>"),
                                      &imported_envelope_schema) == VJ_WORKFLOW_IR_OK &&
           imported_envelope_schema.field_count == 2 &&
           imported_envelope_schema.fields[0].type_name_length ==
               std::strlen("Order") &&
           std::memcmp(imported_envelope_schema.fields[0].type_name,
                       "Order",
                       imported_envelope_schema.fields[0].type_name_length) == 0);
    VjWorkflowSchemaSpec imported_argument_schema{};
    assert(vj_workflow_ir_find_schema(imported_generic_workflow, "Order",
                                      std::strlen("Order"),
                                      &imported_argument_schema) == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(imported_generic_workflow);
    semantic_analyzer_destroy(imported_generic_analyzer);

    ASTProgram* generic_alias_program = parse(arena,
        "struct Order { id: int }\n"
        "struct Envelope<T> { value: T; history: [T]; }\n"
        "type EnvelopeAlias<T> = Envelope<T>;\n"
        "type ChainedAlias<T> = EnvelopeAlias<T>;\n"
        "func release() {\n"
        "  input payload: ChainedAlias<Order>\n"
        "}\n");
    assert(analyze(arena, generic_alias_program));
    VjWorkflowCompileResult generic_alias_result{};
    VjWorkflowIr* generic_alias_workflow = vj_workflow_compile_program(
        generic_alias_program, "release", 7, &generic_alias_result);
    assert(generic_alias_workflow != nullptr &&
           generic_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(generic_alias_workflow) == 2);
    VjWorkflowSchemaSpec chained_alias_schema{};
    assert(vj_workflow_ir_find_schema(generic_alias_workflow,
                                      "ChainedAlias<Order>",
                                      std::strlen("ChainedAlias<Order>"),
                                      &chained_alias_schema) == VJ_WORKFLOW_IR_OK &&
           chained_alias_schema.field_count == 2 &&
           chained_alias_schema.fields[0].type_name_length ==
               std::strlen("Order") &&
           chained_alias_schema.fields[1].type_name_length ==
               std::strlen("[Order]"));
    vj_workflow_ir_destroy(generic_alias_workflow);

    ASTProgram* builtin_alias_program = parse(arena,
        "type Batch<T> = [T];\n"
        "activity consume(value: Batch<int>) effect local {}\n"
        "func release() {\n"
        "  input payload: Batch<int>\n"
        "  consume(payload)\n"
        "}\n");
    assert(analyze(arena, builtin_alias_program));
    VjWorkflowCompileResult builtin_alias_result{};
    VjWorkflowIr* builtin_alias_workflow = vj_workflow_compile_program(
        builtin_alias_program, "release", 7, &builtin_alias_result);
    assert(builtin_alias_workflow != nullptr &&
           builtin_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(builtin_alias_workflow) == 0);
    VjWorkflowOperationSpec builtin_alias_input{};
    const VjWorkflowOperationId builtin_alias_input_id =
        vj_workflow_ir_block_operation_at(builtin_alias_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(builtin_alias_workflow,
                                             builtin_alias_input_id,
                                             &builtin_alias_input) == VJ_WORKFLOW_IR_OK);
    assert(builtin_alias_input.argument_count == 1);
    assert(builtin_alias_input.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
    assert(builtin_alias_input.arguments[0].input_type_name_length ==
           std::strlen("Batch<int>"));
    assert(std::memcmp(builtin_alias_input.arguments[0].input_type_name, "Batch<int>",
                       builtin_alias_input.arguments[0].input_type_name_length) == 0);
    assert(builtin_alias_input.arguments[0].canonical_input_type_name_length ==
           std::strlen("[int]"));
    assert(std::memcmp(builtin_alias_input.arguments[0].canonical_input_type_name, "[int]",
                       builtin_alias_input.arguments[0].canonical_input_type_name_length) == 0);
    vj_workflow_ir_destroy(builtin_alias_workflow);

    ASTProgram* imported_generic_alias_program = parse(arena,
        "import { ImportedEnvelopeAlias as EnvelopeAlias } "
        "from \"./importedGenericAliasSchema\";\n"
        "struct Order { id: int }\n"
        "activity normalizeEnvelope(value: EnvelopeAlias<Order>) "
        "-> EnvelopeAlias<Order> effect external;\n"
        "func release() {\n"
        "  input payload: EnvelopeAlias<Order>\n"
        "  map item in records as normalized:\n"
        "    normalizeEnvelope(payload)\n"
        "}\n");
    TypeContext* imported_generic_alias_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(imported_generic_alias_types != nullptr &&
           type_context_init(imported_generic_alias_types, arena));
    SemanticAnalyzer* imported_generic_alias_analyzer =
        semantic_analyzer_create(nullptr, imported_generic_alias_types, arena);
    assert(imported_generic_alias_analyzer != nullptr &&
           semantic_register_builtins(imported_generic_alias_analyzer));
    imported_generic_alias_analyzer->source_path =
        "tests/workflow/workflowImportedGenericAliasSchemaActivity.vj";
    assert(semantic_analyze(imported_generic_alias_analyzer,
                            imported_generic_alias_program) &&
           !imported_generic_alias_analyzer->has_errors);
    const VjWorkflowCompileContext imported_generic_alias_context{
        static_cast<VJModuleLoader*>(imported_generic_alias_analyzer->module_loader),
        imported_generic_alias_analyzer->source_path};
    VjWorkflowCompileResult imported_generic_alias_result{};
    VjWorkflowIr* imported_generic_alias_workflow =
        vj_workflow_compile_program_with_context(
            imported_generic_alias_program, "release", 7,
            &imported_generic_alias_context, &imported_generic_alias_result);
    assert(imported_generic_alias_workflow != nullptr &&
           imported_generic_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(imported_generic_alias_workflow) == 2);
    VjWorkflowSchemaSpec imported_alias_schema{};
    assert(vj_workflow_ir_find_schema(imported_generic_alias_workflow,
                                      "ImportedEnvelope<Order>",
                                      std::strlen("ImportedEnvelope<Order>"),
                                      &imported_alias_schema) == VJ_WORKFLOW_IR_OK &&
           imported_alias_schema.field_count == 2 &&
           imported_alias_schema.fields[0].type_name_length ==
               std::strlen("Order") &&
           imported_alias_schema.fields[1].type_name_length ==
               std::strlen("[Order]"));
    vj_workflow_ir_destroy(imported_generic_alias_workflow);
    semantic_analyzer_destroy(imported_generic_alias_analyzer);

    ASTProgram* namespace_generic_alias_program = parse(arena,
        "import aliases from \"./importedGenericAliasSchema\";\n"
        "struct Order { id: int }\n"
        "func release() {\n"
        "  input payload: aliases.ImportedEnvelopeAlias<Order>\n"
        "}\n");
    TypeContext* namespace_generic_alias_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(namespace_generic_alias_types != nullptr &&
           type_context_init(namespace_generic_alias_types, arena));
    SemanticAnalyzer* namespace_generic_alias_analyzer =
        semantic_analyzer_create(nullptr, namespace_generic_alias_types, arena);
    assert(namespace_generic_alias_analyzer != nullptr &&
           semantic_register_builtins(namespace_generic_alias_analyzer));
    namespace_generic_alias_analyzer->source_path =
        "tests/workflow/workflowImportedGenericAliasSchemaActivity.vj";
    assert(semantic_analyze(namespace_generic_alias_analyzer,
                            namespace_generic_alias_program) &&
           !namespace_generic_alias_analyzer->has_errors);
    const VjWorkflowCompileContext namespace_generic_alias_context{
        static_cast<VJModuleLoader*>(namespace_generic_alias_analyzer->module_loader),
        namespace_generic_alias_analyzer->source_path};
    VjWorkflowCompileResult namespace_generic_alias_result{};
    VjWorkflowIr* namespace_generic_alias_workflow =
        vj_workflow_compile_program_with_context(
            namespace_generic_alias_program, "release", 7,
            &namespace_generic_alias_context, &namespace_generic_alias_result);
    assert(namespace_generic_alias_workflow != nullptr &&
           namespace_generic_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(namespace_generic_alias_workflow) == 2);
    VjWorkflowSchemaSpec namespace_alias_schema{};
    assert(vj_workflow_ir_find_schema(
               namespace_generic_alias_workflow,
               "ImportedEnvelope<Order>",
               std::strlen("ImportedEnvelope<Order>"),
               &namespace_alias_schema) == VJ_WORKFLOW_IR_OK &&
           namespace_alias_schema.field_count == 2);
    vj_workflow_ir_destroy(namespace_generic_alias_workflow);
    semantic_analyzer_destroy(namespace_generic_alias_analyzer);

    ASTProgram* reexported_generic_alias_program = parse(arena,
        "import { BoxAlias } from \"../misc/genericAliasReexportModule\";\n"
        "func release() { input payload: BoxAlias<int> }\n");
    TypeContext* reexported_generic_alias_types =
        static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(reexported_generic_alias_types != nullptr &&
           type_context_init(reexported_generic_alias_types, arena));
    SemanticAnalyzer* reexported_generic_alias_analyzer =
        semantic_analyzer_create(nullptr, reexported_generic_alias_types, arena);
    assert(reexported_generic_alias_analyzer != nullptr &&
           semantic_register_builtins(reexported_generic_alias_analyzer));
    reexported_generic_alias_analyzer->source_path =
        "tests/workflow/workflowReexportedGenericAliasSchema.vj";
    assert(semantic_analyze(reexported_generic_alias_analyzer,
                            reexported_generic_alias_program) &&
           !reexported_generic_alias_analyzer->has_errors);
    const VjWorkflowCompileContext reexported_generic_alias_context{
        static_cast<VJModuleLoader*>(reexported_generic_alias_analyzer->module_loader),
        reexported_generic_alias_analyzer->source_path};
    VjWorkflowCompileResult reexported_generic_alias_result{};
    VjWorkflowIr* reexported_generic_alias_workflow =
        vj_workflow_compile_program_with_context(
            reexported_generic_alias_program, "release", 7,
            &reexported_generic_alias_context, &reexported_generic_alias_result);
    assert(reexported_generic_alias_workflow != nullptr &&
           reexported_generic_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(reexported_generic_alias_workflow) == 1);
    VjWorkflowSchemaSpec reexported_alias_schema{};
    assert(vj_workflow_ir_find_schema(reexported_generic_alias_workflow,
                                      "Box<int>",
                                      std::strlen("Box<int>"),
                                      &reexported_alias_schema) == VJ_WORKFLOW_IR_OK &&
           reexported_alias_schema.field_count == 1 &&
           reexported_alias_schema.fields[0].type_name_length ==
               std::strlen("int"));
    vj_workflow_ir_destroy(reexported_generic_alias_workflow);
    semantic_analyzer_destroy(reexported_generic_alias_analyzer);

    ASTProgram* recursive_generic_alias_program = parse(arena,
        "type RecursiveAlias<T> = RecursiveAlias<T>;\n"
        "func release() { input payload: RecursiveAlias<int> }\n");
    VjWorkflowCompileResult recursive_generic_alias_result{};
    VjWorkflowIr* recursive_generic_alias_workflow = vj_workflow_compile_program(
        recursive_generic_alias_program, "release", 7,
        &recursive_generic_alias_result);
    assert(recursive_generic_alias_workflow == nullptr &&
           recursive_generic_alias_result.error ==
               VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS);

    ASTProgram* fixed_array_alias_program = parse(arena,
        "type FixedBatch<T> = [T; 4];\n"
        "activity consumeFixed(value: FixedBatch<int>) effect local {}\n"
        "func release() {\n"
        "  input payload: FixedBatch<int>\n"
        "  consumeFixed(payload)\n"
        "}\n");
    assert(analyze(arena, fixed_array_alias_program));
    VjWorkflowCompileResult fixed_array_alias_result{};
    VjWorkflowIr* fixed_array_alias_workflow = vj_workflow_compile_program(
        fixed_array_alias_program, "release", 7, &fixed_array_alias_result);
    assert(fixed_array_alias_workflow != nullptr &&
           fixed_array_alias_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(fixed_array_alias_workflow) == 0);
    VjWorkflowOperationSpec fixed_array_alias_operation{};
    const VjWorkflowOperationId fixed_array_alias_operation_id =
        vj_workflow_ir_block_operation_at(fixed_array_alias_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(
               fixed_array_alias_workflow, fixed_array_alias_operation_id,
               &fixed_array_alias_operation) == VJ_WORKFLOW_IR_OK &&
           fixed_array_alias_operation.argument_count == 1 &&
           fixed_array_alias_operation.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_INPUT &&
           fixed_array_alias_operation.arguments[0].input_type_name_length ==
               std::strlen("FixedBatch<int>") &&
           std::memcmp(
               fixed_array_alias_operation.arguments[0].input_type_name,
               "FixedBatch<int>",
               fixed_array_alias_operation.arguments[0].input_type_name_length) == 0);
    vj_workflow_ir_destroy(fixed_array_alias_workflow);

    ASTProgram* nested_generic_program = parse(arena,
        "struct Pair<A, B = string> { first: A; second: B; }\n"
        "struct Envelope<T> { value: T; }\n"
        "func release() {\n"
        "  input payload: Envelope<Pair<int>>\n"
        "}\n");
    assert(analyze(arena, nested_generic_program));
    VjWorkflowCompileResult nested_generic_result{};
    VjWorkflowIr* nested_generic_workflow = vj_workflow_compile_program(
        nested_generic_program, "release", 7, &nested_generic_result);
    assert(nested_generic_workflow != nullptr &&
           nested_generic_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(nested_generic_workflow) == 2);
    VjWorkflowSchemaSpec nested_envelope_schema{};
    assert(vj_workflow_ir_find_schema(nested_generic_workflow,
                                      "Envelope<Pair<int>>",
                                      std::strlen("Envelope<Pair<int>>"),
                                      &nested_envelope_schema) == VJ_WORKFLOW_IR_OK &&
           nested_envelope_schema.field_count == 1 &&
           nested_envelope_schema.fields[0].type_name_length ==
               std::strlen("Pair<int>") &&
           std::memcmp(nested_envelope_schema.fields[0].type_name, "Pair<int>",
                       nested_envelope_schema.fields[0].type_name_length) == 0);
    VjWorkflowSchemaSpec defaulted_pair_schema{};
    assert(vj_workflow_ir_find_schema(nested_generic_workflow, "Pair<int>",
                                      std::strlen("Pair<int>"),
                                      &defaulted_pair_schema) == VJ_WORKFLOW_IR_OK &&
           defaulted_pair_schema.field_count == 2 &&
           defaulted_pair_schema.fields[0].type_name_length == std::strlen("int") &&
           defaulted_pair_schema.fields[1].type_name_length == std::strlen("string"));
    vj_workflow_ir_destroy(nested_generic_workflow);

    ASTProgram* distinct_generic_program = parse(arena,
        "struct Envelope<T> { value: T }\n"
        "func release() {\n"
        "  input integerPayload: Envelope<int>\n"
        "  input stringPayload: Envelope<string>\n"
        "}\n");
    assert(analyze(arena, distinct_generic_program));
    VjWorkflowCompileResult distinct_generic_result{};
    VjWorkflowIr* distinct_generic_workflow = vj_workflow_compile_program(
        distinct_generic_program, "release", 7, &distinct_generic_result);
    assert(distinct_generic_workflow != nullptr &&
           distinct_generic_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(distinct_generic_workflow) == 2);
    VjWorkflowSchemaSpec integer_envelope{};
    VjWorkflowSchemaSpec string_envelope{};
    assert(vj_workflow_ir_find_schema(distinct_generic_workflow, "Envelope<int>",
                                      std::strlen("Envelope<int>"),
                                      &integer_envelope) == VJ_WORKFLOW_IR_OK &&
           vj_workflow_ir_find_schema(distinct_generic_workflow, "Envelope<string>",
                                      std::strlen("Envelope<string>"),
                                      &string_envelope) == VJ_WORKFLOW_IR_OK &&
           integer_envelope.fields[0].type_name_length == std::strlen("int") &&
           string_envelope.fields[0].type_name_length == std::strlen("string"));
    vj_workflow_ir_destroy(distinct_generic_workflow);

    ASTProgram* fixed_generic_schema_program = parse(arena,
        "struct Envelope<T> { value: T }\n"
        "func release() {\n"
        "  input payload: Envelope<[int; 4]>\n"
        "}\n");
    assert(analyze(arena, fixed_generic_schema_program));
    VjWorkflowCompileResult fixed_generic_schema_result{};
    VjWorkflowIr* fixed_generic_schema_workflow = vj_workflow_compile_program(
        fixed_generic_schema_program, "release", 7, &fixed_generic_schema_result);
    assert(fixed_generic_schema_workflow != nullptr &&
           fixed_generic_schema_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(fixed_generic_schema_workflow) == 1);
    VjWorkflowSchemaSpec fixed_envelope_schema{};
    assert(vj_workflow_ir_find_schema(
               fixed_generic_schema_workflow, "Envelope<[int;4]>",
               std::strlen("Envelope<[int;4]>"), &fixed_envelope_schema) ==
               VJ_WORKFLOW_IR_OK &&
           fixed_envelope_schema.field_count == 1 &&
           fixed_envelope_schema.fields[0].type_name_length ==
               std::strlen("[int;4]") &&
           std::memcmp(fixed_envelope_schema.fields[0].type_name, "[int;4]",
                       fixed_envelope_schema.fields[0].type_name_length) == 0);
    vj_workflow_ir_destroy(fixed_generic_schema_workflow);

    ASTProgram* recursive_schema_program = parse(arena,
        "struct Left { right: Right }\n"
        "struct Right { left: Left }\n"
        "func release() {\n"
        "  input value: Left\n"
        "}\n");
    assert(analyze(arena, recursive_schema_program));
    VjWorkflowCompileResult recursive_schema_result{};
    VjWorkflowIr* recursive_schema_workflow = vj_workflow_compile_program(
        recursive_schema_program, "release", 7, &recursive_schema_result);
    assert(recursive_schema_workflow == nullptr &&
           recursive_schema_result.error == VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS);

    ASTProgram* productive_recursive_schema_program = parse(arena,
        "struct Tree { value: int, children: [Tree] }\n"
        "func release() {\n"
        "  input value: Tree\n"
        "}\n");
    assert(analyze(arena, productive_recursive_schema_program));
    VjWorkflowCompileResult productive_recursive_schema_result{};
    VjWorkflowIr* productive_recursive_schema_workflow = vj_workflow_compile_program(
        productive_recursive_schema_program, "release", 7,
        &productive_recursive_schema_result);
    assert(productive_recursive_schema_workflow != nullptr &&
           productive_recursive_schema_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(productive_recursive_schema_workflow) == 1);
    VjWorkflowSchemaSpec tree_schema{};
    assert(vj_workflow_ir_find_schema(productive_recursive_schema_workflow, "Tree", 4,
                                      &tree_schema) == VJ_WORKFLOW_IR_OK &&
           tree_schema.field_count == 2 &&
           tree_schema.fields[1].type_name_length == std::strlen("[Tree]") &&
           std::memcmp(tree_schema.fields[1].type_name, "[Tree]",
                       tree_schema.fields[1].type_name_length) == 0 &&
           vj_workflow_ir_validate(productive_recursive_schema_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(productive_recursive_schema_workflow);

    ASTProgram* productive_mutual_schema_program = parse(arena,
        "struct Branch { leaves: [Leaf] }\n"
        "struct Leaf { branch: Branch }\n"
        "func release() {\n"
        "  input value: Branch\n"
        "}\n");
    assert(analyze(arena, productive_mutual_schema_program));
    VjWorkflowCompileResult productive_mutual_schema_result{};
    VjWorkflowIr* productive_mutual_schema_workflow = vj_workflow_compile_program(
        productive_mutual_schema_program, "release", 7,
        &productive_mutual_schema_result);
    assert(productive_mutual_schema_workflow != nullptr &&
           productive_mutual_schema_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(productive_mutual_schema_workflow) == 2 &&
           vj_workflow_ir_validate(productive_mutual_schema_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(productive_mutual_schema_workflow);

    ASTProgram* productive_generic_recursive_program = parse(arena,
        "struct Tree<T> { value: T, children: [Tree<T>] }\n"
        "func release() {\n"
        "  input value: Tree<int>\n"
        "}\n");
    assert(analyze(arena, productive_generic_recursive_program));
    VjWorkflowCompileResult productive_generic_recursive_result{};
    VjWorkflowIr* productive_generic_recursive_workflow = vj_workflow_compile_program(
        productive_generic_recursive_program, "release", 7,
        &productive_generic_recursive_result);
    assert(productive_generic_recursive_workflow != nullptr &&
           productive_generic_recursive_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(productive_generic_recursive_workflow) == 1);
    VjWorkflowSchemaSpec generic_tree_schema{};
    assert(vj_workflow_ir_find_schema(productive_generic_recursive_workflow,
                                      "Tree<int>", std::strlen("Tree<int>"),
                                      &generic_tree_schema) == VJ_WORKFLOW_IR_OK &&
           generic_tree_schema.field_count == 2 &&
           generic_tree_schema.fields[1].type_name_length ==
               std::strlen("[Tree<int>]") &&
           std::memcmp(generic_tree_schema.fields[1].type_name, "[Tree<int>]",
                       generic_tree_schema.fields[1].type_name_length) == 0);
    vj_workflow_ir_destroy(productive_generic_recursive_workflow);

    ASTProgram* aliased_recursive_program = parse(arena,
        "struct Tree { value: int, children: [Tree] }\n"
        "type Forest = Tree;\n"
        "func release() {\n"
        "  input value: Forest\n"
        "}\n");
    assert(analyze(arena, aliased_recursive_program));
    VjWorkflowCompileResult aliased_recursive_result{};
    VjWorkflowIr* aliased_recursive_workflow = vj_workflow_compile_program(
        aliased_recursive_program, "release", 7, &aliased_recursive_result);
    assert(aliased_recursive_workflow != nullptr &&
           aliased_recursive_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(aliased_recursive_workflow) == 1);
    VjWorkflowSchemaSpec forest_schema{};
    assert(vj_workflow_ir_find_schema(aliased_recursive_workflow, "Forest", 6,
                                      &forest_schema) == VJ_WORKFLOW_IR_OK &&
           forest_schema.field_count == 2 &&
           forest_schema.fields[1].type_name_length == std::strlen("[Forest]") &&
           std::memcmp(forest_schema.fields[1].type_name, "[Forest]",
                       forest_schema.fields[1].type_name_length) == 0);
    vj_workflow_ir_destroy(aliased_recursive_workflow);

    ASTProgram* expanding_generic_recursive_program = parse(arena,
        "struct Expanding<T> { children: [Expanding<[T]>] }\n"
        "func release() {\n"
        "  input value: Expanding<int>\n"
        "}\n");
    assert(analyze(arena, expanding_generic_recursive_program));
    VjWorkflowCompileResult expanding_generic_recursive_result{};
    VjWorkflowIr* expanding_generic_recursive_workflow = vj_workflow_compile_program(
        expanding_generic_recursive_program, "release", 7,
        &expanding_generic_recursive_result);
    assert(expanding_generic_recursive_workflow == nullptr &&
           expanding_generic_recursive_result.error ==
               VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS);

    ASTProgram* output_program = parse(arena,
        "func release() {\n"
        "  output result from 7;\n"
        "}\n");
    assert(output_program->decl_count == 1);
    const ASTFuncDecl& output_function = output_program->declarations[0]->as.func;
    assert(output_function.body != nullptr && output_function.body->as.block.count == 1);
    const ASTStmt* output_statement = output_function.body->as.block.statements[0];
    assert(output_statement != nullptr && output_statement->type == STMT_RETURN);
    assert(output_statement->as.return_stmt.is_workflow_output);
    assert(output_statement->as.return_stmt.workflow_output_name_length == std::strlen("result") &&
           std::memcmp(output_statement->as.return_stmt.workflow_output_name, "result",
                       output_statement->as.return_stmt.workflow_output_name_length) == 0);
    assert(output_statement->as.return_stmt.value != nullptr &&
           output_statement->as.return_stmt.value->type == EXPR_INTEGER &&
           output_statement->as.return_stmt.value->as.integer_lit.value == 7);
    assert(analyze(arena, output_program));
    VjWorkflowCompileResult output_result{};
    VjWorkflowIr* output_workflow = vj_workflow_compile_program(
        output_program, "release", 7, &output_result);
    assert(output_workflow != nullptr && output_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(output_workflow, 1) == 1);
    const VjWorkflowOperationId output_id =
        vj_workflow_ir_block_operation_at(output_workflow, 1, 0);
    VjWorkflowOperationSpec output_operation{};
    assert(vj_workflow_ir_get_operation_spec(output_workflow, output_id, &output_operation) ==
           VJ_WORKFLOW_IR_OK);
    assert(output_operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT);
    assert(output_operation.binding_length == std::strlen("result") &&
           std::memcmp(output_operation.binding, "result", output_operation.binding_length) == 0);
    assert(output_operation.argument_count == 1 &&
           output_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           output_operation.arguments[0].integer_value == 7);
    vj_workflow_ir_destroy(output_workflow);

    ASTProgram* publish_program = parse(arena,
        "func release() {\n"
        "  input orderId: int\n"
        "  publish orderId as published\n"
        "}\n");
    assert(analyze(arena, publish_program));
    const ASTStmt* publish_statement =
        publish_program->declarations[0]->as.func.body->as.block.statements[1];
    assert(publish_statement != nullptr && publish_statement->type == STMT_RETURN &&
           publish_statement->as.return_stmt.is_workflow_publish &&
           publish_statement->as.return_stmt.workflow_publish_name_length ==
               std::strlen("published"));
    VjWorkflowCompileResult publish_result{};
    VjWorkflowIr* publish_workflow = vj_workflow_compile_program(
        publish_program, "release", 7, &publish_result);
    assert(publish_workflow != nullptr && publish_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId publish_id =
        vj_workflow_ir_block_operation_at(publish_workflow, 1, 0);
    VjWorkflowOperationSpec publish_operation{};
    assert(vj_workflow_ir_get_operation_spec(publish_workflow, publish_id, &publish_operation) ==
           VJ_WORKFLOW_IR_OK);
    assert(publish_operation.kind == VJ_WORKFLOW_OPERATION_PUBLISH &&
           publish_operation.binding_length == std::strlen("published") &&
           publish_operation.argument_count == 1 &&
           publish_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
    vj_workflow_ir_destroy(publish_workflow);

    ASTProgram* artifact_program = parse(arena,
        "func release() {\n"
        "  input orderId: int\n"
        "  artifact packaged from orderId\n"
        "}\n");
    assert(analyze(arena, artifact_program));
    const ASTStmt* artifact_statement =
        artifact_program->declarations[0]->as.func.body->as.block.statements[1];
    assert(artifact_statement != nullptr && artifact_statement->type == STMT_RETURN &&
           artifact_statement->as.return_stmt.is_workflow_artifact &&
           artifact_statement->as.return_stmt.workflow_artifact_name_length ==
               std::strlen("packaged"));
    VjWorkflowCompileResult artifact_compile_result{};
    VjWorkflowIr* artifact_workflow = vj_workflow_compile_program(
        artifact_program, "release", 7, &artifact_compile_result);
    assert(artifact_workflow != nullptr && artifact_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId artifact_id =
        vj_workflow_ir_block_operation_at(artifact_workflow, 1, 0);
    VjWorkflowOperationSpec artifact_operation{};
    assert(vj_workflow_ir_get_operation_spec(artifact_workflow, artifact_id,
                                              &artifact_operation) == VJ_WORKFLOW_IR_OK);
    assert(artifact_operation.kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           artifact_operation.binding_length == std::strlen("packaged") &&
           artifact_operation.argument_count == 1 &&
           artifact_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
    vj_workflow_ir_destroy(artifact_workflow);

    ASTProgram* object_artifact_program = parse(arena,
        "func release() {\n"
        "  artifact packaged from {orderId: 41, tags: [true, null]}\n"
        "}\n");
    assert(analyze(arena, object_artifact_program));
    VjWorkflowCompileResult object_artifact_compile_result{};
    VjWorkflowIr* object_artifact_workflow = vj_workflow_compile_program(
        object_artifact_program, "release", 7, &object_artifact_compile_result);
    assert(object_artifact_workflow != nullptr &&
           object_artifact_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId object_artifact_id =
        vj_workflow_ir_block_operation_at(object_artifact_workflow, 1, 0);
    VjWorkflowOperationSpec object_artifact_operation{};
    assert(vj_workflow_ir_get_operation_spec(object_artifact_workflow, object_artifact_id,
                                              &object_artifact_operation) == VJ_WORKFLOW_IR_OK);
    assert(object_artifact_operation.kind == VJ_WORKFLOW_OPERATION_ARTIFACT &&
           object_artifact_operation.argument_count == 1 &&
           object_artifact_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           object_artifact_operation.arguments[0].string_length ==
               std::strlen("{\"orderId\":41,\"tags\":[true,null]}"));
    assert(std::memcmp(object_artifact_operation.arguments[0].string_value,
                       "{\"orderId\":41,\"tags\":[true,null]}",
                       object_artifact_operation.arguments[0].string_length) == 0);
    vj_workflow_ir_destroy(object_artifact_workflow);

    ASTProgram* object_input_sink_program = parse(arena,
        "func release() {\n"
        "  input payload: object\n"
        "  output result from payload\n"
        "  publish payload as published\n"
        "}\n");
    assert(analyze(arena, object_input_sink_program));
    VjWorkflowCompileResult object_input_sink_compile_result{};
    VjWorkflowIr* object_input_sink_workflow = vj_workflow_compile_program(
        object_input_sink_program, "release", 7, &object_input_sink_compile_result);
    assert(object_input_sink_workflow != nullptr &&
           object_input_sink_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(object_input_sink_workflow, 1) == 2);
    for (size_t index = 0; index < 2; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(object_input_sink_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(object_input_sink_workflow, operation_id,
                                                  &operation) == VJ_WORKFLOW_IR_OK);
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
               operation.arguments[0].string_length == std::strlen("payload") &&
               std::memcmp(operation.arguments[0].string_value, "payload",
                           operation.arguments[0].string_length) == 0 &&
               operation.arguments[0].input_type_name_length == std::strlen("object") &&
               std::memcmp(operation.arguments[0].input_type_name, "object",
                           operation.arguments[0].input_type_name_length) == 0);
    }
    vj_workflow_ir_destroy(object_input_sink_workflow);

    ASTProgram* dynamic_object_member_program = parse(arena,
        "activity consumeAny(value: any) effect local {}\n"
        "func release() {\n"
        "  input payload: object\n"
        "  consumeAny(payload.customer)\n"
        "  output customer from payload.customer\n"
        "  publish payload.profile as profile\n"
        "}\n");
    assert(analyze(arena, dynamic_object_member_program));
    VjWorkflowCompileResult dynamic_object_member_compile_result{};
    VjWorkflowIr* dynamic_object_member_workflow = vj_workflow_compile_program(
        dynamic_object_member_program, "release", 7, &dynamic_object_member_compile_result);
    assert(dynamic_object_member_workflow != nullptr &&
           dynamic_object_member_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_object_member_workflow, 1) == 3);
    const char* dynamic_member_names[] = {"customer", "customer", "profile"};
    const VjWorkflowOperationKind dynamic_member_kinds[] = {
        VJ_WORKFLOW_OPERATION_TASK, VJ_WORKFLOW_OPERATION_OUTPUT,
        VJ_WORKFLOW_OPERATION_PUBLISH};
    for (size_t index = 0; index < 3; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(dynamic_object_member_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(dynamic_object_member_workflow, operation_id,
                                                  &operation) == VJ_WORKFLOW_IR_OK &&
               operation.kind == dynamic_member_kinds[index] && operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT &&
               operation.arguments[0].string_length == std::strlen("payload") &&
               std::memcmp(operation.arguments[0].string_value, "payload",
                           operation.arguments[0].string_length) == 0 &&
               operation.arguments[0].input_type_name_length == std::strlen("object") &&
               std::memcmp(operation.arguments[0].input_type_name, "object",
                           operation.arguments[0].input_type_name_length) == 0 &&
               operation.arguments[0].member_path_length ==
                   std::strlen(dynamic_member_names[index]) &&
               std::memcmp(operation.arguments[0].member_path, dynamic_member_names[index],
                           operation.arguments[0].member_path_length) == 0 &&
               operation.arguments[0].member_type_name_length == std::strlen("any") &&
               std::memcmp(operation.arguments[0].member_type_name, "any",
                           operation.arguments[0].member_type_name_length) == 0);
    }
    assert(vj_workflow_ir_validate(dynamic_object_member_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_member_workflow);

    ASTProgram* invalid_dynamic_object_member_program = parse(arena,
        "struct Payload { customer: int }\n"
        "func release() {\n"
        "  input payload: Payload\n"
        "  output customer from payload.missing\n"
        "}\n");
    assert(!analyze(arena, invalid_dynamic_object_member_program));

    ASTProgram* dynamic_object_key_program = parse(arena,
        "activity consumeAny(value: any) effect local {}\n"
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  consumeAny(payload[field])\n"
        "  output selected from payload[field]\n"
        "  publish payload[field] as published\n"
        "}\n");
    assert(analyze(arena, dynamic_object_key_program));
    VjWorkflowCompileResult dynamic_object_key_compile_result{};
    VjWorkflowIr* dynamic_object_key_workflow = vj_workflow_compile_program(
        dynamic_object_key_program, "release", 7, &dynamic_object_key_compile_result);
    assert(dynamic_object_key_workflow != nullptr &&
           dynamic_object_key_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_object_key_workflow, 1) == 3);
    for (size_t index = 0; index < 3; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(dynamic_object_key_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(dynamic_object_key_workflow, operation_id,
                                                  &operation) == VJ_WORKFLOW_IR_OK);
        expect_dynamic_input(operation.arguments[0], {
            {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        });
    }
    assert(vj_workflow_ir_validate(dynamic_object_key_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_key_workflow);

    ASTProgram* invalid_dynamic_object_key_program = parse(arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: int\n"
        "  output selected from payload[field]\n"
        "}\n");
    assert(analyze(arena, invalid_dynamic_object_key_program));
    VjWorkflowCompileResult invalid_dynamic_object_key_compile_result{};
    VjWorkflowIr* invalid_dynamic_object_key_workflow = vj_workflow_compile_program(
        invalid_dynamic_object_key_program, "release", 7,
        &invalid_dynamic_object_key_compile_result);
    assert(invalid_dynamic_object_key_workflow == nullptr &&
           invalid_dynamic_object_key_compile_result.error != VJ_WORKFLOW_COMPILE_OK);

    ASTProgram* dynamic_object_key_suffix_program = parse(arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  output selected from payload[field].value\n"
        "  output selectedNested from payload.envelope[field].value\n"
        "}\n");
    assert(analyze(arena, dynamic_object_key_suffix_program));
    VjWorkflowCompileResult dynamic_object_key_suffix_compile_result{};
    VjWorkflowIr* dynamic_object_key_suffix_workflow = vj_workflow_compile_program(
        dynamic_object_key_suffix_program, "release", 7,
        &dynamic_object_key_suffix_compile_result);
    assert(dynamic_object_key_suffix_workflow != nullptr &&
           dynamic_object_key_suffix_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_object_key_suffix_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_object_key_suffix_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_suffix_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_key_suffix_workflow, 1, 0),
               &dynamic_object_key_suffix_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_suffix_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
    }, nullptr, "value");
    assert(std::string(dynamic_object_key_suffix_output.arguments[0].member_type_name,
                       dynamic_object_key_suffix_output.arguments[0].member_type_name_length) ==
               "any" &&
           vj_workflow_ir_validate(dynamic_object_key_suffix_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    VjWorkflowOperationSpec dynamic_object_key_suffix_nested_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_suffix_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_key_suffix_workflow, 1, 1),
               &dynamic_object_key_suffix_nested_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_suffix_nested_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
    }, "envelope", "value");
    vj_workflow_ir_destroy(dynamic_object_key_suffix_workflow);

    ASTProgram* dynamic_object_key_index_suffix_input_program = parse(arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  input other: int\n"
        "  output selected from payload[field].values[position].rows[other]\n"
        "}\n");
    assert(analyze(arena, dynamic_object_key_index_suffix_input_program));
    VjWorkflowCompileResult dynamic_object_key_index_suffix_compile_result{};
    VjWorkflowIr* dynamic_object_key_index_suffix_input_workflow = vj_workflow_compile_program(
        dynamic_object_key_index_suffix_input_program, "release", 7,
        &dynamic_object_key_index_suffix_compile_result);
    assert(dynamic_object_key_index_suffix_input_workflow != nullptr &&
           dynamic_object_key_index_suffix_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_key_index_suffix_input_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_index_suffix_input_workflow,
               vj_workflow_ir_block_operation_at(
                   dynamic_object_key_index_suffix_input_workflow, 1, 0),
               &dynamic_object_key_index_suffix_input_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_index_suffix_input_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "values"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "other", "rows"},
    }, nullptr, nullptr);
    vj_workflow_ir_destroy(dynamic_object_key_index_suffix_input_workflow);

    Arena* dynamic_object_index_key_arena = arena_create(64 * 1024);
    assert(dynamic_object_index_key_arena != nullptr);
    ASTProgram* dynamic_object_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  output selected from payload.history[position].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_index_key_program));
    VjWorkflowCompileResult dynamic_object_index_key_compile{};
    VjWorkflowIr* dynamic_object_index_key_workflow = vj_workflow_compile_program(
        dynamic_object_index_key_program, "release", 7, &dynamic_object_index_key_compile);
    assert(dynamic_object_index_key_workflow != nullptr &&
           dynamic_object_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_object_index_key_workflow, 1) == 1);
    VjWorkflowOperationSpec dynamic_object_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_index_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_index_key_workflow, 1, 0),
               &dynamic_object_index_key_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_index_key_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
    }, "history", "value");
    assert(std::string(dynamic_object_index_key_output.arguments[0].member_type_name,
                       dynamic_object_index_key_output.arguments[0].member_type_name_length) ==
               "any" &&
           vj_workflow_ir_validate(dynamic_object_index_key_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_index_key_workflow);

    ASTProgram* dynamic_object_triple_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  output selected from payload.deepHistory[position].items[layer].rows[column].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_triple_index_key_program));
    VjWorkflowCompileResult dynamic_object_triple_index_key_compile{};
    VjWorkflowIr* dynamic_object_triple_index_key_workflow = vj_workflow_compile_program(
        dynamic_object_triple_index_key_program, "release", 7,
        &dynamic_object_triple_index_key_compile);
    assert(dynamic_object_triple_index_key_workflow != nullptr &&
           dynamic_object_triple_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_triple_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_triple_index_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_triple_index_key_workflow, 1, 0),
               &dynamic_object_triple_index_key_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_triple_index_key_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", "rows"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
    }, "deepHistory", "value");
    assert(vj_workflow_ir_validate(dynamic_object_triple_index_key_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_triple_index_key_workflow);

    ASTProgram* dynamic_object_quad_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  input page: int\n"
        "  output selected from payload.deepHistory[position].items[layer].rows[column].pages[page].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_quad_index_key_program));
    VjWorkflowCompileResult dynamic_object_quad_index_key_compile{};
    VjWorkflowIr* dynamic_object_quad_index_key_workflow = vj_workflow_compile_program(
        dynamic_object_quad_index_key_program, "release", 7,
        &dynamic_object_quad_index_key_compile);
    assert(dynamic_object_quad_index_key_workflow != nullptr &&
           dynamic_object_quad_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_quad_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_quad_index_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_quad_index_key_workflow, 1, 0),
               &dynamic_object_quad_index_key_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_quad_index_key_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", "rows"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "page", "pages"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
    }, "deepHistory", "value");
    assert(vj_workflow_ir_validate(dynamic_object_quad_index_key_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_quad_index_key_workflow);

    ASTProgram* dynamic_object_penta_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  input page: int\n"
        "  input tier: int\n"
        "  input rank: int\n"
        "  input level: int\n"
        "  input band: int\n"
        "  input strand: int\n"
        "  output selected from payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_penta_index_key_program));
    VjWorkflowCompileResult dynamic_object_penta_index_key_compile{};
    VjWorkflowIr* dynamic_object_penta_index_key_workflow = vj_workflow_compile_program(
        dynamic_object_penta_index_key_program, "release", 7,
        &dynamic_object_penta_index_key_compile);
    assert(dynamic_object_penta_index_key_workflow != nullptr &&
           dynamic_object_penta_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_penta_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_penta_index_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_penta_index_key_workflow, 1, 0),
               &dynamic_object_penta_index_key_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_penta_index_key_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", "rows"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "page", "pages"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "tier", "tiers"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "rank", "ranks"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "level", "levels"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "band", "bands"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "strand", "strands"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
    }, "deepHistory", "value");
    assert(vj_workflow_ir_validate(dynamic_object_penta_index_key_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_penta_index_key_workflow);

    ASTProgram* dynamic_object_deca_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  input page: int\n"
        "  input tier: int\n"
        "  input rank: int\n"
        "  input level: int\n"
        "  input band: int\n"
        "  input strand: int\n"
        "  input depth: int\n"
        "  input height: int\n"
        "  input width: int\n"
        "  input length: int\n"
        "  input depthTwo: int\n"
        "  input depthThree: int\n"
        "  input depthFour: int\n"
        "  input depthFive: int\n"
        "  input depthSix: int\n"
        "  input depthSeven: int\n"
        "  input depthEight: int\n"
        "  input depthNine: int\n"
        "  input depthTen: int\n"
        "  input depthEleven: int\n"
        "  input depthTwelve: int\n"
        "  input depthThirteen: int\n"
        "  input depthFourteen: int\n"
        "  input depthFifteen: int\n"
        "  input depthSixteen: int\n"
        "  input depthSeventeen: int\n"
        "  input depthEighteen: int\n"
        "  input depthNineteen: int\n"
        "  input depthTwenty: int\n"
        "  input depthTwentyOne: int\n"
        "  input depthTwentyTwo: int\n"
        "  input depthTwentyThree: int\n"
        "  input depthTwentyFour: int\n"
        "  input depthTwentyFive: int\n"
        "  input depthTwentySix: int\n"
        "  input depthTwentySeven: int\n"
        "  input depthTwentyEight: int\n"
        "  input depthTwentyNine: int\n"
        "  input depthThirty: int\n"
        "  input depthThirtyOne: int\n"
        "  input depthThirtyTwo: int\n"
        "  output selected from payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand].widths[width].lengths[length].depthTwos[depthTwo].depthThrees[depthThree].depthFours[depthFour].depthFives[depthFive].depthSixes[depthSix].depthSevens[depthSeven].depthEights[depthEight].depthNines[depthNine].depthTens[depthTen].depthElevens[depthEleven].depthTwelves[depthTwelve].depthThirteens[depthThirteen].depthFourteens[depthFourteen].depthFifteens[depthFifteen].depthSixteens[depthSixteen].depthSeventeens[depthSeventeen].depthEighteens[depthEighteen].depthNineteens[depthNineteen].depthTwenties[depthTwenty].depthTwentyOnes[depthTwentyOne].depthTwentyTwos[depthTwentyTwo].depthTwentyThrees[depthTwentyThree].depthTwentyFours[depthTwentyFour].depthTwentyFives[depthTwentyFive].depthTwentySixes[depthTwentySix].depthTwentySevens[depthTwentySeven].depthTwentyEights[depthTwentyEight].depthTwentyNines[depthTwentyNine].depthThirties[depthThirty].depthThirtyOnes[depthThirtyOne].depthThirtyTwos[depthThirtyTwo].heights[height].depths[depth].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_deca_index_key_program));
    VjWorkflowCompileResult dynamic_object_deca_index_key_compile{};
    VjWorkflowIr* dynamic_object_deca_index_key_workflow = vj_workflow_compile_program(
        dynamic_object_deca_index_key_program, "release", 7,
        &dynamic_object_deca_index_key_compile);
    assert(dynamic_object_deca_index_key_workflow != nullptr &&
           dynamic_object_deca_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_deca_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_deca_index_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_deca_index_key_workflow, 1, 0),
               &dynamic_object_deca_index_key_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_deca_index_key_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", "rows"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "page", "pages"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "tier", "tiers"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "rank", "ranks"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "level", "levels"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "band", "bands"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "strand", "strands"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "width", "widths"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "length", "lengths"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwo", "depthTwos"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThree", "depthThrees"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFour", "depthFours"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFive", "depthFives"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSix", "depthSixes"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSeven", "depthSevens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEight", "depthEights"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthNine", "depthNines"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTen", "depthTens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEleven", "depthElevens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwelve", "depthTwelves"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirteen", "depthThirteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFourteen", "depthFourteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFifteen", "depthFifteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSixteen", "depthSixteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSeventeen", "depthSeventeens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEighteen", "depthEighteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthNineteen", "depthNineteens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwenty", "depthTwenties"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyOne", "depthTwentyOnes"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyTwo", "depthTwentyTwos"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyThree", "depthTwentyThrees"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyFour", "depthTwentyFours"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyFive", "depthTwentyFives"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentySix", "depthTwentySixes"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentySeven", "depthTwentySevens"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyEight", "depthTwentyEights"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyNine", "depthTwentyNines"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirty", "depthThirties"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirtyOne", "depthThirtyOnes"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirtyTwo", "depthThirtyTwos"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "height", "heights"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depth", "depths"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
    }, "deepHistory", "value");
    assert(vj_workflow_ir_validate(dynamic_object_deca_index_key_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_deca_index_key_workflow);

    ASTProgram* invalid_dynamic_object_triple_index_key_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  input page: int\n"
        "  input depth: int\n"
        "  input tier: int\n"
        "  input rank: int\n"
        "  input level: int\n"
        "  input band: int\n"
        "  input strand: int\n"
        "  input width: int\n"
        "  input height: int\n"
        "  input extra: int\n"
        "  input extraTwo: int\n"
        "  input extraThree: int\n"
        "  input extraFour: int\n"
        "  input extraFive: int\n"
        "  input extraSix: int\n"
        "  input extraSeven: int\n"
        "  input extraEight: int\n"
        "  input extraNine: int\n"
        "  input extraTen: int\n"
        "  input extraEleven: int\n"
        "  input extraTwelve: int\n"
        "  input extraThirteen: int\n"
        "  input extraFourteen: int\n"
        "  input extraFifteen: int\n"
        "  input extraSixteen: int\n"
        "  input extraSeventeen: int\n"
        "  input extraEighteen: int\n"
        "  input extraNineteen: int\n"
        "  input extraTwenty: int\n"
        "  input extraTwentyOne: int\n"
        "  input extraTwentyTwo: int\n"
        "  input extraTwentyThree: int\n"
        "  input extraTwentyFour: int\n"
        "  input extraTwentyFive: int\n"
        "  input extraTwentySix: int\n"
        "  input extraTwentySeven: int\n"
        "  input extraTwentyEight: int\n"
        "  input extraTwentyNine: int\n"
        "  input extraThirty: int\n"
        "  input extraThirtyOne: int\n"
        "  input extraThirtyTwo: int\n"
        "  input extraThirtyThree: int\n"
        "  output selected from payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand][extraThirtyThree][extraThirtyTwo][extraThirtyOne][extraThirty][extraTwentyNine][extraTwentyEight][extraTwentySeven][extraTwentySix][extraTwentyFive][extraTwentyFour][extraTwentyThree][extraTwentyTwo][extraTwentyOne][extraTwenty][extraNineteen][extraEighteen][extraSeventeen][extraSixteen][extraFifteen][extraFourteen][extraThirteen][extraTwelve][extraEleven][extraTen][extraNine][extraEight][extraSeven][extraSix][extraFive][extraFour][extraThree][extraTwo][extra][width][height][depth].payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena,
                   invalid_dynamic_object_triple_index_key_program));
    VjWorkflowCompileResult invalid_dynamic_object_triple_index_key_compile{};
    VjWorkflowIr* invalid_dynamic_object_triple_index_key_workflow = vj_workflow_compile_program(
        invalid_dynamic_object_triple_index_key_program, "release", 7,
        &invalid_dynamic_object_triple_index_key_compile);
    assert(invalid_dynamic_object_triple_index_key_workflow != nullptr &&
           invalid_dynamic_object_triple_index_key_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec unbounded_dynamic_object_index_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               invalid_dynamic_object_triple_index_key_workflow,
               vj_workflow_ir_block_operation_at(
                   invalid_dynamic_object_triple_index_key_workflow, 1, 0),
               &unbounded_dynamic_object_index_key_output) == VJ_WORKFLOW_IR_OK);
    assert(unbounded_dynamic_object_index_key_output.arguments[0].dynamic_input_selector_count > 45);

    ASTProgram* dynamic_object_key_index_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  output selected from payload[field][position]\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_key_index_program));
    VjWorkflowCompileResult dynamic_object_key_index_compile{};
    VjWorkflowIr* dynamic_object_key_index_workflow = vj_workflow_compile_program(
        dynamic_object_key_index_program, "release", 7, &dynamic_object_key_index_compile);
    assert(dynamic_object_key_index_workflow != nullptr &&
           dynamic_object_key_index_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_key_index_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_index_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_key_index_workflow, 1, 0),
               &dynamic_object_key_index_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_index_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
    });
    assert(vj_workflow_ir_validate(dynamic_object_key_index_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_key_index_workflow);

    ASTProgram* dynamic_object_key_index_suffix_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  output selected from payload[field][position][layer][column].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena,
                   dynamic_object_key_index_suffix_program));
    VjWorkflowCompileResult dynamic_object_key_index_suffix_compile{};
    VjWorkflowIr* dynamic_object_key_index_suffix_workflow = vj_workflow_compile_program(
        dynamic_object_key_index_suffix_program, "release", 7,
        &dynamic_object_key_index_suffix_compile);
    assert(dynamic_object_key_index_suffix_workflow != nullptr &&
           dynamic_object_key_index_suffix_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_key_index_suffix_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_index_suffix_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_key_index_suffix_workflow, 1, 0),
               &dynamic_object_key_index_suffix_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_index_suffix_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", nullptr},
    }, nullptr, "value");
    assert(vj_workflow_ir_validate(dynamic_object_key_index_suffix_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_key_index_suffix_workflow);

    ASTProgram* dynamic_object_key_first_container_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  output selected from payload[field].items[position].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena,
                   dynamic_object_key_first_container_program));
    VjWorkflowCompileResult dynamic_object_key_first_container_compile{};
    VjWorkflowIr* dynamic_object_key_first_container_workflow = vj_workflow_compile_program(
        dynamic_object_key_first_container_program, "release", 7,
        &dynamic_object_key_first_container_compile);
    assert(dynamic_object_key_first_container_workflow != nullptr &&
           dynamic_object_key_first_container_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_key_first_container_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_first_container_workflow,
               vj_workflow_ir_block_operation_at(dynamic_object_key_first_container_workflow, 1, 0),
               &dynamic_object_key_first_container_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_first_container_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "items"},
    }, nullptr, "value");
    assert(vj_workflow_ir_validate(dynamic_object_key_first_container_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_key_first_container_workflow);

    ASTProgram* dynamic_object_key_first_container_nested_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  output selected from payload[field].items[position][layer][column].value\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena,
                   dynamic_object_key_first_container_nested_program));
    VjWorkflowCompileResult dynamic_object_key_first_container_nested_compile{};
    VjWorkflowIr* dynamic_object_key_first_container_nested_workflow = vj_workflow_compile_program(
        dynamic_object_key_first_container_nested_program, "release", 7,
        &dynamic_object_key_first_container_nested_compile);
    assert(dynamic_object_key_first_container_nested_workflow != nullptr &&
           dynamic_object_key_first_container_nested_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_key_first_container_nested_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_key_first_container_nested_workflow,
               vj_workflow_ir_block_operation_at(
                   dynamic_object_key_first_container_nested_workflow, 1, 0),
               &dynamic_object_key_first_container_nested_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_key_first_container_nested_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", nullptr},
    }, nullptr, "value");
    assert(vj_workflow_ir_validate(dynamic_object_key_first_container_nested_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_object_key_first_container_nested_workflow);

    ASTProgram* dynamic_key_first_static_gap_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input field: string\n"
        "  input position: int\n"
        "  input other: int\n"
        "  output selected from payload[field].items[position].rows[other]\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_key_first_static_gap_program));
    VjWorkflowCompileResult dynamic_key_first_static_gap_compile{};
    VjWorkflowIr* dynamic_key_first_static_gap_workflow = vj_workflow_compile_program(
        dynamic_key_first_static_gap_program, "release", 7,
        &dynamic_key_first_static_gap_compile);
    assert(dynamic_key_first_static_gap_workflow != nullptr &&
           dynamic_key_first_static_gap_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_key_first_static_gap_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_key_first_static_gap_workflow,
               vj_workflow_ir_block_operation_at(
                   dynamic_key_first_static_gap_workflow, 1, 0),
               &dynamic_key_first_static_gap_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_key_first_static_gap_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "items"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "other", "rows"},
    });
    vj_workflow_ir_destroy(dynamic_key_first_static_gap_workflow);

    ASTProgram* dynamic_object_index_key_index_program = parse(
        dynamic_object_index_key_arena,
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input other: int\n"
        "  output selected from payload.history[position].payload[field][other]\n"
        "}\n");
    assert(analyze(dynamic_object_index_key_arena, dynamic_object_index_key_index_program));
    VjWorkflowCompileResult dynamic_object_index_key_index_compile{};
    VjWorkflowIr* dynamic_object_index_key_index_workflow = vj_workflow_compile_program(
        dynamic_object_index_key_index_program, "release", 7,
        &dynamic_object_index_key_index_compile);
    assert(dynamic_object_index_key_index_workflow != nullptr &&
           dynamic_object_index_key_index_compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_object_index_key_index_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_object_index_key_index_workflow,
               vj_workflow_ir_block_operation_at(
                   dynamic_object_index_key_index_workflow, 1, 0),
               &dynamic_object_index_key_index_output) == VJ_WORKFLOW_IR_OK);
    expect_dynamic_input(dynamic_object_index_key_index_output.arguments[0], {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload"},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "other", nullptr},
    }, "history");
    vj_workflow_ir_destroy(dynamic_object_index_key_index_workflow);
    arena_destroy(dynamic_object_index_key_arena);

    ASTProgram* object_sink_program = parse(arena,
        "func release() {\n"
        "  output result from {orderId: 41, tags: [true, null]}\n"
        "  publish {orderId: 41, tags: [true, null]} as published\n"
        "}\n");
    assert(analyze(arena, object_sink_program));
    VjWorkflowCompileResult object_sink_compile_result{};
    VjWorkflowIr* object_sink_workflow = vj_workflow_compile_program(
        object_sink_program, "release", 7, &object_sink_compile_result);
    assert(object_sink_workflow != nullptr &&
           object_sink_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(object_sink_workflow, 1) == 2);
    for (size_t index = 0; index < 2; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(object_sink_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(object_sink_workflow, operation_id,
                                                  &operation) == VJ_WORKFLOW_IR_OK);
        assert((index == 0 && operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT) ||
               (index == 1 && operation.kind == VJ_WORKFLOW_OPERATION_PUBLISH));
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               operation.arguments[0].string_length ==
                   std::strlen("{\"orderId\":41,\"tags\":[true,null]}"));
    }
    vj_workflow_ir_destroy(object_sink_workflow);

    ASTProgram* object_activity_program = parse(arena,
        "activity consumeObject(value: object) effect local {}\n"
        "func release() {\n"
        "  consumeObject({orderId: 41, tags: [true, null]})\n"
        "}\n");
    assert(analyze(arena, object_activity_program));
    VjWorkflowCompileResult object_activity_compile_result{};
    VjWorkflowIr* object_activity_workflow = vj_workflow_compile_program(
        object_activity_program, "release", 7, &object_activity_compile_result);
    assert(object_activity_workflow != nullptr &&
           object_activity_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId object_activity_id =
        vj_workflow_ir_block_operation_at(object_activity_workflow, 1, 0);
    VjWorkflowOperationSpec object_activity_operation{};
    assert(vj_workflow_ir_get_operation_spec(object_activity_workflow, object_activity_id,
                                              &object_activity_operation) == VJ_WORKFLOW_IR_OK);
    assert(object_activity_operation.kind == VJ_WORKFLOW_OPERATION_TASK &&
           object_activity_operation.argument_count == 1 &&
           object_activity_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           object_activity_operation.arguments[0].string_length ==
               std::strlen("{\"orderId\":41,\"tags\":[true,null]}"));
    vj_workflow_ir_destroy(object_activity_workflow);

    ASTProgram* dynamic_object_artifact_program = parse(arena,
        "func release() {\n"
        "  artifact packaged from {orderId: makeValue()}\n"
        "}\n");
    assert(!analyze(arena, dynamic_object_artifact_program));
    ASTProgram* duplicate_object_artifact_program = parse(arena,
        "func release() {\n"
        "  artifact packaged from {orderId: 41, orderId: 42}\n"
        "}\n");
    assert(!analyze(arena, duplicate_object_artifact_program));

    ASTProgram* nested_input_program = parse(arena,
        "func release() {\n"
        "  if (true) {\n"
        "    input orderId: int\n"
        "  }\n"
        "}\n");
    assert(!analyze(arena, nested_input_program));

    ASTProgram* nested_output_program = parse(arena,
        "func release() {\n"
        "  if (true) {\n"
        "    output result from 7\n"
        "  }\n"
        "}\n");
    assert(!analyze(arena, nested_output_program));

    ASTProgram* activity_program = parse(arena,
        "activity erp.orders.publish(value: int) -> int effect external;\n");
    assert(activity_program->decl_count == 1);
    assert(activity_program->declarations[0]->type == DECL_FUNCTION);
    const ASTFuncDecl& activity = activity_program->declarations[0]->as.func;
    assert(activity.is_activity && activity.body == nullptr);
    assert(activity.name_length == std::strlen("erp.orders.publish"));
    assert(std::memcmp(activity.name, "erp.orders.publish", activity.name_length) == 0);
    assert(activity.param_count == 1 && activity.params[0].type_name_length == std::strlen("int"));
    assert(activity.return_type_length == std::strlen("int"));
    assert(activity.activity_effect_length == std::strlen("external"));
    assert(std::memcmp(activity.activity_effect, "external", activity.activity_effect_length) == 0);
    assert(analyze(arena, activity_program));

    ASTProgram* host_activity_program = parse(arena,
        "activity erp.orders.publish(value: int) -> int effect external;\n"
        "func release() {\n"
        "  erp.orders.publish() with 41\n"
        "}\n");
    assert(analyze(arena, host_activity_program));
    VjWorkflowCompileResult host_activity_result{};
    VjWorkflowIr* host_activity_workflow = vj_workflow_compile_program(
        host_activity_program, "release", std::strlen("release"), &host_activity_result);
    assert(host_activity_workflow != nullptr &&
           host_activity_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId host_activity_id =
        vj_workflow_ir_block_operation_at(host_activity_workflow, 1, 0);
    VjWorkflowActivitySpec host_activity{};
    assert(vj_workflow_ir_get_activity_spec(host_activity_workflow, host_activity_id,
                                            &host_activity) == VJ_WORKFLOW_IR_OK);
    assert(host_activity.host_bound && host_activity.parameter_count == 1 &&
           host_activity.parameter_type_name_lengths[0] == std::strlen("int") &&
           std::memcmp(host_activity.parameter_type_names[0], "int",
                       host_activity.parameter_type_name_lengths[0]) == 0 &&
           host_activity.result_type_name_length == std::strlen("int") &&
           std::memcmp(host_activity.result_type_name, "int",
                       host_activity.result_type_name_length) == 0 &&
           host_activity.effect_length == std::strlen("external") &&
           std::memcmp(host_activity.effect, "external", host_activity.effect_length) == 0);
    vj_workflow_ir_destroy(host_activity_workflow);

    Arena* runtime_expression_arena = arena_create(64 * 1024);
    assert(runtime_expression_arena != nullptr);
    ASTProgram* runtime_expression_program = parse(runtime_expression_arena,
        "func increment(value: int) -> int { return value + 1 }\n"
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  consume(increment(orderId))\n"
        "}\n");
    assert(analyze(runtime_expression_arena, runtime_expression_program));
    VjWorkflowCompileResult runtime_expression_result{};
    VjWorkflowIr* runtime_expression_workflow = vj_workflow_compile_program(
        runtime_expression_program, "release", std::strlen("release"),
        &runtime_expression_result);
    assert(runtime_expression_workflow != nullptr &&
           runtime_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(runtime_expression_workflow, 1) == 2);
    const VjWorkflowOperationId evaluator_id =
        vj_workflow_ir_block_operation_at(runtime_expression_workflow, 1, 0);
    const VjWorkflowOperationId consumer_id =
        vj_workflow_ir_block_operation_at(runtime_expression_workflow, 1, 1);
    VjWorkflowOperationSpec evaluator{};
    VjWorkflowOperationSpec consumer{};
    assert(vj_workflow_ir_get_operation_spec(runtime_expression_workflow, evaluator_id,
                                              &evaluator) == VJ_WORKFLOW_IR_OK &&
           evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           evaluator.binding_length == std::strlen("increment") &&
           std::memcmp(evaluator.binding, "increment", evaluator.binding_length) == 0 &&
           evaluator.argument_count == 1 &&
           evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           evaluator.arguments[0].string_length == std::strlen("orderId") &&
           std::memcmp(evaluator.arguments[0].string_value, "orderId",
                       evaluator.arguments[0].string_length) == 0 &&
           evaluator.arguments[0].input_type_name_length == std::strlen("int") &&
           std::memcmp(evaluator.arguments[0].input_type_name, "int",
                       evaluator.arguments[0].input_type_name_length) == 0);
    assert(vj_workflow_ir_get_operation_spec(runtime_expression_workflow, consumer_id,
                                              &consumer) == VJ_WORKFLOW_IR_OK &&
           consumer.kind == VJ_WORKFLOW_OPERATION_TASK &&
           consumer.binding_length == std::strlen("consume") &&
           std::memcmp(consumer.binding, "consume", consumer.binding_length) == 0 &&
           consumer.argument_count == 1 &&
           consumer.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           consumer.arguments[0].integer_value == static_cast<int64_t>(evaluator_id));
    assert(vj_workflow_ir_validate(runtime_expression_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(runtime_expression_workflow);
    arena_destroy(runtime_expression_arena);

    Arena* local_runtime_expression_arena = arena_create(64 * 1024);
    assert(local_runtime_expression_arena != nullptr);
    ASTProgram* local_runtime_expression_program = parse(local_runtime_expression_arena,
        "func increment(value: int) -> int { return value + 1 }\n"
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  let next = increment(41)\n"
        "  consume(next)\n"
        "}\n");
    assert(analyze(local_runtime_expression_arena, local_runtime_expression_program));
    VjWorkflowCompileResult local_runtime_expression_result{};
    VjWorkflowIr* local_runtime_expression_workflow = vj_workflow_compile_program(
        local_runtime_expression_program, "release", std::strlen("release"),
        &local_runtime_expression_result);
    assert(local_runtime_expression_workflow != nullptr &&
           local_runtime_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(local_runtime_expression_workflow, 1) == 2);
    VjWorkflowOperationSpec local_consumer{};
    const VjWorkflowOperationId local_consumer_id =
        vj_workflow_ir_block_operation_at(local_runtime_expression_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(local_runtime_expression_workflow, local_consumer_id,
                                             &local_consumer) == VJ_WORKFLOW_IR_OK &&
           local_consumer.kind == VJ_WORKFLOW_OPERATION_TASK &&
           local_consumer.argument_count == 1 &&
           local_consumer.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           local_consumer.arguments[0].integer_value == 1);
    vj_workflow_ir_destroy(local_runtime_expression_workflow);
    arena_destroy(local_runtime_expression_arena);

    Arena* runtime_sink_arena = arena_create(64 * 1024);
    assert(runtime_sink_arena != nullptr);
    ASTProgram* runtime_sink_program = parse(runtime_sink_arena,
        "func makeValue() -> int { return 7 }\n"
        "func release() {\n"
        "  output result from makeValue();\n"
        "  publish makeValue() as published;\n"
        "  artifact packaged from makeValue();\n"
        "}\n");
    assert(analyze(runtime_sink_arena, runtime_sink_program));
    VjWorkflowCompileResult runtime_sink_result{};
    VjWorkflowIr* runtime_sink_workflow = vj_workflow_compile_program(
        runtime_sink_program, "release", std::strlen("release"), &runtime_sink_result);
    assert(runtime_sink_workflow != nullptr &&
           runtime_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(runtime_sink_workflow, 1) == 6);
    const VjWorkflowOperationKind expected_sink_kinds[] = {
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_OUTPUT,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_PUBLISH,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_ARTIFACT};
    for (size_t index = 0; index < 6; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(runtime_sink_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(runtime_sink_workflow, operation_id,
                                                  &operation) == VJ_WORKFLOW_IR_OK &&
               operation.kind == expected_sink_kinds[index]);
        if (operation.kind != VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                   operation.arguments[0].integer_value ==
                       static_cast<int64_t>(operation_id - 1));
        }
    }
    assert(vj_workflow_ir_validate(runtime_sink_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(runtime_sink_workflow);
    arena_destroy(runtime_sink_arena);

    Arena* imported_sink_arena = arena_create(64 * 1024);
    assert(imported_sink_arena != nullptr);
    ASTProgram* imported_sink_program = parse(imported_sink_arena,
        "import { makeValue } from \"./importedWorkflowScalarHelper\"\n"
        "func release() {\n"
        "  output result from makeValue();\n"
        "  publish makeValue() as published;\n"
        "  artifact packaged from makeValue();\n"
        "}\n");
    TypeContext* imported_sink_types = static_cast<TypeContext*>(
        arena_alloc(imported_sink_arena, sizeof(TypeContext)));
    assert(imported_sink_types != nullptr && type_context_init(imported_sink_types,
                                                                imported_sink_arena));
    SemanticAnalyzer* imported_sink_analyzer = semantic_analyzer_create(
        nullptr, imported_sink_types, imported_sink_arena);
    assert(imported_sink_analyzer != nullptr &&
           semantic_register_builtins(imported_sink_analyzer));
    imported_sink_analyzer->source_path =
        "tests/workflow/workflowImportedRuntimeExpressionSinks.vj";
    assert(semantic_analyze(imported_sink_analyzer, imported_sink_program) &&
           !imported_sink_analyzer->has_errors);
    const VjWorkflowCompileContext imported_sink_context{
        static_cast<VJModuleLoader*>(imported_sink_analyzer->module_loader),
        imported_sink_analyzer->source_path};
    VjWorkflowCompileResult imported_sink_result{};
    VjWorkflowIr* imported_sink_workflow = vj_workflow_compile_program_with_context(
        imported_sink_program, "release", std::strlen("release"), &imported_sink_context,
        &imported_sink_result);
    assert(imported_sink_workflow != nullptr &&
           imported_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_sink_workflow, 1) == 6);
    for (size_t index = 0; index < 6; ++index) {
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(
                   imported_sink_workflow,
                   vj_workflow_ir_block_operation_at(imported_sink_workflow, 1, index),
                   &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(operation.binding_length > std::strlen("::makeValue") &&
                   std::memcmp(operation.binding + operation.binding_length -
                                   std::strlen("::makeValue"), "::makeValue",
                               std::strlen("::makeValue")) == 0);
        } else {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        }
    }
    assert(vj_workflow_ir_validate(imported_sink_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(imported_sink_workflow);
    semantic_analyzer_destroy(imported_sink_analyzer);
    arena_destroy(imported_sink_arena);

    Arena* imported_generic_sink_arena = arena_create(64 * 1024);
    assert(imported_generic_sink_arena != nullptr);
    ASTProgram* imported_generic_sink_program = parse(imported_generic_sink_arena,
        "import { identity } from \"./importedGenericRuntimeSinkHelper\"\n"
        "func release() {\n"
        "  output result from identity<int>(7);\n"
        "  publish identity<float>(2.5) as floatPublished;\n"
        "  artifact boolPackaged from identity<bool>(true);\n"
        "  output textResult from identity<string>(\"hello\");\n"
        "}\n");
    TypeContext* imported_generic_sink_types = static_cast<TypeContext*>(
        arena_alloc(imported_generic_sink_arena, sizeof(TypeContext)));
    assert(imported_generic_sink_types != nullptr &&
           type_context_init(imported_generic_sink_types, imported_generic_sink_arena));
    SemanticAnalyzer* imported_generic_sink_analyzer = semantic_analyzer_create(
        nullptr, imported_generic_sink_types, imported_generic_sink_arena);
    assert(imported_generic_sink_analyzer != nullptr &&
           semantic_register_builtins(imported_generic_sink_analyzer));
    imported_generic_sink_analyzer->source_path =
        "tests/workflow/workflowImportedGenericRuntimeExpressionSinks.vj";
    const bool imported_generic_sink_semantic_ok =
        semantic_analyze(imported_generic_sink_analyzer, imported_generic_sink_program) &&
        !imported_generic_sink_analyzer->has_errors;
    if (!imported_generic_sink_semantic_ok) semantic_print_errors(imported_generic_sink_analyzer);
    assert(imported_generic_sink_semantic_ok);
    const VjWorkflowCompileContext imported_generic_sink_context{
        static_cast<VJModuleLoader*>(imported_generic_sink_analyzer->module_loader),
        imported_generic_sink_analyzer->source_path};
    VjWorkflowCompileResult imported_generic_sink_result{};
    VjWorkflowIr* imported_generic_sink_workflow = vj_workflow_compile_program_with_context(
        imported_generic_sink_program, "release", std::strlen("release"),
        &imported_generic_sink_context, &imported_generic_sink_result);
    assert(imported_generic_sink_workflow != nullptr &&
           imported_generic_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_generic_sink_workflow, 1) == 8);
    const VjWorkflowEvaluateResultKind imported_generic_result_kinds[] = {
        VJ_WORKFLOW_EVALUATE_RESULT_INTEGER, VJ_WORKFLOW_EVALUATE_RESULT_FLOAT,
        VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN, VJ_WORKFLOW_EVALUATE_RESULT_STRING};
    size_t imported_generic_evaluator_index = 0;
    for (size_t index = 0; index < 8; ++index) {
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(
                   imported_generic_sink_workflow,
                   vj_workflow_ir_block_operation_at(imported_generic_sink_workflow, 1, index),
                   &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(std::strstr(operation.binding, "::identity") != nullptr &&
                   imported_generic_evaluator_index < 4 &&
                   operation.numeric_value ==
                       imported_generic_result_kinds[imported_generic_evaluator_index++]);
        } else {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        }
    }
    vj_workflow_ir_destroy(imported_generic_sink_workflow);
    semantic_analyzer_destroy(imported_generic_sink_analyzer);
    arena_destroy(imported_generic_sink_arena);

    Arena* imported_namespace_sink_arena = arena_create(64 * 1024);
    assert(imported_namespace_sink_arena != nullptr);
    ASTProgram* imported_namespace_sink_program = parse(imported_namespace_sink_arena,
        "import * as sourceNamespace from \"./importedNamespaceWorkflowHelper\"\n"
        "func release() {\n"
        "  output result from sourceNamespace::makeValue();\n"
        "}\n");
    TypeContext* imported_namespace_sink_types = static_cast<TypeContext*>(
        arena_alloc(imported_namespace_sink_arena, sizeof(TypeContext)));
    assert(imported_namespace_sink_types != nullptr &&
           type_context_init(imported_namespace_sink_types, imported_namespace_sink_arena));
    SemanticAnalyzer* imported_namespace_sink_analyzer = semantic_analyzer_create(
        nullptr, imported_namespace_sink_types, imported_namespace_sink_arena);
    assert(imported_namespace_sink_analyzer != nullptr &&
           semantic_register_builtins(imported_namespace_sink_analyzer));
    imported_namespace_sink_analyzer->source_path =
        "tests/workflow/workflowImportedNamespaceRuntimeExpressionSink.vj";
    assert(semantic_analyze(imported_namespace_sink_analyzer,
                             imported_namespace_sink_program) &&
           !imported_namespace_sink_analyzer->has_errors);
    const VjWorkflowCompileContext imported_namespace_sink_context{
        static_cast<VJModuleLoader*>(imported_namespace_sink_analyzer->module_loader),
        imported_namespace_sink_analyzer->source_path};
    VjWorkflowCompileResult imported_namespace_sink_result{};
    VjWorkflowIr* imported_namespace_sink_workflow =
        vj_workflow_compile_program_with_context(
            imported_namespace_sink_program, "release", std::strlen("release"),
            &imported_namespace_sink_context, &imported_namespace_sink_result);
    assert(imported_namespace_sink_workflow != nullptr &&
           imported_namespace_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_namespace_sink_workflow, 1) == 2);
    const VjWorkflowOperationId namespace_evaluator_id =
        vj_workflow_ir_block_operation_at(imported_namespace_sink_workflow, 1, 0);
    VjWorkflowOperationSpec namespace_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(imported_namespace_sink_workflow,
                                             namespace_evaluator_id,
                                             &namespace_evaluator) == VJ_WORKFLOW_IR_OK &&
           namespace_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::strstr(namespace_evaluator.binding, "::makeValue") != nullptr);
    VjWorkflowOperationSpec namespace_output{};
    assert(vj_workflow_ir_get_operation_spec(
               imported_namespace_sink_workflow,
               vj_workflow_ir_block_operation_at(imported_namespace_sink_workflow, 1, 1),
               &namespace_output) == VJ_WORKFLOW_IR_OK &&
           namespace_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           namespace_output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           namespace_output.arguments[0].integer_value ==
               static_cast<int64_t>(namespace_evaluator_id));
    assert(vj_workflow_ir_validate(imported_namespace_sink_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(imported_namespace_sink_workflow);
    semantic_analyzer_destroy(imported_namespace_sink_analyzer);
    arena_destroy(imported_namespace_sink_arena);

    Arena* unresolved_namespace_sink_arena = arena_create(64 * 1024);
    assert(unresolved_namespace_sink_arena != nullptr);
    ASTProgram* unresolved_namespace_sink_program = parse(unresolved_namespace_sink_arena,
        "import * as sourceNamespace from \"./importedNamespaceWorkflowHelper\"\n"
        "func release() {\n"
        "  output result from sourceNamespace::missingValue();\n"
        "}\n");
    TypeContext* unresolved_namespace_sink_types = static_cast<TypeContext*>(
        arena_alloc(unresolved_namespace_sink_arena, sizeof(TypeContext)));
    assert(unresolved_namespace_sink_types != nullptr &&
           type_context_init(unresolved_namespace_sink_types, unresolved_namespace_sink_arena));
    SemanticAnalyzer* unresolved_namespace_sink_analyzer = semantic_analyzer_create(
        nullptr, unresolved_namespace_sink_types, unresolved_namespace_sink_arena);
    assert(unresolved_namespace_sink_analyzer != nullptr &&
           semantic_register_builtins(unresolved_namespace_sink_analyzer));
    unresolved_namespace_sink_analyzer->source_path =
        "tests/workflow/workflowImportedNamespaceRuntimeExpressionSink.vj";
    const bool unresolved_namespace_sink_semantic_ok =
        semantic_analyze(unresolved_namespace_sink_analyzer,
                         unresolved_namespace_sink_program) &&
        !unresolved_namespace_sink_analyzer->has_errors;
    assert(!unresolved_namespace_sink_semantic_ok);
    const VjWorkflowCompileContext unresolved_namespace_sink_context{
        static_cast<VJModuleLoader*>(unresolved_namespace_sink_analyzer->module_loader),
        unresolved_namespace_sink_analyzer->source_path};
    VjWorkflowCompileResult unresolved_namespace_sink_result{};
    VjWorkflowIr* unresolved_namespace_sink_workflow =
        vj_workflow_compile_program_with_context(
            unresolved_namespace_sink_program, "release", std::strlen("release"),
            &unresolved_namespace_sink_context, &unresolved_namespace_sink_result);
    assert(unresolved_namespace_sink_workflow == nullptr &&
           unresolved_namespace_sink_result.error ==
               VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    semantic_analyzer_destroy(unresolved_namespace_sink_analyzer);
    arena_destroy(unresolved_namespace_sink_arena);

    Arena* activity_sink_arena = arena_create(64 * 1024);
    assert(activity_sink_arena != nullptr);
    ASTProgram* activity_sink_program = parse(activity_sink_arena,
        "activity sideEffect() -> int effect external;\n"
        "func release() { output result from sideEffect(); }\n");
    assert(analyze(activity_sink_arena, activity_sink_program));
    VjWorkflowCompileResult activity_sink_result{};
    VjWorkflowIr* activity_sink_workflow = vj_workflow_compile_program(
        activity_sink_program, "release", std::strlen("release"), &activity_sink_result);
    assert(activity_sink_workflow != nullptr &&
           activity_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(activity_sink_workflow, 1) == 2);
    VjWorkflowOperationSpec activity_sink_output{};
    assert(vj_workflow_ir_get_operation_spec(
               activity_sink_workflow,
               vj_workflow_ir_block_operation_at(activity_sink_workflow, 1, 1),
               &activity_sink_output) == VJ_WORKFLOW_IR_OK &&
           activity_sink_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           activity_sink_output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
    vj_workflow_ir_destroy(activity_sink_workflow);
    arena_destroy(activity_sink_arena);

    Arena* void_activity_sink_arena = arena_create(64 * 1024);
    assert(void_activity_sink_arena != nullptr);
    ASTProgram* void_activity_sink_program = parse(void_activity_sink_arena,
        "activity sideEffect() effect external;\n"
        "func release() { output result from sideEffect(); }\n");
    assert(!analyze(void_activity_sink_arena, void_activity_sink_program));
    arena_destroy(void_activity_sink_arena);

    Arena* generic_sink_arena = arena_create(64 * 1024);
    assert(generic_sink_arena != nullptr);
    ASTProgram* generic_sink_program = parse(generic_sink_arena,
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  output result from identity<int>(7);\n"
        "  publish identity<int>(7) as published;\n"
        "  artifact packaged from identity<int>(7);\n"
        "}\n");
    assert(analyze(generic_sink_arena, generic_sink_program));
    VjWorkflowCompileResult generic_sink_result{};
    VjWorkflowIr* generic_sink_workflow = vj_workflow_compile_program(
        generic_sink_program, "release", std::strlen("release"), &generic_sink_result);
    assert(generic_sink_workflow != nullptr &&
           generic_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(generic_sink_workflow, 1) == 6);
    for (size_t index = 0; index < 6; ++index) {
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(
                   generic_sink_workflow,
                   vj_workflow_ir_block_operation_at(generic_sink_workflow, 1, index),
                   &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(std::strstr(operation.binding, "identity") != nullptr &&
                   operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_INTEGER);
        } else {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        }
    }
    vj_workflow_ir_destroy(generic_sink_workflow);
    arena_destroy(generic_sink_arena);

    Arena* generic_aggregate_sink_arena = arena_create(64 * 1024);
    assert(generic_aggregate_sink_arena != nullptr);
    ASTProgram* generic_aggregate_sink_program = parse(
        generic_aggregate_sink_arena,
        "struct Payload { value: int }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  output aggregateResult from identity<object>({value: 41});\n"
        "  publish identity<object>({value: 42}) as aggregatePublished;\n"
        "  artifact aggregatePackaged from identity<object>({value: 43});\n"
        "  output arrayResult from identity<[int]>([41, 42]);\n"
        "  output namedResult from identity<Payload>(Payload {value: 44});\n"
        "}\n");
    assert(analyze(generic_aggregate_sink_arena, generic_aggregate_sink_program));
    VjWorkflowCompileResult generic_aggregate_sink_result{};
    VjWorkflowIr* generic_aggregate_sink_workflow = vj_workflow_compile_program(
        generic_aggregate_sink_program, "release", std::strlen("release"),
        &generic_aggregate_sink_result);
    assert(generic_aggregate_sink_workflow != nullptr &&
           generic_aggregate_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(generic_aggregate_sink_workflow, 1) == 10);
    for (size_t index = 0; index < 10; ++index) {
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(
                   generic_aggregate_sink_workflow,
                   vj_workflow_ir_block_operation_at(generic_aggregate_sink_workflow, 1, index),
                   &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(std::strstr(operation.binding, "identity") != nullptr &&
                   operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_JSON);
        } else {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        }
    }
    const VjWorkflowOperationId named_evaluator_id =
        vj_workflow_ir_block_operation_at(generic_aggregate_sink_workflow, 1, 8);
    VjWorkflowOperationSpec named_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(generic_aggregate_sink_workflow,
                                              named_evaluator_id,
                                              &named_evaluator) == VJ_WORKFLOW_IR_OK &&
           named_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           named_evaluator.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_JSON &&
           named_evaluator.argument_count == 1 &&
           named_evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           named_evaluator.arguments[0].string_length == 12 &&
           std::memcmp(named_evaluator.arguments[0].string_value, "{\"value\":44}", 12) == 0);
    vj_workflow_ir_destroy(generic_aggregate_sink_workflow);
    arena_destroy(generic_aggregate_sink_arena);

    Arena* schema_result_member_arena = arena_create(64 * 1024);
    assert(schema_result_member_arena != nullptr);
    ASTProgram* schema_result_member_program = parse(
        schema_result_member_arena,
        "struct Payload { value: int }\n"
        "struct Envelope<T> { value: T }\n"
        "struct IndexedEnvelope<T> { history: [T] }\n"
        "func makePayload() -> Payload { return Payload {value: 41} }\n"
        "func makeEnvelope() -> Envelope<int> { return Envelope {value: 41} }\n"
        "func makeIndexedEnvelope() -> IndexedEnvelope<int> { return IndexedEnvelope {history: [41, 42]} }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  output result from makePayload();\n"
        "  output memberResult from identity<IndexedEnvelope<int>>(makeIndexedEnvelope()).history[0];\n"
        "}\n");
    assert(analyze(schema_result_member_arena, schema_result_member_program));
    VjWorkflowCompileResult schema_result_member_result{};
    VjWorkflowIr* schema_result_member_workflow = vj_workflow_compile_program(
        schema_result_member_program, "release", std::strlen("release"),
        &schema_result_member_result);
    assert(schema_result_member_workflow != nullptr &&
           schema_result_member_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(schema_result_member_workflow, 1) == 5);
    const VjWorkflowOperationId schema_member_evaluator_id =
        vj_workflow_ir_block_operation_at(schema_result_member_workflow, 1, 3);
    VjWorkflowOperationSpec schema_member_output{};
    assert(vj_workflow_ir_get_operation_spec(
               schema_result_member_workflow,
               vj_workflow_ir_block_operation_at(schema_result_member_workflow, 1, 4),
               &schema_member_output) == VJ_WORKFLOW_IR_OK &&
           schema_member_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           schema_member_output.argument_count == 1 &&
           schema_member_output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           schema_member_output.arguments[0].integer_value ==
               static_cast<int64_t>(schema_member_evaluator_id) &&
           schema_member_output.arguments[0].member_path_length == std::strlen("history[0]") &&
           std::memcmp(schema_member_output.arguments[0].member_path, "history[0]",
                       schema_member_output.arguments[0].member_path_length) == 0 &&
           schema_member_output.arguments[0].member_type_name_length == std::strlen("int") &&
           std::memcmp(schema_member_output.arguments[0].member_type_name, "int",
                       schema_member_output.arguments[0].member_type_name_length) == 0);
    assert(vj_workflow_ir_validate(schema_result_member_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(schema_result_member_workflow);
    arena_destroy(schema_result_member_arena);

    Arena* schema_result_expression_arena = arena_create(64 * 1024);
    assert(schema_result_expression_arena != nullptr);
    ASTProgram* schema_result_expression_program = parse(
        schema_result_expression_arena,
        "struct Payload { value: int }\n"
        "func makePayload() -> Payload { return Payload {value: 41} }\n"
        "func release() {\n"
        "  output result from makePayload().value + 1;\n"
        "}\n");
    assert(analyze(schema_result_expression_arena, schema_result_expression_program));
    VjWorkflowCompileResult schema_result_expression_result{};
    VjWorkflowIr* schema_result_expression_workflow = vj_workflow_compile_program(
        schema_result_expression_program, "release", std::strlen("release"),
        &schema_result_expression_result);
    assert(schema_result_expression_workflow != nullptr &&
           schema_result_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(schema_result_expression_workflow, 1) == 3);
    const VjWorkflowOperationId schema_expression_helper_id =
        vj_workflow_ir_block_operation_at(schema_result_expression_workflow, 1, 0);
    const VjWorkflowOperationId schema_expression_binary_id =
        vj_workflow_ir_block_operation_at(schema_result_expression_workflow, 1, 1);
    VjWorkflowOperationSpec schema_expression_binary{};
    VjWorkflowOperationSpec schema_expression_output{};
    assert(vj_workflow_ir_get_operation_spec(
               schema_result_expression_workflow, schema_expression_binary_id,
               &schema_expression_binary) == VJ_WORKFLOW_IR_OK &&
           schema_expression_binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           schema_expression_binary.argument_count == 2 &&
           schema_expression_binary.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           schema_expression_binary.arguments[0].integer_value ==
               static_cast<int64_t>(schema_expression_helper_id) &&
           schema_expression_binary.arguments[0].member_path_length == std::strlen("value") &&
           schema_expression_binary.arguments[0].member_type_name_length ==
               std::strlen("int") &&
           schema_expression_binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           schema_expression_binary.arguments[1].integer_value == 1 &&
           vj_workflow_ir_get_operation_spec(
               schema_result_expression_workflow,
               vj_workflow_ir_block_operation_at(schema_result_expression_workflow, 1, 2),
               &schema_expression_output) == VJ_WORKFLOW_IR_OK &&
           schema_expression_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           schema_expression_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           schema_expression_output.arguments[0].integer_value ==
               static_cast<int64_t>(schema_expression_binary_id) &&
           vj_workflow_ir_validate(schema_result_expression_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(schema_result_expression_workflow);
    arena_destroy(schema_result_expression_arena);

    Arena* schema_result_aggregate_arena = arena_create(64 * 1024);
    assert(schema_result_aggregate_arena != nullptr);
    ASTProgram* schema_result_aggregate_program = parse(
        schema_result_aggregate_arena,
        "struct Envelope { values: [int] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {values: [41, 42]}\n"
        "}\n"
        "func release() {\n"
        "  output result from makeEnvelope().values;\n"
        "}\n");
    assert(analyze(schema_result_aggregate_arena, schema_result_aggregate_program));
    VjWorkflowCompileResult schema_result_aggregate_result{};
    VjWorkflowIr* schema_result_aggregate_workflow = vj_workflow_compile_program(
        schema_result_aggregate_program, "release", std::strlen("release"),
        &schema_result_aggregate_result);
    assert(schema_result_aggregate_workflow != nullptr &&
           schema_result_aggregate_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(schema_result_aggregate_workflow, 1) == 2);
    const VjWorkflowOperationId schema_result_aggregate_helper_id =
        vj_workflow_ir_block_operation_at(schema_result_aggregate_workflow, 1, 0);
    VjWorkflowOperationSpec schema_result_aggregate_output{};
    assert(vj_workflow_ir_get_operation_spec(
               schema_result_aggregate_workflow,
               vj_workflow_ir_block_operation_at(schema_result_aggregate_workflow, 1, 1),
               &schema_result_aggregate_output) == VJ_WORKFLOW_IR_OK &&
           schema_result_aggregate_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           schema_result_aggregate_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           schema_result_aggregate_output.arguments[0].integer_value ==
               static_cast<int64_t>(schema_result_aggregate_helper_id) &&
           schema_result_aggregate_output.arguments[0].member_path_length ==
               std::strlen("values") &&
           std::memcmp(schema_result_aggregate_output.arguments[0].member_path, "values",
                       std::strlen("values")) == 0 &&
           schema_result_aggregate_output.arguments[0].member_type_name_length ==
               std::strlen("[int]") &&
           std::memcmp(schema_result_aggregate_output.arguments[0].member_type_name, "[int]",
                       std::strlen("[int]")) == 0 &&
           vj_workflow_ir_validate(schema_result_aggregate_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(schema_result_aggregate_workflow);
    arena_destroy(schema_result_aggregate_arena);

    Arena* invalid_schema_result_aggregate_expression_arena = arena_create(64 * 1024);
    assert(invalid_schema_result_aggregate_expression_arena != nullptr);
    ASTProgram* invalid_schema_result_aggregate_expression_program = parse(
        invalid_schema_result_aggregate_expression_arena,
        "struct Envelope { values: [int] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {values: [41, 42]}\n"
        "}\n"
        "func release() {\n"
        "  output result from makeEnvelope().values + 1;\n"
        "}\n");
    assert(!analyze(invalid_schema_result_aggregate_expression_arena,
                    invalid_schema_result_aggregate_expression_program));
    arena_destroy(invalid_schema_result_aggregate_expression_arena);

    Arena* dynamic_result_expression_arena = arena_create(64 * 1024);
    assert(dynamic_result_expression_arena != nullptr);
    ASTProgram* dynamic_result_expression_program = parse(
        dynamic_result_expression_arena,
        "struct IndexedEnvelope<T> { history: [T] }\n"
        "func makeIndexedEnvelope() -> IndexedEnvelope<int> {\n"
        "  return IndexedEnvelope {history: [41, 42]}\n"
        "}\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input position: int\n"
        "  output result from identity<IndexedEnvelope<int>>(makeIndexedEnvelope()).history[position] + 1;\n"
        "}\n");
    assert(analyze(dynamic_result_expression_arena, dynamic_result_expression_program));
    VjWorkflowCompileResult dynamic_result_expression_result{};
    VjWorkflowIr* dynamic_result_expression_workflow = vj_workflow_compile_program(
        dynamic_result_expression_program, "release", std::strlen("release"),
        &dynamic_result_expression_result);
    assert(dynamic_result_expression_workflow != nullptr);
    assert(dynamic_result_expression_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(dynamic_result_expression_workflow, 1) == 4);
    const VjWorkflowOperationId dynamic_expression_helper_id =
        vj_workflow_ir_block_operation_at(dynamic_result_expression_workflow, 1, 1);
    const VjWorkflowOperationId dynamic_expression_binary_id =
        vj_workflow_ir_block_operation_at(dynamic_result_expression_workflow, 1, 2);
    VjWorkflowOperationSpec dynamic_expression_binary{};
    VjWorkflowOperationSpec dynamic_expression_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_expression_workflow, dynamic_expression_binary_id,
               &dynamic_expression_binary) == VJ_WORKFLOW_IR_OK &&
           dynamic_expression_binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           dynamic_expression_binary.argument_count == 2 &&
           dynamic_expression_binary.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_expression_binary.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_expression_helper_id) &&
           dynamic_expression_binary.arguments[0].member_path_length == std::strlen("history") &&
           std::memcmp(dynamic_expression_binary.arguments[0].member_path, "history",
                       std::strlen("history")) == 0 &&
           dynamic_expression_binary.arguments[0].member_type_name_length == std::strlen("int") &&
           std::memcmp(dynamic_expression_binary.arguments[0].member_type_name, "int",
                       std::strlen("int")) == 0 &&
           dynamic_expression_binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           dynamic_expression_binary.arguments[1].integer_value == 1 &&
           vj_workflow_ir_get_operation_spec(
               dynamic_result_expression_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_expression_workflow, 1, 3),
               &dynamic_expression_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_expression_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_expression_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           dynamic_expression_output.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_expression_binary_id) &&
           vj_workflow_ir_validate(dynamic_result_expression_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_expression_binary.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    vj_workflow_ir_destroy(dynamic_result_expression_workflow);
    arena_destroy(dynamic_result_expression_arena);

    Arena* dynamic_result_indexes_expression_arena = arena_create(64 * 1024);
    assert(dynamic_result_indexes_expression_arena != nullptr);
    ASTProgram* dynamic_result_indexes_expression_program = parse(
        dynamic_result_indexes_expression_arena,
        "struct MatrixEnvelope { matrix: [[int]] }\n"
        "func makeMatrix() -> MatrixEnvelope {\n"
        "  return MatrixEnvelope {matrix: [[11, 12], [21, 22]]}\n"
        "}\n"
        "func release() {\n"
        "  input row: int\n"
        "  input column: int\n"
        "  output result from makeMatrix().matrix[row][column] + 1;\n"
        "}\n");
    assert(analyze(dynamic_result_indexes_expression_arena,
                   dynamic_result_indexes_expression_program));
    VjWorkflowCompileResult dynamic_result_indexes_expression_result{};
    VjWorkflowIr* dynamic_result_indexes_expression_workflow = vj_workflow_compile_program(
        dynamic_result_indexes_expression_program, "release", std::strlen("release"),
        &dynamic_result_indexes_expression_result);
    assert(dynamic_result_indexes_expression_workflow != nullptr &&
           dynamic_result_indexes_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_indexes_expression_workflow, 1) == 3);
    const VjWorkflowOperationId dynamic_indexes_expression_helper_id =
        vj_workflow_ir_block_operation_at(dynamic_result_indexes_expression_workflow, 1, 0);
    const VjWorkflowOperationId dynamic_indexes_expression_binary_id =
        vj_workflow_ir_block_operation_at(dynamic_result_indexes_expression_workflow, 1, 1);
    VjWorkflowOperationSpec dynamic_indexes_expression_binary{};
    VjWorkflowOperationSpec dynamic_indexes_expression_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_indexes_expression_workflow,
               dynamic_indexes_expression_binary_id,
               &dynamic_indexes_expression_binary) == VJ_WORKFLOW_IR_OK &&
           dynamic_indexes_expression_binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           dynamic_indexes_expression_binary.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_indexes_expression_binary.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_indexes_expression_helper_id) &&
           dynamic_indexes_expression_binary.arguments[0].member_path_length ==
               std::strlen("matrix") &&
           std::memcmp(dynamic_indexes_expression_binary.arguments[0].member_path, "matrix",
                       std::strlen("matrix")) == 0 &&
           dynamic_indexes_expression_binary.arguments[0].member_type_name_length ==
               std::strlen("int") &&
           dynamic_indexes_expression_binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           dynamic_indexes_expression_binary.arguments[1].integer_value == 1 &&
           vj_workflow_ir_get_operation_spec(
               dynamic_result_indexes_expression_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_indexes_expression_workflow, 1, 2),
               &dynamic_indexes_expression_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_indexes_expression_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_indexes_expression_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           dynamic_indexes_expression_output.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_indexes_expression_binary_id) &&
           vj_workflow_ir_validate(dynamic_result_indexes_expression_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_indexes_expression_binary.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "row");
    expect_dynamic_result_selector(
        dynamic_indexes_expression_binary.arguments[0], 1,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column");
    vj_workflow_ir_destroy(dynamic_result_indexes_expression_workflow);
    arena_destroy(dynamic_result_indexes_expression_arena);

    Arena* dynamic_result_triple_index_expression_arena = arena_create(64 * 1024);
    assert(dynamic_result_triple_index_expression_arena != nullptr);
    ASTProgram* dynamic_result_triple_index_expression_program = parse(
        dynamic_result_triple_index_expression_arena,
        "struct CubeEnvelope { cube: [[[int]]] }\n"
        "func makeCube() -> CubeEnvelope {\n"
        "  return CubeEnvelope {cube: [[[111, 112], [121, 122]], [[211, 212], [221, 222]]]}\n"
        "}\n"
        "func release() {\n"
        "  input row: int\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  output result from makeCube().cube[row][layer][column] + 1;\n"
        "}\n");
    assert(analyze(dynamic_result_triple_index_expression_arena,
                   dynamic_result_triple_index_expression_program));
    VjWorkflowCompileResult dynamic_result_triple_index_expression_result{};
    VjWorkflowIr* dynamic_result_triple_index_expression_workflow = vj_workflow_compile_program(
        dynamic_result_triple_index_expression_program, "release", std::strlen("release"),
        &dynamic_result_triple_index_expression_result);
    assert(dynamic_result_triple_index_expression_workflow != nullptr &&
           dynamic_result_triple_index_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_triple_index_expression_workflow, 1) == 3);
    const VjWorkflowOperationId dynamic_triple_index_helper_id =
        vj_workflow_ir_block_operation_at(dynamic_result_triple_index_expression_workflow, 1, 0);
    const VjWorkflowOperationId dynamic_triple_index_binary_id =
        vj_workflow_ir_block_operation_at(dynamic_result_triple_index_expression_workflow, 1, 1);
    VjWorkflowOperationSpec dynamic_triple_index_binary{};
    VjWorkflowOperationSpec dynamic_triple_index_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_triple_index_expression_workflow,
               dynamic_triple_index_binary_id, &dynamic_triple_index_binary) == VJ_WORKFLOW_IR_OK &&
           dynamic_triple_index_binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           dynamic_triple_index_binary.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_triple_index_binary.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_triple_index_helper_id) &&
           dynamic_triple_index_binary.arguments[0].member_path_length == std::strlen("cube") &&
           std::memcmp(dynamic_triple_index_binary.arguments[0].member_path, "cube",
                       std::strlen("cube")) == 0 &&
           dynamic_triple_index_binary.arguments[0].member_type_name_length == std::strlen("int") &&
           dynamic_triple_index_binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           dynamic_triple_index_binary.arguments[1].integer_value == 1 &&
           vj_workflow_ir_get_operation_spec(
               dynamic_result_triple_index_expression_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_triple_index_expression_workflow, 1, 2),
               &dynamic_triple_index_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_triple_index_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_triple_index_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           dynamic_triple_index_output.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_triple_index_binary_id) &&
           vj_workflow_ir_validate(dynamic_result_triple_index_expression_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_triple_index_binary.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "row");
    expect_dynamic_result_selector(
        dynamic_triple_index_binary.arguments[0], 1,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer");
    expect_dynamic_result_selector(
        dynamic_triple_index_binary.arguments[0], 2,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column");
    vj_workflow_ir_destroy(dynamic_result_triple_index_expression_workflow);
    arena_destroy(dynamic_result_triple_index_expression_arena);

    Arena* nested_applied_schema_member_arena = arena_create(64 * 1024);
    assert(nested_applied_schema_member_arena != nullptr);
    ASTProgram* nested_applied_schema_member_program = parse(
        nested_applied_schema_member_arena,
        "struct InnerValue<T> { value: T, }\n"
        "struct Envelope<T> { payload: InnerValue<T>, }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input payload: Envelope<int>\n"
        "  output memberResult from identity<Envelope<int>>(payload).payload.value;\n"
        "}\n");
    assert(analyze(nested_applied_schema_member_arena,
                   nested_applied_schema_member_program));
    VjWorkflowCompileResult nested_applied_schema_member_result{};
    VjWorkflowIr* nested_applied_schema_member_workflow = vj_workflow_compile_program(
        nested_applied_schema_member_program, "release", std::strlen("release"),
        &nested_applied_schema_member_result);
    assert(nested_applied_schema_member_workflow != nullptr &&
           nested_applied_schema_member_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(nested_applied_schema_member_workflow, 1) == 2 &&
           vj_workflow_ir_validate(nested_applied_schema_member_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationId nested_applied_schema_member_evaluator_id =
        vj_workflow_ir_block_operation_at(nested_applied_schema_member_workflow, 1, 0);
    VjWorkflowOperationSpec nested_applied_schema_member_output{};
    assert(vj_workflow_ir_get_operation_spec(
               nested_applied_schema_member_workflow,
               vj_workflow_ir_block_operation_at(nested_applied_schema_member_workflow, 1, 1),
               &nested_applied_schema_member_output) == VJ_WORKFLOW_IR_OK &&
           nested_applied_schema_member_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           nested_applied_schema_member_output.argument_count == 1 &&
           nested_applied_schema_member_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           nested_applied_schema_member_output.arguments[0].integer_value ==
               static_cast<int64_t>(nested_applied_schema_member_evaluator_id) &&
           nested_applied_schema_member_output.arguments[0].member_path_length ==
               std::strlen("payload.value") &&
           std::memcmp(nested_applied_schema_member_output.arguments[0].member_path,
                       "payload.value", std::strlen("payload.value")) == 0 &&
           nested_applied_schema_member_output.arguments[0].member_type_name_length ==
               std::strlen("int") &&
           std::memcmp(nested_applied_schema_member_output.arguments[0].member_type_name,
                       "int", std::strlen("int")) == 0);
    vj_workflow_ir_destroy(nested_applied_schema_member_workflow);
    arena_destroy(nested_applied_schema_member_arena);

    Arena* invalid_nested_applied_schema_member_arena = arena_create(64 * 1024);
    assert(invalid_nested_applied_schema_member_arena != nullptr);
    ASTProgram* invalid_nested_applied_schema_member_program = parse(
        invalid_nested_applied_schema_member_arena,
        "struct InnerValue<T> { value: T, }\n"
        "struct Envelope<T> { payload: InnerValue<T>, }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input payload: Envelope<int>\n"
        "  output memberResult from identity<Envelope<int>>(payload).payload.missing;\n"
        "}\n");
    assert(!analyze(invalid_nested_applied_schema_member_arena,
                    invalid_nested_applied_schema_member_program));
    arena_destroy(invalid_nested_applied_schema_member_arena);

    Arena* implicit_generic_member_arena = arena_create(64 * 1024);
    assert(implicit_generic_member_arena != nullptr);
    ASTProgram* implicit_generic_member_program = parse(
        implicit_generic_member_arena,
        "struct Payload { value: int }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  output memberResult from identity(Payload {value: 41}).value;\n"
        "}\n");
    assert(analyze(implicit_generic_member_arena, implicit_generic_member_program));
    VjWorkflowCompileResult implicit_generic_member_result{};
    assert(vj_workflow_compile_program(
               implicit_generic_member_program, "release", std::strlen("release"),
               &implicit_generic_member_result) == nullptr &&
           implicit_generic_member_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    arena_destroy(implicit_generic_member_arena);

    Arena* dynamic_result_index_arena = arena_create(64 * 1024);
    assert(dynamic_result_index_arena != nullptr);
    ASTProgram* dynamic_result_index_program = parse(
        dynamic_result_index_arena,
        "struct IndexedEnvelope<T> { history: [T] }\n"
        "func makeIndexedEnvelope() -> IndexedEnvelope<int> {\n"
        "  return IndexedEnvelope {history: [41, 42]}\n"
        "}\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input position: int\n"
        "  output memberResult from identity<IndexedEnvelope<int>>(makeIndexedEnvelope()).history[position];\n"
        "}\n");
    assert(analyze(dynamic_result_index_arena, dynamic_result_index_program));
    VjWorkflowCompileResult dynamic_result_index_result{};
    VjWorkflowIr* dynamic_result_index_workflow = vj_workflow_compile_program(
        dynamic_result_index_program, "release", std::strlen("release"),
        &dynamic_result_index_result);
    assert(dynamic_result_index_workflow != nullptr &&
           dynamic_result_index_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_index_workflow, 1) == 3);
    const VjWorkflowOperationId dynamic_result_index_evaluator_id =
        vj_workflow_ir_block_operation_at(dynamic_result_index_workflow, 1, 1);
    VjWorkflowOperationSpec dynamic_result_index_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_index_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_index_workflow, 1, 2),
               &dynamic_result_index_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_result_index_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_result_index_output.argument_count == 1 &&
           dynamic_result_index_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_result_index_output.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_result_index_evaluator_id) &&
           dynamic_result_index_output.arguments[0].member_path_length == std::strlen("history") &&
           std::memcmp(dynamic_result_index_output.arguments[0].member_path, "history",
                       dynamic_result_index_output.arguments[0].member_path_length) == 0 &&
           dynamic_result_index_output.arguments[0].member_type_name_length == std::strlen("int") &&
           std::memcmp(dynamic_result_index_output.arguments[0].member_type_name, "int",
                       dynamic_result_index_output.arguments[0].member_type_name_length) == 0 &&
           vj_workflow_ir_validate(dynamic_result_index_workflow).error == VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_result_index_output.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    vj_workflow_ir_destroy(dynamic_result_index_workflow);
    arena_destroy(dynamic_result_index_arena);

    Arena* dynamic_result_indexes_arena = arena_create(64 * 1024);
    assert(dynamic_result_indexes_arena != nullptr);
    ASTProgram* dynamic_result_indexes_program = parse(
        dynamic_result_indexes_arena,
        "struct MatrixEnvelope { matrix: [[int]] }\n"
        "func makeMatrix() -> MatrixEnvelope {\n"
        "  return MatrixEnvelope {matrix: [[11, 12], [21, 22]]}\n"
        "}\n"
        "func release() {\n"
        "  input row: int\n"
        "  input column: int\n"
        "  output selected from makeMatrix().matrix[row][column]\n"
        "}\n");
    assert(analyze(dynamic_result_indexes_arena, dynamic_result_indexes_program));
    VjWorkflowCompileResult dynamic_result_indexes_result{};
    VjWorkflowIr* dynamic_result_indexes_workflow = vj_workflow_compile_program(
        dynamic_result_indexes_program, "release", std::strlen("release"),
        &dynamic_result_indexes_result);
    assert(dynamic_result_indexes_workflow != nullptr &&
           dynamic_result_indexes_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_indexes_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_result_indexes_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_indexes_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_indexes_workflow, 1, 1),
               &dynamic_result_indexes_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_result_indexes_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_result_indexes_output.arguments[0].member_path_length ==
               std::strlen("matrix") &&
           std::memcmp(dynamic_result_indexes_output.arguments[0].member_path, "matrix",
                       dynamic_result_indexes_output.arguments[0].member_path_length) == 0 &&
           dynamic_result_indexes_output.arguments[0].member_type_name_length == std::strlen("int") &&
           vj_workflow_ir_validate(dynamic_result_indexes_workflow).error == VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_result_indexes_output.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "row");
    expect_dynamic_result_selector(
        dynamic_result_indexes_output.arguments[0], 1,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column");
    vj_workflow_ir_destroy(dynamic_result_indexes_workflow);
    arena_destroy(dynamic_result_indexes_arena);

    Arena* dynamic_result_triple_indexes_arena = arena_create(64 * 1024);
    assert(dynamic_result_triple_indexes_arena != nullptr);
    ASTProgram* dynamic_result_triple_indexes_program = parse(
        dynamic_result_triple_indexes_arena,
        "struct CubeEnvelope { cube: [[[int]]] }\n"
        "func makeCube() -> CubeEnvelope {\n"
        "  return CubeEnvelope {cube: [[[111, 112], [121, 122]], [[211, 212], [221, 222]]]}\n"
        "}\n"
        "func release() {\n"
        "  input row: int\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  output selected from makeCube().cube[row][layer][column]\n"
        "}\n");
    assert(analyze(dynamic_result_triple_indexes_arena, dynamic_result_triple_indexes_program));
    VjWorkflowCompileResult dynamic_result_triple_indexes_result{};
    VjWorkflowIr* dynamic_result_triple_indexes_workflow = vj_workflow_compile_program(
        dynamic_result_triple_indexes_program, "release", std::strlen("release"),
        &dynamic_result_triple_indexes_result);
    assert(dynamic_result_triple_indexes_workflow != nullptr &&
           dynamic_result_triple_indexes_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_triple_indexes_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_result_triple_indexes_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_triple_indexes_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_triple_indexes_workflow, 1, 1),
               &dynamic_result_triple_indexes_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_result_triple_indexes_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_result_triple_indexes_output.arguments[0].member_type_name_length ==
               std::strlen("int") &&
           vj_workflow_ir_validate(dynamic_result_triple_indexes_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_result_triple_indexes_output.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "row");
    expect_dynamic_result_selector(
        dynamic_result_triple_indexes_output.arguments[0], 1,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer");
    expect_dynamic_result_selector(
        dynamic_result_triple_indexes_output.arguments[0], 2,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column");
    vj_workflow_ir_destroy(dynamic_result_triple_indexes_workflow);
    arena_destroy(dynamic_result_triple_indexes_arena);

    Arena* invalid_dynamic_result_four_indexes_arena = arena_create(64 * 1024);
    assert(invalid_dynamic_result_four_indexes_arena != nullptr);
    ASTProgram* invalid_dynamic_result_four_indexes_program = parse(
        invalid_dynamic_result_four_indexes_arena,
        "struct HyperCube { cube: [[[[int]]] ] }\n"
        "func makeHyperCube() -> HyperCube {\n"
        "  return HyperCube {cube: [[[[1]]]]}\n"
        "}\n"
        "func release() {\n"
        "  input a: int\n"
        "  input b: int\n"
        "  input c: int\n"
        "  input d: int\n"
        "  output selected from makeHyperCube().cube[a][b][c][d]\n"
        "}\n");
    assert(analyze(invalid_dynamic_result_four_indexes_arena,
                   invalid_dynamic_result_four_indexes_program));
    VjWorkflowCompileResult invalid_dynamic_result_four_indexes_result{};
    VjWorkflowIr* invalid_dynamic_result_four_indexes_workflow =
        vj_workflow_compile_program(invalid_dynamic_result_four_indexes_program, "release",
                                    std::strlen("release"),
                                    &invalid_dynamic_result_four_indexes_result);
    assert(invalid_dynamic_result_four_indexes_workflow != nullptr &&
           invalid_dynamic_result_four_indexes_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationSpec dynamic_result_four_indexes_output{};
    assert(vj_workflow_ir_get_operation_spec(
               invalid_dynamic_result_four_indexes_workflow,
               vj_workflow_ir_block_operation_at(
                   invalid_dynamic_result_four_indexes_workflow, 1, 1),
               &dynamic_result_four_indexes_output) == VJ_WORKFLOW_IR_OK);
    assert(dynamic_result_four_indexes_output.arguments[0].dynamic_result_selector_count == 4);
    assert(vj_workflow_ir_validate(invalid_dynamic_result_four_indexes_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(invalid_dynamic_result_four_indexes_workflow);
    arena_destroy(invalid_dynamic_result_four_indexes_arena);

    Arena* invalid_dynamic_result_index_arena = arena_create(64 * 1024);
    assert(invalid_dynamic_result_index_arena != nullptr);
    ASTProgram* invalid_dynamic_result_index_program = parse(
        invalid_dynamic_result_index_arena,
        "struct IndexedEnvelope<T> { history: [T] }\n"
        "func makeIndexedEnvelope() -> IndexedEnvelope<int> {\n"
        "  return IndexedEnvelope {history: [41, 42]}\n"
        "}\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input position: float\n"
        "  output memberResult from identity<IndexedEnvelope<int>>(makeIndexedEnvelope()).history[position];\n"
        "}\n");
    assert(!analyze(invalid_dynamic_result_index_arena, invalid_dynamic_result_index_program));
    arena_destroy(invalid_dynamic_result_index_arena);

    Arena* dynamic_named_aggregate_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_program = parse(
        dynamic_named_aggregate_arena,
        "struct Payload { value: int }\n"
        "func identity<T>(value: T) -> T { return value }\n"
        "func release() {\n"
        "  input value: int\n"
        "  output namedResult from identity<Payload>(Payload {value: value});\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_arena, dynamic_named_aggregate_program));
    VjWorkflowCompileResult dynamic_named_aggregate_result{};
    VjWorkflowIr* dynamic_named_aggregate_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_program, "release", std::strlen("release"),
        &dynamic_named_aggregate_result);
    assert(dynamic_named_aggregate_workflow == nullptr &&
           dynamic_named_aggregate_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    arena_destroy(dynamic_named_aggregate_arena);

    Arena* nested_runtime_expression_arena = arena_create(64 * 1024);
    assert(nested_runtime_expression_arena != nullptr);
    ASTProgram* nested_runtime_expression_program = parse(nested_runtime_expression_arena,
        "func increment(value: int) -> int { return value + 1 }\n"
        "func doubleValue(value: int) -> int { return value * 2 }\n"
        "activity consume(value: int) effect external;\n"
        "func release() { consume(doubleValue(increment(40))) }\n");
    assert(analyze(nested_runtime_expression_arena,
                   nested_runtime_expression_program));
    VjWorkflowCompileResult nested_runtime_expression_result{};
    VjWorkflowIr* nested_runtime_expression_workflow = vj_workflow_compile_program(
        nested_runtime_expression_program, "release", std::strlen("release"),
        &nested_runtime_expression_result);
    assert(nested_runtime_expression_workflow != nullptr &&
           nested_runtime_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(nested_runtime_expression_workflow, 1) == 3);
    const VjWorkflowOperationId inner_evaluator_id =
        vj_workflow_ir_block_operation_at(nested_runtime_expression_workflow, 1, 0);
    const VjWorkflowOperationId outer_evaluator_id =
        vj_workflow_ir_block_operation_at(nested_runtime_expression_workflow, 1, 1);
    const VjWorkflowOperationId nested_consumer_id =
        vj_workflow_ir_block_operation_at(nested_runtime_expression_workflow, 1, 2);
    VjWorkflowOperationSpec inner_evaluator{};
    VjWorkflowOperationSpec outer_evaluator{};
    VjWorkflowOperationSpec nested_consumer{};
    assert(vj_workflow_ir_get_operation_spec(nested_runtime_expression_workflow,
                                              inner_evaluator_id,
                                              &inner_evaluator) == VJ_WORKFLOW_IR_OK &&
           inner_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           inner_evaluator.binding_length == std::strlen("increment") &&
           std::memcmp(inner_evaluator.binding, "increment",
                       inner_evaluator.binding_length) == 0 &&
           inner_evaluator.argument_count == 1 &&
           inner_evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           inner_evaluator.arguments[0].integer_value == 40);
    assert(vj_workflow_ir_get_operation_spec(nested_runtime_expression_workflow,
                                              outer_evaluator_id,
                                              &outer_evaluator) == VJ_WORKFLOW_IR_OK &&
           outer_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           outer_evaluator.binding_length == std::strlen("doubleValue") &&
           std::memcmp(outer_evaluator.binding, "doubleValue",
                       outer_evaluator.binding_length) == 0 &&
           outer_evaluator.argument_count == 1 &&
           outer_evaluator.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           outer_evaluator.arguments[0].integer_value ==
               static_cast<int64_t>(inner_evaluator_id));
    assert(vj_workflow_ir_get_operation_spec(nested_runtime_expression_workflow,
                                              nested_consumer_id,
                                              &nested_consumer) == VJ_WORKFLOW_IR_OK &&
           nested_consumer.kind == VJ_WORKFLOW_OPERATION_TASK &&
           nested_consumer.argument_count == 1 &&
           nested_consumer.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           nested_consumer.arguments[0].integer_value ==
               static_cast<int64_t>(outer_evaluator_id) &&
           vj_workflow_ir_validate(nested_runtime_expression_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(nested_runtime_expression_workflow);
    arena_destroy(nested_runtime_expression_arena);

    Arena* activity_expression_arena = arena_create(64 * 1024);
    assert(activity_expression_arena != nullptr);
    ASTProgram* activity_expression_program = parse(activity_expression_arena,
        "activity produce(value: int) -> int effect external;\n"
        "activity consume(value: int) effect external;\n"
        "func release() { consume(produce(41)) }\n");
    assert(analyze(activity_expression_arena, activity_expression_program));
    VjWorkflowCompileResult activity_expression_result{};
    VjWorkflowIr* activity_expression_workflow = vj_workflow_compile_program(
        activity_expression_program, "release", std::strlen("release"),
        &activity_expression_result);
    assert(activity_expression_workflow != nullptr &&
           activity_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(activity_expression_workflow, 1) == 2);
    const VjWorkflowOperationId produced_activity_id =
        vj_workflow_ir_block_operation_at(activity_expression_workflow, 1, 0);
    const VjWorkflowOperationId consuming_activity_id =
        vj_workflow_ir_block_operation_at(activity_expression_workflow, 1, 1);
    VjWorkflowActivitySpec produced_activity{};
    VjWorkflowOperationSpec consuming_activity{};
    assert(vj_workflow_ir_get_activity_spec(
               activity_expression_workflow, produced_activity_id,
               &produced_activity) == VJ_WORKFLOW_IR_OK &&
           produced_activity.host_bound &&
           produced_activity.result_type_name_length == 3 &&
           std::memcmp(produced_activity.result_type_name, "int", 3) == 0 &&
           vj_workflow_ir_get_operation_spec(
               activity_expression_workflow, consuming_activity_id,
               &consuming_activity) == VJ_WORKFLOW_IR_OK &&
           consuming_activity.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           consuming_activity.arguments[0].integer_value ==
               static_cast<int64_t>(produced_activity_id) &&
           vj_workflow_ir_validate(activity_expression_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(activity_expression_workflow);
    arena_destroy(activity_expression_arena);

    Arena* activity_sink_expression_arena = arena_create(64 * 1024);
    assert(activity_sink_expression_arena != nullptr);
    ASTProgram* activity_sink_expression_program = parse(activity_sink_expression_arena,
        "activity produce(value: int) -> int effect external;\n"
        "func release() {\n"
        "  output produced from produce(2)\n"
        "  publish produce(2) as published\n"
        "  artifact packaged from produce(2)\n"
        "}\n");
    assert(analyze(activity_sink_expression_arena, activity_sink_expression_program));
    VjWorkflowCompileResult activity_sink_expression_result{};
    VjWorkflowIr* activity_sink_expression_workflow = vj_workflow_compile_program(
        activity_sink_expression_program, "release", std::strlen("release"),
        &activity_sink_expression_result);
    assert(activity_sink_expression_workflow != nullptr &&
           activity_sink_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(activity_sink_expression_workflow, 1) == 6);
    for (size_t index = 0; index < 6; index += 2) {
        VjWorkflowOperationSpec producer{};
        VjWorkflowOperationSpec sink{};
        const VjWorkflowOperationId producer_id =
            vj_workflow_ir_block_operation_at(activity_sink_expression_workflow, 1, index);
        const VjWorkflowOperationId sink_id =
            vj_workflow_ir_block_operation_at(activity_sink_expression_workflow, 1, index + 1);
        assert(vj_workflow_ir_get_operation_spec(
                   activity_sink_expression_workflow, producer_id, &producer) == VJ_WORKFLOW_IR_OK &&
               producer.kind == VJ_WORKFLOW_OPERATION_TASK &&
               vj_workflow_ir_get_operation_spec(
                   activity_sink_expression_workflow, sink_id, &sink) == VJ_WORKFLOW_IR_OK &&
               (sink.kind == VJ_WORKFLOW_OPERATION_OUTPUT ||
                sink.kind == VJ_WORKFLOW_OPERATION_PUBLISH ||
                sink.kind == VJ_WORKFLOW_OPERATION_ARTIFACT) &&
               sink.argument_count == 1 &&
               sink.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               sink.arguments[0].integer_value == static_cast<int64_t>(producer_id));
    }
    assert(vj_workflow_ir_validate(activity_sink_expression_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(activity_sink_expression_workflow);
    arena_destroy(activity_sink_expression_arena);

    Arena* activity_binary_sink_arena = arena_create(64 * 1024);
    assert(activity_binary_sink_arena != nullptr);
    ASTProgram* activity_binary_sink_program = parse(activity_binary_sink_arena,
        "activity produce(value: int) -> int effect external;\n"
        "func release() {\n"
        "  output produced from produce(2) + 1\n"
        "  publish produce(2) + 1 as published\n"
        "  artifact packaged from produce(2) + 1\n"
        "}\n");
    assert(analyze(activity_binary_sink_arena, activity_binary_sink_program));
    VjWorkflowCompileResult activity_binary_sink_result{};
    VjWorkflowIr* activity_binary_sink_workflow = vj_workflow_compile_program(
        activity_binary_sink_program, "release", std::strlen("release"),
        &activity_binary_sink_result);
    assert(activity_binary_sink_workflow != nullptr &&
           activity_binary_sink_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(activity_binary_sink_workflow, 1) == 9);
    for (size_t index = 0; index < 9; index += 3) {
        VjWorkflowOperationSpec producer{};
        VjWorkflowOperationSpec evaluator{};
        VjWorkflowOperationSpec sink{};
        const VjWorkflowOperationId producer_id =
            vj_workflow_ir_block_operation_at(activity_binary_sink_workflow, 1, index);
        const VjWorkflowOperationId evaluator_id =
            vj_workflow_ir_block_operation_at(activity_binary_sink_workflow, 1, index + 1);
        assert(vj_workflow_ir_get_operation_spec(
                   activity_binary_sink_workflow, producer_id, &producer) == VJ_WORKFLOW_IR_OK &&
               producer.kind == VJ_WORKFLOW_OPERATION_TASK &&
               vj_workflow_ir_get_operation_spec(
                   activity_binary_sink_workflow,
                   evaluator_id,
                   &evaluator) == VJ_WORKFLOW_IR_OK &&
               evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
               evaluator.argument_count == 2 &&
               evaluator.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               evaluator.arguments[0].integer_value == static_cast<int64_t>(producer_id) &&
               vj_workflow_ir_get_operation_spec(
                   activity_binary_sink_workflow,
                   vj_workflow_ir_block_operation_at(activity_binary_sink_workflow, 1, index + 2),
                   &sink) == VJ_WORKFLOW_IR_OK &&
               sink.argument_count == 1 &&
               sink.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
               sink.arguments[0].integer_value == static_cast<int64_t>(evaluator_id));
    }
    assert(vj_workflow_ir_validate(activity_binary_sink_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(activity_binary_sink_workflow);
    arena_destroy(activity_binary_sink_arena);

    Arena* primitive_activity_result_arena = arena_create(64 * 1024);
    assert(primitive_activity_result_arena != nullptr);
    ASTProgram* primitive_activity_result_program = parse(primitive_activity_result_arena,
        "activity produceFloat(value: int) -> float effect external;\n"
        "activity produceBool(value: int) -> bool effect external;\n"
        "func release() {\n"
        "  output floatValue from produceFloat(2) + 1.5\n"
        "  publish produceBool(2) && true as boolValue\n"
        "}\n");
    assert(analyze(primitive_activity_result_arena, primitive_activity_result_program));
    VjWorkflowCompileResult primitive_activity_result_compile{};
    VjWorkflowIr* primitive_activity_result_workflow = vj_workflow_compile_program(
        primitive_activity_result_program, "release", std::strlen("release"),
        &primitive_activity_result_compile);
    assert(primitive_activity_result_workflow != nullptr &&
           primitive_activity_result_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(primitive_activity_result_workflow, 1) == 6);
    const char* expected_bindings[] = {
        "produceFloat", "__vj.workflow.binary.float.add", "floatValue",
        "produceBool", "__vj.workflow.binary.bool.and", "boolValue"};
    for (size_t index = 0; index < 6; ++index) {
        VjWorkflowOperationSpec operation{};
        const VjWorkflowOperationId id =
            vj_workflow_ir_block_operation_at(primitive_activity_result_workflow, 1, index);
        assert(vj_workflow_ir_get_operation_spec(
                   primitive_activity_result_workflow, id, &operation) == VJ_WORKFLOW_IR_OK &&
               operation.binding_length == std::strlen(expected_bindings[index]) &&
               std::memcmp(operation.binding, expected_bindings[index],
                           operation.binding_length) == 0);
        if (index == 1 || index == 4) {
            assert(operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                   operation.arguments[0].integer_value == static_cast<int64_t>(id - 1));
        }
    }
    assert(vj_workflow_ir_validate(primitive_activity_result_workflow).error ==
           VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(primitive_activity_result_workflow);
    arena_destroy(primitive_activity_result_arena);

    Arena* void_activity_expression_arena = arena_create(64 * 1024);
    assert(void_activity_expression_arena != nullptr);
    ASTProgram* void_activity_expression_program = parse(void_activity_expression_arena,
        "activity produce(value: int) effect external;\n"
        "activity consume(value: int) effect external;\n"
        "func release() { consume(produce(41)) }\n");
    assert(!analyze(void_activity_expression_arena, void_activity_expression_program));
    arena_destroy(void_activity_expression_arena);

    Arena* object_expression_arena = arena_create(64 * 1024);
    assert(object_expression_arena != nullptr);
    ASTProgram* object_expression_program = parse(object_expression_arena,
        "func makeObject() -> object { return {value: 41} }\n"
        "activity consumeObject(value: object) effect external;\n"
        "func release() { consumeObject(makeObject()) }\n");
    assert(analyze(object_expression_arena, object_expression_program));
    VjWorkflowCompileResult object_expression_result{};
    VjWorkflowIr* object_expression_workflow = vj_workflow_compile_program(
        object_expression_program, "release", std::strlen("release"),
        &object_expression_result);
    assert(object_expression_workflow != nullptr &&
           object_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(object_expression_workflow, 1) == 2);
    VjWorkflowOperationSpec object_evaluator{};
    VjWorkflowOperationSpec object_consumer{};
    assert(vj_workflow_ir_get_operation_spec(
               object_expression_workflow,
               vj_workflow_ir_block_operation_at(object_expression_workflow, 1, 0),
               &object_evaluator) == VJ_WORKFLOW_IR_OK &&
           object_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(object_evaluator.binding, object_evaluator.binding_length) ==
               "makeObject");
    assert(vj_workflow_ir_get_operation_spec(
               object_expression_workflow,
               vj_workflow_ir_block_operation_at(object_expression_workflow, 1, 1),
               &object_consumer) == VJ_WORKFLOW_IR_OK &&
           object_consumer.kind == VJ_WORKFLOW_OPERATION_TASK &&
           object_consumer.argument_count == 1 &&
           object_consumer.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           object_consumer.arguments[0].integer_value ==
               static_cast<int64_t>(object_evaluator.id));
    vj_workflow_ir_destroy(object_expression_workflow);
    arena_destroy(object_expression_arena);

    Arena* nested_object_expression_arena = arena_create(64 * 1024);
    assert(nested_object_expression_arena != nullptr);
    ASTProgram* nested_object_expression_program = parse(
        nested_object_expression_arena,
        "func makeObject() -> object { return {value: 41} }\n"
        "func objectSize(value: object) -> int { return 1 }\n"
        "activity consume(value: int) effect external;\n"
        "func release() { consume(objectSize(makeObject())) }\n");
    assert(analyze(nested_object_expression_arena,
                   nested_object_expression_program));
    VjWorkflowCompileResult nested_object_expression_result{};
    VjWorkflowIr* nested_object_expression_workflow = vj_workflow_compile_program(
        nested_object_expression_program, "release", std::strlen("release"),
        &nested_object_expression_result);
    assert(nested_object_expression_workflow != nullptr &&
           nested_object_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(nested_object_expression_workflow, 1) == 3);
    vj_workflow_ir_destroy(nested_object_expression_workflow);
    arena_destroy(nested_object_expression_arena);

    Arena* generic_object_expression_arena = arena_create(64 * 1024);
    assert(generic_object_expression_arena != nullptr);
    ASTProgram* generic_object_expression_program = parse(
        generic_object_expression_arena,
        "func identity<T>(value: T) -> T { return value }\n"
        "activity consumeObject(value: object) effect external;\n"
        "func release() { consumeObject(identity<object>({value: 41})) }\n");
    assert(analyze(generic_object_expression_arena,
                   generic_object_expression_program));
    VjWorkflowCompileResult generic_object_expression_result{};
    VjWorkflowIr* generic_object_expression_workflow = vj_workflow_compile_program(
        generic_object_expression_program, "release", std::strlen("release"),
        &generic_object_expression_result);
    assert(generic_object_expression_workflow != nullptr &&
           generic_object_expression_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(generic_object_expression_workflow, 1) == 2);
    vj_workflow_ir_destroy(generic_object_expression_workflow);
    arena_destroy(generic_object_expression_arena);

    Arena* implicit_generic_expression_arena = arena_create(64 * 1024);
    assert(implicit_generic_expression_arena != nullptr);
    ASTProgram* implicit_generic_expression_program = parse(
        implicit_generic_expression_arena,
        "func identity<T>(value: T) -> T { return value }\n"
        "activity consumeObject(value: object) effect external;\n"
        "func release() { consumeObject(identity({value: 41})) }\n");
    assert(analyze(implicit_generic_expression_arena,
                   implicit_generic_expression_program));
    VjWorkflowCompileResult implicit_generic_expression_result{};
    assert(vj_workflow_compile_program(
               implicit_generic_expression_program, "release", std::strlen("release"),
               &implicit_generic_expression_result) == nullptr &&
           implicit_generic_expression_result.error ==
               VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    arena_destroy(implicit_generic_expression_arena);

    ASTProgram* program = parse(arena,
        "activity prepare() effect local {}\n"
        "activity publish() effect local {}\n"
        "activity ship(value: int) effect local {}\n"
        "activity enable(enabled: bool) effect local {}\n"
        "func release() {\n"
        "  prepare\n"
        "  parallel:\n"
        "    publish\n"
        "    ship() with 7\n"
        "    enable() with true\n"
        "}\n");
    assert(analyze(arena, program));

    VjWorkflowCompileResult result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &result);
    assert(workflow != nullptr && result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 2);
    expect_activity(workflow, 0, "prepare");
    const VjWorkflowOperationId parallel_id = vj_workflow_ir_block_operation_at(workflow, 1, 1);
    VjWorkflowOperationSpec parallel{};
    assert(vj_workflow_ir_get_operation_spec(workflow, parallel_id, &parallel) == VJ_WORKFLOW_IR_OK);
    assert(parallel.kind == VJ_WORKFLOW_OPERATION_PARALLEL);
    assert(vj_workflow_ir_operation_child_count(workflow, parallel_id) == 3);
    {
        VjWorkflowChildBlock branch{};
        assert(vj_workflow_ir_operation_child_at(workflow, parallel_id, 1, &branch) ==
               VJ_WORKFLOW_IR_OK);
        const VjWorkflowOperationId parallel_task_id =
            vj_workflow_ir_block_operation_at(workflow, branch.block_id, 0);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, parallel_task_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        assert(operation.argument_count == 1 && operation.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_INTEGER && operation.arguments[0].integer_value == 7);
    }
    {
        VjWorkflowChildBlock branch{};
        assert(vj_workflow_ir_operation_child_at(workflow, parallel_id, 2, &branch) ==
               VJ_WORKFLOW_IR_OK);
        const VjWorkflowOperationId parallel_task_id =
            vj_workflow_ir_block_operation_at(workflow, branch.block_id, 0);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, parallel_task_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        assert(operation.argument_count == 1 && operation.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_BOOLEAN && operation.arguments[0].boolean_value);
    }

    vj_workflow_ir_destroy(workflow);
    arena_destroy(arena);

    Arena* nested_parallel_arena = arena_create(64 * 1024);
    assert(nested_parallel_arena != nullptr);
    ASTProgram* nested_parallel_program = parse(nested_parallel_arena,
        "activity outer() effect local {}\n"
        "activity innerA() effect local {}\n"
        "activity innerB() effect local {}\n"
        "func release() {\n"
        "  parallel:\n"
        "    outer\n"
        "    parallel:\n"
        "      innerA\n"
        "      innerB\n"
        "}\n");
    assert(analyze(nested_parallel_arena, nested_parallel_program));
    VjWorkflowCompileResult nested_parallel_result{};
    VjWorkflowIr* nested_parallel_workflow = vj_workflow_compile_program(
        nested_parallel_program, "release", 7, &nested_parallel_result);
    assert(nested_parallel_workflow != nullptr &&
           nested_parallel_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowOperationId outer_parallel_id =
        vj_workflow_ir_block_operation_at(nested_parallel_workflow, 1, 0);
    VjWorkflowOperationSpec outer_parallel{};
    assert(vj_workflow_ir_get_operation_spec(nested_parallel_workflow, outer_parallel_id,
                                             &outer_parallel) == VJ_WORKFLOW_IR_OK);
    assert(outer_parallel.kind == VJ_WORKFLOW_OPERATION_PARALLEL &&
           outer_parallel.source.line == 5 && outer_parallel.source.end_line == 6 &&
           vj_workflow_ir_operation_child_count(nested_parallel_workflow,
                                                 outer_parallel_id) == 2);
    VjWorkflowChildBlock nested_branch{};
    assert(vj_workflow_ir_operation_child_at(nested_parallel_workflow, outer_parallel_id, 1,
                                             &nested_branch) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationId nested_parallel_id =
        vj_workflow_ir_block_operation_at(nested_parallel_workflow, nested_branch.block_id, 0);
    VjWorkflowOperationSpec nested_parallel{};
    assert(vj_workflow_ir_get_operation_spec(nested_parallel_workflow, nested_parallel_id,
                                             &nested_parallel) == VJ_WORKFLOW_IR_OK);
    assert(nested_parallel.kind == VJ_WORKFLOW_OPERATION_PARALLEL &&
           nested_parallel.source.line == 7 && nested_parallel.source.end_line == 8 &&
           vj_workflow_ir_operation_child_count(nested_parallel_workflow,
                                                 nested_parallel_id) == 2);
    vj_workflow_ir_destroy(nested_parallel_workflow);
    arena_destroy(nested_parallel_arena);

    Arena* empty_parallel_arena = arena_create(64 * 1024);
    assert(empty_parallel_arena != nullptr);
    expect_parse_error(empty_parallel_arena,
        "func release() {\n"
        "  parallel:\n"
        "}\n");
    arena_destroy(empty_parallel_arena);

    Arena* composition_arena = arena_create(64 * 1024);
    assert(composition_arena != nullptr);
    ASTProgram* composition_program = parse(composition_arena,
        "func isApproved() -> bool { return true }\n"
        "activity prepare() effect local {}\n"
        "activity publish() effect local {}\n"
        "func release() {\n"
        "  join all:\n"
        "    prepare\n"
        "    publish\n"
        "  join any:\n"
        "    prepare\n"
        "    publish\n"
        "  race firstSuccess:\n"
        "    prepare\n"
        "    publish\n"
        "  choose:\n"
        "    when isApproved():\n"
        "      prepare\n"
        "    else:\n"
        "      publish\n"
        "}\n");
    assert(analyze(composition_arena, composition_program));
    VjWorkflowCompileResult composition_result{};
    VjWorkflowIr* composition_workflow = vj_workflow_compile_program(
        composition_program, "release", 7, &composition_result);
    assert(composition_workflow != nullptr && composition_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(composition_workflow, 1) == 4);
    const VjWorkflowOperationId join_id =
        vj_workflow_ir_block_operation_at(composition_workflow, 1, 0);
    const VjWorkflowOperationId join_any_id =
        vj_workflow_ir_block_operation_at(composition_workflow, 1, 1);
    const VjWorkflowOperationId race_id =
        vj_workflow_ir_block_operation_at(composition_workflow, 1, 2);
    const VjWorkflowOperationId choose_id =
        vj_workflow_ir_block_operation_at(composition_workflow, 1, 3);
    VjWorkflowOperationSpec composition_operation{};
    assert(vj_workflow_ir_get_operation_spec(composition_workflow, join_id,
                                             &composition_operation) == VJ_WORKFLOW_IR_OK);
    assert(composition_operation.kind == VJ_WORKFLOW_OPERATION_JOIN &&
           composition_operation.numeric_value == VJ_WORKFLOW_JOIN_MODE_ALL &&
           vj_workflow_ir_operation_child_count(composition_workflow, join_id) == 2);
    assert(vj_workflow_ir_get_operation_spec(composition_workflow, join_any_id,
                                             &composition_operation) == VJ_WORKFLOW_IR_OK);
    assert(composition_operation.kind == VJ_WORKFLOW_OPERATION_JOIN &&
           composition_operation.numeric_value == VJ_WORKFLOW_JOIN_MODE_ANY &&
           vj_workflow_ir_operation_child_count(composition_workflow, join_any_id) == 2);
    assert(vj_workflow_ir_get_operation_spec(composition_workflow, race_id,
                                             &composition_operation) == VJ_WORKFLOW_IR_OK);
    assert(composition_operation.kind == VJ_WORKFLOW_OPERATION_RACE &&
           composition_operation.numeric_value == VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS &&
           vj_workflow_ir_operation_child_count(composition_workflow, race_id) == 2);
    assert(vj_workflow_ir_get_operation_spec(composition_workflow, choose_id,
                                             &composition_operation) == VJ_WORKFLOW_IR_OK);
    assert(composition_operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE &&
           vj_workflow_ir_choice_arm_count(composition_workflow, choose_id) == 2);
    VjWorkflowChoiceArm first_arm{};
    VjWorkflowChoiceArm else_arm{};
    assert(vj_workflow_ir_choice_arm_at(composition_workflow, choose_id, 0, &first_arm) ==
           VJ_WORKFLOW_IR_OK);
    assert(!first_arm.is_else && first_arm.binding_length == std::strlen("isApproved") &&
           std::memcmp(first_arm.binding, "isApproved", first_arm.binding_length) == 0);
    assert(vj_workflow_ir_choice_arm_at(composition_workflow, choose_id, 1, &else_arm) ==
           VJ_WORKFLOW_IR_OK);
    assert(else_arm.is_else && else_arm.binding == nullptr && else_arm.binding_length == 0);
    vj_workflow_ir_destroy(composition_workflow);
    arena_destroy(composition_arena);

    Arena* expression_choice_arena = arena_create(64 * 1024);
    assert(expression_choice_arena != nullptr);
    ASTProgram* expression_choice_program = parse(expression_choice_arena,
        "activity prepare() effect local {}\n"
        "activity publish() effect local {}\n"
        "func release() {\n"
        "  choose:\n"
        "    when 1 < 2 && !false:\n"
        "      prepare\n"
        "    else:\n"
        "      publish\n"
        "}\n");
    assert(analyze(expression_choice_arena, expression_choice_program));
    VjWorkflowCompileResult expression_choice_result{};
    VjWorkflowIr* expression_choice_workflow = vj_workflow_compile_program(
        expression_choice_program, "release", 7, &expression_choice_result);
    assert(expression_choice_workflow != nullptr &&
           expression_choice_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(expression_choice_workflow, 1) == 4);
    const VjWorkflowOperationId expression_evaluate_id =
        vj_workflow_ir_block_operation_at(expression_choice_workflow, 1, 2);
    const VjWorkflowOperationId expression_choose_id =
        vj_workflow_ir_block_operation_at(expression_choice_workflow, 1, 3);
    VjWorkflowOperationSpec expression_operation{};
    assert(vj_workflow_ir_get_operation_spec(expression_choice_workflow,
                                             expression_evaluate_id,
                                             &expression_operation) == VJ_WORKFLOW_IR_OK);
    assert(expression_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE);
    assert(vj_workflow_ir_get_operation_spec(expression_choice_workflow,
                                             expression_choose_id,
                                             &expression_operation) == VJ_WORKFLOW_IR_OK);
    assert(expression_operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE);
    VjWorkflowChoiceArm expression_arm{};
    assert(vj_workflow_ir_choice_arm_at(expression_choice_workflow, expression_choose_id, 0,
                                        &expression_arm) == VJ_WORKFLOW_IR_OK);
    assert(!expression_arm.is_else && expression_arm.binding == nullptr &&
           expression_arm.binding_length == 0 &&
           expression_arm.condition_operation_id == expression_evaluate_id);
    vj_workflow_ir_destroy(expression_choice_workflow);
    arena_destroy(expression_choice_arena);

    Arena* evaluator_choice_arena = arena_create(64 * 1024);
    assert(evaluator_choice_arena != nullptr);
    ASTProgram* evaluator_choice_program = parse(evaluator_choice_arena,
        "func isPositive(value: int) -> bool { return value > 0 }\n"
        "func isEnabled(value: bool) -> bool { return value }\n"
        "func hasLabel(value: string) -> bool { return value == \"ready\" }\n"
        "activity approve() effect local {}\n"
        "activity reject() effect local {}\n"
        "func release() {\n"
        "  choose:\n"
        "    when isPositive(7):\n"
        "      approve\n"
        "    else:\n"
        "      reject\n"
        "  choose:\n"
        "    when isEnabled(true):\n"
        "      approve\n"
        "    else:\n"
        "      reject\n"
        "  choose:\n"
        "    when hasLabel(\"ready\"):\n"
        "      approve\n"
        "    else:\n"
        "      reject\n"
        "}\n");
    assert(analyze(evaluator_choice_arena, evaluator_choice_program));
    VjWorkflowCompileResult evaluator_choice_result{};
    VjWorkflowIr* evaluator_choice_workflow = vj_workflow_compile_program(
        evaluator_choice_program, "release", 7, &evaluator_choice_result);
    assert(evaluator_choice_workflow != nullptr &&
           evaluator_choice_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t evaluator_count = 0;
    size_t evaluator_choose_count = 0;
    for (size_t operation_index = 0;
         operation_index < vj_workflow_ir_block_operation_count(evaluator_choice_workflow, 1);
         ++operation_index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(evaluator_choice_workflow, 1, operation_index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(evaluator_choice_workflow, operation_id,
                                                 &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE) {
            ++evaluator_count;
        } else if (operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE) {
            ++evaluator_choose_count;
            VjWorkflowChoiceArm arm{};
            assert(vj_workflow_ir_choice_arm_at(evaluator_choice_workflow, operation_id, 0,
                                                &arm) == VJ_WORKFLOW_IR_OK &&
                   !arm.is_else && arm.condition_operation_id != 0);
        }
    }
    assert(evaluator_count == 3 && evaluator_choose_count == 3);
    vj_workflow_ir_destroy(evaluator_choice_workflow);
    arena_destroy(evaluator_choice_arena);

    Arena* activity_result_choice_arena = arena_create(64 * 1024);
    assert(activity_result_choice_arena != nullptr);
    ASTProgram* activity_result_choice_program = parse(activity_result_choice_arena,
        "func makeValue() -> int { return 1 }\n"
        "func isApproved(value: int) -> bool { return value > 0 }\n"
        "activity approve() effect local {}\n"
        "activity reject() effect local {}\n"
        "func release() {\n"
        "  choose:\n"
        "    when isApproved(makeValue()):\n"
        "      approve\n"
        "    else:\n"
        "      reject\n"
        "}\n");
    assert(analyze(activity_result_choice_arena, activity_result_choice_program));
    VjWorkflowCompileResult activity_result_choice_result{};
    VjWorkflowIr* activity_result_choice_workflow = vj_workflow_compile_program(
        activity_result_choice_program, "release", 7, &activity_result_choice_result);
    assert(activity_result_choice_workflow != nullptr &&
           activity_result_choice_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(activity_result_choice_workflow, 1) == 3);
    const VjWorkflowOperationId nested_value_evaluator_id =
        vj_workflow_ir_block_operation_at(activity_result_choice_workflow, 1, 0);
    const VjWorkflowOperationId nested_bool_evaluator_id =
        vj_workflow_ir_block_operation_at(activity_result_choice_workflow, 1, 1);
    const VjWorkflowOperationId activity_result_choose_id =
        vj_workflow_ir_block_operation_at(activity_result_choice_workflow, 1, 2);
    VjWorkflowOperationSpec activity_result_operation{};
    assert(vj_workflow_ir_get_operation_spec(activity_result_choice_workflow,
                                             nested_value_evaluator_id,
                                             &activity_result_operation) == VJ_WORKFLOW_IR_OK &&
           activity_result_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           activity_result_operation.argument_count == 0);
    assert(vj_workflow_ir_get_operation_spec(activity_result_choice_workflow,
                                             nested_bool_evaluator_id,
                                             &activity_result_operation) == VJ_WORKFLOW_IR_OK &&
           activity_result_operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           activity_result_operation.argument_count == 1 &&
           activity_result_operation.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           activity_result_operation.arguments[0].integer_value ==
               static_cast<int64_t>(nested_value_evaluator_id));
    assert(vj_workflow_ir_get_operation_spec(activity_result_choice_workflow,
                                             activity_result_choose_id,
                                             &activity_result_operation) == VJ_WORKFLOW_IR_OK &&
           activity_result_operation.kind == VJ_WORKFLOW_OPERATION_CHOOSE);
    VjWorkflowChoiceArm activity_result_arm{};
    assert(vj_workflow_ir_choice_arm_at(activity_result_choice_workflow,
                                        activity_result_choose_id, 0,
                                        &activity_result_arm) == VJ_WORKFLOW_IR_OK &&
           !activity_result_arm.is_else &&
           activity_result_arm.condition_operation_id == nested_bool_evaluator_id);
    vj_workflow_ir_destroy(activity_result_choice_workflow);
    arena_destroy(activity_result_choice_arena);

    Arena* fanout_arena = arena_create(64 * 1024);
    assert(fanout_arena != nullptr);
    ASTProgram* fanout_program = parse(fanout_arena,
        "activity process(value: any) effect local {}\n"
        "func release() {\n"
        "  foreach item in orders:\n"
        "    process(item)\n"
        "  parallelFor item in files limit 4:\n"
        "    process(item)\n"
        "}\n");
    assert(analyze(fanout_arena, fanout_program));
    VjWorkflowCompileResult fanout_result{};
    VjWorkflowIr* fanout_workflow = vj_workflow_compile_program(
        fanout_program, "release", 7, &fanout_result);
    assert(fanout_workflow != nullptr && fanout_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(fanout_workflow, 1) == 2);
    const VjWorkflowOperationId foreach_id = vj_workflow_ir_block_operation_at(fanout_workflow, 1, 0);
    const VjWorkflowOperationId parallel_for_id = vj_workflow_ir_block_operation_at(fanout_workflow, 1, 1);
    expect_iteration_activity(fanout_workflow, foreach_id, "orders", 1);
    expect_iteration_activity(fanout_workflow, parallel_for_id, "files", 4);
    vj_workflow_ir_destroy(fanout_workflow);
    arena_destroy(fanout_arena);

    Arena* map_reduce_arena = arena_create(64 * 1024);
    assert(map_reduce_arena != nullptr);
    ASTProgram* map_reduce_program = parse(map_reduce_arena,
        "activity normalize(value: any) -> int effect local { return 1 }\n"
        "activity mergeValues(left: int, right: int) -> int effect local { return left }\n"
        "func release() {\n"
        "  map item in records as normalized:\n"
        "    normalize(item)\n"
        "  reduce normalized with mergeValues as merged\n"
        "}\n");
    assert(analyze(map_reduce_arena, map_reduce_program));
    VjWorkflowCompileResult map_reduce_result{};
    VjWorkflowIr* map_reduce_workflow = vj_workflow_compile_program(
        map_reduce_program, "release", 7, &map_reduce_result);
    assert(map_reduce_workflow != nullptr && map_reduce_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(map_reduce_workflow, 1) == 2);
    const VjWorkflowOperationId map_id = vj_workflow_ir_block_operation_at(map_reduce_workflow, 1, 0);
    const VjWorkflowOperationId reduce_id = vj_workflow_ir_block_operation_at(map_reduce_workflow, 1, 1);
    VjWorkflowOperationSpec map_operation{};
    assert(vj_workflow_ir_get_operation_spec(map_reduce_workflow, map_id, &map_operation) == VJ_WORKFLOW_IR_OK);
    assert(map_operation.kind == VJ_WORKFLOW_OPERATION_MAP);
    assert(map_operation.binding_length == std::strlen("records"));
    assert(std::memcmp(map_operation.binding, "records", map_operation.binding_length) == 0);
    VjWorkflowMapSpec map_spec{};
    assert(vj_workflow_ir_get_map_spec(map_reduce_workflow, map_id, &map_spec) == VJ_WORKFLOW_IR_OK);
    assert(map_spec.result_binding_length == std::strlen("normalized"));
    assert(std::memcmp(map_spec.result_binding, "normalized", map_spec.result_binding_length) == 0);
    expect_iteration_activity(map_reduce_workflow, map_id, "records", 0,
                              VJ_WORKFLOW_OPERATION_MAP, "normalize");
    VjWorkflowOperationSpec reduce_operation{};
    assert(vj_workflow_ir_get_operation_spec(map_reduce_workflow, reduce_id, &reduce_operation) == VJ_WORKFLOW_IR_OK);
    assert(reduce_operation.kind == VJ_WORKFLOW_OPERATION_REDUCE);
    assert(reduce_operation.binding_length == std::strlen("normalized"));
    VjWorkflowReduceSpec reduce_spec{};
    assert(vj_workflow_ir_get_reduce_spec(map_reduce_workflow, reduce_id, &reduce_spec) == VJ_WORKFLOW_IR_OK);
    assert(reduce_spec.reducer_binding_length == std::strlen("mergeValues"));
    assert(reduce_spec.result_binding_length == std::strlen("merged"));
    vj_workflow_ir_destroy(map_reduce_workflow);
    arena_destroy(map_reduce_arena);

    Arena* string_with_arena = arena_create(64 * 1024);
    assert(string_with_arena != nullptr);
    ASTProgram* string_with_program = parse(string_with_arena,
        "activity notify(value: string) effect local {}\n"
        "func release() {\n"
        "  notify() with \"ready\"\n"
        "}\n");
    assert(analyze(string_with_arena, string_with_program));
    VjWorkflowCompileResult string_with_result{};
    VjWorkflowIr* string_with_workflow = vj_workflow_compile_program(
        string_with_program, "release", 7, &string_with_result);
    assert(string_with_workflow != nullptr &&
           string_with_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(string_with_workflow, 1) == 1);
    const VjWorkflowOperationId string_task_id =
        vj_workflow_ir_block_operation_at(string_with_workflow, 1, 0);
    VjWorkflowOperationSpec string_task{};
    assert(vj_workflow_ir_get_operation_spec(string_with_workflow, string_task_id,
                                             &string_task) == VJ_WORKFLOW_IR_OK);
    assert(string_task.kind == VJ_WORKFLOW_OPERATION_TASK && string_task.argument_count == 1);
    assert(string_task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING);
    assert(string_task.arguments[0].string_length == std::strlen("ready") &&
           std::memcmp(string_task.arguments[0].string_value, "ready",
                       string_task.arguments[0].string_length) == 0);
    vj_workflow_ir_destroy(string_with_workflow);
    arena_destroy(string_with_arena);

    Arena* dynamic_string_with_arena = arena_create(64 * 1024);
    assert(dynamic_string_with_arena != nullptr);
    ASTProgram* dynamic_string_with_program = parse(dynamic_string_with_arena,
        "activity notify(value: string) effect local {}\n"
        "func release() {\n"
        "  let message = \"ready\"\n"
        "  notify() with message\n"
        "}\n");
    assert(analyze(dynamic_string_with_arena, dynamic_string_with_program));
    VjWorkflowCompileResult dynamic_string_with_result{};
    VjWorkflowIr* dynamic_string_with_workflow = vj_workflow_compile_program(
        dynamic_string_with_program, "release", 7, &dynamic_string_with_result);
    assert(dynamic_string_with_workflow != nullptr &&
           dynamic_string_with_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(dynamic_string_with_workflow, 1) == 1);
    const VjWorkflowOperationId dynamic_string_task_id =
        vj_workflow_ir_block_operation_at(dynamic_string_with_workflow, 1, 0);
    VjWorkflowOperationSpec dynamic_string_task{};
    assert(vj_workflow_ir_get_operation_spec(dynamic_string_with_workflow,
                                             dynamic_string_task_id,
                                             &dynamic_string_task) == VJ_WORKFLOW_IR_OK);
    assert(dynamic_string_task.kind == VJ_WORKFLOW_OPERATION_TASK &&
           dynamic_string_task.argument_count == 1 &&
           dynamic_string_task.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_STRING &&
           dynamic_string_task.arguments[0].string_length == std::strlen("ready") &&
           std::memcmp(dynamic_string_task.arguments[0].string_value, "ready",
                       dynamic_string_task.arguments[0].string_length) == 0);
    vj_workflow_ir_destroy(dynamic_string_with_workflow);
    arena_destroy(dynamic_string_with_arena);

    Arena* invalid_fanout_arena = arena_create(64 * 1024);
    assert(invalid_fanout_arena != nullptr);
    expect_parse_error(invalid_fanout_arena,
        "func release() {\n"
        "  parallelFor item in files:\n"
        "    process(item)\n"
        "}\n");
    arena_destroy(invalid_fanout_arena);

    Arena* invalid_map_arena = arena_create(64 * 1024);
    assert(invalid_map_arena != nullptr);
    ASTProgram* invalid_map_program = parse(invalid_map_arena,
        "func release() {\n"
        "  map item in records as normalized:\n"
        "    let value = item\n"
        "}\n");
    // The semantic owner rejects a non-Activity map body before Workflow IR
    // publication; lowering must not be the first place that detects it.
    assert(!analyze(invalid_map_arena, invalid_map_program));
    arena_destroy(invalid_map_arena);

    Arena* object_map_result_arena = arena_create(64 * 1024);
    assert(object_map_result_arena != nullptr);
    ASTProgram* object_map_result_program = parse(object_map_result_arena,
        "activity normalize(value: any) -> object effect local { return {value: 1} }\n"
        "func release() {\n"
        "  map item in records as normalized:\n"
        "    normalize(item)\n"
        "}\n");
    // Struct/object results are accepted as JSON-serializable candidates; the
    // VM/native runtime still validates the concrete value during serialization.
    assert(analyze(object_map_result_arena, object_map_result_program));
    arena_destroy(object_map_result_arena);

    Arena* object_reduce_result_arena = arena_create(64 * 1024);
    assert(object_reduce_result_arena != nullptr);
    ASTProgram* object_reduce_result_program = parse(object_reduce_result_arena,
        "activity normalize(value: any) -> object effect local { return {value: 1} }\n"
        "activity mergeValues(left: object, right: object) -> object effect local {\n"
        "  return left\n"
        "}\n"
        "func release() {\n"
        "  map item in records as normalized:\n"
        "    normalize(item)\n"
        "  reduce normalized with mergeValues as merged\n"
        "}\n");
    assert(analyze(object_reduce_result_arena, object_reduce_result_program));
    arena_destroy(object_reduce_result_arena);

    Arena* named_schema_result_arena = arena_create(64 * 1024);
    assert(named_schema_result_arena != nullptr);
    ASTProgram* named_schema_result_program = parse(named_schema_result_arena,
        "struct Payload { value: int }\n"
        "struct Envelope { payload: Payload }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: Payload {value: 41}}\n"
        "}\n"
        "func release() {\n"
        "  output result from makeEnvelope().payload\n"
        "}\n");
    assert(analyze(named_schema_result_arena, named_schema_result_program));
    VjWorkflowCompileResult named_schema_result_compile{};
    VjWorkflowIr* named_schema_result_workflow = vj_workflow_compile_program(
        named_schema_result_program, "release", 7, &named_schema_result_compile);
    assert(named_schema_result_workflow != nullptr &&
           named_schema_result_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(named_schema_result_workflow) == 2 &&
           vj_workflow_ir_block_operation_count(named_schema_result_workflow, 1) == 2);
    VjWorkflowOperationSpec named_schema_output{};
    const VjWorkflowOperationId named_schema_output_id =
        vj_workflow_ir_block_operation_at(named_schema_result_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(named_schema_result_workflow,
                                             named_schema_output_id,
                                             &named_schema_output) == VJ_WORKFLOW_IR_OK &&
           named_schema_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           named_schema_output.argument_count == 1 &&
           named_schema_output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           std::string(named_schema_output.arguments[0].member_path,
                       named_schema_output.arguments[0].member_path_length) == "payload" &&
           std::string(named_schema_output.arguments[0].member_type_name,
                       named_schema_output.arguments[0].member_type_name_length) == "Payload");
    vj_workflow_ir_destroy(named_schema_result_workflow);

    ASTProgram* invalid_named_schema_result_program = parse(named_schema_result_arena,
        "struct Payload { value: int }\n"
        "struct Envelope { payload: Payload }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: Payload {value: 41}}\n"
        "}\n"
        "func release() {\n"
        "  output result from makeEnvelope().payload + 1\n"
        "}\n");
    assert(!analyze(named_schema_result_arena, invalid_named_schema_result_program));
    arena_destroy(named_schema_result_arena);

    Arena* dynamic_named_aggregate_index_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_index_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_index_program = parse(
        dynamic_named_aggregate_index_arena,
        "struct Payload { value: int }\n"
        "struct Envelope { history: [Payload] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {history: [Payload {value: 41}, Payload {value: 42}]}\n"
        "}\n"
        "func release() {\n"
        "  input position: int\n"
        "  output memberResult from makeEnvelope().history[position]\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_index_arena,
                   dynamic_named_aggregate_index_program));
    VjWorkflowCompileResult dynamic_named_aggregate_index_compile{};
    VjWorkflowIr* dynamic_named_aggregate_index_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_index_program, "release", 7,
        &dynamic_named_aggregate_index_compile);
    assert(dynamic_named_aggregate_index_workflow != nullptr &&
           dynamic_named_aggregate_index_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(dynamic_named_aggregate_index_workflow) == 2 &&
           vj_workflow_ir_block_operation_count(dynamic_named_aggregate_index_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_named_aggregate_index_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_named_aggregate_index_workflow,
               vj_workflow_ir_block_operation_at(dynamic_named_aggregate_index_workflow, 1, 1),
               &dynamic_named_aggregate_index_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_named_aggregate_index_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_named_aggregate_index_output.argument_count == 1 &&
           dynamic_named_aggregate_index_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           std::string(dynamic_named_aggregate_index_output.arguments[0].member_path,
                       dynamic_named_aggregate_index_output.arguments[0].member_path_length) ==
               "history" &&
           std::string(dynamic_named_aggregate_index_output.arguments[0].member_type_name,
                       dynamic_named_aggregate_index_output.arguments[0].member_type_name_length) ==
               "Payload");
    vj_workflow_ir_destroy(dynamic_named_aggregate_index_workflow);
    arena_destroy(dynamic_named_aggregate_index_arena);

    Arena* dynamic_named_aggregate_member_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_member_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_member_program = parse(
        dynamic_named_aggregate_member_arena,
        "struct Payload { value: int }\n"
        "struct Envelope { history: [Payload] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {history: [Payload {value: 41}, Payload {value: 42}]}\n"
        "}\n"
        "func release() {\n"
        "  input position: int\n"
        "  output memberResult from makeEnvelope().history[position].value\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_member_arena,
                   dynamic_named_aggregate_member_program));
    VjWorkflowCompileResult dynamic_named_aggregate_member_compile{};
    VjWorkflowIr* dynamic_named_aggregate_member_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_member_program, "release", 7,
        &dynamic_named_aggregate_member_compile);
    assert(dynamic_named_aggregate_member_workflow != nullptr &&
           dynamic_named_aggregate_member_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(dynamic_named_aggregate_member_workflow) == 2 &&
           vj_workflow_ir_block_operation_count(dynamic_named_aggregate_member_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_named_aggregate_member_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_named_aggregate_member_workflow,
               vj_workflow_ir_block_operation_at(dynamic_named_aggregate_member_workflow, 1, 1),
               &dynamic_named_aggregate_member_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_named_aggregate_member_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           dynamic_named_aggregate_member_output.argument_count == 1 &&
           dynamic_named_aggregate_member_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           std::string(dynamic_named_aggregate_member_output.arguments[0].member_path,
                       dynamic_named_aggregate_member_output.arguments[0].member_path_length) ==
               "history" &&
           std::string(dynamic_named_aggregate_member_output.arguments[0].dynamic_member_suffix_path,
                       dynamic_named_aggregate_member_output.arguments[0].dynamic_member_suffix_path_length) ==
               "value" &&
           std::string(dynamic_named_aggregate_member_output.arguments[0].member_type_name,
                       dynamic_named_aggregate_member_output.arguments[0].member_type_name_length) ==
               "int");
    vj_workflow_ir_destroy(dynamic_named_aggregate_member_workflow);
    arena_destroy(dynamic_named_aggregate_member_arena);

    Arena* dynamic_named_aggregate_key_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_key_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_key_program = parse(
        dynamic_named_aggregate_key_arena,
        "struct Envelope { payload: object }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: {value: 42, label: \"ready\"}}\n"
        "}\n"
        "func release() {\n"
        "  input field: string\n"
        "  output selected from makeEnvelope().payload[field]\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_key_arena, dynamic_named_aggregate_key_program));
    VjWorkflowCompileResult dynamic_named_aggregate_key_compile{};
    VjWorkflowIr* dynamic_named_aggregate_key_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_key_program, "release", 7,
        &dynamic_named_aggregate_key_compile);
    assert(dynamic_named_aggregate_key_workflow != nullptr &&
           dynamic_named_aggregate_key_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_named_aggregate_key_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_named_aggregate_key_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_named_aggregate_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_named_aggregate_key_workflow, 1, 1),
               &dynamic_named_aggregate_key_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_named_aggregate_key_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           std::string(dynamic_named_aggregate_key_output.arguments[0].member_path,
                       dynamic_named_aggregate_key_output.arguments[0].member_path_length) ==
               "payload" &&
           std::string(dynamic_named_aggregate_key_output.arguments[0].member_type_name,
                       dynamic_named_aggregate_key_output.arguments[0].member_type_name_length) ==
               "any" &&
           dynamic_named_aggregate_key_output.arguments[0].dynamic_member_suffix_path == nullptr &&
           vj_workflow_ir_validate(dynamic_named_aggregate_key_workflow).error == VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_named_aggregate_key_output.arguments[0], 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field");
    vj_workflow_ir_destroy(dynamic_named_aggregate_key_workflow);
    arena_destroy(dynamic_named_aggregate_key_arena);

    Arena* dynamic_named_aggregate_int_index_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_int_index_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_int_index_program = parse(
        dynamic_named_aggregate_int_index_arena,
        "struct Envelope { payload: object }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: {value: 42}}\n"
        "}\n"
        "func release() {\n"
        "  input field: int\n"
        "  output selected from makeEnvelope().payload[field]\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_int_index_arena,
                   dynamic_named_aggregate_int_index_program));
    VjWorkflowCompileResult dynamic_named_aggregate_int_index_compile{};
    VjWorkflowIr* dynamic_named_aggregate_int_index_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_int_index_program, "release", 7,
        &dynamic_named_aggregate_int_index_compile);
    assert(dynamic_named_aggregate_int_index_workflow == nullptr &&
           dynamic_named_aggregate_int_index_compile.error ==
               VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    arena_destroy(dynamic_named_aggregate_int_index_arena);

    Arena* dynamic_named_aggregate_key_suffix_arena = arena_create(64 * 1024);
    assert(dynamic_named_aggregate_key_suffix_arena != nullptr);
    ASTProgram* dynamic_named_aggregate_key_suffix_program = parse(
        dynamic_named_aggregate_key_suffix_arena,
        "struct Envelope { payload: object }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: {customer: {value: 42, label: \"ready\"}}}\n"
        "}\n"
        "func release() {\n"
        "  input field: string\n"
        "  output selected from makeEnvelope().payload[field].value\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_key_suffix_arena,
                   dynamic_named_aggregate_key_suffix_program));
    VjWorkflowCompileResult dynamic_named_aggregate_key_suffix_compile{};
    VjWorkflowIr* dynamic_named_aggregate_key_suffix_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_key_suffix_program, "release", 7,
        &dynamic_named_aggregate_key_suffix_compile);
    assert(dynamic_named_aggregate_key_suffix_workflow != nullptr &&
           dynamic_named_aggregate_key_suffix_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_named_aggregate_key_suffix_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_named_aggregate_key_suffix_output{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_named_aggregate_key_suffix_workflow,
               vj_workflow_ir_block_operation_at(dynamic_named_aggregate_key_suffix_workflow, 1, 1),
               &dynamic_named_aggregate_key_suffix_output) == VJ_WORKFLOW_IR_OK &&
           dynamic_named_aggregate_key_suffix_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           std::string(dynamic_named_aggregate_key_suffix_output.arguments[0].member_path,
                       dynamic_named_aggregate_key_suffix_output.arguments[0].member_path_length) ==
               "payload" &&
           std::string(dynamic_named_aggregate_key_suffix_output.arguments[0].dynamic_member_suffix_path,
                       dynamic_named_aggregate_key_suffix_output.arguments[0].dynamic_member_suffix_path_length) ==
               "value" &&
           std::string(dynamic_named_aggregate_key_suffix_output.arguments[0].member_type_name,
                       dynamic_named_aggregate_key_suffix_output.arguments[0].member_type_name_length) ==
               "any" &&
           vj_workflow_ir_validate(dynamic_named_aggregate_key_suffix_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_named_aggregate_key_suffix_workflow);

    ASTProgram* dynamic_named_aggregate_key_index_program = parse(
        dynamic_named_aggregate_key_suffix_arena,
        "struct Envelope { payload: object }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {payload: {customer: {value: 42}}}\n"
        "}\n"
        "func release() {\n"
        "  input field: string\n"
        "  input position: int\n"
        "  output selected from makeEnvelope().payload[field][position]\n"
        "}\n");
    assert(analyze(dynamic_named_aggregate_key_suffix_arena,
                   dynamic_named_aggregate_key_index_program));
    VjWorkflowCompileResult dynamic_named_aggregate_key_index_compile{};
    VjWorkflowIr* dynamic_named_aggregate_key_index_workflow = vj_workflow_compile_program(
        dynamic_named_aggregate_key_index_program, "release", 7,
        &dynamic_named_aggregate_key_index_compile);
    assert(dynamic_named_aggregate_key_index_workflow != nullptr &&
           dynamic_named_aggregate_key_index_compile.error == VJ_WORKFLOW_COMPILE_OK);
    vj_workflow_ir_destroy(dynamic_named_aggregate_key_index_workflow);
    arena_destroy(dynamic_named_aggregate_key_suffix_arena);

    Arena* dynamic_index_member_key_arena = arena_create(64 * 1024);
    assert(dynamic_index_member_key_arena != nullptr);
    ASTProgram* dynamic_index_member_key_program = parse(
        dynamic_index_member_key_arena,
        "struct Entry { payload: object }\n"
        "struct Envelope { history: [Entry] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {history: [Entry {payload: {customer: {value: 42}}}]}\n"
        "}\n"
        "func release() {\n"
        "  input position: int\n"
        "  input field: string\n"
        "  output selected from makeEnvelope().history[position].payload[field]\n"
        "}\n");
    assert(analyze(dynamic_index_member_key_arena, dynamic_index_member_key_program));
    VjWorkflowCompileResult dynamic_index_member_key_compile{};
    VjWorkflowIr* dynamic_index_member_key_workflow = vj_workflow_compile_program(
        dynamic_index_member_key_program, "release", 7, &dynamic_index_member_key_compile);
    assert(dynamic_index_member_key_workflow != nullptr &&
           dynamic_index_member_key_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_index_member_key_workflow, 1) == 2);
    VjWorkflowOperationSpec dynamic_index_member_key_output{};
    const VjWorkflowIrError dynamic_index_member_key_get_error = vj_workflow_ir_get_operation_spec(
               dynamic_index_member_key_workflow,
               vj_workflow_ir_block_operation_at(dynamic_index_member_key_workflow, 1, 1),
               &dynamic_index_member_key_output);
    const VjWorkflowArgumentSpec& dynamic_index_member_key_argument =
        dynamic_index_member_key_output.arguments[0];
    assert(dynamic_index_member_key_get_error == VJ_WORKFLOW_IR_OK &&
           dynamic_index_member_key_argument.kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           std::string(dynamic_index_member_key_output.arguments[0].member_path,
                       dynamic_index_member_key_output.arguments[0].member_path_length) ==
               "history" &&
           dynamic_index_member_key_output.arguments[0].dynamic_member_suffix_path == nullptr &&
           dynamic_index_member_key_output.arguments[0].dynamic_member_suffix_path_length == 0 &&
           std::string(dynamic_index_member_key_output.arguments[0].member_type_name,
                       dynamic_index_member_key_output.arguments[0].member_type_name_length) ==
               "any" &&
           vj_workflow_ir_validate(dynamic_index_member_key_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    expect_dynamic_result_selector(
        dynamic_index_member_key_argument, 0,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position");
    expect_dynamic_result_selector(
        dynamic_index_member_key_argument, 1,
        VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload");
    vj_workflow_ir_destroy(dynamic_index_member_key_workflow);

    ASTProgram* dynamic_index_member_key_index_program = parse(
        dynamic_index_member_key_arena,
        "struct Entry { payload: object }\n"
        "struct Envelope { history: [Entry] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {history: [Entry {payload: {customer: {value: 42}}}]}\n"
        "}\n"
        "func release() {\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input other: int\n"
        "  output selected from makeEnvelope().history[position].payload[field][other]\n"
        "}\n");
    assert(analyze(dynamic_index_member_key_arena, dynamic_index_member_key_index_program));
    VjWorkflowCompileResult dynamic_index_member_key_index_compile{};
    VjWorkflowIr* dynamic_index_member_key_index_workflow = vj_workflow_compile_program(
        dynamic_index_member_key_index_program, "release", 7,
        &dynamic_index_member_key_index_compile);
    assert(dynamic_index_member_key_index_workflow != nullptr &&
           dynamic_index_member_key_index_compile.error == VJ_WORKFLOW_COMPILE_OK);
    vj_workflow_ir_destroy(dynamic_index_member_key_index_workflow);
    arena_destroy(dynamic_index_member_key_arena);

    Arena* dynamic_result_activity_argument_arena = arena_create(64 * 1024);
    assert(dynamic_result_activity_argument_arena != nullptr);
    ASTProgram* dynamic_result_activity_argument_program = parse(
        dynamic_result_activity_argument_arena,
        "struct Entry { payload: object }\n"
        "struct Envelope { history: [Entry] }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {history: [Entry {payload: {customer: {value: 41}}}]}\n"
        "}\n"
        "func preserve(value: any) -> any { return value }\n"
        "activity consume(value: any) effect external;\n"
        "func release() {\n"
        "  input position: int\n"
        "  input field: string\n"
        "  consume(preserve((makeEnvelope().history[position].payload[field]) as any))\n"
        "}\n");
    assert(analyze(dynamic_result_activity_argument_arena,
                   dynamic_result_activity_argument_program));
    VjWorkflowCompileResult dynamic_result_activity_argument_compile{};
    VjWorkflowIr* dynamic_result_activity_argument_workflow = vj_workflow_compile_program(
        dynamic_result_activity_argument_program, "release", 7,
        &dynamic_result_activity_argument_compile);
    assert(dynamic_result_activity_argument_workflow != nullptr &&
           dynamic_result_activity_argument_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(dynamic_result_activity_argument_workflow, 1) == 3);
    VjWorkflowOperationSpec dynamic_result_activity_argument_evaluator{};
    const VjWorkflowOperationId dynamic_result_activity_argument_evaluator_id =
        vj_workflow_ir_block_operation_at(dynamic_result_activity_argument_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_activity_argument_workflow,
               dynamic_result_activity_argument_evaluator_id,
               &dynamic_result_activity_argument_evaluator) == VJ_WORKFLOW_IR_OK &&
           dynamic_result_activity_argument_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(dynamic_result_activity_argument_evaluator.binding,
                       dynamic_result_activity_argument_evaluator.binding_length) ==
               "preserve" &&
           dynamic_result_activity_argument_evaluator.argument_count == 1 &&
           dynamic_result_activity_argument_evaluator.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           dynamic_result_activity_argument_evaluator.arguments[0].member_type_name_length ==
               std::strlen("any"));
    VjWorkflowOperationSpec dynamic_result_activity_argument_task{};
    assert(vj_workflow_ir_get_operation_spec(
               dynamic_result_activity_argument_workflow,
               vj_workflow_ir_block_operation_at(dynamic_result_activity_argument_workflow, 1, 2),
               &dynamic_result_activity_argument_task) == VJ_WORKFLOW_IR_OK &&
           dynamic_result_activity_argument_task.kind == VJ_WORKFLOW_OPERATION_TASK &&
           dynamic_result_activity_argument_task.binding_length ==
               std::strlen("consume") &&
           dynamic_result_activity_argument_task.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           dynamic_result_activity_argument_task.arguments[0].integer_value ==
               static_cast<int64_t>(dynamic_result_activity_argument_evaluator_id) &&
           vj_workflow_ir_validate(dynamic_result_activity_argument_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(dynamic_result_activity_argument_workflow);
    arena_destroy(dynamic_result_activity_argument_arena);

    Arena* nested_alias_schema_result_arena = arena_create(64 * 1024);
    assert(nested_alias_schema_result_arena != nullptr);
    ASTProgram* nested_alias_schema_result_program = parse(
        nested_alias_schema_result_arena,
        "struct Address { city: string, }\n"
        "type AddressAlias = Address;\n"
        "struct Envelope { address: AddressAlias, }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {address: Address {city: \"Singapore\"}}\n"
        "}\n"
        "func release() {\n"
        "  output city from makeEnvelope().address.city\n"
        "}\n");
    assert(analyze(nested_alias_schema_result_arena,
                   nested_alias_schema_result_program));
    VjWorkflowCompileResult nested_alias_schema_result_compile{};
    VjWorkflowIr* nested_alias_schema_result_workflow = vj_workflow_compile_program(
        nested_alias_schema_result_program, "release", 7,
        &nested_alias_schema_result_compile);
    assert(nested_alias_schema_result_workflow != nullptr &&
           nested_alias_schema_result_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(nested_alias_schema_result_workflow) == 2);
    VjWorkflowOperationSpec nested_alias_schema_result_output{};
    assert(vj_workflow_ir_get_operation_spec(
               nested_alias_schema_result_workflow,
               vj_workflow_ir_block_operation_at(nested_alias_schema_result_workflow, 1, 1),
               &nested_alias_schema_result_output) == VJ_WORKFLOW_IR_OK &&
           nested_alias_schema_result_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           nested_alias_schema_result_output.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           std::string(nested_alias_schema_result_output.arguments[0].member_path,
                       nested_alias_schema_result_output.arguments[0].member_path_length) ==
               "address.city" &&
           std::string(nested_alias_schema_result_output.arguments[0].member_type_name,
                       nested_alias_schema_result_output.arguments[0].member_type_name_length) ==
               "string" &&
           vj_workflow_ir_validate(nested_alias_schema_result_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(nested_alias_schema_result_workflow);
    arena_destroy(nested_alias_schema_result_arena);

    Arena* nullable_schema_result_arena = arena_create(64 * 1024);
    assert(nullable_schema_result_arena != nullptr);
    ASTProgram* nullable_schema_result_program = parse(
        nullable_schema_result_arena,
        "struct Envelope { nickname: string?, history: [int?]? }\n"
        "func makeEnvelope() -> Envelope {\n"
        "  return Envelope {nickname: null, history: null}\n"
        "}\n"
        "func release() {\n"
        "  output nickname from makeEnvelope().nickname\n"
        "}\n");
    assert(analyze(nullable_schema_result_arena, nullable_schema_result_program));
    VjWorkflowCompileResult nullable_schema_result_compile{};
    VjWorkflowIr* nullable_schema_result_workflow = vj_workflow_compile_program(
        nullable_schema_result_program, "release", 7, &nullable_schema_result_compile);
    assert(nullable_schema_result_workflow != nullptr &&
           nullable_schema_result_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_schema_count(nullable_schema_result_workflow) == 1);
    VjWorkflowSchemaSpec nullable_envelope_schema{};
    assert(vj_workflow_ir_find_schema(
               nullable_schema_result_workflow, "Envelope", std::strlen("Envelope"),
               &nullable_envelope_schema) == VJ_WORKFLOW_IR_OK &&
           nullable_envelope_schema.field_count == 2 &&
           std::string(nullable_envelope_schema.fields[0].type_name,
                       nullable_envelope_schema.fields[0].type_name_length) == "string?" &&
           std::string(nullable_envelope_schema.fields[1].type_name,
                       nullable_envelope_schema.fields[1].type_name_length) == "[int?]?" &&
           vj_workflow_ir_block_operation_count(nullable_schema_result_workflow, 1) == 2);
    VjWorkflowOperationSpec nullable_output{};
    assert(vj_workflow_ir_get_operation_spec(
               nullable_schema_result_workflow,
               vj_workflow_ir_block_operation_at(nullable_schema_result_workflow, 1, 1),
               &nullable_output) == VJ_WORKFLOW_IR_OK &&
           nullable_output.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           std::string(nullable_output.arguments[0].member_type_name,
                       nullable_output.arguments[0].member_type_name_length) == "string?");
    vj_workflow_ir_destroy(nullable_schema_result_workflow);

    ASTProgram* invalid_nullable_schema_result_program = parse(
        nullable_schema_result_arena,
        "struct Envelope { nickname: Missing? }\n"
        "func release() {\n"
        "  input envelope: Envelope\n"
        "  output nickname from envelope.nickname\n"
        "}\n");
    assert(analyze(nullable_schema_result_arena, invalid_nullable_schema_result_program));
    VjWorkflowCompileResult invalid_nullable_schema_result_compile{};
    VjWorkflowIr* invalid_nullable_schema_result_workflow = vj_workflow_compile_program(
        invalid_nullable_schema_result_program, "release", 7,
        &invalid_nullable_schema_result_compile);
    assert(invalid_nullable_schema_result_workflow == nullptr &&
           invalid_nullable_schema_result_compile.error != VJ_WORKFLOW_COMPILE_OK);
    arena_destroy(nullable_schema_result_arena);

    Arena* ternary_arena = arena_create(64 * 1024);
    assert(ternary_arena != nullptr);
    ASTProgram* ternary_program = parse(ternary_arena,
        "activity consume(value: float) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  consume(enabled ? 41 : 7.5)\n"
        "}\n");
    assert(analyze(ternary_arena, ternary_program));
    VjWorkflowCompileResult ternary_result{};
    VjWorkflowIr* ternary_workflow = vj_workflow_compile_program(
        ternary_program, "release", 7, &ternary_result);
    assert(ternary_workflow != nullptr &&
           ternary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(ternary_workflow, 1) == 3);
    VjWorkflowOperationSpec ternary_cast{};
    const VjWorkflowOperationId ternary_cast_id =
        vj_workflow_ir_block_operation_at(ternary_workflow, 1, 0);
    assert(vj_workflow_ir_get_operation_spec(ternary_workflow, ternary_cast_id,
                                             &ternary_cast) == VJ_WORKFLOW_IR_OK &&
           ternary_cast.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(ternary_cast.binding, ternary_cast.binding_length) ==
               "__vj.workflow.cast.int_to_float");
    VjWorkflowOperationSpec ternary_evaluate{};
    const VjWorkflowOperationId ternary_evaluate_id =
        vj_workflow_ir_block_operation_at(ternary_workflow, 1, 1);
    assert(vj_workflow_ir_get_operation_spec(ternary_workflow, ternary_evaluate_id,
                                             &ternary_evaluate) == VJ_WORKFLOW_IR_OK &&
           ternary_evaluate.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(ternary_evaluate.binding, ternary_evaluate.binding_length) ==
               "__vj.workflow.ternary.float" && ternary_evaluate.argument_count == 3 &&
           ternary_evaluate.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           ternary_evaluate.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           ternary_evaluate.arguments[1].integer_value ==
               static_cast<int64_t>(ternary_cast_id) &&
           ternary_evaluate.arguments[2].kind == VJ_WORKFLOW_ARGUMENT_FLOAT);
    VjWorkflowOperationSpec ternary_activity{};
    const VjWorkflowOperationId ternary_activity_id =
        vj_workflow_ir_block_operation_at(ternary_workflow, 1, 2);
    assert(vj_workflow_ir_get_operation_spec(ternary_workflow, ternary_activity_id,
                                             &ternary_activity) == VJ_WORKFLOW_IR_OK &&
           ternary_activity.kind == VJ_WORKFLOW_OPERATION_TASK &&
           ternary_activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           ternary_activity.arguments[0].integer_value ==
               static_cast<int64_t>(ternary_evaluate_id));
    vj_workflow_ir_destroy(ternary_workflow);

    ASTProgram* invalid_ternary_program = parse(ternary_arena,
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  consume(1 ? 2 : 3)\n"
        "}\n");
    assert(!analyze(ternary_arena, invalid_ternary_program));

    ASTProgram* aggregate_ternary_program = parse(ternary_arena,
        "struct Entry { payload: object }\n"
        "struct Envelope { history: [Entry] }\n"
        "func makeFirst() -> Envelope { return Envelope {history: [Entry {payload: {customer: {value: 41}}}]} }\n"
        "func makeSecond() -> Envelope { return Envelope {history: [Entry {payload: {customer: {value: 42}}}]} }\n"
        "activity consume(value: any) effect external;\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  input indexPosition: int\n"
        "  input indexField: string\n"
        "  consume(enabled ? (makeFirst().history[indexPosition].payload[indexField] as any) : (makeSecond().history[indexPosition].payload[indexField] as any))\n"
        "}\n");
    assert(analyze(ternary_arena, aggregate_ternary_program));
    VjWorkflowCompileResult aggregate_ternary_result{};
    VjWorkflowIr* aggregate_ternary_workflow = vj_workflow_compile_program(
        aggregate_ternary_program, "release", 7, &aggregate_ternary_result);
    assert(aggregate_ternary_workflow != nullptr &&
           aggregate_ternary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(aggregate_ternary_workflow, 1) == 4);
    VjWorkflowOperationSpec aggregate_ternary_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(
               aggregate_ternary_workflow,
               vj_workflow_ir_block_operation_at(aggregate_ternary_workflow, 1, 2),
               &aggregate_ternary_evaluator) == VJ_WORKFLOW_IR_OK &&
           aggregate_ternary_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(aggregate_ternary_evaluator.binding,
                       aggregate_ternary_evaluator.binding_length) ==
               "__vj.workflow.ternary.any" &&
           aggregate_ternary_evaluator.argument_count == 3 &&
           aggregate_ternary_evaluator.arguments[1].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           aggregate_ternary_evaluator.arguments[2].kind ==
               VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           vj_workflow_ir_validate(aggregate_ternary_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(aggregate_ternary_workflow);

    ASTProgram* choose_ternary_program = parse(ternary_arena,
        "activity chooseYes() effect local {\n"
        "  println(\"yes\");\n"
        "}\n"
        "activity chooseNo() effect local {\n"
        "  println(\"no\");\n"
        "}\n"
        "func release() {\n"
        "  input enabled: bool\n"
        "  choose:\n"
        "    when (enabled ? true : false):\n"
        "      chooseYes;\n"
        "    else:\n"
        "      chooseNo;\n"
        "}\n");
    assert(analyze(ternary_arena, choose_ternary_program));
    VjWorkflowCompileResult choose_ternary_result{};
    VjWorkflowIr* choose_ternary_workflow = vj_workflow_compile_program(
        choose_ternary_program, "release", 7, &choose_ternary_result);
    assert(choose_ternary_workflow != nullptr &&
           choose_ternary_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(choose_ternary_workflow, 1) == 2);
    const VjWorkflowOperationId choose_ternary_evaluator_id =
        vj_workflow_ir_block_operation_at(choose_ternary_workflow, 1, 0);
    VjWorkflowOperationSpec choose_ternary_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(
               choose_ternary_workflow, choose_ternary_evaluator_id,
               &choose_ternary_evaluator) == VJ_WORKFLOW_IR_OK &&
           choose_ternary_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::string(choose_ternary_evaluator.binding,
                       choose_ternary_evaluator.binding_length) ==
               "__vj.workflow.ternary.bool");
    const VjWorkflowOperationId choose_ternary_id =
        vj_workflow_ir_block_operation_at(choose_ternary_workflow, 1, 1);
    VjWorkflowChoiceArm choose_ternary_arm{};
    assert(vj_workflow_ir_choice_arm_at(
               choose_ternary_workflow, choose_ternary_id, 0,
               &choose_ternary_arm) == VJ_WORKFLOW_IR_OK &&
           choose_ternary_arm.condition_operation_id == choose_ternary_evaluator_id);
    assert(vj_workflow_ir_choice_arm_at(
               choose_ternary_workflow, choose_ternary_id, 1,
               &choose_ternary_arm) == VJ_WORKFLOW_IR_OK &&
           choose_ternary_arm.is_else &&
           vj_workflow_ir_block_operation_count(choose_ternary_workflow,
                                                choose_ternary_arm.block_id) == 1);
    assert(vj_workflow_ir_validate(choose_ternary_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(choose_ternary_workflow);

    Arena* invalid_choose_ternary_arena = arena_create(64 * 1024);
    assert(invalid_choose_ternary_arena != nullptr);
    ASTProgram* invalid_choose_ternary_program = parse(invalid_choose_ternary_arena,
        "activity chooseYes() effect local {\n"
        "  println(\"yes\");\n"
        "}\n"
        "func release() {\n"
        "  choose:\n"
        "    when true ? 1 : 2:\n"
        "      chooseYes;\n"
        "    else:\n"
        "      chooseYes;\n"
        "}\n");
    assert(!analyze(invalid_choose_ternary_arena, invalid_choose_ternary_program));
    arena_destroy(invalid_choose_ternary_arena);
    arena_destroy(ternary_arena);

    Arena* invalid_arena = arena_create(64 * 1024);
    assert(invalid_arena != nullptr);
    ASTProgram* invalid_program = parse(invalid_arena,
        "activity prepare() effect local {}\n"
        "func release() {\n"
        "  parallel:\n"
        "    prepare\n"
        "}\n");
    // The semantic owner rejects a one-child parallel block before Workflow IR
    // publication; no malformed IR is allowed to reach the lowering API.
    assert(!analyze(invalid_arena, invalid_program));
    arena_destroy(invalid_arena);

    Arena* ordinary_arena = arena_create(64 * 1024);
    assert(ordinary_arena != nullptr);
    ASTProgram* ordinary_program = parse(ordinary_arena,
        "func parallel() {}\n"
        "func retry() {}\n"
        "func timeout() {}\n"
        "func release() {\n"
        "  parallel()\n"
        "  retry()\n"
        "  timeout()\n"
        "}\n");
    // Ordinary VJ calls are not workflow Activities and must be rejected by
    // workflow lowering instead of being classified by call shape.
    assert(analyze(ordinary_arena, ordinary_program));
    VjWorkflowCompileResult ordinary_result{};
    VjWorkflowIr* ordinary_workflow = vj_workflow_compile_program(
        ordinary_program, "release", 7, &ordinary_result);
    assert(ordinary_workflow == nullptr &&
           ordinary_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);
    arena_destroy(ordinary_arena);

    Arena* reliability_arena = arena_create(64 * 1024);
    assert(reliability_arena != nullptr);
    ASTProgram* reliability_program = parse(reliability_arena,
        "activity prepare(value: int) effect local { println(value); }\n"
        "func release() {\n"
        "  retry max 2: { prepare(7); }\n"
        "  timeout 1000ms body: { prepare(8); } onTimeout: { prepare(9); }\n"
        "  try { prepare(10); } catch(error) { prepare(11); } finally { prepare(12); }\n"
        "}\n");
    assert(analyze(reliability_arena, reliability_program));
    VjWorkflowCompileResult reliability_result{};
    VjWorkflowIr* reliability_workflow = vj_workflow_compile_program(
        reliability_program, "release", std::strlen("release"), &reliability_result);
    assert(reliability_workflow != nullptr &&
           reliability_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(reliability_workflow, 1) == 3);
    const VjWorkflowOperationKind reliability_kinds[] = {
        VJ_WORKFLOW_OPERATION_RETRY,
        VJ_WORKFLOW_OPERATION_TIMEOUT,
        VJ_WORKFLOW_OPERATION_TRY,
    };
    const size_t reliability_child_counts[] = {1, 2, 3};
    for (size_t index = 0; index < 3; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(reliability_workflow, 1, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(reliability_workflow, operation_id,
                                                 &operation) == VJ_WORKFLOW_IR_OK &&
               operation.kind == reliability_kinds[index] &&
               vj_workflow_ir_operation_child_count(reliability_workflow, operation_id) ==
                   reliability_child_counts[index]);
        for (size_t child_index = 0; child_index < reliability_child_counts[index];
             ++child_index) {
            VjWorkflowChildBlock child{};
            assert(vj_workflow_ir_operation_child_at(reliability_workflow, operation_id,
                                                     child_index, &child) == VJ_WORKFLOW_IR_OK &&
                   vj_workflow_ir_block_operation_count(reliability_workflow, child.block_id) ==
                       1);
        }
    }
    assert(vj_workflow_ir_validate(reliability_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(reliability_workflow);
    arena_destroy(reliability_arena);

    Arena* sequential_mutation_arena = arena_create(64 * 1024);
    assert(sequential_mutation_arena != nullptr);
    ASTProgram* sequential_mutation_program = parse(sequential_mutation_arena,
        "func makeObject() -> object { return {count: 1}; }\n"
        "activity prepare() effect local {}\n"
        "func release() {\n"
        "  let mut values = makeObject();\n"
        "  retry max 2: { values.count += 1; prepare(); }\n"
        "  once with idempotencyKey \"release:42\": { values.count += 1; prepare(); }\n"
        "  output result from values;\n"
        "}\n");
    assert(analyze(sequential_mutation_arena, sequential_mutation_program));
    VjWorkflowCompileResult sequential_mutation_result{};
    VjWorkflowIr* sequential_mutation_workflow = vj_workflow_compile_program(
        sequential_mutation_program, "release", std::strlen("release"),
        &sequential_mutation_result);
    assert(sequential_mutation_workflow != nullptr &&
           sequential_mutation_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(sequential_mutation_workflow, 1) == 4);
    assert(vj_workflow_ir_validate(sequential_mutation_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(sequential_mutation_workflow);
    arena_destroy(sequential_mutation_arena);

    Arena* wait_arena = arena_create(64 * 1024);
    assert(wait_arena != nullptr);
    ASTProgram* wait_program = parse(wait_arena,
        "func release() {\n"
        "  wait for \"approval\";\n"
        "}\n");
    assert(analyze(wait_arena, wait_program));
    VjWorkflowCompileResult wait_result{};
    VjWorkflowIr* wait_workflow = vj_workflow_compile_program(
        wait_program, "release", std::strlen("release"), &wait_result);
    assert(wait_workflow != nullptr && wait_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(wait_workflow, 1) == 1);
    const VjWorkflowOperationId wait_operation_id =
        vj_workflow_ir_block_operation_at(wait_workflow, 1, 0);
    VjWorkflowOperationSpec wait_operation{};
    assert(vj_workflow_ir_get_operation_spec(wait_workflow, wait_operation_id, &wait_operation) ==
               VJ_WORKFLOW_IR_OK &&
           wait_operation.kind == VJ_WORKFLOW_OPERATION_WAIT &&
           std::string(wait_operation.binding, wait_operation.binding_length) == "approval" &&
           vj_workflow_ir_validate(wait_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(wait_workflow);
    arena_destroy(wait_arena);

    Arena* compensation_arena = arena_create(64 * 1024);
    assert(compensation_arena != nullptr);
    ASTProgram* compensation_program = parse(compensation_arena,
        "activity prepare() effect local { println(1); }\n"
        "activity undo() effect local { println(2); }\n"
        "func release() {\n"
        "  prepare();\n"
        "  compensate:\n"
        "    undo();\n"
        "}\n");
    assert(analyze(compensation_arena, compensation_program));
    VjWorkflowCompileResult compensation_result{};
    VjWorkflowIr* compensation_workflow = vj_workflow_compile_program(
        compensation_program, "release", std::strlen("release"), &compensation_result);
    assert(compensation_workflow != nullptr &&
           compensation_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(compensation_workflow, 1) == 1);
    const VjWorkflowOperationId compensation_owner =
        vj_workflow_ir_block_operation_at(compensation_workflow, 1, 0);
    VjWorkflowChildBlock compensation_child{};
    assert(vj_workflow_ir_operation_child_count(compensation_workflow, compensation_owner) == 1 &&
           vj_workflow_ir_operation_child_at(compensation_workflow, compensation_owner, 0,
                                             &compensation_child) == VJ_WORKFLOW_IR_OK &&
           compensation_child.role == VJ_WORKFLOW_CHILD_COMPENSATION &&
           vj_workflow_ir_block_operation_count(compensation_workflow,
                                                compensation_child.block_id) == 1 &&
           vj_workflow_ir_validate(compensation_workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(compensation_workflow);
    arena_destroy(compensation_arena);

    Arena* invalid_compensation_arena = arena_create(64 * 1024);
    assert(invalid_compensation_arena != nullptr);
    ASTProgram* invalid_compensation_program = parse(invalid_compensation_arena,
        "activity undo() effect local { println(2); }\n"
        "func release() {\n"
        "  compensate:\n"
        "    undo();\n"
        "}\n");
    assert(analyze(invalid_compensation_arena, invalid_compensation_program));
    VjWorkflowCompileResult invalid_compensation_result{};
    VjWorkflowIr* invalid_compensation_workflow = vj_workflow_compile_program(
        invalid_compensation_program, "release", std::strlen("release"),
        &invalid_compensation_result);
    assert(invalid_compensation_workflow == nullptr &&
           invalid_compensation_result.error == VJ_WORKFLOW_COMPILE_INVALID_COMPENSATION);
    arena_destroy(invalid_compensation_arena);

    Arena* imported_helper_arena = arena_create(64 * 1024);
    assert(imported_helper_arena != nullptr);
    ASTProgram* imported_helper_program = parse(imported_helper_arena,
        "import { makeObject } from \"./importedWorkflowHelper\"\n"
        "activity consumeObject(value: object) effect external;\n"
        "func release() {\n"
        "  consumeObject(makeObject())\n"
        "}\n");
    TypeContext* imported_helper_types = static_cast<TypeContext*>(
        arena_alloc(imported_helper_arena, sizeof(TypeContext)));
    assert(imported_helper_types != nullptr &&
           type_context_init(imported_helper_types, imported_helper_arena));
    SemanticAnalyzer* imported_helper_analyzer = semantic_analyzer_create(
        nullptr, imported_helper_types, imported_helper_arena);
    assert(imported_helper_analyzer != nullptr &&
           semantic_register_builtins(imported_helper_analyzer));
    imported_helper_analyzer->source_path =
        "tests/workflow/workflowImportedHelperExpression.vj";
    assert(semantic_analyze(imported_helper_analyzer, imported_helper_program) &&
           !imported_helper_analyzer->has_errors);
    const VjWorkflowCompileContext imported_helper_context{
        static_cast<VJModuleLoader*>(imported_helper_analyzer->module_loader),
        imported_helper_analyzer->source_path};
    VjWorkflowCompileResult imported_helper_result{};
    VjWorkflowIr* imported_helper_workflow = vj_workflow_compile_program_with_context(
        imported_helper_program, "release", std::strlen("release"),
        &imported_helper_context, &imported_helper_result);
    assert(imported_helper_workflow != nullptr &&
           imported_helper_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_helper_workflow, 1) == 2);
    const VjWorkflowOperationId imported_helper_evaluator_id =
        vj_workflow_ir_block_operation_at(imported_helper_workflow, 1, 0);
    VjWorkflowOperationSpec imported_helper_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(imported_helper_workflow,
                                             imported_helper_evaluator_id,
                                             &imported_helper_evaluator) == VJ_WORKFLOW_IR_OK &&
           imported_helper_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           imported_helper_evaluator.binding_length > std::strlen("::makeObject") &&
           std::memcmp(imported_helper_evaluator.binding + imported_helper_evaluator.binding_length -
                           std::strlen("::makeObject"), "::makeObject",
                       std::strlen("::makeObject")) == 0);
    const VjWorkflowOperationId imported_activity_id =
        vj_workflow_ir_block_operation_at(imported_helper_workflow, 1, 1);
    VjWorkflowOperationSpec imported_activity{};
    assert(vj_workflow_ir_get_operation_spec(imported_helper_workflow,
                                             imported_activity_id,
                                             &imported_activity) == VJ_WORKFLOW_IR_OK &&
           imported_activity.kind == VJ_WORKFLOW_OPERATION_TASK &&
           imported_activity.argument_count == 1 &&
           imported_activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           imported_activity.arguments[0].integer_value ==
               static_cast<int64_t>(imported_helper_evaluator_id));
    vj_workflow_ir_destroy(imported_helper_workflow);
    semantic_analyzer_destroy(imported_helper_analyzer);
    arena_destroy(imported_helper_arena);

    Arena* imported_schema_result_arena = arena_create(64 * 1024);
    assert(imported_schema_result_arena != nullptr);
    ASTProgram* imported_schema_result_program = parse(imported_schema_result_arena,
        "import { makeImportedEnvelope } from \"./importedSchemaResultHelper\"\n"
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  consume(makeImportedEnvelope().value)\n"
        "}\n");
    TypeContext* imported_schema_result_types = static_cast<TypeContext*>(
        arena_alloc(imported_schema_result_arena, sizeof(TypeContext)));
    assert(imported_schema_result_types != nullptr &&
           type_context_init(imported_schema_result_types, imported_schema_result_arena));
    SemanticAnalyzer* imported_schema_result_analyzer = semantic_analyzer_create(
        nullptr, imported_schema_result_types, imported_schema_result_arena);
    assert(imported_schema_result_analyzer != nullptr &&
           semantic_register_builtins(imported_schema_result_analyzer));
    imported_schema_result_analyzer->source_path =
        "tests/workflow/workflowImportedSchemaResultMember.vj";
    assert(semantic_analyze(imported_schema_result_analyzer,
                             imported_schema_result_program) &&
           !imported_schema_result_analyzer->has_errors);
    const VjWorkflowCompileContext imported_schema_result_context{
        static_cast<VJModuleLoader*>(imported_schema_result_analyzer->module_loader),
        imported_schema_result_analyzer->source_path};
    VjWorkflowCompileResult imported_schema_result_compile{};
    VjWorkflowIr* imported_schema_result_workflow =
        vj_workflow_compile_program_with_context(
            imported_schema_result_program, "release", std::strlen("release"),
            &imported_schema_result_context, &imported_schema_result_compile);
    assert(imported_schema_result_workflow != nullptr &&
           imported_schema_result_compile.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_schema_result_workflow, 1) == 2);
    const VjWorkflowOperationId imported_schema_result_evaluator_id =
        vj_workflow_ir_block_operation_at(imported_schema_result_workflow, 1, 0);
    VjWorkflowOperationSpec imported_schema_result_task{};
    assert(vj_workflow_ir_get_operation_spec(
               imported_schema_result_workflow,
               vj_workflow_ir_block_operation_at(imported_schema_result_workflow, 1, 1),
               &imported_schema_result_task) == VJ_WORKFLOW_IR_OK &&
           imported_schema_result_task.kind == VJ_WORKFLOW_OPERATION_TASK &&
           imported_schema_result_task.argument_count == 1 &&
           imported_schema_result_task.arguments[0].kind ==
               VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           imported_schema_result_task.arguments[0].integer_value ==
               static_cast<int64_t>(imported_schema_result_evaluator_id) &&
           imported_schema_result_task.arguments[0].member_path_length ==
               std::strlen("value") &&
           std::memcmp(imported_schema_result_task.arguments[0].member_path, "value",
                       std::strlen("value")) == 0 &&
           imported_schema_result_task.arguments[0].member_type_name_length ==
               std::strlen("int") &&
           std::memcmp(imported_schema_result_task.arguments[0].member_type_name, "int",
                       std::strlen("int")) == 0 &&
           vj_workflow_ir_validate(imported_schema_result_workflow).error ==
               VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(imported_schema_result_workflow);
    semantic_analyzer_destroy(imported_schema_result_analyzer);
    arena_destroy(imported_schema_result_arena);

    Arena* imported_generic_helper_arena = arena_create(64 * 1024);
    assert(imported_generic_helper_arena != nullptr);
    ASTProgram* imported_generic_helper_program = parse(imported_generic_helper_arena,
        "import { identity } from \"./importedGenericWorkflowHelper\"\n"
        "activity consumeObject(value: object) effect external;\n"
        "func release() {\n"
        "  consumeObject(identity<object>({value: 41}))\n"
        "}\n");
    TypeContext* imported_generic_helper_types = static_cast<TypeContext*>(
        arena_alloc(imported_generic_helper_arena, sizeof(TypeContext)));
    assert(imported_generic_helper_types != nullptr &&
           type_context_init(imported_generic_helper_types, imported_generic_helper_arena));
    SemanticAnalyzer* imported_generic_helper_analyzer = semantic_analyzer_create(
        nullptr, imported_generic_helper_types, imported_generic_helper_arena);
    assert(imported_generic_helper_analyzer != nullptr &&
           semantic_register_builtins(imported_generic_helper_analyzer));
    imported_generic_helper_analyzer->source_path =
        "tests/workflow/workflowImportedGenericHelperExpression.vj";
    assert(semantic_analyze(imported_generic_helper_analyzer,
                             imported_generic_helper_program) &&
           !imported_generic_helper_analyzer->has_errors);
    const VjWorkflowCompileContext imported_generic_helper_context{
        static_cast<VJModuleLoader*>(imported_generic_helper_analyzer->module_loader),
        imported_generic_helper_analyzer->source_path};
    VjWorkflowCompileResult imported_generic_helper_result{};
    VjWorkflowIr* imported_generic_helper_workflow =
        vj_workflow_compile_program_with_context(
            imported_generic_helper_program, "release", std::strlen("release"),
            &imported_generic_helper_context, &imported_generic_helper_result);
    assert(imported_generic_helper_workflow != nullptr &&
           imported_generic_helper_result.error == VJ_WORKFLOW_COMPILE_OK &&
           vj_workflow_ir_block_operation_count(imported_generic_helper_workflow, 1) == 2);
    VjWorkflowOperationSpec imported_generic_evaluator{};
    assert(vj_workflow_ir_get_operation_spec(
               imported_generic_helper_workflow,
               vj_workflow_ir_block_operation_at(imported_generic_helper_workflow, 1, 0),
               &imported_generic_evaluator) == VJ_WORKFLOW_IR_OK &&
           imported_generic_evaluator.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           std::strstr(imported_generic_evaluator.binding, "::identity") != nullptr);
    vj_workflow_ir_destroy(imported_generic_helper_workflow);
    semantic_analyzer_destroy(imported_generic_helper_analyzer);
    arena_destroy(imported_generic_helper_arena);

    const char* artifact_source =
        "activity normalize(value: any) -> int effect local { return 1 }\n"
        "activity mergeValues(left: int, right: int) -> int effect local { return left }\n"
        "func release() {\n"
        "  map item in records as normalized:\n"
        "    normalize(item)\n"
        "  reduce normalized with mergeValues as merged\n"
        "}\n";
    {
        const char* equality_source =
            "func makeFirst() -> object { return {value: 41, tags: [true, null]} }\n"
            "func makeSecond() -> object { return {tags: [true, null], value: 41} }\n"
            "func makeDifferent() -> object { return {value: 42, tags: [true, null]} }\n"
            "func release() {\n"
            "  output equal from makeFirst() == makeSecond();\n"
            "  output different from makeFirst() != makeDifferent();\n"
            "}\n";
        Arena* equality_arena = arena_create(64 * 1024);
        assert(equality_arena != nullptr);
        ASTProgram* equality_program = parse(equality_arena, equality_source);
        assert(analyze(equality_arena, equality_program));
        VjWorkflowCompileResult equality_result{};
        VjWorkflowIr* equality_workflow = vj_workflow_compile_program(
            equality_program, "release", std::strlen("release"), &equality_result);
        assert(equality_workflow != nullptr &&
               equality_result.error == VJ_WORKFLOW_COMPILE_OK &&
               vj_workflow_ir_block_operation_count(equality_workflow, 1) == 8);
        for (size_t operation_index : {size_t(2), size_t(6)}) {
            const VjWorkflowOperationId operation_id =
                vj_workflow_ir_block_operation_at(equality_workflow, 1, operation_index);
            VjWorkflowOperationSpec operation{};
            assert(vj_workflow_ir_get_operation_spec(
                       equality_workflow, operation_id, &operation) == VJ_WORKFLOW_IR_OK &&
                   operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
                   operation.argument_count == 2);
            const char* expected = operation_index == 2
                ? "__vj.workflow.binary.json.eq" : "__vj.workflow.binary.json.ne";
            assert(operation.binding_length == std::strlen(expected) &&
                   std::memcmp(operation.binding, expected, operation.binding_length) == 0);
            assert(operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                   operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
        }
        vj_workflow_ir_destroy(equality_workflow);
        arena_destroy(equality_arena);

        const char* invalid_equality_source =
            "func release() { output invalid from 1 == 2; }\n";
        Arena* invalid_equality_arena = arena_create(16 * 1024);
        assert(invalid_equality_arena != nullptr);
        ASTProgram* invalid_equality_program =
            parse(invalid_equality_arena, invalid_equality_source);
        assert(analyze(invalid_equality_arena, invalid_equality_program));
        VjWorkflowCompileResult invalid_equality_result{};
        assert(vj_workflow_compile_program(
                   invalid_equality_program, "release", std::strlen("release"),
                   &invalid_equality_result) == nullptr &&
               invalid_equality_result.error != VJ_WORKFLOW_COMPILE_OK);
        arena_destroy(invalid_equality_arena);
    }

    VjWorkflowArtifactInput artifact_input{
        artifact_source, std::strlen(artifact_source), "release", std::strlen("release")};
    VjWorkflowArtifactResult artifact_result{};
    VjWorkflowArtifact* artifact =
        vj_workflow_artifact_compile_source(&artifact_input, &artifact_result);
    assert(artifact != nullptr && artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    const VjWorkflowArtifactIdentity* identity = vj_workflow_artifact_identity(artifact);
    assert(identity != nullptr);
    bool has_ir_hash = false;
    for (uint8_t byte : identity->ir_hash) has_ir_hash = has_ir_hash || byte != 0;
    assert(has_ir_hash);

    const char* changed_artifact_source =
        "activity normalize(value: any) -> int effect local { return 1 }\n"
        "activity mergeValues(left: int, right: int) -> int effect local { return left }\n"
        "func release() {\n"
        "  map item in records as transformed:\n"
        "    normalize(item)\n"
        "  reduce transformed with mergeValues as merged\n"
        "}\n";
    VjWorkflowArtifactInput changed_input{
        changed_artifact_source, std::strlen(changed_artifact_source), "release", std::strlen("release")};
    VjWorkflowArtifactResult changed_result{};
    VjWorkflowArtifact* changed_artifact =
        vj_workflow_artifact_compile_source(&changed_input, &changed_result);
    assert(changed_artifact != nullptr && changed_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    const VjWorkflowArtifactIdentity* changed_identity =
        vj_workflow_artifact_identity(changed_artifact);
    assert(changed_identity != nullptr &&
           std::memcmp(identity->ir_hash, changed_identity->ir_hash,
                       VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) != 0);

    const char* host_artifact_source =
        "activity remote(value: int) -> int effect external;\n"
        "func release() { remote() with 1 }\n";
    VjWorkflowArtifactInput host_artifact_input{
        host_artifact_source, std::strlen(host_artifact_source),
        "release", std::strlen("release")};
    VjWorkflowArtifactResult host_artifact_result{};
    VjWorkflowArtifact* host_artifact =
        vj_workflow_artifact_compile_source(&host_artifact_input, &host_artifact_result);
    assert(host_artifact != nullptr &&
           host_artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    const char* changed_host_artifact_source =
        "activity remote(value: int) -> int effect network;\n"
        "func release() { remote() with 1 }\n";
    VjWorkflowArtifactInput changed_host_artifact_input{
        changed_host_artifact_source, std::strlen(changed_host_artifact_source),
        "release", std::strlen("release")};
    VjWorkflowArtifactResult changed_host_artifact_result{};
    VjWorkflowArtifact* changed_host_artifact = vj_workflow_artifact_compile_source(
        &changed_host_artifact_input, &changed_host_artifact_result);
    assert(changed_host_artifact != nullptr &&
           changed_host_artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    assert(std::memcmp(vj_workflow_artifact_identity(host_artifact)->ir_hash,
                       vj_workflow_artifact_identity(changed_host_artifact)->ir_hash,
                       VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) != 0);
    const char* schema_artifact_source =
        "struct Customer { value: int; }\n"
        "activity remote(value: Customer) -> Customer effect external;\n"
        "func release() { input customer: Customer remote(customer) }\n";
    VjWorkflowArtifactInput schema_artifact_input{
        schema_artifact_source, std::strlen(schema_artifact_source),
        "release", std::strlen("release")};
    VjWorkflowArtifactResult schema_artifact_result{};
    VjWorkflowArtifact* schema_artifact = vj_workflow_artifact_compile_source(
        &schema_artifact_input, &schema_artifact_result);
    assert(schema_artifact != nullptr &&
           schema_artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    const char* changed_schema_artifact_source =
        "struct Customer { value: string; }\n"
        "activity remote(value: Customer) -> Customer effect external;\n"
        "func release() { input customer: Customer remote(customer) }\n";
    VjWorkflowArtifactInput changed_schema_artifact_input{
        changed_schema_artifact_source, std::strlen(changed_schema_artifact_source),
        "release", std::strlen("release")};
    VjWorkflowArtifactResult changed_schema_artifact_result{};
    VjWorkflowArtifact* changed_schema_artifact = vj_workflow_artifact_compile_source(
        &changed_schema_artifact_input, &changed_schema_artifact_result);
    assert(changed_schema_artifact != nullptr &&
           changed_schema_artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    assert(std::memcmp(vj_workflow_artifact_identity(schema_artifact)->ir_hash,
                       vj_workflow_artifact_identity(changed_schema_artifact)->ir_hash,
                       VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) != 0);
    const char* generic_schema_artifact_source =
        "struct Envelope<T> { value: T; }\n"
        "activity remote(value: Envelope<int>) -> Envelope<int> effect external;\n"
        "func release() { input payload: Envelope<int> remote(payload) }\n";
    VjWorkflowArtifactInput generic_schema_artifact_input{
        generic_schema_artifact_source, std::strlen(generic_schema_artifact_source),
        "release", std::strlen("release")};
    VjWorkflowArtifactResult generic_schema_artifact_result{};
    VjWorkflowArtifact* generic_schema_artifact = vj_workflow_artifact_compile_source(
        &generic_schema_artifact_input, &generic_schema_artifact_result);
    assert(generic_schema_artifact != nullptr &&
           generic_schema_artifact_result.phase == VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK);
    const char* changed_generic_schema_artifact_source =
        "struct Envelope<T> { value: T; }\n"
        "activity remote(value: Envelope<string>) -> Envelope<string> effect external;\n"
        "func release() { input payload: Envelope<string> remote(payload) }\n";
    VjWorkflowArtifactInput changed_generic_schema_artifact_input{
        changed_generic_schema_artifact_source,
        std::strlen(changed_generic_schema_artifact_source), "release",
        std::strlen("release")};
    VjWorkflowArtifactResult changed_generic_schema_artifact_result{};
    VjWorkflowArtifact* changed_generic_schema_artifact =
        vj_workflow_artifact_compile_source(&changed_generic_schema_artifact_input,
                                            &changed_generic_schema_artifact_result);
    assert(changed_generic_schema_artifact != nullptr &&
           changed_generic_schema_artifact_result.phase ==
               VjWorkflowArtifactPhase::VJ_WORKFLOW_ARTIFACT_PHASE_OK &&
           std::memcmp(vj_workflow_artifact_identity(generic_schema_artifact)->ir_hash,
                       vj_workflow_artifact_identity(changed_generic_schema_artifact)->ir_hash,
                       VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) != 0);
    vj_workflow_artifact_destroy(changed_generic_schema_artifact);
    vj_workflow_artifact_destroy(generic_schema_artifact);
    vj_workflow_artifact_destroy(changed_schema_artifact);
    vj_workflow_artifact_destroy(schema_artifact);
    vj_workflow_artifact_destroy(changed_host_artifact);
    vj_workflow_artifact_destroy(host_artifact);
    vj_workflow_artifact_destroy(changed_artifact);
    vj_workflow_artifact_destroy(artifact);
    return 0;
}
