#include "vj/ir_builder.hpp"
#include "../../src/utils/vj_alloc.hpp"
#include "vj/checked_function_tables.hpp"
#include "vj/checked_cfg_program_admission.hpp"
#include "vj/checked_cfg_capture_admission.hpp"
#include "vj/checked_program_cfg_admission.hpp"
#include "vj/checked_type_graph_codec.hpp"
#include "vj/checked_program_tables_codec.hpp"
#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/checked_program_instance.hpp"
#include "vj/component_product_session.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/checked_host_record.hpp"
#include "vj/http_rate_limit_values.hpp"
#include "vj/http_server_config_values.hpp"
#include "vj/http_response_values.hpp"
#include "vj/http_request_values.hpp"
#include "vj/http_request_dispatch.hpp"
#include "vj/json_value_host.hpp"
#include "vj/sql_value_codec.hpp"
#include "vj/filesystem_host.hpp"
#include "vj/cpp_native_baseline.hpp"
#include "vj/ast_clone.hpp"
#include "vj/string_runtime.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/checked_session_nominals.hpp"
#include "vj/session_aggregate_layouts.hpp"
#include "vj/function_catalogue_admission.hpp"
#include "vj/program_instance.hpp"
#include <utility>
#include <cstddef>
#include <limits>
#include "vj/ir.hpp"
#include "../../engine/cpp/include/vj/checked_type_graph.hpp"
#include "vj/type.hpp"
#include "vj/type_impl.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/type_substitution_graph.hpp"
#include "vj/ir_view.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/compiler_host_identity.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/ir_host_contract.hpp"
#include "vj/type_view.hpp"
#include "../parser/llstar_test_helpers.h"

// Unit probes inspect the genuine owner; production frontends do not receive
// mutable heap/scheduler pointers through the public source-session interface.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <tuple>

// The fault fixture uses assert for syscall-hook installation. Keep it active
// without changing the library configuration of any engine header above.
#ifdef NDEBUG
#define VJ_FRONTEND_RESTORE_NDEBUG
#undef NDEBUG
#endif
#include "../../engine/cpp/tests/sqlite_checkpoint_failure_fixture.hpp"
#ifdef VJ_FRONTEND_RESTORE_NDEBUG
#define NDEBUG 1
#undef VJ_FRONTEND_RESTORE_NDEBUG
#endif

// Keep every engine header in its library configuration. Fixture checks remain
// active independently of NDEBUG and do not change any included class definition.
static void check_frontend_assertion(bool condition, const char* expression,
                                     const char* file, int line) {
    if (!condition) {
        std::fprintf(stderr, "%s:%d: frontend assertion failed: %s\n", file, line, expression);
        std::abort();
    }
}
#undef assert
#define assert(condition) check_frontend_assertion(static_cast<bool>((condition)), #condition, __FILE__, __LINE__)

using enum TypeKind;
using enum ASTDeclType;
using enum ASTExprType;

static void test_checked_typed_body_seal_is_fail_closed() {
    ASTFuncDecl owner{};
    ASTExpr expression{};
    expression.type = EXPR_INTEGER;
    Type integer{};
    integer.kind = TYPE_INT;
    expression.inferred_type = &integer;

    CheckedBodySummary summary;
    summary.expression_order = {&expression};
    CheckedExpressionStructure expression_structure;
    expression_structure.expression = &expression;
    expression_structure.kind = EXPR_INTEGER;
    expression_structure.has_literal_value = true;
    expression_structure.integer_value = 1;
    expression_structure.borrowable_access_chain_complete = true;
    summary.expression_structures.push_back(std::move(expression_structure));
    summary.expression_structure_index.emplace(&expression, CheckedBodySummary::ExpressionPosition{0});

    CheckedBodyFact fact;
    fact.owner = &owner;
    fact.expression = &expression;
    fact.expression_kind = EXPR_INTEGER;
    fact.checked_type = &integer;
    std::string error;
    auto sealed = CheckedTypedBody::seal(&owner, summary, std::span<const CheckedBodyFact>(&fact, 1), error);
    assert(sealed);
    assert(error.empty());

    auto malformed_expression = summary;
    malformed_expression.expression_structures[0].expression = nullptr;
    error.clear();
    sealed = CheckedTypedBody::seal(&owner, malformed_expression,
        std::span<const CheckedBodyFact>(&fact, 1), error);
    assert(!sealed);
    assert(error == "typed body seal found an expression structure outside expression order");

    malformed_expression = summary;
    malformed_expression.expression_structures.push_back(malformed_expression.expression_structures[0]);
    error.clear();
    sealed = CheckedTypedBody::seal(&owner, malformed_expression,
        std::span<const CheckedBodyFact>(&fact, 1), error);
    assert(!sealed);
    assert(error == "typed body seal requires a complete expression structure index");

    error.clear();
    sealed = CheckedTypedBody::seal(&owner, summary, {}, error);
    assert(!sealed);
    assert(error == "typed body seal found an expression without a published semantic fact");

    ASTExpr missing_statement_expression{};
    missing_statement_expression.type = EXPR_INTEGER;
    CheckedBodySummary statement_summary;
    ASTStmt statement{};
    statement.type = STMT_EXPRESSION;
    statement_summary.statements = {&statement};
    statement_summary.statement_ids.emplace(&statement, 0);
    statement_summary.control_flow.push_back({&statement, nullptr, STMT_EXPRESSION, 0});
    CheckedStatementStructure statement_structure;
    statement_structure.statement = &statement;
    statement_structure.kind = STMT_EXPRESSION;
    statement_structure.primary_expression = &missing_statement_expression;
    statement_summary.statement_structures.push_back(std::move(statement_structure));
    error.clear();
    sealed = CheckedTypedBody::seal(&owner, statement_summary, {}, error);
    assert(!sealed);
    assert(error == "typed body seal found a statement expression without a published semantic fact");

    statement_summary.statement_structures[0].primary_expression = nullptr;
    statement_summary.statement_structures[0].statement = nullptr;
    error.clear();
    sealed = CheckedTypedBody::seal(&owner, statement_summary, {}, error);
    assert(!sealed);
    assert(error == "typed body seal found a statement structure with a mismatched semantic fact");

    statement_summary.statement_structures[0].statement = &statement;
    statement_summary.statement_structures.push_back(statement_summary.statement_structures[0]);
    error.clear();
    sealed = CheckedTypedBody::seal(&owner, statement_summary, {}, error);
    assert(!sealed);
    assert(error == "typed body seal found a duplicate statement structure owner");
}

static void test_type_variable_substitution_identity() {
    auto* arena = arena_create(4096);
    TypeContext first{}, second{};
    assert(arena && type_context_init(&first, arena) && type_context_init(&second, arena));
    auto* outer = type_var_new(&first, "T");
    auto* inner = type_var_new(&first, "T");
    auto* foreign = type_var_new(&second, "T");
    assert(outer && inner && foreign && outer->as.var.id == foreign->as.var.id);
    assert(!type_equal(outer, inner) && !type_equal(outer, foreign));
    auto* nullable = type_nullable(&first, outer);
    auto* constant = type_const(&first, outer);
    assert(nullable->as.var.origin == outer && constant->as.var.origin == outer);
    Type* parameters[]{outer, inner};
    auto* signature = type_function(&first, parameters, 2, inner, false);
    const Type* variables[]{outer};
    Type* replacements[]{type_int(&first)};
    auto* substitution = vj::semantic::type_substitution_for_variables(
        &first, variables, replacements, 1);
    assert(substitution && !type_substitution_lookup(substitution, "T", 1));
    auto* applied = type_substitute(&first, signature, substitution);
    assert(type_equal(applied->as.function.param_types[0], replacements[0]));
    assert(type_equal(applied->as.function.param_types[1], inner));
    assert(type_equal(applied->as.function.return_type, inner));
    assert(signature->as.function.param_types[0] == outer);
    auto* optional_integer = type_substitute(&first, nullable, substitution);
    auto* constant_integer = type_substitute(&first, constant, substitution);
    assert(optional_integer && type_is_nullable(optional_integer));
    assert(constant_integer && type_is_const(constant_integer));
    assert(type_equal(type_substitute(&first, foreign, substitution), foreign));
    const Type* duplicate[]{outer, nullable};
    Type* two_values[]{replacements[0], type_string(&first)};
    assert(!vj::semantic::type_substitution_for_variables(&first, duplicate, two_values, 2));
    assert(!vj::semantic::type_substitution_for_variables(&first, nullptr, replacements, 1));
    type_context_destroy(&second);
    type_context_destroy(&first);
    arena_destroy(arena);
}

static void test_checked_instance_type_view() {
    using namespace vj::engine::cpp;
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    auto* parameter = type_var_new(&types, "T");
    Type* abstract_parameters[]{parameter};
    auto* template_signature = type_function(&types, abstract_parameters, 1, parameter, false);
    Symbol binding{}; binding.kind = SYMBOL_PARAMETER; binding.type = parameter;
    ASTExpr use{}; use.type = ASTExprType::EXPR_IDENTIFIER; use.inferred_type = parameter;
    use.as.identifier.checked_binding = &binding;
    ASTStmt completion{}; completion.type = ASTStmtType::STMT_RETURN;
    completion.as.return_stmt.value = &use;
    ASTCheckedFormal formal{}; formal.binding = &binding; formal.type = parameter;
    ASTDecl declaration{}; declaration.type = ASTDeclType::DECL_FUNCTION;
    declaration.as.func.body = &completion; declaration.as.func.type_param_count = 1;
    declaration.as.func.checked_formals_published = true;
    declaration.as.func.checked_formals = &formal; declaration.as.func.checked_formal_count = 1;
    Symbol function{}; function.kind = SYMBOL_FUNCTION; function.type = template_signature;
    function.declaration = &declaration;
    const Symbol* functions[]{&function};
    const CheckedInstanceTypeView::Argument integer_arguments[]{{parameter, type_int(&types)}};
    const CheckedInstanceTypeView::Argument string_arguments[]{{parameter, type_string(&types)}};
    CheckedInstanceTypeView integer_view(types, integer_arguments);
    CheckedInstanceTypeView string_view(types, string_arguments);
    for (auto* view : {&integer_view, &string_view}) {
        const auto* concrete = view->resolve(template_signature);
        assert(concrete && concrete != template_signature);
        assert(view->binding(&binding) == concrete->as.function.return_type);
        CheckedBodyDiscovery discovery;
        std::string error;
        assert(discovery.scan(functions, {}, error, *view));
        discovery.roots.push_back(concrete);
        auto graph = CheckedTypeGraph::capture_source(discovery.roots, error);
        assert(graph && error.empty());
        auto cfg = CheckedExpressionCfg::lower_function(declaration.as.func, *concrete, error,
            nullptr, nullptr, nullptr, {}, nullptr, nullptr, nullptr, nullptr, nullptr,
            nullptr, nullptr, view);
        assert(cfg && error.empty() && cfg->parameters.size() == 1);
        assert(cfg->parameters[0].scalar_type == (view == &integer_view ? VJ_CPP_SCALAR_INT : VJ_CPP_SCALAR_STRING));
        assert(view->resolve(template_signature) == concrete);
    }
    assert(integer_view.expression(&use) == type_int(&types));
    assert(string_view.expression(&use) == type_string(&types));
    assert(binding.type == parameter && use.inferred_type == parameter);
    assert(template_signature->as.function.return_type == parameter && formal.type == parameter);
    ASTExpr callable{}; callable.type = ASTExprType::EXPR_IDENTIFIER;
    callable.inferred_type = template_signature;
    assert(integer_view.publish_callable_use(&callable, template_signature));
    assert(integer_view.expression(&callable) == integer_view.resolve(template_signature));
    assert(callable.inferred_type == template_signature);
    CheckedInstanceTypeView conflicting(types, integer_arguments);
    assert(conflicting.publish_callable_use(&callable, template_signature));
    assert(!conflicting.publish_callable_use(&callable, string_view.resolve(template_signature)));
    assert(conflicting.failed() && !conflicting.resolve(parameter));
    assert(!conflicting.expression(&callable) && !conflicting.callable_use(&callable));
    CheckedInstanceTypeView identity;
    const auto used = arena_total_used(arena);
    assert(identity.resolve(template_signature) == template_signature);
    assert(arena_total_used(arena) == used);
    const CheckedInstanceTypeView::Argument bad_arguments[]{{nullptr, type_int(&types)}};
    CheckedInstanceTypeView invalid(types, bad_arguments);
    assert(!invalid.resolve(template_signature) && invalid.failed());
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_recursive_substitution_graph() {
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    auto* parameter = type_var_new(&types, "T");
    const Type* variables[]{parameter};
    Type* replacements[]{type_int(&types)};
    auto* substitution = vj::semantic::type_substitution_for_variables(&types, variables, replacements, 1);
    assert(substitution);
    auto* unchanged_array = type_array(&types, type_string(&types), -1);
    vj::semantic::TypeSubstitutionGraph unchanged(types, *substitution);
    const auto original_type_count = types.type_count;
    const auto original_arena_used = arena_total_used(arena);
    assert(unchanged.resolve(unchanged_array) == unchanged_array && !unchanged.failed());
    assert(types.type_count == original_type_count && arena_total_used(arena) == original_arena_used);
    TypeField unaffected_fields[2]{};
    unaffected_fields[0].name = "value"; unaffected_fields[0].name_length = 5;
    unaffected_fields[0].type = type_string(&types);
    unaffected_fields[1].name = "children"; unaffected_fields[1].name_length = 8;
    unaffected_fields[1].type = type_any(&types);
    auto* unaffected_node = type_struct(&types, "UnchangedNode", 13, unaffected_fields, 2);
    auto* unaffected_children = type_array(&types, unaffected_node, -1);
    unaffected_node->as.structure.fields[1].type = unaffected_children;
    assert(!type_has_unresolved_vars(unaffected_node));
    const auto unaffected_type_count = types.type_count;
    const auto unaffected_arena_used = arena_total_used(arena);
    for (size_t index = 0; index < 32; ++index) {
        vj::semantic::TypeSubstitutionGraph probe(types, *substitution);
        assert(probe.resolve(unaffected_node) == unaffected_node && !probe.failed());
        assert(probe.resolve(unaffected_children) == unaffected_children);
    }
    assert(types.type_count == unaffected_type_count && arena_total_used(arena) == unaffected_arena_used);
    TypeField fields[2]{};
    fields[0].name = "value"; fields[0].name_length = 5; fields[0].type = parameter;
    fields[1].name = "children"; fields[1].name_length = 8; fields[1].type = type_any(&types);
    auto* node = type_struct(&types, "Node", 4, fields, 2);
    auto* children = type_array(&types, node, -1);
    node->as.structure.fields[1].type = children;
    assert(type_has_unresolved_vars(node));
    vj::semantic::TypeSubstitutionGraph graph(types, *substitution);
    auto* resolved = graph.resolve(node);
    assert(resolved && !graph.failed() && resolved != node);
    assert(!type_has_unresolved_vars(resolved));
    assert(resolved->as.structure.fields[0].type == replacements[0]);
    auto* resolved_children = resolved->as.structure.fields[1].type;
    assert(resolved_children != children && resolved_children->as.array.element_type == resolved);
    assert(graph.resolve(node) == resolved && graph.resolve(children) == resolved_children);
    assert(node->as.structure.fields[0].type == parameter && children->as.array.element_type == node);

    auto* alias = type_alias(&types, "Recursive", 9, type_any(&types), nullptr, 0);
    Type* recursive_variants[]{parameter, alias};
    auto* variants = type_union(&types, recursive_variants, 2, nullptr, 0);
    alias->as.alias.aliased_type = variants;
    auto* resolved_alias = graph.resolve(alias);
    assert(resolved_alias && resolved_alias != alias && !graph.failed());
    assert(resolved_alias->as.alias.aliased_type->as.union_type.variants[0] == replacements[0]);
    assert(resolved_alias->as.alias.aliased_type->as.union_type.variants[1] == resolved_alias);

    auto* first = type_var_new(&types, "A");
    auto* second = type_var_new(&types, "B");
    first->as.var.resolved = second; second->as.var.resolved = first;
    assert(type_has_unresolved_vars(first));
    vj::semantic::TypeSubstitutionGraph invalid(types, *substitution);
    assert(type_is_error(invalid.resolve(first)) && invalid.failed());
    assert(type_is_error(invalid.resolve(node)));
    const Type* missing_key[]{nullptr};
    TypeSubstitution malformed{};
    malformed.parameter_variables = missing_key;
    malformed.param_types = replacements;
    malformed.count = 1;
    vj::semantic::TypeSubstitutionGraph missing(types, malformed);
    assert(type_is_error(missing.resolve(node)) && missing.failed());
    const Type* wrong_key[]{replacements[0]};
    malformed.parameter_variables = wrong_key;
    vj::semantic::TypeSubstitutionGraph wrong(types, malformed);
    assert(type_is_error(wrong.resolve(node)) && wrong.failed());
    const Type* repeated_keys[]{parameter, parameter};
    Type* repeated_values[]{replacements[0], replacements[0]};
    malformed.parameter_variables = repeated_keys;
    malformed.param_types = repeated_values;
    malformed.count = 2;
    vj::semantic::TypeSubstitutionGraph duplicates(types, malformed);
    assert(type_is_error(duplicates.resolve(node)) && duplicates.failed());
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_nominal_struct_owner_identity() {
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    TypeField field{};
    field.name = "value"; field.name_length = 5; field.type = type_int(&types);
    auto* first = type_struct(&types, "Box", 3, &field, 1);
    auto* foreign = type_struct(&types, "Box", 3, &field, 1);
    auto* restored = type_struct(&types, "Box", 3, &field, 1);
    assert(vj::semantic::type_struct_set_defining_module(&types, first, "/modules/first.vj"));
    assert(vj::semantic::type_struct_set_defining_module(&types, foreign, "/modules/foreign.vj"));
    assert(vj::semantic::type_struct_set_defining_module(&types, restored, "/modules/first.vj"));
    assert(vj::semantic::type_struct_set_declaration_offset(first, 17));
    assert(vj::semantic::type_struct_set_declaration_offset(foreign, 17));
    assert(vj::semantic::type_struct_set_declaration_offset(restored, 17));
    assert(!vj::semantic::type_struct_same_declaration(first, foreign));
    assert(!type_equal(first, foreign) && !type_compatible(first, foreign));
    assert(vj::semantic::type_struct_same_declaration(first, restored));
    assert(type_equal(first, restored) && type_compatible(first, restored));
    auto* modified = type_nullable(&types, first);
    assert(vj::semantic::type_struct_same_declaration(first, modified));
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_generic_call_publication() {
    const char* source =
        "struct Box<T> { value: T } "
        "impl<T> Box<T> { func choose<T>(value: T) -> T { return value; } } "
        "func first<T>(value: T) -> T { return value; } "
        "func second<T>(value: T) -> T { return value; } "
        "func pick<T>(value: [T]) -> T { return value[0]; } "
        "func pick(value: int) -> int { return value; } "
        "func phantom<T>() -> int { return 41; } "
        "func main() -> int { let number = first(41); let text = second(\"ok\"); "
        "let box: Box<int> = Box { value: 41 }; let selected: string = box.choose(\"ok\"); "
        "let explicit: string = Box::choose(box, \"ok\"); "
        "let picked = pick([41]); let unused = phantom<string>(); return number; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/fixtures/genericCallPublication.vj";
    semantic_register_builtins(analyzer);
    if (!semantic_analyze(analyzer, program)) {
        semantic_print_errors(analyzer);
        assert(false);
    }
    const auto* first = symbol_table_lookup(analyzer->symbol_table, "first");
    const auto* second = symbol_table_lookup(analyzer->symbol_table, "second");
    assert(first && second && first->declaration && second->declaration);
    const auto* first_key = analyzer->declarations.parameter_variable(&first->declaration->as.func.type_params[0]);
    const auto* second_key = analyzer->declarations.parameter_variable(&second->declaration->as.func.type_params[0]);
    assert(first_key && second_key && first_key != second_key);
    assert(first->type->as.function.param_types[0]->as.var.origin == first_key);
    assert(second->type->as.function.param_types[0]->as.var.origin == second_key);
    assert(!symbol_table_lookup(analyzer->symbol_table, "T"));
    size_t calls = 0;
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [&](ASTExpr* expression, void*) {
        if (expression->type != EXPR_CALL) return ASTVisitorResult::AST_VISIT_CONTINUE;
        const auto& call = expression->as.call;
        assert(call.checked_target && call.checked_signature && call.checked_generic_argument_count == 1);
        assert(call.checked_generic_arguments && call.checked_signature->as.function.type_param_count == 0);
        assert(!(call.checked_signature->flags & TYPE_FLAG_GENERIC));
        const std::string_view name(call.checked_target->declaration->as.func.name,
            call.checked_target->declaration->as.func.name_length);
        const bool string_argument = name == "second" || name == "choose" || name == "phantom";
        assert(call.checked_generic_arguments[0]->kind == (string_argument ? TYPE_STRING : TYPE_INT));
        assert(call.checked_signature->as.function.return_type->kind ==
            (name == "second" || name == "choose" ? TYPE_STRING : TYPE_INT));
        if (name == "choose") {
            assert(call.checked_receiver_parameter_count ==
                (call.callee->type == EXPR_MEMBER ? 1u : 0u));
            assert(call.checked_argument_count == 2);
            assert(call.checked_receiver_substitution && call.checked_receiver_substitution->count == 1);
            assert(call.checked_receiver_substitution->parameter_variables &&
                call.checked_receiver_substitution->param_types[0]->kind == TYPE_INT);
            const auto* method_key = analyzer->declarations.parameter_variable(
                &call.checked_target->declaration->as.func.type_params[0]);
            assert(method_key && call.checked_receiver_substitution->parameter_variables[0] != method_key);
        }
        auto* clone = ast_clone_expr(arena, expression, ASTCloneFlags::AST_CLONE_DEFAULT);
        assert(clone && !clone->as.call.checked_signature && !clone->as.call.checked_generic_arguments &&
            !clone->as.call.checked_generic_argument_count && !clone->as.call.checked_receiver_substitution);
        ++calls;
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    assert(ast_visitor_visit_program(&visitor, program, nullptr) == ASTVisitorResult::AST_VISIT_CONTINUE);
    assert(calls == 6);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

static void test_cfg_required_type_completeness() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<Function> functions(1); auto& function = functions[0];
    function.value_count = 3; function.local_count = 2; function.result_type = ScalarType::Void;
    function.blocks.resize(1); auto& block = function.blocks[0];
    block.terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    Instruction constant{}; constant.opcode = Opcode::IntConstant; constant.result_type = ScalarType::Int;
    Instruction store{}; store.opcode = Opcode::StoreLocal; store.result = UINT32_MAX;
    store.result_type = ScalarType::Int; store.local_slot = 0; store.left = 0;
    Instruction load{}; load.opcode = Opcode::LoadLocal; load.result = 1;
    load.result_type = ScalarType::Int; load.local_slot = 0;
    block.instructions = {constant, store, load};
    CheckedTypeTransferResult types; types.values = {{1, 1, 0}}; types.locals = {{1, 0}};
    const auto valid = [&] { return validate_cfg_type_completeness(functions, types, error); };
    assert(valid()); // Unused SSA hole and unused local capacity need no identity.
    types.values[0][0] = 0; assert(!valid()); types.values[0][0] = 1;
    types.locals[0][0] = 0; assert(!valid()); types.locals[0][0] = 1;
    types.values[0][1] = 0; assert(!valid()); types.values[0][1] = 1;
    function.parameters.push_back({2, ScalarType::Int, 1}); assert(!valid());
    types.values[0][2] = 1; assert(!valid()); types.locals[0][1] = 1; assert(valid());
    function.parameters.clear(); types.values[0][2] = 0; types.locals[0][1] = 0;
    function.captures.push_back({1, ScalarType::Int, {}}); assert(!valid());
    types.locals[0][1] = 1; assert(valid()); function.captures.clear(); types.locals[0][1] = 0;
    Instruction closure{}; closure.opcode = Opcode::MakeClosure; closure.result = 2;
    closure.result_type = ScalarType::Function; closure.captures.push_back({1, 0, ScalarType::Int, {}});
    block.instructions.push_back(closure); types.values[0][2] = 1;
    assert(!valid()); // Closure result is known; its captured source slot is not.
    types.locals[0][1] = 1; assert(valid()); block.instructions.pop_back();
    types.values[0][2] = 0; types.locals[0][1] = 0;
    block.terminator = {TerminatorKind::ConditionalBranch, 2, 0, 0}; assert(!valid());
    block.terminator = {TerminatorKind::Suspend, 2, 0, 0}; assert(!valid());
    function.result_type = ScalarType::Int;
    block.terminator = {TerminatorKind::Return, 2, 0, 0, ScalarType::Int}; assert(!valid());
    types.values[0][2] = 1; assert(valid());
    types.values[0].pop_back(); assert(!valid()); types.values[0].push_back(1);
    types.locals.clear(); assert(!valid());

    std::vector<CheckedTypeNode> nodes(4);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_I32; nodes[2].kind = IR_TYPE_VOID;
    nodes[3].kind = IR_TYPE_FUNCTION; nodes[3].children = {2};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {0, 1, 3}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"main"}; tables.function_signatures_ = {*tables.checked_types_.identity(3)};
    tables.function_results_ = {*tables.checked_types_.identity(2)}; tables.functions_.resize(1);
    auto& body = tables.functions_[0]; body.descriptor.value_count = 1; body.descriptor.local_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    body.blocks.push_back({0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0}});
    VjCppScalarCfgInstruction literal{}; literal.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    literal.result_type = VJ_CPP_SCALAR_INT; body.instructions.push_back(literal);
    assert(!admit_program_cfg(tables, error));
    assert(error.find("lacks an exact type for SSA value 0") != std::string::npos);
    assert(!CheckedProgramTablesCodec::encode(tables, {}, error));
    body.value_type_roots = {*tables.checked_types_.identity(0)};
    assert(admit_program_cfg(tables, error));
    auto bytes = CheckedProgramTablesCodec::encode(tables, {}, error); assert(bytes);
    assert(CheckedProgramTablesCodec::decode(*bytes, {}, error));
}

static void test_cfg_exact_primitive_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(5);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_I32;
    nodes[2].kind = IR_TYPE_I1; nodes[3].kind = IR_TYPE_VOID;
    nodes[4].kind = IR_TYPE_FUNCTION; nodes[4].children = {3};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {4, 0, 1, 2}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t n) { return *tables.checked_types_.identity(n); };
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.functions_.resize(1); tables.function_signatures_ = {word(4)};
    tables.function_results_ = {word(3)}; tables.functions_[0].value_type_roots.resize(8);
    tables.functions_[0].value_type_roots[0] = word(1);
    std::vector<Function> functions(1); auto& f = functions[0];
    f.value_count = 8; f.result_type = ScalarType::Void;
    f.value_types = {ScalarType::Int, ScalarType::Int, ScalarType::Int,
        ScalarType::Bool, ScalarType::Bool, ScalarType::Bool, ScalarType::Bool, ScalarType::Int};
    f.blocks.resize(1); f.blocks[0].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    const auto op = [&](Opcode opcode, uint32_t result, uint32_t left = 0, uint32_t right = 0) {
        Instruction instruction{}; instruction.opcode = opcode; instruction.result = result;
        instruction.result_type = f.value_types[result]; instruction.left = left; instruction.right = right;
        return instruction;
    };
    auto integer_helper = op(Opcode::CallHost, 7);
    integer_helper.host_module_index = integer_runtime_module;
    integer_helper.host_result_type_index = VJ_CPP_SCALAR_INT;
    integer_helper.host_function_ordinal = 1; integer_helper.call_arguments = {0, 1};
    f.blocks[0].instructions = {op(Opcode::IntConstant, 0), op(Opcode::IntConstant, 1),
        op(Opcode::AddInt, 2, 0, 1), op(Opcode::LessThanInt, 3, 0, 1),
        op(Opcode::BoolConstant, 4), op(Opcode::NotBool, 5, 4), op(Opcode::EqualBool, 6, 4, 5), integer_helper};
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *plan, error); };
    auto resolved = valid(); assert(resolved && resolved->unresolved == 0);
    assert(resolved->values[0][1] == word(1) && resolved->values[0][2] == word(1));
    assert(resolved->values[0][3] == word(2) && resolved->values[0][7] == word(1));
    for (const auto opcode : {Opcode::AddInt, Opcode::SubtractInt, Opcode::MultiplyInt}) {
        f.blocks[0].instructions[2].opcode = opcode; assert(valid());
        tables.functions_[0].value_type_roots[1] = word(0); assert(!valid());
        tables.functions_[0].value_type_roots[1] = 0;
    }
    f.blocks[0].instructions[2] = op(Opcode::NegateInt, 2, 0); assert(valid());
    tables.functions_[0].value_type_roots[2] = word(0); assert(!valid());
    tables.functions_[0].value_type_roots[2] = 0;
    f.blocks[0].instructions[3].opcode = Opcode::EqualInt; assert(valid());
    tables.functions_[0].value_type_roots[7] = word(0); assert(!valid());
    tables.functions_[0].value_type_roots[7] = 0;
    tables.functions_[0].value_type_roots[0] = 0;
    resolved = valid(); assert(resolved && resolved->values[0][0] == 0 && resolved->unresolved == 4);
    assert(resolved->values[0][3] == word(2)); // Comparison has Boolean output even with ambiguous integers.
    nodes[1].kind = IR_TYPE_I64; // Canonical duplicates are one candidate, not ambiguity.
    graph = CheckedTypeGraph::admit_owned(nodes, {4, 0, 1, 2}, error); assert(graph);
    tables.checked_types_ = std::move(*graph);
    plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.function_signatures_ = {word(4)}; tables.function_results_ = {word(3)};
    resolved = valid(); assert(resolved && resolved->unresolved == 0 && resolved->values[0][0] == word(0));
    nodes.resize(7); nodes[5].kind = IR_TYPE_STRING;
    nodes[6].kind = IR_TYPE_ARRAY; nodes[6].children = {0};
    graph = CheckedTypeGraph::admit_owned(nodes, {4, 5, 6}, error); assert(graph);
    tables.checked_types_ = std::move(*graph);
    plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.function_signatures_ = {word(4)}; tables.function_results_ = {word(3)};
    tables.functions_[0].value_type_roots = {word(6), 0, 0, 0, 0, 0};
    f.value_count = 6; f.value_types = {ScalarType::Handle, ScalarType::Int, ScalarType::Int,
        ScalarType::String, ScalarType::Bool, ScalarType::Int};
    auto length = op(Opcode::ArrayPrimitive, 1); length.immediate = 5;
    length.local_slot = *plan->layout(6); length.call_arguments = {0};
    auto read = op(Opcode::ArrayPrimitive, 5); read.immediate = 2;
    read.local_slot = length.local_slot; read.call_arguments = {0, 2};
    f.blocks[0].instructions = {length, op(Opcode::IntConstant, 2),
        op(Opcode::StringConstant, 3), op(Opcode::BoolConstant, 4), read};
    f.blocks[0].terminator = {TerminatorKind::ConditionalBranch, 4, 0, 0};
    resolved = valid(); assert(resolved && resolved->unresolved == 0);
    assert(resolved->values[0][1] == word(0) && resolved->values[0][2] == word(0));
    assert(resolved->values[0][3] == word(5) && resolved->values[0][4] == word(2));
    f.blocks[0].terminator.value = 0; assert(!valid()); // Only the branch requires this array to be Boolean.
    f.blocks[0].terminator.value = 4;
    tables.functions_[0].value_type_roots[3] = word(0); assert(!valid());
    tables.functions_[0].value_type_roots[3] = 0;
    tables.functions_[0].value_type_roots[4] = word(0); assert(!valid());
    tables.functions_[0].value_type_roots[4] = 0;
    tables.functions_[0].value_type_roots[2] = word(2); assert(!valid());
    tables.functions_[0].value_type_roots[2] = 0;
    tables.functions_[0].value_type_roots[1] = word(2); assert(!valid());
}

static void test_cfg_exact_await_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(10);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_VOID;
    nodes[2].kind = IR_TYPE_STRUCT; nodes[2].name = "First";
    nodes[3].kind = IR_TYPE_STRUCT; nodes[3].name = "Second";
    nodes[4].kind = IR_TYPE_TASK; nodes[4].children = {2};
    nodes[5].kind = IR_TYPE_TASK; nodes[5].children = {3};
    nodes[6].kind = IR_TYPE_FUNCTION; nodes[6].children = {4};
    nodes[7].kind = IR_TYPE_FUNCTION; nodes[7].children = {5};
    nodes[8].kind = IR_TYPE_TASK; nodes[8].children = {1};
    nodes[9].kind = IR_TYPE_FUNCTION; nodes[9].children = {8};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {6, 7, 9}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t n) { return *tables.checked_types_.identity(n); };
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.functions_.resize(1); tables.function_signatures_ = {word(6)}; tables.function_results_ = {word(2)};
    tables.functions_[0].value_type_roots = {word(4), word(2)};
    std::vector<Function> functions(1); auto& f = functions[0];
    f.value_count = 2; f.entry_block = 0; f.result_type = ScalarType::Handle; f.asynchronous = true;
    f.value_types = {ScalarType::Task, ScalarType::Handle}; f.blocks.resize(2);
    f.blocks[0].id = 0; f.blocks[1].id = 1;
    f.blocks[0].terminator = {TerminatorKind::Suspend, 0, 1, 0, ScalarType::Handle, word(2)};
    f.blocks[1].terminator = {TerminatorKind::Return, 1, 0, 0, ScalarType::Handle};
    Instruction resume{}; resume.opcode = Opcode::ResumeValue; resume.result = 1; resume.result_type = ScalarType::Handle;
    f.blocks[1].instructions = {resume};
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *plan, error); };
    assert(valid());
    tables.functions_[0].value_type_roots[0] = word(5); assert(!valid());
    tables.functions_[0].value_type_roots[0] = word(4);
    f.blocks[0].terminator.result_type_index = word(3); assert(!valid());
    f.blocks[0].terminator.result_type_index = UINT32_MAX; assert(!valid());
    f.blocks[0].terminator.result_type_index = 0; assert(!valid());
    f.blocks[0].terminator.result_type_index = word(0); assert(!valid());
    f.blocks[0].terminator.result_type_index = word(2);
    tables.functions_[0].value_type_roots[1] = word(3); assert(!valid());
    tables.functions_[0].value_type_roots[1] = word(2);
    f.asynchronous = false; assert(!valid()); f.asynchronous = true;
    f.blocks[1].instructions.push_back(resume); assert(!valid()); f.blocks[1].instructions.pop_back();
    f.entry_block = 1; assert(!valid()); f.entry_block = 0;
    CfgBlock bypass{}; bypass.id = 2; bypass.terminator = {TerminatorKind::Branch, 0, 1};
    f.blocks.push_back(bypass); assert(!valid()); f.blocks.pop_back();
    // Shared resume ownership requires exact completion identity, not just Handle storage.
    CfgBlock shared{}; shared.id = 2; shared.terminator = f.blocks[0].terminator;
    f.blocks.push_back(shared); assert(valid());
    f.blocks.back().terminator.result_type_index = word(3); assert(!valid());
    assert(error == "checked suspensions disagree on exact resume completion type");
    f.blocks.pop_back();
    auto suspend = f.blocks[0].terminator;
    f.blocks[0].terminator = {TerminatorKind::Branch, 0, 1}; assert(!valid());
    assert(error == "checked resume value has no owning suspension");
    f.blocks[0].terminator = suspend;
    tables.functions_[0].value_type_roots = {0, 0};
    auto inferred = valid(); assert(inferred);
    assert(inferred->values[0] == std::vector<uint32_t>({word(4), word(2)}));
    // Void completions own a resume instruction but have no result SSA slot.
    tables.function_signatures_[0] = word(9); tables.function_results_[0] = word(1);
    tables.functions_[0].value_type_roots = {word(8)};
    f.value_count = 1; f.value_types = {ScalarType::Task}; f.result_type = ScalarType::Void;
    f.blocks[0].terminator = {TerminatorKind::Suspend, 0, 1, 0, ScalarType::Void, word(1)};
    resume.result = UINT32_MAX; resume.result_type = ScalarType::Void; f.blocks[1].instructions = {resume};
    f.blocks[1].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    assert(valid());
}

static void test_cfg_exact_optional_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(13);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_VOID; nodes[2].kind = IR_TYPE_I1;
    nodes[3].kind = IR_TYPE_STRUCT; nodes[3].name = "First";
    nodes[4].kind = IR_TYPE_STRUCT; nodes[4].name = "Second";
    nodes[5].kind = IR_TYPE_ARRAY; nodes[5].children = {3};
    nodes[6].kind = IR_TYPE_ARRAY; nodes[6].children = {4};
    nodes[7].kind = IR_TYPE_NULLABLE; nodes[7].children = {5};
    nodes[8].kind = IR_TYPE_NULLABLE; nodes[8].children = {6};
    nodes[9].kind = IR_TYPE_FUNCTION; nodes[9].children = {1};
    nodes[10].kind = IR_TYPE_NULLABLE; nodes[10].children = {0};
    nodes[11].kind = IR_TYPE_NULLABLE; nodes[11].children = {2};
    nodes[12].kind = IR_TYPE_NULL;
    auto graph = CheckedTypeGraph::admit_owned(nodes, {7, 8, 9, 10, 11, 12}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t n) { return *tables.checked_types_.identity(n); };
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.functions_.resize(1); tables.function_signatures_ = {word(9)}; tables.function_results_ = {word(1)};
    tables.functions_[0].value_type_roots = {word(5), word(6), word(7), word(8), word(5), word(2), word(0), word(10), word(12), word(11)};
    std::vector<Function> functions(1); auto& f = functions[0]; f.value_count = 10;
    f.result_type = ScalarType::Void;
    f.value_types = {ScalarType::Handle, ScalarType::Handle, ScalarType::NullableHandle, ScalarType::NullableHandle,
        ScalarType::Handle, ScalarType::Bool, ScalarType::Int, ScalarType::NullableHandle,
        ScalarType::NullableHandle, ScalarType::NullableHandle};
    f.blocks.resize(1); f.blocks[0].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    const auto configure = [&](OptionalOperation operation, uint32_t inner, uint32_t result, std::vector<uint32_t> args) {
        Instruction op{}; op.opcode = Opcode::CallHost; op.host_module_index = optional_runtime_module;
        op.host_function_ordinal = static_cast<uint32_t>(operation); op.host_result_type_index = inner;
        op.result = result; op.result_type = f.value_types[result]; op.call_arguments = std::move(args);
        f.blocks[0].instructions = {op};
    };
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *plan, error); };
    const auto array_inner = *plan->layout(5) + 6;
    configure(OptionalOperation::Wrap, array_inner, 2, {0}); assert(valid());
    configure(OptionalOperation::Wrap, array_inner, 2, {1}); assert(!valid());
    configure(OptionalOperation::Wrap, array_inner, 3, {0}); assert(!valid());
    configure(OptionalOperation::Unwrap, array_inner, 4, {2}); assert(valid());
    configure(OptionalOperation::Unwrap, array_inner, 4, {3}); assert(!valid());
    configure(OptionalOperation::Unwrap, array_inner, 1, {2}); assert(!valid());
    configure(OptionalOperation::HasValue, array_inner, 5, {2}); assert(valid());
    configure(OptionalOperation::HasValue, array_inner, 5, {3}); assert(!valid());
    configure(OptionalOperation::Wrap, 2, 7, {6}); assert(valid());
    configure(OptionalOperation::Unwrap, 2, 6, {7}); assert(valid());
    configure(OptionalOperation::HasValue, 1, 5, {7}); assert(!valid());
    configure(OptionalOperation::None, 2, 7, {}); assert(valid());
    configure(OptionalOperation::None, 2, 9, {}); assert(!valid());
    configure(OptionalOperation::None, 0, 2, {}); assert(valid()); // Contextual absence is nullable First[].
    configure(OptionalOperation::None, 0, 8, {}); assert(valid()); // A standalone null literal.
    tables.functions_[0].value_type_roots[8] = word(0); assert(!valid());
    tables.functions_[0].value_type_roots[8] = 0;
    auto unresolved = valid(); assert(unresolved && unresolved->values[0][8] == 0 && unresolved->unresolved > 0);
}

static void test_cfg_exact_variant_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(8);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_VOID;
    nodes[2].kind = IR_TYPE_STRUCT; nodes[2].name = "First";
    nodes[3].kind = IR_TYPE_STRUCT; nodes[3].name = "Second";
    nodes[4].kind = IR_TYPE_STRUCT; nodes[4].name = "Choice"; nodes[4].is_variant = true;
    nodes[4].children = {1, 2, 7}; nodes[4].field_names = {"None", "Value", "Callback"};
    nodes[4].variant_tags = {7, 8, 9};
    nodes[5] = nodes[4]; nodes[5].name = "OtherChoice";
    nodes[6].kind = IR_TYPE_I1;
    nodes[7].kind = IR_TYPE_FUNCTION; nodes[7].children = {1};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {4, 5, 7}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t n) { return *tables.checked_types_.identity(n); };
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.functions_.resize(1); tables.function_signatures_ = {word(7)};
    tables.function_results_ = {word(1)};
    tables.functions_[0].value_type_roots = {word(0), word(2), word(3), word(4), word(5), word(2), word(4), word(6), 0};
    std::vector<Function> functions(1); auto& f = functions[0]; f.value_count = 9;
    f.result_type = ScalarType::Void;
    f.value_types = {ScalarType::Int, ScalarType::Handle, ScalarType::Handle, ScalarType::Handle,
        ScalarType::Handle, ScalarType::Handle, ScalarType::Handle, ScalarType::Bool, ScalarType::Function};
    f.blocks.resize(1); f.blocks[0].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    Instruction tag{}; tag.opcode = Opcode::IntConstant; tag.result = 0;
    tag.result_type = ScalarType::Int; tag.immediate = 8;
    const auto configure = [&](VariantOperation operation, uint32_t result, std::vector<uint32_t> args) {
        Instruction op{}; op.opcode = Opcode::CallHost; op.host_module_index = variant_runtime_module;
        op.host_function_ordinal = static_cast<uint32_t>(operation); op.host_result_type_index = *plan->layout(4);
        op.result = result; op.result_type = f.value_types[result]; op.call_arguments = std::move(args);
        f.blocks[0].instructions = {tag, op};
    };
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *plan, error); };
    configure(VariantOperation::Construct, 3, {0, 1}); assert(valid());
    configure(VariantOperation::Construct, 3, {0, 2}); assert(!valid());
    configure(VariantOperation::Construct, 4, {0, 1}); assert(!valid());
    configure(VariantOperation::Payload, 5, {3, 0}); assert(valid());
    configure(VariantOperation::Payload, 5, {4, 0}); assert(!valid());
    configure(VariantOperation::Payload, 2, {3, 0}); assert(!valid());
    configure(VariantOperation::Copy, 6, {3}); assert(valid());
    configure(VariantOperation::Copy, 4, {3}); assert(!valid());
    configure(VariantOperation::Tag, 0, {3}); assert(valid());
    configure(VariantOperation::Tag, 0, {4}); assert(!valid());
    configure(VariantOperation::Is, 7, {3, 0}); assert(valid());
    configure(VariantOperation::Is, 7, {4, 0}); assert(!valid());
    tag.immediate = 7; configure(VariantOperation::Construct, 3, {0}); assert(valid());
    tag.immediate = 9; configure(VariantOperation::Payload, 8, {3, 0});
    auto projection = f.blocks[0].instructions[1];
    Instruction callback{}; callback.opcode = Opcode::CallIndirect; callback.left = 8;
    callback.result_type = ScalarType::Void; callback.result = UINT32_MAX;
    f.blocks[0].instructions = {tag, callback, projection};
    auto resolved = valid(); assert(resolved && resolved->values[0][8] == word(7));
    f.blocks[0].instructions[1].call_arguments = {1}; assert(!valid());
    f.blocks[0].instructions[1].call_arguments.clear(); f.blocks[0].instructions.pop_back();
    resolved = valid(); assert(resolved && resolved->values[0][8] == 0 && resolved->unresolved > 0);
}

static void test_cfg_exact_aggregate_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(9);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_VOID;
    nodes[2].kind = IR_TYPE_STRUCT; nodes[2].name = "First";
    nodes[3].kind = IR_TYPE_STRUCT; nodes[3].name = "Second";
    nodes[4].kind = IR_TYPE_STRUCT; nodes[4].name = "Holder";
    nodes[4].children = {2}; nodes[4].field_names = {"value"};
    nodes[5].kind = IR_TYPE_ARRAY; nodes[5].children = {2};
    nodes[6].kind = IR_TYPE_ARRAY; nodes[6].children = {3};
    nodes[7].kind = IR_TYPE_FUNCTION; nodes[7].children = {1};
    nodes[8].kind = IR_TYPE_STRUCT; nodes[8].name = "Callbacks";
    nodes[8].children = {7}; nodes[8].field_names = {"invoke"};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {7, 4, 5, 6, 8}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t n) { return *tables.checked_types_.identity(n); };
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    tables.functions_.resize(1); tables.function_signatures_ = {word(7)};
    tables.function_results_ = {word(1)};
    tables.functions_[0].value_type_roots = {word(2), word(3), word(4), word(0), word(2), word(5), word(2), word(5)};
    std::vector<Function> functions(1); auto& f = functions[0];
    f.value_count = 8; f.result_type = ScalarType::Void;
    f.value_types = {ScalarType::Handle, ScalarType::Handle, ScalarType::Handle, ScalarType::Int,
        ScalarType::Handle, ScalarType::Handle, ScalarType::Handle, ScalarType::Handle};
    f.blocks.resize(1); f.blocks[0].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    Instruction constant{}; constant.opcode = Opcode::IntConstant; constant.result = 3;
    constant.result_type = ScalarType::Int; constant.immediate = 0;
    const auto configure = [&](bool array, uint32_t node, int64_t operation, uint32_t result,
                               std::vector<uint32_t> args) {
        Instruction op{}; op.opcode = array ? Opcode::ArrayPrimitive : Opcode::RecordPrimitive;
        op.local_slot = *plan->layout(node); op.immediate = operation; op.result = result;
        op.result_type = f.value_types[result]; op.call_arguments = std::move(args);
        f.blocks[0].instructions = {constant, op};
    };
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *plan, error); };
    configure(false, 4, 1, 2, {0}); assert(valid());
    configure(false, 4, 1, 2, {1}); assert(!valid());
    configure(false, 4, 2, 4, {2, 3}); assert(valid());
    configure(false, 4, 2, 4, {1, 3}); assert(!valid());
    configure(false, 4, 5, 4, {2, 3}); assert(valid());
    tables.functions_[0].value_type_roots[4] = word(3); assert(!valid());
    tables.functions_[0].value_type_roots[4] = word(2);
    configure(false, 4, 3, 2, {2, 3, 0}); assert(valid());
    configure(false, 4, 3, 2, {2, 3, 1}); assert(!valid());
    configure(false, 4, 4, 2, {2}); assert(valid());
    configure(true, 5, 1, 5, {0, 0}); assert(valid());
    configure(true, 5, 1, 5, {1}); assert(!valid());
    configure(true, 5, 2, 6, {5, 3}); assert(valid());
    configure(true, 5, 7, 6, {5, 3}); assert(valid());
    tables.functions_[0].value_type_roots[5] = word(6); assert(!valid());
    tables.functions_[0].value_type_roots[5] = word(5);
    configure(true, 5, 3, 7, {5, 3, 0}); assert(valid());
    configure(true, 5, 3, 7, {5, 3, 1}); assert(!valid());
    configure(true, 5, 6, 7, {5, 0}); assert(valid());
    configure(true, 5, 6, 7, {5, 1}); assert(!valid());
    configure(true, 5, 4, 7, {5}); assert(valid());
    tables.functions_[0].value_type_roots[7] = word(6); assert(!valid());
    tables.functions_[0].value_type_roots[7] = word(5);
    configure(true, 5, 5, 3, {5}); assert(valid());
    // Exact projection resolves a waiting indirect call without a source-value anchor.
    f.value_count = 10; f.value_types.push_back(ScalarType::Handle);
    f.value_types.push_back(ScalarType::Function);
    tables.functions_[0].value_type_roots.resize(10); // Both new values begin unresolved.
    Instruction projection{}; projection.opcode = Opcode::RecordPrimitive;
    projection.local_slot = *plan->layout(8); projection.immediate = 2;
    projection.result = 9; projection.result_type = ScalarType::Function;
    projection.call_arguments = {8, 3};
    Instruction callback{}; callback.opcode = Opcode::CallIndirect; callback.left = 9;
    callback.result = UINT32_MAX; callback.result_type = ScalarType::Void;
    // Isolate work-list ordering; composed admission separately proves dominance.
    f.blocks[0].instructions = {constant, callback, projection};
    auto resolved = valid(); assert(resolved);
    assert(resolved->values[0][8] == word(8) && resolved->values[0][9] == word(7));
    f.blocks[0].instructions[1].call_arguments = {0}; assert(!valid());
    f.blocks[0].instructions[1].call_arguments.clear();
    f.blocks[0].instructions.pop_back();
    resolved = valid(); assert(resolved && resolved->values[0][9] == 0 && resolved->unresolved > 0);
}

static void test_cfg_type_transfers() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(9);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_I1; nodes[2].kind = IR_TYPE_VOID;
    nodes[3].kind = IR_TYPE_STRUCT; nodes[3].name = "First";
    nodes[4].kind = IR_TYPE_STRUCT; nodes[4].name = "Second";
    nodes[5].kind = IR_TYPE_FUNCTION; nodes[5].children = {2, 3};
    nodes[6].kind = IR_TYPE_FUNCTION; nodes[6].children = {2, 4};
    nodes[7].kind = IR_TYPE_FUNCTION; nodes[7].children = {2};
    nodes[8].kind = IR_TYPE_FUNCTION; nodes[8].children = {5};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {5, 6, 7, 8}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    const auto word = [&](uint32_t node) { return *tables.checked_types_.identity(node); };
    tables.functions_.resize(2); tables.function_signatures_ = {word(7), word(5)};
    tables.function_results_ = {word(2), word(2)};
    tables.functions_[0].value_type_roots = {word(3), word(4), 0, 0};
    tables.globals_ = {{VJ_CPP_SCALAR_HANDLE, 0, {}}}; tables.global_types_ = {word(4)};
    std::vector<Function> functions(2);
    auto& f = functions[0]; f.value_count = 4; f.local_count = 1; f.result_type = ScalarType::Void;
    f.value_types = {ScalarType::Handle, ScalarType::Handle, ScalarType::Function, ScalarType::Handle};
    f.local_types = {ScalarType::Handle}; f.blocks.resize(1);
    f.blocks[0].terminator = {TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};
    Instruction store{}; store.opcode = Opcode::StoreLocal; store.left = 0; store.local_slot = 0;
    Instruction load{}; load.opcode = Opcode::LoadLocal; load.result = 3; load.local_slot = 0;
    Instruction identity{}; identity.opcode = Opcode::FunctionId; identity.result = 2; identity.immediate = 1;
    Instruction call{}; call.opcode = Opcode::CallIndirect; call.left = 2; call.result = UINT32_MAX;
    call.result_type = ScalarType::Void; call.call_arguments = {3};
    f.blocks[0].instructions = {store, load, identity, call};
    auto& target = functions[1]; target.value_count = 0; target.local_count = 1;
    target.result_type = ScalarType::Void; target.parameters = {{UINT32_MAX, ScalarType::Handle, 0}};
    target.local_types = {ScalarType::Handle}; target.blocks.resize(1);
    target.blocks[0].terminator = f.blocks[0].terminator;
    auto transfer_plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(transfer_plan);
    const auto valid = [&] { return admit_cfg_type_transfers(tables, functions, *transfer_plan, error); };
    auto admitted = valid(); assert(admitted);
    assert(admitted->values[0][2] == word(5) && admitted->values[0][3] == word(3));
    assert(admitted->locals[0][0] == word(3) && admitted->locals[1][0] == word(3));
    assert(admitted->unresolved == 0);
    f.blocks[0].instructions.back().call_arguments = {1}; assert(!valid());
    f.blocks[0].instructions.back().call_arguments = {3};
    f.blocks[0].instructions.back().call_arguments.clear(); assert(!valid());
    f.blocks[0].instructions.back().call_arguments = {3};
    tables.functions_[0].value_type_roots[2] = word(6); assert(!valid());
    tables.functions_[0].value_type_roots[2] = 0;
    tables.functions_[0].local_type_roots = {word(4)}; assert(!valid());
    tables.functions_[0].local_type_roots.clear();
    Instruction phi{}; phi.opcode = Opcode::Phi; phi.result = 3;
    phi.incoming = {{0, 0}, {1, 1}}; f.blocks[0].instructions.push_back(phi); assert(!valid());
    f.blocks[0].instructions.pop_back();
    Instruction global{}; global.opcode = Opcode::StoreGlobal; global.local_slot = 0; global.left = 0;
    f.blocks[0].instructions.push_back(global); assert(!valid()); f.blocks[0].instructions.pop_back();
    f.value_types[3] = ScalarType::Int; assert(!valid()); f.value_types[3] = ScalarType::Handle;
    assert(valid());
    // The downstream target starts unresolved and is awakened by a call result.
    functions.resize(3); tables.functions_.resize(3);
    tables.function_signatures_ = {word(7), word(8), word(5)};
    tables.function_results_ = {word(2), word(5), word(2)};
    auto& chained = functions[0]; chained.value_count = 5;
    chained.value_types.push_back(ScalarType::Function);
    tables.functions_[0].value_type_roots.resize(5);
    Instruction producer = call; producer.left = 2; producer.result = 4;
    producer.result_type = ScalarType::Function; producer.call_arguments.clear();
    Instruction consumer = call; consumer.left = 4;
    // Registration order deliberately places the waiting call before its producer.
    chained.blocks[0].instructions = {store, load, identity, consumer, producer};
    functions[2] = functions[1];
    auto& factory = functions[1]; factory.parameters.clear(); factory.local_count = 0;
    factory.local_types.clear(); factory.value_count = 1; factory.value_types = {ScalarType::Function};
    factory.result_type = ScalarType::Function;
    Instruction returned = identity; returned.result = 0; returned.immediate = 2;
    factory.blocks[0].instructions = {returned};
    factory.blocks[0].terminator = {TerminatorKind::Return, 0, 0, 0, ScalarType::Function};
    admitted = valid(); assert(admitted && admitted->values[0][4] == word(5));
    chained.blocks[0].instructions[3].call_arguments = {1}; assert(!valid());
    chained.blocks[0].instructions[3].call_arguments = {3}; assert(valid());
    // An unknown callee stays unresolved, never silently becoming a compatible target.
    chained.blocks[0].instructions.pop_back();
    admitted = valid(); assert(admitted && admitted->values[0][4] == 0 && admitted->unresolved > 0);
}

static void test_cfg_host_admission() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<CheckedTypeNode> nodes(7);
    nodes[0].kind = IR_TYPE_I64; nodes[1].kind = IR_TYPE_STRING; nodes[2].kind = IR_TYPE_VOID;
    nodes[3].kind = IR_TYPE_ARRAY; nodes[3].children = {0};
    nodes[4].kind = IR_TYPE_STRUCT; nodes[4].name = "Choice"; nodes[4].is_variant = true;
    nodes[4].children = {2, 0}; nodes[4].field_names = {"None", "Value"}; nodes[4].variant_tags = {7, 8};
    nodes[5].kind = IR_TYPE_ARRAY; nodes[5].children = {1};
    nodes[6].kind = IR_TYPE_FUNCTION; nodes[6].children = {5, 1, 1};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {4, 6}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    auto plan = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error); assert(plan);
    Function f{}; f.value_count = 9;
    f.value_types = {ScalarType::String, ScalarType::String, ScalarType::Function,
        ScalarType::Bool, ScalarType::Int, ScalarType::NullableHandle, ScalarType::Handle,
        ScalarType::Float, ScalarType::Bool}; f.blocks.resize(1);
    Instruction constant{}; constant.opcode = Opcode::IntConstant; constant.result = 4;
    constant.result_type = ScalarType::Int; constant.immediate = 8;
    Instruction identity{}; identity.opcode = Opcode::HostFunctionId; identity.result = 2;
    identity.result_type = ScalarType::Function;
    Instruction call{}; call.opcode = Opcode::CallHost; call.result = 8; call.left = 0;
    f.blocks[0].instructions = {constant, identity, call};
    const auto configure = [&](std::uint32_t module, std::uint32_t operation, std::uint32_t completion,
                               ScalarType result, std::vector<std::uint32_t> arguments) {
        auto& id = f.blocks[0].instructions[1]; auto& op = f.blocks[0].instructions[2];
        id.host_module_index = op.host_module_index = module;
        id.host_function_ordinal = op.host_function_ordinal = operation;
        op.host_result_type_index = completion; op.result_type = result;
        op.call_arguments = std::move(arguments); f.value_types[8] = result;
    };
    const auto valid = [&] { return validate_cfg_host_calls(f, tables, *plan, error); };
    const auto equal = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual); assert(equal);
    configure(equal->module, static_cast<std::uint32_t>(equal->identity),
        static_cast<std::uint32_t>(equal->result), ScalarType::Bool, {0, 1}); assert(valid());
    f.blocks[0].instructions[2].host_result_type_index = 0; assert(!valid());
    f.blocks[0].instructions[2].host_result_type_index = static_cast<std::uint32_t>(equal->result);
    f.blocks[0].instructions[2].call_arguments = {0, 4}; assert(!valid());
    configure(100, 999, 0, ScalarType::Bool, {}); assert(!valid());
    configure(vj_string_host_module, static_cast<std::uint32_t>(VJCompilerHostIdentity::StringHostSplit),
        *plan->layout(5), ScalarType::Handle, {0, 1}); assert(!valid());
    tables.host_signatures_[static_cast<std::uint32_t>(VJCompilerHostIdentity::StringHostSplit)] = 6;
    assert(validate_host_signature_metadata(tables.checked_types_, tables.host_signatures_, {}, error));
    assert(valid()); f.blocks[0].instructions[2].host_result_type_index = *plan->layout(3); assert(!valid());
    configure(integer_runtime_module, 1, VJ_CPP_SCALAR_INT, ScalarType::Int, {4, 4}); assert(valid());
    f.blocks[0].instructions[2].host_result_type_index = 0; assert(!valid());
    f.blocks[0].instructions[2].host_result_type_index = VJ_CPP_SCALAR_INT;
    f.blocks[0].instructions[2].call_arguments = {4, 0}; assert(!valid());
    configure(integer_runtime_module, 3, 0, ScalarType::Int, {4, 4}); assert(!valid());
    configure(optional_runtime_module, 1, 0, ScalarType::NullableHandle, {}); assert(valid());
    configure(optional_runtime_module, 2, 2, ScalarType::NullableHandle, {4}); assert(valid());
    configure(optional_runtime_module, 2, 2, ScalarType::NullableHandle, {0}); assert(!valid());
    configure(optional_runtime_module, 3, 2, ScalarType::Bool, {5}); assert(valid());
    configure(optional_runtime_module, 4, 2, ScalarType::Int, {5}); assert(valid());
    configure(optional_runtime_module, 2, *plan->layout(3) + 6, ScalarType::NullableHandle, {6}); assert(valid());
    configure(optional_runtime_module, 2, *plan->layout(4) + 6, ScalarType::NullableHandle, {6}); assert(!valid());
    configure(optional_runtime_module, 2, 6, ScalarType::NullableHandle, {6}); assert(valid());
    configure(variant_runtime_module, 1, *plan->layout(4), ScalarType::Handle, {4, 4}); assert(valid());
    f.blocks[0].instructions[2].call_arguments = {4, 0}; assert(!valid());
    f.blocks[0].instructions[2].call_arguments = {4}; assert(!valid());
    f.blocks[0].instructions[0].immediate = 7; assert(valid());
    f.blocks[0].instructions[0].immediate = 9; assert(!valid());
    f.blocks[0].instructions[0].immediate = 8;
    configure(variant_runtime_module, 3, *plan->layout(4), ScalarType::Int, {6, 4}); assert(valid());
    configure(variant_runtime_module, 5, *plan->layout(4), ScalarType::Bool, {6, 4}); assert(valid());
    configure(variant_runtime_module, 2, *plan->layout(4), ScalarType::Int, {6}); assert(valid());
    configure(variant_runtime_module, 4, *plan->layout(4), ScalarType::Handle, {6}); assert(valid());
    configure(variant_runtime_module, 1, *plan->layout(3), ScalarType::Handle, {4, 4}); assert(!valid());
    // Known indirect targets use the same contract even without call-site host IDs.
    configure(equal->module, static_cast<std::uint32_t>(equal->identity),
        static_cast<std::uint32_t>(equal->result), ScalarType::Bool, {0, 1});
    auto& indirect = f.blocks[0].instructions[2];
    indirect.opcode = Opcode::CallIndirect;
    indirect.left = 2;
    indirect.host_module_index = indirect.host_function_ordinal = 0;
    assert(valid());
    indirect.call_arguments = {0}; assert(!valid());
    indirect.call_arguments = {0, 4}; assert(!valid());
    indirect.call_arguments = {0, 1};
    indirect.result_type = ScalarType::Int; f.value_types[8] = ScalarType::Int; assert(!valid());
    indirect.result_type = ScalarType::Bool; f.value_types[8] = ScalarType::Bool;
    indirect.host_result_type_index = 0; assert(!valid());
    indirect.host_result_type_index = static_cast<std::uint32_t>(equal->result);
    // Resolve definitions across blocks independently of their serialized order.
    CfgBlock later{}; later.instructions.push_back(f.blocks[0].instructions[1]);
    f.blocks[0].instructions.erase(f.blocks[0].instructions.begin() + 1);
    f.blocks.push_back(std::move(later)); assert(valid());
    f.blocks[0].instructions[1].call_arguments = {0}; assert(!valid());
    f.blocks[0].instructions[1].call_arguments = {0, 1};
    f.blocks[0].instructions.insert(f.blocks[0].instructions.begin() + 1,
        f.blocks[1].instructions[0]); f.blocks.pop_back();
    // An unknown function value must be rejected even without a host call.
    f.blocks[0].instructions.pop_back(); f.blocks[0].instructions[1].host_module_index = 100;
    assert(!valid());
}

static void test_cfg_layout_admission() {
    using namespace vj::engine::cpp;
    std::string error;
    std::vector<AggregateLayout> layouts{{AggregateKind::Record, {{ValueKind::Int}, {ValueKind::String}}},
        {AggregateKind::Array, {{ValueKind::Int}}, 2}};
    Function function{}; function.value_count = 4;
    function.value_types = {ScalarType::Int, ScalarType::String, ScalarType::Handle, ScalarType::Int};
    function.blocks.resize(1); function.blocks[0].id = 0;
    Instruction index{}; index.opcode = Opcode::IntConstant; index.result = 3;
    index.result_type = ScalarType::Int; index.immediate = 1;
    Instruction op{}; op.opcode = Opcode::RecordPrimitive; op.local_slot = 1;
    op.immediate = 1; op.result_type = ScalarType::Handle; op.call_arguments = {0, 1};
    function.blocks[0].instructions = {index, op};
    const auto valid = [&] { return validate_cfg_aggregate_layouts(function, layouts, error); };
    assert(valid());
    function.blocks[0].instructions[1].local_slot = 3; assert(!valid());
    function.blocks[0].instructions[1].local_slot = 2; assert(!valid());
    function.blocks[0].instructions[1] = op;
    function.blocks[0].instructions[1].call_arguments = {1, 0}; assert(!valid());
    op.immediate = 2; op.call_arguments = {2, 3}; op.result_type = ScalarType::String;
    function.blocks[0].instructions[1] = op; assert(valid());
    function.blocks[0].instructions[1].result_type = ScalarType::Int; assert(!valid());
    function.blocks[0].instructions[1] = op;
    function.blocks[0].instructions[0].immediate = 2; assert(!valid());
    function.blocks[0].instructions[0].immediate = -1; assert(!valid());
    function.blocks[0].instructions[0] = index;
    op.immediate = 3; op.result_type = ScalarType::Handle; op.call_arguments = {2, 3, 1};
    function.blocks[0].instructions[1] = op; assert(valid());
    function.blocks[0].instructions[1].call_arguments[2] = 0; assert(!valid());
    op.opcode = Opcode::ArrayPrimitive; op.local_slot = 2; op.immediate = 1;
    op.call_arguments = {0, 3}; function.blocks[0].instructions[1] = op; assert(valid());
    function.blocks[0].instructions[1].call_arguments = {0}; assert(!valid());
    function.blocks[0].instructions[1].call_arguments = {0, 1}; assert(!valid());
    op.immediate = 6; op.call_arguments = {2, 0}; function.blocks[0].instructions[1] = op;
    assert(!valid()); layouts[1].fixed_length.reset(); assert(valid());
    function.blocks[0].instructions[1].call_arguments[1] = 1; assert(!valid());
    op.immediate = 7; op.call_arguments = {2, 3}; op.result_type = ScalarType::Int;
    function.blocks[0].instructions[1] = op; assert(valid());
    function.blocks[0].instructions[1].result_type = ScalarType::String; assert(!valid());
    assert(aggregate_field_storage(ValueKind::NullableInt) == ScalarType::NullableHandle);
}

static void test_host_nominal_shapes() {
    using namespace vj::engine::cpp;
    using T = VJCompilerHostType;
    std::string error;
    std::vector<CheckedTypeNode> nodes(12);
    nodes[0].kind = IR_TYPE_I1; nodes[1].kind = IR_TYPE_I64;
    nodes[2].kind = IR_TYPE_STRING; nodes[3].kind = IR_TYPE_VOID; nodes[4].kind = IR_TYPE_F64;
    nodes[5].kind = IR_TYPE_NULLABLE; nodes[5].children = {1};
    nodes[11].kind = IR_TYPE_NULLABLE; nodes[11].children = {1};
    nodes[6].kind = IR_TYPE_STRUCT; nodes[6].name = "FileMetadata";
    nodes[6].children = {0, 0, 1, 5, 11};
    nodes[6].field_names = {"isFile", "isDirectory", "length", "modifiedUnixSeconds", "modifiedUnixMilliseconds"};
    nodes[7].kind = IR_TYPE_STRUCT; nodes[7].name = "JsonValue"; nodes[7].is_variant = true;
    nodes[7].children = {3, 0, 1, 4, 2, 8, 9};
    nodes[7].field_names = {"Null", "Bool", "Integer", "Float", "String", "Array", "Object"};
    nodes[7].variant_tags = {0, 1, 2, 3, 4, 5, 6};
    nodes[8].kind = IR_TYPE_ARRAY; nodes[8].children = {7};
    nodes[9].kind = IR_TYPE_ARRAY; nodes[9].children = {10};
    nodes[10].kind = IR_TYPE_STRUCT; nodes[10].name = "JsonField";
    nodes[10].children = {2, 7}; nodes[10].field_names = {"key", "value"};
    std::unordered_map<uint32_t, uint32_t> anchors{{static_cast<uint32_t>(T::FsMetadata), 6},
        {static_cast<uint32_t>(T::JsonValue), 7}, {static_cast<uint32_t>(T::JsonField), 10}};
    const auto validates = [&](const std::vector<CheckedTypeNode>& data) {
        auto graph = CheckedTypeGraph::admit_owned(data, {6, 7, 10}, error);
        assert(graph); return validate_host_nominal_shapes(*graph, anchors, error);
    };
    assert(validates(nodes));
    auto bad = nodes; bad[5].children = {2}; assert(!validates(bad));
    bad = nodes; bad[6].children[2] = 0; assert(!validates(bad));
    bad = nodes; bad[6].field_names[2] = "unexpected"; assert(!validates(bad));
    bad = nodes; bad[8].array_fixed_length = true; bad[8].array_length = 2; assert(!validates(bad));
    bad = nodes; bad[9].children = {7}; assert(!validates(bad));
    bad = nodes; bad[7].children[3] = 1; assert(!validates(bad));
    bad = nodes; bad[10].children[0] = 1; assert(!validates(bad));
    bad = nodes; std::swap(bad[6].field_names[0], bad[6].field_names[2]);
    std::swap(bad[6].children[0], bad[6].children[2]); assert(validates(bad));
    anchors.erase(static_cast<uint32_t>(T::JsonField)); assert(!validates(nodes));
}

static void test_local_initialization_admission() {
    using namespace vj::engine::cpp;
    std::string error;
    Function function{}; function.local_count = 1; function.local_types = {ScalarType::Int};
    function.blocks.resize(4);
    for (uint32_t i = 0; i < 4; ++i) {
        function.blocks[i].id = i;
        function.blocks[i].terminator.kind = TerminatorKind::Return;
    }
    function.blocks[0].terminator = {TerminatorKind::ConditionalBranch, 0, 1, 2};
    function.blocks[1].terminator = {TerminatorKind::Branch, 0, 3};
    function.blocks[2].terminator = {TerminatorKind::Branch, 0, 3};
    Instruction load{}; load.opcode = Opcode::LoadLocal; load.local_slot = 0;
    Instruction store = load; store.opcode = Opcode::StoreLocal;
    function.blocks[3].instructions = {load};
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[1].instructions = {store};
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[2].instructions = {store};
    assert(validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions = {load, store};
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions = {store, load};
    assert(validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions.clear(); function.blocks[1].instructions.clear();
    function.blocks[2].instructions.clear();
    function.parameters = {{0, ScalarType::Int, 0}};
    assert(validate_cfg_local_initialization(function, error)); function.parameters.clear();
    function.captures = {{0, ScalarType::Int, CaptureMode::SharedCell}};
    assert(validate_cfg_local_initialization(function, error)); function.captures.clear();
    Instruction closure{}; closure.opcode = Opcode::MakeClosure;
    closure.captures = {{0, 0, ScalarType::Int, CaptureMode::SharedCell}};
    function.blocks[3].instructions = {closure};
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions = {store};
    assert(validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions.clear();
    function.blocks[0].terminator = {TerminatorKind::Branch, 0, 3};
    function.blocks[3].instructions = {load, store};
    function.blocks[3].terminator = {TerminatorKind::ConditionalBranch, 0, 3, 1};
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions = {store};
    assert(validate_cfg_local_initialization(function, error));
    function.blocks[0].terminator.kind = TerminatorKind::Suspend;
    assert(validate_cfg_local_initialization(function, error));
    function.blocks[0].instructions.clear();
    assert(!validate_cfg_local_initialization(function, error));
    function.blocks[0].terminator = {TerminatorKind::Return};
    assert(validate_cfg_local_initialization(function, error));
    std::swap(function.blocks[0], function.blocks[3]);
    assert(validate_cfg_local_initialization(function, error));
}

static void test_shared_capture_admission() {
    using namespace vj::engine::cpp;
    std::string error;
    Function source{}, target{};
    source.local_count = target.local_count = 1;
    source.local_types = target.local_types = {ScalarType::Int};
    Instruction closure{}; closure.opcode = Opcode::MakeClosure;
    closure.target_function = 1;
    closure.captures = {{0, 0, ScalarType::Int, CaptureMode::Value}};
    source.blocks.resize(1); source.blocks[0].instructions = {closure};
    const std::vector<Function> seed{source, target};
    auto functions = seed;
    const auto admit = [&](std::size_t first = 0) {
        return admit_cfg_capture_layouts(functions.size(), first,
            [&](std::size_t i) -> Function& { return functions[i]; }, error);
    };
    assert(admit() && functions[1].closure_code && functions[1].captures.size() == 1);
    assert(admit());
    const auto rejects = [&] { assert(!admit()); assert(!error.empty()); functions = seed; };
    functions = seed; functions[0].blocks[0].instructions[0].target_function = 2; rejects();
    functions[0].blocks[0].instructions[0].captures[0].source_local_slot = 1; rejects();
    functions[0].blocks[0].instructions[0].captures[0].target_local_slot = 1; rejects();
    functions[0].local_types[0].reset(); rejects();
    functions[1].local_types[0].reset(); rejects();
    functions[1].local_types[0] = ScalarType::Bool; rejects();
    functions[1].parameters.push_back({0, ScalarType::Int, 0}); rejects();
    functions[0].blocks[0].instructions[0].captures.push_back(closure.captures[0]); rejects();
    functions[0].blocks[0].instructions[0].captures[0].mode = static_cast<CaptureMode>(2); rejects();
    functions[0].blocks[0].instructions[0].captures[0].type = ScalarType::Void; rejects();
    functions[0].blocks[0].instructions.push_back(closure);
    functions[0].blocks[0].instructions.back().captures[0].mode = CaptureMode::SharedCell; rejects();
    assert(!admit(3));
    functions = {target, source}; functions[1].blocks[0].instructions[0].target_function = 0;
    assert(!admit(1) && !functions[0].closure_code && functions[0].captures.empty());
    functions[0].closure_code = true;
    functions[0].captures = {{0, ScalarType::Int, CaptureMode::Value}};
    assert(admit(1));
    functions[1].blocks[0].instructions[0].captures[0].mode = CaptureMode::SharedCell;
    assert(!admit(1) && functions[0].captures[0].mode == CaptureMode::Value);
    functions = seed; functions[0].blocks[0].instructions[0].captures.clear();
    assert(admit() && functions[1].closure_code && functions[1].captures.empty());

    CheckedFunctionTables raw;
    raw.descriptor.value_count = 1; raw.descriptor.local_count = 1;
    raw.descriptor.result_type = VJ_CPP_SCALAR_FUNCTION;
    raw.blocks.push_back({0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_FUNCTION, 0}});
    VjCppScalarCfgInstruction make{}; make.opcode = VJ_CPP_OPCODE_MAKE_CLOSURE;
    make.result_type = VJ_CPP_SCALAR_FUNCTION; make.target_function = 1; make.reserved2 = 1;
    raw.instructions.push_back(make);
    VjCppScalarCfgCapture capture{0, 0, VJ_CPP_SCALAR_INT, VJ_CPP_CAPTURE_VALUE};
    auto view = raw.view(); std::vector<ScalarType> types;
    assert(admit_cfg_function(&view, error, types, true, &capture, 1, true));
    capture.scalar_type = 256;
    assert(!admit_cfg_function(&view, error, types, true, &capture, 1, true));
}

static void test_capture_nominal_relationships() {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedProgramTables tables; tables.functions_.resize(3);
    for (auto& function : tables.functions_) function.descriptor.local_count = 2;
    VjCppScalarCfgInstruction constructor{}; constructor.opcode = VJ_CPP_OPCODE_MAKE_CLOSURE;
    constructor.target_function = 2; constructor.reserved2 = 1;
    tables.functions_[0].instructions = {constructor};
    constructor.reserved = 1; tables.functions_[1].instructions = {constructor};
    tables.captures_ = {{0, 0, VJ_CPP_SCALAR_HANDLE, VJ_CPP_CAPTURE_VALUE},
        {1, 0, VJ_CPP_SCALAR_HANDLE, VJ_CPP_CAPTURE_VALUE}};
    // Canonical words are supplied by the prior metadata gate; this isolates
    // relationship matching and deliberately uses equal scalar HANDLE storage.
    tables.capture_types_ = {1, 1};
    const auto valid = [&] { return validate_capture_type_relationships(tables, error); };
    assert(valid()); tables.capture_types_[1] = 2; assert(!valid());
    tables.capture_types_[1] = 1; tables.captures_[1].target_local_slot = 1; assert(!valid());
    tables.captures_[1].target_local_slot = 0;
    tables.captures_[1].mode = VJ_CPP_CAPTURE_SHARED_CELL; assert(!valid());
    tables.captures_[1].mode = VJ_CPP_CAPTURE_VALUE;
    tables.functions_[1].instructions[0].target_function = 3; assert(!valid());
    tables.functions_[1].instructions[0].target_function = 2;
    tables.functions_[1].instructions[0].reserved = UINT32_MAX; assert(!valid());
    tables.functions_[1].instructions[0].reserved = 1;
    tables.functions_[1].instructions[0].reserved2 = 2; assert(!valid());
    tables.functions_[1].instructions[0].reserved2 = 1;
    tables.captures_[1].source_local_slot = 2; assert(!valid());
    tables.captures_[1].source_local_slot = 1;
    tables.capture_types_.pop_back(); assert(!valid());
    tables.capture_types_.push_back(1); assert(valid());
    for (auto& function : tables.functions_)
        for (auto& op : function.instructions) { op.reserved = 0; op.reserved2 = 0; }
    assert(valid());
    tables.functions_[1].instructions[0].reserved2 = 1; assert(!valid());
}

static void test_owned_global_type_identities() {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedTypeNode first; first.kind = IR_TYPE_STRUCT; first.name = "First";
    CheckedTypeNode second = first; second.name = "Second";
    CheckedTypeNode void_type; void_type.kind = IR_TYPE_VOID;
    CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION; signature.children = {2};
    auto graph = CheckedTypeGraph::admit_owned({first, second, void_type, signature}, {3}, error);
    assert(graph && !graph->equivalent(0, 1));
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"main"};
    tables.function_signatures_ = {*tables.checked_types_.identity(3)};
    tables.function_results_ = {*tables.checked_types_.identity(2)};
    CheckedFunctionTables function; function.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    function.blocks.push_back({0, 0, 0, {VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0}});
    tables.functions_.push_back(function);
    tables.globals_ = {{VJ_CPP_SCALAR_HANDLE, 0, {}}, {VJ_CPP_SCALAR_HANDLE, 0, {}}};
    tables.global_types_ = {*tables.checked_types_.identity(0), *tables.checked_types_.identity(1)};
    tables.captures_ = {{0, 0, VJ_CPP_SCALAR_HANDLE, VJ_CPP_CAPTURE_VALUE},
        {1, 1, VJ_CPP_SCALAR_HANDLE, VJ_CPP_CAPTURE_SHARED_CELL}};
    tables.capture_types_ = tables.global_types_;
    assert(tables.capture_types_[0] != tables.capture_types_[1]);
    assert(tables.global_types_[0] != tables.global_types_[1]);
    assert(validate_program_metadata(tables, error));
    auto moved = std::move(tables);
    assert(moved.global_types_[0] != moved.global_types_[1] && validate_program_metadata(moved, error));
    assert(moved.capture_types_[0] != moved.capture_types_[1]);
    const auto valid_capture_type = moved.capture_types_[0];
    moved.capture_types_[0] = *moved.checked_types_.identity(2);
    assert(!validate_program_metadata(moved, error));
    moved.capture_types_[0] = valid_capture_type;
    moved.global_types_[1] = *moved.checked_types_.identity(2);
    assert(!validate_program_metadata(moved, error));
}

static void test_program_tables_codec() {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION; signature.children = {0};
    auto graph = CheckedTypeGraph::admit_owned({integer, signature}, {1}, error); assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"codecEntry"};
    tables.function_source_offsets_ = {41};
    tables.function_source_paths_ = {"package/src/codecEntry.vj"};
    tables.function_signatures_ = {*tables.checked_types_.identity(1)};
    tables.function_results_ = {*tables.checked_types_.identity(0)};
    CheckedFunctionTables function; function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.descriptor.value_count = 1; function.descriptor.local_count = 1;
    function.blocks.push_back({0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction constant{}; constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    constant.result_type = VJ_CPP_SCALAR_INT; constant.immediate = -17;
    function.instructions.push_back(constant);
    function.value_type_roots = {*tables.checked_types_.identity(0)};
    function.local_type_roots = {0}; // Unused compiler slot remains unresolved.
    tables.functions_.push_back(function);
    tables.globals_.push_back({VJ_CPP_SCALAR_INT, 0, {}});
    tables.global_types_.push_back(*tables.checked_types_.identity(0));
    assert(tables.literals_.append(std::string_view("a\0b", 3), error));
    CheckedProgramTablesCodec::Limits limits;
    auto bytes = CheckedProgramTablesCodec::encode(tables, limits, error); assert(bytes);
    assert((*bytes)[0] == 'V' && (*bytes)[1] == 'P' && (*bytes)[2] == 'T' && (*bytes)[3] == '1');
    auto decoded = CheckedProgramTablesCodec::decode(*bytes, limits, error); assert(decoded);
    assert(decoded->functions_[0].instructions[0].immediate == -17);
    assert(decoded->function_source_offsets_ == tables.function_source_offsets_);
    assert(decoded->function_source_paths_ == tables.function_source_paths_);
    assert(decoded->functions_[0].value_type_roots == function.value_type_roots);
    assert(decoded->functions_[0].local_type_roots == function.local_type_roots);
    assert(decoded->literals_.strings()[0] == std::string("a\0b", 3));
    assert(decoded->globals_[0].initialized == 0 && decoded->globals_[0].initial_value.payload == 0);
    assert(!decoded->functions_[0].descriptor.instructions);
    auto moved = std::move(*decoded);
    auto reencoded = CheckedProgramTablesCodec::encode(moved, limits, error); assert(reencoded == bytes);
    for (const auto immediate : {INT64_MIN, INT64_MAX}) {
        tables.functions_[0].instructions[0].immediate = immediate;
        auto extreme = CheckedProgramTablesCodec::encode(tables, limits, error); assert(extreme);
        auto restored = CheckedProgramTablesCodec::decode(*extreme, limits, error); assert(restored);
        assert(restored->functions_[0].instructions[0].immediate == immediate);
    }
    tables.functions_[0].instructions[0].immediate = -17;
    for (std::size_t end = 0; end < bytes->size(); ++end)
        assert(!CheckedProgramTablesCodec::decode(std::span(*bytes).first(end), limits, error));
    auto corrupt = *bytes; corrupt.push_back(0);
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    corrupt = *bytes; corrupt[0] ^= 1;
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    corrupt = *bytes; corrupt[4] = 1;
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    assert((*bytes)[4] == 3);
    corrupt = *bytes; corrupt[4] = 2;
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    const auto type_bytes = std::uint32_t((*bytes)[8]) | (std::uint32_t((*bytes)[9]) << 8) |
        (std::uint32_t((*bytes)[10]) << 16) | (std::uint32_t((*bytes)[11]) << 24);
    const auto first_map = std::size_t{16} + type_bytes;
    corrupt = *bytes; corrupt[first_map] = 2;
    corrupt.insert(corrupt.begin() + static_cast<std::ptrdiff_t>(first_map + 4), 16, 0);
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    assert(error == "invalid or oversized checked program tables");
    // Descending keys must fail preflight as well as duplicate keys.
    corrupt[first_map + 4] = 1;
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    assert(error == "invalid or oversized checked program tables");
    corrupt = *bytes;
    const std::string name = "codecEntry";
    auto at = std::search(corrupt.begin(), corrupt.end(), name.begin(), name.end());
    assert(at != corrupt.end());
    const auto descriptor = static_cast<std::size_t>(at - corrupt.begin()) + name.size();
    for (unsigned i = 0; i < 4; ++i) corrupt[descriptor + i] = 255;
    assert(!CheckedProgramTablesCodec::decode(corrupt, limits, error));
    auto small = limits; small.values = 0;
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    assert(!CheckedProgramTablesCodec::encode(tables, small, error));
    small = limits; small.locals = 0;
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    small = limits; small.string_bytes = 0;
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    small = limits; small.rows = 0;
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    small = limits; small.functions = 0;
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    small = limits; small.bytes = bytes->size() - 1;
    assert(!CheckedProgramTablesCodec::encode(tables, small, error));
    assert(!CheckedProgramTablesCodec::decode(*bytes, small, error));
    auto& anchored = tables.functions_[0];
    anchored.value_type_roots = {UINT32_MAX};
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error));
    anchored.value_type_roots = {*tables.checked_types_.identity(1)};
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error)); // Function is not Int storage.
    anchored.value_type_roots = {*tables.checked_types_.identity(0), 0};
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error));
    anchored.value_type_roots = function.value_type_roots;
    anchored.local_type_roots = {0, 0};
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error));
    anchored.local_type_roots = {UINT32_MAX};
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error));
    anchored.local_type_roots = function.local_type_roots;
    assert(CheckedProgramTablesCodec::encode(tables, limits, error) == bytes);
    tables.globals_[0].initialized = 1;
    assert(!CheckedProgramTablesCodec::encode(tables, limits, error));
}

static void test_owned_program_metadata() {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode void_type; void_type.kind = IR_TYPE_VOID;
    CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION; signature.children = {0};
    CheckedTypeNode init_signature = signature; init_signature.children = {1};
    auto graph = CheckedTypeGraph::admit_owned({integer, void_type, signature, init_signature}, {2, 3}, error);
    assert(graph);
    CheckedProgramTables tables; tables.checked_types_ = std::move(*graph);
    tables.function_signatures_ = {*tables.checked_types_.identity(2), *tables.checked_types_.identity(3)};
    tables.function_results_ = {*tables.checked_types_.identity(0), *tables.checked_types_.identity(1)};
    tables.function_names_ = {"main", "<initialize:value>"};
    CheckedFunctionTables main; main.descriptor.result_type = VJ_CPP_SCALAR_INT;
    main.descriptor.value_count = 1;
    main.blocks.push_back({0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction constant{}; constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    constant.result_type = VJ_CPP_SCALAR_INT; main.instructions.push_back(constant);
    CheckedFunctionTables initializer; initializer.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    initializer.blocks.push_back({0, 0, 0, {VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0}});
    tables.functions_ = {main, initializer}; tables.initializers_ = {1};
    tables.globals_.push_back({VJ_CPP_SCALAR_INT, 0, {}});
    tables.global_types_.push_back(*tables.checked_types_.identity(0));
    assert(tables.literals_.append("owned", error));
    assert(validate_program_metadata(tables, error));
    auto admitted_cfg = admit_program_cfg(tables, error);
    assert(admitted_cfg && admitted_cfg->size() == 2 && (*admitted_cfg)[0].value_types[0] == ScalarType::Int);
    auto invalid_cfg = tables;
    invalid_cfg.functions_[0].blocks[0].terminator.value = 1;
    assert(validate_program_metadata(invalid_cfg, error));
    assert(!admit_program_cfg(invalid_cfg, error));
    invalid_cfg = tables;
    invalid_cfg.functions_[1].blocks.clear();
    invalid_cfg.functions_[1].descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    assert(!admit_program_cfg(invalid_cfg, error));
    const auto rejects = [&](CheckedProgramTables bad) { assert(!validate_program_metadata(bad, error)); assert(!error.empty()); };
    auto bad = tables; bad.entry_ = 2; rejects(bad);
    bad = tables; bad.functions_.clear(); rejects(bad);
    bad = tables; bad.function_names_.clear(); rejects(bad);
    bad = tables; bad.function_names_[0] = ""; rejects(bad);
    bad = tables; bad.function_names_[0] = std::string("a\0b", 3); rejects(bad);
    bad = tables; bad.functions_[0].descriptor.instructions = tables.functions_[0].instructions.data(); rejects(bad);
    bad = tables; bad.global_types_.clear(); rejects(bad);
    bad = tables; bad.global_types_[0] = 0; rejects(bad);
    bad = tables; bad.global_types_[0] = UINT32_MAX; rejects(bad);
    bad = tables; bad.global_types_[0] = *tables.checked_types_.identity(1); rejects(bad);
    bad = tables; bad.globals_[0].initialized = 1; rejects(bad);
    bad = tables; bad.globals_[0].initial_value.payload = 1; rejects(bad);
    bad = tables; bad.globals_[0].scalar_type = VJ_CPP_SCALAR_VOID; rejects(bad);
    bad = tables; bad.initializers_ = {1, 1}; rejects(bad);
    bad = tables; bad.initializers_ = {0}; rejects(bad);
    bad = tables; bad.initializers_ = {2}; rejects(bad);
    bad = tables; bad.functions_[1].descriptor.asynchronous = 1; rejects(bad);
    bad = tables; bad.captures_.push_back({0, 0, VJ_CPP_SCALAR_VOID, 0});
    bad.capture_types_.push_back(*tables.checked_types_.identity(0)); rejects(bad);
    bad = tables; bad.captures_.push_back({0, 0, VJ_CPP_SCALAR_INT, 2});
    bad.capture_types_.push_back(*tables.checked_types_.identity(0)); rejects(bad);
    bad = tables; bad.captures_.push_back({0, 0, VJ_CPP_SCALAR_INT, 0}); rejects(bad);
    bad.capture_types_.push_back(0); rejects(bad);
    bad.capture_types_[0] = UINT32_MAX; rejects(bad);
    bad.capture_types_[0] = *tables.checked_types_.identity(1); rejects(bad);
    bad.capture_types_[0] = *tables.checked_types_.identity(0);
    assert(validate_program_metadata(bad, error));
    bad = tables; bad.functions_[0].instructions[0].opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
    bad.functions_[0].instructions[0].result_type = VJ_CPP_SCALAR_STRING;
    bad.functions_[0].instructions[0].immediate = 1; rejects(bad);
    const auto* retained = tables.checked_types_.nodes().data();
    auto moved = std::move(tables);
    assert(moved.checked_types_.nodes().data() == retained && moved.literals_.strings()[0] == "owned");
    assert(validate_program_metadata(moved, error));
}

static void test_owned_host_signature_metadata() {
    using namespace vj::engine::cpp;
    CheckedTypeNode string; string.kind = IR_TYPE_STRING;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode metadata; metadata.kind = IR_TYPE_STRUCT; metadata.name = "FileMetadata";
    CheckedTypeNode other = metadata; other.name = "OtherMetadata";
    CheckedTypeNode fs_signature; fs_signature.kind = IR_TYPE_FUNCTION; fs_signature.children = {2, 0};
    CheckedTypeNode get_signature = fs_signature; get_signature.children = {0, 0};
    CheckedTypeNode optional; optional.kind = IR_TYPE_NULLABLE; optional.children = {0};
    CheckedTypeNode lookup_signature = fs_signature; lookup_signature.children = {6, 0};
    CheckedTypeNode null; null.kind = IR_TYPE_NULL;
    CheckedTypeNode nullable_union; nullable_union.kind = IR_TYPE_UNION; nullable_union.children = {8, 0};
    CheckedTypeNode union_signature = fs_signature; union_signature.children = {9, 0};
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned({string, integer, metadata, other, fs_signature,
        get_signature, optional, lookup_signature, null, nullable_union, union_signature}, {4, 5, 7, 10}, error);
    assert(graph);
    const auto fs = static_cast<uint32_t>(VJCompilerHostIdentity::FsMetadata);
    const auto get = static_cast<uint32_t>(VJCompilerHostIdentity::EnvironmentGet);
    const auto lookup = static_cast<uint32_t>(VJCompilerHostIdentity::EnvironmentLookup);
    const auto anchor = static_cast<uint32_t>(VJCompilerHostType::FsMetadata);
    std::unordered_map<uint32_t, uint32_t> signatures{{fs, 4}, {get, 5}, {lookup, 7}}, anchors{{anchor, 2}};
    const auto verifies = [&] { return validate_host_signature_metadata(*graph, signatures, anchors, error); };
    assert(verifies()); signatures[lookup] = 10; assert(verifies());
    signatures[lookup] = 5; assert(!verifies()); signatures[lookup] = 7;
    anchors[anchor] = 3; assert(!verifies()); anchors[anchor] = 2;
    anchors.clear(); assert(!verifies()); anchors[anchor] = 2;
    anchors[anchor] = UINT32_MAX; assert(!verifies()); anchors[anchor] = 2;
    anchors[static_cast<uint32_t>(VJCompilerHostType::Int)] = 1; assert(!verifies());
    anchors.erase(static_cast<uint32_t>(VJCompilerHostType::Int));
    anchors[static_cast<uint32_t>(VJCompilerHostType::DbSqlValue)] = 2; assert(!verifies());
    anchors.erase(static_cast<uint32_t>(VJCompilerHostType::DbSqlValue));
    signatures[UINT32_MAX] = 5; assert(!verifies()); signatures.erase(UINT32_MAX);
    signatures[get] = 1; assert(!verifies()); signatures[get] = UINT32_MAX; assert(!verifies());
    signatures[get] = 5;
    auto bytes = CheckedTypeGraphCodec::encode(*graph, CheckedTypeGraphCodec::Limits{}, error);
    assert(bytes);
    auto rebuilt = CheckedTypeGraphCodec::decode(*bytes, CheckedTypeGraphCodec::Limits{}, error);
    assert(rebuilt && validate_host_signature_metadata(*rebuilt, signatures, anchors, error));
}

static void test_owned_callable_signature_admission() {
    using namespace vj::engine::cpp;
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode boolean; boolean.kind = IR_TYPE_I1;
    CheckedTypeNode record; record.kind = IR_TYPE_STRUCT; record.name = "First";
    CheckedTypeNode other = record; other.name = "Second";
    CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION; signature.children = {2, 0};
    CheckedTypeNode task; task.kind = IR_TYPE_TASK; task.children = {2};
    CheckedTypeNode async_signature = signature; async_signature.children[0] = 5;
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(
        {integer, boolean, record, other, signature, task, async_signature, integer}, {4, 6}, error);
    assert(graph && graph->identity(0) == graph->identity(7));
    CheckedFunctionTables function; function.descriptor.result_type = VJ_CPP_SCALAR_HANDLE;
    function.parameters.push_back({0, VJ_CPP_SCALAR_INT, 0});
    std::vector<CheckedFunctionTables> functions{function};
    std::vector<uint32_t> signatures{*graph->identity(4)}, completions{*graph->identity(2)};
    const auto verifies = [&] { return validate_function_signatures(*graph, functions, signatures, completions, error); };
    assert(verifies());
    // Same scalar HANDLE cannot substitute a distinct nominal completion.
    completions[0] = *graph->identity(3); assert(!verifies());
    completions[0] = *graph->identity(2);
    functions[0].parameters[0].scalar_type = VJ_CPP_SCALAR_BOOL; assert(!verifies());
    functions[0] = function; functions[0].descriptor.result_type = VJ_CPP_SCALAR_INT; assert(!verifies());
    functions[0] = function; functions[0].descriptor.asynchronous = 1; assert(!verifies());
    signatures[0] = *graph->identity(6); assert(verifies());
    completions[0] = *graph->identity(5); assert(!verifies());
    completions[0] = *graph->identity(2);
    functions[0].descriptor.asynchronous = 2; assert(!verifies());
    functions[0] = function; signatures[0] = 0; assert(!verifies());
    signatures[0] = UINT32_MAX; assert(!verifies());
    signatures[0] = *graph->identity(2); assert(!verifies());
    signatures[0] = *graph->identity(4); completions[0] = 0; assert(!verifies());
    completions.clear(); assert(!verifies());
    completions = {*graph->identity(2)}; functions[0].parameters.clear(); assert(!verifies());
    // Persisted type reconstruction retains callable metadata interpretation.
    functions[0] = function;
    auto bytes = CheckedTypeGraphCodec::encode(*graph, CheckedTypeGraphCodec::Limits{}, error);
    auto rebuilt = CheckedTypeGraphCodec::decode(*bytes, CheckedTypeGraphCodec::Limits{}, error);
    assert(rebuilt && validate_function_signatures(*rebuilt, functions, signatures, completions, error));
}

static void test_cfg_dominance() {
    using namespace vj::engine::cpp;
    std::string error;
    const auto verify = [](const Function& function, std::string& diagnostic) {
        auto topology = CheckedCfgTopology::build(std::span<const CfgBlock>(function.blocks),
            function.entry_block, diagnostic);
        return topology && validate_cfg_dominance(function, *topology, diagnostic);
    };
    // Exhaust all three-block graphs with at most two successors per block.
    // Compare LT dominance to independent reachability with a definition removed.
    for (unsigned mask = 0; mask < 512; ++mask) {
        std::array<std::vector<uint32_t>, 3> edges;
        bool supported = true;
        for (uint32_t from = 0; from < 3; ++from) {
            for (uint32_t to = 0; to < 3; ++to)
                if (mask & (1u << (3 * from + to))) edges[from].push_back(to);
            supported &= edges[from].size() <= 2;
        }
        if (!supported) continue;
        const auto reaches = [&](uint32_t target, uint32_t removed) {
            std::array<bool, 3> seen{};
            std::vector<uint32_t> work;
            if (removed != 0) { seen[0] = true; work.push_back(0); }
            while (!work.empty()) {
                const auto from = work.back(); work.pop_back();
                for (const auto to : edges[from])
                    if (to != removed && !seen[to]) { seen[to] = true; work.push_back(to); }
            }
            return seen[target];
        };
        for (uint32_t definition = 0; definition < 3; ++definition)
            for (uint32_t use = 0; use < 3; ++use) {
                Function function{};
                function.value_count = 5; function.entry_block = 0; function.result_type = ScalarType::Void;
                function.parameters.push_back({3, ScalarType::Bool, 0}); function.local_count = 1;
                for (uint32_t id = 0; id < 3; ++id) {
                    CfgBlock block{}; block.id = id; block.terminator.kind = TerminatorKind::Return;
                    block.terminator.value = UINT32_MAX;
                    if (edges[id].size() == 1) {
                        block.terminator.kind = TerminatorKind::Branch;
                        block.terminator.first_block = edges[id][0];
                    } else if (edges[id].size() == 2) {
                        block.terminator.kind = TerminatorKind::ConditionalBranch;
                        block.terminator.value = 3;
                        block.terminator.first_block = edges[id][0]; block.terminator.second_block = edges[id][1];
                    }
                    Instruction constant{}; constant.opcode = Opcode::IntConstant;
                    constant.result = id; constant.result_type = ScalarType::Int;
                    block.instructions.push_back(constant);
                    if (id == use) {
                        Instruction negate{}; negate.opcode = Opcode::NegateInt;
                        negate.result = 4; negate.result_type = ScalarType::Int; negate.left = definition;
                        block.instructions.push_back(negate);
                    }
                    function.blocks.push_back(std::move(block));
                }
                const bool expected = !reaches(use, UINT32_MAX) ||
                    (reaches(definition, UINT32_MAX) && !reaches(use, definition));
                assert(verify(function, error) == expected);
                std::reverse(function.blocks.begin(), function.blocks.end());
                assert(verify(function, error) == expected);
            }
    }
    Function linear{}; linear.value_count = 2; linear.entry_block = 0; linear.result_type = ScalarType::Int;
    CfgBlock block{}; block.id = 0; block.terminator.kind = TerminatorKind::Return; block.terminator.value = 1;
    Instruction constant{}; constant.opcode = Opcode::IntConstant; constant.result = 0; constant.result_type = ScalarType::Int;
    Instruction negate{}; negate.opcode = Opcode::NegateInt; negate.result = 1; negate.result_type = ScalarType::Int;
    block.instructions = {constant, negate}; linear.blocks.push_back(block);
    assert(verify(linear, error));
    std::reverse(linear.blocks[0].instructions.begin(), linear.blocks[0].instructions.end());
    assert(!verify(linear, error));
    Function diamond{}; diamond.value_count = 4; diamond.entry_block = 0; diamond.result_type = ScalarType::Int;
    diamond.parameters.push_back({0, ScalarType::Bool, 0});
    CfgBlock entry{}; entry.id = 0; entry.terminator = {TerminatorKind::ConditionalBranch, 0, 1, 2};
    CfgBlock left{}; left.id = 1; left.terminator = {TerminatorKind::Branch, 0, 3};
    constant.result = 1; left.instructions = {constant};
    CfgBlock right = left; right.id = 2; right.instructions[0].result = 2;
    CfgBlock merge{}; merge.id = 3; merge.terminator = {TerminatorKind::Return, 3};
    Instruction phi{}; phi.opcode = Opcode::Phi; phi.result = 3; phi.result_type = ScalarType::Int;
    phi.incoming = {{1, 1}, {2, 2}}; merge.instructions = {phi};
    diamond.blocks = {entry, left, right, merge};
    assert(verify(diamond, error));
    diamond.blocks[3].instructions[0].incoming[1].value = 1;
    assert(!verify(diamond, error));
    // Loop phi may read its own value at the predecessor exit.
    Function loop{}; loop.value_count = 2; loop.entry_block = 0; loop.result_type = ScalarType::Void;
    entry = {}; entry.id = 0; entry.terminator = {TerminatorKind::Branch, 0, 1};
    constant.result = 0; entry.instructions = {constant};
    merge = {}; merge.id = 1; merge.terminator = {TerminatorKind::Branch, 0, 1};
    phi.result = 1; phi.incoming = {{0, 0}, {1, 1}}; merge.instructions = {phi};
    loop.blocks = {entry, merge}; assert(verify(loop, error));
    loop.entry_block = 1; assert(!verify(loop, error));
    CheckedFunctionTables entry_phi;
    entry_phi.descriptor.value_count = 1; entry_phi.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry_phi.blocks.push_back({0, 0, 1,
        {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction empty_phi{};
    empty_phi.opcode = VJ_CPP_OPCODE_PHI; empty_phi.result_type = VJ_CPP_SCALAR_INT;
    entry_phi.instructions.push_back(empty_phi);
    auto phi_view = entry_phi.view(); std::vector<ScalarType> types;
    assert(!admit_cfg_function(&phi_view, error, types));
    assert(error == "checked CFG entry block cannot contain phi instructions");

}

static void test_shared_program_body_admission() {
    using namespace vj::engine::cpp;
    std::string error;
    CheckedFunctionTables callee;
    callee.descriptor.value_count = 1;
    callee.descriptor.result_type = VJ_CPP_SCALAR_INT;
    callee.blocks.push_back({0, 0, 1,
        {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction constant{};
    constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT; constant.result_type = VJ_CPP_SCALAR_INT;
    constant.immediate = 42; callee.instructions.push_back(constant);
    auto callee_view = callee.view(); std::vector<ScalarType> types;
    auto target = admit_cfg_function(&callee_view, error, types);
    assert(target); target->value_types = types;
    CheckedFunctionTables caller;
    caller.descriptor.value_count = 2; caller.descriptor.result_type = VJ_CPP_SCALAR_INT;
    caller.blocks.push_back({0, 0, 2,
        {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction identity{};
    identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID; identity.result_type = VJ_CPP_SCALAR_FUNCTION;
    identity.target_function = 1; identity.immediate = 1;
    caller.instructions.push_back(identity);
    VjCppScalarCfgInstruction call{};
    call.opcode = VJ_CPP_OPCODE_CALL_DIRECT; call.result = 1;
    call.result_type = VJ_CPP_SCALAR_INT; call.target_function = 1;
    caller.instructions.push_back(call);
    auto caller_view = caller.view(); auto body = admit_cfg_function(&caller_view, error, types);
    assert(body); body->value_types = types;
    std::vector<Function> functions{*body, *target};
    const auto verifies = [&](size_t caller_index = 0) {
        return admit_cfg_program_body(functions[0], caller_index, functions.size(),
            [&](size_t index) -> const Function& { return functions[index]; },
            0, [](size_t) { return ScalarType::Int; }, error);
    };
    assert(verifies()); assert(!verifies(2));
    functions[0].blocks[0].instructions[1].target_function = 2;
    assert(!verifies());
    functions[0].blocks[0].instructions[1].target_function = 0;
    assert(!verifies());
    functions[0] = *body; functions[1].closure_code = true;
    assert(!verifies()); functions[1] = *target;
    functions[1].asynchronous = true; assert(!verifies()); functions[1] = *target;
    functions[0].blocks[0].instructions[1].call_arguments = {0}; assert(!verifies());
    // Global type checking uses only immutable declared scalar types.
    caller.descriptor.value_count = 1;
    caller.blocks[0].instruction_count = 1; caller.blocks[0].terminator.value = 0;
    caller.instructions.resize(1); caller.instructions[0] = {};
    caller.instructions[0].opcode = VJ_CPP_OPCODE_LOAD_GLOBAL;
    caller.instructions[0].result_type = VJ_CPP_SCALAR_INT;
    caller_view = caller.view(); body = admit_cfg_function(&caller_view, error, types, true);
    assert(body); body->value_types = types;
    const auto globals_verify = [&](size_t count, ScalarType type) {
        return admit_cfg_program_body(*body, 0, 1,
            [&](size_t) -> const Function& { return *body; },
            count, [&](size_t) { return type; }, error);
    };
    assert(globals_verify(1, ScalarType::Int));
    assert(!globals_verify(0, ScalarType::Int));
    assert(!globals_verify(1, ScalarType::Bool));
}

static void test_shared_cfg_admission() {
    using namespace vj::engine::cpp;
    CheckedFunctionTables tables;
    tables.descriptor.value_count = 1;
    tables.descriptor.entry_block = 0;
    tables.descriptor.result_type = VJ_CPP_SCALAR_INT;
    tables.blocks.push_back({0, 0, 1,
        {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction constant{};
    constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    constant.result_type = VJ_CPP_SCALAR_INT;
    constant.immediate = 42;
    tables.instructions.push_back(constant);
    std::string error;
    std::vector<ScalarType> types;
    auto view = tables.view();
    auto admitted = admit_cfg_function(&view, error, types);
    assert(admitted && types.size() == 1 && types[0] == ScalarType::Int);
    tables.instructions[0].immediate = 7;
    assert(admitted->blocks[0].instructions[0].immediate == 42);
    assert(!admit_cfg_function(nullptr, error, types));
    view = tables.view(); view.entry_block = 1;
    assert(!admit_cfg_function(&view, error, types));
    view = tables.view(); view.instruction_count = 0;
    assert(!admit_cfg_function(&view, error, types));
    tables.instructions[0].result_type = VJ_CPP_SCALAR_BOOL;
    view = tables.view(); assert(!admit_cfg_function(&view, error, types));
    tables.instructions[0].result_type = VJ_CPP_SCALAR_INT;
    tables.instructions[0].result = 1;
    view = tables.view(); assert(!admit_cfg_function(&view, error, types));
    tables.instructions[0].result = 0;
    tables.blocks[0].terminator.kind = VJ_CPP_TERMINATOR_BRANCH;
    tables.blocks[0].terminator.first_block = 1;
    view = tables.view(); assert(!admit_cfg_function(&view, error, types));
    tables.blocks[0].terminator.kind = VJ_CPP_TERMINATOR_RETURN;
    tables.instructions[0].reserved = 1;
    view = tables.view(); assert(!admit_cfg_function(&view, error, types));
    assert(!error.empty());

    // A call argument must be an admitted SSA definition.  A value id with a
    // matching storage type is still invalid when its producer is absent.
    CheckedFunctionTables invalid_call;
    invalid_call.descriptor.value_count = 1;
    invalid_call.descriptor.entry_block = 0;
    invalid_call.descriptor.result_type = VJ_CPP_SCALAR_INT;
    invalid_call.blocks.push_back({0, 0, 2,
        {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction call{};
    call.opcode = VJ_CPP_OPCODE_CALL_HOST;
    call.result = std::numeric_limits<std::uint32_t>::max();
    call.result_type = VJ_CPP_SCALAR_VOID;
    call.host_module_index = integer_runtime_module;
    call.host_function_ordinal = 1;
    call.call_argument_count = 1;
    invalid_call.call_arguments.push_back({1});
    VjCppScalarCfgInstruction produced{};
    produced.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    produced.result = 0;
    produced.result_type = VJ_CPP_SCALAR_INT;
    invalid_call.instructions.push_back(call);
    invalid_call.instructions.push_back(produced);
    view = invalid_call.view();
    assert(!admit_cfg_function(&view, error, types));
    assert(error.find("call argument 0 value 1 does not dominate its use") != std::string::npos);
}

static void test_checked_function_table_ownership() {
    using vj::engine::cpp::CheckedFunctionTables;
    CheckedFunctionTables original;
    original.descriptor.value_count = 1;
    original.descriptor.entry_block = 0;
    original.descriptor.result_type = VJ_CPP_SCALAR_INT;
    original.parameters.push_back({0, VJ_CPP_SCALAR_INT, 0});
    original.blocks.push_back({0, 0, 1,
        {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VjCppScalarCfgInstruction constant{};
    constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    constant.result_type = VJ_CPP_SCALAR_INT;
    constant.immediate = 42;
    original.instructions.push_back(constant);
    original.phi_inputs.push_back({0, 0});
    original.call_arguments.push_back({0});
    auto copied = original;
    original.instructions[0].immediate = 7;
    auto moved = std::move(copied);
    const auto view = moved.view();
    assert(view.parameters == moved.parameters.data());
    assert(view.blocks == moved.blocks.data());
    assert(view.instructions == moved.instructions.data());
    assert(view.phi_inputs == moved.phi_inputs.data());
    assert(view.call_arguments == moved.call_arguments.data());
    assert(view.parameter_count == 1 && view.block_count == 1);
    assert(view.instruction_count == 1 && view.phi_input_count == 1);
    assert(view.call_argument_count == 1 && view.value_count == 1);
    assert(view.instructions[0].immediate == 42);
    moved.instructions.push_back(constant);
    assert(moved.view().instruction_count == 2);
    assert(moved.view().instructions == moved.instructions.data());
    CheckedFunctionTables lazy;
    lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
    lazy.descriptor.result_type = VJ_CPP_SCALAR_INT;
    const auto lazy_view = lazy.view();
    assert(lazy_view.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY);
    assert(lazy_view.result_type == VJ_CPP_SCALAR_INT);
    assert(lazy_view.block_count == 0 && lazy_view.instruction_count == 0);
}

static std::size_t real_program_cfg_admissions = 0;
static std::size_t unresolved_source_values = 0;
static std::size_t unresolved_source_defined_values = 0;
static std::size_t unresolved_source_locals = 0;
static std::size_t unresolved_source_used_locals = 0;
// Opcode, scalar storage, host module and ordinal identify a producer class.
static std::map<std::tuple<unsigned, unsigned, uint32_t, uint32_t>, std::size_t>
    unresolved_source_producers;

// Reuse the complete source fixtures as independent admission inputs before
// heap/host binding. Parameterized unit entries are not runnable product entries.
static bool admit_test_program_cfg(const vj::engine::cpp::CheckedSourceProgram& program,
    std::string& error) {
    const auto& tables = program.owned_tables();
    if (!tables.functions_[tables.entry_].parameters.empty()) return true;
    auto admitted = vj::engine::cpp::admit_program_cfg(tables, error);
    if (!admitted) {
        std::fprintf(stderr, "complete source CFG admission failed: %s\n", error.c_str());
        return false;
    }
    assert(admitted->size() == tables.functions_.size());
    auto plan = vj::engine::cpp::CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
    assert(plan);
    auto transfers = vj::engine::cpp::admit_cfg_type_transfers(tables, *admitted, *plan, error);
    assert(transfers);
    for (std::size_t f = 0; f < admitted->size(); ++f) {
        const auto& function = (*admitted)[f];
        std::vector<bool> used_locals(function.local_count);
        for (const auto identity : transfers->values[f])
            if (!identity) ++unresolved_source_values;
        for (const auto& block : function.blocks) for (const auto& op : block.instructions) {
            using enum vj::engine::cpp::Opcode;
            if (op.opcode == LoadLocal || op.opcode == StoreLocal) used_locals[op.local_slot] = true;
            if (op.opcode == MakeClosure)
                for (const auto& capture : op.captures) used_locals[capture.source_local_slot] = true;
            if (op.result != UINT32_MAX && op.result_type != vj::engine::cpp::ScalarType::Void) {
                assert(op.result < transfers->values[f].size());
                if (transfers->values[f][op.result]) continue;
                ++unresolved_source_defined_values;
                const bool host = op.opcode == HostFunctionId || op.opcode == CallHost;
                ++unresolved_source_producers[{static_cast<unsigned>(op.opcode),
                    static_cast<unsigned>(op.result_type), host ? op.host_module_index : 0,
                    host ? op.host_function_ordinal : 0}];
            }
        }
        for (const auto& parameter : function.parameters) used_locals[parameter.local_slot] = true;
        for (const auto& capture : function.captures) used_locals[capture.local_slot] = true;
        for (uint32_t s = 0; s < function.local_count; ++s) if (!transfers->locals[f][s]) {
            ++unresolved_source_locals;
            if (used_locals[s]) ++unresolved_source_used_locals;
        }
    }
    for (const auto& function : tables.functions_) {
        assert(function.value_type_roots.size() == function.descriptor.value_count);
        assert(function.local_type_roots.size() == function.descriptor.local_count);
    }
    auto bytes = vj::engine::cpp::CheckedProgramTablesCodec::encode(tables, {}, error);
    if (!bytes) { std::fprintf(stderr, "complete program encoding failed: %s\n", error.c_str()); return false; }
    auto decoded = vj::engine::cpp::CheckedProgramTablesCodec::decode(*bytes, {}, error);
    if (!decoded) { std::fprintf(stderr, "complete program decoding failed: %s\n", error.c_str()); return false; }
    auto repeated = vj::engine::cpp::CheckedProgramTablesCodec::encode(*decoded, {}, error);
    assert(repeated == bytes);
    ++real_program_cfg_admissions;
    return true;
}

static std::optional<vj::engine::cpp::CheckedProgramInstance> lower_test_checked_graph(
    const SemanticAnalyzer& root, const Symbol& entry, std::string& error) {
    auto graph = vj::semantic::CheckedCompilationGraph::admit(root, error);
    auto program = graph ? vj::engine::cpp::CheckedSourceProgram::lower_admitted_graph(*graph, entry, error)
                         : std::nullopt;
    if (program && !admit_test_program_cfg(*program, error)) return std::nullopt;
    return program ? vj::engine::cpp::CheckedProgramInstance::instantiate(
        std::move(*program).publish(error), error)
                   : std::nullopt;
}

static std::optional<vj::engine::cpp::CheckedProgramInstance> lower_test_functions(
    std::span<const Symbol* const> functions, const Symbol& entry, std::string& error,
    std::span<const Symbol* const> globals = {}, std::span<const Symbol* const> aliases = {}) {
    auto program = vj::engine::cpp::CheckedSourceProgram::lower(functions, entry, error, globals, aliases);
    if (program && !admit_test_program_cfg(*program, error)) return std::nullopt;
    return program ? vj::engine::cpp::CheckedProgramInstance::instantiate(
        std::move(*program).publish(error), error)
                   : std::nullopt;
}

static std::optional<vj::engine::cpp::CheckedProgramInstance> lower_test_sessions(
    std::span<const SemanticAnalyzer* const> sessions, const Symbol& entry, std::string& error) {
    auto program = vj::engine::cpp::CheckedSourceProgram::lower_checked_sessions(sessions, entry, error);
    if (program && !admit_test_program_cfg(*program, error)) return std::nullopt;
    return program ? vj::engine::cpp::CheckedProgramInstance::instantiate(
        std::move(*program).publish(error), error)
                   : std::nullopt;
}

static void test_artifact_common_execution_owner() {
    using namespace vj::engine::cpp;
    struct Case { const char* source; uint32_t tag; uint64_t result; };
    const Case cases[]{
        {"import crypto from \"std.crypto\"; import strings from \"std.string\"; func main() -> int {"
         " let signing = crypto.loadSigningKey(\"9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60\", \"d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a\");"
         " let signature = crypto.signEd25519(signing, \"\");"
         " let verification = crypto.loadVerificationKey(\"d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a\"); let copied = verification;"
         " return crypto.verifyEd25519(copied, \"\", signature) && !crypto.verifyEd25519(copied, \"changed\", signature)"
         " && crypto.sha256Hex(\"abc\") == \"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\""
         " && (crypto.base64UrlDecode(crypto.base64UrlEncode(\"hello\")) ?? \"\") == \"hello\""
         " && strings.len(crypto.uuid()) == 36 && strings.len(crypto.ed25519KeypairHex()) == 193"
         " && strings.len(crypto.randomToken(16)) == 22 ? 42 : 0; }", VJ_VALUE_INT, 42},
        {"import markdown from \"std.markdown\"; func main() -> int { return markdown.renderHtml(\"# hello\") == \"<h1>hello</h1>\\n\" ? 42 : 0; }", VJ_VALUE_INT, 42},
        {"struct Box { items: [int]; } func main() -> int { mut box = Box { items: [1] }; box.items.append(2); return box.items.length; }", VJ_VALUE_INT, 2},
        {"func main() -> int { mut lists = [[1]]; lists[0].append(2); return lists[0].length; }", VJ_VALUE_INT, 2},
        {"enum Value { Empty, Integer(int), Children([Value]), Pair(bool,int,string) }"
         "func number(value: Value) -> int { match value { Value::Pair(flag,n,text) => { return n; } _ => { return 0; } } return 0; }"
         "func main() -> int { let recursive = Value::Children([Value::Integer(7)]); return number(Value::Pair(true,42,\"x\")); }", VJ_VALUE_INT, 42},
        {"func main() -> int { let seed = 40; let callback = (value: int) => seed + value; return callback(2); }", VJ_VALUE_INT, 42},
        {"func choose(value: [int]?) -> [int] { return value ?? [42]; } func main() -> int { return choose(null)[0]; }", VJ_VALUE_INT, 42},
        {"import { RateLimitDecision, rateLimitConsume } from \"std.http\"; func main() -> bool { let first = rateLimitConsume(\"run\", \"remote\", 60000, 1); let limiter = rateLimitConsume; let second = invoke(limiter, \"run\", \"remote\"); return first.allowed && !second.allowed; } func invoke(callback: func(string, string, int, int) -> RateLimitDecision, scope: string, remote: string) -> RateLimitDecision { return callback(scope, remote, 60000, 1); }", VJ_VALUE_BOOL, 1},
    };
    for (const auto& test : cases) {
        std::string error;
        const auto path = std::filesystem::absolute("tests/artifactGeneration.vj").string();
        auto source = vj::semantic::CheckedSourceOwner::check(test.source, path, error);
        if (!source) std::fprintf(stderr, "artifact source: %s\n", error.c_str());
        assert(source);
        const auto* entry = symbol_table_lookup(source->graph().nodes()[0].analyzer->symbol_table, "main");
        assert(entry);
        auto lowered = CheckedSourceProgram::lower_admitted_graph(source->graph(), *entry, error);
        if (!lowered) std::fprintf(stderr, "artifact lowering: %s\n", error.c_str());
        assert(lowered);
        auto program = std::move(*lowered).publish(error); assert(program);
        lowered.reset(); source.reset();
        CheckedProgramArtifact::Digest producer{}; producer[0] = 19;
        auto published_component = CheckedComponentProgram::freeze(program, 65536, error);
        assert(published_component);
        auto bytes = CheckedProgramArtifact::encode(*published_component, path, producer, {}, error); assert(bytes);
        published_component.reset();
        program.reset();
        auto decoded = CheckedProgramArtifact::decode(*bytes, producer, {}, error); assert(decoded);
        auto component = CheckedComponentProgram::freeze(decoded->program, 65536, error);
        if (!component) std::fprintf(stderr, "component admission: %s\n", error.c_str());
        assert(component);
        auto execution = ComponentProductSession::create(std::move(component), 65536,
            16 * 1024 * 1024, error);
        if (!execution) std::fprintf(stderr, "component session: %s\n", error.c_str());
        assert(execution);
        decoded.reset(); bytes.reset();
        auto result = execution->execute(error);
        if (!result) { std::fprintf(stderr, "component execution: %s\n", error.c_str()); assert(false); }
        auto scalar = result->scalar(error);
        assert(scalar);
        const auto expected_kind = test.tag == VJ_VALUE_BOOL
            ? ComponentProductResult::Scalar::Kind::Boolean
            : ComponentProductResult::Scalar::Kind::Integer;
        assert(scalar->kind == expected_kind && scalar->bits == test.result);
        assert(execution->close(error));
    }
}

static void test_independent_checked_program_instances() {
    using namespace vj::engine::cpp;
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* ast = test_parse_program_llstar(
        "func entry() -> string { return \"owned\"; }", arena, &parse_error);
    assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, ast));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "entry")};
    std::string error;
    auto lowered = CheckedSourceProgram::lower(functions, *functions[0], error);
    assert(lowered && error.empty());
    assert(!lowered->execution_admitted());
    auto unpublished = CheckedSourceProgram::lower(functions, *functions[0], error);
    assert(unpublished);
    assert(!CheckedProgramInstance::instantiate(
        std::make_shared<const CheckedSourceProgram>(std::move(*unpublished)), error));
    auto compilation = std::move(*lowered).publish(error);
    assert(compilation && compilation->execution_admitted() &&
        compilation->product_entry_admitted() && error.empty());
    lowered.reset();
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    // Decode and publish after every frontend allocation has been retired.
    // Publication reconstructs layouts; the transport has no execution views.
    auto bytes = CheckedProgramTablesCodec::encode(compilation->owned_tables(), {}, error);
    assert(bytes);
    auto tables = CheckedProgramTablesCodec::decode(*bytes, {}, error);
    assert(tables);
    auto decoded = CheckedSourceProgram::publish_tables(std::move(*tables), error);
    assert(decoded && decoded->execution_admitted() && error.empty());
    assert(CheckedProgramTablesCodec::encode(decoded->owned_tables(), {}, error) == bytes);
    auto invalid = CheckedProgramTablesCodec::decode(*bytes, {}, error);
    assert(invalid);
    invalid->functions_[0].instructions[0].immediate = INT64_MAX;
    assert(!CheckedSourceProgram::publish_tables(std::move(*invalid), error));
    assert(!error.empty());
    assert(!CheckedSourceProgram::publish_tables({}, error));
    CheckedProgramArtifact::Digest producer{}; producer[0] = 7;
    auto published_component = CheckedComponentProgram::freeze(compilation, 65536, error);
    assert(published_component);
    auto artifact = CheckedProgramArtifact::encode(*published_component, "/fixtures/entry.vj", producer, {}, error);
    assert(artifact);
    auto restored = CheckedProgramArtifact::decode(*artifact, producer, {}, error);
    assert(restored && restored->entry_source_path == "/fixtures/entry.vj");
    assert(CheckedProgramArtifact::encode(*restored->component, restored->entry_source_path, producer, {}, error) == artifact);
    for (std::size_t end = 0; end < artifact->size(); ++end)
        assert(!CheckedProgramArtifact::decode(std::span(*artifact).first(end), producer, {}, error));
    for (std::size_t index = 0; index < artifact->size(); ++index) {
        auto corrupt = *artifact; corrupt[index] ^= 1;
        assert(!CheckedProgramArtifact::decode(corrupt, producer, {}, error));
    }
    auto wrong_producer = producer; wrong_producer[1] = 1;
    assert(!CheckedProgramArtifact::decode(*artifact, wrong_producer, {}, error));
    auto trailing = *artifact; trailing.push_back(0);
    assert(!CheckedProgramArtifact::decode(trailing, producer, {}, error));
    auto old_payload = *artifact;
    old_payload[88 + restored->entry_source_path.size() + 4] = 2;
    VjSHA256Context context{}; CheckedProgramArtifact::Digest digest{};
    vj_sha256_init(&context);
    vj_sha256_update(&context, old_payload.data(), 56);
    vj_sha256_update(&context, old_payload.data() + 88, old_payload.size() - 88);
    vj_sha256_final(&context, digest.data());
    std::copy(digest.begin(), digest.end(), old_payload.begin() + 56);
    assert(!CheckedProgramArtifact::decode(old_payload, producer, {}, error));
    assert(!CheckedProgramArtifact::encode(*published_component, std::string_view("bad\0path", 8), producer, {}, error));
    auto small = CheckedProgramArtifact::Limits{}; small.source_path_bytes = 0;
    assert(!CheckedProgramArtifact::decode(*artifact, producer, small, error));
#ifndef _WIN32
    std::string directory = (std::filesystem::temp_directory_path() / "vjCheckedArtifactXXXXXX").string();
    assert(::mkdtemp(directory.data()));
    const auto filename = directory + "/entry.vjp";
    assert(write_checked_artifact_file(filename.c_str(), *artifact, error));
    auto file = read_checked_artifact_file(filename.c_str(), producer, {}, error);
    assert(file && file->entry_source_path == restored->entry_source_path);
    assert(write_checked_artifact_file(filename.c_str(), *artifact, error));
    assert(!write_checked_artifact_file((directory + "/missing/entry.vjp").c_str(), *artifact, error));
    assert(std::distance(std::filesystem::directory_iterator(directory),
        std::filesystem::directory_iterator{}) == 1);
    assert(std::filesystem::remove(filename));
    assert(std::filesystem::remove(directory));
#endif
    const auto original_instructions = compilation->functions()[0].instructions;
    assert(compilation->literals().strings().size() == 1);
    auto first = CheckedProgramInstance::instantiate(compilation, error);
    auto second = CheckedProgramInstance::instantiate(decoded, error);
    assert(first && second && first->values().arena_id() != second->values().arena_id());
    const auto first_literal = first->constant_roots()[0];
    const auto second_literal = second->constant_roots()[0];
    assert(first->values().string_view(first_literal, error) == "owned");
    assert(second->values().string_view(second_literal, error) == "owned");
    assert(!second->values().string_view(first_literal, error));
    assert(!first->values().string_view(second_literal, error));
    const auto borrowed = first->view();
    compilation.reset();
    decoded.reset();
    auto moved = std::move(*first);
    first.reset();
    assert(moved.view().functions == borrowed.functions);
    assert(moved.view().functions[0].instructions == borrowed.functions[0].instructions);
    assert(moved.values().collect(moved.constant_roots(), error));
    second = std::move(moved);
    assert(second->values().string_view(first_literal, error) == "owned");
    assert(second->view().functions == borrowed.functions);
    const auto retained = second->program().functions()[0].instructions;
    assert(retained.size() == original_instructions.size());
    for (size_t index = 0; index < retained.size(); ++index)
        assert(retained[index].immediate == original_instructions[index].immediate);
    assert(!CheckedProgramInstance::instantiate(nullptr, error));
    assert(!CheckedProgramInstance::instantiate(std::make_shared<const CheckedSourceProgram>(), error));
}

static void test_direct_checked_function_locals() {
    const char* source = "func update(flag: bool, value: int) -> int { "
        "mut total = value + 1; { let value = 3; total = total + value; } "
        "total = flag ? total * 2 : total - 2; return total; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto& function = program->declarations[0]->as.func;
    const auto* symbol = symbol_table_lookup(analyzer->symbol_table, "update");
    assert(symbol && symbol->type);
    std::string error;
    auto tables = vj::engine::cpp::CheckedExpressionCfg::lower_function(function, *symbol->type, error);
    if (!tables) std::fprintf(stderr, "direct function failed: %s\n", error.c_str());
    assert(tables && tables->descriptor.local_count == 4);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto view = tables->view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_interpreter_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct function CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (const bool flag : {false, true}) {
        for (const int64_t value : {-8, 0, 5}) {
            const VjValue arguments[]{ {VJ_VALUE_BOOL, 0, static_cast<uint64_t>(flag)},
                {VJ_VALUE_INT, 0, static_cast<uint64_t>(value)} };
            VjValue result{};
            assert(vj_cpp_typed_slot_interpreter_execute(compiled, arguments, 2,
                &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            const auto expected = flag ? (value + 4) * 2 : value + 2;
            assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == expected);
        }
    }
    vj_cpp_typed_slot_interpreter_destroy(compiled);
}

static void test_direct_checked_function_control_flow() {
    const char* source = "func accumulate(limit: int) -> int { "
        "if limit < 0 { return -1; } mut index = 0; mut total = 0; "
        "while (index < limit ? true : false) { index = index + 1; "
        "if index == 2 { continue; } if index == 6 { break; } "
        "mut inner = 0; while inner < 4 { inner = inner + 1; "
        "if inner == 1 { continue; } if inner == 3 { break; } total = total + index; } } "
        "if total < 3 { return total; } else { return total + 10; } }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto& function = program->declarations[0]->as.func;
    const auto* symbol = symbol_table_lookup(analyzer->symbol_table, "accumulate");
    assert(symbol && symbol->type);
    std::string error;
    auto tables = vj::engine::cpp::CheckedExpressionCfg::lower_function(function, *symbol->type, error);
    if (!tables) std::fprintf(stderr, "direct control flow failed: %s\n", error.c_str());
    assert(tables);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto view = tables->view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_interpreter_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct control CFG rejected: %s\n", diagnostics);
    assert(compiled);
    const int64_t inputs[]{-1, 0, 1, 2, 3, 5, 10};
    const int64_t expected[]{-1, 0, 1, 1, 14, 23, 23};
    for (size_t index = 0; index < 7; ++index) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(inputs[index])};
        VjValue result{};
        assert(vj_cpp_typed_slot_interpreter_execute(compiled, &argument, 1,
            &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == expected[index]);
    }
    vj_cpp_typed_slot_interpreter_destroy(compiled);
}

static void test_direct_checked_short_circuit_effects() {
    const char* source = "func gate(flag: bool) -> int { mut value = 0; "
        "let first = flag && ((value = 5) == 5); "
        "let second = flag || ((value = value + 2) == 3); "
        "return value + (first ? 10 : 0) + (second ? 100 : 0); }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto* symbol = symbol_table_lookup(analyzer->symbol_table, "gate");
    assert(symbol && symbol->type);
    std::string error;
    auto tables = vj::engine::cpp::CheckedExpressionCfg::lower_function(
        program->declarations[0]->as.func, *symbol->type, error);
    if (!tables) std::fprintf(stderr, "direct short circuit failed: %s\n", error.c_str());
    assert(tables);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto view = tables->view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_interpreter_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct short circuit CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (const bool flag : {false, true}) {
        const VjValue argument{VJ_VALUE_BOOL, 0, static_cast<uint64_t>(flag)};
        VjValue result{};
        assert(vj_cpp_typed_slot_interpreter_execute(compiled, &argument, 1,
            &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == (flag ? 115u : 2u));
    }
    vj_cpp_typed_slot_interpreter_destroy(compiled);
}

static void test_direct_checked_program_calls() {
    const char* source = "func entry(value: int) -> int { mut counter = value; "
        "return combine(factorial(value), factorial(3)) + "
        "combine((counter = counter + 1), (counter = counter * 2)); } "
        "func combine(first: int, second: int) -> int { return first + second; } "
        "func factorial(value: int) -> int { if value < 2 { return 1; } "
        "return value * factorial(value - 1); }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "entry"),
        symbol_table_lookup(analyzer->symbol_table, "combine"),
        symbol_table_lookup(analyzer->symbol_table, "factorial")};
    assert(functions[0] && functions[1] && functions[2]);
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct source program failed: %s\n", error.c_str());
    assert(owner);
    assert(owner->program().execution_admitted());
    assert(!owner->program().product_entry_admitted());
    // Embedding can invoke this checked root with arguments; an ordinary
    // product artifact must reject it through its zero-argument entry contract.
    assert(!vj::engine::cpp::admit_program_cfg(owner->program().owned_tables(), error));
    assert(error == "program entry requires closure state or parameters");
    assert(!vj::engine::cpp::CheckedProgramTablesCodec::encode(owner->program().owned_tables(), {}, error));
    const Symbol* incomplete[]{functions[0], functions[1]};
    assert(!lower_test_functions(incomplete, *functions[0], error));
    const Symbol* duplicate[]{functions[0], functions[0]};
    assert(!lower_test_functions(duplicate, *functions[0], error));
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct source program CFG rejected: %s\n", diagnostics);
    assert(compiled);
    const int64_t inputs[]{0, 1, 4, 6};
    const int64_t expected[]{10, 13, 45, 747};
    for (size_t index = 0; index < 4; ++index) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(inputs[index])};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == expected[index]);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

struct DirectHostProbe { std::vector<uint32_t> calls; };
static VjStatus direct_clock_probe(void* context, uint32_t module, uint32_t ordinal,
    uint32_t result_type, uint32_t source_module, uint32_t start, uint32_t end,
    uint32_t, uint32_t, const VjValue*, uint64_t, const VjValue*, uint64_t count, VjValue* result) {
    auto& probe = *static_cast<DirectHostProbe*>(context);
    assert(module == vj_clock_host_module && result_type == static_cast<uint32_t>(VJCompilerHostType::Int));
    assert(source_module == 0 && start > 0 && end == start && count == 0);
    assert(ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixSeconds) ||
        ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixMilliseconds));
    probe.calls.push_back(ordinal);
    *result = {VJ_VALUE_INT, 0, ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixSeconds) ? 11u : 22u};
    return VJ_STATUS_OK;
}
static void test_direct_checked_host_calls() {
    const char* source = "func sample(enabled: bool) -> int { return enabled ? "
        "(_vjClockUnixSeconds() + _vjClockUnixMilliseconds()) : 0; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto source_path = std::filesystem::absolute("engine/vj/rust/std/clock.vj").string();
    analyzer->source_path = source_path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "sample")};
    assert(functions[0]);
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct host failed: %s\n", error.c_str());
    assert(owner);
    auto* host_symbol = symbol_table_lookup(analyzer->symbol_table, "_vjClockUnixSeconds");
    assert(host_symbol);
    const auto identity = host_symbol->compiler_host_identity;
    host_symbol->compiler_host_identity = UINT32_MAX;
    assert(!lower_test_functions(functions, *functions[0], error));
    host_symbol->compiler_host_identity = identity;
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    const auto view = owner->view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct host CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (const bool enabled : {false, true}) {
        DirectHostProbe probe;
        const VjValue argument{VJ_VALUE_BOOL, 0, static_cast<uint64_t>(enabled)};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, &probe, direct_clock_probe, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == (enabled ? 33u : 0u));
        const std::vector<uint32_t> expected = enabled ? std::vector<uint32_t>{
            static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixSeconds),
            static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixMilliseconds)} : std::vector<uint32_t>{};
        assert(probe.calls == expected);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_indirect_host_calls() {
    const char* source = "func invoke(reader: func() -> int) -> int { return reader(); } "
        "func sample(enabled: bool) -> int { let callback = () => invoke(_vjClockUnixSeconds); "
        "return enabled ? (callback() + invoke(_vjClockUnixMilliseconds)) : 0; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto source_path = std::filesystem::absolute("engine/vj/rust/std/clock.vj").string();
    analyzer->source_path = source_path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "sample"),
        symbol_table_lookup(analyzer->symbol_table, "invoke")};
    assert(functions[0]);
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct host failed: %s\n", error.c_str());
    assert(owner);
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [](ASTExpr* expression, void*) {
        if (expression->type == EXPR_LAMBDA) {
            const auto& lambda = expression->as.lambda;
            assert(type_function_return(lambda.inferred_type)->kind == TYPE_INT);
            assert(lambda.body_expr && lambda.body_expr->inferred_type->kind == TYPE_INT);
            assert(!lambda.body_expr->checked_conversion ||
                !type_is_unknown(lambda.body_expr->checked_conversion->target_type));
        }
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    ast_visitor_visit_program(&visitor, program, nullptr);
    auto* host_symbol = symbol_table_lookup(analyzer->symbol_table, "_vjClockUnixSeconds");
    assert(host_symbol);
    const auto identity = host_symbol->compiler_host_identity;
    host_symbol->compiler_host_identity = UINT32_MAX;
    assert(!lower_test_functions(functions, *functions[0], error));
    host_symbol->compiler_host_identity = identity;
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    const auto view = owner->closure_view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct host CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (const bool enabled : {false, true}) {
        DirectHostProbe probe;
        const VjValue argument{VJ_VALUE_BOOL, 0, static_cast<uint64_t>(enabled)};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, &probe, direct_clock_probe, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == (enabled ? 33u : 0u));
        const std::vector<uint32_t> expected = enabled ? std::vector<uint32_t>{
            static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixSeconds),
            static_cast<uint32_t>(VJCompilerHostIdentity::ClockUnixMilliseconds)} : std::vector<uint32_t>{};
        assert(probe.calls == expected);
    }
    const VjValue enabled{VJ_VALUE_BOOL, 0, 1};
    VjValue rejected{};
    assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
        &enabled, 1, &rejected, diagnostics, sizeof(diagnostics)) == VJ_STATUS_FAILED);
    assert(std::string_view(diagnostics).find("host callback is missing") != std::string_view::npos);
    vj_cpp_typed_slot_program_destroy(compiled);
}

struct DirectStringProbe { vj::engine::cpp::CheckedProgramInstance& owner; size_t collections = 0; std::string error; };
static VjStatus direct_string_host(void* context, uint32_t module, uint32_t ordinal,
    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t arena, uint32_t,
    const VjValue* roots, uint64_t root_count, const VjValue* arguments, uint64_t count, VjValue* result) {
    auto& probe = *static_cast<DirectStringProbe*>(context);
    assert(arena == probe.owner.values().arena_id());
    std::vector<VjValue> live(probe.owner.constant_roots().begin(), probe.owner.constant_roots().end());
    if (root_count) live.insert(live.end(), roots, roots + root_count);
    assert(probe.owner.values().collect(live, probe.error));
    ++probe.collections;
    if (ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::StringCompare)) {
        const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringCompare);
        assert(contract && module == contract->module && count == 2);
        const auto left = probe.owner.values().string_view(arguments[0], probe.error); assert(left);
        const auto right = probe.owner.values().string_view(arguments[1], probe.error); assert(right);
        const int order = left->compare(*right);
        *result = {VJ_VALUE_INT, 0, std::bit_cast<uint64_t>(int64_t(order < 0 ? -1 : order > 0 ? 1 : 0))};
        return VJ_STATUS_OK;
    }
    if (ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::StringEqual) ||
        ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::StringNotEqual)) {
        const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(ordinal));
        assert(contract && module == contract->module && count == 2);
        const auto equal = probe.owner.values().strings_equal(arguments[0], arguments[1], probe.error);
        assert(equal);
        const bool compared = ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::StringEqual) ? *equal : !*equal;
        *result = {VJ_VALUE_BOOL, 0, static_cast<uint64_t>(compared)};
        return VJ_STATUS_OK;
    }
    const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(ordinal));
    assert(contract && module == contract->module);
    using vj::engine::cpp::StringOperation;
    StringOperation operation;
    switch (static_cast<VJCompilerHostIdentity>(ordinal)) {
        case VJCompilerHostIdentity::StringConcat:
        case VJCompilerHostIdentity::StringHostConcat: operation = StringOperation::Concat; break;
        case VJCompilerHostIdentity::StringHostContains: operation = StringOperation::Contains; break;
        case VJCompilerHostIdentity::StringHostByteLength: operation = StringOperation::ByteLength; break;
        default: assert(false); return VJ_STATUS_FAILED;
    }
    return vj::engine::cpp::call_string_runtime(probe.owner.values(), operation, 0,
        std::span(arguments, static_cast<size_t>(count)), *result, probe.error);
}
static void test_direct_checked_string_ownership() {
    const char* source = "func measure(input: string) -> int { let joined = decorate(input); "
        "let matched = _vjStringContains(joined, \"!\") && (input == \"\" ? joined == \"!\" : joined != input) && !(input != input) && joined > input && input < joined && input <= input && joined >= joined && !(joined < input); "
        "return matched ? _vjStringByteLength(joined) : 0; } "
        "func decorate(input: string) -> string { return input + \"!\"; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto source_path = std::filesystem::absolute("engine/vj/rust/std/string.vj").string();
    analyzer->source_path = source_path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "measure"),
        symbol_table_lookup(analyzer->symbol_table, "decorate")};
    assert(functions[0] && functions[1]);
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct string failed: %s\n", error.c_str());
    assert(owner && owner->constant_roots().size() == 4);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto moved = std::move(*owner);
    assert(moved.values().collect(moved.constant_roots(), error));
    const auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct string CFG rejected: %s\n", diagnostics);
    assert(compiled);
    // Includes a three-byte UTF-8 scalar; byte length differs from scalar length.
    for (const std::string_view input : {std::string_view(""), std::string_view("alpha"), std::string_view("\xE9\x9B\xAA")}) {
        auto argument = moved.values().make_string(input, error);
        assert(argument);
        DirectStringProbe probe{moved, 0, {}};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, &probe, direct_string_host,
            moved.values().arena_id(), 0, &*argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == input.size() + 1);
        assert(probe.collections == 11);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_indirect_string_ownership() {
    const char* source = "func measure(input: string) -> int { let joined = decorate(input, _vjStringConcat); "
        "let contains = _vjStringContains; let length = _vjStringByteLength; "
        "let reader = () => length(joined); let matched = contains(joined, \"!\"); "
        "return matched ? reader() : 0; } "
        "func decorate(input: string, concat: func(string, string) -> string) -> string { return concat(input, \"!\"); }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto source_path = std::filesystem::absolute("engine/vj/rust/std/string.vj").string();
    analyzer->source_path = source_path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "measure"),
        symbol_table_lookup(analyzer->symbol_table, "decorate")};
    assert(functions[0] && functions[1]);
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct string failed: %s\n", error.c_str());
    assert(owner && owner->constant_roots().size() == 2);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    auto moved = std::move(*owner);
    assert(moved.values().collect(moved.constant_roots(), error));
    const auto view = moved.closure_view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct string CFG rejected: %s\n", diagnostics);
    assert(compiled);
    auto invalid_view = view;
    std::vector<VjCppScalarCfgFunctionView> invalid_functions(view.base.functions,
        view.base.functions + view.base.function_count);
    const auto& decorate = invalid_functions[1];
    std::vector<VjCppScalarCfgInstruction> invalid_instructions(decorate.instructions,
        decorate.instructions + decorate.instruction_count);
    bool removed_contract = false;
    for (auto& instruction : invalid_instructions) {
        if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
            instruction.host_result_type_index = 0;
            removed_contract = true;
        }
    }
    assert(removed_contract);
    invalid_functions[1].instructions = invalid_instructions.data();
    invalid_view.base.functions = invalid_functions.data();
    // Structural admission does not infer callable targets by scanning all bodies.
    // The raw ABI must reject missing native completion identity before host effects.
    auto* missing_contract = vj_cpp_typed_slot_program_compile_v2(&invalid_view, diagnostics, sizeof(diagnostics));
    assert(missing_contract);
    auto invalid_argument = moved.values().make_string("contract", error);assert(invalid_argument);
    DirectStringProbe invalid_probe{moved,0,{}};VjValue invalid_result{};
    assert(vj_cpp_typed_slot_program_execute(missing_contract,&invalid_probe,direct_string_host,
        moved.values().arena_id(),0,&*invalid_argument,1,&invalid_result,diagnostics,sizeof(diagnostics))==VJ_STATUS_FAILED);
    assert(std::string_view(diagnostics).find("lacks a checked result identity")!=std::string_view::npos);
    assert(invalid_probe.collections==0);
    vj_cpp_typed_slot_program_destroy(missing_contract);
    // Includes a three-byte UTF-8 scalar; byte length differs from scalar length.
    for (const std::string_view input : {std::string_view(""), std::string_view("alpha"), std::string_view("\xE9\x9B\xAA")}) {
        auto argument = moved.values().make_string(input, error);
        assert(argument);
        DirectStringProbe probe{moved, 0, {}};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, &probe, direct_string_host,
            moved.values().arena_id(), 0, &*argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == input.size() + 1);
        assert(probe.collections == 3);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

// Direct synchronous tests use the same instance-owned heap as product execution.
static VjStatus execute_attached_program(vj::engine::cpp::ValueStore& values,
    void* program, void* context, VjCppHostCallFn callback, uint32_t value_arena,
    uint32_t task_arena, const VjValue* arguments, uint64_t count,
    VjValue* result, char* diagnostics, uint64_t diagnostic_size) {
    auto* execution = vj_cpp_typed_slot_program_execution_create(program,
        value_arena, task_arena, arguments, count, diagnostics, diagnostic_size);
    if (!execution) return VJ_STATUS_FAILED;
    std::string error;
    if (!vj::engine::cpp::attach_execution_values(execution, values, error)) {
        std::snprintf(diagnostics, diagnostic_size, "%s", error.c_str());
        vj_cpp_typed_slot_program_execution_destroy(execution);
        return VJ_STATUS_FAILED;
    }
    VjValue awaited{};
    uint32_t awaited_type = 0;
    const auto status = vj_cpp_typed_slot_program_execution_step(execution,
        context, callback, result, &awaited, &awaited_type, diagnostics, diagnostic_size);
    vj_cpp_typed_slot_program_execution_destroy(execution);
    return status;
}

static VjStatus direct_record_host(void* context, uint32_t module, uint32_t ordinal,
    uint32_t layout, uint32_t, uint32_t, uint32_t, uint32_t arena, uint32_t,
    const VjValue* roots, uint64_t root_count, const VjValue* arguments, uint64_t count, VjValue* result) {
    auto& owner = *static_cast<vj::engine::cpp::CheckedProgramInstance*>(context);
    assert(module == vj::engine::cpp::record_runtime_module || module == vj::engine::cpp::array_runtime_module ||
        module == vj::engine::cpp::optional_runtime_module || module == vj::engine::cpp::variant_runtime_module);
    std::string error;
    assert(arena == owner.values().arena_id());
    std::vector<VjValue> live(owner.constant_roots().begin(), owner.constant_roots().end());
    if (root_count) live.insert(live.end(), roots, roots + root_count);
    assert(owner.values().collect(live, error));
    if (module == vj::engine::cpp::variant_runtime_module)
        return vj::engine::cpp::call_variant_runtime(owner.values(),
            static_cast<vj::engine::cpp::VariantOperation>(ordinal), layout,
            std::span(arguments, count), *result, error);
    if (module == vj::engine::cpp::optional_runtime_module)
        return vj::engine::cpp::call_optional_runtime(owner.values(),
            static_cast<vj::engine::cpp::OptionalOperation>(ordinal), layout,
            std::span(arguments, count), *result, error);
    if (module == vj::engine::cpp::array_runtime_module)
        return vj::engine::cpp::call_array_runtime(owner.values(),
            static_cast<vj::engine::cpp::ArrayOperation>(ordinal), layout,
            std::span(arguments, count), *result, error);
    return vj::engine::cpp::call_record_runtime(owner.values(),
        static_cast<vj::engine::cpp::RecordOperation>(ordinal), layout,
        std::span(arguments, count), *result, error);
}
static void test_direct_record_execution() {
    const char* source = "struct Pair { first: int; second: int; } "
        "func main(value: int) -> int { return Pair { second: value + 2, first: value }.second; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    ASTExpr* record_expression = nullptr;
    ASTExpr* member_expression = nullptr;
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [&](ASTExpr* expression, void*) {
        if (expression->type == ASTExprType::EXPR_STRUCT) record_expression = expression;
        if (expression->type == ASTExprType::EXPR_MEMBER) member_expression = expression;
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    assert(ast_visitor_visit_stmt(&visitor, functions[0]->declaration->as.func.body, nullptr) ==
        ASTVisitorResult::AST_VISIT_CONTINUE);
    assert(record_expression && member_expression);
    auto* field_value = record_expression->as.struct_lit.fields[0].value;
    auto* original_type = field_value->inferred_type;
    field_value->inferred_type = type_bool(&types);
    assert(!lower_test_functions(functions, *functions[0], error));
    field_value->inferred_type = original_type;
    auto* original_member_type = member_expression->inferred_type;
    member_expression->inferred_type = type_bool(&types);
    assert(!lower_test_functions(functions, *functions[0], error));
    member_expression->inferred_type = original_member_type;
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    uint32_t pair_node = UINT32_MAX;
    for (uint32_t index = 0; index < moved.checked_types().nodes().size(); ++index)
        if (moved.checked_types().nodes()[index].name == "Pair") pair_node = index;
    assert(pair_node != UINT32_MAX);
    using RecordBinding = vj::engine::cpp::CheckedHostRecordBinding<2>;
    const auto binding = RecordBinding::bind_node(pair_node, moved.checked_types(),
        moved.aggregate_layouts(), moved.values(), {"second", "first"}, {IR_TYPE_I64, IR_TYPE_I64}, error);
    if (!binding) fprintf(stderr, "Direct checked record binding: %s\n", error.c_str());
    assert(binding && binding->fields[0] == 1 && binding->fields[1] == 0);
    assert(!RecordBinding::bind_node(UINT32_MAX, moved.checked_types(), moved.aggregate_layouts(),
        moved.values(), {"second", "first"}, {IR_TYPE_I64, IR_TYPE_I64}, error));
    assert(!RecordBinding::bind_node(pair_node, moved.checked_types(), moved.aggregate_layouts(),
        moved.values(), {"second", "first"}, {IR_TYPE_I1, IR_TYPE_I64}, error));
    assert(!RecordBinding::bind_node(pair_node, moved.checked_types(), moved.aggregate_layouts(),
        moved.values(), {"missing", "first"}, {IR_TYPE_I64, IR_TYPE_I64}, error));
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 2);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_array_execution() {
    const char* source = "func main(value: int) -> int { return [value, value + 2][1]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 2);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_void_function_execution() {
    const char* source = "struct Pair { first: int; second: int; } "
        "func touch(input: Pair, early: bool) -> void { if early { return; } "
        "mut item = input; item.second = item.second + 2; } "
        "func main(value: int) -> int { let item = Pair { first: value, second: value + 2 }; "
        "touch(item, value < 0); return item.second; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main"),
        symbol_table_lookup(analyzer->symbol_table, "touch")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 2);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_aggregate_conditional_execution() {
    const char* source = "func choose(flag: bool, left: [int], right: [int]) -> [int] { return flag ? left : right; } "
        "func main(value: int) -> int { let selected = choose(value < 0, [value], [value + 2]); return selected[0]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main"),
        symbol_table_lookup(analyzer->symbol_table, "choose")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    ASTExpr* conditional = nullptr;
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [&](ASTExpr* expression, void*) {
        if (expression->type == ASTExprType::EXPR_TERNARY) conditional = expression;
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    assert(ast_visitor_visit_stmt(&visitor, functions[1]->declaration->as.func.body, nullptr) ==
        ASTVisitorResult::AST_VISIT_CONTINUE);
    assert(conditional);
    auto* original = conditional->as.ternary.then_expr->inferred_type;
    conditional->as.ternary.then_expr->inferred_type = type_bool(&types);
    assert(!lower_test_functions(functions, *functions[0], error));
    conditional->as.ternary.then_expr->inferred_type = original;
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == (input < 0 ? input : input + 2));
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_aggregate_function_execution() {
    const char* source = "struct Pair { first: int; second: int; } "
        "func change(input: Pair, source: [int]) -> Pair { mut item = input; mut items = source; "
        "item.second = item.second + 2; items[0] = 99; return item; } "
        "func main(value: int) -> int { let item = Pair { first: value, second: value }; "
        "let items = [value]; let changed = change(item, items); "
        "return changed.second + item.second + items[0]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main"),
        symbol_table_lookup(analyzer->symbol_table, "change")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    const auto& callee = view.functions[1];
    // Immutable aggregate parameter values need no collecting host copy.
    for (uint32_t index = 0; index < callee.instruction_count; ++index)
        assert(callee.instructions[index].opcode != VJ_CPP_OPCODE_CALL_HOST);
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input * 3 + 2);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_aggregate_local_execution() {
    const char* source = "struct Pair { first: int; second: int; } "
        "func main(value: int) -> int { mut item = Pair { first: value, second: value }; "
        "let saved = item; item = Pair { first: value, second: value + 2 }; "
        "mut items = [value]; let original = items; items = [value + 2]; "
        "item = saved; items = original; item.second = value + 5; items[0] = value + 7; "
        "return saved.first + item.second + original[0] + items[0]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    size_t copies = 0;
    for (uint32_t index = 0; index < view.functions[0].instruction_count; ++index) {
        const auto& instruction = view.functions[0].instructions[index];
        if (instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            instruction.host_function_ordinal == static_cast<uint32_t>(vj::engine::cpp::RecordOperation::Copy))
            ++copies;
    }
    assert(copies == 0);
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input * 4 + 12);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_direct_nested_aggregate_execution() {
    const char* source = "struct Pair { first: int; second: int; } "
        "func main(value: int) -> int { return [Pair { first: value, second: value + 2 }][0].second; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/directRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const Symbol* functions[]{symbol_table_lookup(analyzer->symbol_table, "main")};
    std::string error;
    auto owner = lower_test_functions(functions, *functions[0], error);
    if (!owner) std::fprintf(stderr, "direct record failed: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
    if (!compiled) std::fprintf(stderr, "direct record CFG rejected: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {0, 7, -9}) {
        VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}, result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
            moved.values().arena_id(), 0, &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 2);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}
static void test_checked_capture_identity() {
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(
        "func main(value: int) -> int { let callback = () => value; let shadow = () => { let value = 3; return value; }; return value; }",
        arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer); semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    ASTExpr* lambda = nullptr;
    ASTExpr* shadow = nullptr;
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [&](ASTExpr* expression, void*) {
        if (expression->type == ASTExprType::EXPR_LAMBDA) {
            if (expression->as.lambda.is_expression) lambda = expression;
            else shadow = expression;
        }
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    auto* function = symbol_table_lookup(analyzer->symbol_table, "main");
    assert(function);
    ast_visitor_visit_stmt(&visitor, function->declaration->as.func.body, nullptr);
    assert(lambda && lambda->as.lambda.capture_count == 1);
    assert(shadow && shadow->as.lambda.capture_count == 0);
    const auto* binding = lambda->as.lambda.captures[0].checked_binding;
    assert(binding && binding == function->declaration->as.func.params[0].checked_binding);
    assert(binding == lambda->as.lambda.body_expr->as.identifier.checked_binding);
    std::string direct_error;
    auto direct_lambda = vj::engine::cpp::CheckedExpressionCfg::lower_lambda(lambda->as.lambda, direct_error);
    assert(direct_lambda && direct_error.empty());
    const auto direct_view = direct_lambda->view();
    assert(direct_view.parameter_count == 0 && direct_view.local_count == 1);
    assert(direct_view.instructions[0].opcode == VJ_CPP_OPCODE_LOAD_LOCAL &&
           direct_view.instructions[0].local_slot == 0);
    auto direct_shadow = vj::engine::cpp::CheckedExpressionCfg::lower_lambda(shadow->as.lambda, direct_error);
    assert(direct_shadow && direct_shadow->view().parameter_count == 0);
    auto* clone = ast_clone_expr(arena, lambda, ASTCloneFlags::AST_CLONE_DEFAULT);
    assert(clone && clone->as.lambda.capture_count == 1);
    assert(!clone->as.lambda.captures[0].checked_binding && !clone->as.lambda.checked_scope);
    auto* builder = ir_builder_create("checked-capture");
    assert(builder && ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    ir_builder_destroy(builder);
    lambda->as.lambda.captures[0].checked_binding = nullptr;
    assert(!vj::engine::cpp::CheckedExpressionCfg::lower_lambda(lambda->as.lambda, direct_error));
    auto* missing = ir_builder_create("missing-capture-identity");
    assert(missing && !ir_builder_build_program(missing, program, analyzer->symbol_table, analyzer->module_loader));
    ir_builder_destroy(missing);
    lambda->as.lambda.captures[0].checked_binding = binding;
    auto* signature = lambda->as.lambda.inferred_type;
    lambda->as.lambda.inferred_type = nullptr;
    auto* missing_signature = ir_builder_create("missing-lambda-signature");
    assert(missing_signature && !ir_builder_build_program(missing_signature, program,
        analyzer->symbol_table, analyzer->module_loader));
    ir_builder_destroy(missing_signature);
    lambda->as.lambda.inferred_type = signature;
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}
static void test_nested_checked_capture_transport() {
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(
        "func main(value: int) -> int { let outer = () => { let inner = () => value; let shadow = (value: int) => value; return 0; }; return value; }",
        arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer); semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("nested-checked-capture");
    assert(builder);
    const bool built = ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader);
    if (!built) fprintf(stderr, "Nested capture lowering: %s\n", ir_builder_get_error(builder));
    assert(built);
    size_t closures = 0, environment_loads = 0;
    auto* module = ir_builder_get_module(builder);
    assert(module);
    for (auto* function = module->first_function; function; function = function->next) {
        if (function->is_closure) ++closures;
        for (auto* block = function->first_block; block; block = block->next) {
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next) {
                if (instruction->opcode == IR_LOAD_CAPTURE) ++environment_loads;
            }
        }
    }
    assert(closures == 2 && environment_loads == 2);
    ir_module_destroy(module);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

static void test_phantom_instance_identity() {
    using namespace vj::engine::cpp;
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    const char* source = "func phantom<T>() -> int { return 41; } "
                         "func main() -> int { return phantom<int>() + phantom<string>(); }";
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer); semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, program));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
    std::string error;
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) std::fprintf(stderr, "Phantom instance lowering: %s\n", error.c_str());
    assert(owner && owner->view().function_count == 3);
    std::vector<size_t> phantom;
    for (size_t index = 0; index < owner->function_names().size(); ++index)
        if (owner->function_names()[index] == "phantom") phantom.push_back(index);
    assert(phantom.size() == 2 && phantom[0] != phantom[1]);
    assert(owner->function_signature_indices()[phantom[0]] == owner->function_signature_indices()[phantom[1]]);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    assert(owner->view().function_count == 3 && owner->function_names()[phantom[0]] == "phantom");
}

static void test_direct_closure_execution() {
    const char* sources[]{
        "func main(value: int) -> int { let callback = (extra: int) => value + extra; return callback(3); }",
        "func main(value: int) -> int { let outer = () => { let inner = () => value + 3; return inner(); }; return outer(); }",
        "func main(value: int) -> int { mut count = value; let increment = () => { count = count + 1; return count; }; let first = increment(); return first + increment(); }",
        "func main(value: int) -> int { mut count = value; let outer = () => { let inner = () => { count = count + 1; return count; }; return inner(); }; let first = outer(); return first + outer(); }",
        "func make(value: int) -> func() -> int { return () => value + 3; } func main(value: int) -> int { let callback = make(value); return callback(); }",
        "func make(value: int) -> func() -> int { mut count = value; return () => { count = count + 1; return count; }; } func main(value: int) -> int { let callback = make(value); let first = callback(); return first + callback(); }",
        "func make(value: int) -> func() -> func() -> int { mut count = value; return () => { return () => { count = count + 1; return count; }; }; } func main(value: int) -> int { let factory = make(value); let left = factory(); let right = factory(); let first = left(); return first + right(); }",
        "func make(value: int) -> func() -> int { let items = [value + 3]; return () => items[0]; } func main(value: int) -> int { let callback = make(value); let unrelated = [99]; return callback() + unrelated[0] - 99; }",
        "func make(value: int) -> func() -> int { let items = [value + 3]; let reader = () => items[0]; return () => reader(); } func main(value: int) -> int { let callback = make(value); let unrelated = [99]; return callback() + unrelated[0] - 99; }",
        "func add(value: int) -> int { return value + 3; } func make(callback: func(int) -> int) -> func(int) -> int { return callback; } func main(value: int) -> int { let callback = make(add); return callback(value); }",
        "func add(value: int) -> int { return value + 3; } func make(callback: func(int) -> int) -> func(int) -> int { return (value: int) => callback(value); } func main(value: int) -> int { let callback = make(add); return callback(value); }",
        "func main(value: int) -> int { let callback = (value: int, unused: [int]) => value + 3; return callback(value, [99]); }"
    };
    for (size_t scenario = 0; scenario < std::size(sources); ++scenario) {
        auto* arena = arena_create(4096);
        TypeContext types{};
        assert(arena && type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(sources[scenario], arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
        assert(analyzer); semantic_register_builtins(analyzer);
        assert(semantic_analyze(analyzer, program));
        std::vector<const Symbol*> functions{symbol_table_lookup(analyzer->symbol_table, "main")};
        if (const auto* factory = symbol_table_lookup(analyzer->symbol_table, "make")) functions.push_back(factory);
        if (const auto* callback = symbol_table_lookup(analyzer->symbol_table, "add")) functions.push_back(callback);
        std::string error;
        const SemanticAnalyzer* checked_sessions[]{analyzer};
        auto owner = lower_test_sessions(checked_sessions, *functions[0], error);
        if (!owner) fprintf(stderr, "Direct closure lowering scenario %zu: %s\n", scenario, error.c_str());
        assert(owner);
        const bool checked = analyzer->analysis_complete;
        analyzer->analysis_complete = false;
        assert(!lower_test_sessions(checked_sessions, *functions[0], error));
        analyzer->analysis_complete = checked;
        analyzer->config.defer_function_bodies = true;
        assert(!lower_test_sessions(checked_sessions, *functions[0], error));
        analyzer->config.defer_function_bodies = false;
        const auto validation_status = analyzer->pass_results[SEMANTIC_PASS_VALIDATION].status;
        analyzer->pass_results[SEMANTIC_PASS_VALIDATION].status = PASS_STATUS_SKIPPED;
        assert(!lower_test_sessions(checked_sessions, *functions[0], error));
        analyzer->pass_results[SEMANTIC_PASS_VALIDATION].status = validation_status;
        auto* entry_symbol = const_cast<Symbol*>(functions[0]);
        const auto entry_flags = entry_symbol->flags;
        auto* entry_owner = entry_symbol->definition_owner;
        entry_symbol->flags |= SYMBOL_FLAG_IMPORTED;
        entry_symbol->definition_owner = nullptr;
        assert(!lower_test_sessions(checked_sessions, *functions[0], error));
        entry_symbol->flags = entry_flags;
        entry_symbol->definition_owner = entry_owner;
        if (scenario == 9 || scenario == 10) {
            assert(!lower_test_functions(
                std::span<const Symbol* const>(functions.data(), functions.size() - 1), *functions[0], error));
            Symbol alias = *functions.back();
            auto alias_functions = functions;
            alias_functions.push_back(&alias);
            auto alias_owner = lower_test_functions(alias_functions, alias, error);
            // The alias is the entry: unused main/factory bodies are not execution roots.
            assert(alias_owner && alias_owner->view().function_count == 1);
            assert(alias_owner->function_names()[0] == "add");
            alias.type = functions[1]->type;
            assert(!lower_test_functions(alias_functions, alias, error));
            auto alias_view = alias_owner->closure_view();
            char alias_diagnostics[1024]{};
            auto* alias_compiled = vj_cpp_typed_slot_program_compile_v2(&alias_view, alias_diagnostics, sizeof(alias_diagnostics));
            assert(alias_compiled);
            const VjValue alias_argument{VJ_VALUE_INT, 0, 7};
            VjValue alias_result{};
            assert(vj_cpp_typed_slot_program_execute(alias_compiled, nullptr, nullptr, 0, 0,
                &alias_argument, 1, &alias_result, alias_diagnostics, sizeof(alias_diagnostics)) == VJ_STATUS_OK);
            assert(alias_result.tag == VJ_VALUE_INT && alias_result.payload == 10);
            vj_cpp_typed_slot_program_destroy(alias_compiled);
        }
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner);
        auto view = moved.closure_view();
        char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
        if (!compiled) fprintf(stderr, "Direct closure compile: %s\n", diagnostics);
        assert(compiled);
        assert(vj::engine::cpp::set_program_callable_signatures(compiled,
            moved.function_signature_indices(), error));
        const auto completion_types = moved.function_result_type_indices();
        assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled,
            completion_types.data(), completion_types.size(), diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        for (int64_t input : {-2, 0, 7}) {
            const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)};
            VjValue result{};
            const auto status = execute_attached_program(moved.values(), compiled, &moved, (scenario == 7 || scenario == 8 || scenario == 11) ? direct_record_host : nullptr,
                moved.values().arena_id(), 0,
                &argument, 1, &result, diagnostics, sizeof(diagnostics));
            if (status != VJ_STATUS_OK) fprintf(stderr, "Direct closure execute: %s\n", diagnostics);
            assert(status == VJ_STATUS_OK && result.tag == VJ_VALUE_INT);
            assert(static_cast<int64_t>(result.payload) == ((scenario == 2 || scenario == 3 || scenario == 5 || scenario == 6) ? input * 2 + 3 : input + 3));
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_host_task_contract() {
    const char* sources[]{
        "async func main() -> int { let saved = [3]; await _vjClockSleep(0); return saved[0]; }",
        "async func main() -> int { let saved = [3]; let sleep = _vjClockSleep; await sleep(0); return saved[0]; }"
    };
    for (const auto* source : sources) {
    for (bool reject : {false, true}) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        const auto path = std::filesystem::absolute("engine/vj/rust/std/clock.vj").string();
        analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
        auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
        auto owner = lower_test_sessions(sessions, *entry, error);
        if (!owner) fprintf(stderr, "Host Task contract: %s\n", error.c_str());
        assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner);
        const auto signature = moved.host_signature({vj_clock_host_module,
            static_cast<uint32_t>(VJCompilerHostIdentity::ClockSleep)}); assert(signature);
        const auto nodes = moved.checked_types().nodes();
        const auto& function = nodes[*signature];
        assert(function.kind == IR_TYPE_FUNCTION && function.children.size() == 2);
        const auto& task = nodes[function.children[0]];
        assert(task.kind == IR_TYPE_TASK && task.children.size() == 1 && nodes[task.children[0]].kind == IR_TYPE_VOID);
        assert(nodes[function.children[1]].kind == IR_TYPE_I64);
        auto view = moved.closure_view(); char diagnostics[1024]{};
        const auto& main = view.base.functions[view.base.entry_function];
        bool saw_host_call = false;
        for (uint32_t i = 0; i < main.instruction_count; ++i) {
            const auto& instruction = main.instructions[i];
            if ((instruction.opcode == VJ_CPP_OPCODE_CALL_HOST && instruction.host_module_index == vj_clock_host_module) ||
                instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
                saw_host_call = true;
                assert(instruction.result_type == VJ_CPP_SCALAR_TASK);
                assert(instruction.host_result_type_index == static_cast<uint32_t>(VJCompilerHostType::VoidTask));
            }
        }
        assert(saw_host_call);
        auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
        const auto completions = moved.function_result_type_indices();
        assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled, completions.data(), completions.size(),
            diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        auto* scheduler = vj_cpp_task_scheduler_create(compiled, moved.values().arena_id(), moved.values().arena_id(),
            nullptr, 0, diagnostics, sizeof(diagnostics)); assert(scheduler);
        assert(vj::engine::cpp::attach_scheduler_values(scheduler, moved.values(), moved.constant_roots(), error));
        struct PendingHost {
            vj::engine::cpp::CheckedProgramInstance* owner;
            uint32_t completion;
            VjValue task{};
            uint32_t calls = 0;
            void* scheduler = nullptr;
        } pending{&moved, *moved.checked_types().identity(task.children[0])};
        const auto callback = +[](void* opaque, uint32_t module, uint32_t ordinal, uint32_t type,
            uint32_t source_module, uint32_t start, uint32_t end, uint32_t arena, uint32_t task_arena,
            const VjValue* roots, uint64_t root_count, const VjValue* args, uint64_t count, VjValue* result) -> VjStatus {
            auto& host = *static_cast<PendingHost*>(opaque);
            if (module != vj_clock_host_module)
                return direct_record_host(host.owner, module, ordinal, type, source_module, start, end,
                    arena, task_arena, roots, root_count, args, count, result);
            assert(ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::ClockSleep));
            assert(type == static_cast<uint32_t>(VJCompilerHostType::VoidTask));
            assert(count == 1 && args[0].tag == VJ_VALUE_INT && args[0].payload == 0);
            ++host.calls; char message[512]{};
            const auto status = vj_cpp_task_scheduler_create_external_task(host.scheduler, VJ_CPP_SCALAR_VOID,
                host.completion, &host.task, message, sizeof(message));
            if (status == VJ_STATUS_OK) *result = host.task;
            return status;
        };
        pending.scheduler = scheduler;
        assert(vj_cpp_task_scheduler_bind_host(scheduler, &pending, callback,
            moved.values().arena_id(), moved.values().arena_id(), diagnostics,
            sizeof(diagnostics)) == VJ_STATUS_OK);
        VjValue result{};
        assert(vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_PENDING);
        assert(pending.calls == 1 && pending.task.tag == VJ_VALUE_TASK_HANDLE);
        // The coordinated collector owns parked continuation roots and task lifetimes.
        assert(vj::engine::cpp::collect_scheduler_values(scheduler, moved.values(), {}, error));
        assert(vj_cpp_task_scheduler_settle_external_task(scheduler, pending.task, {VJ_VALUE_INT, 0, 7},
            diagnostics, sizeof(diagnostics)) == VJ_STATUS_FAILED);
        if (reject) {
            assert(vj_cpp_task_scheduler_reject_external_task(scheduler, pending.task, "host task rejected",
                diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            assert(vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_FAILED);
        } else {
            assert(vj_cpp_task_scheduler_settle_external_task(scheduler, pending.task, {VJ_VALUE_NULL, 0, 0},
                diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            const auto resumed = vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics));
            if (resumed != VJ_STATUS_OK) fprintf(stderr, "External host resume: %s\n", diagnostics);
            assert(resumed == VJ_STATUS_OK);
            assert(result.tag == VJ_VALUE_INT && result.payload == 3);
        }
        assert(pending.calls == 1);
        vj_cpp_task_scheduler_destroy(scheduler);
        vj_cpp_typed_slot_program_destroy(compiled);
    }
    }
}

static void test_direct_checked_async_completion() {
    const char* sources[]{
        "async func main(value: int) -> int { return value + 3; }",
        "async func child(value: int) -> int { return value + 3; } async func main(value: int) -> int { return await child(value); }",
        "async func child(value: int) -> int { return value + 3; } async func consume(pending: Task<int>) -> int { return await pending; } async func main(value: int) -> int { let pending = child(value); return await consume(pending); }",
        "async func done() -> void {} async func main(value: int) -> int { await done(); return value + 3; }",
        "async func child(value: int) -> int { return value + 3; } async func main(value: int) -> int { return value < 0 ? await child(value) : await child(value); }",
        "async func child(value: int) -> int { return value; } async func main(value: int) -> int { let saved = value + 3; let fetched = await child(value); return saved + fetched - value; }",
        "async func child(value: int) -> int { return value; } async func main(value: int) -> int { let saved = [value + 3]; let fetched = await child(value); return saved[0] + fetched - value; }",
        "async func child(value: [int]) -> [int] { return value; } async func main(value: int) -> int { let saved = [value + 3]; let fetched = await child(saved); return fetched[0]; }"
    };
    for (const char* source : sources) {
    for (int64_t input : {-2, 0, 7}) {
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error); assert(program && !parse_error);
    // The selected C++ source owner preserves async declarations rather than
    // injecting a Promise import or manufacturing legacy wrapper/body pairs.
    const size_t source_declarations = program->decl_count;
    const size_t source_imports = program->import_count;
    std::vector<ASTTypeExpr*> source_returns;
    for (size_t i = 0; i < source_declarations; ++i) {
        assert(program->declarations[i]->type == DECL_FUNCTION);
        assert(program->declarations[i]->as.func.is_async);
        source_returns.push_back(program->declarations[i]->as.func.return_type_expr);
    }
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, program));
    assert(program->decl_count == source_declarations && program->import_count == source_imports);
    for (size_t i = 0; i < source_declarations; ++i) {
        assert(program->declarations[i]->type == DECL_FUNCTION);
        const auto& function = program->declarations[i]->as.func;
        assert(function.is_async && !function.is_async_wrapper);
        assert(function.return_type_expr == source_returns[i]);
    }
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); auto view = moved.closure_view();
    assert(view.base.functions[view.base.entry_function].asynchronous == 1);
    const auto completion = moved.function_result_type_indices();
    assert(completion.size() == view.base.function_count &&
        moved.checked_types().nodes()[completion[view.base.entry_function] - 1].kind == IR_TYPE_I64);
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
    assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled, completion.data(), completion.size(),
        diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);

        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)};
        auto* scheduler = vj_cpp_task_scheduler_create(compiled, moved.values().arena_id(), moved.values().arena_id(),
            &argument, 1, diagnostics, sizeof(diagnostics)); assert(scheduler);
        assert(vj::engine::cpp::attach_scheduler_values(scheduler, moved.values(), moved.constant_roots(), error));
        assert(vj_cpp_task_scheduler_bind_host(scheduler, &moved, direct_record_host,
            moved.values().arena_id(), moved.values().arena_id(), diagnostics,
            sizeof(diagnostics)) == VJ_STATUS_OK);
        VjValue result{};
        assert(vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 3);
        vj_cpp_task_scheduler_destroy(scheduler);
    vj_cpp_typed_slot_program_destroy(compiled);
    }
    }
}

static void test_direct_checked_coalesce() {
    const char* sources[]{
        "type Count = int; mut calls: int = 0; func fallback() -> int { calls = calls + 1; return 7; } func main(value: Count?) -> int { let result = value ?? fallback(); return result + calls * 100; }",
        "mut calls: int = 0; async func fallback() -> int { calls = calls + 1; return 7; } async func main(value: int?) -> int { let result = value ?? await fallback(); return result + calls * 100; }",
        "mut calls: int = 0; func fallback() -> [[int]] { calls = calls + 1; return [[7]]; } func main(value: [[int]]?) -> int { let result = value ?? fallback(); return result[0][0] + calls * 100; }",
        "mut calls: int = 0; async func fallback() -> [[int]] { calls = calls + 1; return [[7]]; } async func main(value: [[int]]?) -> int { let result = value ?? await fallback(); return result[0][0] + calls * 100; }"
    };
    for (size_t scenario = 0; scenario < std::size(sources); ++scenario) {
    for (bool empty : {false, true}) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(sources[scenario], arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, ast));
        auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
        auto owner = lower_test_sessions(sessions, *entry, error);
        if (!owner) fprintf(stderr, "Direct coalesce: %s\n", error.c_str()); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.closure_view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        std::optional<VjValue> value;
        if (scenario < 2) value = moved.values().make_optional_scalar(vj::engine::cpp::ValueKind::Int, {VJ_VALUE_INT, 0, 42}, error);
        else {
            const auto nodes = moved.checked_types().nodes();
            const auto names = moved.function_names();
            const auto main_at = std::find(names.begin(), names.end(), "main"); assert(main_at != names.end());
            const auto signature_identity = moved.function_signature_indices()[static_cast<size_t>(main_at - names.begin())];
            uint32_t signature = UINT32_MAX;
            for (uint32_t i = 0; i < nodes.size(); ++i)
                if (moved.checked_types().identity(i) == signature_identity) { signature = i; break; }
            assert(signature != UINT32_MAX && nodes[signature].kind == IR_TYPE_FUNCTION && nodes[signature].children.size() == 2);
            const auto optional_node = nodes[signature].children[1]; assert(nodes[optional_node].kind == IR_TYPE_NULLABLE);
            const auto matrix_node = nodes[optional_node].children[0];
            const auto row_node = nodes[matrix_node].children[0];
            const auto row_layout = moved.aggregate_layouts().layout(row_node, moved.values());
            const auto matrix_layout = moved.aggregate_layouts().layout(matrix_node, moved.values()); assert(row_layout && matrix_layout);
            const VjValue element{VJ_VALUE_INT, 0, 42};
            const auto row = moved.values().make_typed_array(*row_layout, std::span(&element, 1), error); assert(row);
            value = moved.values().make_typed_array(*matrix_layout, std::span(&*row, 1), error);
        }
        assert(value);
        VjValue input = empty ? VjValue{VJ_VALUE_NULL, 0, 0} : *value, result{};
        assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
        const auto completions = moved.function_result_type_indices();
        assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled, completions.data(), completions.size(),
            diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        auto* scheduler = vj_cpp_task_scheduler_create(compiled, moved.values().arena_id(), moved.values().arena_id(),
            &input, 1, diagnostics, sizeof(diagnostics)); assert(scheduler);
        assert(vj::engine::cpp::attach_scheduler_values(scheduler, moved.values(), moved.constant_roots(), error));
        assert(vj_cpp_task_scheduler_bind_host(scheduler, &moved, direct_record_host,
            moved.values().arena_id(), moved.values().arena_id(), diagnostics,
            sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && result.payload == (empty ? 107u : 42u));
        vj_cpp_task_scheduler_destroy(scheduler); vj_cpp_typed_slot_program_destroy(compiled);
    }
    }
}

static void test_direct_checked_immutable_transport() {
    const char* sources[]{"func main(value: Bytes) -> Bytes { let saved = value; return saved; }",
        "func main(value: int?) -> int? { let saved = value; return saved; }"};
    for (size_t scenario = 0; scenario < 2; ++scenario) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(sources[scenario], arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, ast));
        auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
        auto owner = lower_test_sessions(sessions, *entry, error); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.closure_view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        const std::array<uint8_t, 4> bytes{0, 255, 1, 0};
        auto value = scenario == 0 ? moved.values().make_bytes(bytes, error) :
            moved.values().make_optional_scalar(vj::engine::cpp::ValueKind::Int, {VJ_VALUE_INT, 0, UINT64_MAX}, error);
        assert(value);
        for (bool empty : {false, true}) {
            if (scenario == 0 && empty) continue;
            VjValue input = empty ? VjValue{VJ_VALUE_NULL, 0, 0} : *value, result{};
            assert(moved.values().collect(std::span(&input, 1), error));
            assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, moved.values().arena_id(), 0,
                &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            assert(result.tag == input.tag && result.payload == input.payload && result.auxiliary == input.auxiliary);
            assert(moved.values().collect(std::span(&result, 1), error));
            if (scenario == 0) {
                const auto returned = moved.values().bytes_view(result, error); assert(returned);
                assert(std::equal(returned->begin(), returned->end(), bytes.begin(), bytes.end()));
            } else if (!empty) {
                const auto returned = moved.values().optional_scalar_value(vj::engine::cpp::ValueKind::Int, result, error);
                assert(returned && returned->payload == UINT64_MAX);
            }
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_filesystem_binding() {
    const char* source = "import { FileMetadata } from \"std.fsTypes\"; func main(metadata: FileMetadata) -> int? { return metadata.modifiedUnixSeconds; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directFilesystem.vj"; semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto node = moved.host_nominal_node(VJCompilerHostType::FsMetadata); assert(node);
    auto host = vj::engine::cpp::FilesystemHost::create_checked(moved.values(), "tests/directFilesystem.vj",
        moved.checked_types(), moved.aggregate_layouts(), node, error); assert(host);
    assert(!vj::engine::cpp::FilesystemHost::create_checked(moved.values(), "tests/directFilesystem.vj",
        moved.checked_types(), moved.aggregate_layouts(), UINT32_MAX, error));
    assert(!vj::engine::cpp::FilesystemHost::create_checked(moved.values(), "",
        moved.checked_types(), moved.aggregate_layouts(), node, error));
    const auto binding = vj::engine::cpp::CheckedHostRecordBinding<5>::bind_node(*node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(),
        {"isFile", "isDirectory", "length", "modifiedUnixSeconds", "modifiedUnixMilliseconds"},
        {IR_TYPE_I1, IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE}, error); assert(binding);
    const auto path = moved.values().make_string("engine/vj/rust/std/fsTypes.vj", error); assert(path);
    VjValue metadata{};
    assert(host->call(VJCompilerHostIdentity::FsMetadata, binding->layout, std::span(&*path, 1), metadata, error) == VJ_STATUS_OK);
    const VjValue roots[]{metadata}; assert(moved.values().collect(roots, error));
    const auto is_file = moved.values().inspect_record_field(metadata, binding->layout, binding->fields[0], error);
    const auto length = moved.values().inspect_record_field(metadata, binding->layout, binding->fields[2], error);
    assert(is_file && is_file->tag == VJ_VALUE_BOOL && is_file->payload == 1);
    assert(length && length->tag == VJ_VALUE_INT && length->payload == std::filesystem::file_size("engine/vj/rust/std/fsTypes.vj"));
    const auto timestamp = moved.values().inspect_record_field(metadata, binding->layout, binding->fields[3], error); assert(timestamp);
    const auto timestamp_milliseconds = moved.values().inspect_record_field(metadata, binding->layout, binding->fields[4], error); assert(timestamp_milliseconds);
    const auto seconds_value = moved.values().optional_scalar_value(vj::engine::cpp::ValueKind::Int, *timestamp, error); assert(seconds_value);
    const auto milliseconds_value = moved.values().optional_scalar_value(vj::engine::cpp::ValueKind::Int, *timestamp_milliseconds, error); assert(milliseconds_value);
    assert(milliseconds_value->payload / 1000 == seconds_value->payload);
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue returned{};
    assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
        &metadata, 1, &returned, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(returned.tag == timestamp->tag && returned.payload == timestamp->payload && returned.auxiliary == timestamp->auxiliary);
    const auto scalar = moved.values().optional_scalar_value(vj::engine::cpp::ValueKind::Int, returned, error);
    assert(scalar && scalar->tag == VJ_VALUE_INT);
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_http_dispatch() {
    const char* source = "import { Request, Response } from \"std.httpTypes\"; func main() -> func(Request) -> Task<Response> { return handle; } async func child(request: Request) -> Response { return Response { filePath: \"\", removeFileAfterOpen: false, status: 200, headers: request.headers, body: request.path }; } async func handle(request: Request) -> Response { return await child(request); }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directHttpDispatch.vj"; semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto request = moved.host_nominal_node(VJCompilerHostType::HttpRequest);
    const auto header = moved.host_nominal_node(VJCompilerHostType::HttpHeader);
    const auto part = moved.host_nominal_node(VJCompilerHostType::HttpMultipartPart);
    const auto response = moved.host_nominal_node(VJCompilerHostType::HttpResponse);
    assert(request && header && part && response);
    auto requests = vj::engine::cpp::HttpRequestValues::bind_checked(*request, *header, *part,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(requests);
    auto responses = vj::engine::cpp::HttpResponseValues::bind_checked(*response, *header,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(responses);
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
    const auto completions = moved.function_result_type_indices();
    assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled, completions.data(), completions.size(),
        diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    auto* scheduler = vj_cpp_task_scheduler_create(compiled, moved.values().arena_id(), moved.values().arena_id(),
        nullptr, 0, diagnostics, sizeof(diagnostics)); assert(scheduler);
    assert(vj::engine::cpp::attach_scheduler_values(scheduler, moved.values(), moved.constant_roots(), error));
    assert(vj_cpp_task_scheduler_bind_host(scheduler, &moved, direct_record_host,
        moved.values().arena_id(), moved.values().arena_id(), diagnostics,
        sizeof(diagnostics)) == VJ_STATUS_OK);
    const auto nodes = moved.checked_types().nodes();
    const auto integer = std::find_if(nodes.begin(), nodes.end(), [](const auto& node) { return node.kind == IR_TYPE_I64; });
    assert(integer != nodes.end());
    VjValue service{};
    assert(vj_cpp_task_scheduler_create_external_task(scheduler, VJ_CPP_SCALAR_INT,
        *moved.checked_types().identity(static_cast<uint32_t>(integer - nodes.begin())), &service,
        diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    VjValue handler{};
    assert(vj_cpp_task_scheduler_run(scheduler, &handler, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(handler.tag == VJ_VALUE_FUNCTION_ID);
    const auto handler_index = std::find(moved.function_names().begin(), moved.function_names().end(), "handle") - moved.function_names().begin();
    assert(static_cast<size_t>(handler_index) < moved.function_names().size());
    {
        vj::engine::cpp::HttpRequestDispatch dispatch(scheduler, moved.values(), handler,
            moved.function_signature_indices()[handler_index], *requests, *responses);
        vj::engine::cpp::HttpTransportRequest wire;
        wire.method = "POST"; wire.path = "/checked"; wire.url = "/checked"; wire.body = std::string("x\0y", 3);
        wire.headers = {{"content-type", "application/octet-stream"}};
        const bool submitted = dispatch.submit(100, wire, error);
        if (!submitted) fprintf(stderr, "Direct HTTP dispatch: %s\n", error.c_str());
        assert(submitted); assert(!dispatch.submit(100, wire, error));
        assert(dispatch.submit(101, wire, error)); assert(dispatch.abort(101));
        assert(vj::engine::cpp::set_scheduler_host_roots(scheduler, dispatch.retained_roots(), error));
        assert(vj::engine::cpp::collect_scheduler_values(scheduler, moved.values(), {}, error));
        VjValue result{};
        assert(vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        unsigned sent = 0;
        assert(dispatch.drain([&](uint64_t id, vj::engine::cpp::HttpTransportResponse response, std::string&) {
            assert(id == 100 && response.status == 200 && response.body == "/checked");
            assert(response.headers == wire.headers); ++sent; return true;
        }, error));
        assert(sent == 1 && dispatch.pending_count() == 0);
        assert(vj::engine::cpp::set_scheduler_host_roots(scheduler, {}, error));
        assert(vj::engine::cpp::collect_scheduler_values(scheduler, moved.values(), {}, error));
    }
    assert(vj_cpp_task_scheduler_settle_external_task(scheduler, service, {VJ_VALUE_INT, 0, 0},
        diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    vj_cpp_task_scheduler_destroy(scheduler); vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_http_request() {
    const char* source = "import { Request, Response } from \"std.httpTypes\"; func main(request: Request) -> Response { return Response { filePath: \"\", removeFileAfterOpen: false, status: 200, headers: request.headers, body: request.rawHeaders[0] }; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error); assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directHttpRequest.vj"; semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer) && semantic_analyze(analyzer, program));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error);
    if (!owner) fprintf(stderr, "Direct HTTP request: %s\n", error.c_str()); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto request_node = moved.host_nominal_node(VJCompilerHostType::HttpRequest);
    const auto header_node = moved.host_nominal_node(VJCompilerHostType::HttpHeader);
    const auto part_node = moved.host_nominal_node(VJCompilerHostType::HttpMultipartPart);
    assert(request_node && header_node && part_node);
    const auto binder = vj::engine::cpp::HttpRequestValues::bind_checked(*request_node, *header_node, *part_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(binder);
    vj::engine::cpp::HttpRequestValueInput input;
    input.method = "POST"; input.path = "/upload"; input.query = "a=1"; input.url = "/upload?a=1";
    input.headers = {{"content-type", "application/octet-stream"}};
    input.raw_headers = {{"X-Probe", "wire-value"}};
    input.body_bytes = {0, 255, 1}; input.remote_address = "127.0.0.1";
    const auto request = binder->make(moved.values(), input, error); assert(request);
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue result{};
    assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
        &*request, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    const auto response_node = moved.host_nominal_node(VJCompilerHostType::HttpResponse); assert(response_node);
    const auto response_reader = vj::engine::cpp::HttpResponseValues::bind_checked(*response_node, *header_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(response_reader);
    const auto response = response_reader->read(moved.values(), result, error);
    assert(response && response->status == 200 && response->body == "X-Probe" && response->headers.size() == 1);
    assert(response->headers[0].first == "content-type" && response->headers[0].second == "application/octet-stream");
    vj::engine::cpp::ValueStore foreign; assert(!binder->make(foreign, input, error));
    assert(!vj::engine::cpp::HttpRequestValues::bind_checked(*request_node, *request_node, *part_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error));
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_http_response() {
    const char* source = "import { Response, Header } from \"std.httpTypes\"; func main() -> Response { return Response { filePath: \"\", removeFileAfterOpen: false, status: 201, headers: [Header { name: \"content-type\", value: \"text/plain\" }], body: \"hello\" }; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error); assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directHttpResponse.vj"; semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer) && semantic_analyze(analyzer, program));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error);
    if (!owner) fprintf(stderr, "Direct HTTP response: %s\n", error.c_str()); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto response_node = moved.host_nominal_node(VJCompilerHostType::HttpResponse);
    const auto header_node = moved.host_nominal_node(VJCompilerHostType::HttpHeader); assert(response_node && header_node);
    IRType malformed{}; malformed.kind = IR_TYPE_STRUCT; malformed.name_length = 1;
    char malformed_module[] = "std.httpTypes";
    malformed.has_declaration_offset = true; malformed.defining_module_path = malformed_module;
    assert(!vj::engine::cpp::checked_host_record_provenance(moved.checked_types().nodes()[*header_node], malformed));
    const auto reader = vj::engine::cpp::HttpResponseValues::bind_checked(*response_node, *header_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(reader);
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue result{};
    assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
        nullptr, 0, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    const auto response = reader->read(moved.values(), result, error);
    assert(response && response->status == 201 && response->body == "hello" && response->headers.size() == 1);
    assert(response->headers[0].first == "content-type" && response->headers[0].second == "text/plain");
    vj::engine::cpp::ValueStore foreign; assert(!reader->read(foreign, result, error));
    assert(!vj::engine::cpp::HttpResponseValues::bind_checked(*response_node, *response_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error));
    assert(!vj::engine::cpp::HttpResponseValues::bind_checked(UINT32_MAX, *header_node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error));
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_http_config() {
    const char* source = "import { ServerConfig } from \"std.httpTypes\"; func main() -> ServerConfig { return ServerConfig { host: \"127.0.0.1\", port: 8080, maxRequestBodyBytes: 4096 }; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error); assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directHttpConfig.vj"; semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer) && semantic_analyze(analyzer, program));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto node = moved.host_nominal_node(VJCompilerHostType::HttpServerConfig); assert(node);
    const auto config_reader = vj::engine::cpp::HttpServerConfigValues::bind_checked(*node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(config_reader);
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue result{};
    assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
        nullptr, 0, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    const auto config = config_reader->read(moved.values(), result, error);
    assert(config && config->host == "127.0.0.1" && config->port == 8080 && config->body_limit == 4096 &&
        config->keep_alive.timeout_ms == 5000 && config->keep_alive.buffer_ms == 1000);
    vj::engine::cpp::ValueStore foreign;
    assert(!config_reader->read(foreign, result, error));
    assert(!vj::engine::cpp::HttpServerConfigValues::bind_checked(UINT32_MAX,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error));
    const auto schema = vj::engine::cpp::CheckedHostRecordBinding<5>::bind_node(*node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(),
        {"host", "port", "maxRequestBodyBytes", "keepAliveTimeout", "keepAliveTimeoutBuffer"},
        {IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64}, error); assert(schema);
    std::array<VjValue, 5> fields{};
    for (size_t i = 0; i < 5; ++i) {
        const auto field = moved.values().inspect_record_field(result, schema->layout, schema->fields[i], error); assert(field);
        fields[schema->fields[i]] = *field;
    }
    fields[schema->fields[1]] = {VJ_VALUE_INT, 0, 65536};
    const auto invalid = moved.values().make_record(schema->layout, fields, error); assert(invalid);
    assert(!config_reader->read(moved.values(), *invalid, error));
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_host_nominal_owner() {
    const char* source = "import { RateLimitDecision } from \"std.httpTypes\"; func main() -> bool { let first = _vjHttpRateLimitConsume(\"run\", \"remote\", 60000, 1); let limiter = _vjHttpRateLimitConsume; let second = invoke(limiter, \"run\", \"remote\"); return first.allowed && !second.allowed; } func invoke(callback: func(string, string, int, int) -> RateLimitDecision, scope: string, remote: string) -> RateLimitDecision { return callback(scope, remote, 60000, 1); }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error); assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto source_path = std::filesystem::absolute("engine/vj/rust/std/http.vj").string();
    analyzer->source_path = source_path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    const bool checked = semantic_analyze(analyzer, program);
    if (!checked) semantic_print_errors(analyzer);
    assert(checked);
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const SemanticAnalyzer* sessions[]{analyzer}; std::string error;
    auto owner = lower_test_sessions(sessions, *entry, error);
    if (!owner) fprintf(stderr, "Direct host nominal: %s\n", error.c_str());
    assert(owner);
    assert(owner->host_nominal_node(VJCompilerHostType::HttpRateLimitDecision));
    assert(!owner->host_nominal_node(VJCompilerHostType::HttpRequest));
    const Symbol* manual_functions[]{entry};
    assert(!lower_test_functions(manual_functions, *entry, error));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto node = moved.host_nominal_node(VJCompilerHostType::HttpRateLimitDecision); assert(node);
    const auto limiter_ordinal = static_cast<uint32_t>(VJCompilerHostIdentity::HttpRateLimitConsume);
    const auto limiter_signature = moved.host_signature({vj_http_host_module, limiter_ordinal});
    assert(limiter_signature);
    const auto& owned_signature = moved.checked_types().nodes()[*limiter_signature];
    assert(owned_signature.kind == IR_TYPE_FUNCTION && owned_signature.children.size() == 5);
    assert(moved.checked_types().equivalent(owned_signature.children[0], *node));
    assert(!moved.host_signature({UINT32_MAX, limiter_ordinal}));
    assert(!moved.host_signature({vj_http_host_module, static_cast<uint32_t>(VJCompilerHostIdentity::HttpServe)}));
    const auto binding = vj::engine::cpp::CheckedHostRecordBinding<3>::bind_node(*node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(),
        {"allowed", "remaining", "retryAfterMilliseconds"}, {IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_I64}, error);
    assert(binding);
    const auto service = vj::engine::cpp::HttpRateLimitValues::bind_checked(*node,
        moved.checked_types(), moved.aggregate_layouts(), moved.values(), error); assert(service);
    auto scope = moved.values().make_string("route", error);
    auto remote = moved.values().make_string("127.0.0.1", error); assert(scope && remote);
    const VjValue arguments[]{*scope, *remote, {VJ_VALUE_INT, 0, 60000}, {VJ_VALUE_INT, 0, 1}};
    vj::engine::cpp::HttpRateLimitStore store;
    const auto first = service->consume(moved.values(), store, arguments, error); assert(first);
    const auto second = service->consume(moved.values(), store, arguments, error); assert(second);
    const auto first_allowed = moved.values().inspect_record_field(*first, binding->layout, binding->fields[0], error);
    const auto second_allowed = moved.values().inspect_record_field(*second, binding->layout, binding->fields[0], error);
    assert(first_allowed && first_allowed->payload == 1);
    assert(second_allowed && second_allowed->payload == 0);
    struct Context {
        vj::engine::cpp::ValueStore* values;
        const vj::engine::cpp::HttpRateLimitValues* service;
        vj::engine::cpp::HttpRateLimitStore* store;
        vj::engine::cpp::CheckedProgramInstance* owner;
        uint32_t calls = 0;
        uint32_t collections = 0;
    } context{&moved.values(), &*service, &store, &moved};
    const auto callback = +[](void* opaque, uint32_t module, uint32_t ordinal, uint32_t completion,
        uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const VjValue* roots, uint64_t root_count,
        const VjValue* args, uint64_t count, VjValue* result) -> VjStatus {
        auto& ctx = *static_cast<Context*>(opaque);
        std::string error;
        std::vector<VjValue> live(ctx.owner->constant_roots().begin(), ctx.owner->constant_roots().end());
        if (root_count) live.insert(live.end(), roots, roots + root_count);
        assert(ctx.values->collect(live, error)); ++ctx.collections;
        if (module == vj::engine::cpp::record_runtime_module)
            return vj::engine::cpp::call_record_runtime(*ctx.values,
                static_cast<vj::engine::cpp::RecordOperation>(ordinal), completion, {args, static_cast<size_t>(count)}, *result, error);
        assert(module == vj_http_host_module && ordinal == static_cast<uint32_t>(VJCompilerHostIdentity::HttpRateLimitConsume));
        const auto nominal = ctx.owner->host_nominal_node(VJCompilerHostType::HttpRateLimitDecision);
        assert(nominal);
        const auto layout = ctx.owner->aggregate_layouts().layout(*nominal, *ctx.values);
        assert(layout && completion == *layout);
        const auto value = ctx.service->consume(*ctx.values, *ctx.store, {args, static_cast<size_t>(count)}, error);
        if (!value) return VJ_STATUS_FAILED;
        ++ctx.calls; *result = *value; return VJ_STATUS_OK;
    };
    auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue result{};
    assert(execute_attached_program(moved.values(), compiled, &context, callback, moved.values().arena_id(), 0,
        nullptr, 0, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_BOOL && result.payload == 1 && context.calls == 2 && context.collections == 2);
    vj_cpp_typed_slot_program_destroy(compiled);

}

static void test_direct_checked_global_storage() {
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* source = test_parse_program_llstar(
        "let seed: int = 3; mut counter: int = seed + 7; func main(value: int) -> int { counter = counter + value; return counter; } func factory() -> func() -> int { return () => { counter = counter + 1; return counter; }; }",
        arena, &parse_error);
    assert(source && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer); semantic_register_builtins(analyzer);
    assert(semantic_analyze(analyzer, source));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
    auto* counter = symbol_table_lookup(analyzer->symbol_table, "counter");
    assert(entry && counter);
    vj::engine::cpp::CheckedExpressionCfg::GlobalIdentities globals{{counter, 0}};
    std::string error;
    auto body = vj::engine::cpp::CheckedExpressionCfg::lower_function(
        entry->declaration->as.func, *entry->type, error, nullptr, nullptr,
        nullptr, {}, nullptr, nullptr, &globals);
    if (!body) fprintf(stderr, "Direct global storage: %s\n", error.c_str());
    assert(body);
    ASTLambdaExpr* lambda = nullptr;
    ASTVisitor visitor{}; ast_visitor_init(&visitor);
    visitor.visit_expr = [&](ASTExpr* node, void*) {
        if (node->type == EXPR_LAMBDA) lambda = &node->as.lambda;
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    auto* factory = symbol_table_lookup(analyzer->symbol_table, "factory");
    assert(factory); ast_visitor_visit_stmt(&visitor, factory->declaration->as.func.body, nullptr);
    assert(lambda);
    // Explicit overlapping capture metadata reproduces the former stale-read hazard.
    ASTCapture capture{}; capture.checked_binding = counter;
    auto copied_lambda = *lambda; copied_lambda.captures = &capture; copied_lambda.capture_count = 1;
    auto closure_body = vj::engine::cpp::CheckedExpressionCfg::lower_lambda(
        copied_lambda, error, nullptr, nullptr, nullptr, nullptr, nullptr, &globals);
    assert(closure_body);
    // No spelling-based fallback: removing the exact binding must reject.
    const SemanticAnalyzer* sessions[]{analyzer};
    auto owned_program = lower_test_sessions(sessions, *entry, error);
    if (!owned_program) fprintf(stderr, "Direct owned globals: %s\n", error.c_str());
    assert(owned_program && owned_program->view().global_count == 2 && owned_program->view().initializer_count == 2);
    globals.clear();
    assert(!vj::engine::cpp::CheckedExpressionCfg::lower_function(
        entry->declaration->as.func, *entry->type, error, nullptr, nullptr,
        nullptr, {}, nullptr, nullptr, &globals));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto owned = std::move(*owned_program);
    auto owned_view = owned.closure_view();
    char owned_diagnostics[1024]{};
    auto* owned_compiled = vj_cpp_typed_slot_program_compile_v2(&owned_view, owned_diagnostics, sizeof(owned_diagnostics));
    if (!owned_compiled) fprintf(stderr, "Owned global compile: %s\n", owned_diagnostics);
    assert(owned_compiled);
    for (int64_t input : {-2, 0, 7}) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(owned_compiled, nullptr, nullptr, 0, 0,
            &argument, 1, &result, owned_diagnostics, sizeof(owned_diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 10);
    }
    vj_cpp_typed_slot_program_destroy(owned_compiled);
    auto moved = std::move(*body);
    const auto function = moved.view();
    const VjCppScalarCfgGlobal global{VJ_CPP_SCALAR_INT, 1, {VJ_VALUE_INT, 0, 10}};
    const VjCppScalarCfgProgramView program{0, &function, 1, nullptr, 0, &global, 1};
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&program, diagnostics, sizeof(diagnostics));
    if (!compiled) fprintf(stderr, "Direct global compile: %s\n", diagnostics);
    assert(compiled);
    for (int64_t input : {-2, 0, 7}) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 10);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
    const auto closure_function = closure_body->view();
    const VjCppScalarCfgProgramView closure_program{0, &closure_function, 1, nullptr, 0, &global, 1};
    compiled = vj_cpp_typed_slot_program_compile(&closure_program, diagnostics, sizeof(diagnostics));
    assert(compiled);
    VjValue completion{};
    assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
        nullptr, 0, &completion, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(completion.tag == VJ_VALUE_INT && completion.payload == 11);
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_global_module_graph() {
    const auto path = std::filesystem::absolute("tests/module/directSourceGraph/globalEntry.vj").string();
    const char* source = "import { apply, offset } from \"./globalMiddle.vj\"; mut counter: int = offset + 5; func main(value: int) -> int { counter = counter + value; return apply(counter); }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer) && semantic_analyze(analyzer, program));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    std::string error;
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) fprintf(stderr, "Direct global graph: %s\n", error.c_str());
    assert(owner && owner->view().global_count == 3 && owner->view().initializer_count == 3);
    const auto* apply = symbol_table_lookup(analyzer->symbol_table, "apply");
    assert(apply && apply->definition_owner && apply->definition_owner->semantic_analyzer);
    const auto* middle = apply->definition_owner->semantic_analyzer;
    const auto* seed = symbol_table_lookup(middle->symbol_table, "seed");
    assert(seed && seed->definition_owner && seed->definition_owner->semantic_analyzer);
    const SemanticAnalyzer* unordered_sessions[]{analyzer, middle, seed->definition_owner->semantic_analyzer};
    assert(!lower_test_sessions(unordered_sessions, *entry, error));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); auto view = moved.closure_view();
    assert(moved.function_signature_indices().size() == view.base.function_count);
    assert(moved.function_result_type_indices().size() == view.base.function_count);
    assert(moved.function_names().size() == view.base.function_count);
    for (auto signature : moved.function_signature_indices()) {
        assert(signature && signature <= moved.checked_types().nodes().size());
        assert(moved.checked_types().nodes()[signature - 1].kind == IR_TYPE_FUNCTION);
    }
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
    assert(compiled);
    const auto completion_types = moved.function_result_type_indices();
    assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled,
        completion_types.data(), completion_types.size(), diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    for (int64_t input : {-2, 0, 7}) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)}; VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 15);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_module_graph(uint32_t mode) {
    const bool namespaced = mode != 0;
    const char* source = mode == 2 ? "import * as middle from \"./middle.vj\"; func main(value: int) -> int { let callback = middle.apply; return callback(value); }" : namespaced ? "import * as middle from \"./middle.vj\"; func main(value: int) -> int { return middle.apply(value); }" : "import { apply } from \"./middle.vj\"; func main(value: int) -> int { return apply(value); }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto path = std::filesystem::absolute(mode == 2 ? "tests/module/directSourceGraph/namespaceCallbackEntry.vj" : namespaced ? "tests/module/directSourceGraph/namespaceEntry.vj" : "tests/module/directSourceGraph/entry.vj").string();
    analyzer->source_path = path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
    assert(entry);
    std::string error;
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) fprintf(stderr, "Direct module graph: %s\n", error.c_str());
    assert(owner && owner->view().function_count == 3);
    auto admitted = vj::semantic::CheckedCompilationGraph::admit(*analyzer, error);
    assert(admitted && admitted->nodes().size() == 3);
    const auto order = admitted->initialization_sessions();
    assert(order.size() == 3 && order.back() == analyzer);
    assert(std::string_view(order.front()->source_path).ends_with("leaf.vj"));
    // The published graph tables own the topology. Source-path spellings and
    // namespace views do not participate in executable module discovery.
    assert(admitted->nodes()[0].imports.size() == 1 &&
        admitted->nodes()[0].imports[0].target == 1);
    assert(analyzer->checked_module_program == program &&
        analyzer->checked_module_edges.size() == 1);
    const auto bound_import = analyzer->checked_module_edges.front();
    const auto* checked_decl = analyzer->checked_module_edges.front().declaration;
    analyzer->checked_module_edges.front().declaration = entry->declaration;
    assert(!vj::semantic::CheckedCompilationGraph::admit(*analyzer, error));
    analyzer->checked_module_edges.front().declaration = checked_decl;
    analyzer->checked_module_edges.push_back(analyzer->checked_module_edges.front());
    assert(!vj::semantic::CheckedCompilationGraph::admit(*analyzer, error));
    analyzer->checked_module_edges.pop_back();
    analyzer->checked_module_edges.clear();
    assert(!lower_test_checked_graph(*analyzer, *entry, error));
    analyzer->checked_module_edges.push_back(bound_import);
    analyzer->checked_module_edges.front().definition_owner = nullptr;
    assert(!lower_test_checked_graph(*analyzer, *entry, error));
    analyzer->checked_module_edges.front() = bound_import;
    analyzer->checked_module_program = nullptr;
    assert(!lower_test_checked_graph(*analyzer, *entry, error));
    analyzer->checked_module_program = program;
    // A checked edge remains authoritative after admission. Lowering must not
    // reinterpret an import relative to a later source-path spelling.
    const auto* original_source_path = analyzer->source_path;
    analyzer->source_path = "/nonexistent/checkedImportOwner/entry.vj";
    assert(lower_test_checked_graph(*analyzer, *entry, error));
    analyzer->source_path = original_source_path;
    if (namespaced) {
        ASTExpr* member = nullptr;
        ASTVisitor visitor{}; ast_visitor_init(&visitor);
        visitor.visit_expr = [&](ASTExpr* node, void*) {
            if (node->type == EXPR_MEMBER) member = node;
            return ASTVisitorResult::AST_VISIT_CONTINUE;
        };
        ast_visitor_visit_stmt(&visitor, entry->declaration->as.func.body, nullptr);
        assert(member && member->as.member.checked_binding);
        assert(member->as.member.object->type == EXPR_IDENTIFIER &&
            member->as.member.object->as.identifier.checked_binding &&
            member->as.member.object->as.identifier.checked_binding->kind == SYMBOL_MODULE);
        const auto* clone = ast_clone_expr(arena, member, ASTCloneFlags::AST_CLONE_DEFAULT);
        assert(clone && !clone->as.member.checked_binding);
        auto* binding = member->as.member.checked_binding;
        member->as.member.checked_binding = nullptr;
        // Direct calls consume the checker's selected call target; a member
        // value used as an indirect callback still requires its own binding.
        if (mode == 2)
            assert(!lower_test_checked_graph(*analyzer, *entry, error));
        else
            assert(lower_test_checked_graph(*analyzer, *entry, error));
        member->as.member.checked_binding = binding;
    }
    auto* imported = symbol_table_lookup(analyzer->symbol_table, namespaced ? "middle" : "apply");
    assert(imported);
    auto* module = namespaced ? imported->module : imported->definition_owner;
    assert(module && module->semantic_analyzer);
    auto* dependency = module->semantic_analyzer;
    const bool complete = dependency->analysis_complete;
    dependency->analysis_complete = false;
    assert(!lower_test_checked_graph(*analyzer, *entry, error));
    dependency->analysis_complete = complete;
    semantic_analyzer_reset(analyzer);
    assert(!analyzer->checked_module_program && analyzer->checked_module_edges.empty());
    assert(!lower_test_checked_graph(*analyzer, *entry, error));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    auto view = moved.closure_view();
    char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
    assert(compiled);
    for (int64_t input : {-2, 0, 7}) {
        const VjValue argument{VJ_VALUE_INT, 0, static_cast<uint64_t>(input)};
        VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, 0, 0,
            &argument, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_INT && static_cast<int64_t>(result.payload) == input + 3);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_checked_graph_edge_order_is_not_semantic_order() {
    const char* source =
        "import io from \"std.io\";"
        "import { rightValue } from \"./orderRight.vj\";"
        "import { leftValue } from \"./orderLeft.vj\";"
        "import { order } from \"./orderShared.vj\";"
        "func main() -> int { return order + rightValue + leftValue; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto path = std::filesystem::absolute(
        "tests/module/directSourceGraph/orderEntry.vj").string();
    analyzer->source_path = path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
    assert(entry && analyzer->checked_module_edges.size() >= 3);

    // Package binding and re-export discovery may publish edges in a different
    // order from source imports. Canonical declaration identity, rather than
    // vector position, must keep the graph valid.
    auto& edges = analyzer->checked_module_edges;
    for (size_t left = 0, right = edges.size() - 1; left < right; ++left, --right)
        std::swap(edges[left], edges[right]);

    std::string error;
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) std::fprintf(stderr, "Reordered checked graph: %s\n", error.c_str());
    assert(owner && owner->view().initializer_count >= 3);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_checked_graph_reexport_uses_one_canonical_owner() {
    const char* source =
        "import io from \"std.io\";"
        "import { PublicMarker } from \"./reexportBridge.vj\";"
        "import { order } from \"./orderShared.vj\";"
        "func main() -> int { if order != 3 { io.print(\"FAIL\"); } return 0; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto path = std::filesystem::absolute(
        "tests/module/directSourceGraph/reexportEntry.vj").string();
    analyzer->source_path = path.c_str();
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
    assert(entry);
    std::string error;
    auto graph = vj::semantic::CheckedCompilationGraph::admit(*analyzer, error);
    if (!graph) std::fprintf(stderr, "Re-export graph admission: %s\n", error.c_str());
    assert(graph && graph->nodes().size() >= 4);
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) std::fprintf(stderr, "Re-export graph lowering: %s\n", error.c_str());
    assert(owner);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_owned_type_table_admission() {
    using vj::engine::cpp::CheckedTypeGraph;
    using vj::engine::cpp::CheckedTypeNode;
    std::string error;
    assert(CheckedTypeGraph::admit_owned({}, {}, error));
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode record; record.kind = IR_TYPE_STRUCT;
    record.name = "Record"; record.defining_module = "tests/ownedTables.vj";
    record.has_declaration_offset = true; record.nominal_declaration_id = 1;
    record.children = {0}; record.field_names = {"value"};
    const std::vector<CheckedTypeNode> valid{integer, record, record};
    auto graph = CheckedTypeGraph::admit_owned(valid, {1, 2}, error);
    assert(graph && graph->equivalent(1, 2));
    const auto rejects = [&](std::vector<CheckedTypeNode> nodes, std::vector<uint32_t> roots = {1, 2}) {
        assert(!CheckedTypeGraph::admit_owned(std::move(nodes), std::move(roots), error));
        assert(!error.empty());
    };
    rejects(valid, {3});
    auto bad = valid; bad[0].kind = IR_TYPE_ANY; rejects(bad);
    bad = valid; bad[0].kind = static_cast<IRTypeKind>(31); rejects(bad);
    bad = valid; bad[1].children = {3}; rejects(bad);
    bad = valid; bad[1].nominal_arguments = {3}; rejects(bad);
    bad = valid; bad[0].children = {0}; rejects(bad);
    bad = valid; bad[0].nominal_declaration_id = 1; rejects(bad);
    bad = valid; bad[0].array_fixed_length = true; rejects(bad);
    bad = valid; bad[0].variadic = true; rejects(bad);
    bad = valid; bad[1].nominal_declaration_id = 4; rejects(bad);
    bad = valid; bad[1].has_declaration_offset = false; rejects(bad);
    bad = valid; bad[1].field_names.clear(); rejects(bad);
    bad = valid; bad[1].field_names = {""}; rejects(bad);
    bad = valid; bad[1].children = {0, 0}; bad[1].field_names = {"value", "value"}; rejects(bad);
    bad = valid; bad[0].metadata_kind = 255; rejects(bad);
    bad = valid; bad[0].visibility = 255; rejects(bad);
    bad = valid; bad[2].metadata_kind = VJ_TYPE_STRUCT + 1; rejects(bad);
    bad = valid; bad[2].visibility = VJ_METADATA_PUBLIC; rejects(bad);
    bad = valid; bad[2].name = "Other"; rejects(bad);
    bad = valid; bad[2].defining_module = "tests/other.vj"; rejects(bad);
    bad = valid; bad[2].declaration_offset = 1; rejects(bad);
    bad = valid; CheckedTypeNode boolean; boolean.kind = IR_TYPE_I1;
    bad.push_back(boolean); bad[2].children = {3}; rejects(bad);
    bad = valid; bad[1].nominal_alternative = 0; rejects(bad);
    CheckedTypeNode wrapper; wrapper.kind = IR_TYPE_NULLABLE;
    assert(!CheckedTypeGraph::admit_owned({wrapper}, {0}, error));
    wrapper.children = {0};
    assert(!CheckedTypeGraph::admit_owned({wrapper}, {0}, error));
    wrapper.kind = IR_TYPE_UNION;
    assert(!CheckedTypeGraph::admit_owned({wrapper}, {0}, error));
    wrapper.kind = IR_TYPE_ARRAY;
    assert(CheckedTypeGraph::admit_owned({wrapper}, {0}, error));
    CheckedTypeNode function; function.kind = IR_TYPE_FUNCTION;
    assert(!CheckedTypeGraph::admit_owned({function}, {0}, error));
    bad = valid; bad[2].nominal_declaration_id = 2;
    auto distinct = CheckedTypeGraph::admit_owned(std::move(bad), {1, 2}, error);
    assert(distinct && !distinct->equivalent(1, 2));
    // Two applications of one enum declaration own different payload types.
    // Payloads precede their parents to exercise order-independent admission.
    CheckedTypeNode payload = record;
    payload.name = "Choice.Value"; payload.nominal_alternative = 0;
    payload.nominal_arguments = {0};
    CheckedTypeNode bool_payload = payload;
    bool_payload.children = {1}; bool_payload.nominal_arguments = {1};
    CheckedTypeNode enumeration = record;
    enumeration.name = "Choice"; enumeration.is_variant = true;
    enumeration.field_names = {"Value"}; enumeration.variant_tags = {0};
    enumeration.children = {2}; enumeration.nominal_arguments = {0};
    CheckedTypeNode bool_enum = enumeration;
    bool_enum.children = {3}; bool_enum.nominal_arguments = {1};
    const std::vector<CheckedTypeNode> specialized{
        integer, boolean, payload, bool_payload, enumeration, bool_enum};
    auto generic = CheckedTypeGraph::admit_owned(specialized, {4, 5}, error);
    assert(generic && !generic->equivalent(2, 3) && !generic->equivalent(4, 5));
    auto rebuilt = CheckedTypeGraph::admit_owned(
        {generic->nodes().begin(), generic->nodes().end()},
        {generic->roots().begin(), generic->roots().end()}, error);
    assert(rebuilt);
    for (uint32_t index = 0; index < specialized.size(); ++index)
        assert(generic->identity(index) == rebuilt->identity(index));
    bad = specialized; bad[5].children = {2}; rejects(bad, {4, 5});
    bad = specialized; bad[3].nominal_arguments = {2}; rejects(bad, {4, 5});
    using vj::engine::cpp::CheckedTypeGraphCodec;
    CheckedTypeGraphCodec::Limits limits;
    auto encoded = CheckedTypeGraphCodec::encode(*generic, limits, error);
    assert(encoded);
    auto decoded = CheckedTypeGraphCodec::decode(*encoded, limits, error);
    assert(decoded);
    auto repeated_bytes = CheckedTypeGraphCodec::encode(*decoded, limits, error);
    assert(repeated_bytes && *encoded == *repeated_bytes);
    for (uint32_t index = 0; index < specialized.size(); ++index)
        assert(decoded->identity(index) == generic->identity(index));
    for (size_t cut = 0; cut < encoded->size(); ++cut)
        assert(!CheckedTypeGraphCodec::decode(std::span(*encoded).first(cut), limits, error));
    const auto rejects_bytes = [&](std::vector<uint8_t> bytes) {
        assert(!CheckedTypeGraphCodec::decode(bytes, limits, error));
        assert(!error.empty());
    };
    auto damaged = *encoded; damaged[0] ^= 1; rejects_bytes(damaged);
    damaged = *encoded; damaged[4] = 2; rejects_bytes(damaged);
    damaged = *encoded; damaged[16] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[20] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[21] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[22] = 16; rejects_bytes(damaged);
    damaged = *encoded; damaged[23] = 1; rejects_bytes(damaged);
    damaged = *encoded; damaged[8] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[48] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[56] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged[damaged.size() - 4] = 255; rejects_bytes(damaged);
    damaged = *encoded; damaged.push_back(0); rejects_bytes(damaged);
    auto bounded = limits; bounded.bytes = encoded->size() - 1;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    assert(!CheckedTypeGraphCodec::encode(*generic, bounded, error));
    bounded = limits; bounded.nodes = 5;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    bounded = limits; bounded.roots = 1;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    bounded = limits; bounded.edges = 1;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    bounded = limits; bounded.names = 1;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    bounded = limits; bounded.string_bytes = 1;
    assert(!CheckedTypeGraphCodec::decode(*encoded, bounded, error));
    auto empty = CheckedTypeGraph::admit_owned({}, {}, error);
    auto empty_bytes = CheckedTypeGraphCodec::encode(*empty, limits, error);
    assert(empty_bytes && empty_bytes->size() == 16);
    assert(CheckedTypeGraphCodec::decode(*empty_bytes, limits, error));
    wrapper.kind = IR_TYPE_ARRAY; wrapper.children = {0};
    auto recursive = CheckedTypeGraph::admit_owned({wrapper}, {0}, error);
    auto recursive_bytes = CheckedTypeGraphCodec::encode(*recursive, limits, error);
    auto recursive_copy = CheckedTypeGraphCodec::decode(*recursive_bytes, limits, error);
    assert(recursive_copy && recursive_copy->nodes()[0].children[0] == 0);
    bad = specialized; bad[4].variant_tags = {INT64_MIN}; bad[5].variant_tags = {INT64_MIN};
    auto signed_tags = CheckedTypeGraph::admit_owned(bad, {4, 5}, error);
    auto tag_bytes = CheckedTypeGraphCodec::encode(*signed_tags, limits, error);
    auto tag_copy = CheckedTypeGraphCodec::decode(*tag_bytes, limits, error);
    assert(tag_copy && tag_copy->nodes()[4].variant_tags[0] == INT64_MIN);

}


static void test_direct_source_type_graph() {
    using vj::engine::cpp::CheckedTypeGraph;
    std::optional<CheckedTypeGraph> graph;
    std::unordered_map<const Type*, uint32_t> ids;
    uint32_t recursive_id = 0;
    {
        Type integer{}; integer.kind = TYPE_INT;
        Type second_integer{}; second_integer.kind = TYPE_INT;
        Type object{}; object.kind = TYPE_OBJECT;
        Type boolean{}; boolean.kind = TYPE_BOOL;
        Type array{}; array.kind = TYPE_ARRAY; array.as.array = {&integer, -1};
        Type equal_array{}; equal_array.kind = TYPE_ARRAY; equal_array.as.array = {&second_integer, -1};
        Type alias{}; alias.kind = TYPE_ALIAS; alias.as.alias.is_resolved = true;
        Type sum{}; sum.kind = TYPE_UNION;
        Type recursive_array{}; recursive_array.kind = TYPE_ARRAY; recursive_array.as.array = {&alias, -1};
        Type* alternatives[]{&boolean, &recursive_array};
        sum.as.union_type.variants = alternatives; sum.as.union_type.variant_count = 2;
        alias.as.alias.aliased_type = &sum;
        const Type* roots[]{&array, &equal_array, &alias, &object};
        std::string error;
        graph = CheckedTypeGraph::capture_source(roots, error, &ids);
        assert(graph && graph->equivalent(ids.at(&array), ids.at(&equal_array)));
        assert(graph->nodes()[ids.at(&object)].kind == IR_TYPE_ANY);
        recursive_id = ids.at(&alias);
        const auto array_id = graph->nodes()[recursive_id].children[1];
        assert(graph->nodes()[array_id].children[0] == recursive_id);
        Type cycle{}; cycle.kind = TYPE_ALIAS; cycle.as.alias.is_resolved = true;
        cycle.as.alias.aliased_type = &cycle;
        const Type* bad[]{&cycle};
        assert(!CheckedTypeGraph::capture_source(bad, error));
        Type malformed_alias{}; malformed_alias.kind = TYPE_ALIAS;
        malformed_alias.as.alias.is_resolved = true;
        malformed_alias.as.alias.aliased_type =
            reinterpret_cast<Type*>(static_cast<std::uintptr_t>(1));
        const Type* malformed[]{&malformed_alias};
        assert(!CheckedTypeGraph::capture_source(malformed, error));
        assert(error == "source type graph contains an invalid alias or variable edge");
    }
    assert(graph->nodes()[recursive_id].kind == IR_TYPE_UNION);
    // Declaration IDs and equivalence remain owned after source owners retire.
    std::optional<CheckedTypeGraph> nominal_graph;
    uint32_t first_nominal = 0, alias_nominal = 0, distinct_nominal = 0;
    {
        ASTDecl first_declaration{}, second_declaration{};
        Type integer{}; integer.kind = TYPE_INT;
        TypeField field{}; field.name = "value"; field.name_length = 5; field.type = &integer;
        Type first{}; first.kind = TYPE_STRUCT;
        first.as.structure.name = "Record"; first.as.structure.name_length = 6;
        first.as.structure.defining_module_path = "tests/ownedNominal.vj";
        first.as.structure.has_declaration_offset = true;
        first.as.structure.definition_declaration = &first_declaration;
        first.as.structure.fields = &field; first.as.structure.field_count = 1;
        Type alias = first;
        Type distinct = first;
        distinct.as.structure.definition_declaration = &second_declaration;
        const Type* nominal_roots[]{&first, &alias, &distinct};
        std::string nominal_error;
        nominal_graph = CheckedTypeGraph::capture_source(nominal_roots, nominal_error, &ids);
        assert(nominal_graph);
        first_nominal = ids.at(&first); alias_nominal = ids.at(&alias);
        distinct_nominal = ids.at(&distinct);
        assert(nominal_graph->equivalent(first_nominal, alias_nominal));
        assert(!nominal_graph->equivalent(first_nominal, distinct_nominal));
    }
    const auto nominal_nodes = nominal_graph->nodes();
    assert(nominal_nodes[first_nominal].nominal_declaration_id != 0);
    assert(nominal_nodes[first_nominal].nominal_declaration_id ==
        nominal_nodes[alias_nominal].nominal_declaration_id);
    assert(nominal_nodes[first_nominal].nominal_declaration_id !=
        nominal_nodes[distinct_nominal].nominal_declaration_id);
    assert(nominal_nodes[first_nominal].nominal_alternative == UINT32_MAX);
    assert(nominal_graph->equivalent(first_nominal, alias_nominal));
    assert(!nominal_graph->equivalent(first_nominal, distinct_nominal));
    std::string rebuild_error;
    auto rebuilt_nominals = CheckedTypeGraph::admit_owned(
        {nominal_graph->nodes().begin(), nominal_graph->nodes().end()},
        {nominal_graph->roots().begin(), nominal_graph->roots().end()}, rebuild_error);
    assert(rebuilt_nominals);
    for (uint32_t index = 0; index < nominal_nodes.size(); ++index)
        assert(rebuilt_nominals->identity(index) == nominal_graph->identity(index));
    // Bind layouts directly from checked source records and arrays, without IR objects.
    Type integer{}; integer.kind = TYPE_INT;
    Type record{}; record.kind = TYPE_STRUCT;
    TypeField fields[1]{}; fields[0].name = "value"; fields[0].name_length = 5; fields[0].type = &integer;
    record.as.structure.name = "Record"; record.as.structure.name_length = 6;
    record.as.structure.defining_module_path = "tests/sourceGraph.vj";
    record.as.structure.has_declaration_offset = true;
    ASTDecl record_declaration{};
    record.as.structure.definition_declaration = &record_declaration;
    record.as.structure.fields = fields; record.as.structure.field_count = 1;
    Type array{}; array.kind = TYPE_ARRAY; array.as.array = {&record, -1};
    const Type* roots[]{&record, &array};
    std::string error;
    auto aggregates = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(aggregates);
    vj::engine::cpp::ValueStore values;
    auto layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*aggregates, values, error);
    assert(layouts && layouts->layout(ids.at(&record), values) && layouts->layout(ids.at(&array), values));
    ASTEnumDecl enumeration{};
    record.as.structure.enum_declaration = &enumeration;
    error.clear();
    assert(!CheckedTypeGraph::capture_source(roots, error));
    assert(error.rfind("source enum has incomplete alternative metadata: ", 0) == 0);
    ASTEnumVariant alternatives[2]{};
    alternatives[0].name = "First"; alternatives[0].name_length = 5;
    alternatives[1].name = "Second"; alternatives[1].name_length = 6;
    enumeration.variants = alternatives; enumeration.variant_count = 2;
    auto variants = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(variants);
    const auto& variant = variants->nodes()[ids.at(&record)];
    assert(variant.is_variant && variant.variant_tags == std::vector<int64_t>({0, 1}));
    assert(variant.field_names == std::vector<std::string>({"First", "Second"}));
    auto variant_layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*variants, values, error);
    assert(variant_layouts && variant_layouts->layout(ids.at(&record), values));
    alternatives[1].has_data = true;
    assert(!CheckedTypeGraph::capture_source(roots, error));
    assert(error == "source enum payload requires checked semantic type metadata");
    Type constructor{}; constructor.kind = TYPE_FUNCTION;
    Type* payload_types[]{&integer};
    constructor.as.function.param_types = payload_types;
    constructor.as.function.param_count = 1;
    constructor.as.function.return_type = &record;
    Type* constructors[]{&record, &constructor};
    record.as.structure.checked_enum_constructors = constructors;
    record.as.structure.checked_enum_constructor_count = 2;
    alternatives[1].tuple_type_count = 1;
    auto payload_variants = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(payload_variants);
    const auto& payload_node = payload_variants->nodes()[ids.at(&record)];
    assert(payload_variants->nodes()[payload_node.children[1]].kind == IR_TYPE_I64);
    auto payload_layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*payload_variants, values, error);
    assert(payload_layouts && payload_layouts->layout(ids.at(&record), values));
    constructor.as.function.return_type = &integer;
    assert(!CheckedTypeGraph::capture_source(roots, error));
    constructor.as.function.return_type = &record;
    constructor.as.function.is_variadic = true;
    assert(!CheckedTypeGraph::capture_source(roots, error));
    constructor.as.function.is_variadic = false;
    alternatives[1].tuple_type_count = 0;
    assert(!CheckedTypeGraph::capture_source(roots, error));
    Type* compound_types[]{&integer, &array};
    constructor.as.function.param_types = compound_types;
    constructor.as.function.param_count = 2;
    alternatives[1].tuple_type_count = 2;
    auto compound = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(compound);
    const auto& compound_enum = compound->nodes()[ids.at(&record)];
    const auto& compound_record = compound->nodes()[compound_enum.children[1]];
    assert(compound_record.kind == IR_TYPE_STRUCT && compound_record.children.size() == 2);
    assert(compound_record.field_names == std::vector<std::string>({"0", "1"}));
    assert(compound_enum.nominal_declaration_id != 0);
    assert(compound_record.nominal_declaration_id == compound_enum.nominal_declaration_id);
    assert(compound_enum.nominal_alternative == UINT32_MAX);
    assert(compound_record.nominal_alternative == 1);
    auto rebuilt_compound = CheckedTypeGraph::admit_owned(
        {compound->nodes().begin(), compound->nodes().end()},
        {compound->roots().begin(), compound->roots().end()}, rebuild_error);
    assert(rebuilt_compound);
    for (uint32_t index = 0; index < compound->nodes().size(); ++index)
        assert(rebuilt_compound->identity(index) == compound->identity(index));
    std::vector<vj::engine::cpp::CheckedTypeNode> bad_payload(
        compound->nodes().begin(), compound->nodes().end());
    bad_payload[compound_enum.children[1]].nominal_alternative = 0;
    assert(!CheckedTypeGraph::admit_owned(std::move(bad_payload),
        {compound->roots().begin(), compound->roots().end()}, rebuild_error));
    auto compound_layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*compound, values, error);
    assert(compound_layouts && compound_layouts->layout(compound_enum.children[1], values));
    ASTStructFieldDecl named_fields[2]{};
    named_fields[0].name = "number"; named_fields[0].name_length = 6;
    named_fields[1].name = "items"; named_fields[1].name_length = 5;
    alternatives[1].is_struct_variant = true;
    alternatives[1].tuple_type_count = 0;
    alternatives[1].fields = named_fields; alternatives[1].field_count = 2;
    auto named = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(named);
    const auto& named_enum = named->nodes()[ids.at(&record)];
    assert(named->nodes()[named_enum.children[1]].field_names == std::vector<std::string>({"number", "items"}));
    auto named_layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*named, values, error);
    assert(named_layouts && named_layouts->layout(named_enum.children[1], values));
}

static void test_applied_generic_enum_source_graph() {
    using namespace vj::engine::cpp;
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));

    TypeParam parameters[]{{"T", 1, nullptr, nullptr, 0}};
    ASTTypeParam ast_parameters[]{{"T", 1, nullptr, nullptr}};
    ASTEnumVariant variants[2]{};
    variants[0].name = "Empty";
    variants[0].name_length = 5;
    variants[1].name = "Value";
    variants[1].name_length = 5;
    variants[1].has_data = true;
    variants[1].tuple_type_count = 1;
    ASTEnumDecl enum_declaration{"GenericResult", 13, ast_parameters, 1, variants, 2};
    ASTDecl owner_declaration{};
    owner_declaration.type = ASTDeclType::DECL_ENUM;
    owner_declaration.location.offset = 37;
    owner_declaration.as.enum_decl = enum_declaration;

    Type* generic = type_struct_generic(&types, "GenericResult", 13, nullptr, 0,
                                        parameters, 1);
    assert(generic);
    assert(vj::semantic::type_struct_set_defining_module(
        &types, generic, "tests/genericResult.vj"));
    assert(vj::semantic::type_struct_set_declaration_offset(&types, generic, 37));
    assert(vj::semantic::type_struct_set_definition_declaration(
        generic, &owner_declaration));
    generic->as.structure.enum_declaration = &enum_declaration;

    Type* payload_variable = type_var_new(&types, "T");
    Type* generic_payloads[]{payload_variable};
    Type* generic_constructor = type_function_generic(
        &types, parameters, 1, generic_payloads, 1, generic, false);
    assert(generic_constructor);
    Type* constructor_variables[]{payload_variable};
    assert(vj::semantic::bind_function_parameter_variables(
        types, *generic_constructor, constructor_variables));
    Type* generic_constructors[]{generic, generic_constructor};
    generic->as.structure.checked_enum_constructors = generic_constructors;
    generic->as.structure.checked_enum_constructor_count = 2;

    Type* arguments[]{type_string(&types)};
    Type* applied = type_instantiate(&types, generic, arguments, 1);
    assert(applied && applied != types.type_error);
    assert(applied->as.structure.applied_arg_count == 1 &&
           applied->as.structure.applied_args[0] == arguments[0]);
    assert(applied->as.structure.checked_enum_constructor_count == 2);
    const Type* applied_constructor = applied->as.structure.checked_enum_constructors[1];
    assert(applied_constructor && applied_constructor->kind == TYPE_FUNCTION);
    assert(applied_constructor->as.function.type_param_count == 0);
    assert(applied_constructor->as.function.param_count == 1);
    assert(applied_constructor->as.function.param_types[0] == arguments[0]);
    assert(applied_constructor->as.function.return_type == applied);

    const Type* roots[]{applied};
    std::unordered_map<const Type*, uint32_t> ids;
    std::string error;
    auto graph = CheckedTypeGraph::capture_source(roots, error, &ids);
    assert(graph && error.empty());
    const auto& enum_node = graph->nodes()[ids.at(applied)];
    assert(enum_node.is_variant && enum_node.nominal_arguments.size() == 1);
    assert(graph->nodes()[enum_node.nominal_arguments[0]].kind == IR_TYPE_STRING);
    assert(enum_node.children.size() == 2 && enum_node.variant_tags ==
        std::vector<int64_t>({0, 1}));
    assert(graph->nodes()[enum_node.children[1]].kind == IR_TYPE_STRING);

    const Type* incomplete_roots[]{generic};
    assert(!CheckedTypeGraph::capture_source(incomplete_roots, error));
    assert(error == "source enum has incomplete alternative metadata: GenericResult declaration_params=1 record_params=1 applied_args=0 variants=2 variants_present=true");
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_complete_record_construction() {
    const char* source =
        "struct Record { first: int; second: int; third: int; fourth: int; fifth: int; }"
        "func mark(value: int) -> int { return value; }"
        "func main() -> int { let value = Record { fifth: mark(5), first: mark(1),"
        " fourth: mark(4), second: mark(2), third: mark(3) }; return value.first; }";
    auto* arena = arena_create(4096);
    assert(arena);
    TypeContext types{};
    assert(type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/fixtures/cppRecordConstruction.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("record-construction");
    assert(builder);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    const IRInstruction* construction = nullptr;
    const int source_order[]{5, 1, 4, 2, 3};
    std::size_t calls = 0;
    for (auto* function = module->first_function; function; function = function->next) {
        if (std::string_view(function->name) != "main") continue;
        for (auto* block = function->first_block; block; block = block->next) {
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next) {
                assert(instruction->opcode != IR_STRUCT_NEW && instruction->opcode != IR_STRUCT_SET);
                if (instruction->opcode == IR_CALL) {
                    assert(calls < 5 && !construction);
                    assert(instruction->call.arg_count == 1);
                    assert(instruction->call.args[0]->constant.i == source_order[calls++]);
                }
                if (instruction->opcode == IR_RECORD_INIT) {
                    assert(!construction && calls == 5);
                    construction = instruction;
                }
            }
        }
    }
    assert(construction && construction->operand_count == 5);
    assert(construction->operands != construction->operands_inline);
    assert(construction->result->reg.def == construction);
    assert(vj::IRInstructionView(construction).opcode_sv() == "record.init");
    assert(ir_has_side_effects(const_cast<IRInstruction*>(construction)));
    for (std::size_t index = 0; index < 5; ++index) {
        const auto* field = construction->operands[index];
        assert(field->kind == IR_VALUE_REGISTER && field->reg.def->opcode == IR_CALL);
        assert(field->reg.def->call.args[0]->constant.i == static_cast<std::int64_t>(index + 1));
    }
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    // Inject a compiler-stage expression failure after checking, to ensure a
    // failed field cannot be replaced by undef while clearing the error.
    ASTDecl* main_decl = nullptr;
    for (std::size_t index = 0; index < program->decl_count; ++index) {
        auto* declaration = program->declarations[index];
        if (declaration->type == DECL_FUNCTION &&
            std::string_view(declaration->as.func.name, declaration->as.func.name_length) == "main")
            main_decl = declaration;
    }
    assert(main_decl);
    auto* literal = main_decl->as.func.body->as.block.statements[0]
        ->as.decl_stmt.decl->as.var.initializer;
    assert(literal->type == EXPR_STRUCT);
    auto* failed_field = literal->as.struct_lit.fields[0].value;
    failed_field->type = EXPR_IDENTIFIER;
    failed_field->as.identifier.name = "missingFieldValue";
    failed_field->as.identifier.length = 17;
    auto* failing_builder = ir_builder_create("record-field-failure");
    assert(!ir_builder_build_program(failing_builder, program,
        analyzer->symbol_table, analyzer->module_loader));
    assert(ir_builder_has_error(failing_builder));
    auto* failed_module = ir_builder_get_module(failing_builder);
    ir_builder_destroy(failing_builder);
    ir_module_destroy(failed_module);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void test_wide_record_construction() {
    std::string source = "struct WideRecord {";
    for (int index = 0; index < 300; ++index)
        source += "field" + std::to_string(index) + ": int;";
    source += "} func main() -> int { let value = WideRecord {";
    for (int index = 0; index < 300; ++index) {
        if (index) source += ",";
        source += "field" + std::to_string(index) + ":" + std::to_string(index);
    }
    source += "}; return value.field299; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source.c_str(), arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    analyzer->source_path = "tests/ir/wideRecord.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("wide-record");
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    bool found = false;
    for (auto* function = module->first_function; function; function = function->next) {
        for (auto* block = function->first_block; block; block = block->next) {
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next) {
                if (instruction->opcode != IR_RECORD_INIT) continue;
                assert(!found && instruction->operand_count == 300 && instruction->operand_capacity == 300);
                for (std::size_t index = 0; index < 300; ++index)
                    assert(instruction->operands[index]->constant.i == static_cast<std::int64_t>(index));
                found = true;
            }
        }
    }
    assert(found);
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void test_complete_array_construction() {
    const std::string source =
        "struct Header { name: string; } struct Response { headers: [Header]; }"
        "func fixedEcho(value: [int; 2]) -> [int; 2] { return value; }"
        "func emptyEcho(value: [int; 0]) -> [int; 0] { return value; }"
        "func mark(value: int) -> int { return value; }"
        "func main() -> int { let values = [mark(5), mark(1), mark(4), mark(2), mark(3)];"
        " let empty: [string] = []; let response = Response { headers: [] }; let fixed: [int; 0] = []; return values[0]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source.c_str(), arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    analyzer->source_path = "tests/ir/completeArray.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("complete-array");
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    const int expected[]{5, 1, 4, 2, 3};
    std::size_t calls = 0, arrays = 0, fixed_signatures = 0;
    for (auto* function = module->first_function; function; function = function->next) {
        const std::string_view name(function->name);
        if (name == "fixedEcho" || name == "emptyEcho") {
            ++fixed_signatures;
            const auto expected = name == "fixedEcho" ? 2U : 0U;
            const auto* signature = function->type;
            assert(signature->function.param_count == 1);
            const auto* parameter = signature->function.param_types[0];
            const auto* result = signature->function.return_type;
            assert(parameter->kind == IR_TYPE_ARRAY && result->kind == IR_TYPE_ARRAY);
            assert(parameter->array.fixed_length && result->array.fixed_length);
            assert(parameter->array.length == expected && result->array.length == expected);
        }
        if (name != "main") continue;
        for (auto* block = function->first_block; block; block = block->next) {
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next) {
                assert(instruction->opcode != IR_ARRAY_NEW && instruction->opcode != IR_ARRAY_SET);
                if (instruction->opcode == IR_CALL) {
                    assert(calls < 5 && arrays == 0);
                    assert(instruction->call.args[0]->constant.i == expected[calls++]);
                }
                if (instruction->opcode != IR_ARRAY_INIT) continue;
                ++arrays;
                assert(calls == 5 && instruction->result->reg.def == instruction);
                assert(instruction->type->kind == IR_TYPE_ARRAY);
                assert(ir_has_side_effects(instruction));
                assert(vj::IRInstructionView(instruction).opcode_sv() == "array.init");
                if (arrays == 1) {
                    assert(instruction->operand_count == 5 && instruction->operand_capacity == 5);
                    assert(instruction->operands != instruction->operands_inline);
                    assert(instruction->type->array.element_type->kind == IR_TYPE_I64);
                    for (std::size_t index = 0; index < 5; ++index)
                        assert(instruction->operands[index]->reg.def->call.args[0]->constant.i == expected[index]);
                } else {
                    assert(arrays <= 4 && instruction->operand_count == 0);
                    assert(instruction->type->array.element_type->kind ==
                        (arrays == 2 ? IR_TYPE_STRING : arrays == 3 ? IR_TYPE_STRUCT : IR_TYPE_I64));
                    assert(instruction->type->array.fixed_length == (arrays == 4));
                    if (arrays == 4) assert(instruction->type->array.length == 0);
                }
            }
        }
    }
    assert(arrays == 4 && calls == 5 && fixed_signatures == 2);
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    ASTDecl* main_decl = nullptr;
    for (std::size_t index = 0; index < program->decl_count; ++index) {
        auto* declaration = program->declarations[index];
        if (declaration->type == DECL_FUNCTION &&
            std::string_view(declaration->as.func.name, declaration->as.func.name_length) == "main")
            main_decl = declaration;
    }
    assert(main_decl);
    auto* literal = main_decl->as.func.body->as.block.statements[0]
        ->as.decl_stmt.decl->as.var.initializer;
    assert(literal->type == EXPR_ARRAY);
    auto* failed_element = literal->as.array.elements[2];
    failed_element->type = EXPR_IDENTIFIER;
    failed_element->as.identifier.name = "missingArrayValue";
    failed_element->as.identifier.length = 17;
    auto* failing_builder = ir_builder_create("array-element-failure");
    assert(!ir_builder_build_program(failing_builder, program,
        analyzer->symbol_table, analyzer->module_loader));
    assert(ir_builder_has_error(failing_builder));
    auto* failed_module = ir_builder_get_module(failing_builder);
    for (auto* function = failed_module->first_function; function; function = function->next)
        for (auto* block = function->first_block; block; block = block->next)
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next)
                assert(instruction->opcode != IR_ARRAY_INIT);
    ir_builder_destroy(failing_builder);
    ir_module_destroy(failed_module);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void test_wide_array_construction() {
    std::string source = "func main() -> int { let values = [";
    for (int index = 0; index < 300; ++index) {
        if (index) source += ",";
        source += std::to_string(index);
    }
    source += "]; return values[299]; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source.c_str(), arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    analyzer->source_path = "tests/ir/wideArray.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("wide-array");
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    std::size_t constructions = 0;
    for (auto* function = module->first_function; function; function = function->next)
        for (auto* block = function->first_block; block; block = block->next)
            for (auto* instruction = block->first_inst; instruction; instruction = instruction->next) {
                if (instruction->opcode != IR_ARRAY_INIT) continue;
                ++constructions;
                assert(instruction->operand_count == 300 && instruction->operand_capacity == 300);
                assert(instruction->operands != instruction->operands_inline);
                for (std::size_t index = 0; index < 300; ++index)
                    assert(instruction->operands[index]->constant.i == static_cast<std::int64_t>(index));
            }
    assert(constructions == 1);
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void test_checked_task_signatures() {
    const char* source =
        "func pass(pending: Task<int>) -> Task<int> { return pending; }"
        "func nested(pending: Task<Task<string>>) -> Task<Task<string>> { return pending; }"
        "async func consume(pending: Task<int>) -> int { return await pending; }"
        "async func consumeNested(pending: Task<Task<string>>) -> string {"
        " let child = await pending; return await child; }"
        "async func consumeVoid(pending: Task<void>) -> void { await pending; }"
        "async func produce() -> int { return 42; }"
        "async func produceNested(pending: Task<int>) -> Task<int> { return pending; }"
        "func main() -> int { return 42; }";
    auto* arena = arena_create(4096);
    TypeContext types{};
    assert(arena && type_context_init(&types, arena));
    bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error);
    assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/ir/taskSignature.vj";
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, ast));
    auto* builder = ir_builder_create("task-signature");
    assert(builder && ir_builder_build_program(builder, ast, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    std::size_t found = 0, awaits = 0, producers = 0;
    for (const auto* function = module->first_function; function; function = function->next) {
        const auto name = std::string_view(function->name);
        if (name == "produce" || name == "produceNested") {
            ++producers;
            assert(function->is_async && !function->has_await_points);
            const auto* callable = function->type->function.return_type;
            assert(callable->kind == IR_TYPE_TASK);
            const auto* completion = ir_function_completion_type(function);
            assert(completion == callable->task_result);
            if (name == "produce") assert(completion->kind == IR_TYPE_I64);
            else assert(completion->kind == IR_TYPE_TASK && completion->task_result->kind == IR_TYPE_I64);
            bool returned = false;
            for (auto* block = function->first_block; block; block = block->next) {
                for (auto* inst = block->first_inst; inst; inst = inst->next) {
                    if (inst->opcode != IR_RET) continue;
                    assert(inst->operand_count == 1 && inst->operands[0]->type->kind == completion->kind);
                    returned = true;
                }
            }
            assert(returned);
        }
        if (name == "consume" || name == "consumeNested" || name == "consumeVoid") {
            assert(function->is_async && function->has_await_points);
            const auto* callable = function->type->function.return_type;
            assert(callable && callable->kind == IR_TYPE_TASK);
            const auto* completion = ir_function_completion_type(function);
            assert(completion == callable->task_result);
            assert(completion->kind == (name == "consume" ? IR_TYPE_I64 :
                name == "consumeVoid" ? IR_TYPE_VOID : IR_TYPE_STRING));
            std::size_t count = 0;
            for (auto* block = function->first_block; block; block = block->next) {
                for (auto* inst = block->first_inst; inst; inst = inst->next) {
                    if (inst->opcode != IR_AWAIT) continue;
                    ++count;
                    ++awaits;
                    assert(inst->operand_count == 1 && inst->operands[0]->type->kind == IR_TYPE_TASK);
                    assert(inst->type == inst->operands[0]->type->task_result);
                    if (name == "consumeVoid") {
                        assert(inst->type->kind == IR_TYPE_VOID && !inst->result);
                    } else {
                        assert(inst->result && inst->result->type == inst->type && inst->result->reg.def == inst);
                    }
                    assert(ir_has_side_effects(const_cast<IRInstruction*>(inst)));
                    assert(vj::IRInstructionView(inst).has_side_effects());
                    assert(vj::IRInstructionView(inst).opcode_sv() == "await");
                    if (name == "consume") assert(inst->type->kind == IR_TYPE_I64);
                    else if (name == "consumeNested")
                        assert(inst->type->kind == (count == 1 ? IR_TYPE_TASK : IR_TYPE_STRING));
                }
            }
            assert(count == (name == "consumeNested" ? 2U : 1U));
        }
        if (name != "pass" && name != "nested") continue;
        ++found;
        assert(function->param_count == 1 && function->params[0]->type->kind == IR_TYPE_TASK);
        const auto* result = function->type->function.return_type;
        assert(result->kind == IR_TYPE_TASK);
        if (name == "pass") {
            assert(result->task_result->kind == IR_TYPE_I64);
            assert(function->params[0]->type->task_result->kind == IR_TYPE_I64);
        } else {
            assert(result->task_result->kind == IR_TYPE_TASK);
            assert(result->task_result->task_result->kind == IR_TYPE_STRING);
            assert(function->params[0]->type->task_result->task_result->kind == IR_TYPE_STRING);
        }
        assert(vj::ir_typekind_sv(vj::IRTypeKindEnum::Task) == "task");
    }
    assert(found == 2 && awaits == 4 && producers == 2);
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_checked_binary_signatures() {
    auto* arena = arena_create(4096);
    assert(arena);
    TypeContext types{};
    assert(type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(
        "func identity(value: Bytes) -> Bytes { return value; }"
        "async func asyncIdentity(value: Bytes) -> Bytes { return value; }"
        "async func awaitIdentity(value: Bytes) -> Bytes { return await asyncIdentity(value); }"
        "func main() -> int { return 42; }", arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    analyzer->source_path = "tests/fixtures/cppBytesStaticTypes.vj";
    semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("binary-signatures");
    assert(builder && ir_builder_build_program(
        builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    unsigned checked = 0;
    for (auto* function = module->first_function; function; function = function->next) {
        const auto name = std::string_view(function->name);
        if (name == "identity" || name == "asyncIdentity" || name == "awaitIdentity") {
            assert(function->param_count == 1 && function->params[0]->type->kind == IR_TYPE_BYTES);
            const auto* result = function->type->function.return_type;
            if (name != "identity") {
                assert(result->kind == IR_TYPE_TASK);
                result = result->task_result;
            }
            assert(result->kind == IR_TYPE_BYTES);
            ++checked;
        }
    }
    assert(checked == 3);
    ir_builder_destroy(builder);
    ir_module_destroy(module);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_coalesce_array_literal_context() {
    const char* source = "func choose(rows: [[int]]?) -> [[int]] {"
        " let selected = rows ?? []; return selected; } func main() -> int { return 42; }";
    auto* arena = arena_create(4096); assert(arena);
    TypeContext types{}; assert(type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(source, arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/fixtures/cppArrayCoalesce.vj";
    semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* builder = ir_builder_create("array-coalesce-context"); assert(builder);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* module = ir_builder_get_module(builder);
    unsigned arrays = 0;
    for (const auto* function = module->first_function; function; function = function->next)
        for (const auto* block = function->first_block; block; block = block->next)
            for (const auto* instruction = block->first_inst; instruction; instruction = instruction->next)
                if (instruction->opcode == IR_ARRAY_INIT) {
                    const auto* array = instruction->type;
                    assert(array && array->kind == IR_TYPE_ARRAY);
                    assert(array->array.element_type && array->array.element_type->kind == IR_TYPE_ARRAY);
                    assert(array->array.element_type->array.element_type->kind == IR_TYPE_I64);
                    ++arrays;
                }
    assert(arrays == 1);
    ir_builder_destroy(builder); ir_module_destroy(module);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

static void test_host_publication_precedes_global_initializers() {
    const char* sources[]{
        "let value: string = _vjEnvironmentGet(\"PATH\"); func main() -> int { return 42; }",
        "let getter: func(string) -> string = (name: string) => _vjEnvironmentGet(name);"
        "func main() -> int { return 42; }",
        "let getter = (name: string) => _vjEnvironmentGet(name);"
        "func main() -> int { return 42; }",
    };
    for (const char* source : sources) {
        auto* arena = arena_create(4096);
        assert(arena);
        TypeContext types{};
        assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(source, arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
        assert(analyzer);
        // Exercise the standard module owner without running host I/O. The
        // source-context package resolver requires a real enclosing directory.
        const auto source_path = std::filesystem::absolute("engine/vj/rust/std/env.vj").string();
        analyzer->source_path = source_path.c_str();
        assert(semantic_register_builtins(analyzer));
        assert(!symbol_table_lookup(analyzer->symbol_table, "_vjEnvironmentGet"));
        assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, program));
        const auto* host = symbol_table_lookup(analyzer->symbol_table, "_vjEnvironmentGet");
        assert(host && host->compiler_host_identity ==
            static_cast<std::uint32_t>(VJCompilerHostIdentity::EnvironmentGet));
        const auto* global = symbol_table_lookup(analyzer->symbol_table,
            std::string_view(source).starts_with("let value") ? "value" : "getter");
        assert(global && global->type);
        assert(global->type->kind == (std::string_view(source).starts_with("let value")
            ? TYPE_STRING : TYPE_FUNCTION));
        semantic_analyzer_destroy(analyzer);
        type_context_destroy(&types);
        arena_destroy(arena);
    }
}

static void test_http_host_type_resolution() {
    auto* arena = arena_create(4096);
    assert(arena);
    TypeContext types{};
    assert(type_context_init(&types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    assert(analyzer);
    const auto source_path = std::filesystem::absolute("tests/fixtures/cppHttpProtocolTypes.vj").string();
    analyzer->source_path = source_path.c_str();
    assert(semantic_register_builtins(analyzer));
    assert(semantic_prepare_source_context(analyzer));
    using H = VJCompilerHostType;
    const auto nominal = [&](H identity) {
        return vj::semantic::resolve_compiler_host_nominal_type(
            static_cast<VJModuleLoader*>(analyzer->module_loader), identity);
    };
    // Nominal resolution never triggers a source load before declaration readiness.
    assert(!nominal(H::HttpRequest));
    assert(!symbol_table_lookup(analyzer->symbol_table, "_vjHttpServe"));
    assert(!symbol_table_lookup(analyzer->symbol_table, "_vjHttpRateLimitConsume"));
    bool parse_error = false;
    auto* program = test_parse_program_llstar(
        "import { Request as CanonicalRequest, Response, Handler } from \"std.httpTypes\";"
        "struct Request { method: string; }"
        "func main() -> int { return 42; }", arena, &parse_error);
    assert(program && !parse_error);
    assert(semantic_analyze(analyzer, program));
    auto* rate_host = symbol_table_lookup(analyzer->symbol_table, "_vjHttpRateLimitConsume");
    assert(rate_host && rate_host->compiler_host_identity ==
        static_cast<std::uint32_t>(VJCompilerHostIdentity::HttpRateLimitConsume));
    auto* request = nominal(H::HttpRequest);
    auto* response = nominal(H::HttpResponse);
    assert(request == type_resolve(symbol_table_lookup(analyzer->symbol_table, "CanonicalRequest")->type));
    assert(request != type_resolve(symbol_table_lookup(analyzer->symbol_table, "Request")->type));
    const auto declaration_offset = request->as.structure.declaration_offset;
    ++request->as.structure.declaration_offset;
    assert(!nominal(H::HttpRequest));
    request->as.structure.declaration_offset = declaration_offset;
    assert(nominal(H::HttpRequest) == request);
    assert(response == type_resolve(symbol_table_lookup(analyzer->symbol_table, "Response")->type));
    const auto* serve = symbol_table_lookup(analyzer->symbol_table, "_vjHttpServe");
    assert(serve && serve->type && serve->type->kind == TYPE_FUNCTION);
    auto* handler = type_function_param(serve->type, 1);
    assert(handler && handler->kind == TYPE_FUNCTION && type_function_param_count(handler) == 1);
    assert(type_function_param(handler, 0) == request);
    auto* completion = vj::TypeView(type_function_return(handler)).as_task();
    assert(completion && completion->result_type == response);
    assert(type_equal(handler, symbol_table_lookup(analyzer->symbol_table, "Handler")->type));
    auto* service = type_function_return(serve->type);
    assert(service && service->kind == TYPE_TASK && service->as.task.result_type->kind == TYPE_VOID);
    for (auto id : {H::HttpServerConfig, H::HttpRateLimitDecision, H::HttpHeader, H::HttpMultipartPart})
        assert(nominal(id));
    assert(!nominal(static_cast<H>(0)));
    assert(!nominal(static_cast<H>(20)));
    auto* builder = ir_builder_create("resolved-http-contract");
    assert(builder);
    auto* checked_handler = ir_builder_ast_type_to_ir(builder, handler);
    auto* checked_service = ir_builder_ast_type_to_ir(builder, service);
    assert(checked_handler && checked_handler->kind == IR_TYPE_FUNCTION);
    assert(checked_handler->function.param_count == 1);
    assert(checked_handler->function.param_types[0]->kind == IR_TYPE_STRUCT);
    assert(checked_handler->function.return_type->kind == IR_TYPE_TASK);
    auto* checked_response = checked_handler->function.return_type->task_result;
    assert(checked_response && checked_response->kind == IR_TYPE_STRUCT);
    assert(checked_service && checked_service->kind == IR_TYPE_TASK &&
        checked_service->task_result->kind == IR_TYPE_VOID);
    IRModule unanchored{};
    assert(!vj_ir_matches_host_type(unanchored, checked_handler, H::HttpHandler));
    assert(vj::ir::publish_compiler_host_type(builder, analyzer->module_loader, H::HttpHandler));
    assert(vj::ir::publish_compiler_host_type(builder, analyzer->module_loader, H::HttpHandler));
    auto* module = ir_builder_get_module(builder);
    assert(module->compiler_host_nominal_count == 2);
    assert(vj_ir_matches_host_type(*module, checked_handler, H::HttpHandler));
    assert(vj_ir_matches_host_type(*module, checked_service, H::VoidTask));
    checked_handler->function.is_variadic = true;
    assert(!vj_ir_matches_host_type(*module, checked_handler, H::HttpHandler));
    checked_handler->function.is_variadic = false;
    IRType wrong_response = *checked_response;
    ++wrong_response.declaration_offset;
    assert(!vj_ir_matches_host_type(*module, &wrong_response, H::HttpResponse));
    IRCompilerHostNominal duplicates[] = {
        {static_cast<uint32_t>(H::HttpResponse), nullptr},
        {static_cast<uint32_t>(H::HttpResponse), checked_response}
    };
    IRModule malformed{};
    malformed.compiler_host_nominals = duplicates;
    malformed.compiler_host_nominal_count = 2;
    assert(!vj_ir_matches_host_type(malformed, checked_response, H::HttpResponse));
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    // The checked IR snapshot owns its nominal metadata after source owners die.
    assert(vj_ir_matches_host_type(*module, checked_handler, H::HttpHandler));
    assert(std::string_view(checked_response->name, checked_response->name_length) == "Response");
    assert(checked_response->struct_type.field_count == 3);
    assert(checked_response->defining_module_path && checked_response->has_declaration_offset);
    assert(checked_response->struct_type.field_types[1]->kind == IR_TYPE_ARRAY);
    ir_module_destroy(module);
}

static void test_checked_enum_constructor_rejects_wrong_payload() {
    const char* sources[] = {
        "enum Value { Wrap(Record) } struct Record { number: int; }"
        "func unused() -> Value { return Value::Wrap(42); }"
        "func main() -> int { return 0; }",
        "enum Value { Pair(bool,int,string) }"
        "func unused() -> Value { return Value::Pair(true,42,false); }"
        "func main() -> int { return 0; }",
        "enum Value { Children([Value]) }"
        "func unused() -> Value { return Value::Children([42]); }"
        "func main() -> int { return 0; }"
    };
    for (const char* source : sources) {
        auto* arena = arena_create(4096);
        assert(arena);
        TypeContext types{};
        assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(source, arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
        assert(analyzer);
        analyzer->source_path = "tests/fixtures/cppCheckedVariantSource.vj";
        semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer));
        // An uncalled body must be rejected before product execution begins.
        assert(!semantic_analyze(analyzer, program));
        semantic_analyzer_destroy(analyzer);
        type_context_destroy(&types);
        arena_destroy(arena);
    }
}

static void test_checked_recursive_enum_schema() {
    const char* source = "enum Value { Empty, Integer(int), Text(string), Children([Value]), Pair(bool,int,string), Wrap(Record) }"
        "struct Record { first: int; second: string; }"
        "func number(value: Value) -> int { match value { Value::Pair(flag,n,text) => { return n; }"
        " _ => { return 0; } } return 0; }"
        "func main() -> int { let wrapped=Value::Wrap(Record { first: 1, second: \"record\" });"
        " return number(Value::Pair(true,42,\"x\")); }";
    auto* arena = arena_create(4096); assert(arena);
    TypeContext types{}; assert(type_context_init(&types,arena));
    bool parse_error=false;
    auto* program=test_parse_program_llstar(source,arena,&parse_error); assert(program && !parse_error);
    auto* analyzer=semantic_analyzer_create(nullptr,&types,arena); assert(analyzer);
    analyzer->source_path="tests/fixtures/cppCheckedVariantSource.vj";
    semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer,program));
    auto* builder=ir_builder_create("checked-enum-schema"); assert(builder);
    assert(ir_builder_build_program(builder,program,analyzer->symbol_table,analyzer->module_loader));
    auto* module=ir_builder_get_module(builder);
    const IRType* enumeration=nullptr;
    for (size_t i=0;i<module->type_count;++i)
        if (module->types[i]->is_checked_variant) { enumeration=module->types[i]; break; }
    assert(enumeration && enumeration->checked_variant_count==6);
    assert(enumeration->checked_variants[0].payload->kind==IR_TYPE_VOID);
    assert(enumeration->checked_variants[1].payload->kind==IR_TYPE_I64);
    assert(enumeration->checked_variants[2].payload->kind==IR_TYPE_STRING);
    assert(enumeration->checked_variants[3].payload->kind==IR_TYPE_ARRAY);
    assert(enumeration->checked_variants[3].payload->array.element_type==enumeration);
    const auto* pair=enumeration->checked_variants[4].payload;
    assert(pair->kind==IR_TYPE_STRUCT && pair->struct_type.field_count==3);
    assert(pair->struct_type.field_types[0]->kind==IR_TYPE_I1);
    assert(pair->struct_type.field_types[1]->kind==IR_TYPE_I64);
    assert(pair->struct_type.field_types[2]->kind==IR_TYPE_STRING);
    const auto* wrapped_record=enumeration->checked_variants[5].payload;
    assert(wrapped_record->kind==IR_TYPE_STRUCT && wrapped_record->struct_type.field_count==2);
    bool constructed=false,extracted=false,wrapped=false;
    for(auto* function=module->first_function;function;function=function->next)
        for(auto* block=function->first_block;block;block=block->next)
            for(auto* instruction=block->first_inst;instruction;instruction=instruction->next) {
                if (ir_is_terminator(instruction)) assert(instruction == block->last_inst);
                if(instruction->opcode==IR_VARIANT_NEW && instruction->operand_count==2 &&
                    instruction->operands[0]->constant.i==5) {
                    assert(instruction->operands[1]->type==wrapped_record); wrapped=true;
                }
                if(instruction->opcode==IR_RECORD_INIT && instruction->type==pair) constructed=true;
                if(instruction->opcode==IR_VARIANT_GET_PAYLOAD && instruction->type==pair) {
                    assert(instruction->operand_count==2);
                    assert(instruction->operands[1]->kind==IR_VALUE_CONSTANT);
                    assert(instruction->operands[1]->constant.i==4);
                    extracted=true;
                }
            }
    assert(constructed && extracted && wrapped);
    std::string error;
    auto graph=vj::engine::cpp::CheckedTypeGraph::capture(std::span(&enumeration,1),error); assert(graph);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    const auto& node=graph->nodes()[graph->roots()[0]];
    assert(node.is_variant && node.children.size()==6 && node.variant_tags.size()==6);
    assert(node.field_names[1]=="Integer");
    assert(graph->nodes()[node.children[3]].children[0]==graph->roots()[0]);
}

static void test_match_block_semantic_checking() {
    const char* sources[] = {
        "func unused(value: int) -> int { match value { 1 => { return 42; } _ => { return 0; } } } func main() -> int { return 0; }",
        "func unused(value: int) -> int { match value { 1 => { return \"wrong\"; } _ => { return 0; } } } func main() -> int { return 0; }",
        "func unused(value: int) -> int { match value { _ => { let number: int = \"wrong\"; return 0; } } } func main() -> int { return 0; }"
    };
    for (std::size_t i = 0; i < 3; ++i) {
        auto* arena = arena_create(4096); assert(arena);
        TypeContext types{}; assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(sources[i], arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, program) == (i == 0));
        semantic_analyzer_destroy(analyzer);
        type_context_destroy(&types); arena_destroy(arena);
    }
}

static void test_direct_checked_optional_array_copy() {
    const char* source = "type Numbers = [int]; func main(value: Numbers?) -> Numbers? { mut saved = value; saved = value; return saved; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/optionalArrayCopy.vj").string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const Symbol* functions[]{entry}; std::string error;
    auto owner = lower_test_functions(functions, *entry, error);
    if (!owner) fprintf(stderr, "Optional array copy: %s\n", error.c_str()); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); uint32_t array_node = UINT32_MAX;
    const auto nodes = moved.checked_types().nodes();
    for (const auto& node : nodes)
        if (node.kind == IR_TYPE_NULLABLE && node.children.size() == 1 && nodes[node.children[0]].kind == IR_TYPE_ARRAY) {
            array_node = node.children[0]; break;
        }
    assert(array_node != UINT32_MAX);
    const auto layout = moved.aggregate_layouts().layout(array_node, moved.values()); assert(layout);
    auto view = moved.view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    for (bool empty : {false, true}) {
        const VjValue initial{VJ_VALUE_INT, 0, 42};
        const auto array = moved.values().make_typed_array(*layout, std::span(&initial, 1), error); assert(array);
        VjValue input = empty ? VjValue{VJ_VALUE_NULL, 0, 0} : *array; VjValue result{};
        struct CallerRoots { vj::engine::cpp::CheckedProgramInstance* owner; VjValue input; } context{&moved, input};
        const auto callback = +[](void* opaque, uint32_t module, uint32_t ordinal, uint32_t type,
            uint32_t source_module, uint32_t start, uint32_t end, uint32_t arena, uint32_t task_arena,
            const VjValue* roots, uint64_t root_count, const VjValue* args, uint64_t count, VjValue* output) -> VjStatus {
            auto& caller = *static_cast<CallerRoots*>(opaque);
            std::vector<VjValue> live{caller.input};
            if (root_count) live.insert(live.end(), roots, roots + root_count);
            return direct_record_host(caller.owner, module, ordinal, type, source_module, start, end, arena,
                task_arena, live.data(), live.size(), args, count, output);
        };
        const auto status = execute_attached_program(moved.values(), compiled, &context, callback, moved.values().arena_id(), 0,
            &input, 1, &result, diagnostics, sizeof(diagnostics));
        if (status != VJ_STATUS_OK) fprintf(stderr, "Optional array execution: %s\n", diagnostics);
        assert(status == VJ_STATUS_OK);
        if (empty) assert(result.tag == VJ_VALUE_NULL && result.auxiliary == 0 && result.payload == 0);
        else {
            assert(result.tag == VJ_VALUE_HEAP_HANDLE && result.payload == input.payload);
            assert(moved.values().array_set(input, 0, {VJ_VALUE_INT, 0, 99}, error));
            const auto retained = moved.values().array_get(result, 0, error); assert(retained && retained->payload == 42);
            assert(moved.values().array_set(result, 0, {VJ_VALUE_INT, 0, 7}, error));
            const auto original = moved.values().array_get(input, 0, error); assert(original && original->payload == 99);
            const VjValue roots[]{result}; assert(moved.values().collect(roots, error));
            const auto after = moved.values().array_get(result, 0, error); assert(after && after->payload == 7);
        }
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_nested_append_writeback() {
    const char* sources[]{
        "struct Box { items: [int]; } func main() -> int { mut box = Box { items: [1] }; box.items.append(2); return box.items.length; }",
        "func main() -> int { mut lists = [[1]]; lists[0].append(2); return lists[0].length; }"
    };
    for (const auto* source : sources) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        const auto path = std::filesystem::absolute("tests/nestedAppendWriteback.vj").string();
        analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer)); const bool checked = semantic_analyze(analyzer, ast);
        if (!checked) semantic_print_errors(analyzer); assert(checked);
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const Symbol* functions[]{entry}; std::string error;
        auto owner = lower_test_functions(functions, *entry, error);
        assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner);
        auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
        assert(compiled);
        VjValue result{};
        const auto status = execute_attached_program(moved.values(), compiled, &moved,
            direct_record_host, moved.values().arena_id(), 0, nullptr, 0,
            &result, diagnostics, sizeof(diagnostics));
        if (status != VJ_STATUS_OK) fprintf(stderr, "Nested append execution: %s\n", diagnostics);
        assert(status == VJ_STATUS_OK && result.tag == VJ_VALUE_INT && result.payload == 2);
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_array_iteration() {
    const char* sources[]{
        "func main() -> int { mut values = [1, 2, 3]; mut total = 0; for item in values { values[1] = 100; total = total + item; } return total + values[1]; }",
        "func main() -> int { mut total = 0; for item in [1, 2, 3, 4] { if item == 2 { continue; } if item == 4 { break; } total = total + item; } return total; }",
        "func main() -> int { mut total = 0; for outer in [1, 2] { for inner in [1, 2, 3] { if inner == 2 { continue; } if outer == 2 && inner == 3 { break; } total = total + inner; } } return total; }",
        "func main() -> int { let values: [int] = []; mut total = 0; for item in values { total = total + item; } return total; }",
        "func main() -> int { for item in [1, 2, 3] { if item == 2 { return item; } } return 0; }",
        "func main() -> int { mut total = 0; for item in [[1], [2]] { total = total + item[0]; } return total; }",
        "func main() -> int { mut total = 0; for _ in [1, 2, 3] { total = total + 1; } return total; }",
        "async func child(value: int) -> int { return value; } async func main() -> int { mut total = 0; for item in [1, 2, 3] { total = total + await child(item); } return total; }",
        "func main() -> int { mut result: [int] = []; for item in [1, 2, 3] { result.append(item * 2); } return result.length * 10 + result[1]; }",
        "func main() -> int { mut values = [1, 2, 3]; mut total = 0; for item in values { values.append(9); total = total + item; } return values.length * 10 + total; }"
    };
    const uint64_t expected[]{106, 4, 5, 0, 2, 3, 3, 6, 34, 66};
    for (size_t scenario = 0; scenario < std::size(sources); ++scenario) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(sources[scenario], arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        const auto path = std::filesystem::absolute("tests/directArrayIteration.vj").string();
        analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        std::string error;
        auto owner = lower_test_checked_graph(*analyzer, *entry, error);
        if (!owner) fprintf(stderr, "Array iteration: %s\n", error.c_str()); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.closure_view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics));
        if (!compiled) fprintf(stderr, "Array iteration CFG: %s\n", diagnostics); assert(compiled);
        assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
        const auto completions = moved.function_result_type_indices();
        assert(vj_cpp_typed_slot_program_set_function_result_type_indices(compiled, completions.data(), completions.size(),
            diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        auto* scheduler = vj_cpp_task_scheduler_create(compiled, moved.values().arena_id(), moved.values().arena_id(),
            nullptr, 0, diagnostics, sizeof(diagnostics)); assert(scheduler);
        assert(vj::engine::cpp::attach_scheduler_values(scheduler, moved.values(), moved.constant_roots(), error));
        assert(vj_cpp_task_scheduler_bind_host(scheduler, &moved, direct_record_host,
            moved.values().arena_id(), moved.values().arena_id(), diagnostics,
            sizeof(diagnostics)) == VJ_STATUS_OK);
        VjValue result{};
        const auto status = vj_cpp_task_scheduler_run(scheduler, &result, diagnostics, sizeof(diagnostics));
        if (status != VJ_STATUS_OK) fprintf(stderr, "Array iteration execution: %s\n", diagnostics);
        assert(status == VJ_STATUS_OK && result.tag == VJ_VALUE_INT && result.payload == expected[scenario]);
        vj_cpp_task_scheduler_destroy(scheduler); vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_enum_construction() {
    const char* sources[]{
        "import { JsonValue } from \"std.jsonValue\"; func main(value: int) -> JsonValue { let result = value < 0 ? JsonValue::Null : JsonValue::Integer(value + 1); return result; }",
        "import { JsonValue } from \"std.jsonValue\"; func main(value: float) -> JsonValue { let result = JsonValue::Float(value); return result; }",
        "import { JsonValue } from \"std.jsonValue\"; func main(value: string) -> JsonValue { let result = JsonValue::String(value); return result; }"
    };
    for (size_t scenario = 0; scenario < 3; ++scenario) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(sources[scenario], arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        const auto path = std::filesystem::absolute("tests/directEnumConstruction.vj").string();
        analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const Symbol* functions[]{entry}; std::string error;
        auto owner = lower_test_functions(functions, *entry, error);
        if (!owner) fprintf(stderr, "Enum construction: %s\n", error.c_str()); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); uint32_t node = UINT32_MAX;
        for (uint32_t i = 0; i < moved.checked_types().nodes().size(); ++i)
            if (moved.checked_types().nodes()[i].name == "JsonValue") { assert(node == UINT32_MAX); node = i; }
        assert(node != UINT32_MAX); const auto& enumeration = moved.checked_types().nodes()[node];
        const auto layout = moved.aggregate_layouts().layout(node, moved.values()); assert(layout);
        auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        for (size_t sample = 0; sample < 2; ++sample) {
            VjValue input{};
            if (scenario == 0) input = {VJ_VALUE_INT, 0, sample ? UINT64_MAX : 9};
            if (scenario == 1) input = {VJ_VALUE_FLOAT64, 0, sample ? UINT64_C(0x8000000000000000) : std::bit_cast<uint64_t>(1.5)};
            const std::string_view text = sample ? "payload" : "";
            if (scenario == 2) { const auto owned = moved.values().make_string(text, error); assert(owned); input = *owned; }
            VjValue result{};
            assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
                &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            const VjValue roots[]{result}; assert(moved.values().collect(roots, error));
            const std::string_view name = scenario == 0 ? (sample ? "Null" : "Integer") : scenario == 1 ? "Float" : "String";
            const auto at = std::find(enumeration.field_names.begin(), enumeration.field_names.end(), name); assert(at != enumeration.field_names.end());
            const auto tag = enumeration.variant_tags[static_cast<size_t>(at - enumeration.field_names.begin())];
            const auto actual_tag = moved.values().variant_tag(result, *layout, error); assert(actual_tag && *actual_tag == tag);
            if (name != "Null") {
                const auto payload = moved.values().variant_payload(result, *layout, tag, error); assert(payload);
                if (scenario == 0) assert(payload->tag == VJ_VALUE_INT && payload->payload == 10);
                else if (scenario == 1) assert(payload->tag == VJ_VALUE_FLOAT64 && payload->payload == input.payload);
                else { const auto actual_text = moved.values().string_view(*payload, error); assert(actual_text && *actual_text == text); }
            }
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_float_transport() {
    const char* source = "type Number = float; func main(value: Number) -> Number { let saved = value; return saved; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, ast));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const Symbol* functions[]{entry}; std::string error;
    auto owner = lower_test_functions(functions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); auto view = moved.view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    // Transport preserves signed zero, subnormal, infinity and NaN payload bits.
    const uint64_t patterns[]{0, UINT64_C(0x8000000000000000), UINT64_C(1),
        UINT64_C(0x3ff8000000000000), UINT64_C(0x7ff0000000000000), UINT64_C(0x7ff8000000001234)};
    for (const auto bits : patterns) {
        const VjValue input{VJ_VALUE_FLOAT64, 0, bits}; VjValue result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, moved.values().arena_id(), 0,
            &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_FLOAT64 && result.auxiliary == 0 && result.payload == bits);
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_enum_match() {
    const char* sources[]{
        "import { JsonValue } from \"std.jsonValue\"; func main(value: JsonValue) -> int { match value { JsonValue::Integer(number) => { return number + 3; } _ => { return 2; } } }",
        "import { JsonValue } from \"std.jsonValue\"; func main(value: JsonValue) -> int { return (match value { JsonValue::Integer(number) => number + 1, _ => 0 }) + 2; }",
        "import { JsonValue } from \"std.jsonValue\"; func main(value: JsonValue) -> int { return match value { JsonValue::Integer(number) => number + 3, JsonValue::Bool(_) => 2, JsonValue::String(_) => 2, JsonValue::Array(_) => 2, JsonValue::Object(_) => 2, JsonValue::Float(_) => 2, JsonValue::Null => 2 }; }"
    };
    for (const auto* source : sources) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        const auto path = std::filesystem::absolute("tests/directEnumMatch.vj").string();
        analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
        assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const Symbol* functions[]{entry}; std::string error;
        auto owner = lower_test_functions(functions, *entry, error);
        if (!owner) fprintf(stderr, "Enum match: %s\n", error.c_str()); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); uint32_t node = UINT32_MAX;
        for (uint32_t i = 0; i < moved.checked_types().nodes().size(); ++i)
            if (moved.checked_types().nodes()[i].name == "JsonValue") { assert(node == UINT32_MAX); node = i; }
        assert(node != UINT32_MAX);
        const auto& enumeration = moved.checked_types().nodes()[node];
        const auto layout = moved.aggregate_layouts().layout(node, moved.values()); assert(layout);
        auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics));
        if (!compiled) fprintf(stderr, "Enum match CFG: %s\n", diagnostics); assert(compiled);
        for (const std::string_view alternative : {"Null", "Integer", "Bool", "Float", "String", "Array", "Object"}) {
            const auto at = std::find(enumeration.field_names.begin(), enumeration.field_names.end(), alternative);
            assert(at != enumeration.field_names.end()); const auto index = static_cast<size_t>(at - enumeration.field_names.begin());
            std::optional<VjValue> payload;
            if (alternative == "Integer") payload = VjValue{VJ_VALUE_INT, 0, 9};
            if (alternative == "Bool") payload = VjValue{VJ_VALUE_BOOL, 0, 1};
            if (alternative == "Float") payload = VjValue{VJ_VALUE_FLOAT64, 0, std::bit_cast<uint64_t>(1.5)};
            if (alternative == "String") payload = moved.values().make_string("match payload", error);
            if (alternative == "Array" || alternative == "Object") {
                const auto array_layout = moved.aggregate_layouts().layout(enumeration.children[index], moved.values()); assert(array_layout);
                payload = moved.values().make_typed_array(*array_layout, {}, error); assert(payload);
            }
            const auto input = moved.values().make_variant(*layout, enumeration.variant_tags[index], payload, error); assert(input);
            VjValue result{};
            assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
                &*input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            assert(result.tag == VJ_VALUE_INT && result.payload == (alternative == "Integer" ? 12u : 2u));
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_enum_transport() {
    const char* source = "import { JsonValue } from \"std.jsonValue\"; func main(value: JsonValue) -> JsonValue { let saved = value; return saved; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/directEnumTransport.vj").string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const Symbol* functions[]{entry}; std::string error;
    auto owner = lower_test_functions(functions, *entry, error);
    if (!owner) fprintf(stderr, "Enum transport: %s\n", error.c_str()); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); uint32_t node = UINT32_MAX;
    for (uint32_t i = 0; i < moved.checked_types().nodes().size(); ++i)
        if (moved.checked_types().nodes()[i].name == "JsonValue") { assert(node == UINT32_MAX); node = i; }
    assert(node != UINT32_MAX);
    const auto& enumeration = moved.checked_types().nodes()[node];
    const auto layout = moved.aggregate_layouts().layout(node, moved.values()); assert(layout);
    auto view = moved.view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    for (const std::string_view alternative : {"Null", "Integer", "String", "Array"}) {
        const auto at = std::find(enumeration.field_names.begin(), enumeration.field_names.end(), alternative);
        assert(at != enumeration.field_names.end()); const auto index = static_cast<size_t>(at - enumeration.field_names.begin());
        std::optional<VjValue> payload;
        if (alternative == "Integer") payload = VjValue{VJ_VALUE_INT, 0, UINT64_MAX};
        if (alternative == "String") payload = moved.values().make_string("enum payload", error);
        if (alternative == "Array") {
            const auto null_at = std::find(enumeration.field_names.begin(), enumeration.field_names.end(), "Null");
            assert(null_at != enumeration.field_names.end());
            const auto null_index = static_cast<size_t>(null_at - enumeration.field_names.begin());
            const auto child = moved.values().make_variant(*layout, enumeration.variant_tags[null_index], std::nullopt, error); assert(child);
            const auto array_layout = moved.aggregate_layouts().layout(enumeration.children[index], moved.values()); assert(array_layout);
            const VjValue children[]{*child}; payload = moved.values().make_typed_array(*array_layout, children, error); assert(payload);
        }
        const auto input = moved.values().make_variant(*layout, enumeration.variant_tags[index], payload, error); assert(input);
        // Construction takes a value snapshot of mutable aggregate payloads.
        if (alternative == "Array") assert(moved.values().array_append(*payload, *input, error));
        VjValue result{};
        assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host, moved.values().arena_id(), 0,
            &*input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        // Variants are immutable; the validated copy contract shares their handle.
        assert(result.tag == VJ_VALUE_HEAP_HANDLE && result.payload == input->payload);
        const VjValue roots[]{result}; assert(moved.values().collect(roots, error));
        const auto tag = moved.values().variant_tag(result, *layout, error); assert(tag && *tag == enumeration.variant_tags[index]);
        if (payload) {
            auto actual = moved.values().variant_payload(result, *layout, *tag, error); assert(actual);
            if (alternative == "Integer") assert(actual->tag == VJ_VALUE_INT && actual->payload == UINT64_MAX);
            else if (alternative == "String") { const auto text = moved.values().string_view(*actual, error); assert(text && *text == "enum payload"); }
            else {
                const auto length = moved.values().array_length(*actual, error); assert(length && *length == 1);
                assert(moved.values().array_append(*actual, result, error));
                const auto unchanged = moved.values().variant_payload(result, *layout, *tag, error); assert(unchanged);
                const auto original_length = moved.values().array_length(*unchanged, error); assert(original_length && *original_length == 1);
                const auto child = moved.values().array_get(*unchanged, 0, error); assert(child);
                const auto child_tag = moved.values().variant_tag(*child, *layout, error); assert(child_tag);
                const auto null_at = std::find(enumeration.field_names.begin(), enumeration.field_names.end(), "Null");
                assert(null_at != enumeration.field_names.end());
                assert(*child_tag == enumeration.variant_tags[static_cast<size_t>(null_at - enumeration.field_names.begin())]);
            }
        }
    }
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_sql_value_binding() {
    const char* source = "enum SqlValue { Null, Bool(bool), Integer(int), Float(float), String(string) } "
        "func main(rows: [[SqlValue]]) -> [[SqlValue]] { return rows; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    analyzer->source_path = "tests/directSqlValue.vj";
    semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, ast));
    const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    const Symbol* functions[]{entry}; std::string error;
    auto owner = lower_test_functions(functions, *entry, error); assert(owner);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner);
    const auto nodes = moved.checked_types().nodes(); uint32_t variant = UINT32_MAX, integer = UINT32_MAX;
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].is_variant && nodes[i].name == "SqlValue") variant = i;
        if (nodes[i].kind == IR_TYPE_I64) integer = i;
    }
    assert(variant != UINT32_MAX && integer != UINT32_MAX);
    auto codec = vj::engine::cpp::SqlValueCodec::bind_checked(variant, moved.checked_types(),
        moved.aggregate_layouts(), moved.values(), error); assert(codec);
    assert(!vj::engine::cpp::SqlValueCodec::bind_checked(UINT32_MAX, moved.checked_types(),
        moved.aggregate_layouts(), moved.values(), error));
    assert(!vj::engine::cpp::SqlValueCodec::bind_checked(integer, moved.checked_types(),
        moved.aggregate_layouts(), moved.values(), error));
    vj::engine::cpp::ValueStore other;
    assert(!vj::engine::cpp::SqlValueCodec::bind_checked(variant, moved.checked_types(),
        moved.aggregate_layouts(), other, error));
    const vj::engine::cpp::SqliteRows native{{std::monostate{}, true, std::numeric_limits<int64_t>::min(),
        -0.0, std::string("a\0b", 3)}, {}};
    const auto input = codec->publish_rows(moved.values(), native, error); assert(input);
    auto view = moved.view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    VjValue result{};
    assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
        moved.values().arena_id(), 0, &*input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(moved.values().collect(std::span(&result, 1), error));
    assert(moved.values().array_length(result, error) == 2);
    const auto row = moved.values().inspect_array_element(result, 0, error); assert(row);
    const auto roundtrip = codec->detach_parameters(moved.values(), *row, error); assert(roundtrip && roundtrip->size() == 5);
    assert(std::holds_alternative<std::monostate>((*roundtrip)[0]));
    assert(std::get<bool>((*roundtrip)[1]));
    assert(std::get<int64_t>((*roundtrip)[2]) == std::numeric_limits<int64_t>::min());
    assert(std::bit_cast<uint64_t>(std::get<double>((*roundtrip)[3])) == std::bit_cast<uint64_t>(-0.0));
    assert(std::get<std::string>((*roundtrip)[4]) == std::string("a\0b", 3));
    const auto empty = moved.values().inspect_array_element(result, 1, error); assert(empty);
    assert(moved.values().array_length(*empty, error) == 0);
    assert(!codec->detach_parameters(other, *row, error));
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_direct_checked_branch_initialization() {
    const char* valid[]{
        "func main(value: int) -> int { mut result: int; if value < 0 { result = 7; } else { result = 9; } return result; }",
        "func main(value: int) -> int { mut result: int; if value < 0 { return 7; } else { result = 9; } return result; }",
        "struct Response { status: int; } func main(value: int) -> int { mut response: Response; if value < 0 { response = Response { status: 7 }; } else if value == 0 { response = Response { status: 9 }; } else { response = Response { status: 11 }; } return response.status; }",
        "func main(value: int) -> int { mut result: int; mut i = 0; result = 7; while i < value { result = 9; i = i + 1; } return result; }"
    };
    for (size_t scenario = 0; scenario < std::size(valid); ++scenario) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(valid[scenario], arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        analyzer->source_path = "tests/directBranchInitialization.vj";
        semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const Symbol* functions[]{entry}; std::string error;
        auto owner = lower_test_functions(functions, *entry, error);
        if (!owner) std::fprintf(stderr, "Direct branch initialization: %s\n", error.c_str()); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        for (int64_t value : {-1, 0, 1}) {
            const VjValue input{VJ_VALUE_INT, 0, static_cast<uint64_t>(value)}; VjValue result{};
            assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
                moved.values().arena_id(), 0, &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            const uint64_t expected = scenario == 3 ? (value > 0 ? 9 : 7) :
                value < 0 ? 7 : scenario == 2 && value > 0 ? 11 : 9;
            assert(result.tag == VJ_VALUE_INT && result.payload == expected);
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
    const char* invalid[]{
        "func main(value: int) -> int { mut result: int; return result; }",
        "func main(value: int) -> int { mut result: int; if value < 0 { result = 7; } return result; }",
        "func main(value: int) -> int { mut result: int; while value < 0 { result = 7; break; } return result; }",
        "func main(value: int) -> int { mut result: int; result = result + 1; return result; }",
        "func main(value: int) -> int { mut result: int; let read = () => result; result = 7; return read(); }"
    };
    std::vector<std::string> rejected_sources;
    for (const auto* source : invalid) {
        rejected_sources.emplace_back(source);
        std::string unused = source;
        unused.replace(unused.find("func main"), 9, "func unused");
        rejected_sources.push_back("func main() -> int { return 0; } " + unused);
    }
    rejected_sources.emplace_back("func main() -> int { return 0; } func unused(value: int) -> int { mut result: int; match value { 1 => { result = 7; } } return result; }");
    rejected_sources.emplace_back("func main() -> int { return 0; } func unused(value: int) -> int { mut result: int; match value { _ if value > 0 => { result = 7; } } return result; }");
    rejected_sources.emplace_back("func main() -> int { return 0; let bad = () => { mut result: int; return result; }; }");
    for (const auto& source : rejected_sources) {
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source.c_str(), arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer);
        const bool accepted = semantic_analyze(analyzer, ast);
        if (accepted) std::fprintf(stderr, "Unexpected initialization acceptance: %s\n", source.c_str());
        assert(!accepted);
        assert(analyzer->has_errors);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    }
}

static void test_uncalled_import_initialization_rejected() {
    const char* source = "import { valid } from \"./uninitializedOwner.vj\"; func main() -> int { return 0; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/module/directSourceGraph/uninitializedEntry.vj").string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    const bool prepared = semantic_prepare_source_context(analyzer);
    assert(!prepared || !semantic_analyze(analyzer, ast));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

static void test_direct_checked_null_comparisons() {
    const char* types[]{"int", "bool", "string", "Bytes", "[int]"};
    const char* comparisons[]{"value == null", "null == value", "value != (null)", "(null) != value", "null == (null)", "(null) != null"};
    for (size_t kind = 0; kind < std::size(types); ++kind) {
        for (size_t comparison = 0; comparison < std::size(comparisons); ++comparison) {
        for (bool nested_alias : {false, true}) {
            const auto prefix = nested_alias ? std::string("type Base = ") + types[kind] +
                "; type Maybe = Base?; type Item = Maybe; func main(value: Item) -> bool { return " :
                std::string("type Item = ") + types[kind] + "; func main(value: Item?) -> bool { return ";
            const auto source = prefix + comparisons[comparison] + "; }";
            auto* arena = arena_create(4096); TypeContext types{};
            assert(arena && type_context_init(&types, arena)); bool parse_error = false;
            auto* ast = test_parse_program_llstar(source.c_str(), arena, &parse_error); assert(ast && !parse_error);
            auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
            semantic_register_builtins(analyzer);
            const bool checked = semantic_analyze(analyzer, ast);
            if (!checked) { std::fprintf(stderr, "Null comparison source: %s\n", source.c_str()); semantic_print_errors(analyzer); }
            assert(checked);
            const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
            const Symbol* functions[]{entry}; std::string error;
            auto owner = lower_test_functions(functions, *entry, error);
            if (!owner) std::fprintf(stderr, "Direct null comparison: %s\n", error.c_str()); assert(owner);
            semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
            auto moved = std::move(*owner); auto view = moved.view(); char diagnostics[1024]{};
            auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
            for (bool empty : {false, true}) {
                std::optional<VjValue> present;
                if (kind == 0) present = moved.values().make_optional_scalar(vj::engine::cpp::ValueKind::Int,
                    {VJ_VALUE_INT, 0, 0}, error);
                if (kind == 1) present = moved.values().make_optional_scalar(vj::engine::cpp::ValueKind::Bool,
                    {VJ_VALUE_BOOL, 0, 0}, error);
                if (kind == 2) present = moved.values().make_string("", error);
                if (kind == 3) present = moved.values().make_bytes({}, error);
                if (kind == 4) {
                    const auto nodes = moved.checked_types().nodes();
                    const auto signature_identity = moved.function_signature_indices()[0];
                    uint32_t signature = UINT32_MAX;
                    for (uint32_t i = 0; i < nodes.size(); ++i)
                        if (moved.checked_types().identity(i) == signature_identity) { signature = i; break; }
                    assert(signature != UINT32_MAX && nodes[signature].children.size() == 2);
                    const auto optional = nodes[signature].children[1]; assert(nodes[optional].kind == IR_TYPE_NULLABLE);
                    const auto layout = moved.aggregate_layouts().layout(nodes[optional].children[0], moved.values()); assert(layout);
                    present = moved.values().make_typed_array(*layout, {}, error);
                }
                assert(present);
                VjValue input = empty ? VjValue{VJ_VALUE_NULL, 0, 0} : *present; VjValue result{};
                assert(execute_attached_program(moved.values(), compiled, &moved, direct_record_host,
                    moved.values().arena_id(), 0, &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
                assert(result.tag == VJ_VALUE_BOOL && result.payload == static_cast<uint64_t>(comparison < 2 ? empty : comparison < 4 ? !empty : comparison == 4));
            }
            vj_cpp_typed_slot_program_destroy(compiled);
        }
        }
    }
}

static void test_direct_checked_integer_division() {
    for (const auto* op : {"/", "%"}) {
        const std::string source = std::string("func calculate(left: int, right: int) -> int { return left ") + op +
            " right; } func main() -> int { return calculate(7, 3); }";
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source.c_str(), arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const auto* calculate = symbol_table_lookup(analyzer->symbol_table, "calculate"); assert(calculate);
        const Symbol* functions[]{entry, calculate}; std::string error;
        auto source_program = vj::engine::cpp::CheckedSourceProgram::lower(functions, *entry, error);
        assert(source_program);
        assert(vj::engine::cpp::admit_program_cfg(source_program->owned_tables(), error));
        auto owner = vj::engine::cpp::CheckedProgramInstance::instantiate(
            std::move(*source_program).publish(error), error);
        assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        struct Probe { uint32_t calls = 0; std::string error; } probe;
        const auto host = +[](void* context, uint32_t module, uint32_t ordinal, uint32_t type,
            uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const VjValue*, uint64_t,
            const VjValue* arguments, uint64_t count, VjValue* result) -> VjStatus {
            auto& probe = *static_cast<Probe*>(context); ++probe.calls;
            assert(module == vj::engine::cpp::integer_runtime_module && type == VJ_CPP_SCALAR_INT);
            return vj::engine::cpp::call_integer_runtime(static_cast<vj::engine::cpp::IntegerOperation>(ordinal),
                std::span(arguments, count), *result, probe.error);
        };
        VjValue entry_result{};
        assert(vj_cpp_typed_slot_program_execute(compiled, &probe, host, moved.values().arena_id(), 0,
            nullptr, 0, &entry_result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
        assert(entry_result.tag == VJ_VALUE_INT && entry_result.payload == (std::string_view(op) == "/" ? 2u : 1u));
        vj_cpp_typed_slot_program_destroy(compiled);
        assert(view.function_count == 2 && view.functions[0].parameter_count == 0 &&
               view.functions[1].parameter_count == 2);
        view.entry_function = 1; // Exercise the helper's full signed operand range directly.
        compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        const int64_t minimum = std::numeric_limits<int64_t>::min();
        const int64_t cases[][2]{{7, 3}, {-7, 3}, {7, -3}, {-7, -3}, {minimum, -1}, {0, 3}, {7, 0}};
        for (const auto& pair : cases) {
            const VjValue arguments[]{{VJ_VALUE_INT, 0, static_cast<uint64_t>(pair[0])},
                {VJ_VALUE_INT, 0, static_cast<uint64_t>(pair[1])}}; VjValue result{};
            probe.error.clear();
            const auto status = vj_cpp_typed_slot_program_execute(compiled, &probe, host, moved.values().arena_id(), 0,
                arguments, 2, &result, diagnostics, sizeof(diagnostics));
            if (pair[1] == 0) { assert(status == VJ_STATUS_FAILED && probe.error == "Division by zero"); continue; }
            assert(status == VJ_STATUS_OK && result.tag == VJ_VALUE_INT);
            const bool divide = std::string_view(op) == "/";
            const int64_t expected = pair[0] == minimum && pair[1] == -1 ? (divide ? minimum : 0) :
                (divide ? pair[0] / pair[1] : pair[0] % pair[1]);
            assert(result.payload == static_cast<uint64_t>(expected));
        }
        assert(probe.calls == 8);
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_comparisons() {
    const char* operators[]{"<", ">", "<=", ">=", "==", "!="};
    for (const auto* op : operators) {
        const std::string source = std::string("func main(value: int) -> bool { mut order = 0; let comparison = (order = order + 1) ") +
            op + " (order = order * 2); return order == 2 && comparison == (1 " + op + " value); }";
        auto* arena = arena_create(4096); TypeContext types{};
        assert(arena && type_context_init(&types, arena)); bool parse_error = false;
        auto* ast = test_parse_program_llstar(source.c_str(), arena, &parse_error); assert(ast && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer); assert(semantic_analyze(analyzer, ast));
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
        const Symbol* functions[]{entry}; std::string error;
        auto owner = lower_test_functions(functions, *entry, error); assert(owner);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
        auto moved = std::move(*owner); auto view = moved.view(); char diagnostics[1024]{};
        auto* compiled = vj_cpp_typed_slot_program_compile(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
        for (int64_t value : {-1, 1, 2, 3}) {
            const VjValue input{VJ_VALUE_INT, 0, static_cast<uint64_t>(value)}; VjValue result{};
            assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, moved.values().arena_id(), 0,
                &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
            const std::string_view operation(op);
            const auto compare = [&](int64_t right) {
                if (operation == "<") return 1 < right;
                if (operation == ">") return 1 > right;
                if (operation == "<=") return 1 <= right;
                if (operation == ">=") return 1 >= right;
                if (operation == "==") return 1 == right;
                return 1 != right;
            };
            assert(result.tag == VJ_VALUE_BOOL && result.payload == static_cast<uint64_t>(compare(2) == compare(value)));
        }
        vj_cpp_typed_slot_program_destroy(compiled);
    }
}

static void test_direct_checked_executable_closure() {
    const char* source = "type Count = int; func unused(value: any) -> any { return value; } func initialize() -> Count { return 5; } let seed = initialize(); func used(value: Count) -> Count { return value + seed; } func main(value: Count) -> Count { let callback = used; return callback(value); }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/directExecutableClosure.vj").string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    auto* entry = symbol_table_lookup(analyzer->symbol_table, "main"); assert(entry);
    std::string error;
    auto owner = lower_test_checked_graph(*analyzer, *entry, error);
    if (!owner) fprintf(stderr, "Executable closure: %s\n", error.c_str()); assert(owner);
    assert(std::find(owner->function_names().begin(), owner->function_names().end(), "unused") == owner->function_names().end());
    assert(owner->view().function_count == 4 && owner->view().initializer_count == 1);
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    auto moved = std::move(*owner); auto view = moved.closure_view(); char diagnostics[1024]{};
    auto* compiled = vj_cpp_typed_slot_program_compile_v2(&view, diagnostics, sizeof(diagnostics)); assert(compiled);
    assert(vj::engine::cpp::set_program_callable_signatures(compiled, moved.function_signature_indices(), error));
    const VjValue input{VJ_VALUE_INT, 0, 7}; VjValue result{};
    assert(vj_cpp_typed_slot_program_execute(compiled, nullptr, nullptr, moved.values().arena_id(), 0,
        &input, 1, &result, diagnostics, sizeof(diagnostics)) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_INT && result.payload == 12);
    vj_cpp_typed_slot_program_destroy(compiled);
}

static void test_imported_async_callable_signature() {
    const char* source = "import clock from \"std.clock\"; func main() -> int { return 0; }";
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source, arena, &parse_error); assert(ast && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/importedAsyncCallable.vj").string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    assert(semantic_prepare_source_context(analyzer)); assert(semantic_analyze(analyzer, ast));
    const auto* imported = symbol_table_lookup(analyzer->symbol_table, "clock::sleep");
    assert(imported && imported->type && imported->type->kind == TYPE_FUNCTION);
    assert(imported->type->as.function.return_type->kind == TYPE_TASK);
    assert(imported->type->as.function.return_type->as.task.result_type->kind == TYPE_VOID);
    assert(imported->definition_owner && imported->definition_owner->semantic_symbol_table);
    const auto* canonical = symbol_table_lookup(static_cast<const SymbolTable*>(imported->definition_owner->semantic_symbol_table), "sleep");
    assert(canonical && canonical->declaration == imported->declaration && type_equal(imported->type, canonical->type));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

// Correctness integration only; this entry is excluded from performance scores.
static int probe_component_source(const char* filename) {
    using namespace vj::engine::cpp;
    try {
        std::ifstream file(filename,std::ios::binary);
        if(!file){std::fprintf(stderr,"typed source: cannot read entry\n");return 1;}
        std::string text{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
        const auto path=std::filesystem::absolute(filename).lexically_normal().string();
        std::string error;auto source=vj::semantic::CheckedSourceOwner::check(std::move(text),path,error);
        if(!source){std::fprintf(stderr,"typed checking: %s\n",error.c_str());return 1;}
        const auto* entry=symbol_table_lookup(source->graph().nodes()[0].analyzer->symbol_table,"main");
        if(!entry){std::fprintf(stderr,"typed source: missing main\n");return 1;}
        auto lowered=CheckedSourceProgram::lower_admitted_graph(source->graph(),*entry,error);
        if(!lowered){std::fprintf(stderr,"typed lowering: %s\n",error.c_str());return 1;}
        auto program=std::move(*lowered).publish(error);lowered.reset();source.reset();
        if(!program){std::fprintf(stderr,"typed publication: %s\n",error.c_str());return 1;}
        auto code=CheckedComponentProgram::freeze(program,16*1024*1024,error);
        if(!code){std::fprintf(stderr,"typed layout: %s\n",error.c_str());return 1;}
        auto execution=ComponentProductSession::create(code,65536,16*1024*1024,error,{},stdout,filename);
        if(!execution){std::fprintf(stderr,"typed result: %s\n",error.c_str());return 1;}
        auto result=execution->execute(error,true);
        if(!result){std::fprintf(stderr,"typed result: %s\n",error.c_str());return 1;}
        const auto result_word=program->owned_tables().function_results_[program->owned_tables().entry_];
        const auto result_kind=program->checked_types().nodes()[result_word-1].kind;
        if(result_kind==IR_TYPE_I64){
            const auto words=result->words(error);
            if(!error.empty() || words.size()!=1){std::fprintf(stderr,"typed result: invalid integer storage\n");return 1;}
            std::fprintf(stdout,"typed source integer result=%llu\n",static_cast<unsigned long long>(words[0]));
        }
        if(!execution->close(error)){std::fprintf(stderr,"typed shutdown: %s\n",error.c_str());return 1;}
        std::fprintf(stdout,"typed source completed\n");return 0;
    }catch(const std::exception& exception){std::fprintf(stderr,"typed source failure: %s\n",exception.what());return 1;}
}

// Diagnostic only: fully check a real application graph without executing user effects.
// This does not measure product startup or provide an alternate execution path.
static int probe_checked_source_graph(const char* filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) { fprintf(stderr, "source-graph probe: cannot read entry\n"); return 1; }
    const std::string source{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    auto* arena = arena_create(4096); TypeContext types{};
    assert(arena && type_context_init(&types, arena)); bool parse_error = false;
    auto* ast = test_parse_program_llstar(source.c_str(), arena, &parse_error);
    if (!ast || parse_error) { type_context_destroy(&types); arena_destroy(arena); return 1; }
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute(filename).lexically_normal().string();
    analyzer->source_path = path.c_str(); semantic_register_builtins(analyzer);
    bool success = semantic_prepare_source_context(analyzer) && semantic_analyze(analyzer, ast);
    if (!success) { semantic_print_errors(analyzer); fprintf(stderr, "source-graph probe: complete checking failed\n"); }
    std::string error;
    if (success) {
        auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
        auto owner = entry ? lower_test_checked_graph(*analyzer, *entry, error) : std::nullopt;
        success = owner.has_value();
        if (!success) fprintf(stderr, "source-graph probe: lowering failed: %s\n", entry ? error.c_str() : "missing main");
        else {
            fprintf(stdout, "source-graph probe: checked functions=%u\n", owner->view().function_count);
            const auto database_signature = owner->host_signature({vj_db_host_module,
                static_cast<uint32_t>(VJCompilerHostIdentity::DbOpen)});
            if (database_signature) {
                const auto node = owner->host_nominal_node(VJCompilerHostType::DbDatabase);
                const auto database = node ? vj::engine::cpp::CheckedHostRecordBinding<1>::bind_node(*node,
                    owner->checked_types(), owner->aggregate_layouts(), owner->values(), {"token"}, {IR_TYPE_I64}, error) : std::nullopt;
                const auto nodes = owner->checked_types().nodes();
                const auto& signature = nodes[*database_signature];
                success = database && signature.kind == IR_TYPE_FUNCTION && !signature.children.empty() &&
                    nodes[signature.children[0]].kind == IR_TYPE_TASK && nodes[signature.children[0]].children.size() == 1 &&
                    owner->checked_types().equivalent(nodes[signature.children[0]].children[0], database->node);
                if (!success) fprintf(stderr, "source-graph probe: Database binding failed: %s\n", error.c_str());
            }
            const auto query_signature = owner->host_signature({vj_db_host_module,
                static_cast<uint32_t>(VJCompilerHostIdentity::DbQuery)});
            if (success && query_signature) {
                const auto node = owner->host_nominal_node(VJCompilerHostType::DbSqlValue);
                const auto codec = node ? vj::engine::cpp::SqlValueCodec::bind_checked(*node, owner->checked_types(),
                    owner->aggregate_layouts(), owner->values(), error) : std::nullopt;
                const auto nodes = owner->checked_types().nodes();
                const auto& signature = nodes[*query_signature];
                success = codec && signature.kind == IR_TYPE_FUNCTION && signature.children.size() == 4 &&
                    nodes[signature.children[0]].kind == IR_TYPE_TASK && nodes[signature.children[0]].children.size() == 1;
                if (success) {
                    const auto layout = owner->aggregate_layouts().layout(nodes[signature.children[0]].children[0], owner->values());
                    success = layout && *layout == codec->rows_layout();
                }
                if (!success) fprintf(stderr, "source-graph probe: SqlValue binding failed: %s\n", error.c_str());
            }
            if (success && database_signature && query_signature)
                fprintf(stdout, "source-graph probe: checked database schemas=2\n");
        }
    }
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    return success ? 0 : 1;
}

static void test_checked_cli_export_registration() {
    auto* arena = arena_create(4096); assert(arena);
    TypeContext types{}; assert(type_context_init(&types, arena));
    bool parse_error = false;
    auto* program = test_parse_program_llstar("export func value() -> int { return 7; } func main() -> int { return value(); }", arena, &parse_error);
    assert(program && !parse_error);
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
    const auto path = std::filesystem::absolute("tests/checkedCliExport.vj").string();
    analyzer->source_path = path.c_str();
    semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
    assert(semantic_analyze(analyzer, program));
    auto* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
    auto* module = module_loader_register_cli_module(loader, path.c_str(), program, analyzer->symbol_table, analyzer);
    assert(module && module_is_ready_for_ir_reuse(module) && module->semantic_analyzer == analyzer);
    auto* table = module->symbol_table;
    assert(table && module->symbol_count == 1);
    assert(analyzer->checked_export_surface && !analyzer->checked_export_surface->symbol_table);
    assert(module_loader_register_cli_module(loader, path.c_str(), program, analyzer->symbol_table, analyzer) == module);
    assert(module->symbol_table == table && module->symbol_count == 1 && module_is_ready_for_ir_reuse(module));
    const auto* cli_path = loader->cli_entry_path;
    ASTProgram wrong_program{};
    assert(!module_loader_register_cli_module(loader, path.c_str(), &wrong_program, analyzer->symbol_table, analyzer));
    assert(module->symbol_table == table && module_is_ready_for_ir_reuse(module));
    assert(loader->cli_entry_path == cli_path && loader->cli_entry_ast == program &&
        loader->cli_entry_symbol_table == analyzer->symbol_table);
    std::string error;
    assert(vj::semantic::CheckedCompilationGraph::admit(*analyzer, error));
    semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
}

static void test_export_publication_allocation_failure() {
    auto* arena = arena_create(4096);
    assert(arena);
    bool parse_error = false;
    auto* program = test_parse_program_llstar("export func value() -> int { return 7; }", arena, &parse_error);
    assert(program && !parse_error && program->export_count == 1);
    auto* module = module_create(arena, "allocationFailure", 17, "allocationFailure.vj", 20);
    assert(module);
    module->ast = program;
    module->exports = program->exports[0];
    module->export_count = 1;
    // No test hook in production: an impossible backing block exercises the
    // arena's normal allocation failure. The source/error arena stays valid.
    alignas(std::max_align_t) unsigned char symbol_storage[sizeof(VJModuleSymbol)]{};
    ArenaBlock block{symbol_storage, 0, 0, nullptr};
    Arena failing{&block, std::numeric_limits<size_t>::max()};
    assert(!module_build_symbol_table(module, &failing));
    assert(module->symbol_count == 0);
    // One symbol fits; publication of the contiguous export array then fails.
    block.size = sizeof(symbol_storage);
    assert(!module_build_symbol_table(module, &failing));
    assert(module->symbol_count == 1 && !module->symbols);
    module_free(module);
    arena_destroy(arena);
}

int main(int argc, char** argv) {
    if(argc==3 && std::string_view(argv[1])=="--component-source")return probe_component_source(argv[2]);
    bool assertion_executed = false;
    assert(assertion_executed = true);
    if (!assertion_executed) std::abort();
    test_type_variable_substitution_identity();
    test_checked_typed_body_seal_is_fail_closed();
    test_checked_instance_type_view();
    test_recursive_substitution_graph();
    test_generic_call_publication();
    test_nominal_struct_owner_identity();
    test_artifact_common_execution_owner();
    test_independent_checked_program_instances();
    test_export_publication_allocation_failure();
    test_checked_cli_export_registration();
    if (argc == 3 && std::string_view(argv[1]) == "--checked-source-graph") return probe_checked_source_graph(argv[2]);
    test_direct_checked_optional_array_copy();
    test_direct_checked_nested_append_writeback();
    test_direct_checked_array_iteration();
    test_direct_checked_enum_construction();
    test_direct_checked_float_transport();
    test_direct_checked_enum_match();
    test_direct_checked_enum_transport();
    test_direct_checked_sql_value_binding();
    test_direct_checked_branch_initialization();
    test_uncalled_import_initialization_rejected();
    test_direct_checked_null_comparisons();
    test_direct_checked_integer_division();
    test_direct_checked_comparisons();
    test_direct_checked_executable_closure();
    test_imported_async_callable_signature();
    test_cfg_required_type_completeness();
    test_cfg_exact_primitive_transfers();
    test_cfg_exact_await_transfers();
    test_cfg_exact_optional_transfers();
    test_cfg_exact_variant_transfers();
    test_cfg_exact_aggregate_transfers();
    test_cfg_type_transfers();
    test_cfg_host_admission();
    test_cfg_layout_admission();
    test_host_nominal_shapes();
    test_local_initialization_admission();
    test_shared_capture_admission();
    test_capture_nominal_relationships();
    test_owned_global_type_identities();
    test_program_tables_codec();
    test_owned_program_metadata();
    test_applied_generic_enum_source_graph();
    test_owned_host_signature_metadata();
    test_owned_callable_signature_admission();
    test_cfg_dominance();
    test_shared_program_body_admission();
    test_shared_cfg_admission();
    test_checked_function_table_ownership();
    test_direct_checked_function_locals();
    test_direct_checked_function_control_flow();
    test_direct_checked_short_circuit_effects();
    test_direct_checked_program_calls();
    test_direct_checked_host_calls();
    test_direct_indirect_host_calls();
    test_direct_checked_string_ownership();
    test_direct_indirect_string_ownership();
    test_owned_type_table_admission();
    test_direct_source_type_graph();
    test_checked_capture_identity();
    test_nested_checked_capture_transport();
    test_phantom_instance_identity();
    test_direct_closure_execution();
    test_direct_checked_host_task_contract();
    test_direct_checked_async_completion();
    test_direct_checked_coalesce();
    test_direct_checked_immutable_transport();
    test_direct_checked_filesystem_binding();
    test_direct_checked_http_dispatch();
    test_direct_checked_http_request();
    test_direct_checked_http_response();
    test_direct_checked_http_config();
    test_direct_checked_host_nominal_owner();
    test_direct_checked_global_storage();
    test_direct_checked_global_module_graph();
    test_direct_checked_module_graph(0);
    test_direct_checked_module_graph(1);
    test_direct_checked_module_graph(2);
    test_checked_graph_edge_order_is_not_semantic_order();
    test_checked_graph_reexport_uses_one_canonical_owner();
    test_direct_record_execution();
    test_direct_array_execution();
    test_direct_nested_aggregate_execution();
    test_direct_aggregate_local_execution();
    test_direct_aggregate_function_execution();
    test_direct_aggregate_conditional_execution();
    test_direct_void_function_execution();
    test_match_block_semantic_checking();
    {
        auto* arena = arena_create(4096); assert(arena);
        TypeContext types{}; assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(
            "enum Value { Integer(int) } func main() -> int { return 42; }",
            arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        semantic_register_builtins(analyzer);
        // Anonymous semantic clients have no filesystem source identity.
        assert(!analyzer->source_path);
        assert(semantic_analyze(analyzer, program));
        auto* enum_symbol = symbol_table_lookup(analyzer->symbol_table, "Value");
        assert(enum_symbol && enum_symbol->type);
        const auto& enum_type = enum_symbol->type->as.structure;
        assert(enum_type.checked_enum_constructor_count == 1 && enum_type.checked_enum_constructors);
        const auto* signature = enum_type.checked_enum_constructors[0];
        assert(signature->kind == TYPE_FUNCTION && signature->as.function.param_count == 1);
        assert(signature->as.function.param_types[0]->kind == TYPE_INT);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    }
    {
        const char* source =
            "import { Database, Transaction, SqlValue } from \"std.db\";"
            "import { open, query, queryOrNull, execute, executeOrNull, begin, close,"
            " queryTransaction, executeTransaction, executeTransactionOrNull, commit, rollback } from \"std.db\";"
            "func main() -> int { return 42; }";
        auto* arena = arena_create(4096); assert(arena);
        TypeContext types{}; assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(source, arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        analyzer->source_path = "tests/fixtures/cppDatabaseProtocolSource.vj";
        semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, program));
        using H = VJCompilerHostType;
        auto* enumeration = vj::semantic::resolve_compiler_host_nominal_type(
            static_cast<VJModuleLoader*>(analyzer->module_loader), H::DbSqlValue);
        assert(enumeration && enumeration->kind == TYPE_STRUCT && enumeration->as.structure.enum_declaration);
        assert(enumeration->as.structure.enum_declaration->variant_count == 5);
        auto* builder = ir_builder_create("database-host-contract"); assert(builder);
        assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
        auto* module = ir_builder_get_module(builder);
        const IRType* anchor = nullptr;
        for (size_t i = 0; i < module->compiler_host_nominal_count; ++i)
            if (module->compiler_host_nominals[i].type_identity == static_cast<uint32_t>(H::DbSqlValue))
                anchor = module->compiler_host_nominals[i].type;
        assert(anchor && anchor->is_checked_variant && anchor->checked_variant_count == 5);
        assert(vj_ir_matches_host_type(*module, anchor, H::DbSqlValue));
        IRType impostor = *anchor; impostor.is_checked_variant = false;
        assert(!vj_ir_matches_host_type(*module, &impostor, H::DbSqlValue));
        ir_builder_destroy(builder); ir_module_destroy(module);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    }
    {
        const char* source =
            "import { SigningKey, VerificationKey, loadSigningKey, loadVerificationKey,"
            " signEd25519, verifyEd25519, sha256Hex, randomToken, uuid, base64UrlEncode,"
            " base64UrlDecode, bcryptVerify, ed25519KeypairHex } from \"std.crypto\";"
            "func main() -> int { return 42; }";
        auto* arena = arena_create(4096); assert(arena);
        TypeContext types{}; assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(source, arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        analyzer->source_path = "tests/fixtures/cppCryptoProtocolSource.vj";
        semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, program));
        using H = VJCompilerHostType;
        for (const auto identity : {H::CryptoSigningKey, H::CryptoVerificationKey}) {
            auto* type = vj::semantic::resolve_compiler_host_nominal_type(
                static_cast<VJModuleLoader*>(analyzer->module_loader), identity);
            assert(type && type->kind == TYPE_STRUCT && type->as.structure.field_count == 1);
        }
        auto* builder = ir_builder_create("crypto-host-contract"); assert(builder);
        assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
        auto* module = ir_builder_get_module(builder);
        const IRType* signing = nullptr;
        const IRType* verification = nullptr;
        for (size_t i = 0; i < module->compiler_host_nominal_count; ++i) {
            const auto& nominal = module->compiler_host_nominals[i];
            if (nominal.type_identity == static_cast<uint32_t>(H::CryptoSigningKey)) signing = nominal.type;
            if (nominal.type_identity == static_cast<uint32_t>(H::CryptoVerificationKey)) verification = nominal.type;
        }
        assert(signing && verification);
        assert(vj_ir_matches_host_type(*module, signing, H::CryptoSigningKey));
        assert(vj_ir_matches_host_type(*module, verification, H::CryptoVerificationKey));
        assert(!vj_ir_matches_host_type(*module, signing, H::CryptoVerificationKey));
        assert(!vj_ir_matches_host_type(*module, verification, H::CryptoSigningKey));
        ir_builder_destroy(builder); ir_module_destroy(module);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    }
    {
        const char* source =
            "import { parse, stringify, isValid, parseValue, stringifyValue } from \"std.json\";"
            "func main() -> int { return 42; }";
        auto* arena = arena_create(4096); assert(arena);
        TypeContext types{}; assert(type_context_init(&types, arena));
        bool parse_error = false;
        auto* program = test_parse_program_llstar(source, arena, &parse_error);
        assert(program && !parse_error);
        auto* analyzer = semantic_analyzer_create(nullptr, &types, arena); assert(analyzer);
        analyzer->source_path = "tests/fixtures/cppJsonProtocolSource.vj";
        semantic_register_builtins(analyzer); assert(semantic_prepare_source_context(analyzer));
        assert(semantic_analyze(analyzer, program));
        using H = VJCompilerHostType;
        const auto* parse_host = symbol_table_lookup(analyzer->symbol_table, "_vjJsonParse");
        assert(parse_host && type_function_return(parse_host->type)->kind == TYPE_ANY);
        auto* enumeration = vj::semantic::resolve_compiler_host_nominal_type(
            static_cast<VJModuleLoader*>(analyzer->module_loader), H::JsonValue);
        assert(enumeration && enumeration->kind == TYPE_STRUCT && enumeration->as.structure.enum_declaration);
        assert(enumeration->as.structure.enum_declaration->variant_count == 7);
        auto* field = vj::semantic::resolve_compiler_host_nominal_type(
            static_cast<VJModuleLoader*>(analyzer->module_loader), H::JsonField);
        assert(field && field->kind == TYPE_STRUCT && field->as.structure.field_count == 2);
        std::string json_error;
        std::unordered_map<const Type*, uint32_t> json_nodes;
        const Type* json_roots[]{enumeration, field};
        auto json_graph = vj::engine::cpp::CheckedTypeGraph::capture_source(json_roots, json_error, &json_nodes);
        assert(json_graph);
        vj::engine::cpp::ValueStore json_values;
        auto json_layouts = vj::engine::cpp::CheckedAggregateLayouts::bind(*json_graph, json_values, json_error);
        assert(json_layouts);
        const auto json_node = json_nodes.at(enumeration), field_node = json_nodes.at(field);
        assert(vj::engine::cpp::JsonValueHost::bind_checked(json_node, field_node,
            *json_graph, *json_layouts, json_values, json_error));
        assert(!vj::engine::cpp::JsonValueHost::bind_checked(UINT32_MAX, field_node,
            *json_graph, *json_layouts, json_values, json_error));
        assert(!vj::engine::cpp::JsonValueHost::bind_checked(field_node, json_node,
            *json_graph, *json_layouts, json_values, json_error));
        auto* builder = ir_builder_create("json-host-contract"); assert(builder);
        assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
        auto* module = ir_builder_get_module(builder);
        IRType dynamic{}; dynamic.kind = IR_TYPE_ANY;
        IRType integer{}; integer.kind = IR_TYPE_I64;
        assert(vj_ir_matches_host_type(*module, &dynamic, H::Any));
        assert(!vj_ir_matches_host_type(*module, &integer, H::Any));
        ir_builder_destroy(builder); ir_module_destroy(module);
        semantic_analyzer_destroy(analyzer); type_context_destroy(&types); arena_destroy(arena);
    }
    test_checked_enum_constructor_rejects_wrong_payload();
    test_checked_recursive_enum_schema();
    test_http_host_type_resolution();
    test_host_publication_precedes_global_initializers();
    test_coalesce_array_literal_context();
    test_checked_binary_signatures();
    test_checked_task_signatures();
    test_complete_array_construction();
    test_wide_array_construction();
    test_complete_record_construction();
    test_wide_record_construction();
    IRModule* module = nullptr;
    IRType* optional = nullptr;
    IRType* recursive = nullptr;
    {
        auto* builder = ir_builder_create("checked-types");
        assert(builder);
        Type text{};
        text.kind = TYPE_STRING;
        Type binary{};
        binary.kind = TYPE_BYTES;
        auto* binary_ir = ir_builder_ast_type_to_ir(builder, &binary);
        assert(binary_ir && binary_ir->kind == IR_TYPE_BYTES);
        assert(ir_builder_ast_type_to_ir(builder, &binary) == binary_ir);
        assert(!vj::semantic::type_equal(&binary, &text));
        char binary_name[32]{};
        vj::semantic::type_to_string(&binary, binary_name, sizeof(binary_name));
        assert(std::string_view(binary_name) == "Bytes");
        Type optional_binary = binary;
        optional_binary.flags = type_flag_bits(TypeFlags::TYPE_FLAG_NULLABLE);
        auto* optional_binary_ir = ir_builder_ast_type_to_ir(builder, &optional_binary);
        assert(optional_binary_ir && optional_binary_ir->kind == IR_TYPE_NULLABLE);
        assert(optional_binary_ir->nullable_inner == binary_ir);
        Type nullable_text = text;
        nullable_text.flags = type_flag_bits(TypeFlags::TYPE_FLAG_NULLABLE);
        optional = ir_builder_ast_type_to_ir(builder, &nullable_text);
        assert(optional && optional->kind == IR_TYPE_NULLABLE);
        assert(optional->nullable_inner && optional->nullable_inner->kind == IR_TYPE_STRING);
        assert(ir_builder_ast_type_to_ir(builder, &nullable_text) == optional);
        Type null_type{};
        null_type.kind = TYPE_NULL;
        auto* null_ir = ir_builder_ast_type_to_ir(builder, &null_type);
        assert(null_ir && null_ir->kind == IR_TYPE_NULL);
        Type sum{};
        sum.kind = TYPE_UNION;
        Type array{};
        array.kind = TYPE_ARRAY;
        array.as.array = {&sum, -1};
        Type* alternatives[] = {&text, &null_type, &array};
        sum.as.union_type.variants = alternatives;
        sum.as.union_type.variant_count = 3;
        recursive = ir_builder_ast_type_to_ir(builder, &sum);
        assert(recursive && recursive->kind == IR_TYPE_UNION);
        assert(recursive->union_type.variant_count == 3);
        assert(recursive->union_type.variants[0]->kind == IR_TYPE_STRING);
        assert(recursive->union_type.variants[1]->kind == IR_TYPE_NULL);
        assert(recursive->union_type.variants[2]->kind == IR_TYPE_ARRAY);
        assert(recursive->union_type.variants[2]->array.element_type == recursive);
        assert(ir_builder_ast_type_to_ir(builder, &sum) == recursive);
        assert(!ir_builder_has_error(builder));
        module = ir_builder_get_module(builder);
        ir_builder_destroy(builder);
    }
    // Compiler source types and builder are gone; the module owns the graph.
    assert(optional->nullable_inner->kind == IR_TYPE_STRING);
    assert(recursive->union_type.variants[2]->array.element_type == recursive);
    ir_module_destroy(module);
    {
        auto* builder = ir_builder_create("invalid-types");
        Type sum{};
        sum.kind = TYPE_UNION;
        Type* missing[] = {nullptr};
        sum.as.union_type.variants = missing;
        sum.as.union_type.variant_count = 1;
        assert(!ir_builder_ast_type_to_ir(builder, &sum));
        assert(ir_builder_has_error(builder));
        ir_builder_destroy(builder);
    }
    assert(real_program_cfg_admissions != 0);
    std::printf("Complete source CFG admissions: %zu\n", real_program_cfg_admissions);
    std::printf("Unresolved source type inventory: values=%zu defined=%zu locals=%zu used=%zu\n",
        unresolved_source_values, unresolved_source_defined_values,
        unresolved_source_locals, unresolved_source_used_locals);
    assert(unresolved_source_defined_values == 0 && unresolved_source_used_locals == 0);
    for (const auto& [key, count] : unresolved_source_producers) {
        const auto& [opcode, storage, module, ordinal] = key;
        std::printf("Unresolved source producer: opcode=%u storage=%u module=%u ordinal=%u count=%zu\n",
            opcode, storage, module, ordinal, count);
    }
    std::puts("C++ checked type graph tests passed");
}
