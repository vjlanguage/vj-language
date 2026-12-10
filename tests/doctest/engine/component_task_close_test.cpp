#include "vj/component_job_frames.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/component_collection.hpp"
#include "doctest/doctest.h"
#include <iostream>

using namespace vj::engine::cpp;

static CheckedProgramTables tables(bool wrong_task_type = false) {
    std::string error;
    const auto node = [](IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
        CheckedTypeNode value; value.kind = kind; value.children.assign(children.begin(), children.end()); return value;
    };
    auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_I1), node(IR_TYPE_VOID),
        node(IR_TYPE_TASK, {3}), node(IR_TYPE_I64), node(IR_TYPE_FUNCTION, {1}),
        node(IR_TYPE_FUNCTION, {0, wrong_task_type ? 3u : 2u})}, {4, 5}, error);
    REQUIRE_UNARY(graph);
    CheckedProgramTables result;
    result.function_signatures_ = {*graph->identity(4), *graph->identity(5), *graph->identity(5)};
    result.function_results_ = {*graph->identity(1), *graph->identity(0), *graph->identity(0)};
    result.function_names_ = {"entry", "closeTask", "isReady"};
    result.checked_types_ = std::move(*graph);
    result.functions_.resize(3);
    auto& entry = result.functions_[0];
    entry.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    entry.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};
    for (unsigned index = 1; index < 3; ++index) {
        auto& operation = result.functions_[index];
        operation.descriptor.value_count = 2;
        operation.descriptor.local_count = 1;
        operation.descriptor.result_type = VJ_CPP_SCALAR_BOOL;
        operation.parameters = {{0, VJ_CPP_SCALAR_TASK, 0}};
        operation.instructions = {{.opcode = index == 1 ? VJ_CPP_OPCODE_TASK_CLOSE : VJ_CPP_OPCODE_TASK_IS_READY,
            .result = 1, .result_type = VJ_CPP_SCALAR_BOOL, .left = 0}};
        operation.blocks = {{.instruction_count = 1, .terminator = {
            .kind = VJ_CPP_TERMINATOR_RETURN, .value = 1, .result_type = VJ_CPP_SCALAR_BOOL}}};
    }
    return result;
}

struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* raw, const CheckedValueLayouts& shapes,
        std::uint32_t shape, VjValue value, std::string& error) {
        auto& self = *static_cast<Domain*>(raw);
        if (self.heap->shapes().get() != &shapes) { error = "foreign shapes"; return false; }
        return shapes.graph().nodes()[shape].kind == IR_TYPE_TASK
            ? self.tasks->validate(shape, value, error) : self.heap->validate(shape, value, error);
    }
};

TEST_CASE("Component Task close and readiness enforce type and lifetime requirements") {
    std::string error;
    for (unsigned invalid = 0; invalid < 4; ++invalid) {
        auto bad = tables(invalid == 3);
        if (invalid == 0) bad.functions_[1].parameters[0].scalar_type = VJ_CPP_SCALAR_INT;
        if (invalid == 1) {
            auto& body = bad.functions_[1];
            body.descriptor.value_count = 3;
            body.instructions[0].left = 2;
            body.instructions.push_back({.opcode = VJ_CPP_OPCODE_LOAD_LOCAL,
                .result = 2, .result_type = VJ_CPP_SCALAR_TASK, .local_slot = 0});
            body.blocks[0].instruction_count = 2;
        }
        if (invalid == 2) bad.functions_[1].instructions[0].result_type = VJ_CPP_SCALAR_INT;
        auto source = CheckedSourceProgram::publish_tables(std::move(bad), error);
        if (source) REQUIRE_UNARY(!CheckedComponentProgram::freeze(source, 4096, error));
        REQUIRE_UNARY(!error.empty());
    }
    auto valid = tables();
    for (unsigned index = 1; index < 3; ++index) {
        auto liveness = ComponentRootLiveness::build(valid.functions_[index], {}, error);
        REQUIRE_UNARY(liveness && liveness->blocks[0].before[0][0]);
    }
    auto source = CheckedSourceProgram::publish_tables(std::move(valid), error);
    REQUIRE_UNARY(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    REQUIRE_UNARY(program && program->ensure_function_plan(1, error) &&
        program->ensure_function_plan(2, error));
    auto shapes = program->shapes();
    auto heap = std::make_shared<ComponentHeap>(shapes, 64, 4096);
    auto tasks = ComponentTaskStore::create(shapes, 64, error);
    REQUIRE_UNARY(tasks);
    auto domain = std::make_shared<Domain>(Domain{heap, tasks});
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->arena_id(), tasks->arena_id(), domain, Domain::validate});
    REQUIRE_UNARY(heap->bind_references(refs, error) && tasks->bind_references(refs, error));
    auto roots = std::make_shared<ConstructionRoots>(refs);
    auto task = tasks->pending(*shapes->graph().identity(2), error);
    REQUIRE_UNARY(task);
    auto baseline = ComponentBaselineCode::compile(program, error);
    REQUIRE_UNARY(baseline);
    auto tiers = ComponentExecutionTiers::create(program, baseline, error);
    REQUIRE_UNARY(tiers);
    tiers->enable_native_promotion();
    for (unsigned i = 0; i <= ComponentExecutionTiers::native_promotion_threshold; ++i)
        REQUIRE_UNARY(tiers->promote_native_for_invocation(1) ==
            (i == ComponentExecutionTiers::native_promotion_threshold));
    const auto execute = [&](unsigned function, bool expected, bool native) {
        std::unique_ptr<std::FILE, decltype(&std::fclose)> output(std::tmpfile(), &std::fclose);
        REQUIRE_UNARY(output);
        auto profile = std::make_unique<ComponentCostProfile>(output.get(), +[]() -> std::uint64_t { return 0; });
        profile->bind(source->function_names());
        ComponentJobFrames frames(shapes, refs, 4096, 128, 65536, profile.get());
        auto frame = frames.push(program->functions()[function].executable->frame, error);
        REQUIRE_UNARY(frame);
        const std::uint64_t argument[]{task->task.payload};
        REQUIRE_UNARY(frames.publish(*frame, 0, argument, error));
        REQUIRE_UNARY(frames.bind_execution(*frame, program, function, error, native ? tiers : nullptr));
        REQUIRE_UNARY(frames.bind_tasks(tasks, error));
        auto boundary = frames.advance(*frame, 32, error);
        REQUIRE_UNARY(boundary && boundary->action == ComponentJobFrames::Action::Return);
        REQUIRE_UNARY((profile->counter(ComponentCostProfile::Phase::Native).calls > 0) == native);
        REQUIRE_UNARY(profile->counter(ComponentCostProfile::Phase::CheckedLoopExecution).calls > 0);
        REQUIRE_UNARY(frames.with_value(*frame, 1, [&](auto words) {
            return words.size() == 1 && words[0] == static_cast<std::uint64_t>(expected);
        }, error));
        REQUIRE_UNARY(frames.pop(*frame, error));
    };
    for (unsigned function = 1; function < 3; ++function) {
        execute(function, false, false);
        execute(function, false, true);
        ComponentJobFrames frames(shapes, refs, 4096, 128);
        auto frame = frames.push(program->functions()[function].executable->frame, error);
        REQUIRE_UNARY(frame);
        const std::uint64_t argument[]{task->task.payload};
        REQUIRE_UNARY(frames.publish(*frame, 0, argument, error));
        REQUIRE_UNARY(frames.bind_execution(*frame, program, function, error));
        REQUIRE_UNARY(!frames.advance(*frame, 32, error));
        REQUIRE_UNARY(error.find(function == 1 ? "Task close requires its bound Task owner"
            : "Task readiness requires its bound Task owner") != std::string::npos);
        REQUIRE_UNARY(tasks->state(task->task, error) == ComponentTaskStore::State::Pending);
    }
    auto result = ValueConstruction::create(shapes, roots, *shapes->graph().identity(3), error);
    REQUIRE_UNARY(result);
    const std::uint64_t payload[]{41};
    REQUIRE_UNARY(result->write({}, payload, error) && task->resolver->fulfill(*result, error));
    for (unsigned function = 1; function < 3; ++function) {
        execute(function, true, false);
        execute(function, true, true);
        execute(function, true, true);
    }
    REQUIRE_UNARY(tasks->borrow_result(task->task, [](auto words, auto&) {
        return words.size() == 1 && words[0] == 41;
    }, error));
    std::cout << "Checked Task close and readiness admission, roots, pending and terminal execution passed\n";
}
