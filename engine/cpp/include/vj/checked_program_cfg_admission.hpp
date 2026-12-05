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
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory_resource>
#include <span>

namespace vj::engine::cpp {

// Stage every allocating operation before moving facts out of private graphs.
// Callers prepare this result before committing any generation proof fields.
template<class FunctionAllocator>
[[nodiscard]] inline CheckedStorageTypeRows extract_cfg_storage_types(
    std::vector<Function, FunctionAllocator>& functions,
    std::shared_ptr<ComponentCandidateMemory> memory = {}) {
    CheckedStorageTypeRows result{ComponentCandidateAllocator<CheckedStorageTypeRow>{memory}};
    result.reserve(functions.size());
    const ComponentCandidateAllocator<ScalarType> row_allocator{memory};
    const bool transfer_rows = !memory && std::all_of(functions.begin(), functions.end(),
        [&](const Function& function) { return function.value_types.get_allocator() == row_allocator; });
    for (auto& function : functions) {
        if (transfer_rows)
            result.emplace_back(std::move(function.value_types), row_allocator);
        else
            result.emplace_back(function.value_types.begin(), function.value_types.end(), row_allocator);
    }
    return result;
}

[[nodiscard]] inline bool can_reuse_admitted_program_body(
    const CheckedFunctionTables& body, std::size_t index, std::size_t function_count,
    const FunctionRows* reusable_functions,
    std::span<const std::uint8_t> rewritten_functions,
    const CheckedStorageTypeRows* reusable_storage = nullptr) noexcept {
    if (!reusable_functions || reusable_functions->size() != function_count ||
        rewritten_functions.size() != function_count || index >= function_count ||
        rewritten_functions[index]) return false;
    const auto& admitted = (*reusable_functions)[index];
    const auto value_type_count = reusable_storage && reusable_storage->size() == function_count
        ? (*reusable_storage)[index].size() : admitted.value_types.size();
    return admitted.body_materialized &&
        body.descriptor.entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY &&
        body.descriptor.entry_block == admitted.entry_block &&
        admitted.value_count == body.descriptor.value_count &&
        admitted.local_count == body.descriptor.local_count &&
        value_type_count == body.descriptor.value_count &&
        admitted.local_types.size() == body.descriptor.local_count;
}

template<class FunctionAllocator>
[[nodiscard]] inline CheckedStorageTypeRows extract_cfg_storage_types(
    const std::vector<Function, FunctionAllocator>& functions,
    std::shared_ptr<ComponentCandidateMemory> memory = {}) {
    CheckedStorageTypeRows result{ComponentCandidateAllocator<CheckedStorageTypeRow>{memory}};
    result.reserve(functions.size());
    for (const auto& function : functions) {
        CheckedStorageTypeRow row{ComponentCandidateAllocator<ScalarType>{memory}};
        row.assign(function.value_types.begin(), function.value_types.end());
        result.push_back(std::move(row));
    }
    return result;
}

// Verification graphs are ephemeral views reconstructed from canonical bodies.
// Linked publication may pass its freshly constructed graphs internally; no
// source owner or artifact retains/transports a second Function graph.
enum class CfgAdmissionMode { Source, ImageRestore, ExactSourceRepublish };

template <CfgAdmissionMode mode>
[[nodiscard]] inline std::optional<FunctionRows> admit_program_functions_mode(
    const CheckedProgramTables& tables, std::string& error,
    CheckedTypeTransferResult* admitted_types = nullptr,
    CheckedAggregateLayoutPlan* admitted_layouts = nullptr,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    CheckedTypeTransferResult* precomputed_types = nullptr,
    FunctionRows* precomputed_functions = nullptr,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource(),
    std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
    const FunctionRows* reusable_functions = nullptr,
    std::span<const std::uint8_t> rewritten_functions = {},
    const CheckedTypeTransferResult* reusable_types = nullptr,
    const FunctionRows* prior_functions = nullptr,
    const CheckedStorageTypeRows* reusable_storage = nullptr,
    CheckedAggregateLayoutPlan* private_admitted_layouts = nullptr,
    const std::function<bool()>& cancelled = {}) {
    constexpr bool image_restore = mode == CfgAdmissionMode::ImageRestore;
    constexpr bool exact_source_republish = mode == CfgAdmissionMode::ExactSourceRepublish;
    if (candidate_memory) scratch = candidate_memory.get();
    const auto cancellation_requested = [&] {
        if (!cancelled || !cancelled()) return false;
        error = "optimized publication cancelled";
        return true;
    };
    if (cancellation_requested()) return std::nullopt;
    const auto emit = [&](const char* phase, const auto started) noexcept {
        if (trace) trace(trace_context, phase, std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count());
    };
    using Clock = std::chrono::steady_clock;
    auto phase_started = trace ? Clock::now() : Clock::time_point{};
    if (!validate_program_metadata(tables, error, scratch) ||
        !validate_host_nominal_shapes(tables.checked_types_, tables.host_nominals_, error)) return std::nullopt;
    emit("cpp.admission.metadata-host", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    FunctionRows functions{ComponentCandidateAllocator<Function>{candidate_memory}};
    if constexpr (image_restore || exact_source_republish) {
        if (!precomputed_types) {
            error = image_restore ? "image admission requires authenticated type facts" :
                "source republication requires authenticated type facts";
            return std::nullopt;
        }
    }
    // A linked image may carry a live admission graph as a shortcut, but that
    // graph is only reusable when every body still owns its dense scalar facts.
    // Older/linker-produced graphs can legitimately omit value_types; feeding
    // those into program-wide host-call admission turns a valid argument into
    // a false out-of-range failure. Fall back to canonical CFG admission and
    // keep the authenticated transfer facts for the image boundary.
    const bool reuse_live_functions = (image_restore || exact_source_republish) && precomputed_functions &&
        precomputed_functions->size() == tables.functions_.size() &&
        std::all_of(precomputed_functions->begin(), precomputed_functions->end(),
            [](const Function& function) {
                return function.value_types.size() == function.value_count;
            });
    if constexpr (exact_source_republish) {
        if (!reuse_live_functions) {
            error = "source republication requires the exact admitted function rows";
            return std::nullopt;
        }
    }
    if (reuse_live_functions) {
        // These rows were admitted against the exact tables passed by the
        // internal linker or the private optimized publication.
        functions = std::move(*precomputed_functions);
    } else {
        Clock::duration cloned_rows{};
        Clock::duration rebuilt_rows{};
        functions.reserve(tables.functions_.size());
        for (std::size_t index = 0; index < tables.functions_.size(); ++index) {
            const auto& body = tables.functions_[index];
            const auto row_started = trace && reusable_functions ? Clock::now() : Clock::time_point{};
            if (can_reuse_admitted_program_body(body, index, tables.functions_.size(),
                    reusable_functions, rewritten_functions, reusable_storage)) {
                functions.push_back(clone_candidate_function((*reusable_functions)[index], candidate_memory));
                if (reusable_storage && reusable_storage->size() == tables.functions_.size()) {
                    const auto& storage = (*reusable_storage)[index];
                    functions.back().value_types.assign(storage.begin(), storage.end());
                }
                if (trace) cloned_rows += Clock::now() - row_started;
                continue;
            }
            const auto view = body.view();
            if constexpr (image_restore) {
                if (view.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
                    error = "image admission requires complete canonical bodies";
                    return std::nullopt;
                }
                if (body.value_type_roots.size() != view.value_count ||
                    body.local_type_roots.size() != view.local_count) {
                    error = "image admission requires dense canonical type roots";
                    return std::nullopt;
                }
            }
            Function::CandidateVector<ScalarType> value_types{
                ComponentCandidateAllocator<ScalarType>{candidate_memory}};
            auto function = admit_cfg_function(&view, error, value_types, true,
                tables.captures_.data(), static_cast<std::uint32_t>(tables.captures_.size()), true,
                trace, trace_context, candidate_memory);
            if (!function) {
                error = std::string{tables.function_names_[index].data(), tables.function_names_[index].size()} + ": " + error; return std::nullopt;
            }
            // Source publication may carry an authenticated lazy declaration.
            // Its semantic body was checked before admission; executable CFG
            // validation runs when the deferred body is materialized.
            function->value_types = std::move(value_types);
            functions.push_back(std::move(*function));
            if (trace && reusable_functions) rebuilt_rows += Clock::now() - row_started;
        }
        if (trace && reusable_functions) {
            using Milliseconds = std::chrono::duration<double, std::milli>;
            trace(trace_context, "cpp.admission.function-row-clone", Milliseconds(cloned_rows).count());
            trace(trace_context, "cpp.admission.function-row-rebuild", Milliseconds(rebuilt_rows).count());
        }
    }
    emit(reuse_live_functions ? "cpp.admission.functions-moved" :
        (reusable_functions ? "cpp.admission.functions-row-reuse" :
            "cpp.admission.functions-rebuilt"), phase_started);
    emit("cpp.admission.functions", phase_started);
    if (cancellation_requested()) return std::nullopt;
    phase_started = trace ? Clock::now() : Clock::time_point{};
    // Structural admission knows lazy parameters, while the canonical source
    // declaration also owns its checked capture prefix. Restore that storage
    // before strict constructor validation, for raw and relocated admission.
    for (std::size_t index = 0; index < functions.size(); ++index) {
        auto& function = functions[index];
        if (function.body_materialized) continue;
        const auto& body = tables.functions_[index];
        if (body.local_type_roots.size() != function.local_types.size()) {
            error = "lazy function requires dense canonical local prefix roots";
            return std::nullopt;
        }
        for (std::size_t slot = 0; slot < body.local_type_roots.size(); ++slot) {
            const auto root = body.local_type_roots[slot];
            if (!root) continue;
            const auto storage = checked_type_storage(tables.checked_types_, root - 1);
            if (!storage || *storage == VJ_CPP_SCALAR_VOID ||
                (function.local_types[slot] &&
                 static_cast<std::uint32_t>(*function.local_types[slot]) != *storage)) {
                error = "lazy function local prefix has an invalid canonical storage root";
                return std::nullopt;
            }
            function.local_types[slot] = static_cast<ScalarType>(*storage);
        }
    }
    if (!admit_cfg_capture_layouts(functions.size(), 0,
            [&](std::size_t i) -> Function& { return functions[i]; }, error, scratch)) return std::nullopt;
    for (const auto index : tables.initializers_)
        if (functions[index].closure_code) {
            error = "program initializer requires closure state"; return std::nullopt;
        }
    emit("cpp.admission.capture-layout", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    {
        for (std::size_t index = 0; index < functions.size(); ++index) {
            if (can_reuse_admitted_program_body(tables.functions_[index], index,
                    tables.functions_.size(), reusable_functions, rewritten_functions, reusable_storage)) continue;
            if (!admit_cfg_program_body(functions[index], index, functions.size(),
                    [&](std::size_t i) -> const Function& { return functions[i]; },
                    tables.globals_.size(), [&](std::size_t i) {
                        return static_cast<ScalarType>(tables.globals_[i].scalar_type);
                    }, error, scratch)) {
                error = std::string{tables.function_names_[index].data(), tables.function_names_[index].size()} + ": " + error; return std::nullopt;
            }
        }
    }
    emit("cpp.admission.bodies", phase_started);
    phase_started = trace ? Clock::now() : Clock::time_point{};
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const auto& anchors = tables.functions_[index];
        const auto& function = functions[index];
        const auto& graph = tables.checked_types_;
        for (const auto& block : function.blocks) {
            const auto& term = block.terminator;
            if (term.kind == TerminatorKind::CatchMatch &&
                (graph.identity(term.result_type_index - 1) != std::optional(term.result_type_index))) {
                error = "catch dispatch lacks a canonical checked type"; return std::nullopt;
            }
            for (const auto& op : block.instructions) if (op.opcode == Opcode::CatchValue) {
                const auto diagnostic = static_cast<std::uint32_t>(op.immediate);
                if (op.immediate <= 0 || op.immediate > UINT32_MAX ||
                    graph.identity(diagnostic - 1) != std::optional(diagnostic) ||
                    graph.nodes()[diagnostic - 1].kind != IR_TYPE_STRING ||
                    op.result_type == ScalarType::Void || op.result >= anchors.value_type_roots.size() ||
                    !anchors.value_type_roots[op.result]) {
                    error = "catch binding lacks an admitted payload or diagnostic shape"; return std::nullopt;
                }
            }
        }
        for (std::size_t value = 0; value < anchors.value_type_roots.size(); ++value) {
            const auto identity = anchors.value_type_roots[value];
            if (identity && checked_type_storage(tables.checked_types_, identity - 1) !=
                static_cast<uint32_t>(function.value_types[value])) {
                error = std::string{tables.function_names_[index].data(), tables.function_names_[index].size()} +
                    ": owned SSA type anchor disagrees with admitted storage"
                    " (value=" + std::to_string(value) + ", root=" + std::to_string(identity) +
                    ", anchor=" + std::to_string(checked_type_storage(tables.checked_types_, identity - 1).value_or(UINT32_MAX)) +
                    ", storage=" + std::to_string(static_cast<uint32_t>(function.value_types[value])) + ")";
                return std::nullopt;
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
    std::optional<CheckedAggregateLayoutPlan> captured_layouts;
    const bool reuse_layouts = reuse_live_functions && private_admitted_layouts;
    auto* layouts = private_admitted_layouts;
    if (!reuse_layouts) {
        captured_layouts = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error, candidate_memory);
        if (!captured_layouts) return std::nullopt;
        layouts = &*captured_layouts;
        for (const auto& function : functions)
            if (!validate_cfg_aggregate_layouts(function, layouts->descriptors(), error, scratch) ||
                !validate_cfg_host_calls(function, tables, *layouts, error, scratch)) return std::nullopt;
    }
    if (reuse_layouts) emit("cpp.admission.aggregate-host-reused", phase_started);
    emit("cpp.admission.aggregate-host", phase_started);
    if (cancellation_requested()) return std::nullopt;
    phase_started = std::chrono::steady_clock::now();
    auto transfers = [&]() -> std::optional<CheckedTypeTransferResult> {
        if constexpr (image_restore || exact_source_republish)
            return std::optional<CheckedTypeTransferResult>(std::move(*precomputed_types));
        return admit_cfg_type_transfers(tables, functions, *layouts, error, trace, trace_context,
            scratch, candidate_memory, reusable_types, rewritten_functions,
            prior_functions ? std::span<const Function>{*prior_functions} : std::span<const Function>{}, cancelled);
    }();
    if (!transfers || !validate_cfg_type_completeness(functions, *transfers, error)) return std::nullopt;
    emit("cpp.admission.type-transfer", phase_started);
    // Publish derived facts only after every body has passed admission. They
    // belong to this immutable program's graph, not a runtime type namespace.
    if (admitted_types) *admitted_types = std::move(*transfers);
    if (admitted_layouts) *admitted_layouts = std::move(*layouts);
    return functions;
}

[[nodiscard]] inline std::optional<FunctionRows> admit_program_functions(
    const CheckedProgramTables& tables, std::string& error,
    CheckedTypeTransferResult* admitted_types = nullptr,
    CheckedAggregateLayoutPlan* admitted_layouts = nullptr,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource(),
    std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
    const FunctionRows* reusable_functions = nullptr,
    std::span<const std::uint8_t> rewritten_functions = {},
    const CheckedTypeTransferResult* reusable_types = nullptr,
    const FunctionRows* prior_functions = nullptr,
    const CheckedStorageTypeRows* reusable_storage = nullptr,
    const std::function<bool()>& cancelled = {}) {
    return admit_program_functions_mode<CfgAdmissionMode::Source>(tables, error, admitted_types, admitted_layouts,
        trace, trace_context, nullptr, nullptr, scratch, std::move(candidate_memory),
        reusable_functions, rewritten_functions, reusable_types, prior_functions, reusable_storage,
        nullptr, cancelled);
}

// Product launch has a zero-argument entry contract. Complete callable graphs
// used by embedding still receive every body/type/capture check above.
[[nodiscard]] inline std::optional<FunctionRows> admit_program_cfg(
    const CheckedProgramTables& tables, std::string& error) {
    auto functions = admit_program_functions(tables, error);
    if (!functions) return std::nullopt;
    if (tables.entry_ >= functions->size()) {
        error = "program launch requires an explicit entry"; return std::nullopt;
    }
    if ((*functions)[tables.entry_].closure_code || !(*functions)[tables.entry_].parameters.empty()) {
        error = "program entry requires closure state or parameters"; return std::nullopt;
    }
    return functions;
}
} // namespace vj::engine::cpp
#endif
