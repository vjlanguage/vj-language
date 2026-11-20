#ifdef NDEBUG
#undef NDEBUG
#endif
#include "vj/checked_storage_unit_codec.hpp"
#include "support/isolated_module_runner.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode value;
    value.kind = kind;
    value.name = kind == IR_TYPE_I64 ? "Integer" : "Entry";
    value.defining_module = "/package/main.vj";
    value.children.assign(children.begin(), children.end());
    return value;
}

static void candidate_storage_and_linked_metadata_accounting() {
    std::string error;
    auto graph = CheckedTypeGraph::admit_owned(
        {node(IR_TYPE_I64), node(IR_TYPE_FUNCTION, {0})}, {1}, error);
    assert(graph && error.empty());

    CheckedProgramTables tables;
    tables.checked_types_ = *graph;
    CheckedProgramTables::append_candidate_string(tables.function_names_, "entryPoint");
    tables.function_signatures_.push_back(*graph->identity(1));
    tables.function_results_.push_back(*graph->identity(0));
    tables.functions_.resize(1);
    tables.entry_ = 0;
    auto& body = tables.functions_.front();
    body.descriptor.entry_block = 0;
    body.descriptor.value_count = 1;
    body.descriptor.result_type = VJ_CPP_SCALAR_INT;
    body.value_type_roots.push_back(*graph->identity(0));
    body.instructions.push_back({
        .opcode = VJ_CPP_OPCODE_INT_CONSTANT,
        .result = 0,
        .result_type = VJ_CPP_SCALAR_INT,
        .immediate = 42,
    });
    body.blocks.push_back({
        .instruction_count = 1,
        .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN, .value = 0, .result_type = VJ_CPP_SCALAR_INT},
    });

    CheckedPackageId package;
    package.digest[0] = 0x51;
    const CheckedFunctionId entry{package, 0};
    CheckedFunctionExport exported{std::string(64, 'a'), "entryPoint", 0, entry};
    CheckedStorageUnitId unit_id;
    unit_id.digest[0] = 0x71;
    auto original = CheckedStorageUnit::create(unit_id, tables, {entry}, {}, {}, error, {exported});
    if (!original) std::cerr << "storage unit creation failed: " << error << '\n';
    assert(original && error.empty());
    const auto original_wire = CheckedStorageUnitCodec::encode(*original, {}, error);
    assert(original_wire && error.empty());

    auto memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
    auto candidate = CheckedStorageUnit::create_candidate(unit_id, tables, {entry}, {}, {}, error, memory, {exported});
    assert(candidate && error.empty() && candidate->same_generation(*original));
    assert(candidate->candidate_metadata_uses_resource(memory.get()));
    const auto& decoded_types = candidate->tables().checked_types_;
    for (const auto& decoded_node : decoded_types.nodes()) {
        assert(decoded_node.name.get_allocator().resource() == memory.get());
        assert(decoded_node.defining_module.get_allocator().resource() == memory.get());
        assert(decoded_node.children.get_allocator().resource() == memory.get());
        assert(decoded_node.field_names.get_allocator().resource() == memory.get());
        assert(decoded_node.nominal_arguments.get_allocator().resource() == memory.get());
        assert(decoded_node.variant_tags.get_allocator().resource() == memory.get());
    }
    assert(candidate->tables().function_names_.front().get_allocator().memory() == memory);
    const auto candidate_bytes = memory->reserved_bytes();
    const auto candidate_peak_bytes = memory->peak_reserved_bytes();
    assert(candidate_bytes > 0);
    assert(candidate_peak_bytes > candidate_bytes);
    const auto candidate_wire = CheckedStorageUnitCodec::encode(*candidate, {}, error);
    assert(candidate_wire && *candidate_wire == *original_wire && error.empty());

    auto duplicate_memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
    auto duplicate = CheckedStorageUnit::create_candidate(
        unit_id, tables, {entry}, {}, {}, error, duplicate_memory, {exported, exported});
    assert(!duplicate && error == "dependency export identity is duplicated");
    assert(duplicate_memory->reserved_bytes() == 0);

    auto malformed_export = exported;
    malformed_export.module_context.assign(64, 'g');
    auto malformed_memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
    auto malformed = CheckedStorageUnit::create_candidate(
        unit_id, tables, {entry}, {}, {}, error, malformed_memory, {malformed_export});
    assert(!malformed && error == "dependency export source identity is malformed");
    assert(malformed_memory->reserved_bytes() == 0);

    auto denied = std::make_shared<ComponentCandidateMemory>(0);
    bool rejected = false;
    try {
        (void)CheckedStorageUnit::create_candidate(unit_id, tables, {entry}, {}, {}, error, denied, {exported});
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        rejected = true;
    }
    assert(rejected && denied->reserved_bytes() == 0 && original->same_generation(*candidate));

    {
        auto metadata_memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
        CheckedLinkedProgramMetadata metadata(metadata_memory);
        std::string metadata_error;
        assert(metadata.add_package(package, metadata_error));
        assert(metadata.add_body(entry, metadata_error));
        CheckedFunctionExport metadata_export{std::string(64, 'b'), "entryPoint", 0, entry};
        assert(metadata.add_export(metadata_export, metadata_error));
        CheckedModuleOwner module_owner{package};
        module_owner.identity[0] = 1;
        module_owner.generation[0] = 1;
        assert(metadata.add_module_owner(module_owner, metadata_error));
        assert(metadata.add_relocation(
            CheckedFunctionRelocation{entry, entry, 0, 1, 0, false}, metadata_error));
        const auto metadata_bytes = metadata_memory->reserved_bytes();
        assert(metadata_bytes > 0);
        assert(metadata.find_export(std::string(64, 'b'), "entryPoint", 0) == entry);
        assert(metadata_memory->reserved_bytes() == metadata_bytes);
        {
            auto metadata_copy = metadata;
            assert(metadata_copy.candidate_memory_owner() == metadata_memory);
            assert(metadata_copy.packages().size() == 1 && metadata_copy.body_order().size() == 1);
            assert(metadata_memory->reserved_bytes() > metadata_bytes);
        }
        assert(metadata_memory->reserved_bytes() == metadata_bytes);
    }

    auto metadata_denied = std::make_shared<ComponentCandidateMemory>(0);
    bool metadata_rejected = false;
    try {
        CheckedLinkedProgramMetadata metadata(metadata_denied);
        std::string metadata_error;
        (void)metadata.add_package(package, metadata_error);
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        metadata_rejected = true;
    }
    assert(metadata_rejected && metadata_denied->reserved_bytes() == 0);

    std::size_t linked_metadata_bytes = 0;
    std::size_t linked_peak_bytes = 0;
    {
        auto linked_memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
        const std::array<CheckedStorageUnit::Owner, 1> owners{candidate};
        auto linked = CheckedStorageUnit::link(owners, error, package, nullptr, nullptr, nullptr,
            nullptr, nullptr, linked_memory);
        assert(linked && error.empty() && linked->linked_metadata());
        assert(linked->linked_metadata()->candidate_memory_owner() == linked_memory);
        assert(linked->owned_tables().function_signatures_.get_allocator().memory() == linked_memory);
        assert(linked_memory->reserved_bytes() > 0);
        linked_metadata_bytes = linked_memory->reserved_bytes();
        linked_peak_bytes = linked_memory->peak_reserved_bytes();
        assert(linked_memory->peak_reserved_bytes() > linked_metadata_bytes);
        linked.reset();
        assert(linked_memory->reserved_bytes() == 0);
    }
    {
        auto denied_link_memory = std::make_shared<ComponentCandidateMemory>(0);
        const std::array<CheckedStorageUnit::Owner, 1> owners{candidate};
        bool link_rejected = false;
        try {
            (void)CheckedStorageUnit::link(owners, error, package, nullptr, nullptr, nullptr,
                nullptr, nullptr, denied_link_memory);
        } catch (const ComponentCandidateMemory::LimitExceeded&) {
            link_rejected = true;
        }
        assert(link_rejected && denied_link_memory->reserved_bytes() == 0);
    }

    candidate.reset();
    assert(memory->reserved_bytes() == 0);
    std::cout << "candidate storage and linked metadata use the bounded resource; requested bytes="
              << candidate_bytes << "; peak requested bytes=" << candidate_peak_bytes
              << "; retained linked metadata bytes=" << linked_metadata_bytes
              << "; link-phase peak requested bytes=" << linked_peak_bytes
              << "; wire parity, rejection rollback, and release passed\n";
}

static void checked_type_comparison_spill_uses_bounded_owner() {
    constexpr std::uint32_t depth = 10;
    std::vector<CheckedTypeNode> types;
    for (const auto* root : {"/first/stdlib/http.vj", "/second/stdlib/http.vj"}) {
        CheckedTypeNode leaf;
        leaf.kind = IR_TYPE_STRUCT;
        leaf.name = "Header";
        leaf.defining_module = root;
        leaf.nominal_declaration_id = static_cast<std::uint32_t>(types.size()) + 1;
        leaf.has_declaration_offset = true;
        leaf.declaration_offset = 7;
        types.push_back(std::move(leaf));
        for (std::uint32_t index = 0; index < depth; ++index) {
            CheckedTypeNode array;
            array.kind = IR_TYPE_ARRAY;
            array.children = {static_cast<std::uint32_t>(types.size()) - 1};
            types.push_back(std::move(array));
        }
    }
    constexpr auto right_leaf = depth + 1;
    constexpr auto right_root = 2 * depth + 1;
    std::string error;
    const auto graph = CheckedTypeGraph::admit_owned(std::move(types), {depth, right_root}, error);
    assert(graph && error.empty());
    assert(!graph->equivalent(0, right_leaf));
    assert(!graph->equivalent(depth, right_root));

    const auto verify = [&](auto compare) {
        auto memory = std::make_shared<ComponentCandidateMemory>(1U << 20);
        {
            auto owned = graph->clone_into(memory);
            const auto retained = memory->reserved_bytes();
            const auto before = memory->peak_reserved_bytes();
            assert((owned.*compare)(0, right_leaf));
            assert(memory->peak_reserved_bytes() == before);
            assert((owned.*compare)(depth, right_root));
            assert(memory->peak_reserved_bytes() > before);
            assert(memory->reserved_bytes() == retained);

            auto budget = std::make_shared<ComponentCandidateMemory>(retained);
            {
                auto bounded = graph->clone_into(budget);
                assert((bounded.*compare)(0, right_leaf));
                assert(budget->reserved_bytes() == retained);
                bool rejected = false;
                try {
                    (void)(bounded.*compare)(depth, right_root);
                } catch (const ComponentCandidateMemory::LimitExceeded&) {
                    rejected = true;
                }
                assert(rejected && budget->reserved_bytes() == retained);
            }
            assert(budget->reserved_bytes() == 0);
        }
        assert(memory->reserved_bytes() == 0);
    };
    verify(&CheckedTypeGraph::structurally_equivalent);
    verify(&CheckedTypeGraph::relocatable_equivalent);
    std::cout << "Shallow comparisons allocate nothing; spilled pairs use the bounded owner and unwind\n";
}

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "checked storage candidate accounting");
    if (configured != 0) return configured;
    modules.run("candidate_storage_and_linked_metadata_accounting",
        candidate_storage_and_linked_metadata_accounting);
    modules.run("checked_type_comparison_spill_uses_bounded_owner",
        checked_type_comparison_spill_uses_bounded_owner);
    return modules.finish();
}
