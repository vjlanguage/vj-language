#include "doctest/doctest.h"
#include "vj/checked_type_graph.hpp"
#include "vj/checked_type_graph_linker.hpp"
#include "vj/checked_value_layout.hpp"
#include "vj/checked_function_signature_admission.hpp"
#include "vj/checked_cfg_host_admission.hpp"

#include <cstdio>
#include <vector>
#include <array>
#include <unordered_set>

using vj::engine::cpp::CheckedTypeGraph;

TEST_CASE("type graph linker relocates only declared standard library owners") {
    using namespace vj::engine::cpp;
    const auto make_graph = [](std::string_view owner) {
        CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
        CheckedTypeNode nominal; nominal.kind = IR_TYPE_STRUCT;
        nominal.name = "JsonValue"; nominal.defining_module = owner;
        nominal.has_declaration_offset = true; nominal.declaration_offset = 66;
        nominal.nominal_declaration_id = 1;
        nominal.field_names = {"value"}; nominal.children = {0};
        std::string error;
        auto graph = CheckedTypeGraph::admit_owned({integer, nominal}, {1}, error);
        REQUIRE_MESSAGE(graph, error);
        return std::move(*graph);
    };
    auto installed = make_graph("/bundle/stdlib/std/jsonValue.vj");
    auto source = make_graph("/bundle/cpp-runtime/stdlib/std/jsonValue.vj");
    const CheckedTypeGraph* graphs[]{&installed, &source};
    std::string error;
    auto unmatched = CheckedTypeGraphLinker::link(graphs, error);
    REQUIRE_MESSAGE(unmatched, error);
    CHECK_FALSE(unmatched->graph.equivalent(unmatched->remaps[0][1], unmatched->remaps[1][1]));

    const CheckedTypePathRelocations mapping{{
        "/bundle/cpp-runtime/stdlib/std/jsonValue.vj", "/bundle/stdlib/std/jsonValue.vj"}};
    const CheckedTypePathRelocations* mappings[]{nullptr, &mapping};
    auto relocated = CheckedTypeGraphLinker::link(graphs, error, {}, mappings);
    REQUIRE_MESSAGE(relocated, error);
    CHECK(relocated->graph.equivalent(relocated->remaps[0][1], relocated->remaps[1][1]));

    const CheckedTypePathRelocations wrong{{
        "/bundle/cpp-runtime/stdlib/std/jsonValue.vj", "/other/stdlib/std/jsonValue.vj"}};
    const CheckedTypePathRelocations* wrong_mappings[]{nullptr, &wrong};
    auto rejected = CheckedTypeGraphLinker::link(graphs, error, {}, wrong_mappings);
    REQUIRE_MESSAGE(rejected, error);
    CHECK_FALSE(rejected->graph.equivalent(rejected->remaps[0][1], rejected->remaps[1][1]));
}


TEST_CASE("checked type graph admits open object values") {
    Type any{};
    any.kind = TypeKind::TYPE_ANY;
    Type nullable_any = any;
    nullable_any.flags = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
    Type object{};
    object.kind = TypeKind::TYPE_OBJECT;
    Type nullable_object = object;
    nullable_object.flags = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
    const Type* roots[]{&any, &nullable_any, &object, &nullable_object};
    std::string error;
    auto source = CheckedTypeGraph::capture_source(roots, error);
    REQUIRE((source && error.empty()));
    REQUIRE((source->nodes()[source->roots()[0]].kind == IR_TYPE_ANY));
    REQUIRE((source->nodes()[source->roots()[2]].kind == IR_TYPE_ANY));
    for (const auto index : {1U, 3U}) {
        const auto& nullable = source->nodes()[source->roots()[index]];
        REQUIRE((nullable.kind == IR_TYPE_NULLABLE && nullable.children.size() == 1));
        REQUIRE((source->nodes()[nullable.children[0]].kind == IR_TYPE_ANY));
    }
}

TEST_CASE("checked host dynamic Any values use handle storage") {
    REQUIRE((vj::engine::cpp::compiler_host_storage(VJCompilerHostType::Any) ==
             vj::engine::cpp::ScalarType::Handle));
}

TEST_CASE("checked type graph preserves interface vtable identity") {
    std::string error;
    std::optional<CheckedTypeGraph> source;
    std::unordered_map<const Type*, std::uint32_t> ids;
    std::uint32_t first_id = 0, equivalent_id = 0, distinct_id = 0;
    {
        Type first{}; first.kind = TypeKind::TYPE_INTERFACE;
        first.as.interface_type.name = "Renderable";
        first.as.interface_type.name_length = 10;
        first.as.interface_type.defining_module_path = "tests/interfaces.vj";
        first.as.interface_type.declaration_offset = 31;
        first.as.interface_type.has_declaration_offset = true;
        Type equivalent = first;
        Type distinct = first;
        distinct.as.interface_type.declaration_offset = 73;
        const Type* roots[]{&first, &equivalent, &distinct};
        source = CheckedTypeGraph::capture_source(roots, error, &ids);
        REQUIRE((source && error.empty()));
        first_id = ids.at(&first);
        equivalent_id = ids.at(&equivalent);
        distinct_id = ids.at(&distinct);
        REQUIRE((source->equivalent(first_id, equivalent_id)));
        REQUIRE((!source->equivalent(first_id, distinct_id)));
        const auto& captured = source->nodes()[first_id];
        REQUIRE((vj::engine::cpp::checked_type_node_is_interface_nominal(captured)));
        REQUIRE((captured.name == "Renderable" && captured.defining_module == "tests/interfaces.vj"));
        REQUIRE((captured.declaration_offset == 31 && captured.children.size() == 1));
        REQUIRE((vj::engine::cpp::checked_type_storage(*source, first_id) ==
                 VJ_CPP_SCALAR_HANDLE));
    }
    auto rebuilt = CheckedTypeGraph::admit_owned(
        {source->nodes().begin(), source->nodes().end()},
        {source->roots().begin(), source->roots().end()}, error);
    REQUIRE((rebuilt && error.empty()));
    REQUIRE((rebuilt->identity(first_id) == source->identity(first_id)));
    REQUIRE((source->equivalent(first_id, equivalent_id)));
    REQUIRE((!source->equivalent(first_id, distinct_id)));
    auto layouts = vj::engine::cpp::CheckedValueLayouts::build(*source, 16, error);
    REQUIRE((layouts && error.empty()));
    REQUIRE((layouts->layouts()[first_id].kind == vj::engine::cpp::ValueLayoutKind::Reference));
    REQUIRE((layouts->layouts()[first_id].words == 1 &&
             layouts->layouts()[first_id].contains_references));

    IRType void_type{}; void_type.kind = IR_TYPE_VOID;
    char name[] = "Renderable";
    char module[] = "tests/interfaces.vj";
    IRType first{}; first.kind = IR_TYPE_PTR;
    first.pointer.pointee_type = &void_type;
    first.name = name; first.name_length = 10; first.defining_module_path = module;
    first.declaration_offset = 31; first.has_declaration_offset = true;
    first.metadata_kind = static_cast<std::uint8_t>(VJ_TYPE_INTERFACE + 1);
    IRType duplicate = first;
    const IRType* roots[]{&first, &duplicate};
    auto lowered = CheckedTypeGraph::capture(roots, error);
    REQUIRE((lowered && error.empty()));
    REQUIRE((vj::engine::cpp::checked_type_node_is_interface_nominal(
        lowered->nodes()[lowered->roots()[0]])));
    REQUIRE((lowered->equivalent(lowered->roots()[0], lowered->roots()[1])));
}

TEST_CASE("checked type graph preserves recursive source identity") {
    std::string error;
    {
        Type integer{}; integer.kind = TypeKind::TYPE_INT;
        Type alias{}; alias.kind = TypeKind::TYPE_ALIAS;
        alias.as.alias.is_resolved = true;
        alias.as.alias.aliased_type = &integer;
        Type optional_alias{}; optional_alias.kind = TypeKind::TYPE_ALIAS;
        optional_alias.as.alias.is_resolved = true;
        optional_alias.as.alias.aliased_type = &alias;
        optional_alias.flags = static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
        Type task{}; task.kind = TypeKind::TYPE_TASK;
        task.as.task.result_type = &optional_alias;
        const Type* roots[]{&alias, &optional_alias, &alias, &task, &optional_alias};
        std::unordered_map<const Type*, uint32_t> ids;
        auto source = CheckedTypeGraph::capture_source(roots, error, &ids);
        REQUIRE((source && error.empty()));
        REQUIRE((source->roots().size() == 5));
        REQUIRE((source->roots()[0] == source->roots()[2]));
        REQUIRE((source->roots()[1] == source->roots()[4]));
        REQUIRE((source->roots()[0] != source->roots()[1]));
        REQUIRE((ids.at(&alias) == source->roots()[0]));
        REQUIRE((ids.at(&optional_alias) == source->roots()[1]));
        const auto nullable = source->nodes()[source->roots()[1]];
        REQUIRE((nullable.kind == IR_TYPE_NULLABLE && nullable.children.size() == 1));
        REQUIRE((nullable.children[0] == source->roots()[0]));
        REQUIRE((source->nodes()[source->roots()[3]].children[0] == source->roots()[1]));
        // A later capture owns its own table, even when source addresses repeat.
        integer.kind = TypeKind::TYPE_FLOAT;
        auto second = CheckedTypeGraph::capture_source(roots, error);
        REQUIRE((second && second->nodes()[second->roots()[0]].kind == IR_TYPE_F64));
        REQUIRE((source->nodes()[source->roots()[0]].kind == IR_TYPE_I64));
    }
    {
        Type recursive{}; recursive.kind = TypeKind::TYPE_ALIAS;
        Type task{}; task.kind = TypeKind::TYPE_TASK;
        recursive.as.alias.is_resolved = true;
        recursive.as.alias.aliased_type = &task;
        task.as.task.result_type = &recursive;
        const Type* roots[]{&recursive, &task, &recursive};
        auto guarded = CheckedTypeGraph::capture_source(roots, error);
        REQUIRE((guarded && guarded->roots()[0] == guarded->roots()[1]));
        REQUIRE((guarded->nodes()[guarded->roots()[0]].children[0] == guarded->roots()[0]));
        recursive.as.alias.aliased_type = &recursive;
        std::unordered_map<const Type*, uint32_t> ids{{&task, 99}};
        REQUIRE((!CheckedTypeGraph::capture_source(roots, error, &ids)));
        REQUIRE((error == "source type contains an unguarded alias cycle"));
        REQUIRE((ids.size() == 1 && ids.at(&task) == 99));
        recursive.as.alias.is_resolved = false;
        REQUIRE((!CheckedTypeGraph::capture_source(roots, error)));
        REQUIRE((error == "source type alias is not completely checked"));
        Type variable{}; variable.kind = TypeKind::TYPE_VAR;
        const Type* unresolved[]{&variable};
        REQUIRE((!CheckedTypeGraph::capture_source(unresolved, error)));
        REQUIRE((error == "source type graph has a missing or unresolved type"));
        variable.as.var.resolved = &task;
        recursive.as.alias.is_resolved = true;
        recursive.as.alias.aliased_type = &task;
        const Type* resolved_variables[]{&variable, &variable, &recursive};
        auto resolved = CheckedTypeGraph::capture_source(resolved_variables, error);
        REQUIRE((resolved && resolved->roots()[0] == resolved->roots()[1]));
        REQUIRE((resolved->roots()[0] == resolved->roots()[2]));
    }
    std::optional<CheckedTypeGraph> owned;
    {
        IRType string{}; string.kind = IR_TYPE_STRING;
        IRType null{}; null.kind = IR_TYPE_NULL;
        IRType union_type{}; union_type.kind = IR_TYPE_UNION;
        IRType array{}; array.kind = IR_TYPE_ARRAY; array.array = {&union_type, 0, false};
        IRType* alternatives[] = {&string, &null, &array};
        union_type.union_type = {alternatives, 3};
        IRType optional{}; optional.kind = IR_TYPE_NULLABLE; optional.nullable_inner = &union_type;
        IRType record{}; record.kind = IR_TYPE_STRUCT;
        char name[] = "Record"; char module[] = "/package/record.vj"; char field[] = "value";
        char* names[] = {field}; IRType* fields[] = {&optional};
        record.name = name; record.name_length = 6; record.defining_module_path = module;
        record.has_declaration_offset = true; record.declaration_offset = 42;
        record.struct_type = {fields, 1, names};
        IRType* arguments[] = {&union_type}; record.nominal_type_args = arguments;
        record.nominal_type_arg_count = 1;
        // Capture must not follow borrowed compiler-only metadata.
        record.semantic_type = reinterpret_cast<const Type*>(1);
        record.metadata_declaration = reinterpret_cast<const void*>(1);
        const IRType* roots[] = {&record, &union_type, &record};
        owned = CheckedTypeGraph::capture(roots, error);
        REQUIRE((owned && error.empty()));
        REQUIRE((owned->roots()[0] == owned->roots()[2]));
        name[0] = 'X'; field[0] = 'X'; module[0] = 'X';
    }
    const auto nodes = owned->nodes();
    const auto& record = nodes[owned->roots()[0]];
    REQUIRE((record.name == "Record" && record.defining_module == "/package/record.vj"));
    REQUIRE((record.field_names[0] == "value" && record.declaration_offset == 42));
    const auto sum_id = owned->roots()[1];
    REQUIRE((record.nominal_arguments[0] == sum_id));
    REQUIRE((nodes[record.children[0]].kind == IR_TYPE_NULLABLE));
    REQUIRE((nodes[record.children[0]].children[0] == sum_id));
    const auto& sum = nodes[sum_id];
    REQUIRE((sum.children.size() == 3 && nodes[sum.children[1]].kind == IR_TYPE_NULL));
    REQUIRE((nodes[sum.children[2]].children[0] == sum_id));
    auto moved = std::move(*owned);
    REQUIRE((moved.nodes()[moved.roots()[0]].name == "Record"));
    auto graph_memory = std::make_shared<vj::engine::cpp::ComponentCandidateMemory>(1U << 20);
    auto candidate_graph = moved.clone_into(graph_memory);
    const auto& candidate_record = candidate_graph.nodes()[candidate_graph.roots()[0]];
    REQUIRE((candidate_record.name.get_allocator().resource() == graph_memory.get()));
    REQUIRE((candidate_record.defining_module.get_allocator().resource() == graph_memory.get()));
    REQUIRE((candidate_record.children.get_allocator().resource() == graph_memory.get()));
    REQUIRE((candidate_record.field_names.get_allocator().resource() == graph_memory.get()));
    REQUIRE((candidate_record.field_names[0].get_allocator().resource() == graph_memory.get()));
    REQUIRE((graph_memory->reserved_bytes() > 0));
    std::printf("candidate_type_graph_bytes=%zu\n", graph_memory->reserved_bytes());
    auto assignment_graph_memory = std::make_shared<vj::engine::cpp::ComponentCandidateMemory>(1U << 20);
    CheckedTypeGraph assigned_graph{assignment_graph_memory};
    assigned_graph = candidate_graph;
    REQUIRE((assigned_graph.nodes()[assigned_graph.roots()[0]].name.get_allocator().resource() ==
        assignment_graph_memory.get()));
    auto denied_graph_memory = std::make_shared<vj::engine::cpp::ComponentCandidateMemory>(0);
    bool graph_budget_rejected = false;
    try { (void)moved.clone_into(denied_graph_memory); }
    catch (const vj::engine::cpp::ComponentCandidateMemory::LimitExceeded&) { graph_budget_rejected = true; }
    REQUIRE((graph_budget_rejected && denied_graph_memory->reserved_bytes() == 0));

    // A deep, acyclic type graph must not depend on native stack depth.
    std::vector<IRType> deep(50000);
    deep.back().kind = IR_TYPE_I64;
    for (std::size_t i = 0; i + 1 < deep.size(); ++i) {
        deep[i].kind = IR_TYPE_NULLABLE; deep[i].nullable_inner = &deep[i + 1];
    }
    const IRType* deep_roots[] = {deep.data()};
    auto large = CheckedTypeGraph::capture(deep_roots, error);
    REQUIRE((large && large->nodes().size() == deep.size()));

    IRType invalid{}; invalid.kind = static_cast<IRTypeKind>(IR_TYPE_DYNAMIC_OBJECT + 1);
    const IRType* invalid_roots[] = {&invalid};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error) && !error.empty()));
    invalid.kind = IR_TYPE_NULLABLE;
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    invalid.kind = IR_TYPE_UNION; invalid.union_type = {nullptr, 1};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    IRType* missing[] = {nullptr}; invalid.union_type = {missing, 1};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    invalid.union_type = {nullptr, 0};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    invalid.kind = IR_TYPE_FUNCTION; invalid.function = {nullptr, nullptr, 0, false};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    invalid.kind = IR_TYPE_STRUCT; invalid.struct_type = {nullptr, 1, nullptr};
    REQUIRE((!CheckedTypeGraph::capture(invalid_roots, error)));
    const IRType* absent[] = {nullptr};
    REQUIRE((!CheckedTypeGraph::capture(absent, error)));
    REQUIRE((CheckedTypeGraph::capture({}, error) && error.empty()));
    IRType integer{}; integer.kind = IR_TYPE_I64;
    IRType pointer{}; pointer.kind = IR_TYPE_PTR; pointer.pointer.pointee_type = &integer;
    IRType result{}; result.kind = IR_TYPE_VOID;
    IRType function{}; function.kind = IR_TYPE_FUNCTION;
    IRType* parameters[] = {&pointer, &integer};
    function.function = {&result, parameters, 2, true};
    const IRType* function_roots[] = {&function};
    auto signature = CheckedTypeGraph::capture(function_roots, error);
    REQUIRE((signature && error.empty()));
    const auto& fn = signature->nodes()[signature->roots()[0]];
    REQUIRE((fn.variadic && fn.children.size() == 3));
    REQUIRE((signature->nodes()[fn.children[0]].kind == IR_TYPE_VOID));
    REQUIRE((signature->nodes()[fn.children[1]].children[0] == fn.children[2]));
    IRType task{}; task.kind = IR_TYPE_TASK; task.task_result = &integer;
    IRType nested{}; nested.kind = IR_TYPE_TASK; nested.task_result = &task;
    const IRType* task_roots[] = {&task, &nested, &task};
    auto tasks = CheckedTypeGraph::capture(task_roots, error);
    REQUIRE((tasks && error.empty()));
    REQUIRE((tasks->roots()[0] == tasks->roots()[2]));
    const auto& nested_node = tasks->nodes()[tasks->roots()[1]];
    REQUIRE((nested_node.kind == IR_TYPE_TASK && nested_node.children.size() == 1));
    REQUIRE((nested_node.children[0] == tasks->roots()[0]));
    REQUIRE((tasks->nodes()[tasks->nodes()[tasks->roots()[0]].children[0]].kind == IR_TYPE_I64));
    IRType second_integer{}; second_integer.kind = IR_TYPE_I64;
    IRType second_task{}; second_task.kind = IR_TYPE_TASK; second_task.task_result = &second_integer;
    IRType text{}; text.kind = IR_TYPE_STRING;
    IRType text_task{}; text_task.kind = IR_TYPE_TASK; text_task.task_result = &text;
    const IRType* comparison_roots[] = {&task, &second_task, &text_task, &nested};
    auto comparison = CheckedTypeGraph::capture(comparison_roots, error);
    REQUIRE((comparison && comparison->roots()[0] != comparison->roots()[1]));
    REQUIRE((comparison->equivalent(comparison->roots()[0], comparison->roots()[1])));
    REQUIRE((comparison->identity(comparison->roots()[0]) == comparison->identity(comparison->roots()[1])));
    REQUIRE((!comparison->equivalent(comparison->roots()[0], comparison->roots()[2])));
    REQUIRE((!comparison->equivalent(comparison->roots()[0], comparison->roots()[3])));
    REQUIRE((!comparison->equivalent(UINT32_MAX, UINT32_MAX)));
    task.task_result = nullptr;
    REQUIRE((!CheckedTypeGraph::capture(task_roots, error)));
    task.task_result = &task;
    auto recursive_task = CheckedTypeGraph::capture(task_roots, error);
    REQUIRE((recursive_task && recursive_task->nodes()[recursive_task->roots()[0]].children[0] ==
                               recursive_task->roots()[0]));
    second_task.task_result = &second_task;
    const IRType* cyclic_roots[] = {&task, &second_task, &text_task};
    auto cyclic = CheckedTypeGraph::capture(cyclic_roots, error);
    REQUIRE((cyclic && cyclic->equivalent(cyclic->roots()[0], cyclic->roots()[1])));
    REQUIRE((!cyclic->equivalent(cyclic->roots()[0], cyclic->roots()[2])));
    IRType first_record{}; first_record.kind = IR_TYPE_STRUCT;
    IRType second_record{}; second_record.kind = IR_TYPE_STRUCT;
    IRType first_record_task{}; first_record_task.kind = IR_TYPE_TASK; first_record_task.task_result = &first_record;
    IRType second_record_task{}; second_record_task.kind = IR_TYPE_TASK; second_record_task.task_result = &second_record;
    IRType same_record_task{}; same_record_task.kind = IR_TYPE_TASK; same_record_task.task_result = &first_record;
    const IRType* nominal_roots[] = {&first_record_task, &second_record_task, &same_record_task};
    auto nominal = CheckedTypeGraph::capture(nominal_roots, error);
    REQUIRE((nominal && !nominal->equivalent(nominal->roots()[0], nominal->roots()[1])));
    REQUIRE((nominal->equivalent(nominal->roots()[0], nominal->roots()[2])));
    REQUIRE((nominal->identity(nominal->roots()[0]) != nominal->identity(nominal->roots()[1])));
    REQUIRE((!nominal->identity(UINT32_MAX)));

    // Compare every node pair against an independent graph-walk oracle.
    // Ordered multi-edge transitions exercise partition splitting beyond
    // the unary Task/nullable case, including cyclic type graphs.
    std::vector<IRType> generated(48);
    std::vector<std::array<IRType*, 2>> edges(generated.size());
    std::vector<const IRType*> generated_roots;
    std::uint32_t seed = 731;
    const auto next = [&] { seed = seed * 1664525U + 1013904223U; return seed; };
    for (std::size_t index = 0; index < generated.size(); ++index) {
        auto& type = generated[index];
        auto* first = &generated[next() % generated.size()];
        auto* second = &generated[next() % generated.size()];
        edges[index] = {first, second};
        switch (index % 7) {
        case 0: type.kind = IR_TYPE_TASK; type.task_result = first; break;
        case 1: type.kind = IR_TYPE_NULLABLE; type.nullable_inner = first; break;
        case 2: type.kind = IR_TYPE_ARRAY; type.array = {first, index % 3, true}; break;
        case 3: type.kind = IR_TYPE_UNION; type.union_type = {edges[index].data(), 2}; break;
        case 4: type.kind = IR_TYPE_FUNCTION; type.function = {first, edges[index].data(), 2, index % 2 == 0}; break;
        case 5: type.kind = IR_TYPE_I64; break;
        default: type.kind = IR_TYPE_I1; break;
        }
        generated_roots.push_back(&type);
    }
    auto generated_graph = CheckedTypeGraph::capture(generated_roots, error);
    REQUIRE((generated_graph));
    const auto oracle = [&](std::uint32_t left, std::uint32_t right) {
        const auto nodes = generated_graph->nodes();
        std::vector<std::pair<std::uint32_t, std::uint32_t>> pending{{left, right}};
        std::unordered_set<std::uint64_t> seen;
        while (!pending.empty()) {
            const auto [a, b] = pending.back(); pending.pop_back();
            if (a == b || !seen.insert((static_cast<std::uint64_t>(a) << 32) | b).second) continue;
            const auto& x = nodes[a]; const auto& y = nodes[b];
            if (x.kind != y.kind || x.array_length != y.array_length ||
                x.array_fixed_length != y.array_fixed_length || x.variadic != y.variadic ||
                x.children.size() != y.children.size()) return false;
            for (std::size_t i = 0; i < x.children.size(); ++i)
                pending.emplace_back(x.children[i], y.children[i]);
        }
        return true;
    };
    for (const auto left : generated_graph->roots())
        for (const auto right : generated_graph->roots())
            REQUIRE((generated_graph->equivalent(left, right) == oracle(left, right)));
    std::puts("Owned C++ checked type graph tests passed");
}
