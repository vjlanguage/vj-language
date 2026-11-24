#include "doctest/doctest.h"
#include "vj/session_type_catalogue.hpp"
#include <cstdlib>
#include <cstdio>
#include <new>

namespace {
std::size_t fail_after = SIZE_MAX;
bool forbid_allocation = false;
}
// Fault injection belongs only to this standalone fixture. One-shot failures
// allow the owner's error reporting to allocate after the injected failure.
void* operator new(std::size_t size) {
    if (forbid_allocation) std::abort();
    if (fail_after == 0) {
        fail_after = SIZE_MAX;
        throw std::bad_alloc();
    }
    if (fail_after != SIZE_MAX) --fail_after;
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

TEST_CASE("session type catalogue publishes allocation-failure retries") {
    using namespace vj::engine::cpp;
    std::string error;
    Type integer{}; integer.kind = TypeKind::TYPE_INT;
    Type boolean{}; boolean.kind = TypeKind::TYPE_BOOL;
    Type task_int{}; task_int.kind = TypeKind::TYPE_TASK;
    task_int.as.task.result_type = &integer;
    Type task_bool{}; task_bool.kind = TypeKind::TYPE_TASK;
    task_bool.as.task.result_type = &boolean;
    const Type* initial[]{&integer, &task_int};
    const Type* tail[]{&task_bool, &boolean, &task_int};
    auto base = CheckedTypeGraph::capture_source(initial, error); REQUIRE((base));
    auto added = CheckedTypeGraph::capture_source(tail, error); REQUIRE((added));
    std::vector<std::uint64_t> base_nominal(base->nodes().size());
    std::vector<std::uint64_t> tail_nominal(added->nodes().size());
    bool completed = false;
    std::size_t injected = 0;
    for (std::size_t position = 0; position < 1000; ++position) {
        SessionTypeCatalogue owner;
        auto accepted = owner.prepare(*base, base_nominal, error); REQUIRE((accepted));
        accepted->commit(); accepted.reset();
        const auto* pinned = owner.node(1);
        const auto size = owner.size();
        fail_after = position;
        auto candidate = owner.prepare(*added, tail_nominal, error);
        const bool triggered = fail_after == SIZE_MAX;
        fail_after = SIZE_MAX;
        REQUIRE((owner.size() == size && owner.node(1) == pinned));
        if (triggered) {
            REQUIRE((!candidate));
            REQUIRE((error == "out of memory while preparing session type admission"));
            ++injected;
            candidate = owner.prepare(*added, tail_nominal, error); REQUIRE((candidate));
        } else {
            REQUIRE((candidate));
            completed = true;
        }
        const auto new_id = candidate->identities()[added->roots()[0]];
        forbid_allocation = true;
        candidate->commit(); candidate->commit();
        forbid_allocation = false;
        candidate.reset();
        REQUIRE((owner.size() == size + 2 && owner.node(1) == pinned));
        REQUIRE((owner.node(new_id)->kind == IR_TYPE_TASK));
        REQUIRE((owner.node(owner.node(new_id)->children[0])->kind == IR_TYPE_I1));
        if (completed) break;
    }
    REQUIRE((completed && injected > 10));
    // Extend an existing declaration bucket with a second generic instance;
    // its vector capacity must be reserved before allocation-free publication.
    IRType ir_int{}; ir_int.kind = IR_TYPE_I64;
    IRType ir_bool{}; ir_bool.kind = IR_TYPE_I1;
    IRType* int_args[]{&ir_int}; IRType* bool_args[]{&ir_bool};
    IRType int_box{}; int_box.kind = IR_TYPE_STRUCT;
    int_box.nominal_type_args = int_args; int_box.nominal_type_arg_count = 1;
    IRType bool_box = int_box; bool_box.nominal_type_args = bool_args;
    const IRType* first_box[]{&int_box}; const IRType* next_box[]{&bool_box, &int_box};
    auto initial_box = CheckedTypeGraph::capture(first_box, error); REQUIRE((initial_box));
    auto later_box = CheckedTypeGraph::capture(next_box, error); REQUIRE((later_box));
    const auto tokens = [](const CheckedTypeGraph& graph) {
        std::vector<std::uint64_t> result(graph.nodes().size());
        for (std::size_t i = 0; i < result.size(); ++i)
            if (graph.nodes()[i].kind == IR_TYPE_STRUCT) result[i] = 41;
        return result;
    };
    const auto initial_tokens = tokens(*initial_box), later_tokens = tokens(*later_box);
    completed = false;
    std::size_t nominal_injected = 0;
    for (std::size_t position = 0; position < 1000; ++position) {
        SessionTypeCatalogue owner;
        auto accepted = owner.prepare(*initial_box, initial_tokens, error); REQUIRE((accepted));
        const auto old_id = accepted->identities()[initial_box->roots()[0]];
        accepted->commit(); accepted.reset();
        const auto* pinned = owner.node(old_id); const auto count = owner.size();
        fail_after = position;
        auto candidate = owner.prepare(*later_box, later_tokens, error);
        const bool triggered = fail_after == SIZE_MAX; fail_after = SIZE_MAX;
        REQUIRE((owner.size() == count && owner.node(old_id) == pinned));
        if (triggered) {
            REQUIRE((!candidate)); ++nominal_injected;
            candidate = owner.prepare(*later_box, later_tokens, error); REQUIRE((candidate));
        } else { REQUIRE((candidate)); completed = true; }
        const auto new_id = candidate->identities()[later_box->roots()[0]];
        REQUIRE((new_id != old_id && candidate->identities()[later_box->roots()[1]] == old_id));
        forbid_allocation = true;
        candidate->commit(); candidate->commit();
        forbid_allocation = false; candidate.reset();
        REQUIRE((owner.size() == count + 2 && owner.node(old_id) == pinned));
        if (completed) break;
    }
    REQUIRE((completed && nominal_injected > 10));
    std::printf("Injected %zu nominal bucket extension allocation positions; retries passed\n", nominal_injected);
    std::printf("Injected %zu prepare allocation positions; retries and allocation-free commit passed\n", injected);
}
