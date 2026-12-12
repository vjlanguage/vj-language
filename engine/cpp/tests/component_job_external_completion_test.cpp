#include "vj/component_job_pump.hpp"
#include "vj/component_job_runtime.hpp"
#include "vj/checked_source_program.hpp"
#include "support/require.hpp"

#include <array>
#include <iostream>
#include <span>
#include <string>
#include <vector>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result;
    result.kind = kind;
    result.children.assign(children.begin(), children.end());
    return result;
}

static std::shared_ptr<const CheckedComponentProgram> program(std::string& error) {
    auto graph = CheckedTypeGraph::admit_owned({
        node(IR_TYPE_I64),
        node(IR_TYPE_VOID),
        node(IR_TYPE_TASK, {1}),
        node(IR_TYPE_FUNCTION, {0}),
        node(IR_TYPE_FUNCTION, {2, 2}),
        node(IR_TYPE_FUNCTION, {1}),
    }, {3, 4, 5}, error);
    VJ_TEST_REQUIRE(graph);

    const auto integer = *graph->identity(0);
    const auto unit = *graph->identity(1);
    const auto task_unit = *graph->identity(2);
    CheckedProgramTables tables;
    tables.function_signatures_ = {*graph->identity(3), *graph->identity(4),
        *graph->identity(4), *graph->identity(5)};
    tables.function_results_ = {integer, unit, unit, unit};
    tables.checked_types_ = std::move(*graph);
    tables.function_names_ = {"entry", "externalAwait", "ordinaryAwait", "nextTickMarker"};
    tables.entry_ = 0;
    tables.functions_.resize(4);

    auto& entry = tables.functions_[0];
    entry.descriptor.value_count = 1;
    entry.descriptor.result_type = VJ_CPP_SCALAR_INT;
    entry.instructions = {{.opcode = VJ_CPP_OPCODE_INT_CONSTANT, .result = 0,
        .result_type = VJ_CPP_SCALAR_INT, .immediate = 0}};
    entry.blocks = {{.instruction_count = 1, .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = 0, .result_type = VJ_CPP_SCALAR_INT}}};

    for (std::uint32_t function = 1; function <= 2; ++function) {
        auto& waiter = tables.functions_[function];
        waiter.descriptor.value_count = 1;
        waiter.descriptor.local_count = 1;
        waiter.descriptor.result_type = VJ_CPP_SCALAR_VOID;
        waiter.descriptor.asynchronous = 1;
        waiter.parameters = {{0, VJ_CPP_SCALAR_TASK, 0}};
        waiter.instructions = {{.opcode = VJ_CPP_OPCODE_RESUME_VALUE,
            .result = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}};
        waiter.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_SUSPEND,
                .value = 0, .first_block = 1,
                .second_block = function == 1 ? 1u : 0u,
                .result_type = VJ_CPP_SCALAR_VOID, .result_type_index = unit}},
            {.id = 1, .instruction_count = 1, .terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
                .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};
    }

    auto& marker = tables.functions_[3];
    marker.descriptor.result_type = VJ_CPP_SCALAR_VOID;
    marker.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
        .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};

    auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
    if (!source) std::cerr << error << "\n";
    VJ_TEST_REQUIRE(source && source->product_entry_admitted());
    auto checked = CheckedComponentProgram::freeze(source, 4096, error);
    VJ_TEST_REQUIRE(checked);
    VJ_TEST_REQUIRE(checked->shapes()->graph().identity(2) == task_unit);
    return checked;
}

static void complete_root(ComponentJobScheduler& scheduler, ComponentJobScheduler::Id id,
    std::string& error) {
    auto step = scheduler.advance(id, 64, error);
    VJ_TEST_REQUIRE(step);
    if (step->finished) return;
    VJ_TEST_REQUIRE(step->boundary && step->boundary->action == ComponentJobFrames::Action::Return);
    auto result = scheduler.finish(id, error);
    VJ_TEST_REQUIRE(result && *result == ComponentTaskStore::FailureKind::None);
}

static bool host_wake_pending(void*) noexcept { return true; }

int main() {
    std::string error;
    auto checked = program(error);
    constexpr std::uint32_t task_limit = 16;
    constexpr std::uint32_t word_limit = 4096;
    auto runtime = ComponentJobRuntime::create(checked, task_limit, word_limit, error);
    VJ_TEST_REQUIRE(runtime);

    const auto task_word = *checked->shapes()->graph().identity(2);
    const auto unit_word = *checked->shapes()->graph().identity(1);
    auto first_completion = runtime->tasks()->pending(task_word, error);
    auto second_completion = runtime->tasks()->pending(task_word, error);
    VJ_TEST_REQUIRE(first_completion && second_completion);
    const std::uint64_t first_argument_words[]{first_completion->task.payload};
    const std::uint64_t second_argument_words[]{second_completion->task.payload};
    const std::span<const std::uint64_t> first_argument_spans[]{first_argument_words};
    const std::span<const std::uint64_t> second_argument_spans[]{second_argument_words};
    auto first_external_waiter = runtime->scheduler().submit_root(1, first_argument_spans, error);
    auto ordinary_waiter = runtime->scheduler().submit_root(2, first_argument_spans, error);
    auto second_external_waiter = runtime->scheduler().submit_root(1, second_argument_spans, error);
    VJ_TEST_REQUIRE(first_external_waiter && ordinary_waiter && second_external_waiter);

    const auto suspend = [&](std::size_t expected_slot) {
        auto id = runtime->scheduler().pop(error);
        VJ_TEST_REQUIRE(id && id->slot() == expected_slot);
        auto step = runtime->scheduler().advance(*id, 64, error);
        VJ_TEST_REQUIRE(step && step->boundary &&
            step->boundary->action == ComponentJobFrames::Action::Await);
    };
    suspend(first_external_waiter->id.slot());
    suspend(ordinary_waiter->id.slot());
    suspend(second_external_waiter->id.slot());

    const auto marker_signature = *checked->shapes()->graph().identity(5);
    const VjValue marker_callable{VJ_VALUE_FUNCTION_ID, runtime->heap()->arena_id(), 3};
    auto marker_plan = runtime->scheduler().prepare_callable(marker_callable, marker_signature, error);
    VJ_TEST_REQUIRE(marker_plan);
    const std::span<const std::span<const std::uint64_t>> no_arguments{};
    auto marker_root = runtime->scheduler().submit_callable(*marker_plan, no_arguments, error,
        {}, {}, false, ComponentJobScheduler::QueueClass::NextTick);
    VJ_TEST_REQUIRE(marker_root);

    const auto fulfill_void = [&](ComponentTaskStore::Publication& publication) {
        auto completion = ValueConstruction::create(checked->shapes(), runtime->roots(), unit_word, error);
        VJ_TEST_REQUIRE(completion);
        VJ_TEST_REQUIRE(completion->write({}, std::span<const std::uint64_t>{}, error));
        VJ_TEST_REQUIRE(publication.resolver->fulfill(*completion, error));
    };
    fulfill_void(*first_completion);
    fulfill_void(*second_completion);
    auto admitted = runtime->scheduler().pump_notifications(error);
    VJ_TEST_REQUIRE(admitted && *admitted == 3);

    std::vector<std::string> order;
    auto first = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(first && first->slot() == first_external_waiter->id.slot());
    order.emplace_back("external-first");
    complete_root(runtime->scheduler(), *first, error);

    auto second = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(second && second->slot() == second_external_waiter->id.slot());
    order.emplace_back("external-second");
    complete_root(runtime->scheduler(), *second, error);

    auto third = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(third && third->slot() == marker_root->id.slot());
    order.emplace_back("nextTick");
    complete_root(runtime->scheduler(), *third, error);

    auto fourth = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(fourth && fourth->slot() == ordinary_waiter->id.slot());
    order.emplace_back("ordinary");
    complete_root(runtime->scheduler(), *fourth, error);

    VJ_TEST_REQUIRE((order == std::vector<std::string>{
        "external-first", "external-second", "nextTick", "ordinary"}));
    VJ_TEST_REQUIRE(!runtime->scheduler().pop(error));

    auto completion = runtime->tasks()->pending(task_word, error);
    VJ_TEST_REQUIRE(completion);
    const std::uint64_t completion_argument_words[]{completion->task.payload};
    const std::span<const std::uint64_t> completion_arguments[]{completion_argument_words};
    auto pump_waiter = runtime->scheduler().submit_root(1, completion_arguments, error);
    VJ_TEST_REQUIRE(pump_waiter);
    auto pump_waiter_id = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(pump_waiter_id && pump_waiter_id->slot() == pump_waiter->id.slot());
    auto pump_waiter_step = runtime->scheduler().advance(*pump_waiter_id, 64, error);
    VJ_TEST_REQUIRE(pump_waiter_step && pump_waiter_step->boundary &&
        pump_waiter_step->boundary->action == ComponentJobFrames::Action::Await);
    auto pump_marker = runtime->scheduler().submit_callable(*marker_plan, no_arguments, error,
        {}, {}, false, ComponentJobScheduler::QueueClass::NextTick);
    VJ_TEST_REQUIRE(pump_marker);
    fulfill_void(*completion);

    ComponentJobPump pump(*runtime);
    auto turn = pump.pump(64, error, false, host_wake_pending);
    VJ_TEST_REQUIRE(turn && *turn == ComponentJobPump::Turn::Yielded);
    auto pending_tick = runtime->scheduler().pop(error);
    VJ_TEST_REQUIRE(pending_tick && pending_tick->slot() == pump_marker->id.slot());
    complete_root(runtime->scheduler(), *pending_tick, error);
    const auto idle = pump.pump(64, error, false, [](void*) noexcept { return false; });
    VJ_TEST_REQUIRE(idle && *idle == ComponentJobPump::Turn::Complete);
    VJ_TEST_REQUIRE(!runtime->scheduler().pop(error));
    std::cout << "external completion waiters retain their lane through host wake arbitration\n";
}
