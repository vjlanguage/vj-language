#ifndef VJ_CHECKED_CFG_HOST_ADMISSION_HPP
#define VJ_CHECKED_CFG_HOST_ADMISSION_HPP

#include "vj/checked_program_tables.hpp"
#include "vj/checked_cfg_layout_admission.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/integer_runtime.hpp"
#include "vj/any_runtime.hpp"
#include "vj/interface_runtime.hpp"
#include "vj/object_runtime.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

[[nodiscard]] inline std::optional<ScalarType> compiler_host_storage(VJCompilerHostType identity) {
    const auto* type = vj_compiler_host_type_node(identity);
    if (!type) return std::nullopt;
    switch (type->kind) {
    case VJCompilerHostTypeKind::Bool: return ScalarType::Bool;
    case VJCompilerHostTypeKind::Int: return ScalarType::Int;
    case VJCompilerHostTypeKind::Float: return ScalarType::Float;
    case VJCompilerHostTypeKind::String: return ScalarType::String;
    case VJCompilerHostTypeKind::Void: return ScalarType::Void;
    case VJCompilerHostTypeKind::Function: return ScalarType::Function;
    case VJCompilerHostTypeKind::Task: return ScalarType::Task;
    case VJCompilerHostTypeKind::Nullable: return ScalarType::NullableHandle;
    case VJCompilerHostTypeKind::Bytes: case VJCompilerHostTypeKind::Array:
    case VJCompilerHostTypeKind::Nominal: case VJCompilerHostTypeKind::Enum: return ScalarType::Handle;
    case VJCompilerHostTypeKind::Any: case VJCompilerHostTypeKind::Object: return ScalarType::Handle;
    }
    return std::nullopt;
}

// Requires structural/scalar CFG, checked host metadata and a graph-derived plan.
// Checks operation membership/storage/completion, not exact nominal value flow
// or authenticated host anchors. No host setup, heap binding or execution occurs.
[[nodiscard]] inline bool validate_cfg_host_calls(const Function& function,
    const CheckedProgramTables& tables, const CheckedAggregateLayoutPlan& plan, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto layouts = plan.descriptors();
    const auto reject = [&](const char* message) { error = message; return false; };
    CfgIntegerConstants constants(function, scratch);
    struct HostTarget { std::uint32_t module; std::uint32_t operation; };
    std::pmr::vector<std::optional<HostTarget>> host_targets(scratch);
    bool host_targets_indexed = false;
    const auto primitive = [](std::uint32_t module, std::uint32_t operation) {
        return (module == optional_runtime_module && operation >= 1 &&
                operation <= static_cast<std::uint32_t>(OptionalOperation::Undefined)) ||
            (module == variant_runtime_module && operation >= 1 && operation <= 5) ||
            (module == any_runtime_module && operation >= 1 && operation <= 4) ||
            (module == interface_runtime_module && operation >= 1 && operation <= 2) ||
            (module == object_runtime_module && operation >= 1 && operation <= 8) ||
            (module == integer_runtime_module && operation >= 1 &&
                operation <= static_cast<std::uint32_t>(IntegerOperation::FloatRemainder));
    };
    for (const auto& block : function.blocks) for (const auto& op : block.instructions) {
        auto module = op.host_module_index;
        auto operation_id = op.host_function_ordinal;
        if (op.opcode == Opcode::CallIndirect) {
            // Dynamic targets require the separate full function-type flow gate.
            if (!host_targets_indexed) {
                host_targets_indexed = true;
                for (const auto& definition_block : function.blocks)
                    for (const auto& definition : definition_block.instructions) {
                        if (definition.opcode != Opcode::HostFunctionId) continue;
                        if (host_targets.empty()) host_targets.resize(function.value_count);
                        host_targets[definition.result] =
                            HostTarget{definition.host_module_index, definition.host_function_ordinal};
                    }
            }
            if (op.left >= host_targets.size() || !host_targets[op.left]) continue;
            module = host_targets[op.left]->module;
            operation_id = host_targets[op.left]->operation;
        } else if (op.opcode != Opcode::HostFunctionId && op.opcode != Opcode::CallHost) continue;
        const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(operation_id));
        const bool known_contract = contract && contract->module == module;
        if (!known_contract && !primitive(module, operation_id))
            return reject("checked host operation has an unknown module or operation");
        if (known_contract && contract->publication == VJCompilerHostPublication::SourceIntrinsic &&
            !tables.host_signatures_.contains(operation_id)) {
            error = std::string("checked source host operation lacks owned signature metadata: ") + contract->name;
            return false;
        }
        if (op.opcode == Opcode::HostFunctionId) continue;
        const auto& args = op.call_arguments;
        const auto matches = [&](std::size_t index, ScalarType type) {
            return index < args.size() && args[index] < function.value_types.size() &&
                function.value_types[args[index]] == type;
        };
        if (known_contract) {
            if (args.size() != contract->parameters.size() || compiler_host_storage(contract->result) != op.result_type)
                return reject("checked host call result storage or arity differs from compiler contract");
            for (std::size_t i = 0; i < args.size(); ++i) {
                const auto type = compiler_host_storage(contract->parameters.begin()[i]);
                if (!type || !matches(i, *type)) return reject("checked host call argument storage differs from compiler contract");
            }
            const auto* result = vj_compiler_host_type_node(contract->result);
            if (result->kind == VJCompilerHostTypeKind::Array || result->kind == VJCompilerHostTypeKind::Nominal ||
                result->kind == VJCompilerHostTypeKind::Enum) {
                const auto signature = tables.host_signatures_.find(operation_id);
                if (signature == tables.host_signatures_.end()) return reject("checked aggregate host result lacks signature metadata");
                const auto node = tables.checked_types_.nodes()[signature->second].children[0];
                if (plan.layout(node) != op.host_result_type_index) {
                    error = "checked aggregate host completion differs from its admitted result layout: " +
                        std::to_string(operation_id) + "/" + std::to_string(node) + "/" +
                        std::to_string(op.host_result_type_index);
                    return false;
                }
            } else if (op.host_result_type_index != static_cast<std::uint32_t>(contract->result))
                return reject("checked host completion identity differs from compiler contract");
            continue;
        }
        if (module == object_runtime_module) {
            const auto operation = static_cast<ObjectOperation>(operation_id);
            if (operation == ObjectOperation::Equal && matches(0, ScalarType::Function)) {
                if (args.size() != 2 || !matches(1, ScalarType::Function) ||
                    op.result_type != ScalarType::Bool || op.host_result_type_index != 0)
                    return reject("function equality requires two typed callables and a boolean result");
                continue;
            }
            const auto count = operation == ObjectOperation::Construct ? 0u : operation == ObjectOperation::Narrow ? 1u :
                (operation == ObjectOperation::Write || operation == ObjectOperation::IndexWrite) ? 3u : 2u;
            if (args.size() != count || op.result_type != (operation == ObjectOperation::Equal ? ScalarType::Bool : ScalarType::Handle) ||
                op.host_result_type_index != 0 ||
                (count && !matches(0, ScalarType::Handle)) ||
                ((operation == ObjectOperation::Read || operation == ObjectOperation::Write) &&
                    !matches(1, ScalarType::String)) ||
                ((operation == ObjectOperation::Index || operation == ObjectOperation::IndexWrite) && !matches(1, ScalarType::Int)) ||
                ((operation == ObjectOperation::Write || operation == ObjectOperation::IndexWrite) && !matches(2, ScalarType::Handle)) ||
                ((operation == ObjectOperation::Spread || operation == ObjectOperation::Equal) && !matches(1, ScalarType::Handle)))
                return reject("checked object helper has an invalid signature");
            continue;
        }
        if (module == integer_runtime_module) {
            const bool floating = floating_numeric_operation(static_cast<IntegerOperation>(operation_id));
            const auto scalar = floating ? ScalarType::Float : ScalarType::Int;
            const auto result = floating ? VJ_CPP_SCALAR_FLOAT : VJ_CPP_SCALAR_INT;
            if (args.size() != 2 || !matches(0, scalar) || !matches(1, scalar) ||
                op.result_type != scalar || op.host_result_type_index != result)
                return reject("checked numeric helper signature is invalid");
            continue;
        }
        if (module == any_runtime_module) {
            const auto operation = static_cast<AnyOperation>(operation_id);
            if (args.size() != 1 || args[0] >= function.value_types.size())
                return reject("checked Any helper requires one admitted value");
            if (operation == AnyOperation::Box) {
                if (op.result_type != ScalarType::Handle || !op.host_result_type_index ||
                    op.host_result_type_index > tables.checked_types_.nodes().size())
                    return reject("checked Any boxing lacks its dynamic type identity");
            } else if (operation == AnyOperation::Display) {
                if (!matches(0, ScalarType::Handle) || op.result_type != ScalarType::String || op.host_result_type_index)
                    return reject("checked Any display has an invalid signature");
            } else if (operation == AnyOperation::MatchesCallable) {
                if (!matches(0, ScalarType::Handle) || op.result_type != ScalarType::Bool ||
                    !op.host_result_type_index || op.host_result_type_index > tables.checked_types_.nodes().size() ||
                    tables.checked_types_.nodes()[op.host_result_type_index - 1].kind != IR_TYPE_FUNCTION)
                    return reject("checked callable test lacks a function identity");
            } else if (operation == AnyOperation::Unbox) {
                if (!matches(0, ScalarType::Handle) || !op.host_result_type_index ||
                    op.host_result_type_index > tables.checked_types_.nodes().size())
                    return reject("checked Any cast lacks its target identity");
            } else return reject("checked Any helper is unknown");
            continue;
        }
        if (module == interface_runtime_module) {
            const auto operation = static_cast<InterfaceOperation>(operation_id);
            const auto identity = op.host_result_type_index;
            if (!identity || identity > tables.checked_types_.nodes().size() ||
                !checked_type_node_is_interface_nominal(tables.checked_types_.nodes()[identity - 1]))
                return reject("checked interface helper lacks its canonical interface identity");
            if (operation == InterfaceOperation::Box) {
                if (args.empty() || !matches(0, ScalarType::Handle) ||
                    op.result_type != ScalarType::Handle || op.immediate != 0)
                    return reject("checked interface boxing has an invalid concrete value or result");
                for (std::size_t index = 1; index < args.size(); ++index)
                    if (!matches(index, ScalarType::Function))
                        return reject("checked interface method entry is not a function value");
            } else if (operation == InterfaceOperation::Method) {
                if (args.size() != 1 || !matches(0, ScalarType::Handle) ||
                    op.result_type != ScalarType::Function || op.immediate < 0 ||
                    static_cast<std::uint64_t>(op.immediate) > UINT32_MAX)
                    return reject("checked interface method lookup has an invalid receiver or method index");
            } else return reject("checked interface helper is unknown");
            continue;
        }
        if (module == optional_runtime_module) {
            const auto identity = op.host_result_type_index;
            const auto operation = static_cast<OptionalOperation>(operation_id);
            if (operation == OptionalOperation::Undefined) {
                if (identity == 0 && args.empty() && op.result_type == ScalarType::NullableHandle) continue;
                if (identity == 6 && args.empty() && op.result_type == ScalarType::Handle) continue;
                return reject("checked undefined literal signature is invalid");
            }
            if (identity == 6) {
                const bool handle_input = args.size() == 1 && matches(0, ScalarType::Handle);
                const bool optional_handle_input = args.size() == 1 &&
                    (matches(0, ScalarType::Handle) || matches(0, ScalarType::NullableHandle));
                if (operation == OptionalOperation::None && args.empty() &&
                    op.result_type == ScalarType::NullableHandle) continue;
                if (operation == OptionalOperation::None && args.empty() &&
                    op.result_type == ScalarType::Handle) continue;
                if (operation == OptionalOperation::Wrap && handle_input &&
                    (op.result_type == ScalarType::Handle || op.result_type == ScalarType::NullableHandle)) continue;
                if (operation == OptionalOperation::HasValue && optional_handle_input &&
                    op.result_type == ScalarType::Bool) continue;
                if (operation == OptionalOperation::Unwrap && optional_handle_input &&
                    op.result_type == ScalarType::Handle) continue;
                return reject("checked dynamic optional helper signature is invalid");
            }
            ScalarType inner = ScalarType::Void;
            if (identity == 1) inner = ScalarType::Bool;
            else if (identity == 2) inner = ScalarType::Int;
            else if (identity == 3) inner = ScalarType::Float;
            else if (identity == 4) inner = ScalarType::String;
            else if (identity == 5) inner = ScalarType::Handle;
            else if (identity > 6 && identity - 6 <= layouts.size()) inner = ScalarType::Handle;
            else if (identity != 0 || operation != OptionalOperation::None)
                return reject("checked optional helper has an invalid inner identity or aggregate layout");
            if (operation == OptionalOperation::None) {
                if (!args.empty() || op.result_type != ScalarType::NullableHandle)
                    return reject("checked optional None signature is invalid");
            } else {
                const auto input = operation == OptionalOperation::Wrap ? inner : ScalarType::NullableHandle;
                const auto output = operation == OptionalOperation::Wrap ? ScalarType::NullableHandle :
                    operation == OptionalOperation::HasValue ? ScalarType::Bool : inner;
                if (args.size() != 1 || !matches(0, input) || op.result_type != output)
                    return reject("checked optional helper storage signature is invalid");
            }
            continue;
        }
        const auto identity = op.host_result_type_index;
        if (!identity || identity > layouts.size() || layouts[identity - 1].kind != AggregateKind::Variant)
            return reject("checked variant helper has an invalid variant layout");
        const auto& layout = layouts[identity - 1];
        const auto operation = static_cast<VariantOperation>(operation_id);
        if (operation == VariantOperation::Tag || operation == VariantOperation::Copy) {
            const auto output = operation == VariantOperation::Tag ? ScalarType::Int : ScalarType::Handle;
            if (args.size() != 1 || !matches(0, ScalarType::Handle) || op.result_type != output)
                return reject("checked variant tag/copy signature is invalid");
            continue;
        }
        const bool construct = operation == VariantOperation::Construct;
        const std::size_t tag_index = construct ? 0 : 1;
        const auto tag = matches(tag_index, ScalarType::Int)
            ? constants.get(args[tag_index]) : std::nullopt;
        if (!tag) return reject("checked variant discriminant is not an admitted integer constant");
        const auto alternative = std::find_if(layout.alternatives.begin(), layout.alternatives.end(),
            [&](const auto& item) { return item.tag == *tag; });
        if (alternative == layout.alternatives.end()) return reject("checked variant discriminant is outside its layout");
        if (construct) {
            if (args.size() != (alternative->payload ? 2U : 1U) || op.result_type != ScalarType::Handle ||
                (alternative->payload && !matches(1, aggregate_field_storage(alternative->payload->kind))))
                return reject("checked variant construction payload storage is invalid");
        } else if (args.size() != 2 || !matches(0, ScalarType::Handle) ||
                   (operation == VariantOperation::Is ? op.result_type != ScalarType::Bool :
                    !alternative->payload || op.result_type != aggregate_field_storage(alternative->payload->kind)))
            return reject("checked variant projection/test storage signature is invalid");
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
