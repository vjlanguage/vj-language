#include "doctest/doctest.h"
#include "vj/checked_component_program.hpp"
#include "vj/checked_program_tables_linker.hpp"
#include "vj/component_frame.hpp"
#include "vj/value_construction.hpp"
#include <iostream>

using namespace vj::engine::cpp;

TEST_CASE("host signatures link across package-local nominal identities") {
    const auto make_package = [](std::uint32_t declaration, bool incompatible) {
        CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
        CheckedTypeNode object; object.kind = IR_TYPE_STRUCT; object.children = {0};
        object.field_names = {"token"}; object.name = "JsonObject";
        object.defining_module = "std.jsonValue"; object.has_declaration_offset = true;
        object.declaration_offset = declaration;
        object.nominal_declaration_id = declaration;
        CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION;
        signature.children = {incompatible ? 0u : 1u};
        std::string error;
        auto graph = CheckedTypeGraph::admit_owned({integer, object, signature}, {1, 2}, error);
        REQUIRE(graph);
        CheckedProgramTables tables;
        tables.checked_types_ = std::move(*graph);
        tables.entry_ = UINT32_MAX;
        tables.host_nominals_.emplace(static_cast<std::uint32_t>(VJCompilerHostType::JsonObject), 1);
        tables.host_signatures_.emplace(static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonObjectCreate), 2);
        return tables;
    };
    auto first = make_package(1, false);
    auto second = make_package(2, false);
    const CheckedProgramTables* packages[] = {&first, &second};
    std::string error;
    const CheckedTypeGraph* graphs[] = {&first.checked_types_, &second.checked_types_};
    auto linked_graph = CheckedTypeGraphLinker::link(graphs, error);
    REQUIRE(linked_graph);
    CHECK_FALSE(linked_graph->graph.equivalent(linked_graph->remaps[0][2], linked_graph->remaps[1][2]));
    CheckedTypeGraphRemaps remaps;
    auto linked = CheckedProgramTablesLinker::link(packages, error, &remaps);
    REQUIRE_MESSAGE(linked, error);
    CHECK(linked->checked_types_.equivalent(remaps[0][1], remaps[1][1]));
    auto layouts = CheckedAggregateLayoutPlan::capture(linked->checked_types_, error);
    REQUIRE_MESSAGE(layouts, error);
    CHECK(layouts->layout(remaps[0][1]) == layouts->layout(remaps[1][1]));
    auto invalid = make_package(3, true);
    packages[1] = &invalid;
    CHECK_FALSE(CheckedProgramTablesLinker::link(packages, error));
}

TEST_CASE("checked component program freezes validated execution plans") {
    std::string error;
    REQUIRE((!CheckedComponentProgram::freeze({}, 64, error)));
    CheckedTypeNode integer; integer.kind = IR_TYPE_I64;
    CheckedTypeNode signature; signature.kind = IR_TYPE_FUNCTION; signature.children = {0};
    CheckedTypeNode callee_signature; callee_signature.kind = IR_TYPE_FUNCTION; callee_signature.children = {0, 0};
    CheckedTypeNode database; database.kind = IR_TYPE_STRUCT; database.children = {0};
    database.field_names = {"token"}; database.name = "Database";
    database.defining_module = "std.dbTypes"; database.has_declaration_offset = true;
    database.nominal_declaration_id = 1;
    auto lookalike = database; lookalike.defining_module = "application"; lookalike.nominal_declaration_id = 2;
    auto graph = CheckedTypeGraph::admit_owned({integer, signature, callee_signature, database, lookalike}, {1, 2, 3, 4}, error); REQUIRE((graph));
    const auto integer_word = *graph->identity(0), signature_word = *graph->identity(1), callee_word = *graph->identity(2);
    CheckedProgramTables tables;
    tables.checked_types_ = std::move(*graph);
    tables.host_nominals_.emplace(static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase), 3);
    tables.function_signatures_ = {signature_word, callee_word}; tables.function_results_ = {integer_word, integer_word};
    tables.function_names_ = {"entry", "identity"}; tables.functions_.resize(2);
    auto& body = tables.functions_[0];
    body.descriptor.value_count = 3; body.descriptor.result_type = VJ_CPP_SCALAR_INT;
    body.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT, .result=0,
        .result_type=VJ_CPP_SCALAR_INT, .immediate=42},
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID, .result=1, .result_type=VJ_CPP_SCALAR_FUNCTION, .immediate=1, .target_function=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT, .result=2, .result_type=VJ_CPP_SCALAR_INT, .left=1, .target_function=1, .call_argument_count=1}};
    body.call_arguments = {{0}};
    body.blocks = {{.instruction_count=3, .terminator={.kind=VJ_CPP_TERMINATOR_RETURN,
        .value=2, .result_type=VJ_CPP_SCALAR_INT}}};
    auto& callee = tables.functions_[1];
    callee.descriptor.value_count = 1; callee.descriptor.local_count = 1; callee.descriptor.result_type = VJ_CPP_SCALAR_INT;
    callee.parameters = {{0, VJ_CPP_SCALAR_INT, 0}};
    callee.blocks = {{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN, .value=0, .result_type=VJ_CPP_SCALAR_INT}}};
    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::cerr << error << '\n';
    REQUIRE((source && source->admitted_types().values[0][0] == integer_word));
    {
        using Binding = CheckedPackageUnit::Binding;
        CheckedPackageId package{};
        auto memory = std::make_shared<ComponentCandidateMemory>(1024 * 1024);
        {
            CheckedPackageUnit::CandidateVector<Binding> rows{
                ComponentCandidateAllocator<Binding>{memory}};
            rows.push_back({901, 0});
            CheckedPackageUnit::CandidateVector<CheckedGlobalBinding> globals{
                ComponentCandidateAllocator<CheckedGlobalBinding>{memory}};
            auto view = CheckedPackageUnit::create_view(package, source, std::move(rows), error,
                std::move(globals), memory);
            REQUIRE((view && error.empty() && memory->reserved_bytes() > 0));
            view.reset();
        }
        REQUIRE((memory->reserved_bytes() == 0));

        auto bounded = std::make_shared<ComponentCandidateMemory>(sizeof(Binding));
        bool rejected = false;
        {
            CheckedPackageUnit::CandidateVector<Binding> rows{
                ComponentCandidateAllocator<Binding>{bounded}};
            rows.push_back({901, 0});
            CheckedPackageUnit::CandidateVector<CheckedGlobalBinding> globals{
                ComponentCandidateAllocator<CheckedGlobalBinding>{bounded}};
            try {
                (void)CheckedPackageUnit::create_view(package, source, std::move(rows), error,
                    std::move(globals), bounded);
            } catch (const ComponentCandidateMemory::LimitExceeded&) {
                rejected = true;
            }
            REQUIRE((rejected && bounded->reserved_bytes() == 0));
        }
        REQUIRE((bounded->reserved_bytes() == 0));
    }
    REQUIRE((!CheckedComponentProgram::freeze(source, 0, error)));
    auto program = CheckedComponentProgram::freeze(source, 64, error); REQUIRE((program));
    {
        auto memory = std::make_shared<ComponentCandidateMemory>(1024 * 1024);
        const std::uint32_t frame_words[]{integer_word, integer_word};
        auto frame = ComponentFrameLayout::freeze(program->shapes(), frame_words, 64, error, {}, memory);
        REQUIRE((frame && error.empty()));
        const ComponentParameter parameters[]{{0, 1}};
        auto target = ComponentCallTarget::freeze(frame, callee_word, parameters, error);
        REQUIRE((target && error.empty() && memory->reserved_bytes() > 0));
        const std::uint32_t arguments[]{0};
        auto site = ComponentCallSite::freeze_caller(frame, callee_word, arguments, 1,
            error, target);
        REQUIRE((site && error.empty() && site->argument_count() == 1));
        site.reset();
        target.reset();
        frame.reset();
        REQUIRE((memory->reserved_bytes() == 0));
    }
    REQUIRE((program->shapes()->layouts()[3].kind == ValueLayoutKind::Reference));
    REQUIRE((program->shapes()->layouts()[3].resource_kind == static_cast<std::uint32_t>(VJCompilerHostType::DbDatabase)));
    REQUIRE((program->shapes()->layouts()[4].kind == ValueLayoutKind::Record));
    REQUIRE((program->shapes()->layouts()[4].resource_kind == 0));
    REQUIRE((program->functions().size() == 2 && program->functions()[0].local_base == 3));
    REQUIRE((program->functions()[0].signature == signature_word && program->functions()[0].completion == integer_word));
    REQUIRE((program->direct_sites().size() == 1 && program->direct_sites()[0].target == 1));
    REQUIRE((program->direct_sites()[0].instruction == 2 && program->direct_sites()[0].function_value == 1));
    // Ordinary publication admits descriptors and stable site slots only.
    // Frames, operation plans, and call-site objects are materialized by the
    // caller/target demand gates, so an unentered callee must remain empty.
    REQUIRE((!program->functions()[0].executable));
    REQUIRE((!program->functions()[1].executable));
    REQUIRE((!program->direct_sites()[0].site));
    REQUIRE((program->ensure_function_plan(0, error)));
    REQUIRE((program->ensure_call_sites(0, error)));
    REQUIRE((program->direct_sites()[0].site));
    REQUIRE((program->functions()[0].executable));
    REQUIRE((!program->functions()[1].executable));
    REQUIRE((program->ensure_function_plan(1, error)));
    REQUIRE((program->functions()[1].executable->frame->ranges().words == 2));
    const std::weak_ptr<const CheckedSourceProgram> retained = source;
    source.reset();
    REQUIRE((!retained.expired() && program->source()->functions()[0].instructions[0].immediate == 42));
    auto context = std::make_shared<int>(0);
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{1, 2, context,
        [](void*, const CheckedValueLayouts& owner, std::uint32_t shape, VjValue value, std::string&) {
            return owner.graph().nodes()[shape].kind == IR_TYPE_FUNCTION && value.tag == VJ_VALUE_FUNCTION_ID && value.payload == 1;
        }});
    std::shared_ptr<ComponentFrame> first(ComponentFrame::create(program->functions()[0].executable->frame, refs, error));
    auto second = ComponentFrame::create(program->functions()[0].executable->frame, refs, error);
    REQUIRE((first && second && first->layout().get() == second->layout().get()));
    const std::uint64_t value[]{42}; REQUIRE((first->publish(0, value, error)));
    const std::uint64_t function[]{1}; REQUIRE((first->publish(1, function, error)));
    std::shared_ptr<ComponentFrame> callee_frame(ComponentFrame::create(program->functions()[1].executable->frame, refs, error));
    auto roots = std::make_shared<ConstructionRoots>(refs);
    const auto& site = program->direct_sites()[0];
    REQUIRE((first->read(site.function_value, error)[0] == site.target)); // The execution owner validates target identity.
    program.reset();
    REQUIRE((retained.expired())); // Frame metadata pins shapes, not unused executable bodies.
    REQUIRE((first->read(0, error)[0] == 42 && second->layout()->ranges().words == 3));
}
