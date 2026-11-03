#include "vj/checked_function_tables.hpp"
#include "vj/checked_program_tables.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <type_traits>

using namespace vj::engine::cpp;
static_assert(std::is_nothrow_move_assignable_v<CheckedFunctionTables>);

int main() {
    auto denied = std::make_shared<ComponentCandidateMemory>(0);
    CheckedFunctionTables rejected{denied};
    bool limited = false;
    try { rejected.instructions.emplace_back(); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
    assert(limited && rejected.instructions.empty() && denied->reserved_bytes() == 0);

    auto memory = std::make_shared<ComponentCandidateMemory>(4096);
    std::weak_ptr<ComponentCandidateMemory> lifetime = memory;
    {
        CheckedFunctionTables source{memory};
        source.parameters.emplace_back();
        source.blocks.emplace_back();
        source.instructions.emplace_back();
        source.phi_inputs.emplace_back();
        source.call_arguments.emplace_back();
        source.cleanup_regions.emplace_back();
        source.value_type_roots.push_back(1);
        source.local_type_roots.push_back(2);
        source.instructions[0].opcode = VJ_CPP_OPCODE_INT_CONSTANT;
        auto destination = std::make_shared<ComponentCandidateMemory>(4096);
        const auto source_bytes = memory->reserved_bytes();
        {
            auto migrated = source.clone_into(destination);
            assert(migrated.instructions.get_allocator().memory() == destination);
            assert(migrated.blocks.get_allocator().memory() == destination);
            assert(migrated.instructions[0].opcode == VJ_CPP_OPCODE_INT_CONSTANT);
            assert(destination->reserved_bytes() > 0 && memory->reserved_bytes() == source_bytes);
        }
        assert(destination->reserved_bytes() == 0);
        bool clone_limited = false;
        try { (void)source.clone_into(denied); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { clone_limited = true; }
        assert(clone_limited && denied->reserved_bytes() == 0);
        assert(source.instructions[0].opcode == VJ_CPP_OPCODE_INT_CONSTANT);
        CheckedFunctionTables pinned = source;
        assert(pinned.instructions.get_allocator().memory() == memory);
        assert(pinned.parameters.get_allocator().memory() == memory && pinned.blocks.get_allocator().memory() == memory);
        assert(pinned.phi_inputs.get_allocator().memory() == memory && pinned.call_arguments.get_allocator().memory() == memory);
        assert(pinned.cleanup_regions.get_allocator().memory() == memory && pinned.value_type_roots.get_allocator().memory() == memory);
        assert(pinned.local_type_roots.get_allocator().memory() == memory);
        assert(pinned.instructions[0].opcode == VJ_CPP_OPCODE_INT_CONSTANT);
        CheckedFunctionTables published;
        published = std::move(source);
        assert(published.instructions.get_allocator().memory() == memory);
        memory.reset();
        assert(!lifetime.expired());
    }
    assert(lifetime.expired());

    CheckedProgramTables tables;
    tables.entry_ = 3;
    const std::string long_function_name(128, 'n');
    const std::string long_source_path(160, 'p');
    tables.function_names_.emplace_back(std::string_view{long_function_name}, ComponentCandidateAllocator<char>{});
    tables.function_source_offsets_.push_back(19);
    tables.function_source_paths_.emplace_back(std::string_view{long_source_path}, ComponentCandidateAllocator<char>{});
    tables.host_nominals_.emplace(3, 7);
    tables.host_signatures_.emplace(5, 11);
    tables.function_signatures_.push_back(11);
    tables.function_results_.push_back(7);
    tables.globals_.push_back({1, 1, {}});
    tables.global_types_.push_back(13);
    tables.global_bindings_.emplace_back();
    tables.initializers_.push_back(0);
    tables.captures_.push_back({1, 2, 3, 4});
    tables.capture_types_.push_back(19);
    tables.functions_.emplace_back();
    tables.functions_[0].instructions.emplace_back();
    auto target = std::make_shared<ComponentCandidateMemory>(4096);
    auto captured = tables.clone_function_rows_into(target);
    assert(captured.entry_ == 3 && captured.function_names_ == tables.function_names_);
    assert(captured.host_nominals_ == tables.host_nominals_);
    assert(captured.host_signatures_ == tables.host_signatures_);
    assert(captured.host_nominals_.get_allocator().memory() == target);
    assert(captured.host_signatures_.get_allocator().memory() == target);
    assert(captured.function_source_offsets_ == tables.function_source_offsets_);
    assert(captured.function_source_paths_ == tables.function_source_paths_);
    assert(captured.function_names_.get_allocator().memory() == target);
    assert(captured.function_names_[0].get_allocator().memory() == target);
    assert(std::string_view{captured.function_names_[0]} == long_function_name);
    assert(captured.function_source_offsets_.get_allocator().memory() == target);
    assert(captured.function_source_paths_.get_allocator().memory() == target);
    assert(captured.function_source_paths_[0].get_allocator().memory() == target);
    assert(std::string_view{captured.function_source_paths_[0]} == long_source_path);
    std::cout << "candidate_function_name_path_clone_bytes=" << target->reserved_bytes() << '\n';
    assert(captured.function_signatures_ == tables.function_signatures_);
    assert(captured.function_signatures_.get_allocator().memory() == target);
    assert(captured.function_results_ == tables.function_results_);
    assert(captured.function_results_.get_allocator().memory() == target);
    assert(captured.globals_.size() == tables.globals_.size());
    assert(captured.globals_[0].scalar_type == tables.globals_[0].scalar_type);
    assert(captured.globals_[0].initialized == tables.globals_[0].initialized);
    assert(captured.globals_.get_allocator().memory() == target);
    assert(captured.global_types_ == tables.global_types_);
    assert(captured.global_types_.get_allocator().memory() == target);
    assert(captured.global_bindings_ == tables.global_bindings_);
    assert(captured.global_bindings_.get_allocator().memory() == target);
    assert(captured.initializers_ == tables.initializers_);
    assert(captured.initializers_.get_allocator().memory() == target);
    assert(captured.captures_.size() == tables.captures_.size());
    assert(captured.captures_[0].source_local_slot == tables.captures_[0].source_local_slot);
    assert(captured.captures_[0].target_local_slot == tables.captures_[0].target_local_slot);
    assert(captured.captures_[0].scalar_type == tables.captures_[0].scalar_type);
    assert(captured.captures_[0].mode == tables.captures_[0].mode);
    assert(captured.captures_.get_allocator().memory() == target);
    assert(captured.capture_types_ == tables.capture_types_);
    assert(captured.capture_types_.get_allocator().memory() == target);
    assert(captured.capture_types_ == tables.capture_types_);
    assert(captured.functions_.get_allocator().memory() == target);
    assert(captured.functions_[0].instructions.get_allocator().memory() == target);
    CheckedProgramTables map_source;
    map_source.host_nominals_.emplace(3, 7);
    map_source.host_signatures_.emplace(5, 11);
    auto map_budget = std::make_shared<ComponentCandidateMemory>(4096);
    auto map_clone = map_source.clone_function_rows_into(map_budget);
    const auto host_map_bytes = map_budget->reserved_bytes();
    assert(map_clone.host_nominals_.get_allocator().memory() == map_budget);
    assert(map_clone.host_signatures_.get_allocator().memory() == map_budget);
    const auto structural_bytes = host_map_bytes + 2 * sizeof(uint32_t) + 2 * sizeof(CheckedProgramTables::CandidateString) +
        sizeof(uint64_t) + sizeof(VjCppScalarCfgGlobal) + sizeof(CheckedGlobalBinding) +
        3 * sizeof(uint32_t) + sizeof(VjCppScalarCfgCapture) + sizeof(CheckedFunctionTables) +
        sizeof(VjCppScalarCfgInstruction);
    assert(target->reserved_bytes() > structural_bytes + long_function_name.size() + long_source_path.size());
    const auto candidate_string_payload_bytes = target->reserved_bytes() - structural_bytes;
    assert(target->reserved_bytes() > 0 && tables.functions_[0].instructions.size() == 1);
    std::cout << "candidate_function_index_bytes=" << 2 * sizeof(uint32_t) << '\n';
    std::cout << "candidate_function_provenance_row_bytes=" << 2 * sizeof(std::string) + sizeof(uint64_t) << '\n';
    std::cout << "candidate_function_container_row_bytes=" << sizeof(CheckedFunctionTables) << '\n';
    std::cout << "candidate_program_metadata_row_bytes=" << sizeof(VjCppScalarCfgGlobal) +
        sizeof(CheckedGlobalBinding) + 2 * sizeof(uint32_t) << '\n';
    std::cout << "candidate_capture_rows_bytes=" << sizeof(VjCppScalarCfgCapture) + sizeof(uint32_t) << '\n';
    std::cout << "candidate_host_map_bytes=" << host_map_bytes << '\n';
    std::cout << "candidate_function_string_payload_bytes=" << candidate_string_payload_bytes << '\n';
    std::cout << "candidate_index_reserved_bytes=" << target->reserved_bytes() << '\n';
    bool snapshot_limited = false;
    try { (void)tables.clone_function_rows_into(denied); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { snapshot_limited = true; }
    assert(snapshot_limited && denied->reserved_bytes() == 0);
    auto top_level_partial_budget = std::make_shared<ComponentCandidateMemory>(sizeof(uint32_t));
    bool top_level_limit_hit = false;
    try { (void)tables.clone_function_rows_into(top_level_partial_budget); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { top_level_limit_hit = true; }
    assert(top_level_limit_hit && top_level_partial_budget->reserved_bytes() == 0);

    CheckedFunctionTables cleanup_source;
    VjCppScalarCfgBlock cleanup_block{};
    cleanup_block.instruction_count = 1;
    cleanup_source.blocks.push_back(cleanup_block);
    VjCppScalarCfgInstruction cleanup_instruction{};
    cleanup_instruction.opcode = VJ_CPP_OPCODE_REGISTER_CLEANUP;
    cleanup_instruction.reserved = 1;
    cleanup_instruction.immediate = 17;
    cleanup_instruction.reserved2 = 3;
    cleanup_source.instructions.push_back(cleanup_instruction);
    const auto source_view = cleanup_source.view();
    assert(source_view.cleanup_region_count == 2);
    assert(source_view.cleanup_regions[0].site_identity == UINT32_MAX);
    assert(source_view.cleanup_regions[1].site_identity == 1);
    assert(source_view.cleanup_regions[1].body_block == 17);
    assert(source_view.cleanup_regions[1].parent_block == 3);

    auto cleanup_budget = std::make_shared<ComponentCandidateMemory>(4096);
    {
        auto cleanup_clone = cleanup_source.clone_into(cleanup_budget);
        assert(cleanup_clone.cleanup_regions.size() == 2);
        assert(cleanup_clone.derived_cleanup_regions.empty());
        assert(cleanup_clone.cleanup_regions.get_allocator().memory() == cleanup_budget);
        const auto clone_view = cleanup_clone.view();
        assert(clone_view.cleanup_region_count == source_view.cleanup_region_count);
        for (std::size_t i = 0; i < clone_view.cleanup_region_count; ++i) {
            assert(clone_view.cleanup_regions[i].site_identity == source_view.cleanup_regions[i].site_identity);
            assert(clone_view.cleanup_regions[i].body_block == source_view.cleanup_regions[i].body_block);
            assert(clone_view.cleanup_regions[i].parent_block == source_view.cleanup_regions[i].parent_block);
        }
        assert(cleanup_budget->reserved_bytes() >= 2 * sizeof(VjCppScalarCfgCleanupRegion));
        std::cout << "candidate_cleanup_clone_reserved_bytes=" << cleanup_budget->reserved_bytes() << '\n';
        std::cout << "candidate_cleanup_region_bytes=" << 2 * sizeof(VjCppScalarCfgCleanupRegion) << '\n';
    }
    assert(cleanup_budget->reserved_bytes() == 0);

    const auto pre_cleanup_bytes = sizeof(VjCppScalarCfgBlock) + sizeof(VjCppScalarCfgInstruction);
    auto cleanup_limited_budget = std::make_shared<ComponentCandidateMemory>(pre_cleanup_bytes);
    bool cleanup_limit_hit = false;
    try { (void)cleanup_source.clone_into(cleanup_limited_budget); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { cleanup_limit_hit = true; }
    assert(cleanup_limit_hit && cleanup_limited_budget->reserved_bytes() == 0);
}
