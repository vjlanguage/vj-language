#include "vj/component_collection.hpp"
#include "doctest/doctest.h"
#include <cstdlib>
#include <iostream>
#include <new>

static long fail_after = -1;
void* operator new(std::size_t size) {
    if (fail_after == 0) throw std::bad_alloc();
    if (fail_after > 0) --fail_after;
    if (auto* value = std::malloc(size ? size : 1)) return value;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, std::size_t) noexcept { std::free(value); }

using namespace vj::engine::cpp;
static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT)
        for (std::size_t i = 0; i < result.children.size(); ++i) {
            const auto name = "field" + std::to_string(i);
            result.field_names.emplace_back(name.data(), name.size());
        }
    return result;
}
struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* opaque, const CheckedValueLayouts& shapes,
        std::uint32_t shape, VjValue value, std::string& error) {
        auto& domain = *static_cast<Domain*>(opaque);
        if (domain.heap->shapes().get() != &shapes) { error = "foreign shape owner"; return false; }
        return shapes.graph().nodes()[shape].kind == IR_TYPE_TASK
            ? domain.tasks->validate(shape, value, error) : domain.heap->validate(shape, value, error);
    }
};
struct Fixture {
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::string error;
    explicit Fixture(std::uint32_t limit = 8192) {
        auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_UNION, {1, 2, 3, 4}),
            node(IR_TYPE_STRING), node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_TASK, {0}), node(IR_TYPE_NULL),
            node(IR_TYPE_TASK, {6}), node(IR_TYPE_I64), node(IR_TYPE_TASK, {8}), node(IR_TYPE_VOID),
            node(IR_TYPE_ARRAY, {3}), node(IR_TYPE_TASK, {9}), node(IR_TYPE_TASK, {0}),
            node(IR_TYPE_STRUCT, {11, 6}), node(IR_TYPE_TASK, {11}), node(IR_TYPE_TASK, {12}),
            node(IR_TYPE_ARRAY, {12})}, {0, 5, 7, 9, 10, 13, 14, 15}, error); REQUIRE_UNARY(graph);
        auto layout = CheckedValueLayouts::build(std::move(*graph), 4096, error); REQUIRE_UNARY(layout);
        shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        domain = std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes, limit, 4096),
            ComponentTaskStore::create(shapes, limit, error)}); REQUIRE_UNARY(domain->tasks);
        refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
            domain->heap->arena_id(), domain->tasks->arena_id(), domain, Domain::validate});
        REQUIRE_UNARY(domain->heap->bind_references(refs, error) && domain->tasks->bind_references(refs, error));
        roots = std::make_shared<ConstructionRoots>(refs);
    }
    std::uint32_t word(std::uint32_t id) { return *shapes->graph().identity(id); }
    std::unique_ptr<ValueConstruction> construction(std::uint32_t id) {
        auto result = ValueConstruction::create(shapes, roots, word(id), error); REQUIRE_UNARY(result); return result;
    }
    ComponentTaskStore::Publication pending(std::uint32_t id = 3) {
        auto value = domain->tasks->pending(word(id), error); REQUIRE_UNARY(value); return std::move(*value);
    }
    bool collect(std::span<const VjValue> external = {}) {
        auto lease = ConstructionRoots::freeze(roots, error); if (!lease) return false;
        const auto registered = lease->root_source();
        const RootSource source{&registered, &external, enumerate_root_span};
        return ComponentCollector::collect(*domain->heap, domain->tasks.get(), &source, error);
    }
    std::unique_ptr<ValueConstruction> variant(unsigned tag, VjValue reference) {
        auto result = construction(0); REQUIRE_UNARY(result->select({}, tag, error));
        const std::uint32_t path[]{tag}; const std::uint64_t payload[]{reference.payload};
        REQUIRE_UNARY(result->write(path, payload, error)); return result;
    }
};
TEST_CASE("The component task store preserves settlement and close behavior") {
    {
        Fixture closed;
        auto pending = closed.pending();
        const auto alias = pending.task;
        ComponentReadyQueue queue;
        auto waiter = queue.token(closed.error);
        REQUIRE_UNARY(waiter && closed.domain->tasks->watch(alias, waiter, closed.error));
        REQUIRE_UNARY(closed.domain->tasks->close(pending.task, closed.error) == false);
        REQUIRE_UNARY(closed.error.empty());
        const auto text = *closed.domain->heap->make_string(closed.word(1), "retained after close", closed.error);
        auto result = closed.variant(0, text);
        REQUIRE_UNARY(pending.resolver->fulfill(*result, closed.error));
        auto notified = queue.pop(closed.error);
        REQUIRE_UNARY(notified.get() == waiter.get());
        for (auto handle : {pending.task, alias}) {
            // Valid close must not allocate, settle again, or release the result.
            fail_after = 0;
            const bool closed_once = closed.domain->tasks->close(handle, closed.error) == true;
            const bool closed_again = closed_once && closed.domain->tasks->close(handle, closed.error) == true;
            fail_after = -1;
            REQUIRE(closed_once);
            REQUIRE(closed_again);
            REQUIRE_UNARY(closed.domain->tasks->borrow_result(handle, [&](auto words, auto&) {
                REQUIRE_UNARY(words.size() == 2 && words[1] == text.payload);
                std::string detail;
                REQUIRE_UNARY(!closed.domain->tasks->close(handle, detail).has_value());
                return true;
            }, closed.error));
        }
        const VjValue roots[]{alias};
        REQUIRE_UNARY(closed.collect(roots));
        REQUIRE_UNARY(closed.domain->heap->string(text, closed.error) == "retained after close");
        REQUIRE_UNARY(closed.domain->tasks->close(alias, closed.error) == true);
        bool foreign_thread_denied = false;
        std::thread thread([&] {
            std::string detail;
            foreign_thread_denied = !closed.domain->tasks->close(alias, detail).has_value() && !detail.empty();
        });
        thread.join(); REQUIRE_UNARY(foreign_thread_denied);
        Fixture other;
        REQUIRE_UNARY(!other.domain->tasks->close(alias, other.error).has_value());
        REQUIRE_UNARY(!other.error.empty());
        auto wrong_tag = alias;
        wrong_tag.tag = VJ_VALUE_INT;
        REQUIRE_UNARY(!closed.domain->tasks->close(wrong_tag, closed.error).has_value());
        REQUIRE_UNARY(!closed.error.empty());
        REQUIRE_UNARY(closed.collect());
        auto replacement = closed.pending();
        REQUIRE_UNARY(!closed.domain->tasks->close(alias, closed.error).has_value());
        REQUIRE_UNARY(!closed.error.empty());
        REQUIRE_UNARY(closed.domain->tasks->state(replacement.task, closed.error) == ComponentTaskStore::State::Pending);
        REQUIRE_UNARY(!closed.domain->heap->string(text, closed.error));
        auto rejected = closed.pending();
        REQUIRE_UNARY(rejected.resolver->reject("preserved failure", closed.error));
        REQUIRE_UNARY(closed.domain->tasks->close(rejected.task, closed.error) == true);
        REQUIRE_UNARY(closed.domain->tasks->diagnostic(rejected.task, closed.error) == "preserved failure");
        auto cancelled = closed.pending();
        REQUIRE_UNARY(cancelled.resolver->cancel(closed.error));
        REQUIRE_UNARY(closed.domain->tasks->close(cancelled.task, closed.error) == true);
        REQUIRE_UNARY(closed.domain->tasks->state(cancelled.task, closed.error) == ComponentTaskStore::State::Cancelled);
    }
    for(bool oom:{false,true}){
        Fixture faults;auto pending=faults.pending();ComponentReadyQueue queue;auto token=queue.token(faults.error);REQUIRE_UNARY(token && faults.domain->tasks->watch(pending.task,token,faults.error));
        std::string diagnostic(512,'e');const auto expected=diagnostic;
        fail_after=0;
        const bool rejected = oom?pending.resolver->reject_out_of_memory(faults.error):pending.resolver->reject_owned(std::move(diagnostic),faults.error);
        const auto state = faults.domain->tasks->state(pending.task,faults.error);
        const auto kind = faults.domain->tasks->failure_kind(pending.task,faults.error);
        auto notified=queue.pop(faults.error);
        fail_after=-1;
        REQUIRE(rejected);
        REQUIRE(state == ComponentTaskStore::State::Rejected);
        REQUIRE(kind == (oom?ComponentTaskStore::FailureKind::OutOfMemory:ComponentTaskStore::FailureKind::Execution));
        REQUIRE_UNARY(notified.get()==token.get() && notified->taken());
        REQUIRE_UNARY(faults.domain->tasks->diagnostic(pending.task,faults.error)==(oom?std::string("Task producer ran out of memory"):expected));
        REQUIRE_UNARY(!pending.resolver->cancel(faults.error) && !pending.resolver->reject_out_of_memory(faults.error));
        const VjValue root[]{pending.task};REQUIRE_UNARY(faults.collect(root));REQUIRE_UNARY(faults.domain->tasks->state(pending.task,faults.error)==ComponentTaskStore::State::Rejected);
        REQUIRE_UNARY(faults.collect());REQUIRE_UNARY(!faults.domain->tasks->state(pending.task,faults.error));
    }
    {Fixture faults;auto pending=faults.pending();std::string diagnostic(512,'x');fail_after=0;bool threw=false;
        try{(void)pending.resolver->reject(diagnostic,faults.error);}catch(const std::bad_alloc&){threw=true;}fail_after=-1;
        REQUIRE_UNARY(threw && faults.domain->tasks->state(pending.task,faults.error)==ComponentTaskStore::State::Pending && faults.domain->tasks->failure_kind(pending.task,faults.error)==ComponentTaskStore::FailureKind::None);
        faults.error=diagnostic;fail_after=0;
        const bool rejected = pending.resolver->reject_owned(std::move(faults.error),faults.error);
        fail_after=-1;
        REQUIRE(rejected);
        REQUIRE_UNARY(faults.domain->tasks->diagnostic(pending.task,faults.error)==diagnostic);
    }
    Fixture f;
    auto task = f.pending(); REQUIRE_UNARY(f.domain->tasks->state(task.task, f.error) == ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(!f.domain->tasks->borrow_result(task.task, [](auto, auto&) { return true; }, f.error));
    REQUIRE_UNARY(!f.domain->tasks->pending(f.word(6), f.error));
    REQUIRE_UNARY(!f.domain->tasks->bind_references(f.refs, f.error));
    REQUIRE_UNARY(!f.domain->heap->bind_references(f.refs, f.error));
    auto unfinished = f.construction(0);
    REQUIRE_UNARY(!task.resolver->fulfill(*unfinished, f.error)); REQUIRE_UNARY(unfinished->abort(f.error));
    auto wrong = f.construction(6); const std::uint64_t number[]{42}; REQUIRE_UNARY(wrong->write({}, number, f.error));
    REQUIRE_UNARY(!task.resolver->fulfill(*wrong, f.error)); REQUIRE_UNARY(wrong->abort(f.error));
    const auto text = *f.domain->heap->make_string(f.word(1), "complete result", f.error);
    const auto discarded = *f.domain->heap->make_string(f.word(1), "unreachable", f.error);
    auto result = f.variant(0, text);
    REQUIRE_UNARY(task.resolver->fulfill(*result, f.error));
    REQUIRE_UNARY(!task.resolver->cancel(f.error) && !task.resolver->reject("duplicate", f.error));
    const VjValue task_root[]{task.task};
    REQUIRE_UNARY(f.collect(task_root)); REQUIRE_UNARY(f.domain->heap->string(text, f.error) == "complete result");
    REQUIRE_UNARY(!f.domain->heap->string(discarded, f.error));
    REQUIRE_UNARY(f.domain->tasks->borrow_result(task.task, [&](auto words, auto&) {
        REQUIRE_UNARY(words.size() == 2 && words[0] == 0 && words[1] == text.payload);
        std::string detail; REQUIRE_UNARY(!f.domain->tasks->state(task.task, detail)); return true;
    }, f.error));
    REQUIRE_UNARY(!f.domain->tasks->validate(5, task.task, f.error));
    auto rejected = f.pending(); REQUIRE_UNARY(rejected.resolver->reject("runtime failure", f.error));
    REQUIRE_UNARY(f.domain->tasks->diagnostic(rejected.task, f.error) == "runtime failure");
    auto cancelled = f.pending(); REQUIRE_UNARY(cancelled.resolver->cancel(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(cancelled.task, f.error) == ComponentTaskStore::State::Cancelled);
    auto nothing = f.pending(7); auto empty = f.construction(8);
    REQUIRE_UNARY(nothing.resolver->fulfill(*empty, f.error));
    REQUIRE_UNARY(f.domain->tasks->borrow_result(nothing.task, [](auto words, auto&) { return words.empty(); }, f.error));
    auto cycle = f.pending(); auto self = f.variant(2, cycle.task); REQUIRE_UNARY(cycle.resolver->fulfill(*self, f.error));
    const std::uint64_t handles[]{task.task.payload, cycle.task.payload};
    const auto array = *f.domain->heap->make_array(f.word(9), 2, handles, f.error);
    auto array_task = f.pending(10); auto array_value = f.construction(9);
    const std::uint64_t array_handle[]{array.payload}; REQUIRE_UNARY(array_value->write({}, array_handle, f.error));
    REQUIRE_UNARY(array_task.resolver->fulfill(*array_value, f.error));
    const VjValue graph_root[]{array_task.task}; REQUIRE_UNARY(f.collect(graph_root));
    REQUIRE_UNARY(f.domain->tasks->state(cycle.task, f.error) == ComponentTaskStore::State::Fulfilled);
    REQUIRE_UNARY(f.domain->heap->string(text, f.error));
    // Old handles/resolvers cannot settle new nodes in recycled slots.
    REQUIRE_UNARY(!f.domain->tasks->state(rejected.task, f.error));
    auto reused = f.pending(); REQUIRE_UNARY(reused.task.payload != rejected.task.payload);
    REQUIRE_UNARY(!rejected.resolver->reject("late completion", f.error));
    const auto keep = *f.domain->heap->make_string(f.word(1), "must survive aborted tracing", f.error);
    const VjValue invalid[]{array_task.task, VjValue{VJ_VALUE_TASK_HANDLE, f.domain->tasks->arena_id() + 1, reused.task.payload}};
    REQUIRE_UNARY(!f.collect(invalid)); REQUIRE_UNARY(f.domain->heap->string(keep, f.error));
    REQUIRE_UNARY(f.domain->tasks->state(reused.task, f.error) == ComponentTaskStore::State::Pending);
    // A mismatched reference authority must not consume the producer.
    auto other_refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        f.refs->value_arena, f.refs->task_arena, f.domain, Domain::validate});
    auto other_roots = std::make_shared<ConstructionRoots>(other_refs);
    auto foreign_value = ValueConstruction::create(f.shapes, other_roots, f.word(0), f.error); REQUIRE_UNARY(foreign_value);
    REQUIRE_UNARY(!reused.resolver->fulfill(*foreign_value, f.error)); REQUIRE_UNARY(foreign_value->abort(f.error));
    bool denied = false;
    std::thread worker([&] { std::string detail; denied = !reused.resolver->cancel(detail); }); worker.join(); REQUIRE_UNARY(denied);
    // Original child edges may name a duplicate node with canonical Task identity.
    REQUIRE_UNARY(f.word(11) == f.word(3));
    REQUIRE_UNARY(f.domain->tasks->validate(11, task.task, f.error));
    auto alias_record = f.construction(12);
    const std::uint64_t record_words[]{task.task.payload, 42};
    REQUIRE_UNARY(alias_record->write({}, record_words, f.error));
    auto alias_task = f.pending(14); REQUIRE_UNARY(alias_task.resolver->fulfill(*alias_record, f.error));
    const auto alias_array = *f.domain->heap->make_array(f.word(15), 1, record_words, f.error);
    const VjValue alias_roots[]{alias_task.task, alias_array}; REQUIRE_UNARY(f.collect(alias_roots));
    REQUIRE_UNARY(f.domain->heap->string(text, f.error));
    REQUIRE_UNARY(f.domain->tasks->borrow_result(alias_task.task, [](auto words, auto&) {
        return words.size() == 2 && words[1] == 42;
    }, f.error));
    REQUIRE_UNARY(f.collect()); // Cycles and arrays are reclaimed without recursive release.
    REQUIRE_UNARY(!f.domain->tasks->state(cycle.task, f.error) && !f.domain->heap->string(text, f.error));
    REQUIRE_UNARY(!f.domain->heap->array_count(array, f.error));
    {
        Fixture deep;
        const auto leaf = *deep.domain->heap->make_string(deep.word(1), "leaf", deep.error);
        auto last = deep.pending(); auto value = deep.variant(0, leaf); REQUIRE_UNARY(last.resolver->fulfill(*value, deep.error));
        VjValue head = last.task;
        for (unsigned i = 0; i < 2000; ++i) {
            auto next = deep.pending(); auto body = deep.variant(2, head);
            REQUIRE_UNARY(next.resolver->fulfill(*body, deep.error)); head = next.task;
        }
        const VjValue root[]{head}; REQUIRE_UNARY(deep.collect(root)); REQUIRE_UNARY(deep.domain->heap->string(leaf, deep.error));
        REQUIRE_UNARY(deep.collect()); REQUIRE_UNARY(!deep.domain->heap->string(leaf, deep.error));
    }
    for (long allocation = 0; allocation < 4; ++allocation) {
        Fixture faults; auto pending = faults.pending();
        const auto text = *faults.domain->heap->make_string(faults.word(1), "rooted during seal", faults.error);
        auto body = faults.variant(0, text); fail_after = allocation; bool settled = false;
        try { settled = pending.resolver->fulfill(*body, faults.error); } catch (const std::bad_alloc&) {}
        fail_after = -1;
        if (!settled) {
            REQUIRE_UNARY(faults.domain->tasks->state(pending.task, faults.error) == ComponentTaskStore::State::Pending);
            REQUIRE_UNARY(body->belongs_to(*faults.shapes, *faults.refs, faults.word(0)));
            const VjValue root[]{pending.task}; REQUIRE_UNARY(faults.collect(root));
            REQUIRE_UNARY(faults.domain->heap->string(text, faults.error));
            REQUIRE_UNARY(pending.resolver->fulfill(*body, faults.error));
        }
    }
    for (long allocation = 0; allocation < 8; ++allocation) {
        Fixture faults; auto pending = faults.pending();
        const auto live = *faults.domain->heap->make_string(faults.word(1), "live", faults.error);
        const auto unrooted = *faults.domain->heap->make_string(faults.word(1), "not swept on failure", faults.error);
        auto body = faults.variant(0, live); REQUIRE_UNARY(pending.resolver->fulfill(*body, faults.error));
        const VjValue roots[]{pending.task}; fail_after = allocation; bool collected = false;
        try { collected = faults.collect(roots); } catch (const std::bad_alloc&) {}
        fail_after = -1;
        REQUIRE_UNARY(faults.domain->tasks->state(pending.task, faults.error) == ComponentTaskStore::State::Fulfilled);
        REQUIRE_UNARY(faults.domain->heap->string(live, faults.error));
        if (!collected) REQUIRE_UNARY(faults.domain->heap->string(unrooted, faults.error));
        REQUIRE_UNARY(faults.collect(roots));
    }
    std::unique_ptr<ComponentTaskStore::Resolver> expired;
    { Fixture temporary; auto pending = temporary.pending(); expired = std::move(pending.resolver); }
    std::string error; REQUIRE_UNARY(!expired->cancel(error));
    std::cout << "Task settlement, canonical results, joint graph tracing and failure gates passed\n";
}
