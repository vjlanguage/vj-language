#include "doctest/doctest.h"
#include "vj/session_type_catalogue.hpp"
#include <array>
#include <string>

using namespace vj::engine::cpp;
TEST_CASE("session type catalogue preserves canonical identities") {
    std::string error;
    SessionTypeCatalogue owner;
    Type integer{}; integer.kind = TypeKind::TYPE_INT;
    Type boolean{}; boolean.kind = TypeKind::TYPE_BOOL;
    Type recursive{}; recursive.kind = TypeKind::TYPE_TASK;
    recursive.as.task.result_type = &recursive;
    const Type* first[]{&integer, &recursive};
    auto graph = CheckedTypeGraph::capture_source(first, error); REQUIRE((graph));
    std::vector<std::uint64_t> nominal(graph->nodes().size());
    auto candidate = owner.prepare(*graph, nominal, error); REQUIRE((candidate));
    const auto integer_id = candidate->identities()[graph->roots()[0]];
    const auto cycle_id = candidate->identities()[graph->roots()[1]];
    REQUIRE((owner.size() == 0 && !owner.node(integer_id)));
    REQUIRE((!owner.prepare(*graph, nominal, error)));
    candidate.reset(); REQUIRE((owner.size() == 0));
    candidate = owner.prepare(*graph, nominal, error); REQUIRE((candidate));
    candidate->commit(); candidate->commit(); candidate.reset();
    REQUIRE((owner.size() == 2));
    const auto* pinned = owner.node(integer_id);
    REQUIRE((owner.node(cycle_id)->children[0] == cycle_id));

    Type second_cycle{}; second_cycle.kind = TypeKind::TYPE_TASK;
    Type cycle_tail{}; cycle_tail.kind = TypeKind::TYPE_TASK;
    second_cycle.as.task.result_type = &cycle_tail;
    cycle_tail.as.task.result_type = &second_cycle;
    const Type* later[]{&boolean, &second_cycle, &integer};
    graph = CheckedTypeGraph::capture_source(later, error); REQUIRE((graph));
    nominal.assign(graph->nodes().size(), 0);
    candidate = owner.prepare(*graph, nominal, error); REQUIRE((candidate));
    REQUIRE((candidate->identities()[graph->roots()[1]] == cycle_id));
    REQUIRE((candidate->identities()[graph->roots()[2]] == integer_id));
    const auto bool_id = candidate->identities()[graph->roots()[0]];
    REQUIRE((bool_id != integer_id));
    candidate->commit(); candidate.reset(); REQUIRE((owner.size() == 3));
    REQUIRE((owner.node(integer_id) == pinned && pinned->kind == IR_TYPE_I64));

    IRType record{}; record.kind = IR_TYPE_STRUCT;
    const IRType* records[]{&record};
    auto record_graph = CheckedTypeGraph::capture(records, error); REQUIRE((record_graph));
    const std::array<std::uint64_t, 1> token{17};
    candidate = owner.prepare(*record_graph, token, error); REQUIRE((candidate));
    const auto record_id = candidate->identities()[0];
    candidate->commit(); candidate.reset();
    candidate = owner.prepare(*record_graph, token, error); REQUIRE((candidate));
    REQUIRE((candidate->identities()[0] == record_id)); candidate.reset();
    const std::array<std::uint64_t, 1> other_token{18};
    candidate = owner.prepare(*record_graph, other_token, error); REQUIRE((candidate));
    REQUIRE((candidate->identities()[0] != record_id)); candidate.reset();
    const std::array<std::uint64_t, 1> absent{0};
    REQUIRE((!owner.prepare(*record_graph, absent, error)));
    IRType field{}; field.kind = IR_TYPE_I64;
    IRType* fields[]{&field};
    char field_name[] = "value";
    char* names[]{field_name};
    record.struct_type.field_names = names;
    record.struct_type.field_types = fields; record.struct_type.field_count = 1;
    record_graph = CheckedTypeGraph::capture(records, error); REQUIRE((record_graph));
    std::vector<std::uint64_t> changed(record_graph->nodes().size()); changed[0] = 17;
    const auto before = owner.size();
    REQUIRE((!owner.prepare(*record_graph, changed, error)));
    REQUIRE((error == "accepted nominal type schema changed" && owner.size() == before));
    field_name[0] = 'V';
    record.struct_type.field_count = 0;
    record_graph = CheckedTypeGraph::capture(records, error); REQUIRE((record_graph));
    candidate = owner.prepare(*record_graph, other_token, error); REQUIRE((candidate));
    candidate->commit(); candidate.reset();
    record.struct_type.field_count = 1;
    record_graph = CheckedTypeGraph::capture(records, error); REQUIRE((record_graph));
    changed.assign(record_graph->nodes().size(), 0); changed[0] = 19;
    candidate = owner.prepare(*record_graph, changed, error); REQUIRE((candidate));
    candidate->commit(); candidate.reset();
    field_name[0] = 'v';
    record_graph = CheckedTypeGraph::capture(records, error); REQUIRE((record_graph));
    changed.assign(record_graph->nodes().size(), 0); changed[0] = 19;
    REQUIRE((!owner.prepare(*record_graph, changed, error)));
    REQUIRE((error == "accepted nominal type schema changed"));
    IRType variant{}; variant.kind = IR_TYPE_STRUCT; variant.is_checked_variant = true;
    IRType unit{}; unit.kind = IR_TYPE_VOID;
    char variant_name[] = "ready";
    IRCheckedVariantAlternative alternative{7, variant_name, &unit};
    variant.checked_variants = &alternative; variant.checked_variant_count = 1;
    const IRType* variant_roots[]{&variant};
    auto variant_graph = CheckedTypeGraph::capture(variant_roots, error); REQUIRE((variant_graph));
    std::vector<std::uint64_t> variant_tokens(variant_graph->nodes().size()); variant_tokens[0] = 20;
    candidate = owner.prepare(*variant_graph, variant_tokens, error); REQUIRE((candidate));
    candidate->commit(); candidate.reset();
    const auto variant_size = owner.size();
    alternative.tag = 8;
    variant_graph = CheckedTypeGraph::capture(variant_roots, error); REQUIRE((variant_graph));
    REQUIRE((!owner.prepare(*variant_graph, variant_tokens, error)));
    alternative.tag = 7; variant_name[0] = 'R';
    variant_graph = CheckedTypeGraph::capture(variant_roots, error); REQUIRE((variant_graph));
    REQUIRE((!owner.prepare(*variant_graph, variant_tokens, error)));
    REQUIRE((owner.size() == variant_size));
    // Dependency ordering and exact child keys must handle a deep DAG without
    // comparing each new node against the accepted same-label prefix.
    SessionTypeCatalogue deep_owner;
    std::vector<IRType> chain(2049);
    chain.back().kind = IR_TYPE_I64;
    for (std::size_t i = 0; i + 1 < chain.size(); ++i) {
        chain[i].kind = IR_TYPE_TASK; chain[i].task_result = &chain[i + 1];
    }
    const IRType* deep_roots[]{&chain[0]};
    auto deep = CheckedTypeGraph::capture(deep_roots, error); REQUIRE((deep));
    std::vector<std::uint64_t> deep_tokens(deep->nodes().size());
    auto prepared = deep_owner.prepare(*deep, deep_tokens, error); REQUIRE((prepared));
    const auto top_id = prepared->identities()[deep->roots()[0]];
    prepared->commit(); prepared.reset();
    REQUIRE((deep_owner.size() == chain.size()));
    auto id = top_id;
    for (std::size_t i = 0; i + 1 < chain.size(); ++i) {
        REQUIRE((deep_owner.node(id)->kind == IR_TYPE_TASK));
        id = deep_owner.node(id)->children[0];
    }
    REQUIRE((deep_owner.node(id)->kind == IR_TYPE_I64));
    const auto* old_top = deep_owner.node(top_id);
    const IRType* reordered[]{&chain.back(), &chain[1024], &chain[0]};
    deep = CheckedTypeGraph::capture(reordered, error); REQUIRE((deep));
    deep_tokens.assign(deep->nodes().size(), 0);
    prepared = deep_owner.prepare(*deep, deep_tokens, error); REQUIRE((prepared));
    REQUIRE((prepared->identities()[deep->roots()[2]] == top_id));
    prepared->commit(); prepared.reset();
    REQUIRE((deep_owner.size() == chain.size() && deep_owner.node(top_id) == old_top));
    // Differential identity checks use the existing checked graph partition as
    // an independent oracle, then reverse discovery order across admissions.
    SessionTypeCatalogue mixed_owner;
    std::uint32_t random = 0x91e10da5;
    const auto next = [&] { random ^= random << 13; random ^= random >> 17; random ^= random << 5; return random; };
    for (std::size_t sample = 0; sample < 12; ++sample) {
        std::vector<IRType> mixed(48);
        std::vector<const IRType*> roots;
        for (auto& type : mixed) {
            const auto kind = next() % 5;
            auto* child = &mixed[next() % mixed.size()];
            if (kind == 0) type.kind = IR_TYPE_I64;
            else if (kind == 1) type.kind = IR_TYPE_I1;
            else if (kind == 2) { type.kind = IR_TYPE_TASK; type.task_result = child; }
            else if (kind == 3) { type.kind = IR_TYPE_PTR; type.pointer.pointee_type = child; }
            else { type.kind = IR_TYPE_ARRAY; type.array.element_type = child;
                   type.array.fixed_length = true; type.array.length = next() % 4; }
            roots.push_back(&type);
        }
        auto checked = CheckedTypeGraph::capture(roots, error); REQUIRE((checked));
        std::vector<std::uint64_t> tokens(checked->nodes().size());
        auto admission = mixed_owner.prepare(*checked, tokens, error); REQUIRE((admission));
        std::vector<std::uint32_t> root_ids;
        for (auto root : checked->roots()) root_ids.push_back(admission->identities()[root]);
        for (std::size_t i = 0; i < roots.size(); ++i)
            for (std::size_t j = 0; j < roots.size(); ++j)
                REQUIRE(((root_ids[i] == root_ids[j]) == checked->equivalent(checked->roots()[i], checked->roots()[j])));
        admission->commit(); admission.reset();
        const auto accepted_size = mixed_owner.size();
        std::reverse(roots.begin(), roots.end());
        checked = CheckedTypeGraph::capture(roots, error); REQUIRE((checked));
        tokens.assign(checked->nodes().size(), 0);
        admission = mixed_owner.prepare(*checked, tokens, error); REQUIRE((admission));
        for (std::size_t i = 0; i < roots.size(); ++i)
            REQUIRE((admission->identities()[checked->roots()[i]] == root_ids[roots.size() - 1 - i]));
        admission->commit(); admission.reset();
        REQUIRE((mixed_owner.size() == accepted_size));
    }
    // One declaration supports distinct generic instances without caller-made
    // instantiation tokens. Reordered captures retain their accepted identities.
    SessionTypeCatalogue generic_owner;
    IRType int_arg{}; int_arg.kind = IR_TYPE_I64;
    IRType bool_arg{}; bool_arg.kind = IR_TYPE_I1;
    IRType* int_args[]{&int_arg}; IRType* bool_args[]{&bool_arg};
    char member_name[] = "value"; char* member_names[]{member_name};
    IRType int_box{}; int_box.kind = IR_TYPE_STRUCT;
    int_box.nominal_type_args = int_args; int_box.nominal_type_arg_count = 1;
    int_box.struct_type = IRTypeStructData{int_args, 1, member_names};
    IRType bool_box = int_box;
    bool_box.nominal_type_args = bool_args; bool_box.struct_type.field_types = bool_args;
    IRType duplicate_int_box = int_box;
    const IRType* boxes[]{&int_box, &bool_box, &duplicate_int_box};
    auto box_graph = CheckedTypeGraph::capture(boxes, error); REQUIRE((box_graph));
    const auto declaration_tokens = [](const CheckedTypeGraph& graph, std::uint64_t declaration) {
        std::vector<std::uint64_t> result(graph.nodes().size());
        for (std::size_t i = 0; i < result.size(); ++i)
            if (graph.nodes()[i].kind == IR_TYPE_STRUCT) result[i] = declaration;
        return result;
    };
    auto box_tokens = declaration_tokens(*box_graph, 81);
    auto boxes_lease = generic_owner.prepare(*box_graph, box_tokens, error); REQUIRE((boxes_lease));
    const auto int_box_id = boxes_lease->identities()[box_graph->roots()[0]];
    const auto bool_box_id = boxes_lease->identities()[box_graph->roots()[1]];
    REQUIRE((int_box_id != bool_box_id));
    REQUIRE((boxes_lease->identities()[box_graph->roots()[2]] == int_box_id));
    boxes_lease->commit(); boxes_lease.reset();
    const auto box_count = generic_owner.size();
    const IRType* reverse_boxes[]{&bool_box, &duplicate_int_box};
    box_graph = CheckedTypeGraph::capture(reverse_boxes, error); REQUIRE((box_graph));
    box_tokens = declaration_tokens(*box_graph, 81);
    boxes_lease = generic_owner.prepare(*box_graph, box_tokens, error); REQUIRE((boxes_lease));
    REQUIRE((boxes_lease->identities()[box_graph->roots()[0]] == bool_box_id));
    REQUIRE((boxes_lease->identities()[box_graph->roots()[1]] == int_box_id));
    boxes_lease->commit(); boxes_lease.reset(); REQUIRE((generic_owner.size() == box_count));
    // Changing an accepted instance's fields is not a new generic instance.
    int_box.struct_type.field_types = bool_args;
    const IRType* changed_box[]{&int_box};
    box_graph = CheckedTypeGraph::capture(changed_box, error); REQUIRE((box_graph));
    box_tokens = declaration_tokens(*box_graph, 81);
    REQUIRE((!generic_owner.prepare(*box_graph, box_tokens, error)));
    REQUIRE((error == "accepted nominal type schema changed" && generic_owner.size() == box_count));
    int_box.struct_type.field_types = int_args;
    // Recursive argument graphs compare iteratively and coinductively.
    IRType one_cycle{}; one_cycle.kind = IR_TYPE_TASK; one_cycle.task_result = &one_cycle;
    IRType cycle_first{}; cycle_first.kind = IR_TYPE_TASK;
    IRType cycle_second{}; cycle_second.kind = IR_TYPE_TASK;
    cycle_first.task_result = &cycle_second; cycle_second.task_result = &cycle_first;
    IRType* one_args[]{&one_cycle}; IRType* two_args[]{&cycle_first};
    IRType one_box = int_box; one_box.nominal_type_args = one_args;
    IRType two_box = int_box; two_box.nominal_type_args = two_args;
    const IRType* recursive_boxes[]{&one_box, &two_box};
    box_graph = CheckedTypeGraph::capture(recursive_boxes, error); REQUIRE((box_graph));
    box_tokens = declaration_tokens(*box_graph, 81);
    boxes_lease = generic_owner.prepare(*box_graph, box_tokens, error); REQUIRE((boxes_lease));
    const auto recursive_box_id = boxes_lease->identities()[box_graph->roots()[0]];
    REQUIRE((boxes_lease->identities()[box_graph->roots()[1]] == recursive_box_id));
    boxes_lease->commit(); boxes_lease.reset();
    const IRType* old_recursive_box[]{&two_box};
    box_graph = CheckedTypeGraph::capture(old_recursive_box, error); REQUIRE((box_graph));
    box_tokens = declaration_tokens(*box_graph, 81);
    boxes_lease = generic_owner.prepare(*box_graph, box_tokens, error); REQUIRE((boxes_lease));
    REQUIRE((boxes_lease->identities()[box_graph->roots()[0]] == recursive_box_id));
    boxes_lease.reset();
    // Synthetic enum payload records use the parent declaration ID and their
    // alternative ordinal, never a separately invented declaration token.
    std::vector<CheckedTypeNode> enum_nodes(4);
    for (std::size_t i = 0; i < 3; ++i) {
        enum_nodes[i].kind = IR_TYPE_STRUCT;
        enum_nodes[i].nominal_declaration_id = 1;
        enum_nodes[i].defining_module = "/fixture.vj";
        enum_nodes[i].has_declaration_offset = true;
        enum_nodes[i].declaration_offset = i;
    }
    enum_nodes[0].name = "Choice"; enum_nodes[0].is_variant = true;
    enum_nodes[0].children = {1, 2}; enum_nodes[0].field_names = {"A", "B"};
    enum_nodes[0].variant_tags = {0, 1};
    for (std::uint32_t i = 1; i < 3; ++i) {
        enum_nodes[i].name = i == 1 ? "Choice::A" : "Choice::B";
        enum_nodes[i].nominal_alternative = i - 1;
        enum_nodes[i].children = {3}; enum_nodes[i].field_names = {"value"};
    }
    enum_nodes[3].kind = IR_TYPE_I64;
    auto enum_graph = CheckedTypeGraph::admit_owned(enum_nodes, {0, 1, 2}, error); REQUIRE((enum_graph));
    auto enum_tokens = declaration_tokens(*enum_graph, 82);
    boxes_lease = generic_owner.prepare(*enum_graph, enum_tokens, error); REQUIRE((boxes_lease));
    const auto enum_id = boxes_lease->identities()[0];
    const auto first_payload = boxes_lease->identities()[1];
    const auto second_payload = boxes_lease->identities()[2];
    REQUIRE((enum_id != first_payload && first_payload != second_payload && enum_id != second_payload));
    boxes_lease->commit(); boxes_lease.reset();
    enum_graph = CheckedTypeGraph::admit_owned(std::move(enum_nodes), {2, 0, 1}, error); REQUIRE((enum_graph));
    enum_tokens = declaration_tokens(*enum_graph, 82);
    boxes_lease = generic_owner.prepare(*enum_graph, enum_tokens, error); REQUIRE((boxes_lease));
    REQUIRE((boxes_lease->identities()[0] == enum_id));
    REQUIRE((boxes_lease->identities()[1] == first_payload));
    REQUIRE((boxes_lease->identities()[2] == second_payload));
    boxes_lease.reset();
    REQUIRE((!owner.node(0) && !owner.node(UINT32_MAX)));
}
