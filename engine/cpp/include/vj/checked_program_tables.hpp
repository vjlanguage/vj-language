#ifndef VJ_CHECKED_PROGRAM_TABLES_HPP
#define VJ_CHECKED_PROGRAM_TABLES_HPP

#include "vj/checked_type_graph.hpp"
#include "vj/checked_program_literals.hpp"
#include "vj/checked_global_identity.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <functional>
#include <unordered_map>

namespace vj::engine::cpp {

// Owned, unbound compiler/decoder construction data. This transport owner does
// not authorize execution or authenticate source/host anchors. Layout plans,
// canonical representatives and runtime views are derived at admission/binding.
// No source pointer, bound heap handle or executable callback is stored here.
struct CheckedProgramTables {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    using CandidateString = ComponentCandidateString;
    template<class K, class V> using CandidateMap = std::unordered_map<K, V, std::hash<K>, std::equal_to<K>,
        ComponentCandidateAllocator<std::pair<const K, V>>>;
    CandidateMap<uint32_t, uint32_t> host_nominals_;
    CandidateMap<uint32_t, uint32_t> host_signatures_;
    CandidateVector<uint32_t> function_signatures_;
    CandidateVector<uint32_t> function_results_;
    CandidateVector<CandidateString> function_names_;
    // Diagnostic source provenance parallel to function_names_. UINT64_MAX
    // means the producer has no retained source offset for that function.
    // This is authenticated table metadata, not an execution selector.
    CandidateVector<uint64_t> function_source_offsets_;
    // Canonical package-relative module paths parallel to function_names_.
    // Empty means that the producer did not retain module provenance. Like
    // offsets, paths are diagnostic metadata and never authorize dispatch.
    CandidateVector<CandidateString> function_source_paths_;
    CandidateVector<VjCppScalarCfgGlobal> globals_;
    CandidateVector<uint32_t> global_types_; // Canonical graph identities, parallel to globals.
    // Empty only for anonymous embedding construction. Named source and units
    // retain every local global view's exact data declaration and ownership role.
    CandidateVector<CheckedGlobalBinding> global_bindings_;
    CandidateVector<uint32_t> initializers_;
    CandidateVector<VjCppScalarCfgCapture> captures_;
    CandidateVector<uint32_t> capture_types_; // Canonical declaration types, parallel to captures.
    CheckedProgramLiterals literals_;
    CheckedTypeGraph checked_types_;
    // UINT32_MAX denotes storage with no product entry (for example initializers only).
    uint32_t entry_ = 0;
    CandidateVector<CheckedFunctionTables> functions_;

    static void append_candidate_string(CandidateVector<CandidateString>& destination,
        std::string_view value) {
        destination.emplace_back(value, ComponentCandidateAllocator<char>{
            destination.get_allocator().memory()});
    }

    CheckedProgramTables() = default;
    explicit CheckedProgramTables(std::shared_ptr<ComponentCandidateMemory> memory)
        : host_nominals_(ComponentCandidateAllocator<std::pair<const uint32_t, uint32_t>>{memory}),
          host_signatures_(ComponentCandidateAllocator<std::pair<const uint32_t, uint32_t>>{memory}),
          function_signatures_(ComponentCandidateAllocator<uint32_t>{memory}),
          function_results_(ComponentCandidateAllocator<uint32_t>{memory}),
          function_names_(ComponentCandidateAllocator<CandidateString>{memory}),
          function_source_offsets_(ComponentCandidateAllocator<uint64_t>{memory}),
          function_source_paths_(ComponentCandidateAllocator<CandidateString>{memory}),
          globals_(ComponentCandidateAllocator<VjCppScalarCfgGlobal>{memory}),
          global_types_(ComponentCandidateAllocator<uint32_t>{memory}),
          global_bindings_(ComponentCandidateAllocator<CheckedGlobalBinding>{memory}),
          initializers_(ComponentCandidateAllocator<uint32_t>{memory}),
          captures_(ComponentCandidateAllocator<VjCppScalarCfgCapture>{memory}),
          capture_types_(ComponentCandidateAllocator<uint32_t>{memory}),
          literals_(memory),
          checked_types_(memory),
          functions_(ComponentCandidateAllocator<CheckedFunctionTables>{std::move(memory)}) {}

    // Copy the transport metadata normally, but allocate each function row
    // directly in the destination generation instead of copying it twice.
    [[nodiscard]] CheckedProgramTables clone_function_rows_into(
        const std::shared_ptr<ComponentCandidateMemory>& memory) const {
        CheckedProgramTables result{memory};
        result.host_nominals_ = host_nominals_;
        result.host_signatures_ = host_signatures_;
        result.function_signatures_ = function_signatures_;
        result.function_results_ = function_results_;
        result.function_names_.reserve(function_names_.size());
        for (const auto& name : function_names_)
            append_candidate_string(result.function_names_, name);
        result.function_source_offsets_ = function_source_offsets_;
        result.function_source_paths_.reserve(function_source_paths_.size());
        for (const auto& path : function_source_paths_)
            append_candidate_string(result.function_source_paths_, path);
        result.globals_ = globals_;
        result.global_types_ = global_types_;
        result.global_bindings_ = global_bindings_;
        result.initializers_ = initializers_;
        result.captures_ = captures_;
        result.capture_types_ = capture_types_;
        result.literals_ = literals_.clone_into(memory);
        result.checked_types_ = checked_types_.clone_into(memory);
        result.entry_ = entry_;
        result.functions_.reserve(functions_.size());
        for (const auto& function : functions_)
            result.functions_.push_back(function.clone_into(memory));
        return result;
    }
};
} // namespace vj::engine::cpp
#endif
