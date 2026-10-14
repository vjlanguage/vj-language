#ifndef VJ_CHECKED_PROGRAM_CFG_ADMISSION_HPP
#define VJ_CHECKED_PROGRAM_CFG_ADMISSION_HPP

#include "vj/checked_program_metadata_admission.hpp"
#include "vj/checked_cfg_capture_admission.hpp"
#include "vj/checked_cfg_program_admission.hpp"
#include "vj/checked_host_nominal_shapes.hpp"
#include "vj/checked_cfg_layout_admission.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/checked_cfg_host_admission.hpp"
#include "vj/checked_cfg_type_transfer.hpp"
#include "vj/startup_trace_event.h"
#include <chrono>

namespace vj::engine::cpp {

// Compare a decoded certificate with the canonical numeric tables without
// rebuilding the semantic Function graph. This is the independent structural
// verifier required before the precomputed admission path may be used.
[[nodiscard]] inline bool validate_precomputed_functions(
    const CheckedProgramTables& tables, const std::vector<Function>& functions,
    std::string& error) {
    if (functions.size() != tables.functions_.size()) {
        error = "checked function certificate count differs from program tables (certificates=" +
            std::to_string(functions.size()) + ", tables=" +
            std::to_string(tables.functions_.size()) + ")";
        return false;
    }
    const auto scalar = [](ScalarType value) { return static_cast<std::uint32_t>(value); };
    std::vector<bool> expected_closures(functions.size(), false);
    std::vector<std::vector<CaptureLayout>> expected_captures(functions.size());
    for (const auto& body : tables.functions_) {
        const auto view = body.view();
        if (view.parameter_count > body.parameters.size() ||
            view.block_count > body.blocks.size() ||
            view.instruction_count > body.instructions.size() ||
            view.phi_input_count > body.phi_inputs.size() ||
            view.call_argument_count > body.call_arguments.size()) {
            error = "checked function tables contain an invalid descriptor range";
            return false;
        }
        // Re-run the canonical structural admission over the authenticated
        // numeric view before comparing the precomputed certificate.  The
        // certificate comparison below proves equality with the decoded
        // Function vector, but equality alone cannot prove that block ids,
        // terminator successors, opcode operands, and SSA definitions are
        // executable.  Keeping this gate here makes image restoration safe;
        // a later compact verifier may replace it only after proving the same
        // invariants.
        std::vector<ScalarType> structural_value_types;
        auto structurally_admitted = admit_cfg_function(
            &view, error, structural_value_types, true,
            tables.captures_.data(), static_cast<std::uint32_t>(tables.captures_.size()), true);
        if (!structurally_admitted) {
            error = "checked function certificate structural admission failed: " + error;
            return false;
        }
        for (std::uint32_t block_index = 0; block_index < view.block_count; ++block_index) {
            const auto& block = view.blocks[block_index];
            if (block.first_instruction > body.instructions.size() ||
                block.instruction_count > body.instructions.size() - block.first_instruction) {
                error = "checked function tables contain an invalid instruction range";
                return false;
            }
            for (std::uint32_t instruction_index = 0; instruction_index < block.instruction_count; ++instruction_index) {
                const auto& instruction = view.instructions[block.first_instruction + instruction_index];
                if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    instruction.target_function >= functions.size()) continue;
                if (instruction.reserved > tables.captures_.size() ||
                    instruction.reserved2 > tables.captures_.size() - instruction.reserved) {
                    error = "checked function tables contain an invalid closure capture range";
                    return false;
                }
                auto& captures = expected_captures[instruction.target_function];
                std::vector<CaptureLayout> site_captures;
                site_captures.reserve(instruction.reserved2);
                for (std::uint32_t capture = 0; capture < instruction.reserved2; ++capture) {
                    const auto& source = tables.captures_[instruction.reserved + capture];
                    site_captures.push_back({source.target_local_slot,
                        static_cast<ScalarType>(source.scalar_type), static_cast<CaptureMode>(source.mode)});
                }
                if (expected_closures[instruction.target_function]) {
                    if (captures.size() != site_captures.size()) {
                        error = "checked function certificate has inconsistent closure capture layouts";
                        return false;
                    }
                    for (std::size_t capture = 0; capture < captures.size(); ++capture) {
                        if (captures[capture].local_slot != site_captures[capture].local_slot ||
                            captures[capture].type != site_captures[capture].type ||
                            captures[capture].mode != site_captures[capture].mode) {
                            error = "checked function certificate has inconsistent closure capture layouts";
                            return false;
                        }
                    }
                }
                expected_closures[instruction.target_function] = true;
                captures = std::move(site_captures);
            }
        }
    }
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const auto& raw = tables.functions_[index];
        const auto& function = functions[index];
        const auto view = raw.view();
        if (!function.body_materialized || function.value_count != view.value_count ||
            function.local_count != view.local_count || function.entry_block != view.entry_block ||
            scalar(function.result_type) != view.result_type ||
            static_cast<std::uint32_t>(function.asynchronous) != view.asynchronous ||
            function.parameters.size() != view.parameter_count ||
            function.blocks.size() != view.block_count ||
            function.value_types.size() != view.value_count ||
            function.local_types.size() != view.local_count ||
            raw.value_type_roots.size() != view.value_count ||
            raw.local_type_roots.size() != view.local_count) {
            error = tables.function_names_[index] +
                ": checked function certificate dimensions differ"+
                " (materialized="+std::to_string(function.body_materialized)+
                ", values="+std::to_string(function.value_count)+"/"+std::to_string(view.value_count)+
                ", locals="+std::to_string(function.local_count)+"/"+std::to_string(view.local_count)+
                ", params="+std::to_string(function.parameters.size())+"/"+std::to_string(view.parameter_count)+
                ", blocks="+std::to_string(function.blocks.size())+"/"+std::to_string(view.block_count)+
                ", value_types="+std::to_string(function.value_types.size())+"/"+std::to_string(view.value_count)+
                ", local_types="+std::to_string(function.local_types.size())+"/"+std::to_string(view.local_count)+
                ", value_roots="+std::to_string(raw.value_type_roots.size())+"/"+std::to_string(view.value_count)+
                ", local_roots="+std::to_string(raw.local_type_roots.size())+"/"+std::to_string(view.local_count)+")";
            return false;
        }
        for (std::size_t parameter = 0; parameter < function.parameters.size(); ++parameter) {
            const auto& left = function.parameters[parameter];
            const auto& right = view.parameters[parameter];
            if (left.value != right.value || scalar(left.type) != right.scalar_type ||
                left.local_slot != right.local_slot) {
                error = tables.function_names_[index] + ": checked function certificate parameter differs";
                return false;
            }
        }
        for (std::size_t block_index = 0; block_index < function.blocks.size(); ++block_index) {
            const auto& block = function.blocks[block_index];
            const auto& raw_block = view.blocks[block_index];
            if (block.id != raw_block.id || block.instructions.size() != raw_block.instruction_count ||
                block.terminator.kind != static_cast<TerminatorKind>(raw_block.terminator.kind) ||
                block.terminator.value != raw_block.terminator.value ||
                block.terminator.first_block != raw_block.terminator.first_block ||
                block.terminator.second_block != raw_block.terminator.second_block ||
                scalar(block.terminator.result_type) != raw_block.terminator.result_type ||
                block.terminator.result_type_index != raw_block.terminator.result_type_index) {
                error = tables.function_names_[index] + ": checked function certificate block differs";
                return false;
            }
            for (std::size_t instruction_index = 0; instruction_index < block.instructions.size(); ++instruction_index) {
                const auto& left = block.instructions[instruction_index];
                const auto& right = view.instructions[raw_block.first_instruction + instruction_index];
                if (static_cast<std::uint32_t>(left.opcode) != right.opcode || left.result != right.result ||
                    scalar(left.result_type) != right.result_type || left.left != right.left ||
                    left.right != right.right || left.local_slot != right.local_slot ||
                    left.immediate != right.immediate || left.target_function != right.target_function ||
                    left.host_module_index != right.host_module_index ||
                    left.host_function_ordinal != right.host_function_ordinal ||
                    left.host_result_type_index != right.host_result_type_index ||
                    left.source_module_index != right.source_module_index || left.source_start != right.source_start ||
                    left.source_end != right.source_end) {
                    error = tables.function_names_[index] + ": checked function certificate instruction differs";
                    return false;
                }
                if (left.call_arguments.size() != right.call_argument_count ||
                    left.incoming.size() != right.phi_input_count) {
                    error = tables.function_names_[index] + ": checked function certificate operand dimensions differ";
                    return false;
                }
                if (right.first_call_argument > raw.call_arguments.size() ||
                    right.call_argument_count > raw.call_arguments.size() - right.first_call_argument ||
                    right.first_phi_input > raw.phi_inputs.size() ||
                    right.phi_input_count > raw.phi_inputs.size() - right.first_phi_input ||
                    right.reserved > tables.captures_.size() ||
                    right.reserved2 > tables.captures_.size() - right.reserved) {
                    error = tables.function_names_[index] + ": checked function table operand range is invalid";
                    return false;
                }
                for (std::size_t argument = 0; argument < left.call_arguments.size(); ++argument)
                    if (left.call_arguments[argument] != view.call_arguments[right.first_call_argument + argument].value) {
                        error = tables.function_names_[index] + ": checked function certificate call argument differs";
                        return false;
                    }
                for (std::size_t phi = 0; phi < left.incoming.size(); ++phi) {
                    const auto& expected = view.phi_inputs[right.first_phi_input + phi];
                    if (left.incoming[phi].predecessor != expected.predecessor ||
                        left.incoming[phi].value != expected.value) {
                        error = tables.function_names_[index] + ": checked function certificate phi differs";
                        return false;
                    }
                }
                if (left.captures.size() != right.reserved2) {
                    error = tables.function_names_[index] + ": checked function certificate capture dimensions differ";
                    return false;
                }
                for (std::size_t capture = 0; capture < left.captures.size(); ++capture) {
                    const auto& expected = tables.captures_[right.reserved + capture];
                    const auto& actual = left.captures[capture];
                    if (actual.source_local_slot != expected.source_local_slot ||
                        actual.target_local_slot != expected.target_local_slot ||
                        scalar(actual.type) != expected.scalar_type ||
                        static_cast<std::uint32_t>(actual.mode) != expected.mode) {
                        error = tables.function_names_[index] + ": checked function certificate capture differs";
                        return false;
                    }
                }
            }
        }
        for (std::size_t value = 0; value < function.value_types.size(); ++value) {
            const auto identity = raw.value_type_roots[value];
            if (identity && checked_type_storage(tables.checked_types_, identity - 1) != scalar(function.value_types[value])) {
                error = tables.function_names_[index] + ": checked function certificate value type differs";
                return false;
            }
        }
        for (std::size_t local = 0; local < function.local_types.size(); ++local) {
            const auto identity = raw.local_type_roots[local];
            if (identity && (!function.local_types[local] ||
                checked_type_storage(tables.checked_types_, identity - 1) != scalar(*function.local_types[local]))) {
                error = tables.function_names_[index] + ": checked function certificate local type differs";
                return false;
            }
        }
        bool captures_match = function.captures.size() == expected_captures[index].size();
        for (std::size_t capture = 0; captures_match && capture < expected_captures[index].size(); ++capture)
            captures_match = function.captures[capture].local_slot == expected_captures[index][capture].local_slot &&
                function.captures[capture].type == expected_captures[index][capture].type &&
                function.captures[capture].mode == expected_captures[index][capture].mode;
        if (function.closure_code != expected_closures[index] || !captures_match) {
            error = tables.function_names_[index] + ": checked function certificate closure state differs";
            return false;
        }
    }
    auto capture_validated_functions = functions;
    if (!admit_cfg_capture_layouts(capture_validated_functions.size(), 0,
            [&](std::size_t index) -> Function& {
                return capture_validated_functions[index];
            }, error)) {
        return false;
    }
    for (std::size_t index = 0; index < capture_validated_functions.size(); ++index) {
        const auto& raw = tables.functions_[index];
        const auto view = raw.view();
        const bool image_backed_lazy_body =
            view.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY && view.block_count == 0 &&
            view.instruction_count == 0 && view.phi_input_count == 0 &&
            view.call_argument_count == 0 && capture_validated_functions[index].body_materialized;
        if (image_backed_lazy_body) continue;
        if (!admit_cfg_program_body(capture_validated_functions[index], index,
                capture_validated_functions.size(),
                [&](std::size_t target) -> const Function& {
                    return capture_validated_functions[target];
                },
                tables.globals_.size(), [&](std::size_t global) {
                    return static_cast<ScalarType>(tables.globals_[global].scalar_type);
                }, error)) {
            error = tables.function_names_[index] + ": checked function body admission failed: " + error;
            return false;
        }
    }
    return true;
}

// Numeric CFG admission result only, not an executable publication capability.
// Host anchor authority and per-value nominal/layout contracts remain separate.
// Own all temporary derived functions; a failure discards the whole catalogue.
// Complete artifacts cannot contain deferred declarations, even when uncalled.
// A precomputed function vector is accepted only from the future checked-image
// verifier; callers must not treat this parameter as an unchecked cache path.
template <bool image_restore>
[[nodiscard]] inline std::optional<std::vector<Function>> admit_program_functions_mode(
    const CheckedProgramTables& tables, std::string& error,
    CheckedTypeTransferResult* admitted_types = nullptr,
    CheckedAggregateLayoutPlan* admitted_layouts = nullptr,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    CheckedTypeTransferResult* precomputed_types = nullptr,
    std::vector<Function>* precomputed_functions = nullptr,
    bool precomputed_functions_validated = false) {
    const auto emit = [&](const char* phase, const auto started) noexcept {
        if (trace) trace(trace_context, phase, std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count());
    };
    using Clock = std::chrono::steady_clock;
    auto phase_started = trace ? Clock::now() : Clock::time_point{};
    if (!validate_program_metadata(tables, error) ||
        !validate_host_nominal_shapes(tables.checked_types_, tables.host_nominals_, error)) return std::nullopt;
    emit("cpp.admission.metadata-host", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    std::vector<Function> functions;
    if constexpr (image_restore) {
        if (!precomputed_functions || !precomputed_types) {
            error = "image admission requires authenticated function and type certificates";
            return std::nullopt;
        }
        // Package owners validate their body, capture, and local invariants
        // before entering the immutable owner set. The linker may then pass
        // its relocated certificate vector with this capability set; it has
        // already checked cross-package relocation and signature contracts.
        // Keep the default conservative for every other image restore path.
        if (!precomputed_functions_validated &&
            !validate_precomputed_functions(tables, *precomputed_functions, error)) return std::nullopt;
        functions = std::move(*precomputed_functions);
    } else {
        functions.reserve(tables.functions_.size());
        for (std::size_t index = 0; index < tables.functions_.size(); ++index) {
            const auto view = tables.functions_[index].view();
            std::vector<ScalarType> value_types;
            auto function = admit_cfg_function(&view, error, value_types, true,
                tables.captures_.data(), static_cast<std::uint32_t>(tables.captures_.size()), true,
                trace, trace_context);
            if (!function) {
                error = tables.function_names_[index] + ": " + error; return std::nullopt;
            }
            // Source publication may carry an authenticated lazy declaration.
            // Its semantic body was checked before admission; executable CFG
            // validation runs when the deferred body is materialized.
            function->value_types = std::move(value_types);
            functions.push_back(std::move(*function));
        }
    }
    emit("cpp.admission.functions", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    if constexpr (!image_restore) if (!admit_cfg_capture_layouts(functions.size(), 0,
            [&](std::size_t i) -> Function& { return functions[i]; }, error)) return std::nullopt;
    for (const auto index : tables.initializers_)
        if (functions[index].closure_code) {
            error = "program initializer requires closure state"; return std::nullopt;
        }
    emit("cpp.admission.capture-layout", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    if constexpr (!image_restore) {
        for (std::size_t index = 0; index < functions.size(); ++index)
            if (!admit_cfg_program_body(functions[index], index, functions.size(),
                    [&](std::size_t i) -> const Function& { return functions[i]; },
                    tables.globals_.size(), [&](std::size_t i) {
                        return static_cast<ScalarType>(tables.globals_[i].scalar_type);
                    }, error)) {
                error = tables.function_names_[index] + ": " + error; return std::nullopt;
            }
    }
    emit("cpp.admission.bodies", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const auto& anchors = tables.functions_[index];
        const auto& function = functions[index];
        for (std::size_t value = 0; value < anchors.value_type_roots.size(); ++value) {
            const auto identity = anchors.value_type_roots[value];
            if (identity && checked_type_storage(tables.checked_types_, identity - 1) !=
                static_cast<uint32_t>(function.value_types[value])) {
                error = "owned SSA type anchor disagrees with admitted storage"; return std::nullopt;
            }
        }
        for (std::size_t slot = 0; slot < anchors.local_type_roots.size(); ++slot) {
            const auto identity = anchors.local_type_roots[slot];
            if (identity && function.local_types[slot] &&
                checked_type_storage(tables.checked_types_, identity - 1) !=
                static_cast<uint32_t>(*function.local_types[slot])) {
                error = "owned local type anchor disagrees with admitted storage"; return std::nullopt;
            }
        }
    }
    emit("cpp.admission.anchors", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    auto layouts = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
    if (!layouts) return std::nullopt;
    for (const auto& function : functions)
        if (!validate_cfg_aggregate_layouts(function, layouts->descriptors(), error) ||
            !validate_cfg_host_calls(function, tables, *layouts, error)) return std::nullopt;
    emit("cpp.admission.aggregate-host", phase_started);
    phase_started = std::chrono::steady_clock::now();
    auto transfers = [&]() -> std::optional<CheckedTypeTransferResult> {
        if constexpr (image_restore)
            return std::optional<CheckedTypeTransferResult>(std::move(*precomputed_types));
        return admit_cfg_type_transfers(tables, functions, *layouts, error, trace, trace_context);
    }();
    if (!transfers || !validate_cfg_type_completeness(functions, *transfers, error)) return std::nullopt;
    emit("cpp.admission.type-transfer", phase_started);
    // Publish derived facts only after every body has passed admission. They
    // belong to this immutable program's graph, not a runtime type namespace.
    if (admitted_types) *admitted_types = std::move(*transfers);
    if (admitted_layouts) *admitted_layouts = std::move(*layouts);
    return functions;
}

[[nodiscard]] inline std::optional<std::vector<Function>> admit_program_functions(
    const CheckedProgramTables& tables, std::string& error,
    CheckedTypeTransferResult* admitted_types = nullptr,
    CheckedAggregateLayoutPlan* admitted_layouts = nullptr,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr) {
    return admit_program_functions_mode<false>(tables, error, admitted_types, admitted_layouts,
        trace, trace_context, nullptr, nullptr);
}

// Product launch has a zero-argument entry contract. Complete callable graphs
// used by embedding still receive every body/type/capture check above.
[[nodiscard]] inline std::optional<std::vector<Function>> admit_program_cfg(
    const CheckedProgramTables& tables, std::string& error) {
    auto functions = admit_program_functions(tables, error);
    if (!functions) return std::nullopt;
    if ((*functions)[tables.entry_].closure_code || !(*functions)[tables.entry_].parameters.empty()) {
        error = "program entry requires closure state or parameters"; return std::nullopt;
    }
    return functions;
}
} // namespace vj::engine::cpp
#endif
