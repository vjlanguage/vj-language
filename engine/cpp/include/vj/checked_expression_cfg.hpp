#ifndef VJ_CHECKED_EXPRESSION_CFG_HPP
#define VJ_CHECKED_EXPRESSION_CFG_HPP
#include <map>

#include "vj/checked_lambda_identity.hpp"

#include "vj/checked_function_tables.hpp"
#include "vj/checked_instance_type_view.hpp"
#include "vj/checked_program_literals.hpp"
#include "vj/ast.hpp"
#include "vj/symbol_table.hpp"
#include "vj/type.hpp"
#include "vj/checked_source_type.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/template_string.hpp"
#include "vj/value_store.hpp"
#include "vj/record_runtime.hpp"
#include "vj/array_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/integer_runtime.hpp"
#include "vj/any_runtime.hpp"
#include "vj/interface_runtime.hpp"
#include "vj/object_runtime.hpp"
#include "vj/component_string_contract.hpp"
#include "vj/language_runtime.hpp"
#include <bit>
#include <cstddef>
#include <array>
#include <cstring>
#include <functional>
#include <limits>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <unordered_set>
#include "vj/component_candidate_allocator.hpp"

namespace vj::engine::cpp {

struct CheckedExpressionVariantPayload final {
    std::uint32_t layout = 0;
    std::uint32_t type_root = 0;
    std::vector<const Type*> fields;
    std::vector<std::string> names;
};

// Initial direct producer component, not a complete source-function compiler.
// Input expression and parameter bindings must come from successful checking.
// Unsupported syntax rejects; this producer never invokes generic IR lowering.
template<class CaptureAllocator = std::allocator<VjCppScalarCfgCapture>,
         class CaptureTypeAllocator = std::allocator<std::uint32_t>>
class CheckedExpressionCfgImpl final {
    // Indexed uses belong to the current sealed body. Syntax is only used by
    // the raw diagnostic entry; indexed lowering never needs an AST address.
    struct ExpressionUse final {
        const ASTExpr* syntax = nullptr;
        std::optional<std::size_t> index;
        ExpressionUse(std::nullptr_t = nullptr) {}
        ExpressionUse(const ASTExpr* source) : syntax(source) {}
        explicit ExpressionUse(std::size_t identity) : index(identity) {}
        explicit operator bool() const { return index.has_value() || syntax; }
        const ASTExpr* operator->() const { return syntax; }
    };
public:
    using FunctionIdentities = std::unordered_map<const Symbol*, uint32_t>;
    using FunctionInstances = std::unordered_map<const Symbol*, std::vector<uint32_t>>;
    using InstanceSignatures = std::unordered_map<uint32_t, const Type*>;
    using ExternalCompletionDeclarations = std::unordered_set<const ASTDecl*>;
    using TypeIdentities = std::unordered_map<const Type*, uint32_t>;
    using HostTypes = std::unordered_map<uint32_t, const Type*>;
    static size_t global_default_count(const Type* type) {
        if (!type || type->kind != TypeKind::TYPE_FUNCTION) return 0;
        const auto& fn = type->as.function;
        const auto fixed = fn.param_count - size_t(fn.is_variadic);
        return fixed > fn.min_arity ? fixed - fn.min_arity : 0;
    }
    using GlobalIdentities = std::unordered_map<const Symbol*, uint32_t>;
    using LambdaIdentities = std::unordered_map<CheckedLambdaIdentity, uint32_t, CheckedLambdaIdentityHash>;
    using RecordLayouts = std::unordered_map<const Type*, uint32_t>;
    using VariantPayload = CheckedExpressionVariantPayload;
    using VariantPayloads = std::unordered_map<const Type*, std::vector<VariantPayload>>;
    static std::optional<uint32_t> storage_type(const Type* type, const RecordLayouts* layouts) {
        std::string error;
        CheckedExpressionCfgImpl producer(error); producer.layouts_ = layouts;
        return producer.value_type(type);
    }
    static std::optional<CheckedFunctionTables> lower_function(
        const CheckedTypedBody& body, const Type& signature, std::string& error,
        const FunctionIdentities* functions = nullptr, CheckedProgramLiterals* literals = nullptr,
        const RecordLayouts* layouts = nullptr,
        const LambdaIdentities* lambdas = nullptr, std::vector<VjCppScalarCfgCapture, CaptureAllocator>* capture_table = nullptr,
        const GlobalIdentities* globals = nullptr, const HostTypes* host_types = nullptr,
        const TypeIdentities* type_identities = nullptr, const VariantPayloads* variant_payloads = nullptr,
        std::vector<uint32_t, CaptureTypeAllocator>* capture_types = nullptr, CheckedInstanceTypeView* instance_types = nullptr,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {},
        const FunctionInstances* function_instances = nullptr,
        const InstanceSignatures* instance_signatures = nullptr,
        const ExternalCompletionDeclarations* external_completion_declarations = nullptr) {
        const auto& entry = body.function_entry;
        if (!entry.published || !body.owner || body.initializer_owner || entry.owner != body.owner) {
            error = "direct CFG function lacks its sealed callable entry"; return std::nullopt;
        }
        const CallableEntry callable{entry.formals, entry.root_statement_index, UINT32_MAX,
            entry.is_async, entry.is_variadic, entry.is_activity};
        return lower_callable(callable, signature, error, functions, literals, layouts, {},
            lambdas, capture_table, globals, host_types, type_identities, variant_payloads,
            capture_types, instance_types, &body, memory, function_instances, instance_signatures,
            external_completion_declarations);
    }

private:
    struct CallableEntry final {
        std::span<const CheckedLambdaFormal> formals;
        std::uint32_t statement_root = UINT32_MAX;
        std::uint32_t expression_root = UINT32_MAX;
        bool is_async = false;
        bool is_variadic = false;
        bool is_activity = false;
    };
    static std::optional<CheckedFunctionTables> lower_callable(
        const CallableEntry& function, const Type& signature, std::string& error,
        const FunctionIdentities* functions = nullptr, CheckedProgramLiterals* literals = nullptr,
        const RecordLayouts* layouts = nullptr,
        std::span<const CheckedCaptureRecord> captures = {},
        const LambdaIdentities* lambdas = nullptr, std::vector<VjCppScalarCfgCapture, CaptureAllocator>* capture_table = nullptr,
        const GlobalIdentities* globals = nullptr, const HostTypes* host_types = nullptr,
        const TypeIdentities* type_identities = nullptr, const VariantPayloads* variant_payloads = nullptr,
        std::vector<uint32_t, CaptureTypeAllocator>* capture_types = nullptr, CheckedInstanceTypeView* instance_types = nullptr,
        const CheckedTypedBody* typed_body = nullptr,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {},
        const FunctionInstances* function_instances = nullptr,
        const InstanceSignatures* instance_signatures = nullptr,
        const ExternalCompletionDeclarations* external_completion_declarations = nullptr) {
        error.clear();
        const bool expression_root = function.expression_root != UINT32_MAX;
        if (!typed_body || signature.kind != TypeKind::TYPE_FUNCTION ||
            function.is_activity || signature.as.function.type_param_count ||
            function.is_variadic != signature.as.function.is_variadic ||
            (function.is_variadic && signature.as.function.param_count == 0) ||
            signature.as.function.param_count != function.formals.size() ||
            function.formals.size() > UINT32_MAX ||
            (!function.formals.empty() && !signature.as.function.param_types) ||
            (expression_root
                ? (function.statement_root != UINT32_MAX || function.expression_root >= typed_body->expressions.size())
                : function.statement_root >= typed_body->statements.size())) {
            error = "direct CFG requires a checked callable entry";
            return std::nullopt;
        }
        CheckedExpressionCfgImpl producer(error, memory);
        producer.instance_types_ = instance_types;
        producer.typed_body_ = typed_body;
        if (instance_types && instance_types->body() != typed_body) {
            error = "direct CFG instance view belongs to another checked body"; return std::nullopt;
        }
        producer.functions_ = functions;
        producer.function_instances_ = function_instances;
        producer.instance_signatures_ = instance_signatures;
        producer.external_completion_declarations_ = external_completion_declarations;
        producer.globals_ = globals; producer.host_types_ = host_types; producer.type_identities_ = type_identities;
        producer.lambdas_ = lambdas; producer.capture_table_ = capture_table; producer.capture_types_ = capture_types;
        producer.literals_ = literals;
        producer.layouts_ = layouts; producer.variant_payloads_ = variant_payloads;
        const auto* completion = signature.as.function.return_type;
        if (function.is_async) {
            if (!completion || completion->kind != TypeKind::TYPE_TASK || !completion->as.task.result_type) {
                error = "direct CFG async function requires a checked Task result"; return std::nullopt;
            }
            completion = completion->as.task.result_type;
        }
        producer.tables_.descriptor.asynchronous = function.is_async ? 1U : 0U;
        const auto result_type = producer.value_type(completion);
        if (!result_type) { error = "direct CFG function completion type is not implemented"; return std::nullopt; }
        producer.result_type_ = *result_type;
        producer.completion_type_ = completion;
        for (size_t index = 0; index < function.formals.size(); ++index) {
            const auto& formal = function.formals[index];
            const auto* binding = formal.binding;
            const auto type = producer.value_type(binding ? binding->type : nullptr);
            if (!type || *type == VJ_CPP_SCALAR_VOID || !producer.same_checked_type(signature.as.function.param_types[index], producer.resolve_type(formal.type)) ||
                !producer.same_checked_type(producer.resolve_type(formal.type), producer.resolve_type(binding->type)) ||
                producer.locals_.contains(binding)) {
                error = "direct CFG parameter lacks a unique matching checked identity at index " +
                    std::to_string(index) + " (binding kind=" +
                    (binding && binding->type ? std::to_string(static_cast<unsigned>(binding->type->kind)) : "absent") +
                    ", signature kind=" + (signature.as.function.param_types[index] ?
                    std::to_string(static_cast<unsigned>(signature.as.function.param_types[index]->kind)) : "absent") + ")";
                char binding_text[512] = {}, signature_text[512] = {};
                if (binding && binding->type) type_to_string(binding->type, binding_text, sizeof(binding_text));
                if (signature.as.function.param_types[index]) type_to_string(
                    signature.as.function.param_types[index], signature_text, sizeof(signature_text));
                error += " binding_type=";
                error += binding_text;
                error += " signature_type=";
                error += signature_text;
                return std::nullopt;
            }
            const auto slot = producer.next_local_++;
            producer.locals_.emplace(binding, slot);
            if (formal.alias && (!type_equal(producer.resolve_type(formal.alias->type), producer.resolve_type(formal.type)) ||
                !producer.locals_.emplace(formal.alias, slot).second)) {
                error = "direct CFG formal alias lacks unique matching storage identity";
                return std::nullopt;
            }
            producer.tables_.parameters.push_back({UINT32_MAX, *type, slot});
            const auto formal_source = producer.source_type(producer.resolve_type(formal.type));
            if (formal_source && !formal_source->nullable &&
                (formal_source->type->kind == TypeKind::TYPE_ARRAY ||
                 (formal_source->type->kind == TypeKind::TYPE_STRUCT &&
                  !formal_source->type->as.structure.enum_declaration))) {
                producer.aggregate_parameter_slots_.push_back(static_cast<uint32_t>(index));
            }
        }
        if (captures.size() > UINT32_MAX - producer.next_local_) {
            error = "direct CFG capture slots exceed ABI limits"; return std::nullopt;
        }
        for (const auto& capture : captures) {
            const auto* binding = capture.binding;
            if (binding && globals && globals->contains(binding)) {
                ++producer.next_local_;
                continue;
            }
            const auto type = producer.value_type(binding ? binding->type : nullptr);
            if (!binding || !type || *type == VJ_CPP_SCALAR_VOID || producer.locals_.contains(binding)) {
                error = "direct CFG capture requires a unique checked value identity";
                return std::nullopt;
            }
            const auto slot = producer.next_local_++;
            producer.locals_.emplace(binding, slot);
            producer.capture_slots_.push_back(slot);
            // Declare every environment slot, including captures used only by nested code.
            VjCppScalarCfgInstruction load{};
            load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL; load.result_type = *type; load.local_slot = slot;
            const auto loaded = producer.emit(load);
            if (!loaded) return std::nullopt;
            if (producer.type_identities_) {
                const auto found = producer.type_identities_->find(producer.resolve_type(binding->type));
                if (found == producer.type_identities_->end()) { error = "direct CFG capture load lacks an owned canonical type anchor"; return std::nullopt; }
                if (*loaded >= producer.tables_.value_type_roots.size()) producer.tables_.value_type_roots.resize(*loaded + 1);
                producer.tables_.value_type_roots[*loaded] = found->second;
            }
        }
        for (size_t index = 0; index < function.formals.size(); ++index) {
            const auto* type = signature.as.function.param_types[index];
            if (producer.value_type(type) != VJ_CPP_SCALAR_HANDLE) continue;
            VjCppScalarCfgInstruction load{};
            load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL; load.result_type = VJ_CPP_SCALAR_HANDLE;
            load.local_slot = static_cast<uint32_t>(index);
            const auto input = producer.emit(load);
            if (!input) return std::nullopt;
            if (producer.type_identities_) {
                const auto found = producer.type_identities_->find(type);
                if (found == producer.type_identities_->end()) {
                    char description[512] = {};
                    type_to_string(type, description, sizeof(description));
                    error = std::string("direct CFG parameter load lacks an owned canonical type anchor (type=") +
                        description + ")";
                    return std::nullopt;
                }
                if (*input >= producer.tables_.value_type_roots.size()) producer.tables_.value_type_roots.resize(*input + 1);
                producer.tables_.value_type_roots[*input] = found->second;
            }
            const auto copied = producer.copy_local_value(type, *input);
            if (!copied) return std::nullopt;
            producer.store(static_cast<uint32_t>(index), VJ_CPP_SCALAR_HANDLE, *copied);
        }
        if (expression_root) {
            if (!producer.same_checked_type(producer.sealed_expression_type(function.expression_root), completion)) {
                error = "direct CFG expression callable lacks matching completion type";
                return std::nullopt;
            }
            const auto value = producer.sealed_expression(function.expression_root, 0);
            if (!value) return std::nullopt;
            const auto copied = producer.copy_local_value(completion, *value, true);
            if (!copied) return std::nullopt;
            producer.blocks_[producer.active_].terminator =
                {VJ_CPP_TERMINATOR_RETURN, *copied, 0, 0, *result_type, 0};
            producer.terminated_ = true;
        } else if (!producer.statement(nullptr, 0, function.statement_root)) return std::nullopt;
        producer.elide_readonly_aggregate_parameter_copies();
        if (!producer.terminated_ && *result_type == VJ_CPP_SCALAR_VOID) {
            producer.blocks_[producer.active_].terminator =
                {VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0};
            producer.terminated_ = true;
        }
        if (!producer.terminated_) {
            if (error.empty()) error = "direct CFG scalar function has no return";
            return std::nullopt;
        }
        if (instance_types && instance_types->failed()) {
            error = "direct CFG instance type resolution failed"; return std::nullopt;
        }
        return producer.finish(*result_type);
    }

public:
    static std::optional<CheckedFunctionTables> lower_global_initializer(
        const Symbol& global, const CheckedTypedBody& body, std::string& error,
        const GlobalIdentities& globals,
        const FunctionIdentities* functions, CheckedProgramLiterals* literals,
        const RecordLayouts* layouts,
        const LambdaIdentities* lambdas, std::vector<VjCppScalarCfgCapture, CaptureAllocator>* captures,
        const HostTypes* host_types = nullptr, const TypeIdentities* type_identities = nullptr,
        const VariantPayloads* variant_payloads = nullptr, std::vector<uint32_t, CaptureTypeAllocator>* capture_types = nullptr, CheckedInstanceTypeView* instance_types = nullptr,
        const GlobalIdentities* initialized_string_literals = nullptr,
        const FunctionInstances* function_instances = nullptr,
        const InstanceSignatures* instance_signatures = nullptr) {
        error.clear();
        CheckedExpressionCfgImpl producer(error);
        producer.instance_types_ = instance_types;
        producer.typed_body_ = &body;
        if (instance_types && instance_types->body() != &body) {
            error = "direct CFG initializer view belongs to another checked body"; return std::nullopt;
        }
        if (!global.declaration || body.owner || body.initializer_owner != global.declaration ||
            body.root_expression_index >= body.expressions.size() ||
            !globals.contains(&global) ||
            !type_equal(producer.resolve_type(global.type), producer.sealed_expression_type(body.root_expression_index))) {
            error = "direct CFG global initializer lacks a checked storage identity"; return std::nullopt;
        }
        producer.instance_types_ = instance_types;
        producer.initialized_string_literals_ = initialized_string_literals;
        producer.globals_ = &globals; producer.functions_ = functions; producer.host_types_ = host_types;
        producer.function_instances_ = function_instances;
        producer.instance_signatures_ = instance_signatures;
        producer.type_identities_ = type_identities; producer.variant_payloads_ = variant_payloads;
        producer.literals_ = literals;
        producer.layouts_ = layouts; producer.lambdas_ = lambdas; producer.capture_table_ = captures; producer.capture_types_ = capture_types;
        const auto type = producer.value_type(global.type);
        if (!type || *type == VJ_CPP_SCALAR_VOID) {
            error = "direct CFG global initializer has no storable type"; return std::nullopt;
        }
        const auto input = producer.sealed_expression(body.root_expression_index, 0);
        if (!input) return std::nullopt;
        const auto copied = producer.copy_local_value(global.type, *input, true);
        if (!copied) return std::nullopt;
        VjCppScalarCfgInstruction write{};
        write.opcode = VJ_CPP_OPCODE_STORE_GLOBAL; write.result = UINT32_MAX;
        write.result_type = *type; write.left = *copied; write.local_slot = globals.at(&global);
        if (!producer.store_global(write, global.type)) return std::nullopt;
        producer.blocks_[producer.active_].terminator =
            {VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0};
        return producer.finish(VJ_CPP_SCALAR_VOID);
    }

    static std::optional<CheckedFunctionTables> lower_lambda(
        const CheckedTypedBody& body, std::uint32_t structure_index, std::string& error,
        const FunctionIdentities* functions = nullptr, CheckedProgramLiterals* literals = nullptr,
        const RecordLayouts* layouts = nullptr,
        const LambdaIdentities* lambdas = nullptr, std::vector<VjCppScalarCfgCapture, CaptureAllocator>* capture_table = nullptr,
        const GlobalIdentities* globals = nullptr, const HostTypes* host_types = nullptr,
        const TypeIdentities* type_identities = nullptr, const VariantPayloads* variant_payloads = nullptr,
        std::vector<uint32_t, CaptureTypeAllocator>* capture_types = nullptr, CheckedInstanceTypeView* instance_types = nullptr,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {},
        const FunctionInstances* function_instances = nullptr,
        const InstanceSignatures* instance_signatures = nullptr,
        const ExternalCompletionDeclarations* external_completion_declarations = nullptr) {
        if (structure_index >= body.expression_structures.size()) {
            error = "direct CFG lambda lacks its sealed structure identity"; return std::nullopt;
        }
        const auto& lambda = body.expression_structures[structure_index];
        if (lambda.kind != ASTExprType::EXPR_LAMBDA ||
            lambda.lambda_formals.size() != lambda.lambda_parameter_count) {
            error = "direct CFG lambda lacks its sealed callable entry"; return std::nullopt;
        }
        const auto* signature = instance_types ? instance_types->resolve(lambda.checked_type) : lambda.checked_type;
        if (!signature) { error = "direct CFG lambda instance type resolution failed"; return std::nullopt; }
        const CallableEntry callable{lambda.lambda_formals,
            lambda.lambda_body_statement_index, lambda.lambda_body_expression_index,
            lambda.lambda_asynchronous};
        return lower_callable(callable, *signature, error, functions, literals, layouts,
            lambda.captures, lambdas, capture_table, globals, host_types, type_identities,
            variant_payloads, capture_types, instance_types, &body, memory,
            function_instances, instance_signatures, external_completion_declarations);
    }

private:
    struct Block {
        std::vector<VjCppScalarCfgInstruction, ComponentCandidateAllocator<VjCppScalarCfgInstruction>> instructions;
        VjCppScalarCfgTerminator terminator{};
        std::uint32_t exception_handler = 0;
        explicit Block(const std::shared_ptr<ComponentCandidateMemory>& memory)
            : instructions(ComponentCandidateAllocator<VjCppScalarCfgInstruction>{memory}) {}
    };
    explicit CheckedExpressionCfgImpl(std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {})
        : memory_(memory), value_source_types_(resource_for(memory)), error_(error), tables_(memory),
          blocks_(ComponentCandidateAllocator<Block>{memory}), bindings_(resource_for(memory)),
          locals_(resource_for(memory)), active_typed_expression_ids_(resource_for(memory)),
          fresh_owned_values_(resource_for(memory)), aggregate_parameter_slots_(resource_for(memory)),
          capture_slots_(resource_for(memory)), loops_(resource_for(memory)),
          finally_sites_(resource_for(memory)),
          value_scalars_(resource_for(memory)) {
        blocks_.emplace_back(memory_);
    }
    static std::pmr::memory_resource* resource_for(const std::shared_ptr<ComponentCandidateMemory>& memory) {
        return memory ? static_cast<std::pmr::memory_resource*>(memory.get())
                      : std::pmr::get_default_resource();
    }
    bool collect_interface_methods(const Type* interface_type,
        std::pmr::vector<const TypeInterfaceMethod*>& methods,
        std::pmr::vector<const Type*>& visited) {
        const auto* resolved = resolve_type(interface_type);
        if (!resolved || resolved->kind != TypeKind::TYPE_INTERFACE) return false;
        if (std::find(visited.begin(), visited.end(), resolved) != visited.end()) return true;
        visited.push_back(resolved);
        for (const Type* base : vj::TypeView(resolved).interface_bases())
            if (!collect_interface_methods(base, methods, visited)) return false;
        for (const TypeInterfaceMethod& method : vj::TypeView(resolved).interface_methods()) {
            auto existing = std::find_if(methods.begin(), methods.end(), [&](const auto* candidate) {
                return candidate && candidate->name && method.name &&
                    candidate->name_length == method.name_length &&
                    std::string_view(candidate->name, candidate->name_length) ==
                        std::string_view(method.name, method.name_length);
            });
            if (existing != methods.end()) {
                const auto* prior = *existing;
                if (!prior || prior->param_count != method.param_count ||
                    (prior->param_count && (!prior->param_types || !method.param_types)) ||
                    !same_checked_type(prior->return_type, method.return_type)) {
                    error_ = "direct CFG inherited interface methods have conflicting signatures";
                    return false;
                }
                for (size_t index = 0; index < method.param_count; ++index) {
                    if (!same_checked_type(prior->param_types[index], method.param_types[index])) {
                        error_ = "direct CFG inherited interface methods have conflicting signatures";
                        return false;
                    }
                }
                continue;
            }
            methods.push_back(&method);
        }
        return true;
    }
    bool bind_interface_implementation_type(const Type* pattern, const Type* actual,
        std::pmr::vector<std::pair<const Type*, const Type*>>& bindings) const {
        pattern = resolve_type(pattern);
        actual = resolve_type(actual);
        if (!pattern || !actual) return false;
        if (pattern->kind == TypeKind::TYPE_VAR) {
            if (!pattern->as.var.origin) return false;
            for (const auto& [variable, value] : bindings)
                if (variable && variable->as.var.origin == pattern->as.var.origin)
                    return same_checked_type(value, actual);
            bindings.emplace_back(pattern, actual);
            return true;
        }
        const auto pattern_view = vj::TypeView(pattern);
        const auto actual_view = vj::TypeView(actual);
        const auto* pattern_array = pattern_view.as_array();
        const auto* actual_array = actual_view.as_array();
        if (pattern_array || actual_array) {
            return pattern_array && actual_array && pattern_array->size == actual_array->size &&
                bind_interface_implementation_type(pattern_array->element_type,
                                                   actual_array->element_type, bindings);
        }
        const auto* pattern_struct = pattern_view.as_struct();
        const auto* actual_struct = actual_view.as_struct();
        if (pattern_struct || actual_struct) {
            if (!pattern_struct || !actual_struct ||
                !vj::semantic::type_struct_same_declaration(pattern, actual)) return false;
            if (pattern_struct->applied_arg_count || actual_struct->applied_arg_count) {
                if (pattern_struct->applied_arg_count != actual_struct->applied_arg_count ||
                    !pattern_struct->applied_args || !actual_struct->applied_args) return false;
                for (size_t index = 0; index < pattern_struct->applied_arg_count; ++index)
                    if (!bind_interface_implementation_type(pattern_struct->applied_args[index],
                            actual_struct->applied_args[index], bindings)) return false;
                return true;
            }
        }
        return same_checked_type(pattern, actual);
    }
    bool matches_interface_implementation_type(const Type* implementation,
        const Type* expected, const std::pmr::vector<std::pair<const Type*, const Type*>>& bindings) const {
        implementation = resolve_type(implementation);
        expected = resolve_type(expected);
        if (!implementation || !expected) return false;
        if (implementation->kind == TypeKind::TYPE_VAR) {
            if (!implementation->as.var.origin) return false;
            for (const auto& [variable, value] : bindings)
                if (variable && variable->as.var.origin == implementation->as.var.origin)
                    return same_checked_type(value, expected);
            return same_checked_type(implementation, expected);
        }
        const auto implementation_view = vj::TypeView(implementation);
        const auto expected_view = vj::TypeView(expected);
        const auto* implementation_array = implementation_view.as_array();
        const auto* expected_array = expected_view.as_array();
        if (implementation_array || expected_array) {
            return implementation_array && expected_array &&
                implementation_array->size == expected_array->size &&
                matches_interface_implementation_type(implementation_array->element_type,
                    expected_array->element_type, bindings);
        }
        const auto* implementation_struct = implementation_view.as_struct();
        const auto* expected_struct = expected_view.as_struct();
        if (implementation_struct || expected_struct) {
            if (!implementation_struct || !expected_struct ||
                !vj::semantic::type_struct_same_declaration(implementation, expected) ||
                implementation_struct->applied_arg_count != expected_struct->applied_arg_count)
                return false;
            for (size_t index = 0; index < implementation_struct->applied_arg_count; ++index)
                if (!matches_interface_implementation_type(
                        implementation_struct->applied_args[index],
                        expected_struct->applied_args[index], bindings)) return false;
            return true;
        }
        return same_checked_type(implementation, expected);
    }
    bool interface_implementation_matches(const Type* implementation_type,
        const Type* concrete_type, const TypeInterfaceMethod& method) {
        const auto* function = resolve_type(implementation_type);
        if (!function || function->kind != TypeKind::TYPE_FUNCTION ||
            function->as.function.is_variadic != method.is_variadic ||
            (function->as.function.param_count && !function->as.function.param_types) ||
            (method.param_count && !method.param_types) || !method.return_type) return false;
        const bool has_receiver = function->as.function.param_count == method.param_count + 1;
        const size_t parameter_offset = has_receiver ? 1 : 0;
        if (function->as.function.param_count != method.param_count + parameter_offset) return false;
        std::pmr::vector<std::pair<const Type*, const Type*>> bindings(resource_for(memory_));
        if (has_receiver && !bind_interface_implementation_type(
                function->as.function.param_types[0], concrete_type, bindings)) return false;
        if (!matches_interface_implementation_type(function->as.function.return_type,
                method.return_type, bindings)) return false;
        for (size_t index = 0; index < method.param_count; ++index)
            if (!matches_interface_implementation_type(
                    function->as.function.param_types[index + parameter_offset],
                    method.param_types[index], bindings)) return false;
        return true;
    }
    void elide_readonly_aggregate_parameter_copies() {
        if (aggregate_parameter_slots_.empty()) return;
        auto* resource = memory_ ? static_cast<std::pmr::memory_resource*>(memory_.get())
                                 : std::pmr::get_default_resource();
        std::pmr::unordered_set<uint32_t> parameter_slots(resource);
        parameter_slots.insert(aggregate_parameter_slots_.begin(), aggregate_parameter_slots_.end());
        struct Candidate { size_t block = 0, copy = 0, load = 0, store = 0; };
        std::pmr::vector<Candidate> candidates(resource);
        std::pmr::unordered_set<uint32_t> matched(resource);
        std::pmr::unordered_set<uint32_t> parameter_values(resource);
        for (const auto& block : blocks_)
            for (const auto& instruction : block.instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL &&
                    parameter_slots.contains(instruction.local_slot))
                    parameter_values.insert(instruction.result);
        const auto argument_uses_parameter = [&](const VjCppScalarCfgInstruction& instruction) {
            if (instruction.first_call_argument > tables_.call_arguments.size() ||
                instruction.call_argument_count > tables_.call_arguments.size() - instruction.first_call_argument)
                return true;
            for (std::uint32_t offset = 0; offset < instruction.call_argument_count; ++offset)
                if (parameter_values.contains(
                        tables_.call_arguments[instruction.first_call_argument + offset].value)) return true;
            return false;
        };
        bool safe = true;
        for (size_t block_index = 0; block_index < blocks_.size() && safe; ++block_index) {
            auto& instructions = blocks_[block_index].instructions;
            for (size_t index = 0; index < instructions.size(); ++index) {
                const auto& instruction = instructions[index];
                const bool aggregate_copy =
                    (instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                     instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE) &&
                    instruction.immediate == 4 && instruction.call_argument_count == 1;
                if (aggregate_copy) {
                    if (index == 0 || index + 1 >= instructions.size()) { safe = false; break; }
                    const auto& load = instructions[index - 1];
                    const auto& store = instructions[index + 1];
                    if (load.opcode != VJ_CPP_OPCODE_LOAD_LOCAL ||
                        instruction.first_call_argument >= tables_.call_arguments.size() ||
                        tables_.call_arguments[instruction.first_call_argument].value != load.result ||
                        !parameter_slots.contains(load.local_slot) ||
                        store.opcode != VJ_CPP_OPCODE_STORE_LOCAL ||
                        store.local_slot != load.local_slot || store.left != instruction.result) { safe = false; break;
                    }
                    matched.insert(load.local_slot);
                    candidates.push_back({block_index, index, index - 1, index + 1});
                    continue;
                }
                // A borrowed parameter is valid only while the function stays in
                // the read-only, synchronous subset. Writes, closure/global
                // escapes, indirect calls, and suspension would require an
                // ownership transfer and therefore retain the defensive copy.
                switch (instruction.opcode) {
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
                    if (!argument_uses_parameter(instruction)) break;
                    if (instruction.immediate != static_cast<int64_t>(RecordOperation::Read) &&
                        instruction.immediate != static_cast<int64_t>(RecordOperation::BorrowRead)) { safe = false; }
                    break;
                case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                    if (!argument_uses_parameter(instruction)) break;
                    if (instruction.immediate != static_cast<int64_t>(ArrayOperation::Read) &&
                        instruction.immediate != static_cast<int64_t>(ArrayOperation::BorrowRead) &&
                        instruction.immediate != static_cast<int64_t>(ArrayOperation::Length)) { safe = false; }
                    break;
                case VJ_CPP_OPCODE_CALL_HOST:
                    if (!argument_uses_parameter(instruction)) break;
                    if (!ComponentStringContract::supports(
                            static_cast<VJCompilerHostIdentity>(instruction.host_function_ordinal)) ||
                        ComponentStringContract::allocates(
                            static_cast<VJCompilerHostIdentity>(instruction.host_function_ordinal))) { safe = false; }
                    break;
                case VJ_CPP_OPCODE_STORE_LOCAL:
                    // Scalar loop/state stores are harmless. A store back to
                    // an aggregate parameter would mutate the borrowed value;
                    // the normalization candidate above is handled before
                    // this switch and is therefore still rewritable.
                    if (parameter_slots.contains(instruction.local_slot) &&
                        !(index > 0 &&
                          (instructions[index - 1].opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                           instructions[index - 1].opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE) &&
                          instructions[index - 1].immediate == 4 &&
                          instructions[index - 1].result == instruction.left)) { safe = false;
                    }
                    if (!parameter_slots.contains(instruction.local_slot) &&
                        parameter_values.contains(instruction.left)) { safe = false; }
                    break;
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                    if (!argument_uses_parameter(instruction)) break; safe = false; break;
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                case VJ_CPP_OPCODE_LOAD_GLOBAL:
                case VJ_CPP_OPCODE_STORE_GLOBAL:
                case VJ_CPP_OPCODE_RESUME_VALUE:
                    if (argument_uses_parameter(instruction) ||
                        parameter_values.contains(instruction.left) ||
                        parameter_values.contains(instruction.right)) { safe = false; }
                    break;
                default: break;
                }
            }
            const auto kind = blocks_[block_index].terminator.kind;
            if (kind == VJ_CPP_TERMINATOR_SUSPEND || kind >= VJ_CPP_TERMINATOR_FAILURE) { safe = false; }
            if (kind == VJ_CPP_TERMINATOR_RETURN && parameter_values.contains(blocks_[block_index].terminator.value)) { safe = false; }
        }
        if (!safe || matched.size() != parameter_slots.size() ||
            candidates.size() != aggregate_parameter_slots_.size()) { return; }
        for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
            auto& instructions = blocks_[it->block].instructions;
            auto& copy = instructions[it->copy];
            fresh_owned_values_.erase(copy.result);
            copy.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
            copy.result_type = VJ_CPP_SCALAR_HANDLE;
            copy.local_slot = instructions[it->load].local_slot;
            copy.left = copy.right = UINT32_MAX;
            copy.first_call_argument = copy.call_argument_count = 0;
            instructions[it->store].left = copy.result;
        }
    }
    bool validate_local_initialization() {
        // Forward must analysis: a local is initialized at a merge only when
        // every reachable predecessor initializes it. Stores generate facts;
        // loop back edges and suspension use the same graph edges as execution.
        using State = std::pmr::vector<uint64_t>;
        auto* resource = memory_ ? static_cast<std::pmr::memory_resource*>(memory_.get())
                                 : std::pmr::get_default_resource();
        const auto words = (static_cast<size_t>(next_local_) + 63) / 64;
        const auto mark = [](State& state, uint32_t slot) { state[slot / 64] |= uint64_t{1} << (slot % 64); };
        const auto contains = [](const State& state, uint32_t slot) { return (state[slot / 64] & (uint64_t{1} << (slot % 64))) != 0; };
        std::pmr::vector<std::pmr::vector<uint32_t>> successors(resource), predecessors(resource);
        successors.resize(blocks_.size());
        predecessors.resize(blocks_.size());
        for (uint32_t block = 0; block < blocks_.size(); ++block) {
            const auto& term = blocks_[block].terminator;
            const auto edge = [&](uint32_t target) {
                if (target >= blocks_.size()) return false;
                successors[block].push_back(target); predecessors[target].push_back(block); return true;
            };
            if (term.kind == VJ_CPP_TERMINATOR_BRANCH || term.kind == VJ_CPP_TERMINATOR_SUSPEND) {
                if (!edge(term.first_block)) { fail("direct CFG initialization edge is invalid"); return false; }
            } else if (term.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH ||
                       term.kind == VJ_CPP_TERMINATOR_TRY || term.kind == VJ_CPP_TERMINATOR_CATCH_MATCH) {
                if (!edge(term.first_block) || !edge(term.second_block)) { fail("direct CFG initialization edge is invalid"); return false; }
            } else if (term.kind != VJ_CPP_TERMINATOR_RETURN && term.kind != VJ_CPP_TERMINATOR_FAILURE &&
                       term.kind != VJ_CPP_TERMINATOR_RETHROW && term.kind != VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP) {
                fail("direct CFG initialization terminator is invalid"); return false;
            }
            if (blocks_[block].exception_handler && !edge(blocks_[block].exception_handler - 1)) {
                fail("direct CFG initialization handler is invalid"); return false;
            }
        }
        std::pmr::vector<uint8_t> reachable(blocks_.size(), 0, resource);
        std::pmr::vector<uint32_t> queue(resource); queue.push_back(0); reachable[0] = 1;
        for (size_t cursor = 0; cursor < queue.size(); ++cursor)
            for (auto target : successors[queue[cursor]])
                if (!reachable[target]) { reachable[target] = 1; queue.push_back(target); }
        State entry(words, 0, resource);
        for (const auto& parameter : tables_.parameters) mark(entry, parameter.local_slot);
        for (auto slot : capture_slots_) mark(entry, slot);
        std::pmr::vector<State> inputs(resource), outputs(resource);
        inputs.reserve(blocks_.size()); outputs.reserve(blocks_.size());
        for (size_t i = 0; i < blocks_.size(); ++i) {
            inputs.emplace_back(words, UINT64_MAX);
            outputs.emplace_back(words, UINT64_MAX);
        }
        std::pmr::vector<uint32_t> work(queue, resource);
        std::pmr::vector<uint8_t> pending(reachable, resource);
        for (size_t cursor = 0; cursor < work.size(); ++cursor) {
            const auto block = work[cursor]; pending[block] = 0;
            State input(words, UINT64_MAX, resource);
            if (block == 0) input = entry;
            for (auto predecessor : predecessors[block]) if (reachable[predecessor])
                for (size_t word = 0; word < words; ++word) input[word] &= outputs[predecessor][word];
            State output(input, resource);
            for (const auto& instruction : blocks_[block].instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                    if (instruction.local_slot >= next_local_) { fail("direct CFG initialization store slot is invalid"); return false; }
                    mark(output, instruction.local_slot);
                }
            inputs[block] = std::move(input);
            if (output != outputs[block]) {
                outputs[block] = std::move(output);
                for (auto successor : successors[block]) if (!pending[successor]) {
                    pending[successor] = 1; work.push_back(successor);
                }
            }
        }
        for (auto block : queue) {
            State state(inputs[block], resource);
            for (const auto& instruction : blocks_[block].instructions) {
                if (instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL &&
                    (instruction.local_slot >= next_local_ || !contains(state, instruction.local_slot))) {
                    fail("direct CFG local read is not definitely initialized"); return false;
                }
                if (instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                    if (!capture_table_ || instruction.reserved > capture_table_->size() ||
                        instruction.reserved2 > capture_table_->size() - instruction.reserved) {
                        fail("direct CFG initialization capture table is invalid"); return false;
                    }
                    for (uint32_t i = 0; i < instruction.reserved2; ++i) {
                        const auto slot = (*capture_table_)[instruction.reserved + i].source_local_slot;
                        if (slot >= next_local_ || !contains(state, slot)) {
                            fail("direct CFG closure capture is not definitely initialized"); return false;
                        }
                    }
                }
                if (instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) mark(state, instruction.local_slot);
            }
        }
        return true;
    }
    std::optional<CheckedFunctionTables> finish(uint32_t type) {
        if (!validate_local_initialization()) return std::nullopt;
        for (uint32_t id = 0; id < blocks_.size(); ++id) {
            const auto& block = blocks_[id];
            if (block.instructions.size() > UINT32_MAX - tables_.instructions.size()) {
                error_ = "direct CFG instruction table exceeds ABI limits";
                return std::nullopt;
            }
            tables_.blocks.push_back({id,
                static_cast<uint32_t>(tables_.instructions.size()),
                static_cast<uint32_t>(block.instructions.size()), block.terminator, block.exception_handler});
            tables_.instructions.insert(tables_.instructions.end(),
                block.instructions.begin(), block.instructions.end());
        }
        tables_.value_type_roots.resize(value_scalars_.size());
        tables_.local_type_roots.resize(next_local_);
        if (type_identities_) {
            // Constants and other scalar producer instructions do not carry a
            // source Type pointer through expression(). Their frame slots still
            // need the same admitted canonical root as every other SSA value;
            // derive it once from the published scalar kind instead of leaving
            // an unshaped zero root for the runtime to discover later.
            const auto scalar_root = [&](std::uint32_t scalar) -> std::uint32_t {
                TypeKind expected = TypeKind::TYPE_UNKNOWN;
                switch (scalar) {
                    case VJ_CPP_SCALAR_BOOL: expected = TypeKind::TYPE_BOOL; break;
                    case VJ_CPP_SCALAR_INT: expected = TypeKind::TYPE_INT; break;
                    case VJ_CPP_SCALAR_FLOAT: expected = TypeKind::TYPE_FLOAT; break;
                    case VJ_CPP_SCALAR_STRING: expected = TypeKind::TYPE_STRING; break;
                    case VJ_CPP_SCALAR_VOID: expected = TypeKind::TYPE_VOID; break;
                    default: break;
                }
                if (expected == TypeKind::TYPE_UNKNOWN) return 0;
                // Primitive roots are structural identities, not nominal
                // declarations.  Deferred lowering can see several checked
                // Bool/Int/etc. nodes from different source arenas; treating
                // those equivalent primitive roots as an ambiguity leaves
                // compiler-produced results (for example variant `Is`) with
                // root zero and no executable frame shape.  Select the stable
                // lowest admitted identity for the primitive kind.  Nominal
                // and aggregate values still require their exact owner/layout
                // identity through the source-type path below.
                std::uint32_t found = 0;
                for (const auto& [source, identity] : *type_identities_) {
                    const auto address = reinterpret_cast<std::uintptr_t>(source);
                    if (!source || address < alignof(Type) || address % alignof(Type) != 0) {
                        error_ = "direct CFG type identity table contains an invalid semantic type pointer";
                        return 0;
                    }
                    const auto checked = source_type(source);
                    if (!checked || checked->nullable || !checked->type ||
                        checked->type->kind != expected) continue;
                    if (!found || identity < found) found = identity;
                }
                return found;
            };
            for (const auto& instruction : tables_.instructions) {
                if (instruction.result == UINT32_MAX ||
                    instruction.result >= tables_.value_type_roots.size() ||
                    tables_.value_type_roots[instruction.result]) continue;
                tables_.value_type_roots[instruction.result] = scalar_root(instruction.result_type);
                if (!error_.empty()) return std::nullopt;
            }
            for (const auto& [value, source] : value_source_types_) {
                if (value >= tables_.value_type_roots.size() || !source) continue;
                auto found = type_identities_->find(resolve_type(source));
                if (found == type_identities_->end()) {
                    auto match = type_identities_->end();
                    for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                        if (!type_equal(resolve_type(candidate->first), resolve_type(source))) continue;
                        if (match != type_identities_->end()) { match = type_identities_->end(); break; }
                        match = candidate;
                    }
                    found = match;
                }
                if (found != type_identities_->end()) tables_.value_type_roots[value] = found->second;
                else {
                    char name[256]{};
                    type_to_string(resolve_type(source), name, sizeof(name));
                    error_ = std::string("direct CFG host result lacks an admitted type root: ") + name;
                    return std::nullopt;
                }
            }
            for (const auto& [binding, slot] : locals_) {
                const auto found = type_identities_->find(resolve_type(binding->type));
                if (found == type_identities_->end()) {
                    error_ = "direct CFG local lacks an owned canonical type anchor";
                    return std::nullopt;
                }
                tables_.local_type_roots[slot] = found->second;
            }
            // Scoped bindings (if-let and loop patterns) are intentionally
            // removed from `locals_` when their lexical region ends. Their
            // physical slots still exist in the frame, so retain the exact
            // root carried by the value stored into each slot.
            for (const auto& instruction : tables_.instructions) {
                if (instruction.opcode != VJ_CPP_OPCODE_STORE_LOCAL ||
                    instruction.local_slot >= tables_.local_type_roots.size() ||
                    instruction.left >= tables_.value_type_roots.size()) continue;
                const auto root = tables_.value_type_roots[instruction.left];
                if (root) tables_.local_type_roots[instruction.local_slot] = root;
            }
            for (std::size_t instruction_index = 0; instruction_index < tables_.instructions.size(); ++instruction_index) {
                const auto& instruction = tables_.instructions[instruction_index];
                if (instruction.result != UINT32_MAX && instruction.result < tables_.value_type_roots.size() &&
                    instruction.result_type != VJ_CPP_SCALAR_VOID && !tables_.value_type_roots[instruction.result]) {
                    error_ = "direct CFG result root missing after scalar derivation (result=" +
                        std::to_string(instruction.result) + ", type=" + std::to_string(instruction.result_type) +
                        ", opcode=" + std::to_string(instruction.opcode) +
                        ", instruction=" + std::to_string(instruction_index) +
                        ", host_module=" + std::to_string(instruction.host_module_index) +
                        ", host_ordinal=" + std::to_string(instruction.host_function_ordinal) +
                        ", immediate=" + std::to_string(instruction.immediate) +
                        ", layout=" + std::to_string(instruction.local_slot) +
                        ", arguments=" + std::to_string(instruction.call_argument_count) +
                        ", source_type=" + (value_source_types_.contains(instruction.result) ? "yes" : "no") +
                        ", identities=" + std::to_string(type_identities_->size()) + ")";
                    return std::nullopt;
                }
            }
        }
        tables_.descriptor.value_count = static_cast<uint32_t>(value_scalars_.size());
        tables_.descriptor.local_count = next_local_;
        // A finished CFG always starts at the producer's entry block. The
        // lazy declaration uses VJ_CPP_LAZY_FUNCTION_ENTRY explicitly; leaving
        // this field at its zero-initialized sentinel would publish a real
        // lowered body as lazy and make the next function-plan gate reject it.
        tables_.descriptor.entry_block = 0;
        tables_.descriptor.result_type = type;
        return std::move(tables_);
    }
    std::optional<std::uint32_t> copy_array_tail(const Type* array_type, const Type* element_type,
                                                 std::uint32_t layout, std::uint32_t owner_value,
                                                 std::size_t prefix) {
        const auto item_type = value_type(element_type);
        if (!item_type || *item_type == VJ_CPP_SCALAR_VOID || next_local_ > UINT32_MAX - 2)
            { fail("direct CFG array rest type is unsupported"); return std::nullopt; }
        VjCppScalarCfgInstruction constant{};
        constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
        constant.result_type = VJ_CPP_SCALAR_INT;
        constant.immediate = static_cast<std::int64_t>(prefix);
        const auto start = emit(constant);
        constant.immediate = 1;
        const auto one = emit(constant);
        const uint32_t source_args[]{owner_value};
        const auto length = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Length),
            layout, VJ_CPP_SCALAR_INT, source_args, array_runtime_module);
        const auto empty = publish_checked_root(aggregate_call(
            static_cast<std::uint32_t>(ArrayOperation::Construct), layout,
            VJ_CPP_SCALAR_HANDLE, {}, array_runtime_module), array_type);
        if (!start || !one || !length || !empty) return std::nullopt;
        const auto index_slot = next_local_++, rest_slot = next_local_++;
        store(index_slot, VJ_CPP_SCALAR_INT, *start);
        store(rest_slot, VJ_CPP_SCALAR_HANDLE, *empty);
        const auto header = new_block(), body = new_block(), exit = new_block();
        if (!header || !body || !exit) return std::nullopt;
        jump(active_, *header); active_ = *header;
        VjCppScalarCfgInstruction load{};
        load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
        load.result_type = VJ_CPP_SCALAR_INT;
        load.local_slot = index_slot;
        const auto index = emit(load);
        if (!index) return std::nullopt;
        VjCppScalarCfgInstruction compare{};
        compare.opcode = VJ_CPP_OPCODE_LESS_THAN_INT;
        compare.result_type = VJ_CPP_SCALAR_BOOL;
        compare.left = *index; compare.right = *length;
        const auto condition = emit(compare);
        if (!condition) return std::nullopt;
        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
            *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
        active_ = *body;
        const uint32_t read_args[]{owner_value, *index};
        const auto item = publish_checked_root(aggregate_call(
            static_cast<std::uint32_t>(ArrayOperation::Read), layout,
            *item_type, read_args, array_runtime_module), element_type);
        VjCppScalarCfgInstruction load_rest{};
        load_rest.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
        load_rest.result_type = VJ_CPP_SCALAR_HANDLE;
        load_rest.local_slot = rest_slot;
        const auto current = publish_checked_root(emit(load_rest), array_type);
        if (!item || !current) return std::nullopt;
        const uint32_t append_args[]{*current, *item};
        const auto appended = publish_checked_root(aggregate_call(
            static_cast<std::uint32_t>(ArrayOperation::Append), layout,
            VJ_CPP_SCALAR_HANDLE, append_args, array_runtime_module), array_type);
        if (!appended) return std::nullopt;
        store(rest_slot, VJ_CPP_SCALAR_HANDLE, *appended);
        VjCppScalarCfgInstruction increment{};
        increment.opcode = VJ_CPP_OPCODE_ADD_INT;
        increment.result_type = VJ_CPP_SCALAR_INT;
        increment.left = *index; increment.right = *one;
        const auto next = emit(increment);
        if (!next) return std::nullopt;
        store(index_slot, VJ_CPP_SCALAR_INT, *next);
        jump(active_, *header); active_ = *exit;
        const auto result = publish_checked_root(emit(load_rest), array_type);
        return result;
    }

    bool bind_destructuring_pattern(std::uint32_t root, const Type* type,
                                    std::uint32_t value, bool declare) {
        auto visit = [&](auto&& self, std::uint32_t pattern_index, const Type* owner_type,
                         std::uint32_t owner_value, std::size_t pattern_depth) -> bool {
            if (pattern_depth > 512 || pattern_index >= typed_body_->patterns.size())
                { fail("direct CFG destructuring assignment pattern is invalid"); return false; }
            const auto& pattern = typed_body_->patterns[pattern_index];
            if (!pattern.type || !same_checked_type(pattern.type, owner_type))
                { fail("direct CFG destructuring assignment pattern type is inconsistent"); return false; }
            switch (pattern.kind) {
                case ASTPatternKind::PATTERN_WILDCARD: return true;
                case ASTPatternKind::PATTERN_IDENTIFIER: {
                    const auto* binding = pattern.binding;
                    const auto scalar_type = value_type(pattern.type);
                    if (!binding || !scalar_type || *scalar_type == VJ_CPP_SCALAR_VOID ||
                        !same_checked_type(binding->type, pattern.type))
                        { fail("direct CFG destructuring lacks its checked local binding"); return false; }
                    auto local = locals_.find(binding);
                    if (declare) {
                        if (local != locals_.end() || next_local_ == UINT32_MAX)
                            { fail("direct CFG destructuring declaration has a duplicate local"); return false; }
                        local = locals_.emplace(binding, next_local_++).first;
                    } else if (local == locals_.end()) {
                        fail("direct CFG destructuring assignment lacks its checked local target"); return false;
                    }
                    const auto copied = declare ? copy_local_value(binding->type, owner_value, true)
                                                : std::optional<std::uint32_t>{owner_value};
                    if (!copied) return false;
                    store(local->second, *scalar_type, *copied);
                    return true;
                }
                case ASTPatternKind::PATTERN_ARRAY:
                case ASTPatternKind::PATTERN_TUPLE: {
                    const auto resolved = source_type(pattern.type);
                    if (!resolved || resolved->nullable || !resolved->type ||
                        resolved->type->kind != TypeKind::TYPE_ARRAY ||
                        !layouts_ ||
                        !layouts_->contains(pattern.type))
                        { fail("direct CFG destructuring assignment array shape is unsupported"); return false; }
                    const auto layout = layouts_->at(pattern.type);
                    for (std::size_t index = 0; index < pattern.variant_element_indices.size(); ++index) {
                        const auto child_index = pattern.variant_element_indices[index];
                        if (child_index >= typed_body_->patterns.size())
                            { fail("direct CFG destructuring assignment array child is invalid"); return false; }
                        const auto& child = typed_body_->patterns[child_index];
                        const auto item_type = value_type(child.type);
                        if (!item_type || *item_type == VJ_CPP_SCALAR_VOID)
                            { fail("direct CFG destructuring assignment array element type is unsupported"); return false; }
                        VjCppScalarCfgInstruction index_value{};
                        index_value.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                        index_value.result_type = VJ_CPP_SCALAR_INT;
                        index_value.immediate = static_cast<std::int64_t>(index);
                        const auto element = emit(index_value);
                        if (!element) return false;
                        const uint32_t arguments[]{owner_value, *element};
                        const auto item = publish_checked_root(aggregate_call(
                            static_cast<std::uint32_t>(ArrayOperation::Read), layout, *item_type,
                            arguments, array_runtime_module), child.type);
                        if (!item || !self(self, child_index, child.type, *item, pattern_depth + 1))
                            return false;
                    }
                    if (pattern.variant_inner_has_rest) {
                        if (pattern.variant_inner_index >= typed_body_->patterns.size())
                            { fail("direct CFG array rest pattern is missing"); return false; }
                        const auto& rest = typed_body_->patterns[pattern.variant_inner_index];
                        if (rest.kind != ASTPatternKind::PATTERN_WILDCARD) {
                            const auto result = copy_array_tail(pattern.type,
                                resolved->type->as.array.element_type, layout, owner_value,
                                pattern.variant_element_indices.size());
                            if (!result || !self(self, pattern.variant_inner_index, rest.type, *result, pattern_depth + 1))
                                return false;
                        }
                    }
                    return true;
                }
                case ASTPatternKind::PATTERN_STRUCT: {
                    const auto resolved = source_type(pattern.type);
                    if (resolved && !resolved->nullable && resolved->type &&
                        (resolved->type->kind == TypeKind::TYPE_OBJECT ||
                         resolved->type->kind == TypeKind::TYPE_UNKNOWN)) {
                        if (!literals_ || pattern.variant_field_names.size() != pattern.variant_field_pattern_indices.size() ||
                            (pattern.variant_inner_has_rest &&
                             (pattern.variant_inner_index >= typed_body_->patterns.size() ||
                              typed_body_->patterns[pattern.variant_inner_index].kind != ASTPatternKind::PATTERN_WILDCARD)))
                            { fail("direct CFG object destructuring lacks its checked fields"); return false; }
                        for (std::size_t index = 0; index < pattern.variant_field_names.size(); ++index) {
                            const auto child_index = pattern.variant_field_pattern_indices[index];
                            if (child_index >= typed_body_->patterns.size())
                                { fail("direct CFG object destructuring field is invalid"); return false; }
                            const auto key_id = literals_->append(pattern.variant_field_names[index], error_);
                            if (!key_id) return false;
                            VjCppScalarCfgInstruction key{};
                            key.opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
                            key.result_type = VJ_CPP_SCALAR_STRING;
                            key.immediate = static_cast<std::int64_t>(*key_id);
                            const auto key_value = emit(key);
                            if (!key_value) return false;
                            const uint32_t arguments[]{owner_value, *key_value};
                            const auto& child = typed_body_->patterns[child_index];
                            const auto item = publish_checked_root(aggregate_call(
                                static_cast<std::uint32_t>(ObjectOperation::Read), 0,
                                VJ_CPP_SCALAR_HANDLE, arguments, object_runtime_module), child.type);
                            if (!item || !self(self, child_index, child.type, *item, pattern_depth + 1))
                                return false;
                        }
                        return true;
                    }
                    if (!resolved || resolved->nullable || !resolved->type ||
                        resolved->type->kind != TypeKind::TYPE_STRUCT ||
                        (pattern.variant_inner_has_rest &&
                         (pattern.variant_inner_index >= typed_body_->patterns.size() ||
                          typed_body_->patterns[pattern.variant_inner_index].kind != ASTPatternKind::PATTERN_WILDCARD)) ||
                        pattern.variant_field_names.size() != pattern.variant_field_pattern_indices.size() ||
                        !layouts_ || !layouts_->contains(pattern.type))
                        { fail("direct CFG destructuring assignment record shape is unsupported"); return false; }
                    const auto& record = resolved->type->as.structure;
                    if (record.field_count && !record.fields)
                        { fail("direct CFG destructuring assignment record lacks its declaration"); return false; }
                    for (std::size_t index = 0; index < pattern.variant_field_names.size(); ++index) {
                        const auto found = std::find_if(record.fields, record.fields + record.field_count,
                            [&](const TypeField& field) {
                                return field.name && std::string_view(field.name, field.name_length) ==
                                    pattern.variant_field_names[index];
                            });
                        if (found == record.fields + record.field_count)
                            { fail("direct CFG destructuring assignment record field is unknown"); return false; }
                        const auto child_index = pattern.variant_field_pattern_indices[index];
                        if (child_index >= typed_body_->patterns.size())
                            { fail("direct CFG destructuring assignment record child is invalid"); return false; }
                        const auto& child = typed_body_->patterns[child_index];
                        const auto item_type = value_type(child.type);
                        if (!item_type || *item_type == VJ_CPP_SCALAR_VOID)
                            { fail("direct CFG destructuring assignment record field type is unsupported"); return false; }
                        const auto field_index = static_cast<std::uint32_t>(found - record.fields);
                        VjCppScalarCfgInstruction position{};
                        position.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                        position.result_type = VJ_CPP_SCALAR_INT;
                        position.immediate = field_index;
                        const auto field = emit(position);
                        if (!field) return false;
                        const uint32_t arguments[]{owner_value, *field};
                        const auto item = publish_checked_root(aggregate_call(
                            static_cast<std::uint32_t>(RecordOperation::Read), layouts_->at(pattern.type),
                            *item_type, arguments), child.type);
                        if (!item || !self(self, child_index, child.type, *item, pattern_depth + 1))
                            return false;
                    }
                    return true;
                }
                default:
                    fail("direct CFG destructuring assignment pattern kind is unsupported"); return false;
            }
        };
        return visit(visit, root, type, value, 0);
    }

    bool statement(const ASTStmt* node, size_t depth,
                   std::optional<std::size_t> sealed_id = std::nullopt) {
        if (typed_body_ && !sealed_id) {
            fail("direct CFG sealed statement lacks its indexed identity"); return false;
        }
        if ((!node && !(typed_body_ && sealed_id)) || depth > 512) {
            fail("direct CFG statement is missing or too deeply nested"); return false;
        }
        if (terminated_) return true; // Full source checking precedes executable lowering.
        const auto* sealed_statement = typed_body_ && sealed_id
            ? typed_statement_structure(*sealed_id) : nullptr;
        if (typed_body_ && !sealed_statement) {
            return fail("direct CFG typed body is missing a sealed statement topology (kind=" +
                (node ? std::to_string(static_cast<unsigned>(node->type)) : "unknown") + ", line=" +
                (node ? std::to_string(node->location.line) : "0") + ", column=" +
                (node ? std::to_string(node->location.column) : "0") + ", offset=" +
                (node ? std::to_string(node->location.offset) : "0") + ", has_value=" +
                std::to_string(node && node->type == ASTStmtType::STMT_RETURN &&
                    node->as.return_stmt.value ? 1 : 0) + ", owner=" +
                std::string(typed_body_->owner && typed_body_->owner->name
                    ? typed_body_->owner->name : "<unknown>",
                    typed_body_->owner ? typed_body_->owner->name_length : 0) + ")"), false;
        }
        using enum ASTStmtType;
        const auto statement_kind = sealed_statement ? sealed_statement->kind : node->type;
        switch (statement_kind) {
            case STMT_BLOCK:
                if (!sealed_statement && (node->as.block.workflow_control != ASTWorkflowControlKind::AST_WORKFLOW_CONTROL_NONE ||
                    (node->as.block.count && !node->as.block.statements))) {
                    fail("direct CFG workflow or malformed block is not implemented"); return false;
                }
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_BLOCK) {
                        fail("direct CFG block topology kind mismatch"); return false;
                    }
                    for (size_t index = 0; index < structure->child_statement_indices.size(); ++index) {
                        const auto child_index = structure->child_statement_indices[index];
                        if (child_index == UINT32_MAX || child_index >= typed_body_->statements.size()) {
                            fail("direct CFG block child index is invalid"); return false;
                        }
                        if (!statement(nullptr, depth + 1, child_index)) return false;
                    }
                } else {
                    for (size_t index = 0; index < node->as.block.count; ++index)
                        if (!statement(node->as.block.statements[index], depth + 1)) return false;
                }
                return true;
            case STMT_EMPTY: return true;
            case STMT_EXPRESSION: {
                ExpressionUse expression_node = sealed_statement ? nullptr : node->as.expression.expr;
                std::optional<std::size_t> expression_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_EXPRESSION || structure->primary_expression_index == UINT32_MAX) {
                        fail("direct CFG expression statement topology is incomplete"); return false;
                    }
                    expression_node = typed_statement_expression(structure, structure->primary_expression_index);
                    expression_id = sealed_expression_id(structure->primary_expression_index);
                    if (!expression_id) {
                        fail("direct CFG expression statement lacks its sealed expression identity"); return false;
                    }
                }
                return expression_id ? sealed_expression(*expression_id, depth + 1).has_value()
                    : expression(expression_node, depth + 1).has_value();
            }
            case STMT_DECL: {
                if (sealed_statement && sealed_statement->declaration_kind == ASTDeclType::DECL_DESTRUCTURE) {
                    const auto initializer_id = sealed_expression_id(sealed_statement->declaration_initializer_expression_index);
                    if (!typed_body_ || !initializer_id || sealed_statement->pattern_index >= typed_body_->patterns.size()) {
                        fail("direct CFG destructuring declaration lacks its checked initializer or pattern"); return false;
                    }
                    const auto* type = sealed_expression_type(*initializer_id);
                    const auto value = sealed_expression(*initializer_id, depth + 1);
                    return type && value && bind_destructuring_pattern(sealed_statement->pattern_index, type, *value, true);
                }
                const auto* structure = sealed_statement;
                const auto* declaration = structure ? structure->declaration : node->as.decl_stmt.decl;
                if (structure) {
                    if (structure->kind != STMT_DECL || !structure->declaration_binding || !structure->declaration_type) {
                        fail("direct CFG declaration statement topology is incomplete"); return false;
                    }
                }
                if (structure ? structure->declaration_kind != ASTDeclType::DECL_VARIABLE
                              : !declaration || declaration->type != ASTDeclType::DECL_VARIABLE) {
                    fail("direct CFG local declaration is not implemented"); return false;
                }
                const auto* variable = structure ? nullptr : &declaration->as.var;
                const auto* binding = structure ? structure->declaration_binding : variable->checked_binding;
                const auto* declared_type = structure ? structure->declaration_type : (binding ? binding->type : nullptr);
                ExpressionUse initializer = structure ? nullptr : variable->initializer;
                if (structure) initializer = typed_statement_expression(structure, structure->declaration_initializer_expression_index);
                const auto initializer_id = structure
                    ? sealed_expression_id(structure->declaration_initializer_expression_index) : std::nullopt;
                if (binding && binding->name && std::string_view(binding->name) == "_") {
                    if (!initializer_id && !initializer) return true;
                    return initializer_id ? sealed_expression(*initializer_id, depth + 1).has_value()
                        : expression(initializer, depth + 1).has_value();
                }
                const auto type = value_type(declared_type);
                const auto* initializer_type = structure && initializer_id
                    ? sealed_expression_type(*initializer_id) : expression_type(initializer);
                if (!type || *type == VJ_CPP_SCALAR_VOID || locals_.contains(binding) ||
                    ((initializer_id || initializer) && !same_checked_type(initializer_type, declared_type)) || next_local_ == UINT32_MAX) {
                    fail("direct CFG local lacks a unique checked identity and initializer"); return false;
                }
                if (!initializer) {
                    locals_.emplace(binding, next_local_++);
                    return true;
                }
                const auto initial = initializer_id ? sealed_expression(*initializer_id, depth + 1)
                    : expression(initializer, depth + 1);
                if (!initial) return false;
                const auto slot = next_local_++;
                locals_.emplace(binding, slot);
                const auto copied = copy_local_value(binding->type, *initial, true);
                if (!copied) return false;
                store(slot, *type, *copied);
                return true;
            }
            case STMT_IF: {
                const auto* branch = sealed_statement ? nullptr : &node->as.if_stmt;
                ExpressionUse condition_node = sealed_statement ? nullptr : branch->condition;
                ExpressionUse binding_value_node = sealed_statement ? nullptr : branch->binding_value;
                std::optional<std::size_t> condition_id;
                std::optional<std::size_t> binding_value_id;
                const ASTStmt* then_branch_node = sealed_statement ? nullptr : branch->then_branch;
                const ASTStmt* else_branch_node = sealed_statement ? nullptr : branch->else_branch;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_IF || structure->child_statement_indices.empty()) {
                        fail("direct CFG if statement topology is incomplete"); return false;
                    }
                    condition_node = structure->conditional_has_binding ? nullptr :
                        typed_statement_expression(structure, structure->primary_expression_index);
                    binding_value_node = structure->conditional_has_binding
                        ? typed_statement_expression(structure, structure->secondary_expression_index) : nullptr;
                    condition_id = structure->conditional_has_binding ? std::nullopt
                        : sealed_expression_id(structure->primary_expression_index);
                    binding_value_id = structure->conditional_has_binding
                        ? sealed_expression_id(structure->secondary_expression_index) : std::nullopt;
                    then_branch_node = nullptr;
                    else_branch_node = nullptr;
                }
                const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                std::optional<uint32_t> condition;
                std::optional<uint32_t> binding_slot;
                const Symbol* if_let_binding = nullptr;
                const Type* if_let_type = nullptr;
                std::optional<uint32_t> if_let_value;
                std::optional<uint32_t> if_let_identity;
                const bool has_binding = sealed_statement ? sealed_statement->conditional_has_binding : branch->binding_name != nullptr;
                if (has_binding || binding_value_node) {
                    const auto* binding = sealed_statement ? sealed_statement->conditional_binding : branch->checked_binding;
                    const auto optional = binding_value_id ? sealed_expression_type(*binding_value_id)
                        : expression_type(binding_value_node);
                    const auto resolved = source_type(optional);
                    const auto resolved_binding = source_type(binding ? binding->type : nullptr);
                    const auto binding_type = value_type(binding ? binding->type : nullptr);
                    const bool dynamic_boxed = resolved && !resolved->nullable &&
                        (resolved->type->kind == TypeKind::TYPE_ANY || resolved->type->kind == TypeKind::TYPE_OBJECT);
                    if (!has_binding || (!binding_value_node && !binding_value_id) ||
                        (!then_branch_node && !(sealed_statement && statement_child_id(sealed_statement, 0))) ||
                        !binding || !optional || !resolved || !resolved_binding ||
                        (!resolved->nullable && !dynamic_boxed) ||
                        !binding_type || *binding_type == VJ_CPP_SCALAR_VOID ||
                        resolved_binding->type->kind != resolved->type->kind ||
                        resolved_binding->type->id != resolved->type->id || resolved_binding->nullable ||
                        locals_.contains(binding) ||
                        next_local_ == UINT32_MAX) {
                        fail("direct CFG if-let lacks a checked optional binding"); return false;
                    }
                    const auto identity = optional_identity(optional);
                    if (!identity) return false;
                    const auto value = binding_value_id ? sealed_expression(*binding_value_id, depth + 1)
                        : expression(binding_value_node, depth + 1);
                    if (!value) return false;
                    const uint32_t present_args[]{*value};
                    condition = aggregate_call(static_cast<uint32_t>(OptionalOperation::HasValue),
                        *identity, VJ_CPP_SCALAR_BOOL, present_args, optional_runtime_module);
                    if (!condition) return false;
                    if_let_binding = binding;
                    if_let_type = binding->type;
                    if_let_value = value;
                    if_let_identity = identity;
                } else {
                    const auto* condition_type = condition_id ? sealed_expression_type(*condition_id)
                        : expression_type(condition_node);
                    if ((!condition_node && !condition_id) || scalar(condition_type) != VJ_CPP_SCALAR_BOOL) {
                        fail("direct CFG if requires a checked boolean condition"); return false;
                    }
                    condition = condition_id ? sealed_expression(*condition_id, depth + 1)
                        : expression(condition_node, depth + 1);
                    if (!condition) return false;
                }
                const auto then_block = new_block();
                const auto else_block = new_block();
                if (!then_block || !else_block) return false;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                    *condition, *then_block, *else_block, VJ_CPP_SCALAR_VOID, 0};
                active_ = *then_block;
                terminated_ = false;
                if (if_let_binding) {
                    const auto binding_type = value_type(if_let_type);
                    if (!binding_type) {
                        fail("direct CFG if-let binding lost its checked value type"); return false;
                    }
                    const uint32_t unwrap_args[]{*if_let_value};
                    const auto unwrapped = publish_checked_root(aggregate_call(static_cast<uint32_t>(OptionalOperation::Unwrap),
                        *if_let_identity, *binding_type, unwrap_args, optional_runtime_module), if_let_type);
                    if (!unwrapped) return false;
                    binding_slot = next_local_++;
                    locals_.emplace(if_let_binding, *binding_slot);
                    VjCppScalarCfgInstruction store_value{};
                    store_value.opcode = VJ_CPP_OPCODE_STORE_LOCAL;
                    store_value.result = UINT32_MAX;
                    store_value.result_type = *binding_type;
                    store_value.left = *unwrapped;
                    store_value.local_slot = *binding_slot;
                    blocks_[active_].instructions.push_back(store_value);
                }
                if (!statement(then_branch_node, depth + 1,
                        sealed_statement ? statement_child_id(sealed_statement, 0) : std::nullopt)) return false;
                const auto then_exit = active_;
                const bool then_terminated = terminated_;
                active_ = *else_block;
                terminated_ = false;
                locals_ = outer_locals;
                if ((else_branch_node || (sealed_statement && statement_child_id(sealed_statement, 1))) && !statement(else_branch_node, depth + 1,
                        sealed_statement ? statement_child_id(sealed_statement, 1) : std::nullopt)) return false;
                const auto else_exit = active_;
                const bool else_terminated = terminated_;
                if (then_terminated && else_terminated) { terminated_ = true; return true; }
                const auto merge = new_block();
                if (!merge) return false;
                if (!then_terminated) jump(then_exit, *merge);
                if (!else_terminated) jump(else_exit, *merge);
                active_ = *merge;
                terminated_ = false;
                locals_ = outer_locals;
                return true;
            }
            case STMT_FOR: {
                const auto* loop = sealed_statement ? nullptr : &node->as.for_stmt;
                ExpressionUse condition_node = sealed_statement ? nullptr : loop->condition;
                ExpressionUse increment_node = sealed_statement ? nullptr : loop->increment;
                std::optional<std::size_t> condition_id;
                std::optional<std::size_t> increment_id;
                const ASTStmt* init_node = sealed_statement ? nullptr : loop->init;
                const ASTStmt* body_node = sealed_statement ? nullptr : loop->body;
                std::optional<std::size_t> init_id;
                std::optional<std::size_t> body_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_FOR || structure->child_statement_indices.empty()) {
                        fail("direct CFG for statement topology is incomplete"); return false;
                    }
                    condition_node = typed_statement_expression(structure, structure->primary_expression_index);
                    increment_node = typed_statement_expression(structure, structure->secondary_expression_index);
                    condition_id = sealed_expression_id(structure->primary_expression_index);
                    increment_id = sealed_expression_id(structure->secondary_expression_index);
                    init_id = structure->child_statement_indices.size() > 1
                        ? statement_child_id(sealed_statement, 0) : std::nullopt;
                    body_id = statement_child_id(sealed_statement, structure->child_statement_indices.size() - 1);
                }
                const auto* condition_type = condition_id ? sealed_expression_type(*condition_id)
                    : expression_type(condition_node);
                if ((!body_node && !body_id) || (condition_node && scalar(condition_type) != VJ_CPP_SCALAR_BOOL)) {
                    fail("direct CFG C-style for requires a checked boolean condition");
                    return false;
                }
                const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                if ((init_node || init_id) && !statement(init_node, depth + 1, init_id)) return false;
                const auto loop_locals = decltype(locals_)(locals_, resource_for(memory_));
                const auto header = new_block(), body = new_block(), latch = new_block(), exit = new_block();
                if (!header || !body || !latch || !exit) return false;
                jump(active_, *header);
                active_ = *header;
                std::optional<uint32_t> condition;
                if (condition_node) {
                    condition = condition_id ? sealed_expression(*condition_id, depth + 1)
                        : expression(condition_node, depth + 1);
                } else {
                    VjCppScalarCfgInstruction truth{};
                    truth.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT;
                    truth.result_type = VJ_CPP_SCALAR_BOOL;
                    truth.immediate = 1;
                    condition = emit(truth);
                }
                if (!condition) return false;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                    *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                active_ = *body;
                terminated_ = false;
                locals_ = loop_locals;
                loops_.push_back({*latch, *exit, finally_sites_.size()});
                if (!statement(body_node, depth + 1, body_id)) return false;
                if (!terminated_) jump(active_, *latch);
                loops_.pop_back();
                locals_ = loop_locals;
                active_ = *latch;
                terminated_ = false;
                if (increment_id ? !sealed_expression(*increment_id, depth + 1)
                    : (increment_node && !expression(increment_node, depth + 1))) return false;
                jump(active_, *header);
                active_ = *exit;
                terminated_ = false;
                locals_ = outer_locals;
                return true;
            }
            case STMT_FOR_IN: {
                using enum ASTPatternKind;
                const auto* loop = sealed_statement ? nullptr : &node->as.for_in;
                ExpressionUse range_start = sealed_statement ? nullptr : loop->iterable;
                ExpressionUse range_end = sealed_statement ? nullptr : loop->range_end;
                std::optional<std::size_t> range_start_id;
                std::optional<std::size_t> range_end_id;
                const ASTPattern* pattern_node = sealed_statement ? nullptr : loop->pattern;
                const ASTStmt* body_node = sealed_statement ? nullptr : loop->body;
                std::optional<std::size_t> body_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_FOR_IN || structure->child_statement_indices.empty() || structure->pattern_index == UINT32_MAX) {
                        fail("direct CFG for-in statement topology is incomplete"); return false;
                    }
                    range_start = typed_statement_expression(structure, structure->range_start_expression_index);
                    range_end = typed_statement_expression(structure, structure->range_end_expression_index);
                    range_start_id = sealed_expression_id(structure->range_start_expression_index);
                    range_end_id = sealed_expression_id(structure->range_end_expression_index);
                    body_id = statement_child_id(sealed_statement, 0);
                }
                const auto* sealed_pattern = typed_body_ && sealed_statement->pattern_index < typed_body_->patterns.size()
                    ? &typed_body_->patterns[sealed_statement->pattern_index] : nullptr;
                if (typed_body_ && !sealed_pattern) {
                    fail("direct CFG for-in statement lacks its sealed pattern"); return false;
                }
                const bool has_loop_pattern = typed_body_ ? sealed_pattern != nullptr : pattern_node != nullptr;
                const auto* loop_binding = typed_body_ ? sealed_pattern->binding : pattern_binding(pattern_node);
                const auto* loop_pattern_type = typed_body_ ? resolve_type(sealed_pattern->type) : pattern_type(pattern_node);
                const auto pattern_kind = typed_body_ ? sealed_pattern->kind :
                    (pattern_node ? pattern_node->kind : PATTERN_WILDCARD);
                bool range_inclusive = sealed_statement ? sealed_statement->range_inclusive : loop->range_inclusive;
                if (!sealed_statement && !range_end && range_start && range_start->type == ASTExprType::EXPR_BINARY &&
                    (range_start->as.binary.op == ASTTokenKind::DOT_DOT ||
                     range_start->as.binary.op == ASTTokenKind::DOT_DOT_EQ)) {
                    range_end = range_start->as.binary.right;
                    range_inclusive = range_start->as.binary.op == ASTTokenKind::DOT_DOT_EQ;
                    range_start = range_start->as.binary.left;
                }
                if (range_end) {
                    const auto start_type = scalar(range_start_id ? sealed_expression_type(*range_start_id)
                        : (range_start ? expression_type(range_start) : nullptr));
                    const auto end_type = scalar(range_end_id ? sealed_expression_type(*range_end_id)
                        : expression_type(range_end));
                    const auto* binding = loop_binding;
                    const auto item_type = value_type(loop_pattern_type);
                    if ((!range_start && !range_start_id) || (!body_node && !body_id) || !has_loop_pattern || !start_type || !end_type ||
                        *start_type != VJ_CPP_SCALAR_INT || *end_type != VJ_CPP_SCALAR_INT ||
                        !item_type || *item_type != VJ_CPP_SCALAR_INT ||
                        (pattern_kind != PATTERN_IDENTIFIER && pattern_kind != PATTERN_WILDCARD) ||
                        (pattern_kind == PATTERN_IDENTIFIER &&
                            (!binding || locals_.contains(binding) ||
                             !same_checked_type(binding->type, loop_pattern_type))) ||
                        next_local_ > UINT32_MAX - 2) {
                        fail("direct CFG integer range iteration lacks a checked binding contract");
                        return false;
                    }
                    const auto start = range_start_id ? sealed_expression(*range_start_id, depth + 1)
                        : expression(range_start, depth + 1);
                    const auto end = range_end_id ? sealed_expression(*range_end_id, depth + 1)
                        : expression(range_end, depth + 1);
                    if (!start || !end) return false;
                    const uint32_t index_slot = next_local_++;
                    const uint32_t item_slot = next_local_++;
                    store(index_slot, VJ_CPP_SCALAR_INT, *start);
                    VjCppScalarCfgInstruction one{};
                    one.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                    one.result_type = VJ_CPP_SCALAR_INT;
                    one.immediate = 1;
                    const auto increment = emit(one);
                    if (!increment) return false;
                    const auto header = new_block(), body = new_block(), latch = new_block(), exit = new_block();
                    if (!header || !body || !latch || !exit) return false;
                    jump(active_, *header);
                    active_ = *header;
                    VjCppScalarCfgInstruction load{};
                    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
                    load.result_type = VJ_CPP_SCALAR_INT;
                    load.local_slot = index_slot;
                    const auto index = emit(load);
                    if (!index) return false;
                    VjCppScalarCfgInstruction compare{};
                    compare.opcode = VJ_CPP_OPCODE_LESS_THAN_INT;
                    compare.result_type = VJ_CPP_SCALAR_BOOL;
                    if (range_inclusive) {
                        compare.left = *end;
                        compare.right = *index;
                    } else {
                        compare.left = *index;
                        compare.right = *end;
                    }
                    auto condition = emit(compare);
                    if (!condition) return false;
                    if (range_inclusive) {
                        VjCppScalarCfgInstruction negate{};
                        negate.opcode = VJ_CPP_OPCODE_NOT_BOOL;
                        negate.result_type = VJ_CPP_SCALAR_BOOL;
                        negate.left = *condition;
                        condition = emit(negate);
                        if (!condition) return false;
                    }
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                        *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                    const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                    active_ = *body;
                    terminated_ = false;
                    if (binding) {
                        locals_.emplace(binding, item_slot);
                        VjCppScalarCfgInstruction current{};
                        current.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
                        current.result_type = VJ_CPP_SCALAR_INT;
                        current.local_slot = index_slot;
                        const auto value = emit(current);
                        if (!value) return false;
                        store(item_slot, VJ_CPP_SCALAR_INT, *value);
                    }
                    loops_.push_back({*latch, *exit, finally_sites_.size()});
                    if (!statement(body_node, depth + 1, body_id)) return false;
                    if (!terminated_) jump(active_, *latch);
                    loops_.pop_back();
                    locals_ = outer_locals;
                    active_ = *latch;
                    VjCppScalarCfgInstruction current{};
                    current.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
                    current.result_type = VJ_CPP_SCALAR_INT;
                    current.local_slot = index_slot;
                    const auto value = emit(current);
                    if (!value) return false;
                    VjCppScalarCfgInstruction add{};
                    add.opcode = VJ_CPP_OPCODE_ADD_INT;
                    add.result_type = VJ_CPP_SCALAR_INT;
                    add.left = *value;
                    add.right = *increment;
                    const auto updated = emit(add);
                    if (!updated) return false;
                    store(index_slot, VJ_CPP_SCALAR_INT, *updated);
                    jump(active_, *header);
                    active_ = *exit;
                    terminated_ = false;
                    return true;
                }
                const auto* collection_checked_type = range_start_id ? sealed_expression_type(*range_start_id)
                    : (range_start ? expression_type(range_start) : nullptr);
                const auto collection_type = source_type(collection_checked_type);
                const auto* binding = loop_binding;
                const auto item_type = value_type(loop_pattern_type);
                if (collection_type && !collection_type->nullable && collection_type->type &&
                    collection_type->type->kind == TypeKind::TYPE_STRING) {
                    const auto* length_contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringByteLength);
                    const auto* scalar_contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringScalarAtByte);
                    if (range_end || (!body_node && !body_id) || !has_loop_pattern || !item_type ||
                        *item_type != VJ_CPP_SCALAR_STRING || !length_contract || !scalar_contract ||
                        (pattern_kind != PATTERN_IDENTIFIER && pattern_kind != PATTERN_WILDCARD) ||
                        (pattern_kind == PATTERN_IDENTIFIER && (!binding || locals_.contains(binding) ||
                         !same_checked_type(binding->type, loop_pattern_type))) || next_local_ > UINT32_MAX - 2) {
                        fail("direct CFG string iteration lacks its checked binding"); return false;
                    }
                    const auto text = range_start_id ? sealed_expression(*range_start_id, depth + 1)
                        : expression(range_start, depth + 1);
                    if (!text) return false;
                    const uint32_t length_args[]{*text};
                    const auto length = aggregate_call(static_cast<std::uint32_t>(length_contract->identity),
                        static_cast<std::uint32_t>(length_contract->result), VJ_CPP_SCALAR_INT,
                        length_args, length_contract->module);
                    VjCppScalarCfgInstruction constant{};
                    constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                    constant.result_type = VJ_CPP_SCALAR_INT;
                    const auto zero = emit(constant);
                    if (!length || !zero) return false;
                    const auto index_slot = next_local_++, item_slot = next_local_++;
                    store(index_slot, VJ_CPP_SCALAR_INT, *zero);
                    const auto header = new_block(), body = new_block(), latch = new_block(), exit = new_block();
                    if (!header || !body || !latch || !exit) return false;
                    jump(active_, *header); active_ = *header;
                    VjCppScalarCfgInstruction load{};
                    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
                    load.result_type = VJ_CPP_SCALAR_INT;
                    load.local_slot = index_slot;
                    const auto index = emit(load);
                    if (!index) return false;
                    VjCppScalarCfgInstruction compare{};
                    compare.opcode = VJ_CPP_OPCODE_LESS_THAN_INT;
                    compare.result_type = VJ_CPP_SCALAR_BOOL;
                    compare.left = *index; compare.right = *length;
                    const auto condition = emit(compare);
                    if (!condition) return false;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                        *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                    const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                    active_ = *body; terminated_ = false;
                    const uint32_t scalar_args[]{*text, *index};
                    const auto item = publish_checked_root(aggregate_call(static_cast<std::uint32_t>(scalar_contract->identity),
                        static_cast<std::uint32_t>(scalar_contract->result), VJ_CPP_SCALAR_STRING,
                        scalar_args, scalar_contract->module), loop_pattern_type);
                    if (!item) return false;
                    const uint32_t width_args[]{*item};
                    const auto width = aggregate_call(static_cast<std::uint32_t>(length_contract->identity),
                        static_cast<std::uint32_t>(length_contract->result), VJ_CPP_SCALAR_INT,
                        width_args, length_contract->module);
                    if (!width) return false;
                    if (binding) {
                        locals_.emplace(binding, item_slot); store(item_slot, VJ_CPP_SCALAR_STRING, *item);
                    }
                    loops_.push_back({*latch, *exit, finally_sites_.size()});
                    if (!statement(body_node, depth + 1, body_id)) return false;
                    if (!terminated_) jump(active_, *latch);
                    loops_.pop_back(); locals_ = outer_locals;
                    active_ = *latch;
                    const auto current = emit(load);
                    if (!current) return false;
                    VjCppScalarCfgInstruction increment{};
                    increment.opcode = VJ_CPP_OPCODE_ADD_INT;
                    increment.result_type = VJ_CPP_SCALAR_INT;
                    increment.left = *current; increment.right = *width;
                    const auto next = emit(increment);
                    if (!next) return false;
                    store(index_slot, VJ_CPP_SCALAR_INT, *next);
                    jump(active_, *header); active_ = *exit; terminated_ = false;
                    return true;
                }
                if (range_end || (!body_node && !body_id) || !collection_type || collection_type->nullable ||
                    collection_type->type->kind != TypeKind::TYPE_ARRAY || !has_loop_pattern || !item_type ||
                    *item_type == VJ_CPP_SCALAR_VOID || !same_checked_type(loop_pattern_type, collection_type->type->as.array.element_type) ||
                    (pattern_kind != PATTERN_IDENTIFIER && pattern_kind != PATTERN_WILDCARD &&
                     (!typed_body_ || (pattern_kind != PATTERN_ARRAY && pattern_kind != PATTERN_TUPLE &&
                                      pattern_kind != PATTERN_STRUCT))) ||
                    (pattern_kind == PATTERN_IDENTIFIER && (!binding || locals_.contains(binding) ||
                        !same_checked_type(binding->type, loop_pattern_type))) || next_local_ > UINT32_MAX - 2 ||
                    !layouts_ || !layouts_->contains(collection_checked_type)) {
                    fail("direct CFG array iteration lacks checked collection or binding identities"); return false;
                }
                const auto collection = range_start_id ? sealed_expression(*range_start_id, depth + 1)
                    : expression(range_start, depth + 1); if (!collection) return false;
                const auto layout = layouts_->at(collection_checked_type);
                const uint32_t collection_args[]{*collection};
                const auto length = aggregate_call(static_cast<uint32_t>(ArrayOperation::Length), layout,
                    VJ_CPP_SCALAR_INT, collection_args, array_runtime_module); if (!length) return false;
                VjCppScalarCfgInstruction constant{};
                constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                constant.result_type = VJ_CPP_SCALAR_INT;
                const auto zero = emit(constant); if (!zero) return false;
                std::optional<uint32_t> bulk_exit;
                const auto* destination = body_id && binding && collection_type->type->as.array.size < 0
                    ? array_append_loop_destination(*body_id, binding, collection_checked_type) : nullptr;
                if (destination) {
                    // Bound the uninterrupted bulk helper; larger arrays retain
                    // the loop's incremental execution and yield points.
                    constant.immediate = 65;
                    const auto limit = emit(constant);
                    const auto nonempty = new_block(), bulk = new_block(), loop_entry = new_block();
                    bulk_exit = new_block();
                    if (!limit || !nonempty || !bulk || !loop_entry || !bulk_exit) return false;
                    VjCppScalarCfgInstruction compare{};
                    compare.opcode = VJ_CPP_OPCODE_EQUAL_INT; compare.result_type = VJ_CPP_SCALAR_BOOL;
                    compare.left = *length; compare.right = *zero;
                    const auto empty = emit(compare); if (!empty) return false;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                        *empty, *bulk_exit, *nonempty, VJ_CPP_SCALAR_VOID, 0};
                    active_ = *nonempty;
                    compare.opcode = VJ_CPP_OPCODE_LESS_THAN_INT; compare.right = *limit;
                    const auto small = emit(compare); if (!small) return false;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                        *small, *bulk, *loop_entry, VJ_CPP_SCALAR_VOID, 0};
                    active_ = *bulk;
                    VjCppScalarCfgInstruction load{};
                    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL; load.result_type = VJ_CPP_SCALAR_HANDLE;
                    load.local_slot = locals_.at(destination);
                    const auto* destination_type = resolve_type(destination->type);
                    const auto current = publish_checked_root(emit(load), destination_type);
                    if (!current) return false;
                    const uint32_t arguments[]{*current, *collection};
                    const auto extended = publish_checked_root(aggregate_call(
                        static_cast<uint32_t>(ArrayOperation::Extend), layout, VJ_CPP_SCALAR_HANDLE,
                        arguments, array_runtime_module), destination_type);
                    if (!extended) return false;
                    store(load.local_slot, VJ_CPP_SCALAR_HANDLE, *extended);
                    jump(active_, *bulk_exit);
                    active_ = *loop_entry;
                }
                const auto snapshot = copy_local_value(collection_checked_type, *collection, true);
                if (!snapshot) return false;
                constant.immediate = 1; const auto one = emit(constant); if (!one) return false;
                const auto index_slot = next_local_++, item_slot = next_local_++;
                store(index_slot, VJ_CPP_SCALAR_INT, *zero);
                const auto header = new_block(), body = new_block(), latch = new_block(), exit = new_block();
                if (!header || !body || !latch || !exit) return false;
                jump(active_, *header); active_ = *header;
                VjCppScalarCfgInstruction load{};
                load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL; load.result_type = VJ_CPP_SCALAR_INT; load.local_slot = index_slot;
                const auto index = emit(load); if (!index) return false;
                VjCppScalarCfgInstruction compare{};
                compare.opcode = VJ_CPP_OPCODE_LESS_THAN_INT; compare.result_type = VJ_CPP_SCALAR_BOOL;
                compare.left = *index; compare.right = *length;
                const auto condition = emit(compare); if (!condition) return false;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                active_ = *body; terminated_ = false;
                if (pattern_kind != PATTERN_WILDCARD) {
                    const uint32_t arguments[]{*snapshot, *index};
                    const auto item = publish_checked_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Read), layout,
                        *item_type, arguments, array_runtime_module), loop_pattern_type); if (!item) return false;
                    if (binding) {
                        locals_.emplace(binding, item_slot); store(item_slot, *item_type, *item);
                    } else if (!bind_destructuring_pattern(sealed_statement->pattern_index, loop_pattern_type, *item, true)) {
                        return false;
                    }
                }
                loops_.push_back({*latch, *exit, finally_sites_.size()});
                if (!statement(body_node, depth + 1, body_id)) return false;
                if (!terminated_) jump(active_, *latch);
                loops_.pop_back(); locals_ = outer_locals;
                active_ = *latch;
                const auto current = emit(load); if (!current) return false;
                VjCppScalarCfgInstruction increment{};
                increment.opcode = VJ_CPP_OPCODE_ADD_INT; increment.result_type = VJ_CPP_SCALAR_INT;
                increment.left = *current; increment.right = *one;
                const auto updated = emit(increment); if (!updated) return false;
                store(index_slot, VJ_CPP_SCALAR_INT, *updated); jump(active_, *header);
                active_ = *exit; terminated_ = false;
                if (bulk_exit) { jump(active_, *bulk_exit); active_ = *bulk_exit; }
                return true;
            }
            case STMT_WHILE: {
                const auto* loop = sealed_statement ? nullptr : &node->as.while_stmt;
                ExpressionUse condition_node = sealed_statement ? nullptr : loop->condition;
                std::optional<std::size_t> condition_id;
                const ASTStmt* body_node = sealed_statement ? nullptr : loop->body;
                std::optional<std::size_t> body_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_WHILE || structure->child_statement_indices.empty() || structure->primary_expression_index == UINT32_MAX) {
                        fail("direct CFG while statement topology is incomplete"); return false;
                    }
                    condition_node = typed_statement_expression(structure, structure->primary_expression_index);
                    condition_id = sealed_expression_id(structure->primary_expression_index);
                    body_id = statement_child_id(sealed_statement, 0);
                }
                const auto* condition_type = condition_id ? sealed_expression_type(*condition_id)
                    : expression_type(condition_node);
                if ((!condition_node && !condition_id) || (!body_node && !body_id) || scalar(condition_type) != VJ_CPP_SCALAR_BOOL) {
                    fail("direct CFG while requires a checked boolean condition"); return false;
                }
                const auto header = new_block();
                const auto body = new_block();
                const auto exit = new_block();
                if (!header || !body || !exit) return false;
                jump(active_, *header);
                active_ = *header;
                const auto condition = condition_id ? sealed_expression(*condition_id, depth + 1)
                    : expression(condition_node, depth + 1);
                if (!condition) return false;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                    *condition, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                loops_.push_back({*header, *exit, finally_sites_.size()});
                active_ = *body;
                terminated_ = false;
                if (!statement(body_node, depth + 1, body_id)) return false;
                if (!terminated_) jump(active_, *header);
                loops_.pop_back();
                active_ = *exit;
                terminated_ = false;
                return true;
            }
            case STMT_BREAK:
            case STMT_CONTINUE:
                if (loops_.empty()) { fail("direct CFG loop control has no loop owner"); return false; }
                for (auto index = finally_sites_.size(); index > loops_.back().finally_depth; --index)
                    run_cleanup(finally_sites_[index - 1]);
                jump(active_, statement_kind == STMT_BREAK ? loops_.back().exit : loops_.back().header);
                terminated_ = true;
                return true;
            case STMT_RETURN: {
                const auto* returning = sealed_statement || !node ? nullptr : &node->as.return_stmt;
                ExpressionUse return_value = returning ? returning->value : nullptr;
                std::optional<std::size_t> return_value_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_RETURN) {
                        fail("direct CFG return statement topology kind mismatch"); return false;
                    }
                    return_value = typed_statement_expression(structure, structure->primary_expression_index);
                    return_value_id = sealed_expression_id(structure->primary_expression_index);
                }
                const bool workflow_output = sealed_statement ? sealed_statement->return_is_workflow_output : returning->is_workflow_output;
                const bool workflow_publish = sealed_statement ? sealed_statement->return_is_workflow_publish : returning->is_workflow_publish;
                const bool workflow_artifact = sealed_statement ? sealed_statement->return_is_workflow_artifact : returning->is_workflow_artifact;
                const auto return_kind = lowering_cleanup_ ? VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP : VJ_CPP_TERMINATOR_RETURN;
                if (!return_value && result_type_ == VJ_CPP_SCALAR_VOID &&
                    !workflow_output && !workflow_publish && !workflow_artifact) {
                    for (auto site = finally_sites_.rbegin(); site != finally_sites_.rend(); ++site) run_cleanup(*site);
                    blocks_[active_].terminator = {static_cast<std::uint32_t>(return_kind), UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0};
                    terminated_ = true;
                    return true;
                }
                const auto* return_type = sealed_statement && return_value_id
                    ? sealed_expression_type(*return_value_id) : expression_type(return_value);
                if (workflow_output || workflow_publish || workflow_artifact ||
                    (!return_value && !return_value_id) || !same_checked_type(return_type, completion_type_)) {
                    fail("direct CFG return lacks a matching checked completion type"); return false;
                }
                const auto value = return_value_id ? sealed_expression(*return_value_id, depth + 1)
                    : expression(return_value, depth + 1);
                if (!value) return false;
                const auto copied = copy_local_value(completion_type_, *value, true);
                if (!copied) return false;
                for (auto site = finally_sites_.rbegin(); site != finally_sites_.rend(); ++site) run_cleanup(*site);
                blocks_[active_].terminator = {static_cast<std::uint32_t>(return_kind), *copied, 0, 0, result_type_, 0};
                terminated_ = true;
                return true;
            }
            case STMT_TRY: {
                if (!sealed_statement || sealed_statement->child_statement_indices.size() !=
                        1 + sealed_statement->catch_clauses.size() + sealed_statement->has_finally ||
                    !type_identities_) {
                    fail("direct CFG try lacks its checked handler topology"); return false;
                }
                std::optional<std::uint32_t> finally_site;
                if (sealed_statement->has_finally) {
                    finally_site = new_scope_cleanup(sealed_statement->child_statement_indices.back(), depth);
                    if (!finally_site) return false;
                    finally_sites_.push_back(*finally_site);
                }
                const auto protected_statement = sealed_statement->child_statement_indices.front();
                const bool protected_defers = has_defer_in(protected_statement);
                const auto diagnostic = type_identities_->find(resolve_type(sealed_statement->failure_diagnostic_type));
                if (diagnostic == type_identities_->end()) {
                    fail("direct CFG catch lacks its native diagnostic root"); return false;
                }
                const auto enclosing = exception_handler_;
                const auto handler = new_block(), merge = new_block();
                if (!handler || !merge) return false;
                const auto handler_dispatch = protected_defers ? new_block() : handler;
                if (!handler_dispatch) return false;
                std::optional<std::uint32_t> protected_cleanup;
                if (protected_defers) {
                    protected_cleanup = new_scope_cleanup(std::nullopt, depth, *handler_dispatch + 1);
                    if (!protected_cleanup) return false;
                    finally_sites_.push_back(*protected_cleanup);
                }
                const auto finalizing_failure = finally_site && !sealed_statement->catch_clauses.empty()
                    ? new_block() : handler;
                if (!finalizing_failure) return false;
                const auto outer_locals = locals_;
                exception_handler_ = *handler + 1;
                const auto body = new_block();
                if (!body) return false;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_TRY, 0, *body, *handler, VJ_CPP_SCALAR_VOID, 0};
                active_ = *body;
                if (!statement(nullptr, depth + 1, protected_statement)) return false;
                bool joins = !terminated_;
                if (joins) {
                    if (protected_cleanup) run_cleanup(finally_sites_.back());
                    jump(active_, *merge);
                }
                if (protected_cleanup) finally_sites_.pop_back();
                locals_ = outer_locals;
                exception_handler_ = enclosing;
                active_ = *handler;
                if (protected_cleanup) {
                    run_cleanup(*protected_cleanup);
                    jump(active_, *handler_dispatch);
                    active_ = *handler_dispatch;
                }
                for (std::size_t index = 0; index < sealed_statement->catch_clauses.size(); ++index) {
                    const auto& clause = sealed_statement->catch_clauses[index];
                    const auto type = type_identities_->find(resolve_type(clause.type));
                    const auto scalar = value_type(clause.type);
                    if (!clause.binding || type == type_identities_->end() || !scalar ||
                        *scalar == VJ_CPP_SCALAR_VOID || next_local_ == UINT32_MAX) {
                        fail("direct CFG catch lacks its canonical binding"); return false;
                    }
                    if (finally_site) exception_handler_ = *finalizing_failure + 1;
                    const auto caught = new_block();
                    exception_handler_ = enclosing;
                    const auto next = finally_site && index + 1 == sealed_statement->catch_clauses.size()
                        ? finalizing_failure : new_block();
                    if (!caught || !next) return false;
                    const std::uint32_t native = clause.native_type.empty() ? 0 :
                        clause.native_type == "Error" || clause.native_type == "Exception" ||
                        clause.native_type == "RuntimeError" ? 1 : 2;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CATCH_MATCH,
                        native, *caught, *next, VJ_CPP_SCALAR_VOID, type->second};
                    active_ = *caught;
                    terminated_ = false;
                    VjCppScalarCfgInstruction input{};
                    input.opcode = VJ_CPP_OPCODE_CATCH_VALUE;
                    input.result_type = *scalar;
                    input.immediate = diagnostic->second;
                    const auto value = publish_owned_root(emit(input), type->second);
                    if (!value) return false;
                    const auto slot = next_local_++;
                    locals_.emplace(clause.binding, slot);
                    store(slot, *scalar, *value);
                    if (finally_site) exception_handler_ = *finalizing_failure + 1;
                    if (!statement(nullptr, depth + 1, sealed_statement->child_statement_indices[index + 1]))
                        return false;
                    exception_handler_ = enclosing;
                    locals_ = outer_locals;
                    if (!terminated_) { jump(active_, *merge); joins = true; }
                    active_ = *next;
                }
                if (finally_site) run_cleanup(*finally_site);
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_RETHROW, 0, 0, 0, VJ_CPP_SCALAR_VOID, 0};
                active_ = *merge;
                terminated_ = !joins;
                if (finally_site) {
                    finally_sites_.pop_back();
                    if (joins) run_cleanup(*finally_site);
                }
                return true;
            }
            case STMT_THROW: {
                ExpressionUse thrown = sealed_statement ? nullptr : node->as.throw_stmt.value;
                std::optional<std::size_t> thrown_id;
                if (const auto* structure = sealed_statement) {
                    if (structure->kind != STMT_THROW) {
                        fail("direct CFG throw statement topology kind mismatch"); return false;
                    }
                    thrown = typed_statement_expression(structure, structure->primary_expression_index);
                    thrown_id = sealed_expression_id(structure->primary_expression_index);
                }
                const auto* thrown_type = thrown_id ? sealed_expression_type(*thrown_id) : expression_type(thrown);
                const auto type = value_type((thrown || thrown_id) ? thrown_type : nullptr);
                if ((!thrown && !thrown_id) || !type || *type == VJ_CPP_SCALAR_VOID) {
                    fail("direct CFG throw requires a checked non-void value");
                    return false;
                }
                const auto value = thrown_id ? sealed_expression(*thrown_id, depth + 1)
                    : expression(thrown, depth + 1);
                if (!value) return false;
                blocks_[active_].terminator = {
                    VJ_CPP_TERMINATOR_FAILURE, *value, 0, 0, *type, 0};
                terminated_ = true;
                return true;
            }
            case STMT_DEFER: {
                // Defer topology is already authenticated by CheckedTypedBody.
                if (!typed_body_ || !sealed_id || !sealed_statement ||
                    sealed_statement->child_statement_indices.size() != 1) {
                    fail("direct CFG defer lacks its authenticated cleanup topology");
                    return false;
                }
                const auto found = std::find_if(typed_body_->cleanup_regions.begin(),
                    typed_body_->cleanup_regions.end(), [&](const auto& region) {
                        return region.statement_index == *sealed_id;
                    });
                if (found == typed_body_->cleanup_regions.end()) {
                    fail("direct CFG defer has no sealed cleanup region");
                    return false;
                }
                const auto site = static_cast<std::uint32_t>(std::distance(
                    typed_body_->cleanup_regions.begin(), found));
                return register_cleanup_body(sealed_statement->child_statement_indices.front(), site, depth);
            }
            default: fail("direct CFG statement kind is not implemented"); return false;
        }
    }
    bool has_defer_in(std::uint32_t statement) const {
        return std::any_of(typed_body_->cleanup_regions.begin(), typed_body_->cleanup_regions.end(),
            [&](const auto& region) {
                auto parent = region.parent_statement_index;
                while (parent != UINT32_MAX && parent != statement) parent = typed_body_->statements[parent].parent_index;
                return parent == statement;
            });
    }
    std::optional<std::uint32_t> new_scope_cleanup(std::optional<std::uint32_t> child, std::size_t depth,
                                                   std::uint32_t exception_landing = 0) {
        const auto next = typed_body_->cleanup_regions.size() + finally_count_++;
        if (next >= UINT32_MAX) return fail("direct CFG scope cleanup site exceeds ABI limits");
        const auto site = static_cast<std::uint32_t>(next);
        return register_cleanup_body(child, site, depth, VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP, exception_landing)
            ? std::optional(site) : std::nullopt;
    }
    bool register_cleanup_body(std::optional<std::uint32_t> child, std::uint32_t site, std::size_t depth,
                               std::uint32_t opcode = VJ_CPP_OPCODE_REGISTER_CLEANUP,
                               std::uint32_t exception_landing = 0) {
        const auto parent_block = active_;
        const auto saved_terminated = terminated_;
        const auto enclosing = exception_handler_;
        const auto outer_locals = locals_;
        const auto outer_sites = finally_sites_;
        const auto was_lowering_cleanup = lowering_cleanup_;
        finally_sites_.clear();
        lowering_cleanup_ = true;
        exception_handler_ = 0;
        const auto body = new_block();
        if (!body) return false;
        active_ = *body;
        terminated_ = false;
        if (child && !statement(nullptr, depth + 1, *child)) return false;
        if (!terminated_) blocks_[active_].terminator = {
            VJ_CPP_TERMINATOR_RETURN, UINT32_MAX, 0, 0, VJ_CPP_SCALAR_VOID, 0};
        active_ = parent_block;
        terminated_ = saved_terminated;
        exception_handler_ = enclosing;
        locals_ = outer_locals;
        finally_sites_ = outer_sites;
        lowering_cleanup_ = was_lowering_cleanup;
        VjCppScalarCfgInstruction registration{};
        registration.opcode = opcode;
        registration.result = UINT32_MAX;
        registration.result_type = VJ_CPP_SCALAR_VOID;
        registration.reserved = site;
        registration.immediate = *body;
        registration.reserved2 = parent_block;
        registration.right = exception_landing;
        blocks_[active_].instructions.push_back(registration);
        if (tables_.cleanup_regions.size() <= site) tables_.cleanup_regions.resize(
            static_cast<std::size_t>(site) + 1, {UINT32_MAX, UINT32_MAX, UINT32_MAX});
        tables_.cleanup_regions[site] = {site, *body, parent_block};
        return true;
    }
    void run_cleanup(std::uint32_t site) {
        VjCppScalarCfgInstruction instruction{};
        instruction.opcode = VJ_CPP_OPCODE_RUN_CLEANUP;
        instruction.result = UINT32_MAX;
        instruction.result_type = VJ_CPP_SCALAR_VOID;
        instruction.immediate = site;
        blocks_[active_].instructions.push_back(instruction);
    }
    std::optional<uint32_t> new_block() {
        if (blocks_.size() == UINT32_MAX) return fail("direct CFG block table exceeds ABI limits");
        const auto id = static_cast<uint32_t>(blocks_.size());
        blocks_.emplace_back(memory_);
        blocks_.back().exception_handler = exception_handler_;
        return id;
    }
    const Symbol* array_append_loop_destination(std::size_t body_id,
        const Symbol* item, const Type* array_type) const {
        using enum ASTExprType;
        using enum ASTStmtType;
        const auto* body = typed_statement_structure(body_id);
        if (body && body->kind == STMT_BLOCK && body->child_statement_indices.size() == 1)
            body = typed_statement_structure(body->child_statement_indices.front());
        if (!body || body->kind != STMT_EXPRESSION) return nullptr;
        const auto* call = typed_structure(body->primary_expression_index);
        if (!call || call->kind != EXPR_CALL || !call->conversions.empty() ||
            !call->call_has_callee_operand || call->call_argument_count != 1 ||
            call->call_receiver_parameter_count || call->call_has_type_arguments ||
            call->call_has_workflow_input || call->operand_expression_indices.size() != 2)
            return nullptr;
        const auto* callee = typed_structure(call->operand_expression_indices[0]);
        const auto* argument = typed_structure(call->operand_expression_indices[1]);
        if (!callee || callee->kind != EXPR_MEMBER ||
            callee->member_operation != ASTMemberOperation::ArrayAppend ||
            !callee->conversions.empty() || callee->operand_expression_indices.size() != 1 ||
            !argument || argument->kind != EXPR_IDENTIFIER || argument->binding != item ||
            !argument->conversions.empty())
            return nullptr;
        const auto* receiver = typed_structure(callee->operand_expression_indices.front());
        const auto* binding = receiver ? receiver->binding : nullptr;
        if (!receiver || receiver->kind != EXPR_IDENTIFIER || !receiver->conversions.empty() ||
            !binding || binding == item || !(binding->flags & SYMBOL_FLAG_MUTABLE) ||
            !locals_.contains(binding) || (globals_ && globals_->contains(binding)) ||
            std::find(capture_slots_.begin(), capture_slots_.end(), locals_.at(binding)) != capture_slots_.end() ||
            !same_checked_type(receiver->checked_type, binding->type) ||
            !same_checked_type(binding->type, array_type))
            return nullptr;
        const auto* destination_type = resolve_type(binding->type);
        if (!layouts_->contains(destination_type) ||
            layouts_->at(destination_type) != layouts_->at(array_type))
            return nullptr;
        return binding;
    }
    void jump(uint32_t from, uint32_t to) {
        blocks_[from].terminator = {VJ_CPP_TERMINATOR_BRANCH, 0, to, 0, VJ_CPP_SCALAR_VOID, 0};
    }
    // Keep default operands in the same control flow as their function value.
    // Each local gets a parallel slot per optional parameter. At a join the
    // value and its defaults use the same predecessor, without replaying tests.
    using DefaultOperands = std::vector<uint32_t>;
    std::unordered_map<uint32_t, DefaultOperands> function_defaults_;
    std::unordered_map<uint32_t, DefaultOperands> local_defaults_;

    std::optional<uint32_t> retain_defaults(std::optional<uint32_t> value,
        const CheckedExpressionStructure* callable) {
        if (!value || !callable || callable->checked_argument_expression_indices.empty()) return value;
        DefaultOperands defaults;
        for (const auto index : callable->checked_argument_expression_indices) {
            const auto id = sealed_expression(index, 1);
            if (!id) return std::nullopt;
            defaults.push_back(*id);
        }
        function_defaults_.emplace(*value, std::move(defaults));
        return value;
    }

    std::optional<uint32_t> join_defaults(VjCppScalarCfgInstruction phi) {
        const auto result = emit(phi);
        if (!result || phi.result_type != VJ_CPP_SCALAR_FUNCTION || !phi.phi_input_count) return result;
        const auto base = phi.first_phi_input;
        const auto first = function_defaults_.find(tables_.phi_inputs[base].value);
        if (first == function_defaults_.end()) {
            for (size_t j = 1; j < phi.phi_input_count; ++j)
                if (function_defaults_.contains(tables_.phi_inputs[base + j].value))
                    return fail("function join has inconsistent default operands");
            return result;
        }
        DefaultOperands joined;
        for (size_t i = 0; i < first->second.size(); ++i) {
            phi.result_type = value_scalars_[first->second[i]];
            phi.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
            for (size_t j = 0; j < phi.phi_input_count; ++j) {
                const auto input = tables_.phi_inputs[base + j];
                const auto source = function_defaults_.find(input.value);
                if (source == function_defaults_.end() || source->second.size() != first->second.size())
                    return fail("function join has inconsistent default operands");
                tables_.phi_inputs.push_back({input.predecessor, source->second[i]});
            }
            const auto id = emit(phi);
            if (!id) return std::nullopt;
            const auto original = first->second[i];
            if (original < tables_.value_type_roots.size()) {
                const auto root = tables_.value_type_roots[original];
                if (tables_.value_type_roots.size() <= *id) tables_.value_type_roots.resize(*id + 1);
                tables_.value_type_roots[*id] = root;
            }
            joined.push_back(*id);
        }
        function_defaults_.emplace(*result, std::move(joined));
        return result;
    }

    bool store_global(VjCppScalarCfgInstruction write, const Type* type) {
        const auto count = global_default_count(type);
        const auto defaults = function_defaults_.find(write.left);
        if (count && (defaults == function_defaults_.end() || defaults->second.size() != count)) {
            fail("global function lacks its checked default operands");
            return false;
        }
        blocks_[active_].instructions.push_back(write);
        for (size_t i = 0; i < count; ++i) {
            ++write.local_slot;
            write.left = defaults->second[i];
            write.result_type = value_scalars_[write.left];
            blocks_[active_].instructions.push_back(write);
        }
        return true;
    }

    void store(uint32_t slot, uint32_t type, uint32_t input) {
        if (type == VJ_CPP_SCALAR_FUNCTION && local_defaults_.contains(slot) &&
            !function_defaults_.contains(input)) {
            fail("function assignment lacks retained default operands");
            return;
        }
        if (type == VJ_CPP_SCALAR_FUNCTION && function_defaults_.contains(input)) {
            auto& slots = local_defaults_[slot];
            const auto& defaults = function_defaults_.at(input);
            while (slots.size() < defaults.size()) slots.push_back(next_local_++);
            for (size_t i = 0; i < defaults.size(); ++i)
                store(slots[i], value_scalars_[defaults[i]], defaults[i]);
        }
        VjCppScalarCfgInstruction instruction{};
        instruction.opcode = VJ_CPP_OPCODE_STORE_LOCAL;
        instruction.result = UINT32_MAX;
        instruction.result_type = type;
        instruction.left = input;
        instruction.local_slot = slot;
        blocks_[active_].instructions.push_back(instruction);
    }
    static std::optional<CheckedSourceType> source_type(const Type* type) {
        return resolve_checked_source_type(type);
    }
    static bool same_enum_decl(const ASTEnumDecl* left, const ASTEnumDecl* right) {
        if (left == right) return true;
        if (!left || !right || left->name_length != right->name_length ||
            std::memcmp(left->name, right->name, left->name_length) != 0 ||
            left->variant_count != right->variant_count) return false;
        for (size_t index = 0; index < left->variant_count; ++index) {
            const auto& a = left->variants[index]; const auto& b = right->variants[index];
            if (a.name_length != b.name_length || std::memcmp(a.name, b.name, a.name_length) != 0 ||
                a.is_struct_variant != b.is_struct_variant ||
                a.field_count != b.field_count || a.tuple_type_count != b.tuple_type_count) return false;
        }
        return true;
    }
    bool matches_host_type(const Type* type, VJCompilerHostType identity) const {
        const auto* node = vj_compiler_host_type_node(identity);
        const auto resolved = source_type(type);
        if (!resolved || !node) return false;
        type = resolved->type;
        const bool nullable = resolved->nullable;
        if (node->kind == VJCompilerHostTypeKind::Nullable) {
            if (!nullable) return false;
            Type inner = *type;
            inner.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
            return matches_host_type(&inner, node->child);
        }
        if (nullable) return false;
        switch (node->kind) {
            case VJCompilerHostTypeKind::String: return type->kind == TypeKind::TYPE_STRING;
            case VJCompilerHostTypeKind::Bool: return type->kind == TypeKind::TYPE_BOOL;
            case VJCompilerHostTypeKind::Void: return type->kind == TypeKind::TYPE_VOID;
            case VJCompilerHostTypeKind::Int: return type->kind == TypeKind::TYPE_INT;
            case VJCompilerHostTypeKind::Float: return type->kind == TypeKind::TYPE_FLOAT;
            case VJCompilerHostTypeKind::Bytes: return type->kind == TypeKind::TYPE_BYTES;
            case VJCompilerHostTypeKind::Any: return type->kind == TypeKind::TYPE_ANY;
            case VJCompilerHostTypeKind::Object: return type->kind == TypeKind::TYPE_OBJECT;
            case VJCompilerHostTypeKind::Array:
                return type->kind == TypeKind::TYPE_ARRAY && type->as.array.size == -1 &&
                    matches_host_type(type->as.array.element_type, node->child);
            case VJCompilerHostTypeKind::Task:
                return type->kind == TypeKind::TYPE_TASK &&
                    matches_host_type(type->as.task.result_type, node->child);
            case VJCompilerHostTypeKind::Function:
                if (type->kind != TypeKind::TYPE_FUNCTION || type->as.function.type_param_count ||
                    type->as.function.is_variadic || type->as.function.param_count != node->parameters.size() ||
                    (type->as.function.param_count && !type->as.function.param_types) ||
                    !matches_host_type(type->as.function.return_type, node->child)) return false;
                for (size_t i = 0; i < node->parameters.size(); ++i)
                    if (!matches_host_type(type->as.function.param_types[i], node->parameters.begin()[i])) return false;
                return true;
            case VJCompilerHostTypeKind::Nominal:
            case VJCompilerHostTypeKind::Enum: {
                if (host_types_) {
                    const auto found = host_types_->find(static_cast<uint32_t>(identity));
                    if (found != host_types_->end() && same_checked_type(type, found->second)) return true;
                }
                // Promoted semantic interfaces can legitimately retain a
                // distinct arena Type pointer from the host nominal resolver.
                // The host contract's module/name pair is the canonical
                // nominal identity; use it when pointer-local capture did not
                // retain a host_types entry.
                const auto& nominal = type->as.structure;
                if (!node->owner_module || !node->nominal_name ||
                    type->kind != TypeKind::TYPE_STRUCT || !nominal.name ||
                    nominal.name_length != std::strlen(node->nominal_name) ||
                    std::memcmp(nominal.name, node->nominal_name, nominal.name_length) != 0)
                    return false;
                return node->kind == VJCompilerHostTypeKind::Enum
                    ? type->as.structure.enum_declaration != nullptr
                    : type->as.structure.enum_declaration == nullptr;
            }
            case VJCompilerHostTypeKind::Nullable: return false;
        }
        return false;
    }
    static std::optional<uint32_t> host_scalar(VJCompilerHostType type) {
        if (type == VJCompilerHostType::Int) return VJ_CPP_SCALAR_INT;
        if (type == VJCompilerHostType::Float) return VJ_CPP_SCALAR_FLOAT;
        if (type == VJCompilerHostType::Bool) return VJ_CPP_SCALAR_BOOL;
        if (type == VJCompilerHostType::String) return VJ_CPP_SCALAR_STRING;
        return std::nullopt;
    }
    static std::optional<uint32_t> scalar(const Type* type) {
        const auto resolved = source_type(type);
        if (!resolved || resolved->nullable) return std::nullopt;
        type = resolved->type;
        if (type->kind == TypeKind::TYPE_INT) return VJ_CPP_SCALAR_INT;
        if (type->kind == TypeKind::TYPE_FLOAT) return VJ_CPP_SCALAR_FLOAT;
        if (type->kind == TypeKind::TYPE_BOOL) return VJ_CPP_SCALAR_BOOL;
        if (type->kind == TypeKind::TYPE_STRING) return VJ_CPP_SCALAR_STRING;
        if (type->kind == TypeKind::TYPE_VOID) return VJ_CPP_SCALAR_VOID;
        if (type->kind == TypeKind::TYPE_FUNCTION) return VJ_CPP_SCALAR_FUNCTION;
        if (type->kind == TypeKind::TYPE_TASK && type->as.task.result_type) return VJ_CPP_SCALAR_TASK;
        return std::nullopt;
    }
    std::optional<uint32_t> value_type(const Type* type) const {
        type = resolve_type(type);
        const auto resolved = source_type(type);
        if (!resolved) return std::nullopt;
        const auto* inner = resolved->type;
        if (inner->kind == TypeKind::TYPE_NULL) return VJ_CPP_SCALAR_NULLABLE_HANDLE;
        if (resolved->nullable && (inner->kind == TypeKind::TYPE_INT || inner->kind == TypeKind::TYPE_BOOL ||
                inner->kind == TypeKind::TYPE_STRING || inner->kind == TypeKind::TYPE_BYTES ||
                inner->kind == TypeKind::TYPE_ANY || inner->kind == TypeKind::TYPE_OBJECT))
            return VJ_CPP_SCALAR_NULLABLE_HANDLE;
        if (resolved->nullable && (inner->kind == TypeKind::TYPE_ARRAY || inner->kind == TypeKind::TYPE_STRUCT) &&
                layouts_ && layouts_->contains(type))
            return VJ_CPP_SCALAR_NULLABLE_HANDLE;
        if (auto primitive = scalar(type)) return primitive;
        if (!resolved->nullable && (inner->kind == TypeKind::TYPE_BYTES || inner->kind == TypeKind::TYPE_ANY || inner->kind == TypeKind::TYPE_UNKNOWN ||
            inner->kind == TypeKind::TYPE_OBJECT || inner->kind == TypeKind::TYPE_UNION ||
            inner->kind == TypeKind::TYPE_INTERFACE))
            return VJ_CPP_SCALAR_HANDLE;
        if (!resolved->nullable && (inner->kind == TypeKind::TYPE_ARRAY || inner->kind == TypeKind::TYPE_STRUCT) && layouts_ && layouts_->contains(type))
            return VJ_CPP_SCALAR_HANDLE;
        return std::nullopt;
    }
    std::optional<uint32_t> optional_identity(const Type* type) {
        type = resolve_type(type);
        const auto resolved = source_type(type);
        const bool dynamic_boxed = resolved && !resolved->nullable &&
            (resolved->type->kind == TypeKind::TYPE_ANY || resolved->type->kind == TypeKind::TYPE_OBJECT) &&
            value_type(type) == VJ_CPP_SCALAR_HANDLE;
        if (!resolved || (!resolved->nullable && !dynamic_boxed) ||
            value_type(type) != (dynamic_boxed ? VJ_CPP_SCALAR_HANDLE : VJ_CPP_SCALAR_NULLABLE_HANDLE)) {
            const auto storage = value_type(type);
            return fail("direct CFG optional lacks a supported checked inner type (kind=" +
                std::to_string(resolved ? static_cast<unsigned>(resolved->type->kind) : UINT32_MAX) +
                ", nullable=" + std::to_string(resolved && resolved->nullable) + ", storage=" +
                std::to_string(storage ? *storage : UINT32_MAX) + ")");
        }
        switch (resolved->type->kind) {
            case TypeKind::TYPE_BOOL: return 1;
            case TypeKind::TYPE_INT: return 2;
            case TypeKind::TYPE_ANY:
            case TypeKind::TYPE_OBJECT: return 6;
            case TypeKind::TYPE_STRING: return 4;
            case TypeKind::TYPE_BYTES: return 5;
            case TypeKind::TYPE_STRUCT:
            case TypeKind::TYPE_ARRAY:
                if (layouts_ && layouts_->contains(type) && layouts_->at(type) <= UINT32_MAX - 6)
                    return layouts_->at(type) + 6;
                return fail("direct CFG optional aggregate lacks its checked layout identity");
            default: return fail("direct CFG optional inner type is unsupported");
        }
    }
    std::optional<uint32_t> lower_optional_scalar_equality(uint32_t left, uint32_t right,
        const Type* left_type, const Type* right_type, uint32_t inner, bool unequal) {
        const bool left_optional = value_type(left_type) == VJ_CPP_SCALAR_NULLABLE_HANDLE;
        const bool right_optional = value_type(right_type) == VJ_CPP_SCALAR_NULLABLE_HANDLE;
        const auto identity = optional_identity(left_optional ? left_type : right_type);
        if (!identity) return std::nullopt;
        const auto optional_call = [&](OptionalOperation operation, uint32_t value, uint32_t result_type) {
            const uint32_t arguments[]{value};
            return aggregate_call(static_cast<uint32_t>(operation), *identity, result_type,
                arguments, optional_runtime_module);
        };
        const auto first = optional_call(OptionalOperation::HasValue, left_optional ? left : right, VJ_CPP_SCALAR_BOOL);
        if (!first) return std::nullopt;
        const auto present = new_block(), absent = new_block(), merge = new_block();
        if (!present || !absent || !merge) return std::nullopt;
        std::optional<uint32_t> second;
        if (left_optional && right_optional) {
            second = optional_call(OptionalOperation::HasValue, right, VJ_CPP_SCALAR_BOOL);
            const auto test_right = new_block();
            if (!second || !test_right) return std::nullopt;
            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                *first, *test_right, *absent, VJ_CPP_SCALAR_VOID, 0};
            active_ = *test_right;
        }
        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
            second.value_or(*first), *present, *absent, VJ_CPP_SCALAR_VOID, 0};

        VjCppScalarCfgInstruction comparison{};
        comparison.result_type = VJ_CPP_SCALAR_BOOL;
        active_ = *present;
        const auto lhs = left_optional ? optional_call(OptionalOperation::Unwrap, left, inner) : std::optional{left};
        if (!lhs) return std::nullopt;
        const auto rhs = right_optional ? optional_call(OptionalOperation::Unwrap, right, inner) : std::optional{right};
        if (!rhs) return std::nullopt;
        std::optional<uint32_t> equal;
        if (inner == VJ_CPP_SCALAR_STRING) {
            const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
            if (!contract) return fail("direct CFG string equality lacks its compiler host contract");
            const uint32_t arguments[]{*lhs, *rhs};
            equal = aggregate_call(static_cast<uint32_t>(contract->identity), static_cast<uint32_t>(contract->result),
                VJ_CPP_SCALAR_BOOL, arguments, contract->module);
        } else {
            comparison.opcode = inner == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT : VJ_CPP_OPCODE_EQUAL_BOOL;
            comparison.left = *lhs;
            comparison.right = *rhs;
            equal = emit(comparison);
        }
        if (!equal) return std::nullopt;
        jump(*present, *merge);

        active_ = *absent;
        comparison = {};
        comparison.result_type = VJ_CPP_SCALAR_BOOL;
        comparison.opcode = second ? VJ_CPP_OPCODE_EQUAL_BOOL : VJ_CPP_OPCODE_BOOL_CONSTANT;
        if (second) {
            comparison.left = *first;
            comparison.right = *second;
        }
        const auto absent_equal = emit(comparison);
        if (!absent_equal) return std::nullopt;
        jump(*absent, *merge);

        active_ = *merge;
        if (tables_.phi_inputs.size() > UINT32_MAX - 2)
            return fail("direct CFG optional equality phi table exceeds ABI limits");
        VjCppScalarCfgInstruction phi{};
        phi.opcode = VJ_CPP_OPCODE_PHI;
        phi.result_type = VJ_CPP_SCALAR_BOOL;
        phi.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
        phi.phi_input_count = 2;
        tables_.phi_inputs.push_back({*present, *equal});
        tables_.phi_inputs.push_back({*absent, *absent_equal});
        const auto result = emit(phi);
        if (!result || !unequal) return result;
        VjCppScalarCfgInstruction negate{};
        negate.opcode = VJ_CPP_OPCODE_NOT_BOOL;
        negate.result_type = VJ_CPP_SCALAR_BOOL;
        negate.left = *result;
        return emit(negate);
    }
    const CheckedInstanceTypeView::FunctionReference* instance_reference(ExpressionUse use) const {
        if (!typed_body_ || !instance_types_ || !use) return nullptr;
        if (use.index) return *use.index <= UINT32_MAX ? instance_types_->reference(*typed_body_, static_cast<std::uint32_t>(*use.index)) : nullptr;
        return nullptr;
    }
    std::optional<uint32_t> function_value(const Symbol* binding, const Type* checked_type, ExpressionUse use) {
        const auto* reference = instance_reference(use);
        if (reference && (!binding || reference->declaration != binding->declaration ||
            !same_checked_type(reference->signature, checked_type)))
            return fail("direct CFG callable instance disagrees with its checked use");
        if (!binding || binding->kind != SYMBOL_FUNCTION || (!reference && !same_checked_type(binding->type, checked_type)))
            return fail("direct CFG callable lacks a checked declaration identity");
        VjCppScalarCfgInstruction instruction{};
        instruction.result_type = VJ_CPP_SCALAR_FUNCTION;
        const auto host_identity = static_cast<VJCompilerHostIdentity>(binding->compiler_host_identity);
        if (host_identity != VJCompilerHostIdentity::None) {
            const auto* host = vj_compiler_host_contract(host_identity);
            const auto* signature = binding->type;
            if (!host || !signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                signature->as.function.type_param_count || signature->as.function.is_variadic ||
                signature->as.function.param_count != host->arity || host->parameters.size() != host->arity ||
                !matches_host_type(signature->as.function.return_type, host->result) ||
                (host->arity && !signature->as.function.param_types))
                return fail("direct CFG host callable lacks a checked contract");
            for (size_t index = 0; index < host->arity; ++index)
                if (!matches_host_type(signature->as.function.param_types[index], host->parameters.begin()[index]))
                    return fail("direct CFG host callable parameter type mismatch");
            instruction.opcode = VJ_CPP_OPCODE_HOST_FUNCTION_ID;
            instruction.host_module_index = host->module;
            instruction.host_function_ordinal = binding->compiler_host_identity;
            return emit(instruction);
        }
        if (typed_body_ && instance_types_ && !reference)
            return fail("direct CFG callable lacks its indexed checked instance reference");
        const auto find_identity = [&](const Symbol* symbol) -> std::optional<std::uint32_t> {
            if (!functions_ || !symbol) return std::nullopt;
            if (const auto found = functions_->find(symbol); found != functions_->end()) return found->second;
            for (const auto& [candidate, identity] : *functions_)
                if (candidate && candidate->declaration == symbol->declaration) return identity;
            return std::nullopt;
        };
        const auto direct_identity = find_identity(binding);
        if (!reference && !direct_identity) {
            std::string detail = "direct CFG function value is outside the checked program";
            if (binding && binding->name) {
                detail += ": "; detail += binding->name;
                if (binding->module_path) { detail += " ("; detail += binding->module_path; detail += ")"; }
            }
            return fail(detail.c_str());
        }
        instruction.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
        instruction.target_function = reference ? reference->identity : *direct_identity;
        instruction.immediate = instruction.target_function;
        const auto result = emit(instruction);
        if (!result || !type_identities_) return result;
        const auto type_identity = type_identities_->find(checked_type);
        if (type_identity == type_identities_->end())
            return fail("direct CFG function value lacks an owned canonical type anchor");
        if (*result >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*result + 1);
        auto& root = tables_.value_type_roots[*result];
        if (root && root != type_identity->second)
            return fail("direct CFG function value has a conflicting canonical type anchor");
        root = type_identity->second;
        return retain_defaults(result, typed_structure(use));
    }
    std::optional<uint32_t> copy_local_value(const Type* type, uint32_t value,
        bool consume_temporary = false) {
        // Bytes and optional scalar boxes are immutable runtime values.
        type = resolve_type(type);
        const auto publish_root_for = [&](std::optional<uint32_t> result, const Type* root_type) -> std::optional<uint32_t> {
            if (!result || *result == UINT32_MAX || !type_identities_) return result;
            const auto resolved_root = source_type(root_type);
            const auto produced_scalar = value_scalars_[*result];
            if (resolved_root && resolved_root->nullable && resolved_root->type) {
                for (const auto& [candidate_type, candidate_identity] : *type_identities_) {
                    const auto candidate = source_type(candidate_type);
                    if (!candidate || candidate->nullable || !candidate->type ||
                        candidate->type->kind != resolved_root->type->kind ||
                        value_type(candidate->type) != produced_scalar) continue;
                    if (produced_scalar == VJ_CPP_SCALAR_HANDLE && layouts_ &&
                        (!layouts_->contains(candidate->type) || !layouts_->contains(resolved_root->type) ||
                         layouts_->at(candidate->type) != layouts_->at(resolved_root->type))) continue;
                    root_type = candidate_type;
                    break;
                }
            }
            auto found = type_identities_->find(resolve_type(root_type));
            if (found == type_identities_->end() && root_type) {
                auto match = type_identities_->end();
                for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                    if (!type_equal(candidate->first, root_type)) continue;
                    if (match != type_identities_->end()) { match = type_identities_->end(); break; }
                    match = candidate;
                }
                found = match;
            }
            if (found == type_identities_->end() && root_type && layouts_ && layouts_->contains(resolve_type(root_type))) {
                const auto layout = layouts_->at(resolve_type(root_type));
                auto match = type_identities_->end();
                for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                    if (!candidate->first || !layouts_->contains(candidate->first) || layouts_->at(candidate->first) != layout)
                        continue;
                    const auto source = source_type(candidate->first);
                    if (!source || !source->type || source->type->kind != resolve_type(root_type)->kind) continue;
                    if (match != type_identities_->end()) { match = type_identities_->end(); break; }
                    match = candidate;
                }
                found = match;
            }
            if (found == type_identities_->end() && root_type) {
                char requested[256]{};
                type_to_string(resolve_type(root_type), requested, sizeof(requested));
                auto match = type_identities_->end();
                for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                    char candidate_name[256]{};
                    type_to_string(resolve_type(candidate->first), candidate_name, sizeof(candidate_name));
                    if (std::strcmp(requested, candidate_name) != 0) continue;
                    if (match != type_identities_->end()) { match = type_identities_->end(); break; }
                    match = candidate;
                }
                found = match;
            }
            if (found == type_identities_->end()) {
                char type_name[256]{};
                type_to_string(resolve_type(root_type), type_name, sizeof(type_name));
                return fail((std::string("direct CFG copied aggregate lacks an owned canonical type anchor (kind=")+
                    std::to_string(root_type ? static_cast<unsigned>(root_type->kind) : 0U)+
                    ", name="+type_name+", identities="+std::to_string(type_identities_->size())+
                    ", has_layout="+(layouts_ && layouts_->contains(resolve_type(root_type)) ? "1" : "0")+")").c_str());
            }
            if (*result >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*result + 1);
            auto& root = tables_.value_type_roots[*result];
            if (root && root != found->second) return fail("direct CFG copied aggregate has a conflicting canonical type anchor");
            root = found->second;
            return result;
        };
        const auto publish_root = [&](std::optional<uint32_t> result) -> std::optional<uint32_t> {
            return publish_root_for(std::move(result), type);
        };
        const auto publish_copy_root = [&](std::optional<uint32_t> result, std::uint32_t source) -> std::optional<uint32_t> {
            if (result && source < tables_.value_type_roots.size() && tables_.value_type_roots[source]) {
                if (*result >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*result + 1);
                auto& root = tables_.value_type_roots[*result];
                if (root && root != tables_.value_type_roots[source]) return fail("direct CFG copied aggregate has a conflicting canonical type anchor");
                root = tables_.value_type_roots[source];
                return result;
            }
            return publish_root_for(std::move(result), type);
        };
        const auto resolved = source_type(type);
        if (!resolved) return fail("direct CFG copy has an unresolved source type");
        // Only immediate transfers consume this capability. Assignment expressions
        // keep their original input observable independently of the stored copy.
        if (consume_temporary && !resolved->nullable &&
            (resolved->type->kind == TypeKind::TYPE_ARRAY ||
             (resolved->type->kind == TypeKind::TYPE_STRUCT &&
              !resolved->type->as.structure.enum_declaration)) &&
            fresh_owned_values_.erase(value)) return value;
        if (resolved->nullable && resolved->type->kind == TypeKind::TYPE_ARRAY) {
            if (!layouts_ || !layouts_->contains(type) || layouts_->at(type) > UINT32_MAX - 6)
                return fail("direct CFG optional array copy lacks its checked layout");
            const auto layout = layouts_->at(type), identity = layout + 6;
            const uint32_t arguments[]{value};
            const auto present = aggregate_call(static_cast<uint32_t>(OptionalOperation::HasValue), identity,
                VJ_CPP_SCALAR_BOOL, arguments, optional_runtime_module); if (!present) return std::nullopt;
            const auto some = new_block(), none = new_block(), merge = new_block();
            if (!some || !none || !merge) return std::nullopt;
            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *present, *some, *none, VJ_CPP_SCALAR_VOID, 0};
            active_ = *some;
            // The unwrap result has the same admitted array layout as the
            // optional source. Keep the source's canonical root; constructing
            // a stack Type with nullable stripped would create an identity
            // that was never admitted into the checked type graph.
            const auto unwrapped = publish_root_for(aggregate_call(static_cast<uint32_t>(OptionalOperation::Unwrap), identity,
                VJ_CPP_SCALAR_HANDLE, arguments, optional_runtime_module), type); if (!unwrapped) return std::nullopt;
            const uint32_t copy_args[]{*unwrapped};
            const auto copied = publish_copy_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Copy), layout,
                VJ_CPP_SCALAR_HANDLE, copy_args, array_runtime_module), *unwrapped); if (!copied) return std::nullopt;
            const uint32_t wrap_args[]{*copied};
            const auto wrapped = publish_root_for(aggregate_call(static_cast<uint32_t>(OptionalOperation::Wrap), identity,
                VJ_CPP_SCALAR_NULLABLE_HANDLE, wrap_args, optional_runtime_module), type); if (!wrapped) return std::nullopt;
            const auto some_exit = active_; jump(some_exit, *merge); jump(*none, *merge); active_ = *merge;
            if (tables_.phi_inputs.size() > UINT32_MAX - 2) return fail("direct CFG optional copy phi exceeds ABI limits");
            VjCppScalarCfgInstruction phi{};
            phi.opcode = VJ_CPP_OPCODE_PHI; phi.result_type = VJ_CPP_SCALAR_NULLABLE_HANDLE;
            phi.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size()); phi.phi_input_count = 2;
            tables_.phi_inputs.push_back({some_exit, *wrapped}); tables_.phi_inputs.push_back({*none, value});
            return publish_root(emit(phi));
        }
        // Interface values are boxed references. Copying one preserves the
        // handle and its nominal interface root; it does not use the concrete
        // implementation's aggregate layout.
        if (resolved->type->kind == TypeKind::TYPE_INTERFACE)
            return publish_copy_root(value, value);
        if (value_type(type) != VJ_CPP_SCALAR_HANDLE || resolved->type->kind == TypeKind::TYPE_BYTES ||
            resolved->type->kind == TypeKind::TYPE_ANY || resolved->type->kind == TypeKind::TYPE_OBJECT) return value;
        const uint32_t arguments[]{value};
        if (!layouts_ || !layouts_->contains(type))
            return fail("direct CFG copied aggregate lacks its checked layout");
        if (resolved->type->kind == TypeKind::TYPE_STRUCT && resolved->type->as.structure.enum_declaration)
            return publish_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Copy), layouts_->at(type),
                VJ_CPP_SCALAR_HANDLE, arguments, variant_runtime_module));
        return publish_copy_root(aggregate_call(resolved->type->kind == TypeKind::TYPE_ARRAY
                ? static_cast<uint32_t>(ArrayOperation::Copy) : static_cast<uint32_t>(RecordOperation::Copy),
            layouts_->at(type), VJ_CPP_SCALAR_HANDLE, arguments,
            resolved->type->kind == TypeKind::TYPE_ARRAY ? array_runtime_module : record_runtime_module), value);
    }
    bool same_checked_type(const Type* left, const Type* right) const {
        return same_resolved_type(resolve_type(left), resolve_type(right));
    }
    // Resolved graphs own concrete children. Qualifier views used below are
    // synchronous values, never addresses admitted to the frozen instance map.
    bool same_resolved_type(const Type* left, const Type* right) const {
        struct TypePair {
            const Type* left;
            const Type* right;
            bool left_nullable;
            bool right_nullable;
            bool operator==(const TypePair& other) const noexcept {
                return left == other.left && right == other.right &&
                    left_nullable == other.left_nullable && right_nullable == other.right_nullable;
            }
        };
        struct TypePairHash {
            std::size_t operator()(const TypePair& pair) const noexcept {
                auto hash = std::hash<const void*>{}(pair.left) ^
                    (std::hash<const void*>{}(pair.right) << 1);
                hash ^= static_cast<std::size_t>(pair.left_nullable) << 2;
                hash ^= static_cast<std::size_t>(pair.right_nullable) << 3;
                return hash;
            }
        };
        std::pmr::unordered_set<TypePair, TypePairHash> seen(resource_for(memory_));
        const auto equal = [&](const auto& self, const Type* raw_left, const Type* raw_right) -> bool {
            const auto a = source_type(raw_left);
            const auto b = source_type(raw_right);
            if (!a || !b || a->nullable != b->nullable) return false;
            if (a->type == b->type) return true;
            const TypePair pair{a->type, b->type, a->nullable, b->nullable};
            if (!seen.emplace(pair).second) return true;
            if (a->type->kind != b->type->kind) return false;
            const auto flags_without_inferred_and_nullable =
                ~(static_cast<uint32_t>(TypeFlags::TYPE_FLAG_INFERRED) |
                  static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE));
            if ((a->type->flags & flags_without_inferred_and_nullable) !=
                (b->type->flags & flags_without_inferred_and_nullable)) return false;
            switch (a->type->kind) {
            case TypeKind::TYPE_FUNCTION:
                if (a->type->as.function.param_count != b->type->as.function.param_count ||
                    a->type->as.function.min_arity != b->type->as.function.min_arity ||
                    a->type->as.function.is_variadic != b->type->as.function.is_variadic ||
                    a->type->as.function.type_param_count != b->type->as.function.type_param_count ||
                    !self(self, a->type->as.function.return_type, b->type->as.function.return_type)) return false;
                for (size_t i = 0; i < a->type->as.function.param_count; ++i)
                    if (!self(self, a->type->as.function.param_types[i], b->type->as.function.param_types[i])) return false;
                return true;
            case TypeKind::TYPE_TASK:
                return self(self, a->type->as.task.result_type, b->type->as.task.result_type);
            case TypeKind::TYPE_ARRAY:
                return a->type->as.array.size == b->type->as.array.size &&
                    self(self, a->type->as.array.element_type, b->type->as.array.element_type);
            case TypeKind::TYPE_STRUCT: {
                if (type_identities_) {
                    const auto first = type_identities_->find(a->type), second = type_identities_->find(b->type);
                    if (first != type_identities_->end() && second != type_identities_->end())
                        return first->second == second->second;
                }
                return vj::semantic::type_struct_same_declaration(a->type, b->type) ||
                    (!a->type->as.structure.definition_declaration &&
                     !b->type->as.structure.definition_declaration &&
                     !a->type->as.structure.defining_module_path &&
                     !b->type->as.structure.defining_module_path &&
                     type_equal(a->type, b->type));
            }
            default:
                return type_equal(a->type, b->type);
            }
        };
        return equal(equal, left, right);
    }
    bool same_representation(const Type* left, const Type* right) {
        left = resolve_type(left); right = resolve_type(right);
        if (!type_identities_ || !type_identities_->contains(left) || !type_identities_->contains(right) ||
            type_identities_->at(left) != type_identities_->at(right)) return false;
        const auto a = value_type(left), b = value_type(right);
        if (!a || !b || *a != *b) return false;
        if (*a == VJ_CPP_SCALAR_HANDLE || *a == VJ_CPP_SCALAR_NULLABLE_HANDLE)
            return layouts_ && layouts_->contains(left) && layouts_->contains(right) &&
                layouts_->at(left) == layouts_->at(right);
        return true;
    }
    std::optional<uint32_t> fail(const char* message) {
        error_ = message;
        return std::nullopt;
    }
    std::optional<uint32_t> fail(std::string message) {
        error_ = std::move(message);
        return std::nullopt;
    }
    std::optional<uint32_t> emit(VjCppScalarCfgInstruction instruction) {
        if (instruction.result_type == VJ_CPP_SCALAR_VOID) {
            instruction.result = UINT32_MAX;
            blocks_[active_].instructions.push_back(instruction);
            return UINT32_MAX;
        }
        if (value_scalars_.size() == UINT32_MAX) return fail("direct CFG value table exceeds ABI limits");
        instruction.result = static_cast<uint32_t>(value_scalars_.size());
        value_scalars_.push_back(instruction.result_type);
        blocks_[active_].instructions.push_back(instruction);
        return instruction.result;
    }
    const VariantPayload* variant_payload(const Type* type, const Symbol* variant) const {
        if (!variant_payloads_ || !variant || !variant->enum_decl || !variant->enum_variant) return nullptr;
        const auto found = variant_payloads_->find(type);
        if (found == variant_payloads_->end()) return nullptr;
        const auto index = variant->enum_discriminant;
        if (index >= found->second.size() || index >= variant->enum_decl->variant_count ||
            !variant->enum_decl->variants || &variant->enum_decl->variants[index] != variant->enum_variant) return nullptr;
        return &found->second[index];
    }
    std::optional<uint32_t> publish_checked_root(std::optional<uint32_t> value, const Type* type) {
        if (!value || !type_identities_) return value;
        const auto identity = checked_root_identity(type);
        if (!identity) return std::nullopt;
        return publish_owned_root(value, *identity);
    }
    std::optional<uint32_t> checked_root_identity(const Type* type) {
        auto found = type_identities_->find(type);
        if (found == type_identities_->end())
            found = type_identities_->find(resolve_type(type));
        if (found == type_identities_->end() && type && resolve_type(type)->kind == TypeKind::TYPE_UNKNOWN)
            found = std::find_if(type_identities_->begin(), type_identities_->end(), [](const auto& candidate) {
                return candidate.first && candidate.first->kind == TypeKind::TYPE_ANY;
            });
        if (found == type_identities_->end()) {
            auto match = type_identities_->end();
            bool ambiguous = false;
            for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                if (!same_resolved_type(resolve_type(candidate->first), resolve_type(type))) continue;
                if (match == type_identities_->end()) {
                    match = candidate;
                    continue;
                }
                if (candidate->second == match->second) continue;
                ambiguous = true;
                break;
            }
            found = ambiguous ? type_identities_->end() : match;
        }
        if (found == type_identities_->end()) {
            char type_name[256]{};
            type_to_string(resolve_type(type), type_name, sizeof(type_name));
            return fail(std::string("direct CFG generated value lacks an owned canonical type anchor (type=") +
                (type_name[0] ? type_name : "<unknown>") + ")");
        }
        return found->second;
    }
    std::optional<uint32_t> publish_owned_root(std::optional<uint32_t> value, std::uint32_t identity) {
        if (!value || !type_identities_) return value;
        if (!identity) return fail("direct CFG generated value lacks an owned type root");
        if (*value >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*value + 1);
        auto& root = tables_.value_type_roots[*value];
        if (root && root != identity) {
            const auto describe_identity = [this](std::uint32_t candidate) {
                char name[256]{};
                for (const auto& [type, owned] : *type_identities_) {
                    if (owned != candidate) continue;
                    type_to_string(resolve_type(type), name, sizeof(name));
                    break;
                }
                return std::string(name[0] ? name : "<unknown>");
            };
            return fail(std::string("direct CFG generated aggregate has a conflicting canonical type anchor") +
                " (result=" + std::to_string(*value) + ", existing=" + std::to_string(root) +
                ":" + describe_identity(root) + ", requested=" + std::to_string(identity) +
                ":" + describe_identity(identity) + ")");
        }
        root = identity;
        return value;
    }
    bool bind_payload_identifier(const ASTPattern* pattern, const Type* expected, std::uint32_t value) {
        if (pattern && pattern->kind == ASTPatternKind::PATTERN_WILDCARD) return true;
        const auto* binding = pattern ? pattern_binding(pattern) : nullptr;
        const auto type = value_type(expected);
        if (!pattern || pattern->kind != ASTPatternKind::PATTERN_IDENTIFIER || !binding || !type ||
            *type == VJ_CPP_SCALAR_VOID || !same_checked_type(pattern_type(pattern), expected) ||
            !same_checked_type(binding->type, expected) || locals_.contains(binding) || next_local_ == UINT32_MAX) {
            fail("direct CFG enum payload projection lacks its checked binding"); return false;
        }
        const auto slot = next_local_++; locals_.emplace(binding, slot);
        store(slot, *type, value); return true;
    }
    bool bind_payload_identifier(const CheckedTypedBody::Pattern& pattern, const Type* expected, std::uint32_t value) {
        if (pattern.kind == ASTPatternKind::PATTERN_WILDCARD) return true;
        const auto* binding = pattern.binding;
        const auto type = value_type(expected);
        if (pattern.kind != ASTPatternKind::PATTERN_IDENTIFIER || !binding || !type ||
            *type == VJ_CPP_SCALAR_VOID || !same_checked_type(pattern.type, expected) ||
            !same_checked_type(binding->type, expected) || locals_.contains(binding) || next_local_ == UINT32_MAX) {
            fail(std::string("direct CFG enum payload projection lacks its sealed checked binding (kind=") +
                std::to_string(static_cast<unsigned>(pattern.kind)) + ", binding=" +
                (binding ? "present" : "missing") + ", type=" + (type ? "present" : "missing") +
                ", expected=" + (expected ? "present" : "missing") + ")"); return false;
        }
        const auto slot = next_local_++; locals_.emplace(binding, slot);
        store(slot, *type, value); return true;
    }
    bool bind_nested_variant_pattern(const CheckedTypedBody::Pattern& pattern, const Type* type,
        const Symbol* variant, std::uint32_t subject, std::uint32_t mismatch) {
        const auto owner = source_type(type);
        if (!owner || owner->nullable || owner->type->kind != TypeKind::TYPE_STRUCT ||
            !variant || !variant->enum_variant ||
            !same_enum_decl(variant->enum_decl, owner->type->as.structure.enum_declaration) ||
            variant->enum_discriminant > INT64_MAX)
            { fail("direct CFG nested enum pattern lacks its checked variant identity"); return false; }
        VjCppScalarCfgInstruction discriminant{};
        discriminant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
        discriminant.result_type = VJ_CPP_SCALAR_INT;
        discriminant.immediate = static_cast<int64_t>(variant->enum_discriminant);
        const auto tag = emit(discriminant);
        const auto layout = layouts_->at(type);
        if (!tag || !layout) { fail("direct CFG nested enum pattern has no checked layout"); return false; }
        const std::uint32_t arguments[]{subject, *tag};
        const auto condition = aggregate_call(static_cast<uint32_t>(VariantOperation::Is), layout,
            VJ_CPP_SCALAR_BOOL, arguments, variant_runtime_module);
        const auto selected = new_block();
        if (!condition || !selected) return false;
        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *condition,
            *selected, mismatch, VJ_CPP_SCALAR_VOID, 0};
        active_ = *selected;
        if (pattern.variant_inner_index == UINT32_MAX) return true;
        if (pattern.variant_inner_index >= typed_body_->patterns.size())
            { fail("direct CFG nested enum payload is outside its sealed body"); return false; }
        const auto& inner = typed_body_->patterns[pattern.variant_inner_index];
        return inner.kind == ASTPatternKind::PATTERN_WILDCARD ||
            bind_variant_payload(inner, type, variant, arguments, mismatch);
    }
    bool match_payload_literal(const CheckedTypedBody::Pattern& pattern, const Type* expected,
        std::uint32_t value, std::uint32_t mismatch) {
        const auto literal_type = pattern.literal_expression_index == UINT32_MAX ? nullptr
            : sealed_expression_type(pattern.literal_expression_index);
        const auto literal = pattern.literal_expression_index == UINT32_MAX ? std::optional<std::uint32_t>{}
            : sealed_expression(pattern.literal_expression_index, 1);
        const auto scalar = value_type(expected);
        if (!literal || !literal_type || !scalar || !same_checked_type(literal_type, expected))
            { fail("direct CFG enum payload literal lacks its checked value"); return false; }
        std::optional<std::uint32_t> condition;
        if (*scalar == VJ_CPP_SCALAR_INT || *scalar == VJ_CPP_SCALAR_BOOL || *scalar == VJ_CPP_SCALAR_FLOAT) {
            VjCppScalarCfgInstruction equal{};
            equal.opcode = *scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT
                : *scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL : VJ_CPP_OPCODE_EQUAL_FLOAT;
            equal.result_type = VJ_CPP_SCALAR_BOOL;
            equal.left = value;
            equal.right = *literal;
            condition = emit(equal);
        } else if (*scalar == VJ_CPP_SCALAR_STRING) {
            const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
            if (!contract) { fail("direct CFG enum payload string literal lacks its equality contract"); return false; }
            const std::uint32_t arguments[]{value, *literal};
            condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL, arguments, contract->module);
        } else { fail("direct CFG enum payload literal representation is unsupported"); return false; }
        const auto matched = new_block();
        if (!condition || !matched) return false;
        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *condition,
            *matched, mismatch, VJ_CPP_SCALAR_VOID, 0};
        active_ = *matched;
        return true;
    }
    bool bind_variant_payload(const ASTPattern& inner, const Type* type, const Symbol* variant,
        std::span<const uint32_t> arguments) {
        const auto* descriptor = variant_payload(type, variant);
        if (!descriptor || !descriptor->layout) {
            const auto payload_type = value_type(pattern_type(&inner));
            if (!payload_type || *payload_type == VJ_CPP_SCALAR_VOID) {
                fail("direct CFG enum payload runtime type is unsupported"); return false;
            }
            const auto payload = publish_checked_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Payload), layouts_->at(type),
                *payload_type, arguments, variant_runtime_module), pattern_type(&inner));
            return payload && bind_payload_identifier(&inner, pattern_type(&inner), *payload);
        }
        std::pmr::vector<std::pair<const ASTPattern*, size_t>> projections(resource_for(memory_));
        if (inner.kind == ASTPatternKind::PATTERN_TUPLE && !variant->enum_variant->is_struct_variant) {
            if (inner.as.array.element_count != descriptor->fields.size() || !inner.as.array.elements || inner.as.array.rest) {
                fail("direct CFG enum tuple pattern has an incompatible payload schema"); return false;
            }
            for (size_t i = 0; i < descriptor->fields.size(); ++i) projections.emplace_back(inner.as.array.elements[i], i);
        } else if (inner.kind == ASTPatternKind::PATTERN_STRUCT && variant->enum_variant->is_struct_variant) {
            if ((inner.as.struct_pattern.field_count && !inner.as.struct_pattern.fields) || inner.as.struct_pattern.rest) {
                fail("direct CFG enum record pattern has incomplete payload fields"); return false;
            }
            std::pmr::unordered_set<size_t> selected(resource_for(memory_));
            for (size_t i = 0; i < inner.as.struct_pattern.field_count; ++i) {
                const auto& field = inner.as.struct_pattern.fields[i];
                if (!field.name || !field.pattern) {
                    fail("direct CFG enum record pattern lacks checked field binding"); return false;
                }
                const auto found = std::find(descriptor->names.begin(), descriptor->names.end(),
                    std::string_view(field.name, field.name_length));
                const auto index = static_cast<size_t>(found - descriptor->names.begin());
                if (found == descriptor->names.end() || !selected.insert(index).second) {
                    fail("direct CFG enum record pattern has an invalid field identity"); return false;
                }
                projections.emplace_back(field.pattern, index);
            }
        } else {
            fail("direct CFG enum aggregate pattern form is not implemented"); return false;
        }
        const auto payload = publish_owned_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Payload), layouts_->at(type),
            VJ_CPP_SCALAR_HANDLE, arguments, variant_runtime_module), descriptor->type_root);
        if (!payload) return false;
        for (const auto& [pattern, index] : projections) {
            if (pattern && pattern->kind == ASTPatternKind::PATTERN_WILDCARD) continue;
            const auto field_type = value_type(descriptor->fields[index]); if (!field_type) return false;
            VjCppScalarCfgInstruction position{};
            position.opcode = VJ_CPP_OPCODE_INT_CONSTANT; position.result_type = VJ_CPP_SCALAR_INT;
            position.immediate = static_cast<int64_t>(index);
            const auto field = emit(position); if (!field) return false;
            const uint32_t read[]{*payload, *field};
            const auto value = publish_checked_root(aggregate_call(static_cast<uint32_t>(RecordOperation::Read), descriptor->layout,
                *field_type, read, record_runtime_module), descriptor->fields[index]);
            if (!value || !bind_payload_identifier(pattern, descriptor->fields[index], *value)) return false;
        }
        return true;
    }
    bool bind_variant_payload(const CheckedTypedBody::Pattern& inner, const Type* type, const Symbol* variant,
        std::span<const uint32_t> arguments, std::uint32_t mismatch) {
        const auto* descriptor = variant_payload(type, variant);
        if (!descriptor || !descriptor->layout) {
            const auto payload_type = value_type(inner.type);
            if (!payload_type || *payload_type == VJ_CPP_SCALAR_VOID) {
                fail("direct CFG enum payload runtime type is unsupported"); return false;
            }
            const auto payload = publish_checked_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Payload), layouts_->at(type),
                *payload_type, arguments, variant_runtime_module), inner.type);
            if (!payload) return false;
            if (inner.kind == ASTPatternKind::PATTERN_VARIANT)
                return bind_nested_variant_pattern(inner, inner.type, inner.variant, *payload, mismatch);
            if (inner.kind == ASTPatternKind::PATTERN_LITERAL)
                return match_payload_literal(inner, inner.type, *payload, mismatch);
            return bind_payload_identifier(inner, inner.type, *payload);
        }
        std::pmr::vector<std::pair<const CheckedTypedBody::Pattern*, size_t>> projections(resource_for(memory_));
        if (inner.kind == ASTPatternKind::PATTERN_TUPLE && !variant->enum_variant->is_struct_variant) {
            if (inner.variant_element_indices.size() != descriptor->fields.size() || inner.variant_inner_has_rest) {
                fail("direct CFG enum tuple pattern has an incompatible sealed payload schema"); return false;
            }
            for (size_t index = 0; index < descriptor->fields.size(); ++index) {
                const auto pattern_index = inner.variant_element_indices[index];
                if (pattern_index >= typed_body_->patterns.size()) {
                    fail("direct CFG enum tuple pattern has an invalid sealed child identity"); return false;
                }
                projections.emplace_back(&typed_body_->patterns[pattern_index], index);
            }
        } else if (inner.kind == ASTPatternKind::PATTERN_STRUCT && variant->enum_variant->is_struct_variant) {
            if (inner.variant_inner_has_rest || inner.variant_field_pattern_indices.size() != inner.variant_field_names.size()) {
                fail("direct CFG enum record pattern has incomplete sealed payload fields"); return false;
            }
            std::pmr::unordered_set<size_t> selected(resource_for(memory_));
            for (size_t index = 0; index < inner.variant_field_pattern_indices.size(); ++index) {
                const auto& name = inner.variant_field_names[index];
                const auto found = std::find(descriptor->names.begin(), descriptor->names.end(), std::string_view(name));
                const auto field_index = static_cast<size_t>(found - descriptor->names.begin());
                const auto pattern_index = inner.variant_field_pattern_indices[index];
                if (found == descriptor->names.end() || !selected.insert(field_index).second ||
                    pattern_index >= typed_body_->patterns.size()) {
                    fail("direct CFG enum record pattern has an invalid sealed field identity"); return false;
                }
                projections.emplace_back(&typed_body_->patterns[pattern_index], field_index);
            }
        } else {
            fail("direct CFG enum aggregate pattern form is not implemented"); return false;
        }
        const auto payload = publish_owned_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Payload), layouts_->at(type),
            VJ_CPP_SCALAR_HANDLE, arguments, variant_runtime_module), descriptor->type_root);
        if (!payload) return false;
        for (const auto& [pattern, index] : projections) {
            if (!pattern) { fail("direct CFG enum payload pattern is outside the sealed product"); return false; }
            if (pattern->kind == ASTPatternKind::PATTERN_WILDCARD) continue;
            const auto field_type = value_type(descriptor->fields[index]); if (!field_type) return false;
            VjCppScalarCfgInstruction position{};
            position.opcode = VJ_CPP_OPCODE_INT_CONSTANT; position.result_type = VJ_CPP_SCALAR_INT;
            position.immediate = static_cast<int64_t>(index);
            const auto field = emit(position); if (!field) return false;
            const uint32_t read[]{*payload, *field};
            const auto value = publish_checked_root(aggregate_call(static_cast<uint32_t>(RecordOperation::Read), descriptor->layout,
                *field_type, read, record_runtime_module), descriptor->fields[index]);
            if (!value) return false;
            if (pattern->kind == ASTPatternKind::PATTERN_VARIANT) {
                if (!bind_nested_variant_pattern(*pattern, descriptor->fields[index], pattern->variant,
                    *value, mismatch)) return false;
            } else if (pattern->kind == ASTPatternKind::PATTERN_LITERAL) {
                if (!match_payload_literal(*pattern, descriptor->fields[index], *value, mismatch)) return false;
            } else if (!bind_payload_identifier(*pattern, descriptor->fields[index], *value)) return false;
        }
        return true;
    }
    std::optional<uint32_t> construct_variant(const Symbol* variant, const Type* result_type,
        std::span<const uint32_t> payload) {
        const auto owner = source_type(result_type);
        if (!variant || !variant->enum_variant ||
            (variant->kind != SYMBOL_ENUM_MEMBER && !variant->enum_decl))
            return fail("direct CFG enum constructor lacks its checked variant");
        if (!owner || owner->nullable || owner->type->kind != TypeKind::TYPE_STRUCT)
            return fail("direct CFG enum constructor lacks a non-null checked nominal type");
        if (!same_enum_decl(variant->enum_decl, owner->type->as.structure.enum_declaration))
            return fail("direct CFG enum constructor declaration differs from its checked result owner");
        if (!layouts_ || !layouts_->contains(result_type))
            return fail("direct CFG enum constructor result type lacks a bound layout");
        if (variant->enum_discriminant > INT64_MAX ||
            payload.size() != (variant->enum_variant->is_struct_variant ?
                variant->enum_variant->field_count : variant->enum_variant->tuple_type_count))
            return fail("direct CFG enum constructor tag or payload disagrees with its checked variant");
        VjCppScalarCfgInstruction tag{};
        tag.opcode = VJ_CPP_OPCODE_INT_CONSTANT; tag.result_type = VJ_CPP_SCALAR_INT;
        tag.immediate = static_cast<int64_t>(variant->enum_discriminant);
        const auto tag_value = emit(tag); if (!tag_value) return std::nullopt;
        std::pmr::vector<uint32_t> arguments(resource_for(memory_));
        arguments.push_back(*tag_value);
        if (variant->enum_variant->is_struct_variant || payload.size() > 1) {
            const auto* descriptor = variant_payload(result_type, variant);
            if (!descriptor || !descriptor->layout || descriptor->fields.size() != payload.size())
                return fail("direct CFG enum aggregate payload lacks its bound schema");
            const auto record = publish_owned_root(aggregate_call(static_cast<uint32_t>(RecordOperation::Construct), descriptor->layout,
                VJ_CPP_SCALAR_HANDLE, payload, record_runtime_module), descriptor->type_root);
            if (!record) return std::nullopt;
            arguments.push_back(*record);
        } else arguments.insert(arguments.end(), payload.begin(), payload.end());
        return publish_checked_root(aggregate_call(static_cast<uint32_t>(VariantOperation::Construct),
            layouts_->at(result_type), VJ_CPP_SCALAR_HANDLE, arguments, variant_runtime_module), result_type);
    }
    // A borrowed receiver may only be consumed by the next checked access.
    // Index evaluation cannot call user code, mutate values, or suspend.
    static bool borrowable_access_chain(ExpressionUse node, size_t depth = 0) {
        using enum ASTExprType;
        if (!node || depth > 256) return false;
        if (node->type == EXPR_IDENTIFIER) return true;
        if (node->type == EXPR_MEMBER)
            return borrowable_access_chain(node->as.member.object, depth + 1);
        if (node->type == EXPR_INDEX) {
            const auto* index = node->as.index.index;
            return index && (index->type == EXPR_INTEGER || index->type == EXPR_IDENTIFIER) &&
                borrowable_access_chain(node->as.index.array, depth + 1);
        }
        return false;
    }

    bool checked_borrowable_access_chain(ExpressionUse node) {
        if (!typed_body_) return borrowable_access_chain(node);
        const auto* structure = typed_structure(node);
        if (!structure || !structure->borrowable_access_chain_complete) {
            fail("direct CFG borrowability lacks sealed expression metadata");
            return false;
        }
        return structure->borrowable_access_chain;
    }

    struct PlaceProjection {
        uint32_t layout;
        uint32_t index;
        uint32_t module;
        const Type* type;
    };
    struct Place {
        uint32_t slot;
        bool global;
        const Type* root_type;
        const Type* type;
        std::pmr::vector<PlaceProjection> projections;
        Place(uint32_t slot_value, bool is_global, const Type* root, const Type* current,
            std::pmr::memory_resource* resource)
            : slot(slot_value), global(is_global), root_type(root), type(current), projections(resource) {}
    };
    std::optional<Place> checked_place(ExpressionUse target, size_t depth) {
        using enum ASTExprType;
        if (!target || depth > 256) { fail("direct CFG Place path exceeds its checked depth"); return std::nullopt; }
        const auto* target_structure = typed_body_ ? typed_structure(target) : nullptr;
        if (typed_body_ && !target_structure) {
            fail("direct CFG Place target lacks its indexed structure"); return std::nullopt;
        }
        const auto target_kind = target_structure ? target_structure->kind : target->type;
        if (target_kind == EXPR_IDENTIFIER) {
            const auto* binding = target_structure ? target_structure->binding : target->as.identifier.checked_binding;
            if (!binding || !(binding->flags & SYMBOL_FLAG_MUTABLE) ||
                !same_checked_type(expression_type(target), binding->type) || !value_type(binding->type)) {
                fail("direct CFG Place requires a checked mutable storage root"); return std::nullopt;
            }
            if (globals_ && globals_->contains(binding))
                return Place{globals_->at(binding), true, resolve_type(binding->type), resolve_type(binding->type), resource_for(memory_)};
            if (locals_.contains(binding))
                return Place{locals_.at(binding), false, resolve_type(binding->type), resolve_type(binding->type), resource_for(memory_)};
            fail("direct CFG Place root is outside canonical storage"); return std::nullopt;
        }
        const bool member = target_kind == EXPR_MEMBER;
        if (!member && target_kind != EXPR_INDEX) {
            fail("direct CFG Place requires field or array projections"); return std::nullopt;
        }
        const auto receiver = target_structure ? typed_operand(target, 0)
            : (member ? target->as.member.object : target->as.index.array);
        auto place = checked_place(receiver, depth + 1);
        if (!place) return std::nullopt;
        const auto* receiver_type = target_structure ? operand_type(target, 0, target_structure)
            : expression_type(receiver);
        const auto owner = source_type(receiver_type);
        const bool dynamic_object = owner && (owner->type->kind == TypeKind::TYPE_OBJECT ||
            owner->type->kind == TypeKind::TYPE_UNKNOWN);
        if (!owner || owner->nullable || !same_checked_type(place->type, receiver_type) ||
            (!dynamic_object && (!layouts_ || !layouts_->contains(receiver_type)))) {
            fail("direct CFG Place projection lacks a checked aggregate layout"); return std::nullopt;
        }
        std::optional<uint32_t> index;
        const Type* selected = nullptr;
        if (dynamic_object) {
            selected = expression_type(target);
            if (member) {
                const std::string_view name = target_structure ? std::string_view(target_structure->member_name)
                    : std::string_view(target->as.member.member, target->as.member.member_length);
                if (!literals_) { fail("direct CFG object Place lacks its literal owner"); return std::nullopt; }
                const auto id = literals_->append(name, error_);
                if (!id) return std::nullopt;
                VjCppScalarCfgInstruction key{};
                key.opcode = VJ_CPP_OPCODE_STRING_CONSTANT; key.result_type = VJ_CPP_SCALAR_STRING;
                key.immediate = static_cast<int64_t>(*id); index = emit(key);
            } else {
                const auto key = target_structure ? typed_operand(target, 1) : target->as.index.index;
                if (!key || (scalar(expression_type(key)) != VJ_CPP_SCALAR_STRING &&
                    scalar(expression_type(key)) != VJ_CPP_SCALAR_INT)) {
                    fail("direct CFG object Place requires a string or integer key"); return std::nullopt;
                }
                index = expression(key, depth + 1);
            }
        } else if (member) {
            if (owner->type->kind != TypeKind::TYPE_STRUCT || owner->type->as.structure.enum_declaration) {
                fail("direct CFG Place field requires a checked record"); return std::nullopt;
            }
            const auto* access_structure = target_structure;
            const std::string_view member_name = access_structure != nullptr
                ? std::string_view(access_structure->member_name)
                : std::string_view(target->as.member.member ? target->as.member.member : "", target->as.member.member_length);
            const auto& record = owner->type->as.structure;
            size_t field = 0;
            while (field < record.field_count && std::string_view(record.fields[field].name,
                record.fields[field].name_length) != member_name) ++field;
            if (field == record.field_count || record.fields[field].is_readonly || field > INT64_MAX) {
                fail("direct CFG Place field is absent or readonly"); return std::nullopt;
            }
            selected = record.fields[field].type;
            VjCppScalarCfgInstruction ordinal{};
            ordinal.opcode = VJ_CPP_OPCODE_INT_CONSTANT; ordinal.result_type = VJ_CPP_SCALAR_INT;
            ordinal.immediate = static_cast<int64_t>(field); index = emit(ordinal);
        } else {
            const auto expression_index = target_structure ? typed_operand(target, 1) : target->as.index.index;
            if (owner->type->kind != TypeKind::TYPE_ARRAY || !expression_index ||
                scalar(target_structure ? operand_type(target, 1, target_structure) : expression_type(expression_index)) != VJ_CPP_SCALAR_INT) {
                fail("direct CFG Place index requires a checked array and integer"); return std::nullopt;
            }
            selected = owner->type->as.array.element_type;
            index = expression(expression_index, depth + 1);
        }
        if (!index || !selected || !same_checked_type(selected, expression_type(target))) {
            fail("direct CFG Place projection has a mismatched checked type"); return std::nullopt;
        }
        place->projections.push_back({dynamic_object ? 0u : layouts_->at(receiver_type), *index,
            dynamic_object ? object_runtime_module : member ? record_runtime_module : array_runtime_module, selected});
        place->type = selected;
        return place;
    }
    std::optional<std::pmr::vector<uint32_t>> load_place(const Place& place, size_t count) {
        const auto root_type = value_type(place.root_type);
        if (!root_type || *root_type == VJ_CPP_SCALAR_VOID || count > place.projections.size()) {
            fail("direct CFG Place load has an invalid storage type or path"); return std::nullopt;
        }
        VjCppScalarCfgInstruction load{};
        load.opcode = place.global ? VJ_CPP_OPCODE_LOAD_GLOBAL : VJ_CPP_OPCODE_LOAD_LOCAL;
        load.local_slot = place.slot; load.result_type = *root_type;
        const auto root = publish_checked_root(emit(load), place.root_type); if (!root) return std::nullopt;
        std::pmr::vector<uint32_t> values(resource_for(memory_));
        values.push_back(*root);
        for (size_t index = 0; index < count; ++index) {
            const auto& projection = place.projections[index];
            const auto type = value_type(projection.type); if (!type) return std::nullopt;
            const uint32_t arguments[]{values.back(), projection.index};
            std::optional<uint32_t> child;
            if (projection.module == object_runtime_module) {
                const auto* parent_type = index ? place.projections[index - 1].type : place.root_type;
                child = publish_checked_root(aggregate_call(static_cast<uint32_t>(value_scalars_[projection.index] == VJ_CPP_SCALAR_INT
                    ? ObjectOperation::Index : ObjectOperation::Read), 0,
                    VJ_CPP_SCALAR_HANDLE, arguments, object_runtime_module), parent_type);
                const auto selected = source_type(projection.type);
                if (!child || !selected) return std::nullopt;
                if (selected->type->kind != TypeKind::TYPE_ANY && selected->type->kind != TypeKind::TYPE_OBJECT &&
                    selected->type->kind != TypeKind::TYPE_UNKNOWN) {
                    const auto identity = type_identities_->find(resolve_type(projection.type));
                    if (identity == type_identities_->end()) { fail("object Place lacks its field identity"); return std::nullopt; }
                    const uint32_t dynamic[]{*child};
                    child = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Unbox), identity->second,
                        *type, dynamic, any_runtime_module), projection.type);
                }
            } else child = publish_checked_root(aggregate_call(projection.module == record_runtime_module
                    ? static_cast<uint32_t>(RecordOperation::Read) : static_cast<uint32_t>(ArrayOperation::Read),
                projection.layout, *type, arguments, projection.module), projection.type);
            if (!child) return std::nullopt;
            values.push_back(*child);
        }
        return values;
    }
    bool commit_place(const Place& place, std::span<const uint32_t> parents, uint32_t value) {
        if (parents.size() != place.projections.size()) {
            fail("direct CFG Place commit has an incomplete receiver path"); return false;
        }
        for (size_t index = place.projections.size(); index > 0; --index) {
            const auto& projection = place.projections[index - 1];
            const auto* parent_type = index == 1 ? place.root_type : place.projections[index - 2].type;
            if (projection.module == object_runtime_module) {
                const auto selected = source_type(projection.type);
                if (!selected) return false;
                if (selected->type->kind != TypeKind::TYPE_ANY && selected->type->kind != TypeKind::TYPE_OBJECT &&
                    selected->type->kind != TypeKind::TYPE_UNKNOWN) {
                    const auto identity = type_identities_->find(resolve_type(projection.type));
                    if (identity == type_identities_->end()) { fail("object Place lacks its field identity"); return false; }
                    const uint32_t input[]{value};
                    const auto boxed = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box),
                        identity->second, VJ_CPP_SCALAR_HANDLE, input, any_runtime_module), parent_type);
                    if (!boxed) return false;
                    value = *boxed;
                }
            }
            const uint32_t arguments[]{parents[index - 1], projection.index, value};
            const auto updated = publish_checked_root(aggregate_call(projection.module == object_runtime_module
                    ? static_cast<uint32_t>(value_scalars_[projection.index] == VJ_CPP_SCALAR_INT
                        ? ObjectOperation::IndexWrite : ObjectOperation::Write) : projection.module == record_runtime_module
                    ? static_cast<uint32_t>(RecordOperation::Write) : static_cast<uint32_t>(ArrayOperation::Write),
                projection.layout, VJ_CPP_SCALAR_HANDLE, arguments, projection.module),
                parent_type);
            if (!updated) return false;
            value = *updated;
        }
        const auto type = value_type(place.root_type); if (!type) return false;
        if (place.global) {
            VjCppScalarCfgInstruction write{};
            write.opcode = VJ_CPP_OPCODE_STORE_GLOBAL; write.result = UINT32_MAX;
            write.result_type = *type; write.left = value; write.local_slot = place.slot;
            return store_global(write, place.type);
        } else store(place.slot, *type, value);
        return true;
    }

    const Type* resolve_type(const Type* type) const {
        return instance_types_ ? instance_types_->resolve(type) : type;
    }
    const CheckedTypedBody::Expression* typed_expression(ExpressionUse node) const {
        if (!typed_body_ || !node) return nullptr;
        if (node.index) return *node.index < typed_body_->expressions.size()
            ? &typed_body_->expressions[*node.index] : nullptr;
        return nullptr;
    }
    std::size_t expression_offset(ExpressionUse node) const {
        if (const auto* structure = typed_structure(node)) return structure->source_offset;
        return node.syntax ? node.syntax->location.offset : 0;
    }
    ASTExprType expression_kind(ExpressionUse node) const {
        if (const auto* fact = typed_expression(node)) return fact->kind;
        return node.syntax ? node.syntax->type : ASTExprType::EXPR_INTEGER;
    }
    const CheckedExpressionStructure* typed_structure(ExpressionUse node) const {
        if (!typed_body_ || !node) return nullptr;
        if (node.index) return typed_structure(*node.index);
        return nullptr;
    }
    const CheckedExpressionStructure* typed_structure(std::size_t expression_id) const {
        if (!typed_body_ || expression_id >= typed_body_->expression_structure_indices.size()) return nullptr;
        const auto structure_id = typed_body_->expression_structure_indices[expression_id];
        return structure_id == UINT32_MAX || structure_id >= typed_body_->expression_structures.size()
            ? nullptr : &typed_body_->expression_structures[structure_id];
    }
    ExpressionUse typed_operand(ExpressionUse node, std::size_t index) const {
        const auto* structure = typed_structure(node);
        if (!structure || index >= structure->operand_expression_indices.size()) return nullptr;
        const auto expression_index = structure->operand_expression_indices[index];
        return expression_index < typed_body_->expressions.size()
            ? ExpressionUse(expression_index) : ExpressionUse{};
    }
    ExpressionUse operand_source(ExpressionUse node, std::size_t index,
                                  const CheckedExpressionStructure* structure) const {
        const auto* owner = structure ? structure : typed_structure(node);
        if (!owner || index >= owner->operand_expression_indices.size()) return nullptr;
        const auto expression_index = owner->operand_expression_indices[index];
        return typed_body_ && expression_index < typed_body_->expressions.size()
            ? ExpressionUse(expression_index) : ExpressionUse{};
    }
    std::optional<std::uint32_t> typed_operand_index(ExpressionUse node, std::size_t index) const {
        const auto* structure = typed_structure(node);
        if (!structure || index >= structure->operand_expression_indices.size()) return std::nullopt;
        return structure->operand_expression_indices[index];
    }
    const Type* sealed_expression_type(std::uint32_t expression_id) const {
        if (!typed_body_ || expression_id >= typed_body_->expressions.size()) return nullptr;
        const auto& expression = typed_body_->expressions[expression_id];
        const auto* structure = typed_structure(expression_id);
        // The semantic fact stores the source result type.  A checked
        // contextual conversion (for example int -> int?) changes the type
        // consumed by the enclosing operation and must remain visible to the
        // typed lowerer; otherwise a valid return is rejected even though the
        // conversion chain is already sealed in the body product.
        if (structure && !structure->conversions.empty())
            return resolve_type(structure->conversions.back().target_type);
        return resolve_type(expression.type);
    }
    const Type* operand_type(ExpressionUse node, std::size_t index,
                            const CheckedExpressionStructure* structure = nullptr) const {
        const auto* owner = structure ? structure : typed_structure(node);
        if (typed_body_ && owner && index < owner->operand_expression_indices.size())
            return sealed_expression_type(owner->operand_expression_indices[index]);
        return expression_type(typed_operand(node, index));
    }
    const CheckedStatementStructure* typed_statement_structure(std::size_t statement_id) const {
        if (!typed_body_ || statement_id >= typed_body_->statement_structure_indices.size()) return nullptr;
        const auto structure_id = typed_body_->statement_structure_indices[statement_id];
        return structure_id == UINT32_MAX || structure_id >= typed_body_->statement_structures.size()
            ? nullptr : &typed_body_->statement_structures[structure_id];
    }
    std::optional<std::size_t> statement_child_id(const CheckedStatementStructure* structure,
                                                   std::size_t index) const {
        if (!structure || index >= structure->child_statement_indices.size()) return std::nullopt;
        const auto statement_index = structure->child_statement_indices[index];
        if (!typed_body_ || statement_index >= typed_body_->statements.size()) return std::nullopt;
        return static_cast<std::size_t>(statement_index);
    }
    ExpressionUse typed_statement_expression(const CheckedStatementStructure* structure,
                                              std::uint32_t expression_index) const {
        if (!typed_body_ || !structure || expression_index == UINT32_MAX ||
            expression_index >= typed_body_->expressions.size()) return nullptr;
        return ExpressionUse(expression_index);
    }
    std::optional<std::size_t> sealed_expression_id(std::uint32_t expression_index) const {
        if (!typed_body_ || expression_index == UINT32_MAX ||
            expression_index >= typed_body_->expressions.size()) return std::nullopt;
        return static_cast<std::size_t>(expression_index);
    }
    const Type* pattern_type(const ASTPattern* node) const {
        return !typed_body_ && node ? resolve_type(node->checked_type) : nullptr;
    }
    const Symbol* pattern_binding(const ASTPattern* node) const {
        return !typed_body_ && node ? node->checked_binding : nullptr;
    }
    const Symbol* binding_for(ExpressionUse node) const {
        if (const auto* fact = typed_expression(node); fact && fact->binding) return fact->binding;
        if (!node || typed_body_) return nullptr;
        switch (expression_kind(node)) {
            case ASTExprType::EXPR_IDENTIFIER: return node->as.identifier.checked_binding;
            case ASTExprType::EXPR_MEMBER: return node->as.member.checked_binding;
            case ASTExprType::EXPR_SCOPE_ACCESS: return node->as.scope.checked_binding;
            default: return nullptr;
        }
    }
    const Symbol* call_target_for(ExpressionUse node) const {
        if (const auto* fact = typed_expression(node); fact && fact->call_target) return fact->call_target;
        if (const auto* structure = typed_structure(node); structure && structure->call_target)
            return structure->call_target;
        return !typed_body_ && node && node->type == ASTExprType::EXPR_CALL ? node->as.call.checked_target : nullptr;
    }
    bool is_event_loop_external_completion(const Symbol* target) const noexcept {
        if (!target || target->kind != SYMBOL_FUNCTION || !target->name ||
            std::strcmp(target->name, "externalCompletion") != 0) return false;
        if (target->declaration && external_completion_declarations_ &&
            external_completion_declarations_->contains(target->declaration)) return true;
        if (!target->module_path) return false;
        const std::string_view owner(target->module_path);
        return owner == "std.eventLoop" || owner.ends_with("/std/eventLoop.vj") ||
            owner.ends_with("\\std\\eventLoop.vj");
    }
    const Type* call_signature_for(ExpressionUse node) const {
        if (const auto* fact = typed_expression(node); fact && fact->call_signature)
            return resolve_type(fact->call_signature);
        return !typed_body_ && node && node->type == ASTExprType::EXPR_CALL
            ? resolve_type(node->as.call.checked_signature) : nullptr;
    }
    const Type* expression_type(ExpressionUse node) const {
        if (!node) return nullptr;
        if (const auto* structure = typed_structure(node); structure && !structure->conversions.empty())
            return resolve_type(structure->conversions.back().target_type);
        if (!typed_body_ && node->checked_conversion) return resolve_type(node->checked_conversion->target_type);
        if (const auto* fact = typed_expression(node); fact && fact->type)
            return resolve_type(fact->type);
        return typed_body_ ? nullptr : node->inferred_type;
    }
    const Type* expression_input_type(ExpressionUse node) const {
        if (!node) return nullptr;
        if (const auto* structure = typed_structure(node); structure && !structure->conversions.empty())
            return resolve_type(structure->conversions.front().source_type);
        if (typed_body_) {
            const auto* fact = typed_expression(node);
            return fact ? resolve_type(fact->type) : nullptr;
        }
        const auto* record = node->checked_conversion;
        if (!record) {
            if (const auto* fact = typed_expression(node); fact && fact->type)
                return resolve_type(fact->type);
            return typed_body_ ? nullptr : node->inferred_type;
        }
        size_t count = 0;
        while (record->previous) {
            if (++count >= 64) return nullptr;
            record = record->previous;
        }
        return resolve_type(record->source_type);
    }
    const Type* assignment_storage_type(const ASTAssignExpr& assignment) const {
        return assignment.checked_storage_conversion ? resolve_type(assignment.checked_storage_conversion->target_type)
            : expression_type(assignment.value);
    }
    const Type* assignment_storage_type(ExpressionUse node) const {
        if (const auto* structure = typed_structure(node); structure && !structure->storage_conversions.empty())
            return resolve_type(structure->storage_conversions.back().target_type);
        if (typed_body_ && expression_kind(node) == ASTExprType::EXPR_ASSIGNMENT) {
            // A plain assignment has no conversion chain. Its storage contract
            // is the checked type of the sealed target, not an absent type.
            auto target = typed_operand(node, 0);
            return target ? expression_type(target) : nullptr;
        }
        return node && !typed_body_ && node->type == ASTExprType::EXPR_ASSIGNMENT
            ? assignment_storage_type(node->as.assign) : nullptr;
    }
    std::optional<uint32_t> convert_checked_value(uint32_t value, const Type* input,
        const ASTCheckedConversion* final_record, const Symbol* storage) {
        std::array<CheckedConversionRecord, 64> records;
        size_t first = records.size();
        for (auto* record = final_record; record; record = record->previous) {
            if (!first) return fail("direct CFG checked conversion chain exceeds limits");
            records[--first] = {record->kind, record->source_type, record->target_type,
                record->storage_binding};
        }
        return convert_checked_value(value, input, std::span(records).subspan(first), storage);
    }
    std::optional<uint32_t> convert_checked_value(uint32_t value, const Type* input,
        std::span<const CheckedConversionRecord> records, const Symbol* storage) {
        for (const auto& record : records) {
            if (!record.source_type || !record.target_type || !same_checked_type(input, record.source_type))
                return fail("direct CFG checked conversion source mismatch");
            const auto source = source_type(resolve_type(record.source_type));
            const auto target = source_type(resolve_type(record.target_type));
            if (!source || !target) return fail("direct CFG checked conversion type is unresolved");
            const uint32_t arguments[]{value};
            std::optional<uint32_t> converted;
            if (record.kind == ASTCheckedConversionKind::Contextual &&
                (target->type->kind == TypeKind::TYPE_ANY || target->type->kind == TypeKind::TYPE_UNKNOWN) &&
                (source->type->kind == TypeKind::TYPE_ANY || source->type->kind == TypeKind::TYPE_UNKNOWN ||
                 source->type->kind == TypeKind::TYPE_OBJECT)) {
                converted = value;
            } else if (record.kind == ASTCheckedConversionKind::Contextual &&
                (target->type->kind == TypeKind::TYPE_ANY || target->type->kind == TypeKind::TYPE_UNKNOWN)) {
                if (!type_identities_) return fail("direct CFG Any boxing lacks checked types");
                const auto identity = type_identities_->find(resolve_type(record.source_type));
                if (identity == type_identities_->end()) return fail("direct CFG Any boxing lacks a dynamic type identity");
                converted = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box), identity->second,
                    VJ_CPP_SCALAR_HANDLE, arguments, any_runtime_module), record.target_type);
            } else if (record.kind == ASTCheckedConversionKind::Contextual &&
                target->type->kind == TypeKind::TYPE_INTERFACE && source->type->kind == TypeKind::TYPE_STRUCT) {
                if (!functions_ || !type_identities_ ||
                    (target->type->as.interface_type.method_count && !target->type->as.interface_type.methods) ||
                    !source->type->as.structure.name || !source->type->as.structure.name_length) {
                    return fail("direct CFG interface conversion lacks checked implementation methods");
                }
                const auto interface_identity = type_identities_->find(resolve_type(record.target_type));
                if (interface_identity == type_identities_->end())
                    return fail("direct CFG interface conversion lacks a canonical interface identity");
                const auto& concrete = source->type->as.structure;
                std::pmr::vector<const TypeInterfaceMethod*> interface_methods(resource_for(memory_));
                std::pmr::vector<const Type*> visited_interfaces(resource_for(memory_));
                if (!collect_interface_methods(record.target_type, interface_methods,
                                               visited_interfaces)) return std::nullopt;
                std::pmr::vector<uint32_t> interface_arguments(resource_for(memory_));
                interface_arguments.reserve(interface_methods.size() + 1);
                interface_arguments.push_back(value);
                const std::string concrete_name(concrete.name, concrete.name_length);
                for (size_t method_index = 0; method_index < interface_methods.size(); ++method_index) {
                    const auto& method = *interface_methods[method_index];
                    if (!method.name || !method.name_length)
                        return fail("direct CFG interface method has no checked name");
                    const std::string qualified_name = concrete_name + "::" +
                        std::string(method.name, method.name_length);
                    const Symbol* implementation = nullptr;
                    std::optional<uint32_t> implementation_identity;
                    for (const auto& [candidate, identity] : *functions_) {
                        if (!candidate || candidate->kind != SYMBOL_FUNCTION || !candidate->name ||
                            qualified_name != candidate->name ||
                            (concrete.defining_module_path && candidate->module_path &&
                             std::strcmp(concrete.defining_module_path, candidate->module_path) != 0)) continue;
                        if (implementation) {
                            implementation = nullptr;
                            implementation_identity.reset();
                            break;
                        }
                        implementation = candidate;
                        implementation_identity = identity;
                    }
                    if (!implementation || !implementation_identity || !implementation->type ||
                        implementation->type->kind != TypeKind::TYPE_FUNCTION)
                        return fail((std::string("direct CFG interface implementation method is missing or ambiguous: ") +
                            qualified_name).c_str());
                    if (!interface_implementation_matches(
                            implementation->type, record.source_type, method))
                        return fail((std::string("direct CFG interface implementation signature differs: ") +
                            qualified_name).c_str());
                    const Type* executable_signature = nullptr;
                    if (function_instances_ && instance_signatures_) {
                        const auto candidates = function_instances_->find(implementation);
                        if (candidates != function_instances_->end()) {
                            for (const auto candidate_identity : candidates->second) {
                                const auto signature = instance_signatures_->find(candidate_identity);
                                if (signature == instance_signatures_->end() || !signature->second ||
                                    !interface_implementation_matches(
                                        signature->second, record.source_type, method)) continue;
                                if (executable_signature)
                                    return fail((std::string("direct CFG interface implementation instance is ambiguous: ") +
                                        qualified_name).c_str());
                                implementation_identity = candidate_identity;
                                executable_signature = signature->second;
                            }
                        }
                    }
                    if (!executable_signature && implementation->type->as.function.type_param_count == 0)
                        executable_signature = implementation->type;
                    if (!implementation_identity || !executable_signature)
                        return fail((std::string("direct CFG interface implementation has no concrete function instance: ") +
                            qualified_name).c_str());
                    VjCppScalarCfgInstruction function{};
                    function.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
                    function.result_type = VJ_CPP_SCALAR_FUNCTION;
                    function.target_function = *implementation_identity;
                    function.immediate = *implementation_identity;
                    const auto function_value_id = publish_checked_root(emit(function), executable_signature);
                    if (!function_value_id) return std::nullopt;
                    interface_arguments.push_back(*function_value_id);
                }
                converted = publish_checked_root(aggregate_call(
                    static_cast<uint32_t>(InterfaceOperation::Box), interface_identity->second,
                    VJ_CPP_SCALAR_HANDLE, interface_arguments, interface_runtime_module), record.target_type);
            } else if (record.kind == ASTCheckedConversionKind::Contextual &&
                target->type->kind == TypeKind::TYPE_INTERFACE && source->type->kind == TypeKind::TYPE_INTERFACE) {
                if (!same_checked_type(record.source_type, record.target_type))
                    return fail("direct CFG conversion between distinct interface values is unsupported");
                converted = value;
            } else if (source->type && target->type && source->type->kind == TypeKind::TYPE_INT &&
                target->type->kind == TypeKind::TYPE_FLOAT &&
                record.kind == ASTCheckedConversionKind::Contextual) {
                VjCppScalarCfgInstruction cast{};
                cast.opcode = VJ_CPP_OPCODE_INT_TO_FLOAT;
                cast.result_type = VJ_CPP_SCALAR_FLOAT;
                cast.left = value;
                converted = emit(cast);
            } else if (record.kind == ASTCheckedConversionKind::Contextual &&
                same_representation(record.source_type, record.target_type)) {
                converted = value;
            } else if (record.kind == ASTCheckedConversionKind::FlowNarrowing) {
                if (!storage || record.storage_binding != storage || !same_checked_type(storage->type, record.source_type) ||
                    !source->nullable || target->nullable)
                    return fail("direct CFG narrowing lacks matching checked storage evidence");
                Type inner = *source->type;
                inner.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
                if (!same_resolved_type(&inner, target->type)) return fail("direct CFG checked narrowing representation is unsupported");
                const auto identity = optional_identity(record.source_type);
                const auto result = value_type(record.target_type);
                if (!identity || !result) return std::nullopt;
                converted = aggregate_call(static_cast<uint32_t>(OptionalOperation::Unwrap), *identity,
                    *result, arguments, optional_runtime_module);
            } else if (record.kind == ASTCheckedConversionKind::Contextual && target->nullable) {
                const auto identity = optional_identity(record.target_type);
                if (!identity) return std::nullopt;
                if (source->type->kind == TypeKind::TYPE_NULL) converted = publish_checked_root(value, record.target_type);
                else {
                    Type inner = *target->type;
                    inner.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
                    Type supplied = *source->type;
                    supplied.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
                    if (!same_resolved_type(&inner, &supplied)) return fail("direct CFG checked injection representation is unsupported");
                    if (source->nullable) {
                        const auto source_identity = optional_identity(record.source_type);
                        if (!source_identity || *source_identity != *identity)
                            return fail("direct CFG checked optional identity mismatch");
                        converted = value;
                    } else converted = aggregate_call(static_cast<uint32_t>(OptionalOperation::Wrap), *identity,
                        VJ_CPP_SCALAR_NULLABLE_HANDLE, arguments, optional_runtime_module);
                }
            } else return fail("direct CFG checked conversion representation is not implemented");
            if (!converted) return std::nullopt;
            if (*converted != value && !publish_checked_root(*converted, record.target_type))
                return std::nullopt;
            value = *converted;
            input = record.target_type;
        }
        return value;
    }
    std::optional<uint32_t> sealed_expression(std::size_t expression_id, size_t depth,
                                              bool borrowed_receiver = false) {
        if (!typed_body_ || expression_id >= typed_body_->expressions.size())
            return fail("direct CFG sealed expression identity is outside the typed body");
        return expression(ExpressionUse(expression_id), depth, borrowed_receiver);
    }
    std::optional<uint32_t> expression(ExpressionUse node, size_t depth,
                                       bool borrowed_receiver = false) {
        const auto sealed_id = node.index;
        if (typed_body_ && !sealed_id) return fail("direct CFG sealed expression lacks an indexed identity");
        if (!node || depth > 512) {
            if (node && depth > 512 && !node.index) {
                error_ = "direct CFG expression recursion exceeded at source offset " +
                    std::to_string(expression_offset(node)) + " (expression=" +
                    std::to_string(static_cast<unsigned>(expression_kind(node))) + ", depth=" +
                    std::to_string(depth) + ")";
            }
            return std::nullopt;
        }
        const CheckedExpressionStructure* sealed_structure = nullptr;
        if (typed_body_) {
            if (sealed_id) {
                if (*sealed_id >= typed_body_->expressions.size())
                    return fail("direct CFG expression sealed identity does not match its source");
                sealed_structure = typed_structure(*sealed_id);
            } else {
                if (!typed_expression(node)) return fail("direct CFG expression is outside the sealed typed body");
                sealed_structure = typed_structure(node);
            }
            const auto* structure = sealed_structure;
            if (!structure)
                return fail("direct CFG expression lacks sealed operand indices");
            for (const auto operand_index : structure->operand_expression_indices)
                if (operand_index >= typed_body_->expressions.size())
                    return fail("direct CFG expression operand index exceeds the sealed body");
        }
        const std::optional<std::size_t> typed_expression_id = [&]() -> std::optional<std::size_t> {
            if (!typed_body_) return std::nullopt;
            if (sealed_id) {
                if (*sealed_id >= typed_body_->expressions.size())
                    return std::nullopt;
                return sealed_id;
            }
            return std::nullopt;
        }();
        if (!typed_body_)
            return fail("direct CFG requires a sealed typed body");
        struct ActiveExpressionGuard final {
            std::pmr::vector<unsigned char>* typed_ids = nullptr;
            std::size_t typed_id = 0;
            ~ActiveExpressionGuard() { if (typed_ids) (*typed_ids)[typed_id] = 0; }
        } guard;
        if (typed_expression_id) {
            if (*typed_expression_id >= active_typed_expression_ids_.size())
                active_typed_expression_ids_.resize(*typed_expression_id + 1, 0);
            if (active_typed_expression_ids_[*typed_expression_id] != 0) {
                error_ = "direct CFG expression graph contains a cycle at source offset " +
                    std::to_string(sealed_structure ? sealed_structure->source_offset : expression_offset(node)) + " (expression=" +
                    std::to_string(static_cast<unsigned>(sealed_structure ? sealed_structure->kind : node->type)) + ", depth=" +
                    std::to_string(depth) + ")";
                return std::nullopt;
            }
            active_typed_expression_ids_[*typed_expression_id] = 1;
            guard.typed_ids = &active_typed_expression_ids_;
            guard.typed_id = *typed_expression_id;
        } else if (typed_body_) {
            return fail("direct CFG expression is outside the sealed typed body");
        }
        std::optional<uint32_t> result;
        const auto* structure = typed_body_ && typed_expression_id
            ? sealed_structure : typed_structure(node);
        if ((!typed_body_ && !node->checked_conversion) ||
            (typed_body_ && (!structure || structure->conversions.empty())))
            result = expression_raw(node, depth, borrowed_receiver, structure);
        else {
            const auto* input = typed_body_ && structure
                ? (!structure->conversions.empty()
                    ? resolve_type(structure->conversions.front().source_type)
                    : resolve_type(structure->checked_type))
                : expression_input_type(node);
            if (!input) return fail("direct CFG checked conversion chain is invalid");
            const auto value = expression_raw(node, depth, false, structure);
            if (!value) return std::nullopt;
            const auto* storage = (typed_body_ && structure
                ? structure->kind : expression_kind(node)) == ASTExprType::EXPR_IDENTIFIER
                ? (typed_body_ && structure ? structure->binding : binding_for(node)) : nullptr;
            if (typed_body_ && structure)
                result = convert_checked_value(*value, input, structure->conversions, storage);
            else result = convert_checked_value(*value, input, node->checked_conversion, storage);
        }
        if (!result) {
            if (error_.empty()) {
                error_ = "direct CFG expression lowering returned no result (kind=" +
                    std::to_string(static_cast<unsigned>(expression_kind(node))) + ", line=" +
                    std::to_string((node.syntax ? node.syntax->location.line : 0)) + ", column=" +
                    std::to_string((node.syntax ? node.syntax->location.column : 0)) + ", offset=" +
                    std::to_string(expression_offset(node)) + ")";
            }
            return std::nullopt;
        }
        if (*result == UINT32_MAX || !type_identities_) return result;
        const auto* checked_type = typed_body_ && structure
            ? (!structure->conversions.empty()
                ? resolve_type(structure->conversions.back().target_type)
                : resolve_type(structure->checked_type))
            : expression_type(node);
        const Type* root_type = checked_type;
        const auto resolved_root = source_type(checked_type);
        const auto produced_scalar = value_scalars_[*result];
        if (resolved_root && resolved_root->nullable && resolved_root->type &&
            value_type(resolved_root->type) == produced_scalar) root_type = resolved_root->type;
        auto found = type_identities_->find(root_type);
        if (found == type_identities_->end() && root_type && root_type->kind == TypeKind::TYPE_UNKNOWN) {
            found = std::find_if(type_identities_->begin(), type_identities_->end(), [](const auto& candidate) {
                return candidate.first && candidate.first->kind == TypeKind::TYPE_ANY;
            });
        }
        if (found == type_identities_->end() && root_type) {
            // A checked expression can retain a structurally identical type
            // object from a contextual or imported semantic owner. Admission
            // owns the canonical graph identity, so accept one unambiguous
            // structural match instead of requiring AST pointer identity.
            auto match = type_identities_->end();
            for (auto candidate = type_identities_->begin(); candidate != type_identities_->end(); ++candidate) {
                if (!type_equal(candidate->first, root_type)) continue;
                if (match != type_identities_->end()) { match = type_identities_->end(); break; }
                match = candidate;
            }
            found = match;
        }
        if (found == type_identities_->end()) {
            std::string detail = "direct CFG expression lacks an owned canonical type anchor at source offset ";
            detail += std::to_string(expression_offset(node));
            detail += " (expression=";
            detail += std::to_string(static_cast<unsigned>(expression_kind(node)));
            detail += ", type=";
            const auto* type = expression_type(node);
            detail += type ? std::to_string(static_cast<unsigned>(type->kind)) : "null";
            detail += ", type_ptr=";
            detail += std::to_string(reinterpret_cast<std::uintptr_t>(type));
            detail += ", inferred_ptr=";
            detail += std::to_string(reinterpret_cast<std::uintptr_t>(expression_type(node)));
            detail += ", identities=";
            detail += std::to_string(type_identities_->size());
            detail += ")";
            error_ = std::move(detail);
            return std::nullopt;
        }
        if (*result >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*result + 1);
        auto& identity = tables_.value_type_roots[*result];
        if (identity && identity != found->second) return fail("direct CFG SSA value has conflicting checked type anchors");
        identity = found->second;
        return result;
    }

    std::optional<uint32_t> lower_operand(ExpressionUse owner, std::size_t operand_index,
                                          size_t depth, bool borrowed_receiver = false) {
        if (!typed_body_) return expression(typed_operand(owner, operand_index), depth,
                                            borrowed_receiver);
        const auto index = typed_operand_index(owner, operand_index);
        if (!index) return fail("direct CFG operand lacks its sealed expression identity");
        return sealed_expression(*index, depth, borrowed_receiver);
    }

    std::optional<uint32_t> expression_raw(ExpressionUse node, size_t depth,
                                           bool borrowed_receiver,
                                           const CheckedExpressionStructure* sealed_structure = nullptr) {
        if (!node || depth > 512) {
            if (node && depth > 512 && !node.index) {
                error_ = "direct CFG expression recursion exceeded at source offset " +
                    std::to_string(sealed_structure ? sealed_structure->source_offset : expression_offset(node)) + " (expression=" +
                    std::to_string(static_cast<unsigned>(sealed_structure ? sealed_structure->kind : node->type)) + ", depth=" +
                    std::to_string(depth) + ")";
            }
            return std::nullopt;
        }
        const auto* current_input_type = [&]() -> const Type* {
            if (!sealed_structure) return expression_input_type(node);
            if (!sealed_structure->conversions.empty())
                return resolve_type(sealed_structure->conversions.front().source_type);
            return resolve_type(sealed_structure->checked_type);
        }();
        const auto type = value_type(current_input_type);
        if (!type) {
            const auto* source = current_input_type;
            std::string detail = "direct CFG expression lacks a supported checked type at source offset ";
            detail += std::to_string(expression_offset(node));
            detail += " (expression=";
            detail += std::to_string(static_cast<unsigned>(expression_kind(node)));
            detail += ", type=";
            detail += source ? std::to_string(static_cast<unsigned>(source->kind)) : "null";
            detail += ")";
            error_ = std::move(detail);
            return std::nullopt;
        }
        if (sealed_structure && !sealed_structure->has_literal_value &&
            (sealed_structure->kind == ASTExprType::EXPR_INTEGER || sealed_structure->kind == ASTExprType::EXPR_FLOAT ||
             sealed_structure->kind == ASTExprType::EXPR_STRING || sealed_structure->kind == ASTExprType::EXPR_BOOL))
            return fail("direct CFG indexed literal lacks its checked payload");
        if (sealed_structure && sealed_structure->operation == static_cast<ASTTokenKind>(-1) &&
            (sealed_structure->kind == ASTExprType::EXPR_BINARY || sealed_structure->kind == ASTExprType::EXPR_UNARY ||
             sealed_structure->kind == ASTExprType::EXPR_ASSIGNMENT))
            return fail("direct CFG indexed operator lacks its checked operation");
        const auto source_offset = sealed_structure ? sealed_structure->source_offset : expression_offset(node);
        VjCppScalarCfgInstruction instruction{};
        instruction.result_type = *type;
        const auto read_object = [&](uint32_t object, uint32_t key, const Type* owner,
                                     ObjectOperation operation = ObjectOperation::Read) -> std::optional<uint32_t> {
            const uint32_t arguments[]{object, key};
            const auto dynamic = publish_checked_root(aggregate_call(static_cast<uint32_t>(operation), 0,
                VJ_CPP_SCALAR_HANDLE, arguments, object_runtime_module), owner);
            if (!dynamic) return std::nullopt;
            const auto resolved = source_type(current_input_type);
            if (!resolved) return fail("direct CFG object field type is unresolved");
            if (resolved->type->kind == TypeKind::TYPE_ANY || resolved->type->kind == TypeKind::TYPE_OBJECT ||
                resolved->type->kind == TypeKind::TYPE_UNKNOWN) return dynamic;
            const auto identity = type_identities_->find(resolve_type(current_input_type));
            if (identity == type_identities_->end()) return fail("direct CFG object field lacks its checked type");
            const uint32_t input[]{*dynamic};
            return publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Unbox), identity->second,
                *type, input, any_runtime_module), current_input_type);
        };
        using enum ASTExprType;
        using enum vj::lexer::TokenType;
        switch (sealed_structure ? sealed_structure->kind : expression_kind(node)) {
            case EXPR_CAST: {
                const auto source = operand_type(node, 0, sealed_structure);
                const auto resolved = source_type(source);
                if (same_checked_type(source, current_input_type))
                    return lower_operand(node, 0, depth + 1);
                if (resolved && !resolved->nullable && resolved->type->kind == TypeKind::TYPE_ARRAY &&
                    current_input_type->kind == TypeKind::TYPE_ARRAY && type_identities_) {
                    const auto source_identity = type_identities_->find(resolve_type(source));
                    const auto target_identity = type_identities_->find(resolve_type(current_input_type));
                    const auto dynamic_type = std::find_if(type_identities_->begin(), type_identities_->end(),
                        [](const auto& candidate) { return candidate.first && candidate.first->kind == TypeKind::TYPE_ANY; });
                    if (source_identity == type_identities_->end() || target_identity == type_identities_->end() ||
                        dynamic_type == type_identities_->end())
                        return fail("direct CFG array cast lacks its checked type identities");
                    const auto value = lower_operand(node, 0, depth + 1);
                    if (!value) return std::nullopt;
                    const uint32_t input[]{*value};
                    const auto boxed = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box),
                        source_identity->second, VJ_CPP_SCALAR_HANDLE, input, any_runtime_module), dynamic_type->first);
                    if (!boxed) return std::nullopt;
                    const uint32_t dynamic[]{*boxed};
                    return publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Unbox),
                        target_identity->second, *type, dynamic, any_runtime_module), current_input_type);
                }
                if (!resolved || resolved->nullable ||
                    (resolved->type->kind != TypeKind::TYPE_ANY && resolved->type->kind != TypeKind::TYPE_UNKNOWN &&
                     resolved->type->kind != TypeKind::TYPE_OBJECT))
                    return fail("direct CFG cast source representation is not implemented");
                const auto input = lower_operand(node, 0, depth + 1);
                if (!input || !type_identities_) return std::nullopt;
                if (current_input_type->kind == TypeKind::TYPE_OBJECT) {
                    const uint32_t arguments[]{*input};
                    return publish_checked_root(aggregate_call(static_cast<uint32_t>(ObjectOperation::Narrow),
                        0, VJ_CPP_SCALAR_HANDLE, arguments, object_runtime_module), current_input_type);
                }
                const auto identity = type_identities_->find(resolve_type(current_input_type));
                if (identity == type_identities_->end()) return fail("direct CFG Any cast lacks a target identity");
                const uint32_t arguments[]{*input};
                return publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Unbox),
                    identity->second, *type, arguments, any_runtime_module), current_input_type);
            }
            case EXPR_NULL: {
                const bool undefined = sealed_structure ? sealed_structure->null_literal_is_undefined :
                    node->as.null_literal_is_undefined;
                const auto operation = undefined ? OptionalOperation::Undefined : OptionalOperation::None;
                const bool has_checked_conversion = sealed_structure
                    ? !sealed_structure->conversions.empty()
                    : node->checked_conversion != nullptr;
                const auto* checked_result_type = has_checked_conversion
                    ? expression_type(node) : current_input_type;
                const auto resolved_input = source_type(current_input_type);
                const auto resolved_result = source_type(checked_result_type);
                const auto is_dynamic_any = [](const auto& checked) {
                    return checked && !checked->nullable && checked->type &&
                        (checked->type->kind == TypeKind::TYPE_ANY || checked->type->kind == TypeKind::TYPE_UNKNOWN);
                };
                const bool dynamic_any_source = is_dynamic_any(resolved_input);
                const bool dynamic_any_result = is_dynamic_any(resolved_result);
                const bool box_into_any = has_checked_conversion && dynamic_any_result && !dynamic_any_source;
                const bool dynamic_any_value = dynamic_any_source && dynamic_any_result;
                const auto* root_type = box_into_any ? current_input_type : checked_result_type;
                const auto value = aggregate_call(static_cast<uint32_t>(operation), dynamic_any_value ? 6 : 0,
                    dynamic_any_value ? VJ_CPP_SCALAR_HANDLE : VJ_CPP_SCALAR_NULLABLE_HANDLE,
                    {}, optional_runtime_module);
                return publish_checked_root(value, root_type);
            }
            case EXPR_OBJECT: {
                const auto* structure = sealed_structure ? sealed_structure : typed_structure(node);
                const auto* literal = typed_body_ ? nullptr : &node->as.object_lit;
                const auto count = structure ? structure->operand_expression_indices.size() : literal->field_count;
                if (*type != VJ_CPP_SCALAR_HANDLE || !literals_ || !type_identities_ ||
                    (structure && (structure->field_names.size() != count || structure->field_is_spread.size() != count)))
                    return fail("direct CFG object lacks its checked fields");
                auto object = publish_checked_root(aggregate_call(static_cast<uint32_t>(ObjectOperation::Construct), 0,
                    VJ_CPP_SCALAR_HANDLE, {}, object_runtime_module), current_input_type);
                if (!object) return std::nullopt;
                for (std::size_t index = 0; index < count; ++index) {
                    const auto* field_type = operand_type(node, index, sealed_structure);
                    const auto field = lower_operand(node, index, depth + 1);
                    if (!field || !field_type) return std::nullopt;
                    auto boxed = field;
                    const auto resolved = source_type(field_type);
                    if (!resolved) return fail("direct CFG object field has an unresolved type");
                    if (resolved->type->kind != TypeKind::TYPE_ANY && resolved->type->kind != TypeKind::TYPE_OBJECT) {
                        const auto identity = type_identities_->find(resolve_type(field_type));
                        if (identity == type_identities_->end()) return fail("direct CFG object field lacks its checked identity");
                        const uint32_t args[]{*field};
                        boxed = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box), identity->second,
                            VJ_CPP_SCALAR_HANDLE, args, any_runtime_module), current_input_type);
                        if (!boxed) return std::nullopt;
                    }
                    const bool spread = structure ? structure->field_is_spread[index] : literal->fields[index].is_spread;
                    if (spread) {
                        const uint32_t args[]{*object, *boxed};
                        object = publish_checked_root(aggregate_call(static_cast<uint32_t>(ObjectOperation::Spread), 0,
                            VJ_CPP_SCALAR_HANDLE, args, object_runtime_module), current_input_type);
                    } else {
                        const std::string_view name = structure ? std::string_view(structure->field_names[index])
                            : std::string_view(literal->fields[index].name, literal->fields[index].name_length);
                        const auto literal_id = literals_->append(name, error_);
                        if (!literal_id) return std::nullopt;
                        VjCppScalarCfgInstruction key{};
                        key.opcode = VJ_CPP_OPCODE_STRING_CONSTANT; key.result_type = VJ_CPP_SCALAR_STRING;
                        key.immediate = static_cast<int64_t>(*literal_id);
                        const auto key_value = emit(key);
                        if (!key_value) return std::nullopt;
                        const uint32_t args[]{*object, *key_value, *boxed};
                        object = publish_checked_root(aggregate_call(static_cast<uint32_t>(ObjectOperation::Write), 0,
                            VJ_CPP_SCALAR_HANDLE, args, object_runtime_module), current_input_type);
                    }
                    if (!object) return std::nullopt;
                }
                return object;
            }
            case EXPR_ARRAY:
            case EXPR_TUPLE: {
                if (*type != VJ_CPP_SCALAR_HANDLE || current_input_type->kind != TypeKind::TYPE_ARRAY)
                    return fail("direct CFG array requires a bound checked layout");
                const auto* literal = typed_body_ ? nullptr : &node->as.array;
                const auto* structure = sealed_structure ? sealed_structure : typed_structure(node);
                const auto element_count = structure
                    ? structure->operand_expression_indices.size() : literal->count;
                if (element_count > UINT32_MAX || (element_count && !structure && !literal->elements))
                    return fail("direct CFG array element table is invalid");
                if (typed_body_ && (!structure || structure->operand_is_spread.size() != element_count))
                    return fail("direct CFG array lacks its sealed operand topology");
                const auto& array = current_input_type->as.array;
                if (array.size >= 0 && static_cast<uint64_t>(array.size) != element_count)
                    return fail("direct CFG fixed array extent mismatch");
                std::pmr::vector<uint32_t> arguments(resource_for(memory_));
                bool has_spread = false;
                bool reuse_first_operand = false;
                const auto layout = layouts_->at(current_input_type);
                for (size_t index = 0; index < element_count; ++index) {
                    auto element = operand_source(node, index, sealed_structure);
                    if (!element && !typed_body_) element = literal->elements[index];
                    const bool spread = typed_body_
                        ? structure->operand_is_spread[index]
                        : (literal->is_spread && literal->is_spread[index]);
                    const auto* element_type = element ? operand_type(node, index, sealed_structure) : nullptr;
                    const auto* spread_element_type = spread && element_type &&
                        element_type->kind == TypeKind::TYPE_ARRAY
                        ? element_type->as.array.element_type : nullptr;
                    if (!element || !element_type ||
                        (!spread && !same_checked_type(element_type, array.element_type)) ||
                        (spread && (!spread_element_type ||
                            !same_checked_type(spread_element_type, array.element_type))))
                        return fail("direct CFG array element type is unsupported");
                    const auto value = lower_operand(node, index, depth + 1);
                    if (!value) return std::nullopt;
                    if (spread) {
                        has_spread = true;
                        if (index == 0 && array.size < 0 &&
                            same_checked_type(element_type, current_input_type) &&
                            layouts_->contains(element_type) && layouts_->at(element_type) == layout) {
                            reuse_first_operand = !type_identities_;
                            if (type_identities_ && *value < tables_.value_type_roots.size()) {
                                const auto result_root = type_identities_->find(resolve_type(current_input_type));
                                reuse_first_operand = result_root != type_identities_->end() &&
                                    tables_.value_type_roots[*value] == result_root->second;
                            }
                        }
                    }
                    arguments.push_back(*value);
                }
                if (!has_spread)
                    return publish_checked_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Construct), layout,
                        *type, arguments, array_runtime_module), current_input_type);
                // Array writes produce a new value, so an exact-layout spread
                // can supply the initial immutable storage.
                auto result = reuse_first_operand
                    ? publish_checked_root(arguments.front(), current_input_type)
                    : publish_checked_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Construct),
                        layout, *type, {}, array_runtime_module), current_input_type);
                if (!result) return std::nullopt;
                for (size_t index = reuse_first_operand ? 1 : 0; index < arguments.size(); ++index) {
                    const bool spread = typed_body_ ? structure->operand_is_spread[index]
                        : (literal->is_spread && literal->is_spread[index]);
                    const uint32_t call_arguments[]{*result, arguments[index]};
                    const auto operation = spread ? ArrayOperation::Extend : ArrayOperation::Append;
                    auto next = publish_checked_root(aggregate_call(static_cast<uint32_t>(operation), layout, *type,
                        call_arguments, array_runtime_module), current_input_type);
                    if (!next) return std::nullopt;
                    result = *next;
                }
                return result;
            }
            case EXPR_INDEX: {
                auto array_operand = operand_source(node, 0, sealed_structure);
                auto index_operand = operand_source(node, 1, sealed_structure);
                if (!array_operand && !typed_body_) array_operand = node->as.index.array;
                if (!index_operand && !typed_body_) index_operand = node->as.index.index;
                if (typed_body_ && (!array_operand || !index_operand))
                    return fail("direct CFG array index lacks its sealed operand topology");
                const auto* owner = operand_type(node, 0, sealed_structure);
                if (owner && (owner->kind == TypeKind::TYPE_OBJECT || owner->kind == TypeKind::TYPE_UNKNOWN) &&
                    scalar(operand_type(node, 1, sealed_structure)) == VJ_CPP_SCALAR_INT) {
                    const auto object = lower_operand(node, 0, depth + 1);
                    const auto index = lower_operand(node, 1, depth + 1);
                    if (!object || !index) return std::nullopt;
                    return read_object(*object, *index, owner, ObjectOperation::Index);
                }
                if (owner && (owner->kind == TypeKind::TYPE_OBJECT || owner->kind == TypeKind::TYPE_UNKNOWN) &&
                    scalar(operand_type(node, 1, sealed_structure)) == VJ_CPP_SCALAR_STRING) {
                    const auto object = lower_operand(node, 0, depth + 1);
                    const auto key = lower_operand(node, 1, depth + 1);
                    if (!object || !key) return std::nullopt;
                    return read_object(*object, *key, owner);
                }
                if (!owner || owner->kind != TypeKind::TYPE_ARRAY || !layouts_ || !layouts_->contains(owner) ||
                    scalar(operand_type(node, 1, sealed_structure)) != VJ_CPP_SCALAR_INT ||
                    !same_checked_type(current_input_type, owner->as.array.element_type))
                    return fail("direct CFG array index requires matching checked types");
                const auto array = lower_operand(node, 0, depth + 1,
                    checked_borrowable_access_chain(node));
                if (!array) return std::nullopt;
                const auto index = lower_operand(node, 1, depth + 1);
                if (!index) return std::nullopt;
                const uint32_t arguments[]{*array, *index};
                return publish_checked_root(aggregate_call(static_cast<uint32_t>(borrowed_receiver
                    ? ArrayOperation::BorrowRead : ArrayOperation::Read), layouts_->at(owner), *type, arguments, array_runtime_module),
                    current_input_type);
            }
            case EXPR_STRUCT: {
                if (*type != VJ_CPP_SCALAR_HANDLE || current_input_type->kind != TypeKind::TYPE_STRUCT)
                    return fail("direct CFG record requires a bound checked layout");
                const auto* literal = typed_body_ ? nullptr : &node->as.struct_lit;
                const auto& record = current_input_type->as.structure;
                const auto* structure = sealed_structure ? sealed_structure : typed_structure(node);
                const auto field_count = structure ? structure->operand_expression_indices.size() : literal->field_count;
                if (field_count != record.field_count ||
                    (!structure && literal->field_count && (!literal->fields || !record.fields)) ||
                    (typed_body_ && (!structure || structure->field_names.size() != field_count ||
                        structure->field_is_spread.size() != field_count))) {
                    const auto name = current_input_type->as.structure.name
                        ? std::string_view(current_input_type->as.structure.name,
                            current_input_type->as.structure.name_length)
                        : std::string_view("<anonymous>");
                    return fail(std::string("direct CFG record requires complete fields (type=") +
                        std::string(name) + ", supplied=" + std::to_string(field_count) +
                        ", declared=" + std::to_string(record.field_count) + ")");
                }
                std::pmr::vector<uint32_t> arguments(record.field_count, UINT32_MAX, resource_for(memory_));
                for (size_t source = 0; source < field_count; ++source) {
                    const bool spread = structure ? structure->field_is_spread[source] : literal->fields[source].is_spread;
                    const std::string_view field_name = structure
                        ? std::string_view(structure->field_names[source])
                        : std::string_view(literal->fields[source].name ? literal->fields[source].name : "",
                            literal->fields[source].name_length);
                    if (spread || (!structure && (!literal->fields[source].name || !literal->fields[source].value)))
                        return fail("direct CFG record spread is not implemented");
                    size_t target = 0;
                    while (target < record.field_count && std::string_view(record.fields[target].name,
                        record.fields[target].name_length) != field_name) ++target;
                    if (target == record.field_count || arguments[target] != UINT32_MAX)
                        return fail("direct CFG record field identity mismatch");
                    auto field_value = operand_source(node, source, sealed_structure);
                    if (!field_value && !typed_body_) field_value = literal->fields[source].value;
                    if (!field_value || !same_checked_type(operand_type(node, source, sealed_structure), record.fields[target].type))
                        return fail("direct CFG record initializer type mismatch");
                    const auto value = lower_operand(node, source, depth + 1);
                    if (!value) return std::nullopt;
                    arguments[target] = *value;
                }
                return publish_checked_root(aggregate_call(static_cast<uint32_t>(RecordOperation::Construct),
                    layouts_->at(current_input_type), *type, arguments), current_input_type);
            }
            case EXPR_MEMBER: {
                const auto* member_structure = sealed_structure ? sealed_structure : typed_structure(node);
                if (typed_body_ && !member_structure)
                    return fail("direct CFG member is outside the sealed typed body");
                const auto member_operation = member_structure
                    ? member_structure->member_operation : node->as.member.checked_operation;
                const std::string_view member_name = member_structure
                    ? std::string_view(member_structure->member_name)
                    : std::string_view(node->as.member.member ? node->as.member.member : "",
                        node->as.member.member_length);
                if (*type == VJ_CPP_SCALAR_FUNCTION && binding_for(node))
                    return function_value(binding_for(node), current_input_type, node);
                auto object_operand = operand_source(node, 0, sealed_structure);
                if (!object_operand && !typed_body_) object_operand = node->as.member.object;
                if (typed_body_ && !object_operand) {
                    std::string detail = "direct CFG member lacks its sealed operand topology (line=";
                    detail += std::to_string((node.syntax ? node.syntax->location.line : 0));
                    detail += ", column=";
                    detail += std::to_string((node.syntax ? node.syntax->location.column : 0));
                    detail += ", offset=";
                    detail += std::to_string(expression_offset(node));
                    detail += ", binding_kind=";
                    const auto* binding = binding_for(node);
                    detail += binding
                        ? std::to_string(static_cast<unsigned>(binding->kind))
                        : "255";
                    detail += ", operation=";
                    detail += std::to_string(static_cast<unsigned>(member_operation));
                    detail += ")";
                    return fail(std::move(detail));
                }
                if (member_operation == ASTMemberOperation::ArrayLength) {
                    const auto owner = source_type(operand_type(node, 0, sealed_structure));
                    if (!owner || owner->nullable || owner->type->kind != TypeKind::TYPE_ARRAY ||
                        *type != VJ_CPP_SCALAR_INT || !layouts_ || !layouts_->contains(operand_type(node, 0, sealed_structure)))
                        return fail("direct CFG array length lacks its checked receiver");
                    const auto array = lower_operand(node, 0, depth + 1,
                        checked_borrowable_access_chain(object_operand)); if (!array) return std::nullopt;
                    const uint32_t arguments[]{*array};
                    return aggregate_call(static_cast<uint32_t>(ArrayOperation::Length), layouts_->at(operand_type(node, 0, sealed_structure)),
                        VJ_CPP_SCALAR_INT, arguments, array_runtime_module);
                }
                const auto* owner = operand_type(node, 0, sealed_structure);
                if (owner && (owner->kind == TypeKind::TYPE_OBJECT || owner->kind == TypeKind::TYPE_UNKNOWN) && !member_name.empty() && literals_) {
                    const auto object = lower_operand(node, 0, depth + 1);
                    const auto id = literals_->append(member_name, error_);
                    if (!object || !id) return std::nullopt;
                    VjCppScalarCfgInstruction key{};
                    key.opcode = VJ_CPP_OPCODE_STRING_CONSTANT; key.result_type = VJ_CPP_SCALAR_STRING;
                    key.immediate = static_cast<int64_t>(*id);
                    const auto key_value = emit(key);
                    if (!key_value) return std::nullopt;
                    return read_object(*object, *key_value, owner);
                }
                if (!owner || owner->kind != TypeKind::TYPE_STRUCT || owner->as.structure.enum_declaration ||
                    !layouts_ || !layouts_->contains(owner) || member_name.empty())
                    return fail("direct CFG member requires a bound checked record");
                const auto& record = owner->as.structure;
                if (record.field_count && !record.fields)
                    return fail("direct CFG record member metadata is incomplete");
                size_t field = 0;
                while (field < record.field_count && std::string_view(record.fields[field].name,
                    record.fields[field].name_length) != member_name) ++field;
                if (field == record.field_count) return fail("direct CFG member identity mismatch");
                if (!same_checked_type(current_input_type, record.fields[field].type))
                    return fail("direct CFG record member type mismatch");
                const auto object = lower_operand(node, 0, depth + 1,
                    checked_borrowable_access_chain(object_operand));
                if (!object) return std::nullopt;
                VjCppScalarCfgInstruction index{};
                index.opcode = VJ_CPP_OPCODE_INT_CONSTANT; index.result_type = VJ_CPP_SCALAR_INT;
                index.immediate = static_cast<int64_t>(field);
                const auto index_value = emit(index);
                if (!index_value) return std::nullopt;
                const uint32_t arguments[]{*object, *index_value};
                return publish_checked_root(aggregate_call(static_cast<uint32_t>(borrowed_receiver
                    ? RecordOperation::BorrowRead : RecordOperation::Read), layouts_->at(owner), *type, arguments),
                    current_input_type);
            }
            case EXPR_INTEGER:
                if (*type != VJ_CPP_SCALAR_INT) return fail("direct CFG integer type mismatch");
                instruction.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                if (sealed_structure && sealed_structure->has_literal_value)
                    instruction.immediate = sealed_structure->integer_value;
                else instruction.immediate = node->as.integer_lit.value;
                return emit(instruction);
            case EXPR_FLOAT:
                if (*type != VJ_CPP_SCALAR_FLOAT) return fail("direct CFG float type mismatch");
                instruction.opcode = VJ_CPP_OPCODE_FLOAT_CONSTANT;
                if (sealed_structure && sealed_structure->has_literal_value)
                    instruction.immediate = std::bit_cast<std::int64_t>(sealed_structure->float_value);
                else instruction.immediate = std::bit_cast<std::int64_t>(node->as.float_lit.value);
                return emit(instruction);
            case EXPR_STRING: {
                const auto string_value = sealed_structure && sealed_structure->has_literal_value
                    ? std::string_view(sealed_structure->string_value)
                    : std::string_view(node->as.string_lit.value ? node->as.string_lit.value : "",
                        node->as.string_lit.length);
                if (*type != VJ_CPP_SCALAR_STRING || !literals_ ||
                    (string_value.empty() && (!sealed_structure || !sealed_structure->has_literal_value) && node->as.string_lit.length))
                    return fail("direct CFG string constant requires its program literal owner");
                const auto literal = literals_->append(string_value, error_);
                if (!literal) return std::nullopt;
                instruction.opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
                instruction.immediate = static_cast<int64_t>(*literal);
                return emit(instruction);
            }
            case EXPR_INTERPOLATED: {
                if (*type != VJ_CPP_SCALAR_STRING || !literals_ || !sealed_structure ||
                    sealed_structure->template_parts.size() != sealed_structure->template_part_is_expression.size())
                    return fail("direct CFG template lacks checked parts");
                const auto* concat = vj_compiler_host_contract(VJCompilerHostIdentity::StringConcat);
                const auto* integer = vj_compiler_host_contract(VJCompilerHostIdentity::StringIntegerToString);
                const auto* floating = vj_compiler_host_contract(VJCompilerHostIdentity::StringFloatToString);
                if (!concat || !integer || !floating) return fail("direct CFG template lacks string contracts");
                auto constant = [&](std::string_view text) -> std::optional<uint32_t> {
                    const auto id = literals_->append(text, error_);
                    if (!id) return std::nullopt;
                    VjCppScalarCfgInstruction item{};
                    item.opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
                    item.result_type = VJ_CPP_SCALAR_STRING;
                    item.immediate = static_cast<int64_t>(*id);
                    return emit(item);
                };
                auto join = [&](uint32_t left, uint32_t right) -> std::optional<uint32_t> {
                    const uint32_t args[]{left, right};
                    return aggregate_call(static_cast<uint32_t>(concat->identity), static_cast<uint32_t>(concat->result),
                        VJ_CPP_SCALAR_STRING, args, concat->module);
                };
                std::function<std::optional<uint32_t>(uint32_t, const Type*, bool)> display;
                display = [&](uint32_t input, const Type* checked, bool unwrapped) -> std::optional<uint32_t> {
                    const auto resolved = source_type(resolve_type(checked));
                    if (!resolved) return fail("direct CFG template value lacks a checked type");
                    const auto* inner = resolved->type;
                    if (inner->kind == TypeKind::TYPE_ANY) {
                        const uint32_t args[]{input};
                        return aggregate_call(static_cast<uint32_t>(AnyOperation::Display), 0,
                            VJ_CPP_SCALAR_STRING, args, any_runtime_module);
                    }
                    if (inner->kind == TypeKind::TYPE_NULL) return constant("null");
                    if (resolved->nullable && !unwrapped) {
                        const auto identity = optional_identity(checked);
                        if (!identity) return std::nullopt;
                        const uint32_t args[]{input};
                        const auto present = aggregate_call(static_cast<uint32_t>(OptionalOperation::HasValue), *identity,
                            VJ_CPP_SCALAR_BOOL, args, optional_runtime_module);
                        const auto some = new_block(), none = new_block(), merge = new_block();
                        if (!present || !some || !none || !merge) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *present, *some, *none, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *some;
                        uint32_t inner_type = VJ_CPP_SCALAR_HANDLE;
                        if (inner->kind == TypeKind::TYPE_INT) inner_type = VJ_CPP_SCALAR_INT;
                        else if (inner->kind == TypeKind::TYPE_BOOL) inner_type = VJ_CPP_SCALAR_BOOL;
                        else if (inner->kind == TypeKind::TYPE_STRING) inner_type = VJ_CPP_SCALAR_STRING;
                        const auto item = aggregate_call(static_cast<uint32_t>(OptionalOperation::Unwrap), *identity,
                            inner_type, args, optional_runtime_module);
                        if (!item) return std::nullopt;
                        if (inner_type == VJ_CPP_SCALAR_HANDLE && type_identities_) {
                            const Type* unwrapped_type = nullptr;
                            for (const auto& [candidate_type, candidate_identity] : *type_identities_) {
                                (void)candidate_identity;
                                const auto candidate = source_type(candidate_type);
                                if (!candidate || candidate->nullable || !candidate->type ||
                                    candidate->type->kind != inner->kind || value_type(candidate_type) != inner_type) continue;
                                if (inner->kind == TypeKind::TYPE_ARRAY &&
                                    (!layouts_ || !layouts_->contains(checked) || !layouts_->contains(candidate_type) ||
                                     layouts_->at(checked) != layouts_->at(candidate_type))) continue;
                                unwrapped_type = candidate_type;
                                break;
                            }
                            if (!unwrapped_type || !publish_checked_root(item, unwrapped_type))
                                return fail("direct CFG template optional value lacks an unwrapped type anchor");
                        }
                        const auto yes = display(*item, checked, true); if (!yes) return std::nullopt;
                        const auto yes_exit = active_; jump(yes_exit, *merge);
                        active_ = *none; const auto no = constant("null"); if (!no) return std::nullopt;
                        const auto no_exit = active_; jump(no_exit, *merge); active_ = *merge;
                        VjCppScalarCfgInstruction phi{}; phi.opcode = VJ_CPP_OPCODE_PHI; phi.result_type = VJ_CPP_SCALAR_STRING;
                        phi.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size()); phi.phi_input_count = 2;
                        tables_.phi_inputs.push_back({yes_exit, *yes}); tables_.phi_inputs.push_back({no_exit, *no});
                        return emit(phi);
                    }
                    if (inner->kind == TypeKind::TYPE_STRING) return input;
                    if (inner->kind == TypeKind::TYPE_INT || inner->kind == TypeKind::TYPE_FLOAT) {
                        const auto* conversion = inner->kind == TypeKind::TYPE_INT ? integer : floating;
                        const uint32_t args[]{input};
                        return aggregate_call(static_cast<uint32_t>(conversion->identity), static_cast<uint32_t>(conversion->result),
                            VJ_CPP_SCALAR_STRING, args, conversion->module);
                    }
                    if (inner->kind == TypeKind::TYPE_BOOL) {
                        const auto yes_block = new_block(), no_block = new_block(), merge = new_block();
                        if (!yes_block || !no_block || !merge) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, input, *yes_block, *no_block, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *yes_block; const auto yes = constant("true"); if (!yes) return std::nullopt;
                        jump(active_, *merge); active_ = *no_block; const auto no = constant("false"); if (!no) return std::nullopt;
                        jump(active_, *merge); active_ = *merge;
                        VjCppScalarCfgInstruction phi{}; phi.opcode = VJ_CPP_OPCODE_PHI; phi.result_type = VJ_CPP_SCALAR_STRING;
                        phi.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size()); phi.phi_input_count = 2;
                        tables_.phi_inputs.push_back({*yes_block, *yes}); tables_.phi_inputs.push_back({*no_block, *no});
                        return emit(phi);
                    }
                    if (inner->kind == TypeKind::TYPE_STRUCT)
                        return constant(inner->as.structure.enum_declaration ? "[enum]" : "[object Object]");
                    if (inner->kind == TypeKind::TYPE_FUNCTION) return constant("[function]");
                    if (inner->kind == TypeKind::TYPE_TASK) return constant("[task]");
                    if (inner->kind == TypeKind::TYPE_BYTES) {
                        const auto* length_contract = vj_compiler_host_contract(VJCompilerHostIdentity::TemplateBytesLength);
                        if (!length_contract) return fail("direct CFG template bytes lacks a length contract");
                        const uint32_t length_args[]{input};
                        const auto length = aggregate_call(static_cast<uint32_t>(length_contract->identity),
                            static_cast<uint32_t>(length_contract->result), VJ_CPP_SCALAR_INT, length_args,
                            length_contract->module);
                        if (!length) return std::nullopt;
                        const uint32_t convert_args[]{*length};
                        const auto count = aggregate_call(static_cast<uint32_t>(integer->identity),
                            static_cast<uint32_t>(integer->result), VJ_CPP_SCALAR_STRING, convert_args, integer->module);
                        const auto prefix = constant("[bytes "), suffix = constant("]");
                        if (!count || !prefix || !suffix) return std::nullopt;
                        const auto start = join(*prefix, *count);
                        return start ? join(*start, *suffix) : std::nullopt;
                    }
                    if (inner->kind == TypeKind::TYPE_ARRAY) {
                        if (!layouts_ || !layouts_->contains(checked) || next_local_ > UINT32_MAX - 2)
                            return fail("direct CFG template array lacks a checked layout");
                        const auto layout = layouts_->at(checked);
                        const auto item_type = value_type(inner->as.array.element_type);
                        if (!item_type) return fail("direct CFG template array item type is unsupported");
                        const uint32_t length_args[]{input};
                        const auto length = aggregate_call(static_cast<uint32_t>(ArrayOperation::Length), layout,
                            VJ_CPP_SCALAR_INT, length_args, array_runtime_module);
                        VjCppScalarCfgInstruction number{}; number.opcode = VJ_CPP_OPCODE_INT_CONSTANT; number.result_type = VJ_CPP_SCALAR_INT;
                        const auto zero = emit(number); number.immediate = 1; const auto one = emit(number);
                        const auto empty = constant("");
                        const auto header = new_block(), body = new_block(), separator = new_block(), item_block = new_block(), exit = new_block();
                        if (!length || !zero || !one || !empty || !header || !body || !separator || !item_block || !exit) return std::nullopt;
                        const auto index_slot = next_local_++, text_slot = next_local_++;
                        store(index_slot, VJ_CPP_SCALAR_INT, *zero); store(text_slot, VJ_CPP_SCALAR_STRING, *empty);
                        jump(active_, *header); active_ = *header;
                        VjCppScalarCfgInstruction load{}; load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL; load.result_type = VJ_CPP_SCALAR_INT; load.local_slot = index_slot;
                        const auto index = emit(load); if (!index) return std::nullopt;
                        VjCppScalarCfgInstruction cmp{}; cmp.opcode = VJ_CPP_OPCODE_LESS_THAN_INT; cmp.result_type = VJ_CPP_SCALAR_BOOL; cmp.left = *index; cmp.right = *length;
                        const auto more = emit(cmp); if (!more) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *more, *body, *exit, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *body; cmp.left = *zero; cmp.right = *index; const auto nonfirst = emit(cmp); if (!nonfirst) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *nonfirst, *separator, *item_block, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *separator; load.result_type = VJ_CPP_SCALAR_STRING; load.local_slot = text_slot;
                        const auto previous = emit(load), comma = constant(","); if (!previous || !comma) return std::nullopt;
                        const auto with_comma = join(*previous, *comma); if (!with_comma) return std::nullopt;
                        store(text_slot, VJ_CPP_SCALAR_STRING, *with_comma); jump(active_, *item_block);
                        active_ = *item_block; const uint32_t read_args[]{input, *index};
                        const auto item = publish_checked_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Read), layout,
                            *item_type, read_args, array_runtime_module), inner->as.array.element_type);
                        if (!item) return std::nullopt;
                        const auto text = display(*item, inner->as.array.element_type, false); if (!text) return std::nullopt;
                        const auto current = emit(load); if (!current) return std::nullopt;
                        const auto appended = join(*current, *text); if (!appended) return std::nullopt;
                        store(text_slot, VJ_CPP_SCALAR_STRING, *appended);
                        VjCppScalarCfgInstruction add{}; add.opcode = VJ_CPP_OPCODE_ADD_INT; add.result_type = VJ_CPP_SCALAR_INT; add.left = *index; add.right = *one;
                        const auto next = emit(add); if (!next) return std::nullopt;
                        store(index_slot, VJ_CPP_SCALAR_INT, *next); jump(active_, *header); active_ = *exit;
                        return emit(load);
                    }
                    return fail("direct CFG template expression has an unsupported value type");
                };
                auto result = constant("");
                if (!result) return std::nullopt;
                std::size_t operand = 0;
                for (std::size_t part = 0; part < sealed_structure->template_parts.size(); ++part) {
                    std::optional<uint32_t> value;
                    if (sealed_structure->template_part_is_expression[part]) {
                        const auto* checked = operand_type(node, operand, sealed_structure);
                        const auto input = lower_operand(node, operand++, depth + 1);
                        if (!input) return std::nullopt;
                        value = display(*input, checked, false);
                    } else {
                        const auto decoded = vj_decode_template_text(sealed_structure->template_parts[part],
                            sealed_structure->template_is_backtick);
                        if (!decoded) return fail("invalid template escape");
                        value = constant(*decoded);
                    }
                    if (!value) return std::nullopt;
                    result = join(*result, *value);
                    if (!result) return std::nullopt;
                }
                return result;
            }
            case EXPR_BOOL:
                if (*type != VJ_CPP_SCALAR_BOOL) return fail("direct CFG boolean type mismatch");
                instruction.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT;
                if (sealed_structure && sealed_structure->has_literal_value)
                    instruction.immediate = sealed_structure->bool_value;
                else instruction.immediate = node->as.bool_lit.value;
                return emit(instruction);
            case EXPR_IDENTIFIER: {
                const auto* binding = binding_for(node);
                // Program storage remains authoritative even when the source checker
                // includes a global identity in a lambda's capture metadata.
                if (binding && globals_ && globals_->contains(binding)) {
                    if (!same_checked_type(binding->type, current_input_type))
                        return fail("direct CFG global read has a mismatched checked type");
                    instruction.opcode = VJ_CPP_OPCODE_LOAD_GLOBAL;
                    instruction.local_slot = globals_->at(binding);
                    const auto value = publish_checked_root(emit(instruction), current_input_type);
                    const auto count = global_default_count(binding->type);
                    if (!value || !count) return value;
                    const auto& fn = binding->type->as.function;
                    DefaultOperands operands;
                    for (size_t i = 0; i < count; ++i) {
                        const auto* parameter = fn.param_types[fn.min_arity + i];
                        const auto storage = value_type(parameter);
                        if (!storage) return fail("global default lacks checked storage");
                        ++instruction.local_slot;
                        instruction.result_type = *storage;
                        const auto operand = publish_checked_root(emit(instruction), parameter);
                        if (!operand) return std::nullopt;
                        operands.push_back(*operand);
                    }
                    function_defaults_.emplace(*value, std::move(operands));
                    return value;
                }
                const auto local = locals_.find(binding);
                if (binding && local != locals_.end() && value_type(binding->type) == type) {
                    instruction.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
                    instruction.local_slot = local->second;
                    const auto value = publish_checked_root(emit(instruction), current_input_type);
                    if (value && *type == VJ_CPP_SCALAR_FUNCTION && local_defaults_.contains(local->second)) {
                        const auto& fn = resolve_type(current_input_type)->as.function;
                        DefaultOperands operands;
                        for (auto slot : local_defaults_.at(local->second)) {
                            const auto scalar_type = value_type(fn.param_types[fn.min_arity + operands.size()]);
                            if (!scalar_type) return std::nullopt;
                            instruction.local_slot = slot;
                            instruction.result_type = *scalar_type;
                            const auto id = publish_checked_root(emit(instruction),
                                fn.param_types[fn.min_arity + operands.size()]);
                            if (!id) return std::nullopt;
                            operands.push_back(*id);
                        }
                        function_defaults_.emplace(*value, std::move(operands));
                    }
                    return value;
                }
                if (binding && binding->kind == SYMBOL_FUNCTION && *type == VJ_CPP_SCALAR_FUNCTION)
                    return function_value(binding, current_input_type, node);
                const auto found = bindings_.find(binding);
                if (!binding || found == bindings_.end() || value_type(binding->type) != type)
                    return fail("direct CFG identifier has no matching checked parameter identity");
                return found->second;
            }
            case EXPR_LAMBDA: {
                const auto* structure = sealed_structure ? sealed_structure : typed_structure(node);
                if (!structure || !typed_body_ || !node.index || *node.index > UINT32_MAX)
                    return fail("direct CFG closure requires its indexed checked body");
                const CheckedLambdaIdentity lambda{typed_body_, static_cast<std::uint32_t>(*node.index)};
                const auto capture_count = structure->captures.size();
                const auto parameter_count = structure->lambda_parameter_count;
                if (*type != VJ_CPP_SCALAR_FUNCTION || !lambdas_ || !capture_table_ ||
                    !lambdas_->contains(lambda) || capture_count > UINT32_MAX - capture_table_->size())
                    return fail("direct CFG closure lacks checked program ownership");
                instruction.opcode = VJ_CPP_OPCODE_MAKE_CLOSURE;
                instruction.target_function = lambdas_->at(lambda);
                instruction.reserved = static_cast<uint32_t>(capture_table_->size());
                instruction.reserved2 = static_cast<uint32_t>(capture_count);
                for (size_t index = 0; index < capture_count; ++index) {
                    const auto* binding = structure->captures[index].binding;
                    const bool is_mutable = structure->captures[index].is_mutable;
                    if (binding && globals_ && globals_->contains(binding)) continue;
                    const auto found = locals_.find(binding);
                    const auto captured_type = value_type(binding ? binding->type : nullptr);
                    if (found == locals_.end() || !captured_type || *captured_type == VJ_CPP_SCALAR_VOID ||
                        index > UINT32_MAX - parameter_count)
                        return fail("direct CFG capture has no enclosing checked local slot");
                    if (capture_types_) {
                        if (!type_identities_ || capture_types_->size() != capture_table_->size() ||
                            !type_identities_->contains(resolve_type(binding->type)))
                            return fail("direct CFG capture lacks an owned canonical type identity");
                        capture_types_->push_back(type_identities_->at(resolve_type(binding->type)));
                    }
                    if (index > UINT32_MAX - parameter_count)
                        return fail("direct CFG capture parameter slot exceeds ABI limits");
                    capture_table_->push_back({found->second, static_cast<uint32_t>(parameter_count + index),
                        *captured_type, is_mutable ? VJ_CPP_CAPTURE_SHARED_CELL : VJ_CPP_CAPTURE_VALUE});
                }
                instruction.reserved2 = static_cast<uint32_t>(capture_table_->size()) - instruction.reserved;
                return retain_defaults(emit(instruction), structure);
            }
            case EXPR_SCOPE_ACCESS:
                if (binding_for(node) && binding_for(node)->kind == SYMBOL_FUNCTION)
                    return function_value(binding_for(node), current_input_type, node);
                return construct_variant(binding_for(node), current_input_type, {});
            case EXPR_COMPTIME:
                if (typed_body_) {
                    if (!sealed_structure || sealed_structure->operand_expression_indices.size() != 1)
                        return fail("direct CFG comptime expression lacks its materialized value");
                    return lower_operand(node, 0, depth + 1);
                }
                if (!node || node->as.comptime.is_block || !node->as.comptime.materialized)
                    return fail("direct CFG comptime expression lacks its materialized value");
                return expression(node->as.comptime.materialized, depth + 1);
            case EXPR_CALL: {
                const ASTCallExpr* call = typed_body_ ? nullptr : &node->as.call;
                const auto* call_structure = sealed_structure ? sealed_structure : typed_structure(node);
                if (typed_body_ && !call_structure)
                    return fail("direct CFG call is outside the sealed typed body");
                const auto call_type_arg_count = call_structure
                    ? (call_structure->call_has_type_arguments ? 1U : 0U)
                    : static_cast<std::uint32_t>(call->type_arg_count);
                const auto call_receiver_parameter_count = call_structure
                    ? call_structure->call_receiver_parameter_count
                    : static_cast<std::uint32_t>(call->checked_receiver_parameter_count);
                const auto call_argument_count = call_structure
                    ? call_structure->call_argument_count
                    : static_cast<std::uint32_t>(call->arg_count);
                const auto call_checked_argument_count = call_structure
                    ? call_structure->call_checked_argument_count
                    : static_cast<std::uint32_t>(call->checked_argument_count);
                const bool call_has_workflow_input = call_structure
                    ? call_structure->call_has_workflow_input : call->workflow_with_expr != nullptr;
                const auto* target = sealed_structure
                    ? sealed_structure->call_target : call_target_for(node);
                const auto* checked_signature = sealed_structure
                    ? resolve_type(sealed_structure->call_signature) : call_signature_for(node);
                const bool has_sealed_callee = typed_body_ && call_structure
                    ? call_structure->call_has_callee_operand
                    :
                    (call->callee && call->callee->type == EXPR_MEMBER && target &&
                        call->callee->as.member.checked_operation != ASTMemberOperation::None &&
                        target->kind == SYMBOL_FUNCTION && target->declaration &&
                        !(call->callee->as.member.checked_binding &&
                          call->callee->as.member.checked_binding->enum_variant) &&
                        !(call->callee->as.member.object &&
                          call->callee->as.member.object->inferred_type &&
                          type_resolve(call->callee->as.member.object->inferred_type) &&
                          type_resolve(call->callee->as.member.object->inferred_type)->kind == TypeKind::TYPE_STRUCT &&
                          type_resolve(call->callee->as.member.object->inferred_type)->as.structure.enum_declaration) &&
                        !(call->callee->as.member.object &&
                          call->callee->as.member.object->type == EXPR_IDENTIFIER &&
                          call->callee->as.member.object->as.identifier.checked_binding &&
                          call->callee->as.member.object->as.identifier.checked_binding->kind == SYMBOL_ENUM)) ||
                    (!target && call->callee && call->callee->type != EXPR_SCOPE_ACCESS &&
                     (call->callee->type != EXPR_MEMBER ||
                      !(call->callee->as.member.checked_binding &&
                        (call->callee->as.member.checked_binding->enum_variant ||
                         call->callee->as.member.checked_binding->enum_decl))));
                auto callee_operand = has_sealed_callee ? operand_source(node, 0, sealed_structure) : nullptr;
                if (!callee_operand && !typed_body_) callee_operand = call->callee;
                if (typed_body_ && has_sealed_callee && !callee_operand)
                    return fail("direct CFG call lacks its sealed callee topology");
                const auto argument_operand = [this, call, node, call_argument_count,
                                               has_sealed_callee, sealed_structure](size_t index) {
                    auto operand = operand_source(node, index + (has_sealed_callee ? 1 : 0), sealed_structure);
                    if (!operand && !typed_body_ && call->checked_arguments &&
                        index < call->checked_argument_count)
                        operand = call->checked_arguments[index];
                    if (!operand && !typed_body_ && index < call_argument_count && call->arguments)
                        operand = call->arguments[index];
                    return operand;
                };
                const auto call_operand_type = [this, node, &argument_operand,
                                                has_sealed_callee](size_t index) -> const Type* {
                    if (typed_body_) {
                        const auto operand_index = typed_operand_index(node,
                            index + (has_sealed_callee ? 1 : 0));
                        return operand_index.has_value() ? sealed_expression_type(*operand_index) : nullptr;
                    }
                    return expression_type(argument_operand(index));
                };
                const auto lower_call_operand = [this, node, &argument_operand,
                                                 has_sealed_callee](size_t index,
                                                                    size_t child_depth) -> std::optional<uint32_t> {
                    if (!typed_body_)
                        return expression(argument_operand(index), child_depth);
                    const auto operand_index = typed_operand_index(node,
                        index + (has_sealed_callee ? 1 : 0));
                    if (!operand_index)
                        return fail("direct CFG call operand lacks a sealed expression identity");
                    return sealed_expression(*operand_index, child_depth);
                };
                const auto* callee_structure = [&]() -> const CheckedExpressionStructure* {
                    if (typed_body_ && has_sealed_callee) {
                        const auto callee_index = typed_operand_index(node, 0);
                        return callee_index.has_value() ? typed_structure(*callee_index) : nullptr;
                    }
                    return typed_structure(callee_operand);
                }();
                if (typed_body_ && has_sealed_callee && !callee_structure)
                    return fail("direct CFG call callee lacks its indexed structure");
                const auto callee_operation = callee_structure
                    ? callee_structure->member_operation
                    : (callee_operand && expression_kind(callee_operand) == EXPR_MEMBER
                        ? callee_operand->as.member.checked_operation : ASTMemberOperation::None);
                if (callee_operand && expression_kind(callee_operand) == EXPR_MEMBER &&
                    callee_operation == ASTMemberOperation::ArrayAppend) {
                    auto receiver = typed_operand(callee_operand, 0);
                    if (!receiver && !typed_body_) receiver = callee_operand->as.member.object;
                    const auto* receiver_type = receiver
                        ? operand_type(callee_operand, 0, callee_structure) : nullptr;
                    const auto owner = source_type(receiver_type);
                    const auto* signature = checked_signature;
                    if (!owner || owner->nullable || owner->type->kind != TypeKind::TYPE_ARRAY ||
                        owner->type->as.array.size >= 0 || !layouts_ || !layouts_->contains(receiver_type) ||
                        *type != VJ_CPP_SCALAR_VOID || !signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                        signature->as.function.param_count != 1 || !signature->as.function.param_types ||
                        signature->as.function.is_variadic || signature->as.function.type_param_count ||
                        call_type_arg_count || call_receiver_parameter_count || call_has_workflow_input ||
                        call_argument_count != 1 || !argument_operand(0) ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        !same_checked_type(signature->as.function.param_types[0], owner->type->as.array.element_type) ||
                        !same_checked_type(call_operand_type(0), owner->type->as.array.element_type))
                        return fail("direct CFG array append lacks its checked receiver and argument contract");
                    const auto place = checked_place(receiver, depth + 1); if (!place) return std::nullopt;
                    const auto item = lower_call_operand(0, depth + 1); if (!item) return std::nullopt;
                    const auto loaded = load_place(*place, place->projections.size()); if (!loaded) return std::nullopt;
                    const uint32_t arguments[]{loaded->back(), *item};
                    const auto updated = publish_checked_root(aggregate_call(static_cast<uint32_t>(ArrayOperation::Append), layouts_->at(receiver_type),
                        VJ_CPP_SCALAR_HANDLE, arguments, array_runtime_module), receiver_type);
                    if (!updated || !commit_place(*place, std::span(*loaded).first(place->projections.size()), *updated)) return std::nullopt;
                    return UINT32_MAX;
                }
                const auto* variant = typed_body_ && call_structure
                    ? call_structure->call_variant
                    : (target && target->kind == SYMBOL_ENUM_MEMBER ? target :
                        (callee_operand && expression_kind(callee_operand) == EXPR_SCOPE_ACCESS
                            ? callee_operand->as.scope.checked_binding
                            : (call->callee && call->callee->type == EXPR_MEMBER
                                ? call->callee->as.member.checked_binding : nullptr)));
                if (variant && (variant->kind == SYMBOL_ENUM_MEMBER || variant->enum_variant)) {
                    const auto* signature = checked_signature;
                    if (!signature || signature->kind != TypeKind::TYPE_FUNCTION || call_type_arg_count ||
                        call_receiver_parameter_count || call_has_workflow_input || signature->as.function.is_variadic ||
                        signature->as.function.type_param_count || call_argument_count != signature->as.function.param_count ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        (call_argument_count && (!call_structure || !signature->as.function.param_types)))
                        return fail("direct CFG enum constructor lacks a checked callable signature");
                    std::pmr::vector<uint32_t> payload(resource_for(memory_));
                    for (size_t i = 0; i < call_argument_count; ++i) {
                        const auto argument_operand_value = argument_operand(i);
                        if (!argument_operand_value || !same_checked_type(call_operand_type(i), signature->as.function.param_types[i]))
                            return fail("direct CFG enum constructor argument type mismatch");
                        const auto argument = lower_call_operand(i, depth + 1); if (!argument) return std::nullopt;
                        payload.push_back(*argument);
                    }
                    return construct_variant(variant, current_input_type, payload);
                }
                const auto* signature = checked_signature;
                const auto normalized_argument = [this, call, call_structure](size_t index) -> ExpressionUse {
                    if (call_structure) {
                        if (index >= call_structure->checked_argument_expression_indices.size()) return nullptr;
                        const auto expression_index = call_structure->checked_argument_expression_indices[index];
                        return expression_index < typed_body_->expressions.size()
                            ? ExpressionUse(expression_index) : ExpressionUse{};
                    }
                    return index < call->checked_argument_count && call->checked_arguments
                        ? call->checked_arguments[index] : nullptr;
                };
                const auto lower_normalized_argument = [this, &normalized_argument, call_structure](
                        size_t index, size_t child_depth) -> std::optional<uint32_t> {
                    if (!call_structure)
                        return expression(normalized_argument(index), child_depth);
                    if (index >= call_structure->checked_argument_expression_indices.size())
                        return fail("direct CFG call lacks a sealed normalized argument identity");
                    const auto expression_index = call_structure->checked_argument_expression_indices[index];
                    return sealed_expression(expression_index, child_depth);
                };
                const auto pack_variadic_tail = [this, &normalized_argument, &call_operand_type,
                    &lower_normalized_argument, depth](size_t first, size_t count,
                    const Type* rest_type) -> std::optional<uint32_t> {
                    const auto rest = source_type(rest_type);
                    if (!rest || rest->nullable || !rest->type ||
                        rest->type->kind != TypeKind::TYPE_ANY || !layouts_ || !type_identities_)
                        return fail("direct CFG variadic rest parameter requires its checked Any contract");
                    const Type* array_type = nullptr;
                    std::uint32_t array_layout = 0;
                    for (const auto& [candidate, layout] : *layouts_) {
                        const auto resolved = source_type(candidate);
                        if (!resolved || resolved->nullable || !resolved->type ||
                            resolved->type->kind != TypeKind::TYPE_ARRAY ||
                            resolved->type->as.array.size >= 0 ||
                            !same_checked_type(resolved->type->as.array.element_type, rest_type))
                            continue;
                        if (array_type && !same_checked_type(array_type, candidate))
                            return fail("direct CFG variadic rest has ambiguous checked array layouts");
                        array_type = candidate;
                        array_layout = layout;
                    }
                    if (!array_type)
                        return fail("direct CFG variadic rest lacks its checked Array<Any> layout");
                    const auto array_identity = type_identities_->find(resolve_type(array_type));
                    if (array_identity == type_identities_->end())
                        return fail("direct CFG variadic rest lacks its Array<Any> type identity");

                    std::pmr::vector<std::uint32_t> elements(resource_for(memory_));
                    elements.reserve(count - first);
                    for (size_t index = first; index < count; ++index) {
                        if (!normalized_argument(index) || !call_operand_type(index))
                            return fail("direct CFG variadic tail lacks a checked operand");
                        const auto value = lower_normalized_argument(index, depth + 1);
                        if (!value) return std::nullopt;
                        const auto actual = source_type(call_operand_type(index));
                        if (!actual || !actual->type)
                            return fail("direct CFG variadic tail has no checked source type");
                        if (actual->type->kind == TypeKind::TYPE_ANY) {
                            elements.push_back(*value);
                            continue;
                        }
                        const auto dynamic_identity = type_identities_->find(
                            resolve_type(call_operand_type(index)));
                        if (dynamic_identity == type_identities_->end())
                            return fail("direct CFG variadic tail lacks its dynamic type identity");
                        const std::array<std::uint32_t, 1> input{*value};
                        const auto boxed = publish_checked_root(aggregate_call(
                            static_cast<std::uint32_t>(AnyOperation::Box), dynamic_identity->second,
                            VJ_CPP_SCALAR_HANDLE, input, any_runtime_module), rest_type);
                        if (!boxed) return std::nullopt;
                        elements.push_back(*boxed);
                    }
                    const auto array_value = publish_checked_root(aggregate_call(
                        static_cast<std::uint32_t>(ArrayOperation::Construct), array_layout,
                        VJ_CPP_SCALAR_HANDLE, elements, array_runtime_module), array_type);
                    if (!array_value) return std::nullopt;
                    const std::array<std::uint32_t, 1> array_argument{*array_value};
                    return publish_checked_root(aggregate_call(
                        static_cast<std::uint32_t>(AnyOperation::Box), array_identity->second,
                        VJ_CPP_SCALAR_HANDLE, array_argument, any_runtime_module), rest_type);
                };
                const auto* receiver_type = has_sealed_callee ? resolve_type(operand_type(node, 0, sealed_structure)) : nullptr;
                if (!signature && !target && receiver_type && receiver_type->kind == TypeKind::TYPE_ANY &&
                    type_identities_ && !call_receiver_parameter_count) {
                    const auto boxed = lower_operand(node, 0, depth + 1);
                    if (!boxed) return std::nullopt;
                    const uint32_t receiver[]{*boxed};
                    std::map<uint32_t, const Type*> candidates;
                    for (const auto& [candidate, identity] : *type_identities_) {
                        if (!candidate || candidate->kind != TypeKind::TYPE_FUNCTION) continue;
                        const auto& fn = candidate->as.function;
                        if (fn.type_param_count || !fn.return_type || !value_type(fn.return_type) ||
                            (fn.param_count && !fn.param_types) || (fn.is_variadic && !fn.param_count)) continue;
                        const auto fixed = fn.param_count - (fn.is_variadic ? 1 : 0);
                        if (fixed > call_argument_count || (!fn.is_variadic && fixed != call_argument_count) ||
                            (fn.is_variadic && !same_checked_type(fn.param_types[fixed], receiver_type))) continue;
                        bool matches = true;
                        for (size_t i = 0; i < fixed; ++i)
                            if (!value_type(fn.param_types[i]) ||
                                (!same_checked_type(fn.param_types[i], call_operand_type(i)) &&
                                 !same_checked_type(fn.param_types[i], receiver_type) &&
                                 !same_checked_type(call_operand_type(i), receiver_type))) matches = false;
                        if (matches) candidates.emplace(identity, candidate);
                    }
                    if (candidates.empty()) return fail("dynamic call has no compatible checked signature");
                    const auto join = static_cast<uint32_t>(blocks_.size());
                    blocks_.emplace_back(memory_);
                    std::vector<std::pair<uint32_t, uint32_t>> exits;
                    for (const auto& [identity, candidate] : candidates) {
                        const auto& fn = candidate->as.function;
                        const auto fixed = fn.param_count - (fn.is_variadic ? 1 : 0);
                        const auto next = static_cast<uint32_t>(blocks_.size());
                        if (identity != candidates.rbegin()->first) {
                            const auto test = aggregate_call(static_cast<uint32_t>(AnyOperation::MatchesCallable),
                                identity, VJ_CPP_SCALAR_BOOL, receiver, any_runtime_module);
                            if (!test) return std::nullopt;
                            blocks_.emplace_back(memory_);
                            blocks_.emplace_back(memory_);
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *test, next, next + 1, VJ_CPP_SCALAR_VOID, 0};
                            active_ = next;
                        }
                        const auto callee = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Unbox),
                            identity, *scalar(candidate), receiver, any_runtime_module), candidate);
                        if (!callee) return std::nullopt;
                        std::vector<uint32_t> args;
                        for (size_t i = 0; i < fixed; ++i) {
                            auto arg = lower_normalized_argument(i, depth + 1);
                            if (!arg) return std::nullopt;
                            if (!same_checked_type(fn.param_types[i], call_operand_type(i))) {
                                const bool unbox = same_checked_type(call_operand_type(i), receiver_type);
                                const auto identity_type = unbox ? fn.param_types[i] : call_operand_type(i);
                                const auto source = checked_root_identity(identity_type);
                                if (!source) return std::nullopt;
                                const auto destination = value_type(fn.param_types[i]);
                                if (!destination) return fail("dynamic argument lacks a checked representation");
                                const uint32_t input[]{*arg};
                                const auto conversion = unbox ? AnyOperation::Unbox : AnyOperation::Box;
                                arg = publish_checked_root(aggregate_call(static_cast<uint32_t>(conversion),
                                    *source, *destination, input, any_runtime_module), fn.param_types[i]);
                                if (!arg) return std::nullopt;
                            }
                            args.push_back(*arg);
                        }
                        if (fn.is_variadic) {
                            const auto tail = pack_variadic_tail(fixed, call_argument_count, fn.param_types[fixed]);
                            if (!tail) return std::nullopt;
                            args.push_back(*tail);
                        }
                        VjCppScalarCfgInstruction invoke{};
                        invoke.opcode = VJ_CPP_OPCODE_CALL_INDIRECT;
                        invoke.left = *callee;
                        invoke.result_type = *value_type(fn.return_type);
                        invoke.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
                        invoke.call_argument_count = static_cast<uint32_t>(args.size());
                        for (auto arg : args) tables_.call_arguments.push_back({arg});
                        auto result = emit(invoke);
                        if (!result) return std::nullopt;
                        if (invoke.result_type == VJ_CPP_SCALAR_VOID) {
                            const auto null_type = std::find_if(type_identities_->begin(), type_identities_->end(),
                                [](const auto& entry) { return entry.first && entry.first->kind == TypeKind::TYPE_NULL; });
                            if (null_type == type_identities_->end()) return fail("dynamic void call lacks its undefined type");
                            const auto absent = publish_owned_root(aggregate_call(static_cast<uint32_t>(OptionalOperation::Undefined),
                                0, VJ_CPP_SCALAR_NULLABLE_HANDLE, {}, optional_runtime_module), null_type->second);
                            if (!absent) return std::nullopt;
                            const uint32_t input[]{*absent};
                            result = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box),
                                null_type->second, VJ_CPP_SCALAR_HANDLE, input, any_runtime_module), receiver_type);
                        } else {
                            result = publish_checked_root(result, fn.return_type);
                        }
                        if (!result) return std::nullopt;
                        if (invoke.result_type != VJ_CPP_SCALAR_VOID && !same_checked_type(fn.return_type, receiver_type)) {
                            const auto source = checked_root_identity(fn.return_type);
                            if (!source) return std::nullopt;
                            const uint32_t input[]{*result};
                            result = publish_checked_root(aggregate_call(static_cast<uint32_t>(AnyOperation::Box),
                                *source, VJ_CPP_SCALAR_HANDLE, input, any_runtime_module), receiver_type);
                            if (!result) return std::nullopt;
                        }
                        exits.emplace_back(active_, *result);
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_BRANCH, 0, join, 0, VJ_CPP_SCALAR_VOID, 0};
                        active_ = next + 1;
                    }
                    active_ = join;
                    instruction.opcode = VJ_CPP_OPCODE_PHI;
                    instruction.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
                    instruction.phi_input_count = static_cast<uint32_t>(exits.size());
                    for (const auto& [block, value] : exits) tables_.phi_inputs.push_back({block, value});
                    return publish_checked_root(emit(instruction), current_input_type);
                }
                ExpressionUse interface_receiver_expression = nullptr;
                const Type* interface_receiver_type = nullptr;
                if (callee_operand && expression_kind(callee_operand) == ASTExprType::EXPR_MEMBER) {
                    interface_receiver_expression = typed_body_
                        ? typed_operand(callee_operand, 0) : call->callee->as.member.object;
                    interface_receiver_type = typed_body_
                        ? operand_type(callee_operand, 0, callee_structure)
                        : expression_type(interface_receiver_expression);
                }
                const auto* resolved_interface_receiver = resolve_type(interface_receiver_type);
                if (resolved_interface_receiver && resolved_interface_receiver->kind == TypeKind::TYPE_INTERFACE) {
                    const auto* signature = checked_signature;
                    const auto* method_binding = target ? target :
                        (callee_structure ? callee_structure->binding : nullptr);
                    if (!signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                        signature->as.function.type_param_count || signature->as.function.is_variadic ||
                        call_type_arg_count || call_receiver_parameter_count || call_has_workflow_input ||
                        call_checked_argument_count != call_argument_count ||
                        (call_argument_count && (!signature->as.function.param_types ||
                            (!call_structure && (!call || !call->checked_arguments)))) ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        !interface_receiver_expression || !type_identities_)
                        return fail("direct CFG interface call lacks its checked receiver or method signature");
                    std::string_view requested_name = method_binding && method_binding->name
                        ? std::string_view(method_binding->name) : std::string_view{};
                    if (requested_name.empty() && callee_structure &&
                        !callee_structure->member_name.empty())
                        requested_name = callee_structure->member_name;
                    if (requested_name.empty() && !typed_body_ && call && call->callee &&
                        call->callee->type == ASTExprType::EXPR_MEMBER && call->callee->as.member.member)
                        requested_name = std::string_view(call->callee->as.member.member,
                            call->callee->as.member.member_length);
                    if (const auto separator = requested_name.rfind("::"); separator != std::string_view::npos)
                        requested_name.remove_prefix(separator + 2);
                    size_t method_index = SIZE_MAX;
                    const auto& interface = resolved_interface_receiver->as.interface_type;
                    std::pmr::vector<const TypeInterfaceMethod*> interface_methods(resource_for(memory_));
                    std::pmr::vector<const Type*> visited_interfaces(resource_for(memory_));
                    if (!collect_interface_methods(interface_receiver_type, interface_methods,
                                                   visited_interfaces)) return std::nullopt;
                    for (size_t index = 0; index < interface_methods.size(); ++index) {
                        const auto& method = *interface_methods[index];
                        if (!method.name || method.name_length != requested_name.size() ||
                            std::string_view(method.name, method.name_length) != requested_name ||
                            method.param_count != signature->as.function.param_count ||
                            (method.param_count && (!method.param_types || !signature->as.function.param_types)) ||
                            !same_checked_type(method.return_type, signature->as.function.return_type)) continue;
                        bool parameters_match = true;
                        for (size_t parameter = 0; parameter < method.param_count; ++parameter)
                            if (!same_checked_type(method.param_types[parameter],
                                    signature->as.function.param_types[parameter])) {
                                parameters_match = false;
                                break;
                            }
                        if (!parameters_match) continue;
                        if (method_index != SIZE_MAX)
                            return fail("direct CFG interface call resolves to multiple checked methods");
                        method_index = index;
                    }
                    if (method_index == SIZE_MAX || method_index >= UINT32_MAX) {
                        const auto interface_name = interface.name
                            ? std::string_view(interface.name, interface.name_length)
                            : std::string_view{};
                        return fail(std::string("direct CFG interface call has no matching method declaration (interface=") +
                            std::string(interface_name) + ", method=" + std::string(requested_name) +
                            ", methods=" + std::to_string(interface_methods.size()) +
                            ", signature_parameters=" + std::to_string(signature->as.function.param_count) +
                            ", receiver_parameters=" + std::to_string(call_receiver_parameter_count) + ")");
                    }
                    const auto receiver_type_identity = type_identities_->find(
                        resolve_type(interface_receiver_type));
                    if (receiver_type_identity == type_identities_->end())
                        return fail("direct CFG interface receiver lacks its canonical type identity");
                    std::optional<uint32_t> receiver_value;
                    if (typed_body_) {
                        const auto receiver_index = typed_operand_index(callee_operand, 0);
                        if (receiver_index) receiver_value = sealed_expression(*receiver_index, depth + 1);
                    } else receiver_value = expression(interface_receiver_expression, depth + 1);
                    if (!receiver_value) return std::nullopt;

                    VjCppScalarCfgInstruction lookup{};
                    lookup.opcode = VJ_CPP_OPCODE_CALL_HOST;
                    lookup.result_type = VJ_CPP_SCALAR_FUNCTION;
                    lookup.host_module_index = interface_runtime_module;
                    lookup.host_function_ordinal = static_cast<uint32_t>(InterfaceOperation::Method);
                    lookup.host_result_type_index = receiver_type_identity->second;
                    lookup.immediate = static_cast<int64_t>(method_index);
                    lookup.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
                    lookup.call_argument_count = 1;
                    tables_.call_arguments.push_back({*receiver_value});
                    const auto method_function = publish_checked_root(emit(lookup), signature);
                    if (!method_function) return std::nullopt;

                    std::pmr::vector<uint32_t> arguments(resource_for(memory_));
                    arguments.reserve(call_argument_count);
                    for (size_t index = 0; index < call_argument_count; ++index) {
                        if (!same_checked_type(call_operand_type(index),
                                signature->as.function.param_types[index]))
                            return fail("direct CFG interface call argument differs from its checked method");
                        const auto argument = lower_normalized_argument(index, depth + 1);
                        if (!argument) return std::nullopt;
                        arguments.push_back(*argument);
                    }
                    if (arguments.size() > UINT32_MAX - tables_.call_arguments.size())
                        return fail("direct CFG interface call argument table exceeds ABI limits");
                    VjCppScalarCfgInstruction interface_call{};
                    interface_call.opcode = VJ_CPP_OPCODE_CALL_INDIRECT;
                    interface_call.result_type = *type;
                    interface_call.left = *method_function;
                    interface_call.right = *receiver_value;
                    interface_call.immediate = static_cast<int64_t>(method_index + 1);
                    interface_call.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
                    interface_call.call_argument_count = static_cast<uint32_t>(arguments.size());
                    for (const auto argument : arguments) tables_.call_arguments.push_back({argument});
                    if (source_offset > UINT32_MAX)
                        return fail("direct CFG interface call source offset exceeds ABI limits");
                    interface_call.source_start = static_cast<uint32_t>(source_offset);
                    interface_call.source_end = interface_call.source_start;
                    const auto result = emit(interface_call);
                    if (result && current_input_type) value_source_types_[*result] = current_input_type;
                    return result;
                }
                if ((call_checked_argument_count && !call_structure && !call->checked_arguments) ||
                    call_receiver_parameter_count > 1 ||
                    call_argument_count > SIZE_MAX - call_receiver_parameter_count ||
                    call_checked_argument_count < call_argument_count + call_receiver_parameter_count)
                    return fail(std::string("direct CFG call lacks normalized checked operands") +
                        " (raw=" + std::to_string(call_argument_count) +
                        ", checked=" + std::to_string(call_checked_argument_count) +
                        ", receiver=" + std::to_string(call_receiver_parameter_count) +
                        ", structure=" + (call_structure ? "1" : "0") +
                        ", offset=" + std::to_string(expression_offset(node)) + ")");
                // Compiler-owned Task state intrinsics are checked CFG
                // operation, not an ordinary generic function instance.  Its
                // wrapper is generic only so the concrete Task<T> completion
                // shape remains in the checked type graph; retaining a
                // callable instance here would fabricate a program identity
                // for an operation that has no source body. The type checker
                // enforces the private builtin's std.task owner. Lower the
                // checked intrinsic directly after validating the
                // complete checked signature and operand shape.
                const bool is_task_close_intrinsic = target &&
                    target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
                    target->name && std::strcmp(target->name, "_task_close") == 0;
                const bool is_task_ready_intrinsic = target &&
                    target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
                    target->name && std::strcmp(target->name, "_task_is_ready") == 0;
                const bool is_event_loop_next_tick_intrinsic = target &&
                    target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
                    target->name && std::strcmp(target->name, "_event_loop_next_tick_enqueue") == 0;
                const bool is_event_loop_next_tick_await_intrinsic = target &&
                    target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
                    target->name && std::strcmp(target->name, "_event_loop_next_tick_await") == 0;
                const bool is_event_loop_external_callback_intrinsic = target &&
                    target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_COMPILER_PRIVATE) &&
                    target->name && std::strcmp(target->name, "_event_loop_external_callback_enqueue") == 0;
                const bool is_event_loop_external_completion_intrinsic =
                    is_event_loop_external_completion(target);
                if (is_event_loop_external_completion_intrinsic) {
                    if (!call_structure || call_type_arg_count || call_receiver_parameter_count ||
                        call_has_workflow_input || call_argument_count != 1 ||
                        call_checked_argument_count != 1 || !signature ||
                        signature->kind != TypeKind::TYPE_FUNCTION ||
                        signature->as.function.param_count != 1 || !signature->as.function.param_types ||
                        signature->as.function.is_variadic ||
                        *type != VJ_CPP_SCALAR_TASK ||
                        value_type(signature->as.function.return_type) !=
                            std::optional<std::uint32_t>(VJ_CPP_SCALAR_TASK) ||
                        value_type(signature->as.function.param_types[0]) !=
                            std::optional<std::uint32_t>(VJ_CPP_SCALAR_TASK) ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        !same_checked_type(signature->as.function.param_types[0], current_input_type) ||
                        !same_checked_type(call_operand_type(0), signature->as.function.param_types[0]))
                        return fail("direct CFG externalCompletion lacks its checked Task<T> identity contract");
                    return lower_normalized_argument(0, depth + 1);
                }
                if (is_event_loop_next_tick_intrinsic || is_event_loop_next_tick_await_intrinsic ||
                    is_event_loop_external_callback_intrinsic) {
                    if (!call_structure || call_type_arg_count || call_receiver_parameter_count ||
                        call_has_workflow_input || call_argument_count != 1 || call_checked_argument_count != 1 || !signature ||
                        signature->kind != TypeKind::TYPE_FUNCTION ||
                        signature->as.function.param_count != 1 || !signature->as.function.param_types ||
                        signature->as.function.is_variadic || signature->as.function.type_param_count ||
                        *type != (is_event_loop_next_tick_await_intrinsic
                            ? VJ_CPP_SCALAR_TASK : VJ_CPP_SCALAR_BOOL) ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        value_type(signature->as.function.param_types[0]) !=
                            std::optional<std::uint32_t>(VJ_CPP_SCALAR_FUNCTION) ||
                        !same_checked_type(call_operand_type(0), signature->as.function.param_types[0]))
                        return fail("direct CFG nextTick enqueue lacks its checked callback contract");
                    const auto* callback_signature = signature->as.function.param_types[0];
                    if (!callback_signature || callback_signature->kind != TypeKind::TYPE_FUNCTION ||
                        callback_signature->as.function.param_count || callback_signature->as.function.param_types ||
                        callback_signature->as.function.is_variadic || callback_signature->as.function.type_param_count ||
                        value_type(callback_signature->as.function.return_type) !=
                            std::optional<std::uint32_t>(VJ_CPP_SCALAR_VOID))
                        return fail("direct CFG nextTick callback must be a zero-argument void function");
                    const auto callback = lower_normalized_argument(0, depth + 1);
                    if (!callback) return std::nullopt;
                    instruction.opcode = is_event_loop_next_tick_await_intrinsic
                        ? VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT
                        : (is_event_loop_external_callback_intrinsic
                            ? VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK
                            : VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK);
                    instruction.result_type = is_event_loop_next_tick_await_intrinsic
                        ? VJ_CPP_SCALAR_TASK : VJ_CPP_SCALAR_BOOL;
                    instruction.left = *callback;
                    instruction.right = 0;
                    instruction.immediate = 0;
                    instruction.first_call_argument = instruction.call_argument_count = 0;
                    return emit(instruction);
                }
                if (is_task_close_intrinsic || is_task_ready_intrinsic) {
                    if (!call_structure || call_type_arg_count || call_receiver_parameter_count ||
                        call_has_workflow_input || call_argument_count != 1 ||
                        call_checked_argument_count != 1 || !signature ||
                        signature->kind != TypeKind::TYPE_FUNCTION ||
                        signature->as.function.param_count != 1 ||
                        signature->as.function.is_variadic ||
                        signature->as.function.type_param_count ||
                        *type != VJ_CPP_SCALAR_BOOL ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        !signature->as.function.param_types ||
                        value_type(signature->as.function.param_types[0]) !=
                            std::optional<std::uint32_t>(VJ_CPP_SCALAR_TASK) ||
                        !same_checked_type(call_operand_type(0), signature->as.function.param_types[0]))
                        return fail(is_task_close_intrinsic
                            ? "direct CFG Task close lacks its checked Task<T> contract"
                            : "direct CFG Task readiness lacks its checked Task<T> contract");
                    const auto operand = lower_normalized_argument(0, depth + 1);
                    if (!operand) return std::nullopt;
                    instruction.opcode = is_task_close_intrinsic
                        ? VJ_CPP_OPCODE_TASK_CLOSE : VJ_CPP_OPCODE_TASK_IS_READY;
                    instruction.result_type = VJ_CPP_SCALAR_BOOL;
                    instruction.left = *operand;
                    return emit(instruction);
                }
                const auto* bound_instance_reference = instance_types_
                    ? instance_reference(node) : nullptr;
                const bool instantiated_receiver_call = !target &&
                    call_receiver_parameter_count == 1 && bound_instance_reference;
                if ((!target || target->kind != SYMBOL_FUNCTION) &&
                    !instantiated_receiver_call) {
                    const auto parameter_count = signature && signature->kind == TypeKind::TYPE_FUNCTION
                        ? signature->as.function.param_count : 0;
                    const bool variadic = signature && signature->kind == TypeKind::TYPE_FUNCTION &&
                        signature->as.function.is_variadic;
                    const auto fixed_count = variadic && parameter_count ? parameter_count - 1 : parameter_count;
                    const bool arity_matches = variadic
                        ? parameter_count > 0 && call_checked_argument_count ==
                            std::max(fixed_count,
                                static_cast<size_t>(call_argument_count + call_receiver_parameter_count))
                        : call_argument_count + call_receiver_parameter_count <= parameter_count &&
                            call_checked_argument_count == parameter_count;
                    if (!callee_operand || !signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                        call_type_arg_count || call_receiver_parameter_count || call_has_workflow_input ||
                        call_argument_count < signature->as.function.min_arity ||
                        signature->as.function.type_param_count || !arity_matches ||
                        (variadic && !signature->as.function.param_types) ||
                        !same_checked_type(operand_type(node, 0, sealed_structure), signature) ||
                        !same_checked_type(signature->as.function.return_type, current_input_type) ||
                        (call_argument_count && (!call_structure || !signature->as.function.param_types)))
                        return fail(std::string("direct CFG indirect call lacks a checked signature") +
                            " (line=" + std::to_string(node ? (node.syntax ? node.syntax->location.line : 0) : 0) +
                            ", column=" + std::to_string(node ? (node.syntax ? node.syntax->location.column : 0) : 0) +
                            ", offset=" + std::to_string(node ? expression_offset(node) : 0) +
                            ", callee_kind=" + std::to_string(callee_operand ? static_cast<unsigned>(expression_kind(callee_operand)) : 255U) +
                            ", has_signature=" + (signature ? "1" : "0") + ")");
                    std::optional<uint32_t> callee;
                    if (typed_body_ && has_sealed_callee) {
                        const auto callee_index = typed_operand_index(node, 0);
                        if (!callee_index)
                            return fail("direct CFG indirect call lacks a sealed callee identity");
                        callee = sealed_expression(*callee_index, depth + 1);
                    } else {
                        callee = expression(callee_operand, depth + 1);
                    }
                    if (!callee) return std::nullopt;
                    std::pmr::vector<uint32_t> arguments(resource_for(memory_));
                    const auto indirect_argument = [&](size_t index) -> std::optional<uint32_t> {
                        if (index >= call_argument_count && function_defaults_.contains(*callee)) {
                            const auto& defaults = function_defaults_.at(*callee);
                            const auto offset = index - signature->as.function.min_arity;
                            if (offset >= defaults.size()) return fail("missing indirect default operand");
                            return copy_local_value(signature->as.function.param_types[index], defaults[offset]);
                        }
                        return lower_normalized_argument(index, depth + 1);
                    };
                    if (variadic) {
                        for (size_t index = 0; index < fixed_count; ++index) {
                            if (!normalized_argument(index) || !same_checked_type(call_operand_type(index),
                                    signature->as.function.param_types[index]))
                                return fail("direct CFG indirect fixed argument type mismatch");
                            const auto value = indirect_argument(index);
                            if (!value) return std::nullopt;
                            arguments.push_back(*value);
                        }
                        const auto rest = pack_variadic_tail(fixed_count,
                            call_checked_argument_count, signature->as.function.param_types[parameter_count - 1]);
                        if (!rest) return std::nullopt;
                        arguments.push_back(*rest);
                    } else {
                        for (size_t index = 0; index < call_checked_argument_count; ++index) {
                            const auto argument = normalized_argument(index);
                            if (!argument || !same_checked_type(call_operand_type(index),
                                    signature->as.function.param_types[index]))
                                return fail("direct CFG indirect argument type mismatch");
                            const auto value = indirect_argument(index);
                            if (!value) return std::nullopt;
                            arguments.push_back(*value);
                        }
                    }
                    if (arguments.size() > UINT32_MAX - tables_.call_arguments.size())
                        return fail("direct CFG indirect argument table exceeds ABI limits");
                    switch (*type) {
                        case VJ_CPP_SCALAR_INT: instruction.host_result_type_index = static_cast<uint32_t>(VJCompilerHostType::Int); break;
                        case VJ_CPP_SCALAR_BOOL: instruction.host_result_type_index = static_cast<uint32_t>(VJCompilerHostType::Bool); break;
                        case VJ_CPP_SCALAR_STRING: instruction.host_result_type_index = static_cast<uint32_t>(VJCompilerHostType::String); break;
                        case VJ_CPP_SCALAR_VOID: instruction.host_result_type_index = static_cast<uint32_t>(VJCompilerHostType::Void); break;
                        default:
                            for (uint32_t identity = 1; identity <= std::size(vj_compiler_host_type_nodes); ++identity) {
                                if (!matches_host_type(current_input_type, static_cast<VJCompilerHostType>(identity))) continue;
                                if (instruction.host_result_type_index && instruction.host_result_type_index != identity)
                                    return fail("direct CFG indirect host completion identity is ambiguous");
                                instruction.host_result_type_index = identity;
                            }
                            break;
                    }
                    if (instruction.host_result_type_index) {
                        const auto completion_identity = host_completion_identity(
                            static_cast<VJCompilerHostType>(instruction.host_result_type_index), current_input_type);
                        if (!completion_identity) return std::nullopt;
                        instruction.host_result_type_index = *completion_identity;
                    }
                    if (source_offset > UINT32_MAX) return fail("direct CFG indirect source offset exceeds ABI limits");
                    instruction.source_start = static_cast<uint32_t>(source_offset);
                    instruction.source_end = instruction.source_start;
                    instruction.opcode = VJ_CPP_OPCODE_CALL_INDIRECT; instruction.left = *callee;
                    instruction.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
                    instruction.call_argument_count = static_cast<uint32_t>(arguments.size());
                    for (auto argument : arguments) tables_.call_arguments.push_back({argument});
                    const auto result = emit(instruction);
                    if (result && current_input_type) value_source_types_[*result] = current_input_type;
                    return result;
                }
                CheckedInstanceTypeView::FunctionReference sealed_reference{};
                const auto* reference_structure = typed_body_
                    ? (sealed_structure ? sealed_structure : typed_structure(node)) : nullptr;
                const bool builtin_len = target && target->kind == SYMBOL_FUNCTION &&
                    (target->flags & SYMBOL_FLAG_BUILTIN) && target->name &&
                    std::strcmp(target->name, "len") == 0 && call_checked_argument_count == 1;
                const bool needs_instance_reference = target && target->kind == SYMBOL_FUNCTION &&
                    target->compiler_host_identity == static_cast<std::uint32_t>(VJCompilerHostIdentity::None) &&
                    !builtin_len;
                if (reference_structure) {
                    sealed_reference = {reference_structure->reference_declaration,
                        reference_structure->reference_identity, reference_structure->reference_signature};
                }
                // Semantic bodies are shared templates. Concrete dispatch
                // belongs to the frozen instance view, never a template-wide
                // expression record reused by another specialization.
                const auto* reference = instance_types_ ? bound_instance_reference
                    : (reference_structure && reference_structure->has_reference ? &sealed_reference : nullptr);
                if (typed_body_ && needs_instance_reference && !reference)
                    return fail(std::string("direct CFG call lacks its sealed instance reference: ") +
                        (target && target->name ? target->name : "<unnamed>") + " from " +
                        (typed_body_->owner && typed_body_->owner->name
                            ? typed_body_->owner->name : "<unnamed>"));
                const auto* target_signature = reference ? reference->signature : resolve_type(target ? target->type : nullptr);
                if (reference && target && reference->declaration != target->declaration)
                    return fail("direct CFG instance reference disagrees with its checked declaration");
                if ((!target || target->kind != SYMBOL_FUNCTION) && !reference)
                    return fail("direct CFG call lacks an instantiated method target");
                const bool variadic = signature && signature->kind == TypeKind::TYPE_FUNCTION &&
                    signature->as.function.is_variadic;
                const auto parameter_count = signature && signature->kind == TypeKind::TYPE_FUNCTION
                    ? signature->as.function.param_count : 0;
                const auto fixed_count = variadic && parameter_count ? parameter_count - 1 : parameter_count;
                const bool arity_matches = variadic
                    ? parameter_count > 0 && call_checked_argument_count ==
                        std::max(fixed_count,
                            static_cast<size_t>(call_argument_count + call_receiver_parameter_count))
                    : call_argument_count + call_receiver_parameter_count <= parameter_count &&
                        call_checked_argument_count == parameter_count;
                if (!signature ||
                    signature->kind != TypeKind::TYPE_FUNCTION || !target_signature ||
                    target_signature->kind != TypeKind::TYPE_FUNCTION || (call_type_arg_count && !reference) ||
                    call_has_workflow_input ||
                    signature->as.function.type_param_count || !arity_matches ||
                    signature->as.function.is_variadic != target_signature->as.function.is_variadic ||
                    parameter_count != target_signature->as.function.param_count ||
                    (variadic && (!signature->as.function.param_types ||
                        !target_signature->as.function.param_types ||
                        !same_checked_type(signature->as.function.param_types[parameter_count - 1],
                            target_signature->as.function.param_types[parameter_count - 1]))) ||
                    !same_checked_type(signature->as.function.return_type, current_input_type) ||
                    !same_checked_type(target_signature->as.function.return_type, current_input_type) ||
                    (call_checked_argument_count && ((!call_structure && !call->checked_arguments) || !signature->as.function.param_types ||
                        !target_signature->as.function.param_types)))
                    return fail("direct CFG call lacks a supported checked target and signature");
                if (builtin_len) {
                    const auto operand_index = typed_operand_index(node, has_sealed_callee ? 1 : 0);
                    const auto* operand_structure = operand_index ? typed_structure(*operand_index) : nullptr;
                    const auto* argument_type = call_operand_type(0);
                    const CheckedConversionRecord* boxing = nullptr;
                    if (operand_structure && !operand_structure->conversions.empty()) {
                        const auto& last = operand_structure->conversions.back();
                        const auto target = source_type(last.target_type);
                        if (last.kind == ASTCheckedConversionKind::Contextual && target &&
                            target->type->kind == TypeKind::TYPE_ANY) {
                            boxing = &last;
                            argument_type = last.source_type;
                        }
                    }
                    const auto resolved_argument = source_type(argument_type);
                    if (!resolved_argument || !resolved_argument->type)
                        return fail("direct CFG len builtin lacks its checked operand type");
                    auto length_argument = lower_normalized_argument(0, depth + 1);
                    if (!length_argument) return std::nullopt;
                    if (boxing && (resolved_argument->type->kind == TypeKind::TYPE_ARRAY ||
                                   resolved_argument->type->kind == TypeKind::TYPE_STRING)) {
                        if (!type_identities_) return fail("direct CFG len lacks checked types");
                        const auto identity = type_identities_->find(resolve_type(argument_type));
                        const auto scalar_type = value_type(argument_type);
                        if (identity == type_identities_->end() || !scalar_type)
                            return fail("direct CFG len lacks its operand type identity");
                        const std::array<std::uint32_t, 1> arguments{*length_argument};
                        length_argument = publish_checked_root(aggregate_call(
                            static_cast<std::uint32_t>(AnyOperation::Unbox), identity->second,
                            *scalar_type, arguments, any_runtime_module), argument_type);
                        if (!length_argument) return std::nullopt;
                    }
                    if (resolved_argument->type->kind == TypeKind::TYPE_ARRAY) {
                        if (!layouts_ || !layouts_->contains(resolved_argument->type))
                            return fail("direct CFG len array operand lacks its checked layout");
                        const std::array<std::uint32_t, 1> arguments{*length_argument};
                        return aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Length),
                            layouts_->at(resolved_argument->type), VJ_CPP_SCALAR_INT, arguments,
                            array_runtime_module);
                    }
                    if (resolved_argument->type->kind == TypeKind::TYPE_STRING) {
                        const auto identity = VJCompilerHostIdentity::StringHostByteLength;
                        const auto* contract = vj_compiler_host_contract(identity);
                        if (!contract) return fail("direct CFG len string builtin lacks its compiler contract");
                        VjCppScalarCfgInstruction length{};
                        length.opcode = VJ_CPP_OPCODE_CALL_HOST;
                        length.result_type = VJ_CPP_SCALAR_INT;
                        length.host_module_index = contract->module;
                        length.host_function_ordinal = static_cast<std::uint32_t>(identity);
                        length.host_result_type_index = static_cast<std::uint32_t>(contract->result);
                        length.first_call_argument = static_cast<std::uint32_t>(tables_.call_arguments.size());
                        length.call_argument_count = 1;
                        tables_.call_arguments.push_back({*length_argument});
                        return emit(length);
                    }
                    return fail(std::string("direct CFG len builtin supports only checked strings and arrays in ") +
                        (typed_body_ && typed_body_->owner && typed_body_->owner->name
                            ? typed_body_->owner->name : "<unknown>"));
                }
                const auto host_identity = static_cast<VJCompilerHostIdentity>(
                    target ? target->compiler_host_identity : 0);
                const auto* host = host_identity == VJCompilerHostIdentity::None ? nullptr :
                    vj_compiler_host_contract(host_identity);
                std::optional<uint32_t> selected;
                if (host_identity != VJCompilerHostIdentity::None) {
                    if (variadic || !host || host->arity != call_checked_argument_count ||
                        !matches_host_type(signature->as.function.return_type, host->result) || host->parameters.size() != call_checked_argument_count)
                    {
                        return fail("direct CFG host call does not match the compiler contract");
                    }
                } else {
                    if (reference) selected = reference->identity;
                    else {
                    if (!functions_) return fail("direct CFG call has no program identity owner");
                    const auto found = functions_->find(target);
                    if (found != functions_->end()) selected = found->second;
                    else for (const auto& [candidate, identity] : *functions_)
                        if (candidate && candidate->declaration == target->declaration) {
                            selected = identity; break;
                        }
                    if (!selected) return fail("direct CFG call target is outside the program owner");
                    }
                }
                std::pmr::vector<uint32_t> arguments(resource_for(memory_));
                if (variadic) {
                    for (size_t index = 0; index < fixed_count; ++index) {
                        const auto argument = normalized_argument(index);
                        const auto expected = value_type(signature->as.function.param_types[index]);
                        if (!argument || !expected || !same_checked_type(call_operand_type(index), signature->as.function.param_types[index]) ||
                            !same_checked_type(target_signature->as.function.param_types[index], signature->as.function.param_types[index]))
                            return fail("direct CFG variadic fixed argument differs from its checked target");
                        const auto value = lower_normalized_argument(index, depth + 1);
                        if (!value) return std::nullopt;
                        arguments.push_back(*value);
                    }
                    const auto rest = pack_variadic_tail(fixed_count, call_checked_argument_count,
                        signature->as.function.param_types[parameter_count - 1]);
                    if (!rest) return std::nullopt;
                    arguments.push_back(*rest);
                } else {
                    for (size_t index = 0; index < call_checked_argument_count; ++index) {
                        const auto argument = normalized_argument(index);
                        const auto expected = value_type(signature->as.function.param_types[index]);
                        if (!argument || !expected || !same_checked_type(call_operand_type(index), signature->as.function.param_types[index]) ||
                            (host && !matches_host_type(call_operand_type(index), host->parameters.begin()[index])))
                            return fail((std::string("direct CFG call argument lacks a matching checked type: target=") +
                                (target && target->name ? target->name : "<instantiated method>") + " argument=" + std::to_string(index) +
                                " representation=" + std::to_string(expected.has_value()) +
                                " argumentMatch=" + std::to_string(argument && same_checked_type(call_operand_type(index), signature->as.function.param_types[index])) +
                                " declarationMatch=" + std::to_string(same_checked_type(target_signature->as.function.param_types[index], signature->as.function.param_types[index])) +
                                " argumentIdentity=" + std::to_string(argument && type_identities_ && type_identities_->contains(call_operand_type(index)) ? type_identities_->at(call_operand_type(index)) : 0) +
                                " parameterIdentity=" + std::to_string(type_identities_ && type_identities_->contains(signature->as.function.param_types[index]) ? type_identities_->at(signature->as.function.param_types[index]) : 0) +
                                " argumentLayout=" + std::to_string(argument && layouts_ && layouts_->contains(call_operand_type(index)) ? layouts_->at(call_operand_type(index)) : 0) +
                                " parameterLayout=" + std::to_string(layouts_ && layouts_->contains(signature->as.function.param_types[index]) ? layouts_->at(signature->as.function.param_types[index]) : 0)).c_str());
                        const auto value = lower_normalized_argument(index, depth + 1);
                        if (!value) return std::nullopt;
                        arguments.push_back(*value);
                    }
                }
                if (arguments.size() > UINT32_MAX - tables_.call_arguments.size())
                    return fail("direct CFG call argument table exceeds ABI limits");
                instruction.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
                instruction.call_argument_count = static_cast<uint32_t>(arguments.size());
                for (const auto argument : arguments) tables_.call_arguments.push_back({argument});
                if (host) {
                    if (source_offset > UINT32_MAX)
                        return fail("direct CFG host source offset exceeds ABI limits");
                    instruction.opcode = VJ_CPP_OPCODE_CALL_HOST;
                    instruction.host_module_index = host->module;
                    instruction.host_function_ordinal = target->compiler_host_identity;
                    instruction.host_result_type_index = static_cast<uint32_t>(host->result);
                    const auto completion_identity = host_completion_identity(host->result, current_input_type);
                    if (!completion_identity) return std::nullopt;
                    instruction.host_result_type_index = *completion_identity;
                    instruction.source_start = static_cast<uint32_t>(source_offset);
                    instruction.source_end = instruction.source_start;
                    const auto result = emit(instruction);
                    if (result && current_input_type)
                        value_source_types_[*result] = current_input_type;
                    return result;
                }
                VjCppScalarCfgInstruction identity{};
                identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
                identity.result_type = VJ_CPP_SCALAR_FUNCTION;
                identity.immediate = *selected;
                identity.target_function = *selected;
                const auto function_value = emit(identity);
                if (!function_value) return std::nullopt;
                if (type_identities_) {
                    // The emitted function value is the target declaration's
                    // runtime callable. Use its authenticated declaration
                    // signature for the canonical root; a call-site alias or
                    // generic substitution may be structurally equivalent
                    // while carrying a different storage identity.
                    const auto type_identity = type_identities_->find(target_signature);
                    if (type_identity == type_identities_->end())
                        return fail("direct CFG call target lacks an owned canonical type anchor");
                    if (*function_value >= tables_.value_type_roots.size())
                        tables_.value_type_roots.resize(*function_value + 1);
                    auto& root = tables_.value_type_roots[*function_value];
                    if (root && root != type_identity->second)
                        return fail("direct CFG call target has a conflicting canonical type anchor");
                    root = type_identity->second;
                }
                instruction.opcode = VJ_CPP_OPCODE_CALL_DIRECT;
                instruction.left = *function_value;
                instruction.target_function = *selected;
                const auto result = emit(instruction);
                if (result && current_input_type) value_source_types_[*result] = current_input_type;
                return result;
            }
            case EXPR_ASSIGNMENT: {
                const ASTAssignExpr* assignment = typed_body_ ? nullptr : &node->as.assign;
                const auto assignment_operation = [this, node, assignment, sealed_structure] {
                    if (const auto* structure = sealed_structure ? sealed_structure : typed_structure(node); structure &&
                        structure->operation != static_cast<ASTTokenKind>(-1)) return structure->operation;
                    return assignment->op;
                }();
                auto assignment_target = operand_source(node, 0, sealed_structure);
                auto assignment_value = operand_source(node, 1, sealed_structure);
                if (!assignment_target && !typed_body_) assignment_target = assignment->target;
                if (!assignment_value && !typed_body_) assignment_value = assignment->value;
                if (typed_body_ && (!assignment_target || !assignment_value))
                    return fail("direct CFG assignment lacks its sealed operand topology");
                const bool compound_add = assignment_operation == ASTTokenKind::PLUS_ASSIGN;
                const bool compound_subtract = assignment_operation == ASTTokenKind::MINUS_ASSIGN;
                const bool compound_multiply = assignment_operation == ASTTokenKind::STAR_ASSIGN;
                const bool compound_divide = assignment_operation == ASTTokenKind::SLASH_ASSIGN;
                const bool compound_modulo = assignment_operation == ASTTokenKind::MODULO_ASSIGN;
                const bool compound = compound_add || compound_subtract || compound_multiply ||
                    compound_divide || compound_modulo;
                if (!(assignment_operation == ASTTokenKind::ASSIGN || compound) || !assignment_value ||
                    (!compound && !same_checked_type(current_input_type, operand_type(node, 1, sealed_structure))))
                    return fail("direct CFG assignment lacks a checked value and Place contract");
                const auto place = checked_place(assignment_target, depth + 1);
                if (!place || !same_checked_type(place->type, typed_body_
                    ? assignment_storage_type(node) : assignment_storage_type(*assignment)))
                    return fail("direct CFG assignment Place or storage type is not admitted");
                if (compound && !same_checked_type(place->type, operand_type(node, 1, sealed_structure)))
                    return fail("direct CFG compound assignment operands lack a matching checked type");
                const auto input = lower_operand(node, 1, depth + 1);
                if (!input) return std::nullopt;
                if (compound) {
                    const auto current = load_place(*place, place->projections.size());
                    if (!current || current->empty() ||
                        (*type != VJ_CPP_SCALAR_INT && *type != VJ_CPP_SCALAR_FLOAT))
                        return fail("direct CFG compound assignment requires a scalar Place");
                    if (compound_modulo && *type != VJ_CPP_SCALAR_INT)
                        return fail("direct CFG remainder assignment requires an integer Place");
                    std::optional<uint32_t> updated;
                    if (*type == VJ_CPP_SCALAR_INT && (compound_divide || compound_modulo)) {
                        const uint32_t arguments[]{current->back(), *input};
                        const auto operation = compound_divide ? IntegerOperation::Divide : IntegerOperation::Remainder;
                        updated = aggregate_call(static_cast<uint32_t>(operation), VJ_CPP_SCALAR_INT,
                            VJ_CPP_SCALAR_INT, arguments, integer_runtime_module);
                    } else {
                        if (*type == VJ_CPP_SCALAR_INT) {
                            instruction.opcode = compound_add ? VJ_CPP_OPCODE_ADD_INT :
                                compound_subtract ? VJ_CPP_OPCODE_SUBTRACT_INT : VJ_CPP_OPCODE_MULTIPLY_INT;
                        } else {
                            instruction.opcode = compound_add ? VJ_CPP_OPCODE_ADD_FLOAT :
                                compound_subtract ? VJ_CPP_OPCODE_SUBTRACT_FLOAT :
                                compound_multiply ? VJ_CPP_OPCODE_MULTIPLY_FLOAT : VJ_CPP_OPCODE_DIVIDE_FLOAT;
                        }
                        instruction.left = current->back();
                        instruction.right = *input;
                        updated = emit(instruction);
                    }
                    if (!updated) return std::nullopt;
                    if (!commit_place(*place, std::span(*current).first(place->projections.size()), *updated))
                        return std::nullopt;
                    return updated;
                }
                const auto* assignment_structure = sealed_structure ? sealed_structure : typed_structure(node);
                const auto stored = typed_body_ && assignment_structure
                    ? convert_checked_value(*input, operand_type(node, 1, sealed_structure),
                        assignment_structure->storage_conversions, nullptr)
                    : convert_checked_value(*input, operand_type(node, 1, sealed_structure),
                        assignment->checked_storage_conversion, nullptr);
                if (!stored) return std::nullopt;
                if (place->projections.empty()) {
                    const auto copied = copy_local_value(place->type, *stored);
                    if (!copied || !commit_place(*place, {}, *copied))
                        return fail("direct CFG assignment could not commit its local place");
                } else {
                    const auto parents = load_place(*place, place->projections.size() - 1);
                    if (!parents || !commit_place(*place, *parents, *stored))
                        return fail("direct CFG assignment could not commit its projected place");
                }
                return input;
            }
            case EXPR_GROUPING: {
                auto operand = operand_source(node, 0, sealed_structure);
                if (!operand && !typed_body_) operand = node->as.grouping.expr;
                if (typed_body_ && !operand) return fail("direct CFG grouping lacks its sealed operand topology");
                if (!operand || !same_checked_type(operand_type(node, 0, sealed_structure), current_input_type))
                    return fail("direct CFG grouping type mismatch");
                return lower_operand(node, 0, depth + 1);
            }
            case EXPR_UNARY: {
                const ASTUnaryExpr* unary = typed_body_ ? nullptr : &node->as.unary;
                const auto unary_operation = [this, node, unary, sealed_structure] {
                    if (const auto* structure = sealed_structure ? sealed_structure : typed_structure(node); structure &&
                        structure->operation != static_cast<ASTTokenKind>(-1)) return structure->operation;
                    return unary->op;
                }();
                auto unary_operand = operand_source(node, 0, sealed_structure);
                if (!unary_operand && !typed_body_) unary_operand = unary->operand;
                if (typed_body_ && !unary_operand) return fail("direct CFG unary lacks its sealed operand topology");
                if (unary_operation == ASTTokenKind::KW_AWAIT) {
                    const auto* task_type = unary_operand ? operand_type(node, 0, sealed_structure) : nullptr;
                    const bool external_completion =
                        unary_operand && expression_kind(unary_operand) == EXPR_CALL &&
                        is_event_loop_external_completion(call_target_for(unary_operand));
                    if (!tables_.descriptor.asynchronous || !task_type || task_type->kind != TypeKind::TYPE_TASK ||
                        !same_checked_type(task_type->as.task.result_type, current_input_type) ||
                        !type_identities_ || !type_identities_->contains(current_input_type))
                        return fail("direct CFG await requires an async checked Task completion identity");
                    // The value produced by await is the task completion, not
                    // the source expression's provisional scalar classification.
                    // Derive the ABI result slot directly from the authenticated
                    // Task result type so a completion value cannot be emitted
                    // as Void and leave its frame shape unresolved.
                    const auto completion_value = value_type(task_type->as.task.result_type);
                    if (!completion_value) return fail("direct CFG await completion has no supported value representation");
                    instruction.result_type = *completion_value;
                    const auto task = lower_operand(node, 0, depth + 1);
                    if (!task) return std::nullopt;
                    const auto resume = new_block(); if (!resume) return std::nullopt;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_SUSPEND, *task, *resume,
                        external_completion ? 1u : 0u,
                        *type, type_identities_->at(current_input_type)};
                    active_ = *resume;
                    instruction.opcode = VJ_CPP_OPCODE_RESUME_VALUE;
                    return emit(instruction);
                }
                if (!unary_operand || scalar(operand_type(node, 0, sealed_structure)) != type)
                    return fail("direct CFG unary type mismatch");
                if (unary_operation == ASTTokenKind::INCREMENT || unary_operation == ASTTokenKind::DECREMENT) {
                    if (*type != VJ_CPP_SCALAR_INT && *type != VJ_CPP_SCALAR_FLOAT)
                        return fail("direct CFG increment/decrement requires an integer or float Place");
                    const auto place = checked_place(unary_operand, depth + 1);
                    if (!place) return std::nullopt;
                    const auto current = load_place(*place, place->projections.size());
                    if (!current || current->empty()) return std::nullopt;
                    VjCppScalarCfgInstruction one{};
                    one.result_type = *type;
                    if (*type == VJ_CPP_SCALAR_INT) {
                        one.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                        one.immediate = 1;
                    } else {
                        one.opcode = VJ_CPP_OPCODE_FLOAT_CONSTANT;
                        one.immediate = std::bit_cast<std::int64_t>(1.0);
                    }
                    const auto unit = emit(one);
                    if (!unit) return std::nullopt;
                    instruction.opcode = unary_operation == ASTTokenKind::INCREMENT
                        ? (*type == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_ADD_INT : VJ_CPP_OPCODE_ADD_FLOAT)
                        : (*type == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_SUBTRACT_INT : VJ_CPP_OPCODE_SUBTRACT_FLOAT);
                    instruction.left = current->back();
                    instruction.right = *unit;
                    const auto updated = emit(instruction);
                    if (!updated) return std::nullopt;
                    if (!commit_place(*place, std::span(*current).first(place->projections.size()), *updated))
                        return std::nullopt;
                    // Typed/package bodies do not carry the source union.  The
                    // sealed expression structure is the authoritative owner
                    // of prefix-vs-postfix semantics; dereferencing `unary`
                    // here made an ordinary cross-target `vj run` crash while
                    // lowering a checked body.
                    const bool prefix = typed_body_ && sealed_structure
                        ? sealed_structure->unary_prefix
                        : unary->prefix;
                    return prefix ? updated : current->back();
                }
                if (unary_operation == ast_token_kind(TOKEN_BIT_NOT) && *type == VJ_CPP_SCALAR_INT) {
                    const auto operand = lower_operand(node, 0, depth + 1);
                    if (!operand) return std::nullopt;
                    VjCppScalarCfgInstruction mask{};
                    mask.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                    mask.result_type = VJ_CPP_SCALAR_INT;
                    mask.immediate = -1;
                    const auto all_bits = emit(mask);
                    if (!all_bits) return std::nullopt;
                    const uint32_t arguments[]{*operand, *all_bits};
                    return aggregate_call(static_cast<uint32_t>(IntegerOperation::BitXor), VJ_CPP_SCALAR_INT,
                        VJ_CPP_SCALAR_INT, arguments, integer_runtime_module);
                }
                if (unary_operation == ASTTokenKind::MINUS && *type == VJ_CPP_SCALAR_INT)
                    instruction.opcode = VJ_CPP_OPCODE_NEGATE_INT;
                else if (unary_operation == ASTTokenKind::MINUS && *type == VJ_CPP_SCALAR_FLOAT)
                    instruction.opcode = VJ_CPP_OPCODE_NEGATE_FLOAT;
                else if (unary_operation == ASTTokenKind::NOT && *type == VJ_CPP_SCALAR_BOOL)
                    instruction.opcode = VJ_CPP_OPCODE_NOT_BOOL;
                else return fail("direct CFG unary operator is not implemented");
                const auto operand = lower_operand(node, 0, depth + 1);
                if (!operand) return std::nullopt;
                instruction.left = *operand;
                return emit(instruction);
            }
            case EXPR_BINARY: {
                const ASTBinaryExpr* binary = typed_body_ ? nullptr : &node->as.binary;
                const auto lower_left = [this, node](size_t child_depth) {
                    return lower_operand(node, 0, child_depth);
                };
                const auto lower_right = [this, node](size_t child_depth) {
                    return lower_operand(node, 1, child_depth);
                };
                const auto binary_operation = [this, node, binary, sealed_structure] {
                    if (const auto* structure = sealed_structure ? sealed_structure : typed_structure(node); structure &&
                        structure->operation != static_cast<ASTTokenKind>(-1)) return structure->operation;
                    return binary->op;
                }();
                auto left_operand = operand_source(node, 0, sealed_structure);
                auto right_operand = operand_source(node, 1, sealed_structure);
                if (!left_operand && !typed_body_) left_operand = binary->left;
                if (!right_operand && !typed_body_) right_operand = binary->right;
                if (typed_body_ && (!left_operand || !right_operand))
                    return fail("direct CFG binary lacks its sealed operand topology");
                if (binary_operation == ast_token_kind(TOKEN_QUESTION_QUESTION)) {
                    const auto optional = left_operand ? operand_type(node, 0, sealed_structure) : nullptr;
                    const auto resolved_optional = source_type(optional);
                    if (resolved_optional && resolved_optional->type->kind == TypeKind::TYPE_NULL) {
                        if (!lower_left(depth + 1)) return std::nullopt;
                        return lower_right(depth + 1);
                    }
                    const bool dynamic_boxed = resolved_optional && !resolved_optional->nullable &&
                        (resolved_optional->type->kind == TypeKind::TYPE_ANY ||
                         resolved_optional->type->kind == TypeKind::TYPE_OBJECT) &&
                        value_type(optional) == VJ_CPP_SCALAR_HANDLE;
                    if (!optional || !right_operand ||
                        (value_type(optional) != VJ_CPP_SCALAR_NULLABLE_HANDLE && !dynamic_boxed) ||
                        !same_checked_type(operand_type(node, 1, sealed_structure), current_input_type))
                        return fail("direct CFG coalesce requires a supported checked optional");
                    if (!resolved_optional || (!resolved_optional->nullable && !dynamic_boxed))
                        return fail("direct CFG coalesce lacks a resolved nullable type");
                    Type inner = *resolved_optional->type;
                    inner.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
                    if (!same_resolved_type(&inner, current_input_type))
                        return fail("direct CFG coalesce completion differs from its checked inner type");
                    const auto identity = optional_identity(optional); if (!identity) return std::nullopt;
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const uint32_t args[]{*left};
                    const auto present = aggregate_call(static_cast<uint32_t>(OptionalOperation::HasValue), *identity,
                        VJ_CPP_SCALAR_BOOL, args, optional_runtime_module); if (!present) return std::nullopt;
                    const auto some = new_block(), none = new_block(), merge = new_block();
                    if (!some || !none || !merge) return std::nullopt;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *present, *some, *none, VJ_CPP_SCALAR_VOID, 0};
                    active_ = *some;
                    const auto unwrapped = publish_checked_root(aggregate_call(static_cast<uint32_t>(OptionalOperation::Unwrap), *identity,
                        *type, args, optional_runtime_module), current_input_type); if (!unwrapped) return std::nullopt;
                    const auto some_exit = active_; jump(some_exit, *merge);
                    active_ = *none;
                    const auto fallback = lower_right(depth + 1); if (!fallback) return std::nullopt;
                    const auto none_exit = active_; jump(none_exit, *merge);
                    active_ = *merge;
                    if (tables_.phi_inputs.size() > UINT32_MAX - 2) return fail("direct CFG coalesce phi table exceeds ABI limits");
                    instruction.opcode = VJ_CPP_OPCODE_PHI;
                    instruction.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size()); instruction.phi_input_count = 2;
                    tables_.phi_inputs.push_back({some_exit, *unwrapped}); tables_.phi_inputs.push_back({none_exit, *fallback});
                    return publish_checked_root(emit(instruction), current_input_type);
                }
                if (*type == VJ_CPP_SCALAR_BOOL &&
                    (binary_operation == ASTTokenKind::EQUAL || binary_operation == ast_token_kind(TOKEN_NOT_EQUAL))) {
                    const auto left_type = source_type(operand_type(node, 0, sealed_structure));
                    const auto right_type = source_type(operand_type(node, 1, sealed_structure));
                    if (left_type && left_type->type->kind == TypeKind::TYPE_NULL &&
                        right_type && right_type->type->kind == TypeKind::TYPE_NULL) {
                        if (!lower_left(depth + 1) || !lower_right(depth + 1)) return std::nullopt;
                        instruction.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT;
                        instruction.immediate = binary_operation == ASTTokenKind::EQUAL ? 1 : 0;
                        return emit(instruction);
                    }
                    const auto is_null = [this](ExpressionUse expression, std::size_t operand_index,
                                                const CheckedExpressionStructure* structure) {
                        if (typed_body_ && structure) {
                            const auto index = structure->operand_expression_indices[operand_index];
                            return index < typed_body_->expressions.size() &&
                                typed_body_->expressions[index].kind == ASTExprType::EXPR_NULL;
                        }
                        size_t nesting = 0;
                        while (expression && expression->type == ASTExprType::EXPR_GROUPING && nesting++ < 512)
                            expression = expression->as.grouping.expr;
                        const auto resolved = source_type(expression ? expression_type(expression) : nullptr);
                        return expression && expression->type == ASTExprType::EXPR_NULL && resolved &&
                            resolved->type->kind == TypeKind::TYPE_NULL;
                    };
                    const bool left_null = is_null(left_operand, 0, sealed_structure);
                    const bool right_null = is_null(right_operand, 1, sealed_structure);
                    if (left_null && right_null) {
                        instruction.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT;
                        instruction.immediate = binary_operation == ASTTokenKind::EQUAL ? 1 : 0;
                        return emit(instruction);
                    }
                    if (left_null != right_null) {
                        const auto optional = left_null ? right_operand : left_operand;
                        const auto identity = optional_identity(optional
                            ? operand_type(node, left_null ? 1 : 0, sealed_structure) : nullptr);
                        if (!identity) return std::nullopt;
                        // A checked null literal has no effects. Evaluate the other operand once.
                        const auto value = left_null ? lower_right(depth + 1) : lower_left(depth + 1);
                        if (!value) return std::nullopt;
                        const uint32_t arguments[]{*value};
                        const auto present = aggregate_call(static_cast<uint32_t>(OptionalOperation::HasValue), *identity,
                            VJ_CPP_SCALAR_BOOL, arguments, optional_runtime_module); if (!present) return std::nullopt;
                        if (binary_operation == ast_token_kind(TOKEN_NOT_EQUAL)) return present;
                        instruction.opcode = VJ_CPP_OPCODE_NOT_BOOL; instruction.left = *present;
                        return emit(instruction);
                    }
                    const auto* left_checked = operand_type(node, 0, sealed_structure);
                    const auto* right_checked = operand_type(node, 1, sealed_structure);
                    const auto lhs = source_type(left_checked);
                    const auto rhs = source_type(right_checked);
                    const bool object_pair = lhs && rhs && !lhs->nullable && !rhs->nullable &&
                        lhs->type->kind == TypeKind::TYPE_OBJECT && rhs->type->kind == TypeKind::TYPE_OBJECT;
                    const bool function_pair = scalar(left_checked) == VJ_CPP_SCALAR_FUNCTION &&
                        scalar(right_checked) == VJ_CPP_SCALAR_FUNCTION;
                    if (object_pair || function_pair) {
                        const auto left = lower_left(depth + 1);
                        const auto right = lower_right(depth + 1);
                        if (!left || !right) return std::nullopt;
                        const uint32_t arguments[]{*left, *right};
                        const auto equal = aggregate_call(static_cast<uint32_t>(ObjectOperation::Equal), 0,
                            VJ_CPP_SCALAR_BOOL, arguments, object_runtime_module);
                        if (!equal || binary_operation == ASTTokenKind::EQUAL) return equal;
                        instruction.opcode = VJ_CPP_OPCODE_NOT_BOOL; instruction.left = *equal;
                        return emit(instruction);
                    }
                    if (lhs && rhs && lhs->type->kind == rhs->type->kind && (lhs->nullable || rhs->nullable)) {
                        const auto kind = lhs->type->kind;
                        if (kind == TypeKind::TYPE_STRING || kind == TypeKind::TYPE_INT || kind == TypeKind::TYPE_BOOL) {
                            const auto inner = kind == TypeKind::TYPE_STRING ? VJ_CPP_SCALAR_STRING :
                                kind == TypeKind::TYPE_INT ? VJ_CPP_SCALAR_INT : VJ_CPP_SCALAR_BOOL;
                            const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                            const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                            return lower_optional_scalar_equality(*left, *right, left_checked, right_checked,
                                inner, binary_operation == ast_token_kind(TOKEN_NOT_EQUAL));
                        }
                    }
                }
                const auto* overload_target = sealed_structure
                    ? sealed_structure->operator_target
                    : (binary ? binary->checked_operator_target : nullptr);
                const auto* overload_signature = resolve_type(sealed_structure
                    ? sealed_structure->operator_signature
                    : (binary ? binary->checked_operator_signature : nullptr));
                if (overload_target) {
                    if (overload_target->kind != SYMBOL_FUNCTION || !overload_signature ||
                        overload_signature->kind != TypeKind::TYPE_FUNCTION ||
                        overload_signature->as.function.type_param_count ||
                        overload_signature->as.function.is_variadic ||
                        overload_signature->as.function.param_count != 2 ||
                        !overload_signature->as.function.param_types ||
                        !same_checked_type(overload_signature->as.function.return_type, current_input_type) ||
                        !same_checked_type(operand_type(node, 0, sealed_structure),
                            overload_signature->as.function.param_types[0]) ||
                        !same_checked_type(operand_type(node, 1, sealed_structure),
                            overload_signature->as.function.param_types[1]))
                        return fail("direct CFG overloaded binary lacks a matching checked signature");

                    std::optional<std::uint32_t> selected;
                    const Type* selected_signature = nullptr;
                    const auto target_signature = resolve_type(overload_target->type);
                    if (target_signature && target_signature->kind == TypeKind::TYPE_FUNCTION &&
                        !target_signature->as.function.type_param_count) {
                        if (functions_) {
                            const auto found = functions_->find(overload_target);
                            if (found != functions_->end()) selected = found->second;
                            else for (const auto& [candidate, identity] : *functions_)
                                if (candidate && candidate->declaration == overload_target->declaration) {
                                    selected = identity;
                                    break;
                                }
                        }
                        selected_signature = target_signature;
                    } else if (function_instances_ && instance_signatures_) {
                        const auto candidates = function_instances_->find(overload_target);
                        if (candidates != function_instances_->end()) {
                            for (const auto identity : candidates->second) {
                                const auto candidate = instance_signatures_->find(identity);
                                if (candidate == instance_signatures_->end() || !candidate->second ||
                                    !same_checked_type(candidate->second, overload_signature)) continue;
                                if (selected)
                                    return fail("direct CFG overloaded binary instance is ambiguous");
                                selected = identity;
                                selected_signature = candidate->second;
                            }
                        }
                    }
                    if (!selected || !selected_signature || !type_identities_)
                        return fail("direct CFG overloaded binary target is outside the checked program");
                    const auto signature_identity = type_identities_->find(selected_signature);
                    if (signature_identity == type_identities_->end())
                        return fail("direct CFG overloaded binary target lacks a canonical signature");

                    VjCppScalarCfgInstruction function_value{};
                    function_value.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
                    function_value.result_type = VJ_CPP_SCALAR_FUNCTION;
                    function_value.target_function = *selected;
                    function_value.immediate = *selected;
                    const auto callable = emit(function_value);
                    if (!callable) return std::nullopt;
                    if (*callable >= tables_.value_type_roots.size())
                        tables_.value_type_roots.resize(*callable + 1);
                    auto& callable_root = tables_.value_type_roots[*callable];
                    if (callable_root && callable_root != signature_identity->second)
                        return fail("direct CFG overloaded binary target has a conflicting signature root");
                    callable_root = signature_identity->second;

                    const auto left = lower_left(depth + 1);
                    if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1);
                    if (!right) return std::nullopt;
                    if (tables_.call_arguments.size() > UINT32_MAX - 2)
                        return fail("direct CFG overloaded binary argument table exceeds ABI limits");
                    instruction.opcode = VJ_CPP_OPCODE_CALL_DIRECT;
                    instruction.left = *callable;
                    instruction.target_function = *selected;
                    instruction.first_call_argument = static_cast<std::uint32_t>(tables_.call_arguments.size());
                    instruction.call_argument_count = 2;
                    tables_.call_arguments.push_back({*left});
                    tables_.call_arguments.push_back({*right});
                    const auto result = emit(instruction);
                    if (result && current_input_type) value_source_types_[*result] = current_input_type;
                    return result;
                }

                const auto left_type = scalar(left_operand ? operand_type(node, 0, sealed_structure) : nullptr);
                const auto right_type = scalar(right_operand ? operand_type(node, 1, sealed_structure) : nullptr);
                if (!left_type || left_type != right_type)
                    return fail("direct CFG binary operands lack matching checked types");
                if ((binary_operation == ASTTokenKind::AND || binary_operation == ASTTokenKind::OR) &&
                    *left_type == VJ_CPP_SCALAR_BOOL && *type == VJ_CPP_SCALAR_BOOL) {
                    const auto left = lower_left(depth + 1);
                    if (!left) return std::nullopt;
                    const auto evaluate = new_block();
                    const auto skip = new_block();
                    const auto merge = new_block();
                    if (!evaluate || !skip || !merge) return std::nullopt;
                    const bool conjunction = binary_operation == ASTTokenKind::AND;
                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                        *left, conjunction ? *evaluate : *skip,
                        conjunction ? *skip : *evaluate, VJ_CPP_SCALAR_VOID, 0};
                    active_ = *evaluate;
                    const auto right = lower_right(depth + 1);
                    if (!right) return std::nullopt;
                    const auto right_exit = active_;
                    jump(right_exit, *merge);
                    jump(*skip, *merge);
                    active_ = *merge;
                    if (tables_.phi_inputs.size() > UINT32_MAX - 2)
                        return fail("direct CFG short-circuit phi table exceeds ABI limits");
                    instruction.opcode = VJ_CPP_OPCODE_PHI;
                    instruction.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
                    instruction.phi_input_count = 2;
                    tables_.phi_inputs.push_back({right_exit, *right});
                    tables_.phi_inputs.push_back({*skip, *left});
                    return emit(instruction);
                }
                const bool integer = *left_type == VJ_CPP_SCALAR_INT;
                const bool floating = *left_type == VJ_CPP_SCALAR_FLOAT;
                if (integer && *type == VJ_CPP_SCALAR_INT &&
                    (binary_operation == ast_token_kind(TOKEN_BIT_AND) ||
                     binary_operation == ast_token_kind(TOKEN_BIT_OR) ||
                     binary_operation == ast_token_kind(TOKEN_BIT_XOR) ||
                     binary_operation == ast_token_kind(TOKEN_LEFT_SHIFT) ||
                     binary_operation == ast_token_kind(TOKEN_RIGHT_SHIFT))) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const auto operation = binary_operation == ast_token_kind(TOKEN_BIT_AND) ? IntegerOperation::BitAnd :
                        binary_operation == ast_token_kind(TOKEN_BIT_OR) ? IntegerOperation::BitOr :
                        binary_operation == ast_token_kind(TOKEN_BIT_XOR) ? IntegerOperation::BitXor :
                        binary_operation == ast_token_kind(TOKEN_LEFT_SHIFT) ? IntegerOperation::ShiftLeft :
                        IntegerOperation::ShiftRight;
                    const uint32_t arguments[]{*left, *right};
                    return aggregate_call(static_cast<uint32_t>(operation), VJ_CPP_SCALAR_INT,
                        VJ_CPP_SCALAR_INT, arguments, integer_runtime_module);
                }
                if (binary_operation == ast_token_kind(TOKEN_POWER) && integer && *type == VJ_CPP_SCALAR_INT) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const uint32_t arguments[]{*left, *right};
                    return aggregate_call(static_cast<uint32_t>(IntegerOperation::Power), VJ_CPP_SCALAR_INT,
                        VJ_CPP_SCALAR_INT, arguments, integer_runtime_module);
                }
                if (floating && *type == VJ_CPP_SCALAR_FLOAT &&
                    (binary_operation == ast_token_kind(TOKEN_POWER) || binary_operation == ast_token_kind(TOKEN_MODULO))) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const uint32_t arguments[]{*left, *right};
                    const auto operation = binary_operation == ast_token_kind(TOKEN_POWER)
                        ? IntegerOperation::FloatPower : IntegerOperation::FloatRemainder;
                    return aggregate_call(static_cast<uint32_t>(operation), VJ_CPP_SCALAR_FLOAT,
                        VJ_CPP_SCALAR_FLOAT, arguments, integer_runtime_module);
                }
                const bool equal = binary_operation == ASTTokenKind::EQUAL;
                const bool unequal = binary_operation == ast_token_kind(TOKEN_NOT_EQUAL);
                const bool greater = binary_operation == ast_token_kind(TOKEN_GREATER);
                const bool less_equal = binary_operation == ast_token_kind(TOKEN_LESS_EQUAL);
                const bool greater_equal = binary_operation == ast_token_kind(TOKEN_GREATER_EQUAL);
                bool reverse = false, invert = false;
                if (*left_type == VJ_CPP_SCALAR_STRING && *type == VJ_CPP_SCALAR_BOOL &&
                    (binary_operation == ASTTokenKind::LESS || greater || less_equal || greater_equal)) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringCompare);
                    if (!contract) return fail("direct CFG string ordering lacks its compiler contract");
                    const uint32_t arguments[]{*left, *right};
                    const auto order = aggregate_call(static_cast<uint32_t>(contract->identity), static_cast<uint32_t>(contract->result),
                        VJ_CPP_SCALAR_INT, arguments, contract->module); if (!order) return std::nullopt;
                    VjCppScalarCfgInstruction zero{};
                    zero.opcode = VJ_CPP_OPCODE_INT_CONSTANT; zero.result_type = VJ_CPP_SCALAR_INT;
                    const auto origin = emit(zero); if (!origin) return std::nullopt;
                    instruction.opcode = VJ_CPP_OPCODE_LESS_THAN_INT;
                    instruction.left = greater || less_equal ? *origin : *order;
                    instruction.right = greater || less_equal ? *order : *origin;
                    const auto result = emit(instruction); if (!result) return std::nullopt;
                    if (!less_equal && !greater_equal) return result;
                    VjCppScalarCfgInstruction negate{};
                    negate.opcode = VJ_CPP_OPCODE_NOT_BOOL; negate.result_type = VJ_CPP_SCALAR_BOOL; negate.left = *result;
                    return emit(negate);
                }
                const bool string_concat = binary_operation == ASTTokenKind::PLUS && *type == VJ_CPP_SCALAR_STRING;
                if (string_concat && *left_type == VJ_CPP_SCALAR_STRING && typed_body_ && literals_) {
                    std::pmr::string joined{resource_for(memory_)};
                    const auto visit_literal_tree = [&](auto&& self, ExpressionUse part, size_t part_depth,
                                                        std::pmr::string* output) -> bool {
                        const auto* fact = typed_structure(part);
                        if (!fact || part_depth > 512 || !fact->conversion_chain_complete ||
                            !fact->conversions.empty() ||
                            value_type(resolve_type(fact->checked_type)) != VJ_CPP_SCALAR_STRING)
                            return false;
                        if (fact->kind == EXPR_STRING && fact->has_literal_value) {
                            if (output) output->append(fact->string_value);
                            return true;
                        }
                        if (fact->kind == EXPR_IDENTIFIER && initialized_string_literals_) {
                            const auto found = initialized_string_literals_->find(binding_for(part));
                            if (found == initialized_string_literals_->end()) return false;
                            if (output) output->append(literals_->strings()[found->second]);
                            return true;
                        }
                        return fact->kind == EXPR_BINARY && fact->operation == ASTTokenKind::PLUS &&
                            fact->operand_expression_indices.size() == 2 &&
                            self(self, typed_operand(part, 0), part_depth + 1, output) &&
                            self(self, typed_operand(part, 1), part_depth + 1, output);
                    };
                    if (visit_literal_tree(visit_literal_tree, left_operand, depth + 1, nullptr) &&
                        visit_literal_tree(visit_literal_tree, right_operand, depth + 1, nullptr)) {
                        (void)visit_literal_tree(visit_literal_tree, left_operand, depth + 1, &joined);
                        (void)visit_literal_tree(visit_literal_tree, right_operand, depth + 1, &joined);
                        const auto literal = literals_->append(joined, error_);
                        if (!literal) return std::nullopt;
                        instruction.opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
                        instruction.immediate = static_cast<std::int64_t>(*literal);
                        return emit(instruction);
                    }
                }
                if (*left_type == VJ_CPP_SCALAR_STRING && (string_concat || ((equal || unequal) && *type == VJ_CPP_SCALAR_BOOL))) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const uint32_t arguments[]{*left, *right};
                    const auto* contract = vj_compiler_host_contract(string_concat ? VJCompilerHostIdentity::StringConcat :
                        equal ? VJCompilerHostIdentity::StringEqual : VJCompilerHostIdentity::StringNotEqual);
                    if (!contract) return fail("direct CFG string operator lacks its compiler host contract");
                    return aggregate_call(static_cast<uint32_t>(contract->identity), static_cast<uint32_t>(contract->result),
                        *type, arguments, contract->module);
                }
                if (integer && *type == VJ_CPP_SCALAR_INT &&
                    (binary_operation == ast_token_kind(TOKEN_SLASH) || binary_operation == ast_token_kind(TOKEN_MODULO))) {
                    const auto left = lower_left(depth + 1); if (!left) return std::nullopt;
                    const auto right = lower_right(depth + 1); if (!right) return std::nullopt;
                    const uint32_t arguments[]{*left, *right};
                    const auto operation = binary_operation == ast_token_kind(TOKEN_SLASH)
                        ? IntegerOperation::Divide : IntegerOperation::Remainder;
                    return aggregate_call(static_cast<uint32_t>(operation), VJ_CPP_SCALAR_INT,
                        VJ_CPP_SCALAR_INT, arguments, integer_runtime_module);
                }
                if (binary_operation == ASTTokenKind::PLUS && integer && *type == VJ_CPP_SCALAR_INT)
                    instruction.opcode = VJ_CPP_OPCODE_ADD_INT;
                else if (binary_operation == ASTTokenKind::MINUS && integer && *type == VJ_CPP_SCALAR_INT)
                    instruction.opcode = VJ_CPP_OPCODE_SUBTRACT_INT;
                else if (binary_operation == ASTTokenKind::STAR && integer && *type == VJ_CPP_SCALAR_INT)
                    instruction.opcode = VJ_CPP_OPCODE_MULTIPLY_INT;
                else if ((binary_operation == ASTTokenKind::LESS || greater || less_equal || greater_equal) &&
                    integer && *type == VJ_CPP_SCALAR_BOOL) {
                    instruction.opcode = VJ_CPP_OPCODE_LESS_THAN_INT;
                    reverse = greater || less_equal;
                    invert = less_equal || greater_equal;
                } else if ((equal || unequal) && *type == VJ_CPP_SCALAR_BOOL &&
                    (integer || *left_type == VJ_CPP_SCALAR_BOOL)) {
                    instruction.opcode = integer ? VJ_CPP_OPCODE_EQUAL_INT : VJ_CPP_OPCODE_EQUAL_BOOL;
                    invert = unequal;
                } else if (binary_operation == ASTTokenKind::PLUS && floating && *type == VJ_CPP_SCALAR_FLOAT)
                    instruction.opcode = VJ_CPP_OPCODE_ADD_FLOAT;
                else if (binary_operation == ASTTokenKind::MINUS && floating && *type == VJ_CPP_SCALAR_FLOAT)
                    instruction.opcode = VJ_CPP_OPCODE_SUBTRACT_FLOAT;
                else if (binary_operation == ASTTokenKind::STAR && floating && *type == VJ_CPP_SCALAR_FLOAT)
                    instruction.opcode = VJ_CPP_OPCODE_MULTIPLY_FLOAT;
                else if (binary_operation == ast_token_kind(TOKEN_SLASH) && floating && *type == VJ_CPP_SCALAR_FLOAT)
                    instruction.opcode = VJ_CPP_OPCODE_DIVIDE_FLOAT;
                else if ((binary_operation == ASTTokenKind::LESS || greater || less_equal || greater_equal) &&
                    floating && *type == VJ_CPP_SCALAR_BOOL) {
                    instruction.opcode = VJ_CPP_OPCODE_LESS_THAN_FLOAT;
                    reverse = greater || less_equal;
                    invert = less_equal || greater_equal;
                } else if ((equal || unequal) && floating && *type == VJ_CPP_SCALAR_BOOL) {
                    instruction.opcode = VJ_CPP_OPCODE_EQUAL_FLOAT;
                    invert = unequal;
                } else return fail("direct CFG binary operator is not implemented");
                // Evaluate source operands left to right even when comparison uses
                // reversed SSA operands. This preserves calls and suspension effects.
                const auto left = lower_left(depth + 1);
                if (!left) return std::nullopt;
                const auto right = lower_right(depth + 1);
                if (!right) return std::nullopt;
                instruction.left = reverse ? *right : *left;
                instruction.right = reverse ? *left : *right;
                const auto result = emit(instruction);
                if (!result || !invert) return result;
                VjCppScalarCfgInstruction negation{};
                negation.opcode = VJ_CPP_OPCODE_NOT_BOOL;
                negation.result_type = VJ_CPP_SCALAR_BOOL;
                negation.left = *result;
                return emit(negation);
            }
            case EXPR_MATCH: {
                using enum ASTPatternKind;
                const ASTMatchExpr* match = typed_body_ ? nullptr : &node->as.match;
                const auto* match_structure = sealed_structure ? sealed_structure : typed_structure(node);
                const auto match_arm_count = match_structure
                    ? match_structure->match_arms.size() : match->arm_count;
                const auto pattern_at = [&](size_t index) -> const ASTPattern* {
                    if (!match_structure) return index < match->arm_count && match->arms ? match->arms[index].pattern : nullptr;
                    return nullptr;
                };
                const auto sealed_pattern_at = [&](size_t index) -> const CheckedTypedBody::Pattern* {
                    if (!match_structure || index >= match_structure->match_arms.size()) return nullptr;
                    const auto pattern_index = match_structure->match_arms[index].pattern_index;
                    return pattern_index < typed_body_->patterns.size() ? &typed_body_->patterns[pattern_index] : nullptr;
                };
                const auto value_at = [&](size_t index) -> ExpressionUse {
                    if (!match_structure) return index < match->arm_count && match->arms ? match->arms[index].value : nullptr;
                    return nullptr;
                };
                const auto body_at = [&](size_t index) -> const ASTStmt* {
                    if (!match_structure) return index < match->arm_count && match->arms ? match->arms[index].body : nullptr;
                    return nullptr;
                };
                const auto is_block_at = [&](size_t index) {
                    return match_structure ? match_structure->match_arms[index].is_block : match->arms[index].is_block;
                };
                auto subject_operand = operand_source(node, 0, sealed_structure);
                if (!subject_operand && !typed_body_) subject_operand = match->subject;
                if (typed_body_ && (!match_structure || !match_arm_count || !subject_operand))
                    return fail("direct CFG match lacks its sealed subject topology");
                const auto subject_type = source_type(subject_operand ? operand_type(node, 0, sealed_structure) : nullptr);
                if (!subject_type || subject_type->nullable || !subject_type->type || !match_arm_count ||
                    (!match_structure && !pattern_at(match_arm_count - 1)))
                    return fail("direct CFG match requires a checked subject and arms");
                const auto* enum_declaration = subject_type->type->kind == TypeKind::TYPE_STRUCT
                    ? subject_type->type->as.structure.enum_declaration : nullptr;
                const bool enum_subject = enum_declaration != nullptr;
                if (enum_subject && (!layouts_ || !layouts_->contains(operand_type(node, 0, sealed_structure))))
                    return fail("direct CFG enum match lacks its checked subject layout");
                const auto* final_source_pattern = pattern_at(match_arm_count - 1);
                const auto* final_sealed_pattern = sealed_pattern_at(match_arm_count - 1);
                const bool final_wildcard = typed_body_
                    ? (final_sealed_pattern && final_sealed_pattern->kind == PATTERN_WILDCARD)
                    : (final_source_pattern && final_source_pattern->kind == PATTERN_WILDCARD);
                if (enum_subject && !final_wildcard) {
                    const auto* declaration = enum_declaration;
                    std::pmr::vector<bool> covered(declaration->variant_count, false, resource_for(memory_));
                    for (size_t i = 0; i < match_arm_count; ++i) {
                        const auto* pattern = pattern_at(i);
                        const auto* sealed_pattern = sealed_pattern_at(i);
                        const auto* variant = typed_body_ ? (sealed_pattern ? sealed_pattern->variant : nullptr) :
                            (pattern ? pattern->checked_variant : nullptr);
                        const bool is_type_pattern = typed_body_ ?
                            (!sealed_pattern || sealed_pattern->variant_is_type_pattern) :
                            (pattern && pattern->as.variant.is_type_pattern);
                        if ((!typed_body_ && !pattern) || (typed_body_ && !sealed_pattern) ||
                            (typed_body_ ? sealed_pattern->kind : pattern->kind) != PATTERN_VARIANT || is_type_pattern ||
                            !variant || !same_enum_decl(variant->enum_decl, declaration) || !variant->enum_variant ||
                            variant->enum_discriminant >= covered.size() || covered[variant->enum_discriminant])
                            return fail("direct CFG exhaustive match lacks unique checked alternatives");
                        covered[variant->enum_discriminant] = true;
                    }
                    if (std::find(covered.begin(), covered.end(), false) != covered.end())
                        return fail("direct CFG match does not cover every checked enum alternative");
                }
                const auto subject = lower_operand(node, 0, depth + 1); if (!subject) return std::nullopt;
                const auto layout = enum_subject ? layouts_->at(operand_type(node, 0, sealed_structure)) : 0;
                const auto subject_array_layout = subject_type->type->kind == TypeKind::TYPE_ARRAY && layouts_ &&
                    layouts_->contains(operand_type(node, 0, sealed_structure))
                    ? layouts_->at(operand_type(node, 0, sealed_structure)) : 0;
                const auto outer_locals = decltype(locals_)(locals_, resource_for(memory_));
                std::pmr::vector<VjCppScalarCfgPhiInput> exits(resource_for(memory_));
                std::optional<uint32_t> merge;
                for (size_t i = 0; i < match_arm_count; ++i) {
                    const auto* pattern = pattern_at(i);
                    const auto* sealed_pattern = sealed_pattern_at(i);
                    if (typed_body_ && !sealed_pattern) {
                        fail("direct CFG match arm lacks its sealed pattern"); return std::nullopt;
                    }
                    const auto* arm_pattern_type = typed_body_
                        ? (sealed_pattern ? sealed_pattern->type : nullptr) : pattern_type(pattern);
                    if ((!typed_body_ && !pattern) || !arm_pattern_type ||
                        !same_checked_type(arm_pattern_type, operand_type(node, 0, sealed_structure)))
                        return fail("direct CFG match pattern lacks its checked subject identity");
                    std::optional<uint32_t> next;
                    std::optional<uint32_t> tag;
                    const auto pattern_kind = typed_body_ ? sealed_pattern->kind : pattern->kind;
                    if (pattern_kind == PATTERN_VARIANT) {
                        if (!enum_subject)
                            return fail("direct CFG variant pattern requires an enum subject");
                        const auto* variant = typed_body_ ? (sealed_pattern ? sealed_pattern->variant : nullptr) :
                            pattern->checked_variant;
                        const bool is_type_pattern = typed_body_ ?
                            (!sealed_pattern || sealed_pattern->variant_is_type_pattern) : pattern->as.variant.is_type_pattern;
                        if (is_type_pattern || !variant || !variant->enum_variant ||
                            !same_enum_decl(variant->enum_decl, subject_type->type->as.structure.enum_declaration) ||
                            variant->enum_discriminant > INT64_MAX)
                            return fail("direct CFG match variant lacks its checked enum identity");
                        VjCppScalarCfgInstruction discriminant{};
                        discriminant.opcode = VJ_CPP_OPCODE_INT_CONSTANT; discriminant.result_type = VJ_CPP_SCALAR_INT;
                        discriminant.immediate = static_cast<int64_t>(variant->enum_discriminant);
                        tag = emit(discriminant); if (!tag) return std::nullopt;
                        const uint32_t arguments[]{*subject, *tag};
                        if (final_wildcard || i + 1 != match_arm_count) {
                            const auto condition = aggregate_call(static_cast<uint32_t>(VariantOperation::Is), layout,
                                VJ_CPP_SCALAR_BOOL, arguments, variant_runtime_module); if (!condition) return std::nullopt;
                            const auto selected = new_block(); next = new_block(); if (!selected || !next) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, *condition, *selected, *next,
                                VJ_CPP_SCALAR_VOID, 0};
                            active_ = *selected;
                        }
                        if (typed_body_) {
                            const auto* inner_fact = sealed_pattern && sealed_pattern->variant_inner_index != UINT32_MAX &&
                                sealed_pattern->variant_inner_index < typed_body_->patterns.size()
                                ? &typed_body_->patterns[sealed_pattern->variant_inner_index] : nullptr;
                            if (sealed_pattern && sealed_pattern->variant_inner_index != UINT32_MAX && !inner_fact) {
                                fail("direct CFG match variant payload lacks its sealed pattern"); return std::nullopt;
                            }
                            if (inner_fact && inner_fact->kind != PATTERN_WILDCARD &&
                                !bind_variant_payload(*inner_fact, operand_type(node, 0, sealed_structure), variant, arguments,
                                    next.value_or(UINT32_MAX)))
                                return std::nullopt;
                        } else {
                            const auto* inner = pattern->as.variant.inner;
                            if (inner && inner->kind != PATTERN_WILDCARD &&
                                !bind_variant_payload(*inner, operand_type(node, 0, sealed_structure), variant, arguments))
                                return std::nullopt;
                        }
                    } else if (pattern_kind == PATTERN_LITERAL && !enum_subject) {
                        const auto literal_index = typed_body_ ? sealed_pattern->literal_expression_index : UINT32_MAX;
                        const auto literal_type = typed_body_ ? (literal_index == UINT32_MAX ? nullptr
                            : sealed_expression_type(literal_index)) : expression_type(pattern->as.literal.value);
                        const auto literal = typed_body_ ? (literal_index == UINT32_MAX
                            ? std::optional<std::uint32_t>{} : sealed_expression(literal_index, depth + 1))
                            : expression(pattern->as.literal.value, depth + 1);
                        const auto scalar = value_type(operand_type(node, 0, sealed_structure));
                        if (!literal || !literal_type || !same_checked_type(literal_type,
                                operand_type(node, 0, sealed_structure)) || !scalar)
                            return fail("direct CFG literal match lacks a checked scalar pattern value");
                        std::optional<std::uint32_t> condition;
                        if (*scalar == VJ_CPP_SCALAR_INT || *scalar == VJ_CPP_SCALAR_BOOL ||
                            *scalar == VJ_CPP_SCALAR_FLOAT) {
                            VjCppScalarCfgInstruction equal{};
                            equal.opcode = *scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                *scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL : VJ_CPP_OPCODE_EQUAL_FLOAT;
                            equal.result_type = VJ_CPP_SCALAR_BOOL;
                            equal.left = *subject;
                            equal.right = *literal;
                            condition = emit(equal);
                        } else if (*scalar == VJ_CPP_SCALAR_STRING) {
                            const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
                            if (!contract) return fail("direct CFG string match lacks its equality contract");
                            const std::uint32_t arguments[]{*subject, *literal};
                            condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                arguments, contract->module);
                        } else return fail("direct CFG literal match scalar representation is unsupported");
                        if (!condition) return std::nullopt;
                        const auto selected = new_block();
                        next = new_block();
                        if (!selected || !next) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                            *condition, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *selected;
                    } else if (pattern_kind == PATTERN_RANGE && !enum_subject) {
                        const auto start_index = typed_body_ ? sealed_pattern->range_start_expression_index : UINT32_MAX;
                        const auto end_index = typed_body_ ? sealed_pattern->range_end_expression_index : UINT32_MAX;
                        const auto* start_type = typed_body_ ? (start_index == UINT32_MAX ? nullptr
                            : sealed_expression_type(start_index)) : expression_type(pattern->as.range.start);
                        const auto* end_type = typed_body_ ? (end_index == UINT32_MAX ? nullptr
                            : sealed_expression_type(end_index)) : expression_type(pattern->as.range.end);
                        const auto start = typed_body_ ? (start_index == UINT32_MAX ? std::optional<std::uint32_t>{}
                            : sealed_expression(start_index, depth + 1)) : expression(pattern->as.range.start, depth + 1);
                        const auto end = typed_body_ ? (end_index == UINT32_MAX ? std::optional<std::uint32_t>{}
                            : sealed_expression(end_index, depth + 1)) : expression(pattern->as.range.end, depth + 1);
                        const auto scalar = value_type(operand_type(node, 0, sealed_structure));
                        const bool inclusive = typed_body_ ? sealed_pattern->range_inclusive : pattern->as.range.inclusive;
                        if (!start || !end || !start_type || !end_type || !scalar ||
                            (*scalar != VJ_CPP_SCALAR_INT && *scalar != VJ_CPP_SCALAR_FLOAT) ||
                            !same_checked_type(start_type, operand_type(node, 0, sealed_structure)) ||
                            !same_checked_type(end_type, operand_type(node, 0, sealed_structure)))
                            return fail("direct CFG range match lacks checked numeric bounds");
                        VjCppScalarCfgInstruction below_start{};
                        below_start.opcode = *scalar == VJ_CPP_SCALAR_INT
                            ? VJ_CPP_OPCODE_LESS_THAN_INT : VJ_CPP_OPCODE_LESS_THAN_FLOAT;
                        below_start.result_type = VJ_CPP_SCALAR_BOOL;
                        below_start.left = *subject;
                        below_start.right = *start;
                        const auto below = emit(below_start);
                        const auto lower_ok = new_block();
                        next = new_block();
                        if (!below || !lower_ok || !next) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                            *below, *next, *lower_ok, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *lower_ok;
                        VjCppScalarCfgInstruction upper{};
                        upper.opcode = *scalar == VJ_CPP_SCALAR_INT
                            ? VJ_CPP_OPCODE_LESS_THAN_INT : VJ_CPP_OPCODE_LESS_THAN_FLOAT;
                        upper.result_type = VJ_CPP_SCALAR_BOOL;
                        upper.left = inclusive ? *end : *subject;
                        upper.right = inclusive ? *subject : *end;
                        auto within_upper = emit(upper);
                        if (within_upper && inclusive) {
                            VjCppScalarCfgInstruction negate{};
                            negate.opcode = VJ_CPP_OPCODE_NOT_BOOL;
                            negate.result_type = VJ_CPP_SCALAR_BOOL;
                            negate.left = *within_upper;
                            within_upper = emit(negate);
                        }
                        const auto selected = new_block();
                        if (!within_upper || !selected) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                            *within_upper, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *selected;
                    } else if (pattern_kind == PATTERN_GUARD && typed_body_) {
                        if (sealed_pattern->alternative_pattern_indices.size() != 1 ||
                            sealed_pattern->guard_condition_expression_index == UINT32_MAX)
                            return fail("direct CFG guard pattern lacks its checked inner pattern or condition");
                        const auto inner_id = sealed_pattern->alternative_pattern_indices.front();
                        if (inner_id >= typed_body_->patterns.size())
                            return fail("direct CFG guard inner pattern is outside its sealed body");
                        const auto& inner = typed_body_->patterns[inner_id];
                        next = new_block();
                        if (!next) return std::nullopt;
                        const auto bind_value = [&](const Symbol* binding, const Type* binding_type,
                                                    std::uint32_t value) -> bool {
                            const auto scalar = value_type(binding_type);
                            if (!binding || !scalar || *scalar == VJ_CPP_SCALAR_VOID ||
                                !same_checked_type(binding->type, binding_type)) {
                                fail("direct CFG guarded pattern binding lacks its checked local identity");
                                return false;
                            }
                            auto slot = locals_.find(binding);
                            if (slot == locals_.end()) {
                                if (next_local_ == UINT32_MAX) {
                                    fail("direct CFG guarded pattern locals exceed slot limits");
                                    return false;
                                }
                                slot = locals_.emplace(binding, next_local_++).first;
                            }
                            store(slot->second, *scalar, value);
                            return true;
                        };
                        if (enum_subject) {
                            if (inner.kind != PATTERN_VARIANT || !inner.variant ||
                                !inner.variant->enum_variant ||
                                inner.variant_is_type_pattern ||
                                !same_enum_decl(inner.variant->enum_decl,
                                    subject_type->type->as.structure.enum_declaration) ||
                                inner.variant->enum_discriminant > INT64_MAX)
                                return fail("direct CFG enum guard lacks its checked variant identity");
                            VjCppScalarCfgInstruction discriminant{};
                            discriminant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                            discriminant.result_type = VJ_CPP_SCALAR_INT;
                            discriminant.immediate = static_cast<std::int64_t>(
                                inner.variant->enum_discriminant);
                            const auto tag = emit(discriminant);
                            if (!tag) return std::nullopt;
                            const std::uint32_t arguments[]{*subject, *tag};
                            const auto condition = aggregate_call(
                                static_cast<std::uint32_t>(VariantOperation::Is), layout,
                                VJ_CPP_SCALAR_BOOL, arguments, variant_runtime_module);
                            const auto selected = new_block();
                            if (!condition || !selected) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *condition, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *selected;
                            if (inner.variant_inner_index != UINT32_MAX) {
                                if (inner.variant_inner_index >= typed_body_->patterns.size())
                                    return fail("direct CFG enum guard payload is outside its sealed body");
                                const auto& payload = typed_body_->patterns[inner.variant_inner_index];
                                if (payload.kind != PATTERN_WILDCARD &&
                                    !bind_variant_payload(payload, operand_type(node, 0, sealed_structure),
                                        inner.variant, arguments, *next))
                                    return std::nullopt;
                            }
                        } else if (inner.kind == PATTERN_IDENTIFIER) {
                            if (!bind_value(inner.binding, inner.type, *subject)) return std::nullopt;
                        } else if (inner.kind == PATTERN_ARRAY || inner.kind == PATTERN_TUPLE) {
                            if (subject_array_layout == 0 || inner.variant_inner_has_rest)
                                return fail("direct CFG guarded array pattern requires a fixed array subject");
                            const auto element_count = inner.variant_element_indices.size();
                            const std::uint32_t subject_args[]{*subject};
                            const auto length = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Length),
                                subject_array_layout, VJ_CPP_SCALAR_INT, subject_args, array_runtime_module);
                            if (!length) return std::nullopt;
                            VjCppScalarCfgInstruction expected_length{};
                            expected_length.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                            expected_length.result_type = VJ_CPP_SCALAR_INT;
                            expected_length.immediate = static_cast<std::int64_t>(element_count);
                            const auto expected = emit(expected_length);
                            if (!expected) return std::nullopt;
                            VjCppScalarCfgInstruction equal_length{};
                            equal_length.opcode = VJ_CPP_OPCODE_EQUAL_INT;
                            equal_length.result_type = VJ_CPP_SCALAR_BOOL;
                            equal_length.left = *length;
                            equal_length.right = *expected;
                            const auto condition = emit(equal_length);
                            const auto matched_array = new_block();
                            if (!condition || !matched_array) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *condition, *matched_array, *next, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *matched_array;
                            for (std::size_t element_index = 0; element_index < element_count; ++element_index) {
                                const auto child_id = inner.variant_element_indices[element_index];
                                if (child_id >= typed_body_->patterns.size())
                                    return fail("direct CFG guarded array child is outside its sealed body");
                                const auto& child = typed_body_->patterns[child_id];
                                const auto child_scalar = value_type(child.type);
                                if (!child_scalar || *child_scalar == VJ_CPP_SCALAR_VOID)
                                    return fail("direct CFG guarded array child has no scalar representation");
                                VjCppScalarCfgInstruction position{};
                                position.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                                position.result_type = VJ_CPP_SCALAR_INT;
                                position.immediate = static_cast<std::int64_t>(element_index);
                                const auto index = emit(position);
                                if (!index) return std::nullopt;
                                const std::uint32_t read_args[]{*subject, *index};
                                const auto value = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Read),
                                    subject_array_layout, *child_scalar, read_args, array_runtime_module);
                                if (!value) return std::nullopt;
                                if (child.kind == PATTERN_WILDCARD) continue;
                                if (child.kind == PATTERN_IDENTIFIER) {
                                    if (!bind_value(child.binding, child.type, *value)) return std::nullopt;
                                    continue;
                                }
                                if (child.kind != PATTERN_LITERAL || child.literal_expression_index == UINT32_MAX)
                                    return fail("direct CFG guarded array child pattern is unsupported");
                                const auto literal = sealed_expression(child.literal_expression_index, depth + 1);
                                if (!literal || !same_checked_type(sealed_expression_type(
                                        child.literal_expression_index), child.type))
                                    return fail("direct CFG guarded array literal lacks its checked value");
                                std::optional<std::uint32_t> child_condition;
                                if (*child_scalar == VJ_CPP_SCALAR_INT || *child_scalar == VJ_CPP_SCALAR_BOOL ||
                                    *child_scalar == VJ_CPP_SCALAR_FLOAT) {
                                    VjCppScalarCfgInstruction equal{};
                                    equal.opcode = *child_scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                        *child_scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL :
                                            VJ_CPP_OPCODE_EQUAL_FLOAT;
                                    equal.result_type = VJ_CPP_SCALAR_BOOL;
                                    equal.left = *value;
                                    equal.right = *literal;
                                    child_condition = emit(equal);
                                } else if (*child_scalar == VJ_CPP_SCALAR_STRING) {
                                    const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
                                    if (!contract) return fail("direct CFG guarded string pattern lacks equality contract");
                                    const std::uint32_t arguments[]{*value, *literal};
                                    child_condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                        static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                        arguments, contract->module);
                                } else return fail("direct CFG guarded array literal representation is unsupported");
                                const auto matched_child = new_block();
                                if (!child_condition || !matched_child) return std::nullopt;
                                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                    *child_condition, *matched_child, *next, VJ_CPP_SCALAR_VOID, 0};
                                active_ = *matched_child;
                            }
                        } else if (inner.kind == PATTERN_LITERAL) {
                            if (inner.literal_expression_index == UINT32_MAX)
                                return fail("direct CFG guarded literal lacks its checked value");
                            const auto literal = sealed_expression(
                                inner.literal_expression_index, depth + 1);
                            const auto scalar = value_type(inner.type);
                            if (!literal || !scalar || *scalar == VJ_CPP_SCALAR_VOID ||
                                !same_checked_type(sealed_expression_type(
                                    inner.literal_expression_index), inner.type))
                                return fail("direct CFG guarded literal has an invalid checked type");
                            std::optional<std::uint32_t> matches;
                            if (*scalar == VJ_CPP_SCALAR_INT || *scalar == VJ_CPP_SCALAR_BOOL ||
                                *scalar == VJ_CPP_SCALAR_FLOAT) {
                                VjCppScalarCfgInstruction equal{};
                                equal.opcode = *scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                    *scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL :
                                        VJ_CPP_OPCODE_EQUAL_FLOAT;
                                equal.result_type = VJ_CPP_SCALAR_BOOL;
                                equal.left = *subject;
                                equal.right = *literal;
                                matches = emit(equal);
                            } else if (*scalar == VJ_CPP_SCALAR_STRING) {
                                const auto* contract = vj_compiler_host_contract(
                                    VJCompilerHostIdentity::StringEqual);
                                if (!contract)
                                    return fail("direct CFG guarded string literal lacks equality contract");
                                const std::uint32_t arguments[]{*subject, *literal};
                                matches = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                    static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                    arguments, contract->module);
                            } else return fail("direct CFG guarded literal representation is unsupported");
                            const auto selected = new_block();
                            if (!matches || !selected) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *matches, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *selected;
                        } else if (inner.kind == PATTERN_RANGE) {
                            if (inner.range_start_expression_index == UINT32_MAX ||
                                inner.range_end_expression_index == UINT32_MAX)
                                return fail("direct CFG guarded range lacks checked bounds");
                            const auto start = sealed_expression(
                                inner.range_start_expression_index, depth + 1);
                            const auto end = sealed_expression(
                                inner.range_end_expression_index, depth + 1);
                            const auto scalar = value_type(inner.type);
                            if (!start || !end || !scalar ||
                                (*scalar != VJ_CPP_SCALAR_INT && *scalar != VJ_CPP_SCALAR_FLOAT) ||
                                !same_checked_type(sealed_expression_type(
                                    inner.range_start_expression_index), inner.type) ||
                                !same_checked_type(sealed_expression_type(
                                    inner.range_end_expression_index), inner.type))
                                return fail("direct CFG guarded range has invalid checked bounds");
                            VjCppScalarCfgInstruction below_start{};
                            below_start.opcode = *scalar == VJ_CPP_SCALAR_INT
                                ? VJ_CPP_OPCODE_LESS_THAN_INT : VJ_CPP_OPCODE_LESS_THAN_FLOAT;
                            below_start.result_type = VJ_CPP_SCALAR_BOOL;
                            below_start.left = *subject;
                            below_start.right = *start;
                            const auto below = emit(below_start);
                            const auto lower_ok = new_block();
                            if (!below || !lower_ok) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *below, *next, *lower_ok, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *lower_ok;
                            VjCppScalarCfgInstruction above_end{};
                            above_end.opcode = *scalar == VJ_CPP_SCALAR_INT
                                ? VJ_CPP_OPCODE_LESS_THAN_INT : VJ_CPP_OPCODE_LESS_THAN_FLOAT;
                            above_end.result_type = VJ_CPP_SCALAR_BOOL;
                            above_end.left = inner.range_inclusive ? *end : *subject;
                            above_end.right = inner.range_inclusive ? *subject : *end;
                            auto within_end = emit(above_end);
                            if (within_end && inner.range_inclusive) {
                                VjCppScalarCfgInstruction negate{};
                                negate.opcode = VJ_CPP_OPCODE_NOT_BOOL;
                                negate.result_type = VJ_CPP_SCALAR_BOOL;
                                negate.left = *within_end;
                                within_end = emit(negate);
                            }
                            const auto selected = new_block();
                            if (!within_end || !selected) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *within_end, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *selected;
                        } else return fail("direct CFG guard inner pattern form is not implemented");
                        const auto condition = sealed_expression(
                            sealed_pattern->guard_condition_expression_index, depth + 1);
                        const auto condition_type = value_type(sealed_expression_type(
                            sealed_pattern->guard_condition_expression_index));
                        if (!condition || !condition_type || *condition_type != VJ_CPP_SCALAR_BOOL)
                            return fail("direct CFG guard condition is not a checked bool expression");
                        const auto selected = new_block();
                        if (!selected) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                            *condition, *selected, *next, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *selected;
                    } else if (pattern_kind == PATTERN_OR && enum_subject && typed_body_) {
                        if (sealed_pattern->alternative_pattern_indices.empty())
                            return fail("direct CFG enum OR pattern has no checked alternatives");
                        const auto joined = new_block();
                        next = new_block();
                        if (!joined || !next) return std::nullopt;
                        auto alternative_block = active_;
                        for (std::size_t alternative_index = 0;
                             alternative_index < sealed_pattern->alternative_pattern_indices.size();
                             ++alternative_index) {
                            const auto child_id = sealed_pattern->alternative_pattern_indices[alternative_index];
                            if (child_id >= typed_body_->patterns.size())
                                return fail("direct CFG enum OR alternative is outside its sealed body");
                            const auto& alternative = typed_body_->patterns[child_id];
                            if (alternative.kind != PATTERN_VARIANT || !alternative.variant ||
                                alternative.variant_is_type_pattern || !alternative.variant->enum_variant ||
                                !same_enum_decl(alternative.variant->enum_decl,
                                    subject_type->type->as.structure.enum_declaration))
                                return fail("direct CFG enum OR alternative lacks a checked variant");
                            const std::optional<std::uint32_t> failed = alternative_index + 1 ==
                                sealed_pattern->alternative_pattern_indices.size()
                                ? next : new_block();
                            const auto matched = new_block();
                            if (!failed || !matched) return std::nullopt;
                            active_ = alternative_block;
                            VjCppScalarCfgInstruction tag_value{};
                            tag_value.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                            tag_value.result_type = VJ_CPP_SCALAR_INT;
                            tag_value.immediate = static_cast<std::int64_t>(alternative.variant->enum_discriminant);
                            const auto tag_id = emit(tag_value);
                            if (!tag_id) return std::nullopt;
                            const std::uint32_t check_args[]{*subject, *tag_id};
                            const auto condition = aggregate_call(
                                static_cast<std::uint32_t>(VariantOperation::Is), layout,
                                VJ_CPP_SCALAR_BOOL, check_args, variant_runtime_module);
                            if (!condition) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *condition, *matched, *failed, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *matched;
                            if (alternative.variant_inner_index != UINT32_MAX) {
                                if (alternative.variant_inner_index >= typed_body_->patterns.size())
                                    return fail("direct CFG enum OR payload is outside its sealed body");
                                const auto& payload = typed_body_->patterns[alternative.variant_inner_index];
                                if (payload.kind != PATTERN_WILDCARD &&
                                    !bind_variant_payload(payload, operand_type(node, 0, sealed_structure),
                                        alternative.variant, check_args, *failed))
                                    return std::nullopt;
                            }
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_BRANCH, 0, *joined, 0,
                                VJ_CPP_SCALAR_VOID, 0};
                            alternative_block = *failed;
                        }
                        active_ = *joined;
                    } else if (pattern_kind == PATTERN_OR && !enum_subject && typed_body_) {
                        if (sealed_pattern->alternative_pattern_indices.empty())
                            return fail("direct CFG OR pattern has no checked alternatives");
                        const auto scalar = value_type(operand_type(node, 0, sealed_structure));
                        if (!scalar) return fail("direct CFG OR pattern subject has no scalar representation");
                        const auto selected = new_block();
                        next = new_block();
                        if (!selected || !next) return std::nullopt;
                        auto alternative_block = active_;
                        std::pmr::vector<std::pair<const Symbol*, std::uint32_t>> alternative_bindings(
                            resource_for(memory_));
                        for (std::size_t alternative_index = 0;
                             alternative_index < sealed_pattern->alternative_pattern_indices.size();
                             ++alternative_index) {
                            const auto child_id = sealed_pattern->alternative_pattern_indices[alternative_index];
                            if (child_id >= typed_body_->patterns.size())
                                return fail("direct CFG OR alternative is outside its sealed body");
                            const auto& alternative = typed_body_->patterns[child_id];
                            const bool final_alternative = alternative_index + 1 ==
                                sealed_pattern->alternative_pattern_indices.size();
                            const auto failed = final_alternative ? next : new_block();
                            if (!failed) return std::nullopt;
                            active_ = alternative_block;
                            if (alternative.kind == PATTERN_ARRAY || alternative.kind == PATTERN_TUPLE) {
                                if (subject_array_layout == 0 || alternative.variant_inner_has_rest)
                                    return fail("direct CFG OR array alternative requires a fixed array subject");
                                const auto element_count = alternative.variant_element_indices.size();
                                const std::uint32_t subject_args[]{*subject};
                                const auto length = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Length),
                                    subject_array_layout, VJ_CPP_SCALAR_INT, subject_args, array_runtime_module);
                                if (!length) return std::nullopt;
                                VjCppScalarCfgInstruction expected_length{};
                                expected_length.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                                expected_length.result_type = VJ_CPP_SCALAR_INT;
                                expected_length.immediate = static_cast<std::int64_t>(element_count);
                                const auto expected = emit(expected_length);
                                if (!expected) return std::nullopt;
                                VjCppScalarCfgInstruction same_length{};
                                same_length.opcode = VJ_CPP_OPCODE_EQUAL_INT;
                                same_length.result_type = VJ_CPP_SCALAR_BOOL;
                                same_length.left = *length;
                                same_length.right = *expected;
                                const auto length_condition = emit(same_length);
                                const auto matched_array = new_block();
                                if (!length_condition || !matched_array) return std::nullopt;
                                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                    *length_condition, *matched_array, *failed, VJ_CPP_SCALAR_VOID, 0};
                                active_ = *matched_array;
                                for (std::size_t element_index = 0; element_index < element_count; ++element_index) {
                                    const auto pattern_id = alternative.variant_element_indices[element_index];
                                    if (pattern_id >= typed_body_->patterns.size())
                                        return fail("direct CFG OR array child is outside its sealed body");
                                    const auto& child = typed_body_->patterns[pattern_id];
                                    const auto child_scalar = value_type(child.type);
                                    if (!child_scalar || *child_scalar == VJ_CPP_SCALAR_VOID)
                                        return fail("direct CFG OR array child has no scalar representation");
                                    VjCppScalarCfgInstruction index_value{};
                                    index_value.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                                    index_value.result_type = VJ_CPP_SCALAR_INT;
                                    index_value.immediate = static_cast<std::int64_t>(element_index);
                                    const auto index = emit(index_value);
                                    if (!index) return std::nullopt;
                                    const std::uint32_t read_args[]{*subject, *index};
                                    const auto value = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Read),
                                        subject_array_layout, *child_scalar, read_args, array_runtime_module);
                                    if (!value) return std::nullopt;
                                    if (child.kind == PATTERN_WILDCARD) continue;
                                    if (child.kind == PATTERN_IDENTIFIER) {
                                        if (!child.binding || !same_checked_type(child.binding->type, child.type))
                                            return fail("direct CFG OR array binding lacks its checked identity");
                                        std::optional<std::uint32_t> binding_slot;
                                        for (const auto& [existing, slot] : alternative_bindings) {
                                            if (existing == child.binding ||
                                                (existing && existing->name && child.binding->name &&
                                                 std::strcmp(existing->name, child.binding->name) == 0)) {
                                                binding_slot = slot;
                                                break;
                                            }
                                        }
                                        if (!binding_slot) {
                                            if (next_local_ == UINT32_MAX)
                                                return fail("direct CFG OR array locals exceed slot limits");
                                            binding_slot = next_local_++;
                                            alternative_bindings.emplace_back(child.binding, *binding_slot);
                                        }
                                        locals_.insert_or_assign(child.binding, *binding_slot);
                                        store(*binding_slot, *child_scalar, *value);
                                        continue;
                                    }
                                    if (child.kind != PATTERN_LITERAL || child.literal_expression_index == UINT32_MAX)
                                        return fail("direct CFG OR array child pattern is unsupported");
                                    const auto literal = sealed_expression(child.literal_expression_index, depth + 1);
                                    if (!literal || !same_checked_type(sealed_expression_type(
                                            child.literal_expression_index), child.type))
                                        return fail("direct CFG OR array literal lacks its checked value");
                                    std::optional<std::uint32_t> condition;
                                    if (*child_scalar == VJ_CPP_SCALAR_INT || *child_scalar == VJ_CPP_SCALAR_BOOL ||
                                        *child_scalar == VJ_CPP_SCALAR_FLOAT) {
                                        VjCppScalarCfgInstruction equal{};
                                        equal.opcode = *child_scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                            *child_scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL :
                                                VJ_CPP_OPCODE_EQUAL_FLOAT;
                                        equal.result_type = VJ_CPP_SCALAR_BOOL;
                                        equal.left = *value;
                                        equal.right = *literal;
                                        condition = emit(equal);
                                    } else if (*child_scalar == VJ_CPP_SCALAR_STRING) {
                                        const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
                                        if (!contract) return fail("direct CFG OR string pattern lacks equality contract");
                                        const std::uint32_t arguments[]{*value, *literal};
                                        condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                            static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                            arguments, contract->module);
                                    } else return fail("direct CFG OR array literal representation is unsupported");
                                    if (!condition) return std::nullopt;
                                    const auto matched_child = new_block();
                                    if (!matched_child) return std::nullopt;
                                    blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                        *condition, *matched_child, *failed, VJ_CPP_SCALAR_VOID, 0};
                                    active_ = *matched_child;
                                }
                                jump(active_, *selected);
                                alternative_block = *failed;
                                continue;
                            }
                            if (alternative.kind != PATTERN_LITERAL ||
                                alternative.literal_expression_index == UINT32_MAX)
                                return fail("direct CFG scalar OR pattern requires literal alternatives");
                            active_ = alternative_block;
                            const auto literal = sealed_expression(alternative.literal_expression_index, depth + 1);
                            if (!literal || !same_checked_type(sealed_expression_type(
                                    alternative.literal_expression_index), operand_type(node, 0, sealed_structure)))
                                return fail("direct CFG OR literal lacks the subject's checked type");
                            std::optional<std::uint32_t> condition;
                            if (*scalar == VJ_CPP_SCALAR_INT || *scalar == VJ_CPP_SCALAR_BOOL ||
                                *scalar == VJ_CPP_SCALAR_FLOAT) {
                                VjCppScalarCfgInstruction equal{};
                                equal.opcode = *scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                    *scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL : VJ_CPP_OPCODE_EQUAL_FLOAT;
                                equal.result_type = VJ_CPP_SCALAR_BOOL;
                                equal.left = *subject;
                                equal.right = *literal;
                                condition = emit(equal);
                            } else if (*scalar == VJ_CPP_SCALAR_STRING) {
                                const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
                                if (!contract) return fail("direct CFG string OR pattern lacks equality contract");
                                const std::uint32_t arguments[]{*subject, *literal};
                                condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                    static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                    arguments, contract->module);
                            } else return fail("direct CFG OR pattern representation is unsupported");
                            if (!condition) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *condition, *selected, *failed, VJ_CPP_SCALAR_VOID, 0};
                            alternative_block = *failed;
                        }
                        active_ = *selected;
                    } else if (pattern_kind == PATTERN_STRUCT && !enum_subject &&
                        subject_type->type->kind == TypeKind::TYPE_STRUCT) {
                        const auto* record_type = operand_type(node, 0, sealed_structure);
                        if (!typed_body_ || !sealed_pattern || !layouts_ || !layouts_->contains(record_type) ||
                            sealed_pattern->variant_field_names.size() != sealed_pattern->variant_field_pattern_indices.size())
                            return fail("direct CFG record match lacks its checked fields");
                        const auto& record = subject_type->type->as.structure;
                        if (record.field_count && !record.fields)
                            return fail("direct CFG record match lacks its declaration");
                        next = new_block();
                        if (!next) return std::nullopt;
                        for (std::size_t field_index = 0; field_index < sealed_pattern->variant_field_names.size(); ++field_index) {
                            const auto found = std::find_if(record.fields, record.fields + record.field_count,
                                [&](const TypeField& field) {
                                    return field.name && std::string_view(field.name, field.name_length) ==
                                        sealed_pattern->variant_field_names[field_index];
                                });
                            const auto child_index = sealed_pattern->variant_field_pattern_indices[field_index];
                            if (found == record.fields + record.field_count || child_index >= typed_body_->patterns.size())
                                return fail("direct CFG record match field is invalid");
                            const auto& child = typed_body_->patterns[child_index];
                            const auto field_type = value_type(child.type);
                            if (!field_type || *field_type == VJ_CPP_SCALAR_VOID)
                                return fail("direct CFG record match field type is unsupported");
                            VjCppScalarCfgInstruction position{};
                            position.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                            position.result_type = VJ_CPP_SCALAR_INT;
                            position.immediate = static_cast<std::int64_t>(found - record.fields);
                            const auto field = emit(position);
                            if (!field) return std::nullopt;
                            const std::uint32_t arguments[]{*subject, *field};
                            const auto value = publish_checked_root(aggregate_call(
                                static_cast<std::uint32_t>(RecordOperation::Read), layouts_->at(record_type),
                                *field_type, arguments), child.type);
                            if (!value) return std::nullopt;
                            if (child.kind == PATTERN_LITERAL) {
                                if (!match_payload_literal(child, child.type, *value, *next)) return std::nullopt;
                            } else if (!bind_payload_identifier(child, child.type, *value)) return std::nullopt;
                        }
                    } else if ((pattern_kind == PATTERN_ARRAY || pattern_kind == PATTERN_TUPLE) &&
                        !enum_subject && subject_array_layout != 0) {
                        const auto elements = typed_body_ ? sealed_pattern->variant_element_indices.size()
                            : pattern->as.array.element_count;
                        const bool has_rest = typed_body_ ? sealed_pattern->variant_inner_has_rest
                            : pattern->as.array.rest != nullptr;
                        if ((!typed_body_ && elements && !pattern->as.array.elements) ||
                            (has_rest && (!typed_body_ || sealed_pattern->variant_inner_index >= typed_body_->patterns.size())))
                            return fail("direct CFG array match lacks its checked pattern");
                        const std::uint32_t subject_args[]{*subject};
                        const auto length = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Length),
                            subject_array_layout, VJ_CPP_SCALAR_INT, subject_args, array_runtime_module);
                        if (!length) return std::nullopt;
                        VjCppScalarCfgInstruction count{};
                        count.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                        count.result_type = VJ_CPP_SCALAR_INT;
                        count.immediate = static_cast<std::int64_t>(elements);
                        const auto expected_length = emit(count);
                        if (!expected_length) return std::nullopt;
                        VjCppScalarCfgInstruction equal_length{};
                        equal_length.opcode = has_rest ? VJ_CPP_OPCODE_LESS_THAN_INT : VJ_CPP_OPCODE_EQUAL_INT;
                        equal_length.result_type = VJ_CPP_SCALAR_BOOL;
                        equal_length.left = *length;
                        equal_length.right = *expected_length;
                        const auto length_matches = emit(equal_length);
                        const auto selected = new_block();
                        next = new_block();
                        if (!length_matches || !selected || !next) return std::nullopt;
                        blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                            *length_matches, has_rest ? *next : *selected, has_rest ? *selected : *next, VJ_CPP_SCALAR_VOID, 0};
                        active_ = *selected;
                        for (std::size_t element_index = 0; element_index < elements; ++element_index) {
                            const CheckedTypedBody::Pattern* child_pattern = nullptr;
                            const ASTPattern* source_child = nullptr;
                            if (typed_body_) {
                                const auto child_id = sealed_pattern->variant_element_indices[element_index];
                                if (child_id >= typed_body_->patterns.size())
                                    return fail("direct CFG array match child is outside its sealed patterns");
                                child_pattern = &typed_body_->patterns[child_id];
                            } else source_child = pattern->as.array.elements[element_index];
                            VjCppScalarCfgInstruction position{};
                            position.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
                            position.result_type = VJ_CPP_SCALAR_INT;
                            position.immediate = static_cast<std::int64_t>(element_index);
                            const auto index_value = emit(position);
                            if (!index_value) return std::nullopt;
                            const std::uint32_t read_args[]{*subject, *index_value};
                            const auto child_type = typed_body_ ? child_pattern->type : source_child->checked_type;
                            const auto child_scalar = value_type(child_type);
                            if (!child_scalar || *child_scalar == VJ_CPP_SCALAR_VOID)
                                return fail("direct CFG array match child has no scalar representation");
                            const auto child_value = aggregate_call(static_cast<std::uint32_t>(ArrayOperation::Read),
                                subject_array_layout, *child_scalar, read_args, array_runtime_module);
                            if (!child_value) return std::nullopt;
                            const auto child_kind = typed_body_ ? child_pattern->kind : source_child->kind;
                            if (child_kind == PATTERN_WILDCARD) continue;
                            if (child_kind == PATTERN_IDENTIFIER) {
                                const auto* binding = typed_body_ ? child_pattern->binding : source_child->checked_binding;
                                if (!binding || locals_.contains(binding) || !same_checked_type(binding->type, child_type))
                                    return fail("direct CFG array match binding lacks its checked local identity");
                                const auto slot = next_local_++;
                                locals_.emplace(binding, slot);
                                store(slot, *child_scalar, *child_value);
                                continue;
                            }
                            if (child_kind != PATTERN_LITERAL)
                                return fail("direct CFG nested array match pattern form is not implemented");
                            const auto literal_index = typed_body_ ? child_pattern->literal_expression_index : UINT32_MAX;
                            const auto literal_type = typed_body_ ? (literal_index == UINT32_MAX ? nullptr
                                : sealed_expression_type(literal_index)) : expression_type(source_child->as.literal.value);
                            const auto literal = typed_body_ ? (literal_index == UINT32_MAX
                                ? std::optional<std::uint32_t>{} : sealed_expression(literal_index, depth + 1))
                                : expression(source_child->as.literal.value, depth + 1);
                            if (!literal || !literal_type || !same_checked_type(literal_type, child_type))
                                return fail("direct CFG nested array literal lacks its checked value");
                            std::optional<std::uint32_t> condition;
                            if (*child_scalar == VJ_CPP_SCALAR_INT || *child_scalar == VJ_CPP_SCALAR_BOOL ||
                                *child_scalar == VJ_CPP_SCALAR_FLOAT) {
                                VjCppScalarCfgInstruction equal{};
                                equal.opcode = *child_scalar == VJ_CPP_SCALAR_INT ? VJ_CPP_OPCODE_EQUAL_INT :
                                    *child_scalar == VJ_CPP_SCALAR_BOOL ? VJ_CPP_OPCODE_EQUAL_BOOL : VJ_CPP_OPCODE_EQUAL_FLOAT;
                                equal.result_type = VJ_CPP_SCALAR_BOOL;
                                equal.left = *child_value;
                                equal.right = *literal;
                                condition = emit(equal);
                            } else if (*child_scalar == VJ_CPP_SCALAR_STRING) {
                                const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::StringEqual);
                                if (!contract) return fail("direct CFG nested string match lacks its equality contract");
                                const std::uint32_t arguments[]{*child_value, *literal};
                                condition = aggregate_call(static_cast<std::uint32_t>(contract->identity),
                                    static_cast<std::uint32_t>(contract->result), VJ_CPP_SCALAR_BOOL,
                                    arguments, contract->module);
                            } else return fail("direct CFG nested literal match representation is unsupported");
                            if (!condition) return std::nullopt;
                            const auto matched = new_block();
                            if (!matched) return std::nullopt;
                            blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                                *condition, *matched, *next, VJ_CPP_SCALAR_VOID, 0};
                            active_ = *matched;
                        }
                        if (has_rest) {
                            const auto& rest = typed_body_->patterns[sealed_pattern->variant_inner_index];
                            if (rest.kind != PATTERN_WILDCARD) {
                                const auto tail = copy_array_tail(operand_type(node, 0, sealed_structure),
                                    subject_type->type->as.array.element_type, subject_array_layout, *subject, elements);
                                if (!tail || !bind_destructuring_pattern(sealed_pattern->variant_inner_index,
                                    rest.type, *tail, true)) return std::nullopt;
                            }
                        }
                    } else if (pattern_kind != PATTERN_WILDCARD || i + 1 != match_arm_count)
                        return fail("direct CFG match pattern form is not implemented");
                    terminated_ = false;
                    std::optional<uint32_t> arm_value;
                    if (is_block_at(i)) {
                        const auto* body = body_at(i);
                        const auto body_id = match_structure && i < match_structure->match_arms.size()
                            ? std::optional<std::size_t>(match_structure->match_arms[i].body_index)
                            : std::nullopt;
                        if ((!body && !body_id) || !statement(body, depth + 1, body_id)) return std::nullopt;
                        if (!terminated_ && *type != VJ_CPP_SCALAR_VOID)
                            return fail("direct CFG value match block has no checked value");
                    } else {
                        const auto arm_operand = value_at(i);
                        const auto value_index = match_structure
                            ? match_structure->match_arms[i].value_index : UINT32_MAX;
                        if (typed_body_ && value_index == UINT32_MAX)
                            return fail("direct CFG match arm result lacks a sealed expression identity");
                        const auto* arm_type = typed_body_ ? sealed_expression_type(value_index)
                            : (arm_operand ? expression_type(arm_operand) : nullptr);
                        if ((!typed_body_ && !arm_operand) || !arm_type || !same_checked_type(arm_type, current_input_type))
                            return fail("direct CFG match arm result has a mismatched checked type");
                        arm_value = typed_body_
                            ? sealed_expression(value_index, depth + 1)
                            : expression(arm_operand, depth + 1);
                        if (!arm_value) return std::nullopt;
                    }
                    if (!terminated_) {
                        if (!merge) merge = new_block(); if (!merge) return std::nullopt;
                        if (*type != VJ_CPP_SCALAR_VOID) exits.push_back({active_, *arm_value});
                        jump(active_, *merge);
                    }
                    locals_ = outer_locals;
                    if (next) { active_ = *next; terminated_ = false; }
                }
                if (!merge) { terminated_ = true; return UINT32_MAX; }
                active_ = *merge; terminated_ = false;
                if (*type == VJ_CPP_SCALAR_VOID) return UINT32_MAX;
                if (exits.size() > UINT32_MAX - tables_.phi_inputs.size())
                    return fail("direct CFG match phi inputs exceed ABI limits");
                instruction.opcode = VJ_CPP_OPCODE_PHI;
                instruction.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
                instruction.phi_input_count = static_cast<uint32_t>(exits.size());
                tables_.phi_inputs.insert(tables_.phi_inputs.end(), exits.begin(), exits.end());
                return join_defaults(instruction);
            }
            case EXPR_TERNARY: {
                const ASTTernaryExpr* conditional = typed_body_ ? nullptr : &node->as.ternary;
                auto condition_operand = operand_source(node, 0, sealed_structure);
                auto then_operand = operand_source(node, 1, sealed_structure);
                auto else_operand = typed_operand(node, 2);
                if (!condition_operand && !typed_body_) condition_operand = conditional->condition;
                if (!then_operand && !typed_body_) then_operand = conditional->then_expr;
                if (!else_operand && !typed_body_) else_operand = conditional->else_expr;
                if (typed_body_ && (!condition_operand || !then_operand || !else_operand))
                    return fail("direct CFG conditional lacks its sealed operand topology");
                if (*type == VJ_CPP_SCALAR_VOID || !condition_operand || !then_operand || !else_operand ||
                    scalar(operand_type(node, 0, sealed_structure)) != VJ_CPP_SCALAR_BOOL ||
                    !same_checked_type(operand_type(node, 1, sealed_structure), current_input_type) ||
                    !same_checked_type(operand_type(node, 2, sealed_structure), current_input_type))
                    return fail("direct CFG conditional lacks matching checked types");
                const auto condition = lower_operand(node, 0, depth + 1);
                if (!condition) return std::nullopt;
                if (blocks_.size() > UINT32_MAX - 3 || tables_.phi_inputs.size() > UINT32_MAX - 2)
                    return fail("direct CFG conditional tables exceed ABI limits");
                const auto first = static_cast<uint32_t>(blocks_.size());
                for (int i = 0; i < 3; ++i) blocks_.emplace_back(memory_);
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,
                    *condition, first, first + 1, VJ_CPP_SCALAR_VOID, 0};
                active_ = first;
                const auto then_value = lower_operand(node, 1, depth + 1);
                if (!then_value) return std::nullopt;
                const auto then_exit = active_;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_BRANCH, 0, first + 2, 0, VJ_CPP_SCALAR_VOID, 0};
                active_ = first + 1;
                const auto else_value = lower_operand(node, 2, depth + 1);
                if (!else_value) return std::nullopt;
                const auto else_exit = active_;
                blocks_[active_].terminator = {VJ_CPP_TERMINATOR_BRANCH, 0, first + 2, 0, VJ_CPP_SCALAR_VOID, 0};
                active_ = first + 2;
                instruction.opcode = VJ_CPP_OPCODE_PHI;
                if (tables_.phi_inputs.size() > UINT32_MAX - 2)
                    return fail("direct CFG phi table exceeds ABI limits");
                instruction.first_phi_input = static_cast<uint32_t>(tables_.phi_inputs.size());
                instruction.phi_input_count = 2;
                tables_.phi_inputs.push_back({then_exit, *then_value});
                tables_.phi_inputs.push_back({else_exit, *else_value});
                return join_defaults(instruction);
            }
            case EXPR_DESTRUCT_ASSIGN: {
                if (!typed_body_ || !sealed_structure ||
                    sealed_structure->assignment_pattern_index >= typed_body_->patterns.size() ||
                    sealed_structure->operand_expression_indices.size() != 1)
                    return fail("direct CFG destructuring assignment lacks sealed pattern topology");
                const auto value_index = sealed_structure->operand_expression_indices.front();
                const auto* rhs_type = sealed_expression_type(value_index);
                if (!rhs_type || !same_checked_type(rhs_type, current_input_type))
                    return fail("direct CFG destructuring assignment value has a mismatched checked type");
                const auto value = sealed_expression(value_index, depth + 1);
                if (!value) return std::nullopt;
                if (!bind_destructuring_pattern(sealed_structure->assignment_pattern_index, current_input_type, *value, false))
                    return std::nullopt;
                return value;
            }
            default: {
                const auto* source = sealed_structure ? sealed_structure->expression : node.operator->();
                const auto kind = sealed_structure ? sealed_structure->kind : node->type;
                return fail(std::string("direct CFG expression kind is not implemented: ") +
                    "kind=" + std::to_string(static_cast<unsigned>(kind)) + ", offset=" +
                    std::to_string(source ? expression_offset(source) : 0) + ", node=" +
                    std::to_string(reinterpret_cast<std::uintptr_t>(source)) + ")");
            }
        }
    }
    CheckedProgramLiterals* literals_ = nullptr;
    std::optional<uint32_t> host_completion_identity(VJCompilerHostType identity, const Type* type) {
        const auto* contract = vj_compiler_host_type_node(identity);
        if (!contract) return fail("direct CFG host completion lacks a compiler contract");
        if (contract->kind == VJCompilerHostTypeKind::Array ||
            contract->kind == VJCompilerHostTypeKind::Nominal ||
            contract->kind == VJCompilerHostTypeKind::Enum) {
            if (!layouts_ || !layouts_->contains(type))
                return fail("direct CFG aggregate host completion lacks a checked layout");
            return layouts_->at(type);
        }
        return static_cast<uint32_t>(identity);
    }

    std::optional<uint32_t> aggregate_call(uint32_t operation, uint32_t layout,
        uint32_t type, std::span<const uint32_t> arguments, uint32_t module = record_runtime_module) {
        if (arguments.size() > UINT32_MAX - tables_.call_arguments.size())
            return fail("direct CFG record argument table exceeds ABI limits");
        VjCppScalarCfgInstruction call{};
        call.result_type = type;
        if (module == record_runtime_module || module == array_runtime_module) {
            call.opcode = module == record_runtime_module
                ? VJ_CPP_OPCODE_RECORD_PRIMITIVE : VJ_CPP_OPCODE_ARRAY_PRIMITIVE;
            call.immediate = operation;
            call.local_slot = layout;
        } else {
            call.opcode = VJ_CPP_OPCODE_CALL_HOST;
            call.host_module_index = module;
            call.host_function_ordinal = operation;
            call.host_result_type_index = layout;
        }
        call.first_call_argument = static_cast<uint32_t>(tables_.call_arguments.size());
        call.call_argument_count = static_cast<uint32_t>(arguments.size());
        for (auto argument : arguments) tables_.call_arguments.push_back({argument});
        if (type == VJ_CPP_SCALAR_VOID) {
            call.result = UINT32_MAX;
            blocks_[active_].instructions.push_back(call);
            return UINT32_MAX;
        }
        const auto result = emit(call);
        if (result && type == VJ_CPP_SCALAR_HANDLE && layouts_ && type_identities_ &&
            ((module == record_runtime_module &&
              (operation == static_cast<uint32_t>(RecordOperation::Construct) ||
               operation == static_cast<uint32_t>(RecordOperation::Copy) ||
               operation == static_cast<uint32_t>(RecordOperation::Write))) ||
             (module == variant_runtime_module &&
              (operation == static_cast<uint32_t>(VariantOperation::Construct) ||
               operation == static_cast<uint32_t>(VariantOperation::Copy))))) {
            auto candidate = type_identities_->end();
            for (auto it = type_identities_->begin(); it != type_identities_->end(); ++it) {
                if (!it->first || !layouts_->contains(it->first) || layouts_->at(it->first) != layout) continue;
                const auto kind = source_type(it->first);
                if (!kind ||
                    (module == array_runtime_module && kind->type->kind != TypeKind::TYPE_ARRAY) ||
                    (module == record_runtime_module && kind->type->kind != TypeKind::TYPE_STRUCT) ||
                    (module == variant_runtime_module && kind->type->kind != TypeKind::TYPE_STRUCT)) continue;
                if (candidate != type_identities_->end()) { candidate = type_identities_->end(); break; }
                candidate = it;
            }
            if (candidate != type_identities_->end()) {
                if (*result >= tables_.value_type_roots.size()) tables_.value_type_roots.resize(*result + 1);
                tables_.value_type_roots[*result] = candidate->second;
            }
        }
        if (result && type == VJ_CPP_SCALAR_HANDLE &&
            ((module == record_runtime_module &&
              (operation == static_cast<uint32_t>(RecordOperation::Construct) ||
               operation == static_cast<uint32_t>(RecordOperation::Read))) ||
             (module == array_runtime_module &&
              (operation == static_cast<uint32_t>(ArrayOperation::Construct) ||
               operation == static_cast<uint32_t>(ArrayOperation::Read) ||
               operation == static_cast<uint32_t>(ArrayOperation::Append) ||
               operation == static_cast<uint32_t>(ArrayOperation::Extend)))))
            fresh_owned_values_.insert(*result);
        return result;
    }
    std::shared_ptr<ComponentCandidateMemory> memory_;
    const RecordLayouts* layouts_ = nullptr;
    std::pmr::unordered_map<std::uint32_t, const Type*> value_source_types_;
    const FunctionIdentities* functions_ = nullptr;
    const FunctionInstances* function_instances_ = nullptr;
    const InstanceSignatures* instance_signatures_ = nullptr;
    const ExternalCompletionDeclarations* external_completion_declarations_ = nullptr;
    const GlobalIdentities* globals_ = nullptr;
    const GlobalIdentities* initialized_string_literals_ = nullptr;
    const HostTypes* host_types_ = nullptr;
    const TypeIdentities* type_identities_ = nullptr;
    const VariantPayloads* variant_payloads_ = nullptr;
    const LambdaIdentities* lambdas_ = nullptr;
    std::vector<VjCppScalarCfgCapture, CaptureAllocator>* capture_table_ = nullptr;
    std::vector<uint32_t, CaptureTypeAllocator>* capture_types_ = nullptr;
    CheckedInstanceTypeView* instance_types_ = nullptr;
    const CheckedTypedBody* typed_body_ = nullptr;
    // Expression-bodied lambdas are lowered through a compiler-created return
    // statement. It has no source identity and therefore cannot appear in the
    // enclosing function's sealed statement topology. Admit only this exact
    // synthetic node; every source statement still requires sealed metadata.
    std::string& error_;
    CheckedFunctionTables tables_;
    std::vector<Block, ComponentCandidateAllocator<Block>> blocks_;
    std::pmr::unordered_map<const Symbol*, uint32_t> bindings_;
    std::pmr::unordered_map<const Symbol*, uint32_t> locals_;
    // Sealed bodies already assign every expression a stable integer identity.
    // Use that identity for cycle detection instead of hashing source AST
    // pointers on every recursive lowering step.
    std::pmr::vector<unsigned char> active_typed_expression_ids_;
    std::pmr::unordered_set<uint32_t> fresh_owned_values_;
    std::pmr::vector<uint32_t> aggregate_parameter_slots_;
    std::pmr::vector<uint32_t> capture_slots_;
    uint32_t next_local_ = 0;
    const Type* completion_type_ = nullptr;
    uint32_t result_type_ = VJ_CPP_SCALAR_VOID;
    struct Loop { uint32_t header, exit; std::size_t finally_depth; };
    std::pmr::vector<Loop> loops_;
    std::pmr::vector<std::uint32_t> finally_sites_;
    bool terminated_ = false;
    uint32_t active_ = 0;
    std::uint32_t exception_handler_ = 0;
    std::uint32_t finally_count_ = 0;
    bool lowering_cleanup_ = false;
    std::pmr::vector<uint32_t> value_scalars_;
};

using CheckedExpressionCfg = CheckedExpressionCfgImpl<>;
using CheckedCandidateExpressionCfg = CheckedExpressionCfgImpl<
    ComponentCandidateAllocator<VjCppScalarCfgCapture>, ComponentCandidateAllocator<std::uint32_t>>;

} // namespace vj::engine::cpp
#endif
