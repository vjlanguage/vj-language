#include "doctest/doctest.h"
#include "vj/checked_host_nominal_shapes.hpp"
#include "vj/checked_value_layout.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/compiler_host_contract.hpp"
#include <iostream>
#include <map>

using namespace vj::engine::cpp;

TEST_CASE("compiler host contracts retain owned parameter identities") {
    const auto* assertion = vj_compiler_host_contract(VJCompilerHostIdentity::Assert);
    REQUIRE(assertion);
    REQUIRE(assertion->parameters.size() == 2);
    CHECK(assertion->parameters.begin()[0] == VJCompilerHostType::Bool);
    CHECK(assertion->parameters.begin()[1] == VJCompilerHostType::String);

    const auto* query = vj_compiler_host_contract(VJCompilerHostIdentity::DbQueryTransactionOrNull);
    REQUIRE(query);
    REQUIRE(query->parameters.size() == 3);
    CHECK(query->parameters.begin()[0] == VJCompilerHostType::DbTransaction);
    CHECK(query->parameters.begin()[1] == VJCompilerHostType::String);
    CHECK(query->parameters.begin()[2] == VJCompilerHostType::DbSqlValues);

    const auto* handler = vj_compiler_host_type_node(VJCompilerHostType::HttpHandler);
    REQUIRE(handler);
    REQUIRE(handler->parameters.size() == 1);
    CHECK(handler->parameters.begin()[0] == VJCompilerHostType::HttpRequest);
}

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode value;
    value.kind = kind;
    value.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT)
        for (std::size_t index = 0; index < value.children.size(); ++index)
            value.field_names.emplace_back("field" + std::to_string(index));
    return value;
}

static CheckedTypeGraph graph(std::vector<CheckedTypeNode> nodes) {
    std::string error;
    auto admitted = CheckedTypeGraph::admit_owned(std::move(nodes), {0}, error);
    REQUIRE((admitted && error.empty()));
    return std::move(*admitted);
}

TEST_CASE("checked value layouts preserve canonical shapes") {
    std::string error;
    {
        auto layouts = CheckedValueLayouts::build(graph({
            node(IR_TYPE_STRUCT, {1, 2, 3}), node(IR_TYPE_I64),
            node(IR_TYPE_STRING), node(IR_TYPE_STRUCT, {1, 1})}), 64, error);
        REQUIRE((layouts && error.empty()));
        const auto& record = layouts->layouts()[0];
        REQUIRE((record.kind == ValueLayoutKind::Record && record.words == 4));
        REQUIRE((record.contains_references));
        REQUIRE((record.child_offsets.size() == 3 && record.child_offsets[0] == 0 &&
            record.child_offsets[1] == 1 && record.child_offsets[2] == 2));
        REQUIRE((layouts->layouts()[3].words == 2 && !layouts->layouts()[3].contains_references));
        const std::uint32_t values[]{0, 1, 3, 0};
        auto frame = layouts->frame(values, 11, error);
        REQUIRE((frame && frame->words == 11 && frame->values[3].offset == 7));
        REQUIRE((!layouts->frame(values, 10, error)));
        const std::uint32_t invalid[]{UINT32_MAX};
        REQUIRE((!layouts->frame(invalid, UINT32_MAX, error)));
    }
    {
        // Recursive JsonValue and JsonField retain typed array indirection.
        auto layouts = CheckedValueLayouts::build(graph({
            node(IR_TYPE_UNION, {1, 2, 3, 4, 5, 6, 7}),
            node(IR_TYPE_NULL), node(IR_TYPE_I1), node(IR_TYPE_I64), node(IR_TYPE_F64),
            node(IR_TYPE_STRING), node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {8}),
            node(IR_TYPE_STRUCT, {5, 0})}), 64, error);
        REQUIRE((layouts && error.empty()));
        const auto& json = layouts->layouts()[0];
        REQUIRE((json.kind == ValueLayoutKind::Variant && json.words == 2));
        REQUIRE((json.contains_references && json.child_offsets.size() == 7));
        for (const auto offset : json.child_offsets) REQUIRE((offset == 1));
        REQUIRE((layouts->layouts()[8].words == 3));
        REQUIRE((layouts->graph().nodes()[6].children[0] == 0));
    }
    {
        auto enumeration = node(IR_TYPE_STRUCT, {1, 2});
        enumeration.is_variant = true;
        enumeration.variant_tags = {-7, 9223372036854775807LL};
        auto layouts = CheckedValueLayouts::build(graph({enumeration,
            node(IR_TYPE_VOID), node(IR_TYPE_STRUCT, {3, 3}), node(IR_TYPE_I64)}), 64, error);
        REQUIRE((layouts && layouts->layouts()[0].words == 3));
        REQUIRE((!layouts->layouts()[0].contains_references));
        REQUIRE((layouts->graph().nodes()[0].variant_tags == enumeration.variant_tags));
        auto optional = CheckedValueLayouts::build(graph({node(IR_TYPE_NULLABLE, {1}),
            node(IR_TYPE_STRUCT, {2, 2}), node(IR_TYPE_I64)}), 64, error);
        REQUIRE((optional && optional->layouts()[0].words == 3));
    }
    {
        REQUIRE((!CheckedValueLayouts::build(graph({node(IR_TYPE_STRUCT, {0})}), 64, error)));
        REQUIRE((error.find("by-value cycle") != std::string::npos));
        REQUIRE((!CheckedValueLayouts::build(graph({node(IR_TYPE_STRUCT, {1}),
            node(IR_TYPE_NULLABLE, {0})}), 64, error)));
        auto task = CheckedValueLayouts::build(graph({node(IR_TYPE_TASK, {1}),
            node(IR_TYPE_STRUCT, {0})}), 64, error);
        REQUIRE((task && task->layouts()[1].words == 1)); // Completion is not inline in Task.
        auto closure = CheckedValueLayouts::build(graph({node(IR_TYPE_FUNCTION, {1}),
            node(IR_TYPE_STRUCT, {0})}), 64, error);
        REQUIRE((closure && closure->layouts()[1].words == 1));
    }
    {
        std::vector<CheckedTypeNode> nodes;
        for (std::uint32_t index = 0; index < 32; ++index)
            nodes.push_back(node(IR_TYPE_STRUCT, {index + 1, index + 1}));
        nodes.push_back(node(IR_TYPE_I64));
        REQUIRE((!CheckedValueLayouts::build(graph(std::move(nodes)), UINT32_MAX, error)));
        REQUIRE((error.find("component limit") != std::string::npos));
        REQUIRE((!CheckedValueLayouts::build(graph({node(IR_TYPE_I64)}), 0, error)));
        auto empty = CheckedValueLayouts::build(graph({node(IR_TYPE_STRUCT)}), 0, error);
        REQUIRE((empty && empty->layouts()[0].words == 0));
        REQUIRE((!CheckedValueLayouts::build(graph({node(IR_TYPE_PTR, {1}),
            node(IR_TYPE_I64)}), 64, error))); // No guessed pointer ownership.
    }
    {
        // Nonrecursive native traversal, no per-shape flattened reference map.
        std::vector<CheckedTypeNode> nodes;
        for (std::uint32_t index = 0; index < 512; ++index)
            nodes.push_back(node(IR_TYPE_STRUCT, {index + 1}));
        nodes.push_back(node(IR_TYPE_STRING));
        auto layouts = CheckedValueLayouts::build(graph(std::move(nodes)), 64, error);
        REQUIRE((layouts && layouts->layouts()[0].words == 1));
        REQUIRE((layouts->layouts()[0].contains_references));
    }
    {
        const ValueResourceShape database[]{ {0, VJCompilerHostType::DbDatabase} };
        auto resource = node(IR_TYPE_STRUCT, {1}); resource.name = "Database";
        resource.defining_module = "std.dbTypes"; resource.has_declaration_offset = true;
        auto input = graph({resource, node(IR_TYPE_I64)});
        auto layouts = CheckedValueLayouts::build(input, 64, error, database);
        REQUIRE((layouts && layouts->layouts()[0].kind == ValueLayoutKind::Reference));
        REQUIRE((layouts->layouts()[0].words == 1 && layouts->layouts()[0].contains_references));
        REQUIRE((layouts->layouts()[0].child_offsets.empty()));
        REQUIRE((!CheckedValueLayouts::build(input, 0, error, database)));
        const ValueResourceShape wrong_kind[]{ {0, VJCompilerHostType::HttpHeader} };
        REQUIRE((!CheckedValueLayouts::build(input, 64, error, wrong_kind)));
        const ValueResourceShape wrong_shape[]{ {1, VJCompilerHostType::DbDatabase} };
        REQUIRE((!CheckedValueLayouts::build(input, 64, error, wrong_shape)));
        const ValueResourceShape out_of_bounds[]{ {UINT32_MAX, VJCompilerHostType::DbDatabase} };
        REQUIRE((!CheckedValueLayouts::build(input, 64, error, out_of_bounds)));
        const ValueResourceShape conflict[]{ {0, VJCompilerHostType::DbDatabase}, {0, VJCompilerHostType::DbTransaction} };
        REQUIRE((!CheckedValueLayouts::build(input, 64, error, conflict)));
        auto canonical_resource = resource; canonical_resource.nominal_declaration_id = 1;
        auto aliases = graph({canonical_resource, node(IR_TYPE_I64), canonical_resource});
        REQUIRE((aliases.identity(0) == aliases.identity(2)));
        const ValueResourceShape alias_binding[]{ {2, VJCompilerHostType::DbDatabase} };
        auto propagated = CheckedValueLayouts::build(aliases, 64, error, alias_binding);
        REQUIRE((propagated && propagated->layouts()[0].resource_kind == propagated->layouts()[2].resource_kind));
        REQUIRE((propagated->layouts()[0].kind == ValueLayoutKind::Reference && propagated->layouts()[2].kind == ValueLayoutKind::Reference));
        const ValueResourceShape alias_conflict[]{ {0, VJCompilerHostType::DbDatabase}, {2, VJCompilerHostType::DbTransaction} };
        REQUIRE((!CheckedValueLayouts::build(aliases, 64, error, alias_conflict)));
        REQUIRE((vj_compiler_host_type_node(VJCompilerHostType::CryptoSigningKey)->native_resource));
        REQUIRE((vj_compiler_host_type_node(VJCompilerHostType::CryptoVerificationKey)->native_resource));
        REQUIRE((vj_compiler_host_type_node(VJCompilerHostType::HttpRouteIndex)->native_resource));
        const auto* node_value_contract = vj_compiler_host_type_node(VJCompilerHostType::NodeValue);
        REQUIRE((node_value_contract && node_value_contract->native_resource &&
            node_value_contract->kind == VJCompilerHostTypeKind::Nominal &&
            std::string_view(node_value_contract->owner_module) == "std.nodeTypesTypes" &&
            std::string_view(node_value_contract->nominal_name) == "Value"));
        REQUIRE((vj_compiler_host_source_owner(vj_node_types_host_module) ==
            std::string_view("std.nodeTypes")));
        auto node_value = node(IR_TYPE_STRUCT, {1});
        node_value.name = "Value";
        node_value.defining_module = "std.nodeTypesTypes";
        node_value.field_names[0] = "token";
        node_value.has_declaration_offset = true;
        auto node_graph = graph({node_value, node(IR_TYPE_I64)});
        const std::map<std::uint32_t, std::uint32_t> node_anchor{
            {static_cast<std::uint32_t>(VJCompilerHostType::NodeValue), 0}};
        REQUIRE((validate_host_nominal_shapes(node_graph, node_anchor, error) && error.empty()));
        auto node_layout = CheckedValueLayouts::build(node_graph, 64, error);
        REQUIRE((node_layout && node_layout->layouts()[0].resource_kind ==
            static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)));
        REQUIRE((node_layout->layouts()[0].kind == ValueLayoutKind::Reference &&
            node_layout->layouts()[0].words == 1 &&
            node_layout->layouts()[0].contains_references));
        auto wrong_field = node_value;
        wrong_field.field_names[0] = "reference";
        REQUIRE((!validate_host_nominal_shapes(
            graph({wrong_field, node(IR_TYPE_I64)}), node_anchor, error)));
        auto wrong_field_type = node(IR_TYPE_STRUCT, {1});
        wrong_field_type.name = "Value";
        wrong_field_type.defining_module = "std.nodeTypes";
        wrong_field_type.field_names[0] = "token";
        wrong_field_type.has_declaration_offset = true;
        REQUIRE((!validate_host_nominal_shapes(
            graph({wrong_field_type, node(IR_TYPE_STRING)}), node_anchor, error)));
        auto extra_field = node(IR_TYPE_STRUCT, {1, 1});
        extra_field.name = "Value";
        extra_field.defining_module = "std.nodeTypes";
        extra_field.field_names = {"token", "extra"};
        extra_field.has_declaration_offset = true;
        REQUIRE((!validate_host_nominal_shapes(
            graph({extra_field, node(IR_TYPE_I64)}), node_anchor, error)));
        auto foreign_module = node_value;
        foreign_module.defining_module = "example.nodeTypes";
        auto foreign_graph = graph({foreign_module, node(IR_TYPE_I64)});
        REQUIRE((validate_host_nominal_shapes(foreign_graph, node_anchor, error)));
        auto foreign_layout = CheckedValueLayouts::build(foreign_graph, 64, error);
        REQUIRE((foreign_layout && foreign_layout->layouts()[0].resource_kind == 0 &&
            foreign_layout->layouts()[0].kind == ValueLayoutKind::Record));
        REQUIRE((!vj_compiler_host_type_node(VJCompilerHostType::JsonField)->native_resource));
        std::array<VJCompilerHostTypeNode, 1> invalid{VJCompilerHostTypeNode{VJCompilerHostTypeKind::Int, {}, {}, nullptr, nullptr, true}};
        REQUIRE((!vj_compiler_host_type_graph_valid(invalid)));
    }
    {
        auto memory = std::make_shared<ComponentCandidateMemory>(1024 * 1024);
        auto candidate_graph = graph({node(IR_TYPE_STRUCT, {1, 2}), node(IR_TYPE_I64),
            node(IR_TYPE_STRING)}).clone_into(memory);
        auto layouts = CheckedValueLayouts::build(std::move(candidate_graph), 64, error, {}, memory);
        REQUIRE((layouts && error.empty() && memory->reserved_bytes() > 0));
        layouts.reset();
        REQUIRE((memory->reserved_bytes() == 0));

        auto denied_memory = std::make_shared<ComponentCandidateMemory>(0);
        bool rejected = false;
        try {
            (void)CheckedValueLayouts::build(graph({node(IR_TYPE_STRUCT, {1}), node(IR_TYPE_I64)}),
                64, error, {}, denied_memory);
        } catch (const ComponentCandidateMemory::LimitExceeded&) {
            rejected = true;
        }
        REQUIRE((rejected && denied_memory->reserved_bytes() == 0));
    }
    {
        auto built = CheckedValueLayouts::build(graph({node(IR_TYPE_STRUCT, {1}),
            node(IR_TYPE_STRING)}), 64, error);
        REQUIRE((built && error.empty()));
        auto owner = std::make_shared<const CheckedValueLayouts>(std::move(*built));
        const std::uint32_t words[]{1, 2};
        const std::uint32_t shared[]{1};
        auto memory = std::make_shared<ComponentCandidateMemory>(1024);
        auto frame = ComponentFrameLayout::freeze(owner, words, 64, error, shared, memory);
        REQUIRE((frame && error.empty() && memory->reserved_bytes() > 0));
        frame.reset();
        REQUIRE((memory->reserved_bytes() == 0));

        auto denied = std::make_shared<ComponentCandidateMemory>(0);
        bool rejected = false;
        try { (void)ComponentFrameLayout::freeze(owner, words, 64, error, shared, denied); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { rejected = true; }
        REQUIRE((rejected && denied->reserved_bytes() == 0));
    }
    std::cout << "checked value layout structural gates passed\n";
}
