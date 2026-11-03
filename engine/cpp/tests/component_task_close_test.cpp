#include "vj/component_job_frames.hpp"
#include "vj/component_baseline_code.hpp"
#include "vj/component_collection.hpp"
#include "support/require.hpp"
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
    VJ_TEST_REQUIRE(graph);
    CheckedProgramTables result;
    result.function_signatures_ = {*graph->identity(4), *graph->identity(5)};
    result.function_results_ = {*graph->identity(1), *graph->identity(0)};
    result.function_names_ = {"entry", "closeTask"};
    result.checked_types_ = std::move(*graph);
    result.functions_.resize(2);
    auto& entry = result.functions_[0];
    entry.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    entry.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};
    auto& close = result.functions_[1];
    close.descriptor.value_count = 2;
    close.descriptor.local_count = 1;
    close.descriptor.result_type = VJ_CPP_SCALAR_BOOL;
    close.parameters = {{0, VJ_CPP_SCALAR_TASK, 0}};
    close.instructions = {{.opcode = VJ_CPP_OPCODE_TASK_CLOSE, .result = 1,
        .result_type = VJ_CPP_SCALAR_BOOL, .left = 0}};
    close.blocks = {{.instruction_count = 1, .terminator = {
        .kind = VJ_CPP_TERMINATOR_RETURN, .value = 1, .result_type = VJ_CPP_SCALAR_BOOL}}};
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

int main() {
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
        if (source) VJ_TEST_REQUIRE(!CheckedComponentProgram::freeze(source, 4096, error));
        VJ_TEST_REQUIRE(!error.empty());
    }
    auto valid = tables();
    auto liveness = ComponentRootLiveness::build(valid.functions_[1], {}, error);
    VJ_TEST_REQUIRE(liveness && liveness->blocks[0].before[0][0]);
    auto source = CheckedSourceProgram::publish_tables(std::move(valid), error);
    VJ_TEST_REQUIRE(source);
    auto program = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(program && program->ensure_function_plan(1, error));
    auto shapes = program->shapes();
    auto heap = std::make_shared<ComponentHeap>(shapes, 64, 4096);
    auto tasks = ComponentTaskStore::create(shapes, 64, error);
    VJ_TEST_REQUIRE(tasks);
    auto domain = std::make_shared<Domain>(Domain{heap, tasks});
    auto refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->arena_id(), tasks->arena_id(), domain, Domain::validate});
    VJ_TEST_REQUIRE(heap->bind_references(refs, error) && tasks->bind_references(refs, error));
    auto roots = std::make_shared<ConstructionRoots>(refs);
    auto task = tasks->pending(*shapes->graph().identity(2), error);
    VJ_TEST_REQUIRE(task);
    auto baseline = ComponentBaselineCode::compile(program, error);
    VJ_TEST_REQUIRE(baseline);
    auto tiers = ComponentExecutionTiers::create(program, baseline, error);
    VJ_TEST_REQUIRE(tiers);
    tiers->enable_native_promotion();
    for (unsigned i = 0; i <= ComponentExecutionTiers::native_promotion_threshold; ++i)
        VJ_TEST_REQUIRE(tiers->promote_native_for_invocation(1) ==
            (i == ComponentExecutionTiers::native_promotion_threshold));
    const auto execute = [&](bool expected, bool native) {
        std::unique_ptr<std::FILE, decltype(&std::fclose)> output(std::tmpfile(), &std::fclose);
        VJ_TEST_REQUIRE(output);
        auto profile = std::make_unique<ComponentCostProfile>(output.get(), +[]() -> std::uint64_t { return 0; });
        profile->bind(source->function_names());
        ComponentJobFrames frames(shapes, refs, 4096, 128, 65536, profile.get());
        auto frame = frames.push(program->functions()[1].executable->frame, error);
        VJ_TEST_REQUIRE(frame);
        const std::uint64_t argument[]{task->task.payload};
        VJ_TEST_REQUIRE(frames.publish(*frame, 0, argument, error));
        VJ_TEST_REQUIRE(frames.bind_execution(*frame, program, 1, error,
            native ? tiers : nullptr));
        VJ_TEST_REQUIRE(frames.bind_tasks(tasks, error));
        auto boundary = frames.advance(*frame, 32, error);
        VJ_TEST_REQUIRE(boundary && boundary->action == ComponentJobFrames::Action::Return);
        VJ_TEST_REQUIRE((profile->counter(ComponentCostProfile::Phase::Native).calls > 0) == native);
        VJ_TEST_REQUIRE(profile->counter(ComponentCostProfile::Phase::CheckedLoopExecution).calls > 0);
        VJ_TEST_REQUIRE(frames.with_value(*frame, 1, [&](auto words) {
            return words.size() == 1 && words[0] == static_cast<std::uint64_t>(expected);
        }, error));
        VJ_TEST_REQUIRE(frames.pop(*frame, error));
    };
    execute(false, false);
    execute(false, true);
    {
        ComponentJobFrames frames(shapes, refs, 4096, 128);
        auto frame = frames.push(program->functions()[1].executable->frame, error);
        VJ_TEST_REQUIRE(frame);
        const std::uint64_t argument[]{task->task.payload};
        VJ_TEST_REQUIRE(frames.publish(*frame, 0, argument, error));
        VJ_TEST_REQUIRE(frames.bind_execution(*frame, program, 1, error));
        VJ_TEST_REQUIRE(!frames.advance(*frame, 32, error));
        VJ_TEST_REQUIRE(error.find("Task close requires its bound Task owner") != std::string::npos);
        VJ_TEST_REQUIRE(tasks->state(task->task, error) == ComponentTaskStore::State::Pending);
    }
    auto result = ValueConstruction::create(shapes, roots, *shapes->graph().identity(3), error);
    VJ_TEST_REQUIRE(result);
    const std::uint64_t payload[]{41};
    VJ_TEST_REQUIRE(result->write({}, payload, error) && task->resolver->fulfill(*result, error));
    execute(true, false);
    execute(true, true);
    execute(true, true);
    VJ_TEST_REQUIRE(tasks->borrow_result(task->task, [](auto words, auto&) {
        return words.size() == 1 && words[0] == 41;
    }, error));
    std::cout << "Checked Task close admission, roots, pending and terminal execution passed\n";
}
