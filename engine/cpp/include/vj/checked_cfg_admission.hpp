#ifndef VJ_CHECKED_CFG_ADMISSION_HPP
#define VJ_CHECKED_CFG_ADMISSION_HPP

#include "vj/aggregate_borrow_admission.hpp"
#include "vj/checked_cfg_dominance.hpp"
#include <algorithm>
#include <limits>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory_resource>
#include "vj/startup_trace_event.h"

namespace vj::engine::cpp {

[[nodiscard]] inline bool cfg_valid_slice(std::uint32_t start, std::uint32_t count,
    std::uint32_t total) noexcept {
    return start <= total && count <= total - start;
}

// Pure structural/scalar admission and owned copying. No heap binding, host
// setup, code generation or execution occurs here. Reachable SSA dominance is
// checked before returning. Program-wide signatures,
// host authority and literal/layout relocation require their own
// program admission checks; this function alone cannot authorize execution.
template<class ValueAllocator>
[[nodiscard]] inline std::optional<Function> admit_cfg_function(
    const VjCppScalarCfgFunctionView* view,
    std::string& error,
    std::vector<ScalarType, ValueAllocator>& value_types,
    bool allow_strings = false,
    const VjCppScalarCfgCapture* capture_table = nullptr,
    std::uint32_t capture_count = 0,
    bool allow_closures = false,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    std::shared_ptr<ComponentCandidateMemory> candidate_memory = {}) {
    using Clock = std::chrono::steady_clock;
    const auto emit = [&](const char* phase, const auto started) noexcept {
        // CFG admission runs once per deserialized body in long-lived
        // workers. These two validation phases carry no per-request startup
        // information and may be emitted by short-lived compiler images, so
        // stateful runtime coalescing cannot bound them across processes.
        // Keep them opt-in for diagnostics while preserving all semantic
        // validation and failure behavior.
        const bool verbose = std::getenv("VJ_STARTUP_TRACE_VERBOSE") != nullptr;
        const bool repetitive = std::strcmp(phase, "cpp.admission.cfg-copy-validate") == 0 ||
            std::strcmp(phase, "cpp.admission.cfg-dominance-borrow") == 0;
        if (trace && (verbose || !repetitive)) trace(trace_context, phase, std::chrono::duration<double, std::milli>(
            Clock::now() - started).count());
    };
    auto phase_started = trace ? Clock::now() : Clock::time_point{};
    const bool lazy_declaration = view != nullptr &&
        view->entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY && view->block_count == 0 &&
        view->instruction_count == 0 && view->phi_input_count == 0 &&
        view->call_argument_count == 0 && view->blocks == nullptr &&
        view->instructions == nullptr && view->phi_inputs == nullptr &&
        view->call_arguments == nullptr;
    if (view == nullptr || (!lazy_declaration &&
        (view->block_count == 0 || view->blocks == nullptr)) ||
        (lazy_declaration && view->entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY) ||
        view->asynchronous > 1 ||
        (view->parameter_count != 0 && view->parameters == nullptr) ||
        (view->instruction_count != 0 && view->instructions == nullptr) ||
        (view->phi_input_count != 0 && view->phi_inputs == nullptr) ||
        (view->call_argument_count != 0 && view->call_arguments == nullptr) ||
        (capture_count != 0 && capture_table == nullptr)) {
        error = "typed-slot CFG view is empty or contains a null table";
        return std::nullopt;
    }

    Function function{
        .value_count = view->value_count,
        .local_count = view->local_count,
        .entry_block = view->entry_block,
        .result_type = static_cast<ScalarType>(view->result_type),
        .asynchronous = view->asynchronous != 0,
        .parameters = Function::CandidateVector<Parameter>{ComponentCandidateAllocator<Parameter>{candidate_memory}},
        .captures = Function::CandidateVector<CaptureLayout>{ComponentCandidateAllocator<CaptureLayout>{candidate_memory}},
        .blocks = Function::CandidateVector<CfgBlock>{ComponentCandidateAllocator<CfgBlock>{candidate_memory}},
        .value_types = Function::CandidateVector<ScalarType>{ComponentCandidateAllocator<ScalarType>{candidate_memory}},
        .local_types = Function::CandidateVector<std::optional<ScalarType>>{
            ComponentCandidateAllocator<std::optional<ScalarType>>{candidate_memory}},
    };
    function.parameters.reserve(view->parameter_count);
    value_types.assign(view->value_count, ScalarType::Void);
    auto* scratch = candidate_memory
        ? static_cast<std::pmr::memory_resource*>(candidate_memory.get())
        : std::pmr::get_default_resource();
    std::pmr::vector<std::uint8_t> defined(view->value_count, 0, scratch);
    for (std::uint32_t index = 0; index < view->parameter_count; ++index) {
        const auto& parameter = view->parameters[index];
        if ((allow_strings
                ? parameter.scalar_type > VJ_CPP_SCALAR_NULLABLE_HANDLE
                : parameter.scalar_type > VJ_CPP_SCALAR_INT &&
                    parameter.scalar_type != VJ_CPP_SCALAR_FLOAT) ||
            (parameter.value != std::numeric_limits<std::uint32_t>::max() &&
             parameter.value >= view->value_count) ||
            (parameter.value != std::numeric_limits<std::uint32_t>::max() &&
             defined[parameter.value])) {
            error = "typed-slot CFG parameter is invalid or duplicated";
            return std::nullopt;
        }
        const auto type = static_cast<ScalarType>(parameter.scalar_type);
        function.parameters.push_back({parameter.value, type, parameter.local_slot});
        if (parameter.value != std::numeric_limits<std::uint32_t>::max()) {
            value_types[parameter.value] = type;
            defined[parameter.value] = true;
        }
    }

    if (lazy_declaration) {
        Function::CandidateVector<std::optional<ScalarType>> local_types(view->local_count,
            std::nullopt, ComponentCandidateAllocator<std::optional<ScalarType>>{candidate_memory});
        for (const auto& parameter : function.parameters) {
            if (parameter.local_slot >= local_types.size() ||
                (local_types[parameter.local_slot].has_value() &&
                 local_types[parameter.local_slot] != parameter.type)) {
                error = "typed-slot lazy function parameter local is invalid";
                return std::nullopt;
            }
            local_types[parameter.local_slot] = parameter.type;
        }
        function.local_types.assign(std::make_move_iterator(local_types.begin()),
            std::make_move_iterator(local_types.end()));
        function.body_materialized = false;
        return function;
    }

    auto topology = CheckedCfgTopology::build(
        std::span<const VjCppScalarCfgBlock>(view->blocks, view->block_count), view->entry_block, error,
        candidate_memory);
    if (!topology) return std::nullopt;
    // Cleanup bodies are lowered into the same checked function table but
    // have a void joined-return boundary.  Mark their admitted CFG regions so
    // artifact re-admission does not apply the enclosing function's result
    // type to a cleanup-only return block.
    std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>> cleanup_blocks(
        topology->size(), 0, ComponentCandidateAllocator<std::uint8_t>{candidate_memory});
    if (view->cleanup_regions) {
        for (std::uint32_t region_index = 0; region_index < view->cleanup_region_count; ++region_index) {
            const auto& region = view->cleanup_regions[region_index];
            if (region.site_identity == std::numeric_limits<std::uint32_t>::max()) continue;
            if (region.site_identity != region_index || region.body_block >= topology->size()) {
                error = "typed-slot CFG cleanup region identity or body block is invalid";
                return std::nullopt;
            }
            std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>> pending{
                ComponentCandidateAllocator<std::uint32_t>{candidate_memory}};
            pending.push_back(region.body_block);
            while (!pending.empty()) {
                const auto block_id = pending.back();
                pending.pop_back();
                if (cleanup_blocks[block_id]) continue;
                cleanup_blocks[block_id] = true;
                for (const auto successor : topology->successors(block_id))
                    if (successor != CheckedCfgTopology::absent) pending.push_back(successor);
            }
        }
    }
    function.blocks.reserve(view->block_count);
    for (std::uint32_t index = 0; index < view->block_count; ++index) {
        const auto& block = view->blocks[index];
        if (!cfg_valid_slice(block.first_instruction, block.instruction_count,
                         view->instruction_count)) {
            error = "typed-slot CFG block identity or instruction range is invalid";
            return std::nullopt;
        }
        CfgBlock copy{
            .id = block.id,
            .instructions = CfgBlock::CandidateVector<Instruction>{
                ComponentCandidateAllocator<Instruction>{candidate_memory}},
            .terminator = {
                .kind = static_cast<TerminatorKind>(block.terminator.kind),
                .value = block.terminator.value,
                .first_block = block.terminator.first_block,
                .second_block = block.terminator.second_block,
                .result_type = static_cast<ScalarType>(block.terminator.result_type),
                .result_type_index = block.terminator.result_type_index,
            },
            .exception_handler = block.exception_handler,
        };
        copy.instructions.reserve(block.instruction_count);
        for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
            const auto& instruction = view->instructions[block.first_instruction + offset];
            const bool is_make_closure = instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE;
            const bool is_register_cleanup = registers_checked_cleanup(instruction.opcode);
            const bool is_run_cleanup = instruction.opcode == VJ_CPP_OPCODE_RUN_CLEANUP;
            if ((instruction.opcode != VJ_CPP_OPCODE_NOT_BOOL && instruction.opcode != VJ_CPP_OPCODE_EQUAL_BOOL &&
                instruction.opcode != VJ_CPP_OPCODE_FLOAT_CONSTANT &&
                instruction.opcode != VJ_CPP_OPCODE_ADD_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_SUBTRACT_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_MULTIPLY_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_DIVIDE_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_NEGATE_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_LESS_THAN_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_EQUAL_FLOAT &&
                instruction.opcode != VJ_CPP_OPCODE_INT_TO_FLOAT &&
                !(allow_strings && (instruction.opcode == VJ_CPP_OPCODE_TASK_CLOSE ||
                    instruction.opcode == VJ_CPP_OPCODE_TASK_IS_READY ||
                    instruction.opcode == VJ_CPP_OPCODE_CATCH_VALUE ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK)) &&
                !is_register_cleanup && !is_run_cleanup &&
                !(allow_strings && (instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE)) && instruction.opcode > (allow_closures ? VJ_CPP_OPCODE_MAKE_CLOSURE :
                allow_strings ? VJ_CPP_OPCODE_CALL_INDIRECT : VJ_CPP_OPCODE_HOST_FUNCTION_ID)) ||
                (allow_strings
                    ? instruction.result_type > VJ_CPP_SCALAR_NULLABLE_HANDLE
                    : instruction.result_type > VJ_CPP_SCALAR_FUNCTION &&
                        instruction.result_type != VJ_CPP_SCALAR_FLOAT) ||
                (!is_make_closure && !is_register_cleanup &&
                 (instruction.reserved != 0 || instruction.reserved2 != 0)) ||
                (is_make_closure && !allow_closures) ||
                (is_make_closure && !cfg_valid_slice(
                    instruction.reserved, instruction.reserved2, capture_count)) ||
                (is_register_cleanup && (instruction.result != UINT32_MAX ||
                    instruction.result_type != VJ_CPP_SCALAR_VOID || instruction.reserved2 == UINT32_MAX ||
                    (instruction.right && (instruction.opcode != VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP ||
                        instruction.right > topology->size())) ||
                    instruction.immediate < 0 || static_cast<std::uint64_t>(instruction.immediate) > UINT32_MAX ||
                    instruction.first_phi_input != 0 || instruction.phi_input_count != 0 ||
                    instruction.first_call_argument != 0 || instruction.call_argument_count != 0 ||
                    !view->cleanup_regions || instruction.reserved >= view->cleanup_region_count ||
                    view->cleanup_regions[instruction.reserved].site_identity != instruction.reserved ||
                    view->cleanup_regions[instruction.reserved].body_block != static_cast<std::uint32_t>(instruction.immediate) ||
                    view->cleanup_regions[instruction.reserved].parent_block != instruction.reserved2)) ||
                (is_run_cleanup && (instruction.result != UINT32_MAX ||
                    instruction.result_type != VJ_CPP_SCALAR_VOID || instruction.immediate < 0 ||
                    instruction.immediate >= view->cleanup_region_count || !view->cleanup_regions ||
                    view->cleanup_regions[instruction.immediate].site_identity != instruction.immediate)) ||
                !cfg_valid_slice(instruction.first_phi_input, instruction.phi_input_count,
                             view->phi_input_count) ||
                !cfg_valid_slice(instruction.first_call_argument, instruction.call_argument_count,
                             view->call_argument_count)) {
                error = "typed-slot CFG instruction identity or operand range is invalid";
                return std::nullopt;
            }
            const auto opcode = static_cast<Opcode>(instruction.opcode);
            const bool is_store_local = opcode == Opcode::StoreLocal;
            const bool is_store_global = opcode == Opcode::StoreGlobal;
            const bool is_void_result =
                (opcode == Opcode::CallDirect || opcode == Opcode::CallIndirect ||
                 opcode == Opcode::CallHost || is_aggregate_primitive(opcode) || opcode == Opcode::ResumeValue) &&
                instruction.result_type == VJ_CPP_SCALAR_VOID;
            const bool metadata_only = is_register_cleanup || is_run_cleanup;
            if (((is_store_local || is_store_global || is_void_result || metadata_only) &&
                 instruction.result != std::numeric_limits<std::uint32_t>::max()) ||
                (!(is_store_local || is_store_global || is_void_result || metadata_only) &&
                 (instruction.result >= view->value_count || defined[instruction.result]))) {
                error = "typed-slot CFG result identity is invalid or duplicated";
                return std::nullopt;
            }
            Instruction item{
                .opcode = opcode,
                .result = instruction.result,
                .result_type = static_cast<ScalarType>(instruction.result_type),
                .left = instruction.left,
                .right = instruction.right,
                .local_slot = instruction.local_slot,
                .immediate = instruction.immediate,
                .target_function = instruction.target_function,
                .host_module_index = instruction.host_module_index,
                .host_function_ordinal = instruction.host_function_ordinal,
                .host_result_type_index = instruction.host_result_type_index,
                .source_module_index = instruction.source_module_index,
                .source_start = instruction.source_start,
                .source_end = instruction.source_end,
                .call_arguments = Instruction::CandidateVector<std::uint32_t>{
                    ComponentCandidateAllocator<std::uint32_t>{candidate_memory}},
                .captures = Instruction::CandidateVector<CaptureSource>{
                    ComponentCandidateAllocator<CaptureSource>{candidate_memory}},
                .incoming = Instruction::CandidateVector<PhiInput>{
                    ComponentCandidateAllocator<PhiInput>{candidate_memory}},
            };
            item.call_arguments.reserve(instruction.call_argument_count);
            item.incoming.reserve(instruction.phi_input_count);
            if (is_make_closure) item.captures.reserve(instruction.reserved2);
            if (opcode == Opcode::MakeClosure) {
                if (item.result_type != ScalarType::Function ||
                    item.target_function == std::numeric_limits<std::uint32_t>::max()) {
                    error = "typed-slot closure constructor has an invalid result or code identity";
                    return std::nullopt;
                }
                for (std::uint32_t capture = 0; capture < instruction.reserved2; ++capture) {
                    const auto& source = capture_table[instruction.reserved + capture];
                    if (source.scalar_type > VJ_CPP_SCALAR_NULLABLE_HANDLE ||
                        source.scalar_type == VJ_CPP_SCALAR_VOID || source.mode >
                            VJ_CPP_CAPTURE_SHARED_CELL) {
                        error = "typed-slot closure capture has an invalid type or mode";
                        return std::nullopt;
                    }
                    item.captures.push_back(CaptureSource{
                        .source_local_slot = source.source_local_slot,
                        .target_local_slot = source.target_local_slot,
                        .type = static_cast<ScalarType>(source.scalar_type),
                        .mode = static_cast<CaptureMode>(source.mode),
                    });
                }
            }
            if (opcode == Opcode::CallDirect || opcode == Opcode::CallIndirect ||
                opcode == Opcode::CallHost || is_aggregate_primitive(opcode)) {
                for (std::uint32_t argument = 0; argument < instruction.call_argument_count;
                     ++argument) {
                    item.call_arguments.push_back(
                        view->call_arguments[instruction.first_call_argument + argument].value);
                }
            }
            for (std::uint32_t phi = 0; phi < instruction.phi_input_count; ++phi) {
                const auto& input = view->phi_inputs[instruction.first_phi_input + phi];
                item.incoming.push_back({input.predecessor, input.value});
            }
            copy.instructions.push_back(std::move(item));
            if (!(is_store_local || is_store_global || is_void_result || metadata_only)) {
                value_types[instruction.result] = static_cast<ScalarType>(instruction.result_type);
                defined[instruction.result] = true;
            }
        }
        function.blocks.push_back(std::move(copy));
    }
    if (view->entry_block >= topology->size() ||
        (allow_strings
            ? view->result_type > VJ_CPP_SCALAR_NULLABLE_HANDLE
            : view->result_type > VJ_CPP_SCALAR_INT &&
                view->result_type != VJ_CPP_SCALAR_FLOAT)) {
        error = "typed-slot CFG entry block or return type is invalid";
        return std::nullopt;
    }

    Function::CandidateVector<std::optional<ScalarType>> local_types(function.local_count,
        std::nullopt, ComponentCandidateAllocator<std::optional<ScalarType>>{candidate_memory});
    for (const auto& parameter : function.parameters) {
        if (parameter.local_slot >= local_types.size()) {
            continue;
        }
        if (local_types[parameter.local_slot].has_value() &&
            local_types[parameter.local_slot] != parameter.type) {
            error = "typed-slot CFG parameter local slot has inconsistent type";
            return std::nullopt;
        }
        local_types[parameter.local_slot] = parameter.type;
    }
    for (const auto& block : function.blocks) {
        for (const auto& instruction : block.instructions) {
            if (instruction.opcode != Opcode::LoadLocal &&
                instruction.opcode != Opcode::StoreLocal) {
                continue;
            }
            if (instruction.local_slot >= local_types.size() ||
                (local_types[instruction.local_slot].has_value() &&
                 local_types[instruction.local_slot] != instruction.result_type)) {
                error = "typed-slot CFG local slot has inconsistent types";
                return std::nullopt;
            }
            local_types[instruction.local_slot] = instruction.result_type;
        }
    }
    const auto undefined_slot = std::find(defined.begin(), defined.end(), false);
    if (undefined_slot != defined.end()) {
        error = "typed-slot CFG contains undefined value slot " +
            std::to_string(static_cast<std::size_t>(undefined_slot - defined.begin())) +
            " of " + std::to_string(defined.size());
        return std::nullopt;
    }

    Function::CandidateVector<std::uint32_t> phi_seen{
        ComponentCandidateAllocator<std::uint32_t>{candidate_memory}};
    std::uint32_t phi_epoch = 0;
    for (const auto& block : function.blocks) {
        bool ordinary_instruction_seen = false;
        for (const auto& instruction : block.instructions) {
            if (instruction.opcode == Opcode::Phi) {
                if (ordinary_instruction_seen) {
                    error = "typed-slot CFG phi instructions must lead their block";
                    return std::nullopt;
                }
                if (phi_seen.empty()) phi_seen.resize(topology->size(), 0);
                if (++phi_epoch == 0) { std::fill(phi_seen.begin(), phi_seen.end(), 0); phi_epoch = 1; }
                const auto predecessors = topology->predecessors(block.id);
                for (const auto& incoming : instruction.incoming) {
                    if (incoming.value >= view->value_count ||
                        value_types[incoming.value] != instruction.result_type) {
                        error = "typed-slot CFG phi input is invalid or duplicated";
                        return std::nullopt;
                    }
                    if (incoming.predecessor >= topology->size() ||
                        !std::binary_search(predecessors.begin(), predecessors.end(), incoming.predecessor)) {
                        error = "typed-slot CFG phi inputs do not match predecessors";
                        return std::nullopt;
                    }
                    if (phi_seen[incoming.predecessor] == phi_epoch) {
                        error = "typed-slot CFG phi input is invalid or duplicated";
                        return std::nullopt;
                    }
                    phi_seen[incoming.predecessor] = phi_epoch;
                }
                if (instruction.incoming.size() != predecessors.size()) {
                    error = "typed-slot CFG phi inputs do not match predecessors";
                    return std::nullopt;
                }
            } else {
                ordinary_instruction_seen = true;
                const auto operand_is = [&](std::uint32_t value, ScalarType type) {
                    return value < value_types.size() && value_types[value] == type;
                };
                const bool int_binary = instruction.opcode == Opcode::AddInt ||
                    instruction.opcode == Opcode::SubtractInt ||
                    instruction.opcode == Opcode::MultiplyInt ||
                    instruction.opcode == Opcode::LessThanInt ||
                    instruction.opcode == Opcode::EqualInt;
                const bool int_unary = instruction.opcode == Opcode::NegateInt;
                const bool float_binary = instruction.opcode == Opcode::AddFloat ||
                    instruction.opcode == Opcode::SubtractFloat ||
                    instruction.opcode == Opcode::MultiplyFloat ||
                    instruction.opcode == Opcode::DivideFloat ||
                    instruction.opcode == Opcode::LessThanFloat ||
                    instruction.opcode == Opcode::EqualFloat;
                const bool float_unary = instruction.opcode == Opcode::NegateFloat;
                const bool int_to_float = instruction.opcode == Opcode::IntToFloat;
                if ((instruction.opcode == Opcode::BoolConstant &&
                     instruction.result_type != ScalarType::Bool) ||
                    (instruction.opcode == Opcode::IntConstant &&
                     instruction.result_type != ScalarType::Int) ||
                    (instruction.opcode == Opcode::FloatConstant &&
                     instruction.result_type != ScalarType::Float) ||
                    (instruction.opcode == Opcode::StringConstant &&
                     (!allow_strings || instruction.result_type != ScalarType::String)) ||
                    (instruction.opcode == Opcode::ResumeValue &&
                     static_cast<std::uint32_t>(instruction.result_type) > VJ_CPP_SCALAR_NULLABLE_HANDLE) ||
                    (int_binary && (!operand_is(instruction.left, ScalarType::Int) ||
                                    !operand_is(instruction.right, ScalarType::Int))) ||
                    (int_unary && !operand_is(instruction.left, ScalarType::Int)) ||
                    (float_binary && (!operand_is(instruction.left, ScalarType::Float) ||
                                      !operand_is(instruction.right, ScalarType::Float))) ||
                    (float_unary && !operand_is(instruction.left, ScalarType::Float)) ||
                    (int_to_float && (!operand_is(instruction.left, ScalarType::Int) ||
                                      instruction.result_type != ScalarType::Float)) ||
                    (instruction.opcode == Opcode::EqualBool &&
                     (!operand_is(instruction.left, ScalarType::Bool) ||
                      !operand_is(instruction.right, ScalarType::Bool) || instruction.result_type != ScalarType::Bool)) ||
                    (instruction.opcode == Opcode::NotBool &&
                     (!operand_is(instruction.left, ScalarType::Bool) || instruction.result_type != ScalarType::Bool)) ||
                    (instruction.opcode == Opcode::TaskClose &&
                     (!operand_is(instruction.left, ScalarType::Task) || instruction.result_type != ScalarType::Bool ||
                      !instruction.call_arguments.empty() || !instruction.incoming.empty())) ||
                    (instruction.opcode == Opcode::TaskIsReady &&
                     (!operand_is(instruction.left, ScalarType::Task) || instruction.result_type != ScalarType::Bool ||
                      !instruction.call_arguments.empty() || !instruction.incoming.empty())) ||
                    (instruction.opcode == Opcode::EventLoopNextTick &&
                     (!operand_is(instruction.left, ScalarType::Function) || instruction.result_type != ScalarType::Bool ||
                      instruction.immediate)) ||
                    (instruction.opcode == Opcode::EventLoopNextTick &&
                     (instruction.result_type != ScalarType::Bool || instruction.right ||
                      !instruction.call_arguments.empty() ||
                      !instruction.incoming.empty())) ||
                    (instruction.opcode == Opcode::EventLoopNextTickAwait &&
                     (!operand_is(instruction.left, ScalarType::Function) ||
                      instruction.result_type != ScalarType::Task || instruction.right || instruction.immediate ||
                      !instruction.call_arguments.empty() || !instruction.incoming.empty())) ||
                    (instruction.opcode == Opcode::EventLoopExternalCallback &&
                     (!operand_is(instruction.left, ScalarType::Function) || instruction.result_type != ScalarType::Bool ||
                      instruction.right || instruction.immediate || !instruction.call_arguments.empty() ||
                      !instruction.incoming.empty())) ||
                    ((instruction.opcode == Opcode::LessThanInt ||
                      instruction.opcode == Opcode::EqualInt) &&
                     instruction.result_type != ScalarType::Bool) ||
                    ((instruction.opcode == Opcode::AddInt ||
                      instruction.opcode == Opcode::SubtractInt ||
                      instruction.opcode == Opcode::MultiplyInt || int_unary) &&
                     instruction.result_type != ScalarType::Int) ||
                    ((instruction.opcode == Opcode::AddFloat ||
                      instruction.opcode == Opcode::SubtractFloat ||
                      instruction.opcode == Opcode::MultiplyFloat ||
                      instruction.opcode == Opcode::DivideFloat || float_unary) &&
                     instruction.result_type != ScalarType::Float) ||
                    ((instruction.opcode == Opcode::LessThanFloat ||
                      instruction.opcode == Opcode::EqualFloat) &&
                     instruction.result_type != ScalarType::Bool)) {
                    error = "typed-slot CFG instruction types do not match their operation";
                    return std::nullopt;
                }
                if (instruction.opcode == Opcode::FunctionId &&
                    (instruction.result_type != ScalarType::Function ||
                     instruction.immediate < 0 || instruction.left != 0 || instruction.right != 0 ||
                     static_cast<std::uint64_t>(instruction.immediate) !=
                         instruction.target_function)) {
                    error = "typed-slot CFG function identity is invalid";
                    return std::nullopt;
                }
                if (instruction.opcode == Opcode::CallDirect &&
                    (instruction.left >= value_types.size() ||
                     value_types[instruction.left] != ScalarType::Function ||
                     instruction.call_arguments.size() > std::numeric_limits<std::uint32_t>::max())) {
                    error = "typed-slot CFG direct call shape is invalid";
                    return std::nullopt;
                }
                if (instruction.opcode == Opcode::CallIndirect &&
                    (instruction.left >= value_types.size() ||
                     value_types[instruction.left] != ScalarType::Function ||
                     instruction.call_arguments.size() >
                         std::numeric_limits<std::uint32_t>::max())) {
                    error = "typed-slot CFG indirect call shape is invalid";
                    return std::nullopt;
                }
                if (is_aggregate_primitive(instruction.opcode) &&
                    !validate_aggregate_primitive(instruction,
                        [&](std::uint32_t value) -> std::optional<ScalarType> {
                            return value < value_types.size()
                                ? std::optional(value_types[value]) : std::nullopt;
                        }, error)) return std::nullopt;
                if (instruction.opcode == Opcode::CallHost &&
                    (instruction.left != 0 ||
                     instruction.call_arguments.size() >
                         std::numeric_limits<std::uint32_t>::max())) {
                    error = "typed-slot CFG host call shape is invalid";
                    return std::nullopt;
                }
                if (instruction.opcode == Opcode::LoadLocal) {
                    if (instruction.local_slot >= local_types.size() ||
                        local_types[instruction.local_slot] != instruction.result_type ||
                        !instruction.incoming.empty()) {
                        error = "typed-slot CFG local load has an invalid slot or type";
                        return std::nullopt;
                    }
                } else if (instruction.opcode == Opcode::StoreLocal) {
                    if (instruction.local_slot >= local_types.size() ||
                        !operand_is(instruction.left, instruction.result_type) ||
                        local_types[instruction.local_slot] != instruction.result_type) {
                        error = "typed-slot CFG local store has an invalid slot or type";
                        return std::nullopt;
                    }
                }
            }
        }
        const auto& term = block.terminator;
        const bool cleanup_return = cleanup_blocks[block.id] &&
            term.kind == TerminatorKind::Return &&
            term.value == std::numeric_limits<std::uint32_t>::max() &&
            term.result_type == ScalarType::Void;
        if ((term.kind == TerminatorKind::ConditionalBranch &&
             (term.value >= value_types.size() || value_types[term.value] != ScalarType::Bool)) ||
            (term.kind != TerminatorKind::Suspend && term.kind != TerminatorKind::CatchMatch && term.result_type_index != 0) ||
            (term.kind == TerminatorKind::CatchMatch && (!term.result_type_index || term.value > 2)) ||
            (term.kind == TerminatorKind::Suspend &&
             (term.value >= value_types.size() || value_types[term.value] != ScalarType::Task ||
              term.first_block >= function.blocks.size() ||
              term.second_block > 1 ||
              static_cast<std::uint32_t>(term.result_type) > VJ_CPP_SCALAR_NULLABLE_HANDLE)) ||
            (term.kind == TerminatorKind::ReturnFromCleanup && !cleanup_blocks[block.id]) ||
            ((term.kind == TerminatorKind::Return || term.kind == TerminatorKind::ReturnFromCleanup) &&
             (cleanup_return ? false : function.result_type == ScalarType::Void
                  ? term.value != std::numeric_limits<std::uint32_t>::max()
                  : term.value >= value_types.size() ||
                        value_types[term.value] != function.result_type))) {
            const auto value_type = term.value < value_types.size()
                ? static_cast<std::uint32_t>(value_types[term.value])
                : UINT32_MAX;
            error = "typed-slot CFG terminator value has an invalid type (block=" +
                std::to_string(block.id) + ", kind=" +
                std::to_string(static_cast<std::uint32_t>(term.kind)) + ", value=" +
                std::to_string(term.value) + ", valueType=" + std::to_string(value_type) +
                ", functionResult=" +
                std::to_string(static_cast<std::uint32_t>(function.result_type)) +
                ", terminatorResult=" +
                std::to_string(static_cast<std::uint32_t>(term.result_type)) + ")";
            return std::nullopt;
        }
        if (term.kind == TerminatorKind::Failure &&
            (term.value >= value_types.size() ||
             static_cast<std::uint32_t>(term.result_type) > VJ_CPP_SCALAR_NULLABLE_HANDLE ||
             value_types[term.value] != term.result_type)) {
            error = "typed-slot CFG failure value has an invalid type";
            return std::nullopt;
        }
        if (term.kind == TerminatorKind::Suspend) {
            const auto resume_index = topology->position(term.first_block);
            if (resume_index >= function.blocks.size() ||
                std::none_of(
                    function.blocks[resume_index].instructions.begin(),
                    function.blocks[resume_index].instructions.end(),
                    [&](const Instruction& instruction) {
                        return instruction.opcode == Opcode::ResumeValue &&
                            instruction.result_type == term.result_type;
                    })) {
                error = "typed-slot CFG suspension has no matching resume-value instruction";
                return std::nullopt;
            }
        }
    }
    emit("cpp.admission.cfg-copy-validate", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    if (!validate_cfg_dominance(function, *topology, error, scratch)) return std::nullopt;
    if (!validate_aggregate_borrows(function, error, scratch)) return std::nullopt;
    emit("cpp.admission.cfg-dominance-borrow", phase_started);
    function.local_types.assign(std::make_move_iterator(local_types.begin()),
        std::make_move_iterator(local_types.end()));
    // A non-lazy CFG has passed complete structural admission and owns its
    // executable body.  Persist this fact in the certificate so artifact
    // restore can distinguish a complete body from a deferred declaration.
    function.body_materialized = true;
    return function;
}

} // namespace vj::engine::cpp
#endif
