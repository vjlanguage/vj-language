#include "vj/component_native_operations.hpp"
#include "vj/component_collection.hpp"
#include <atomic>
#include "doctest/doctest.h"
#include <cstdlib>
#include <latch>
#include <new>

static std::atomic<long> fail_after{-1};
void* operator new(std::size_t size) {
    const auto remaining = fail_after.load();
    if (remaining == 0) throw std::bad_alloc();
    if (remaining > 0) --fail_after;
    if (void* result = std::malloc(size ? size : 1)) return result;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* value) noexcept { std::free(value); }
void operator delete[](void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
void operator delete[](void* value, std::size_t) noexcept { std::free(value); }

using namespace vj::engine::cpp;
struct Payload { std::string text; std::uint64_t integer; };
struct Counter { unsigned releases = 0; };
struct NativeLease {
    std::shared_ptr<Counter> counter;
    const std::thread::id owner = std::this_thread::get_id();
    explicit NativeLease(std::shared_ptr<Counter> value) : counter(std::move(value)) {}
    ~NativeLease() { REQUIRE_UNARY(owner == std::this_thread::get_id()); ++counter->releases; }
};
using Operations = ComponentNativeOperations<Payload, NativeLease>;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result; result.kind = kind; result.children.assign(children.begin(), children.end());
    if (kind == IR_TYPE_STRUCT) result.field_names = {"text", "integer"};
    return result;
}
struct Domain {
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* context, const CheckedValueLayouts& shapes, std::uint32_t shape,
                         VjValue value, std::string& error) {
        auto& self = *static_cast<Domain*>(context);
        if (self.heap->shapes().get() != &shapes) { error = "foreign shape"; return false; }
        return shapes.graph().nodes()[shape].kind == IR_TYPE_TASK
            ? self.tasks->validate(shape, value, error) : self.heap->validate(shape, value, error);
    }
};
struct Fixture {
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::shared_ptr<Counter> counter = std::make_shared<Counter>();
    std::unique_ptr<Operations> operations;
    Fixture() {
        auto graph = CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING), node(IR_TYPE_I64),
            node(IR_TYPE_STRUCT, {0, 1}), node(IR_TYPE_TASK, {2}), node(IR_TYPE_VOID), node(IR_TYPE_TASK, {4})},
            {3, 5}, error); REQUIRE_UNARY(graph);
        auto layout = CheckedValueLayouts::build(std::move(*graph), 1024, error); REQUIRE_UNARY(layout);
        shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        domain = std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes, 128, 1024),
            ComponentTaskStore::create(shapes, 128, error)});
        refs = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
            domain->heap->arena_id(), domain->tasks->arena_id(), domain, Domain::validate});
        REQUIRE_UNARY(domain->heap->bind_references(refs, error) && domain->tasks->bind_references(refs, error));
        roots = std::make_shared<ConstructionRoots>(refs);
        operations = Operations::create(shapes, refs, roots, domain->tasks, 4, error); REQUIRE_UNARY(operations);
    }
    std::uint32_t word(std::uint32_t shape) { return *shapes->graph().identity(shape); }
    std::unique_ptr<ValueConstruction> value(std::uint32_t shape) {
        return ValueConstruction::create(shapes, roots, word(shape), error);
    }
    bool collect(std::span<const VjValue> external = {}) {
        auto lease = ConstructionRoots::freeze(roots, error); if (!lease) return false;
        const auto registered = lease->root_source();
        const RootSource source{&registered, &external, enumerate_root_span};
        return ComponentCollector::collect(*domain->heap, domain->tasks.get(), &source, error);
    }
    Operations::Publication issue(std::uint32_t task_shape = 3,
        std::unique_ptr<ComponentOwnedValue> captured = {}, std::uint32_t captured_word = 0) {
        auto result = operations->issue(word(task_shape), std::move(captured), captured_word,
            std::make_shared<NativeLease>(counter), error); REQUIRE_UNARY(result); return std::move(*result);
    }
    std::unique_ptr<ValueConstruction> build(const Payload& payload, NativeLease* lease,
        ComponentOwnedValue* captured, std::uint32_t completion, std::string& detail) {
        REQUIRE_UNARY(lease && lease->counter == counter && completion == word(2));
        if (captured) REQUIRE_UNARY(captured->borrow([](auto words, auto&) { return words.size() == 1; }, detail));
        auto result = value(2); REQUIRE_UNARY(result);
        const auto text = domain->heap->make_string(word(0), payload.text, detail); if (!text) return {};
        const std::uint32_t a[]{0}, b[]{1};
        const std::uint64_t text_word[]{text->payload}, number[]{payload.integer};
        if (!result->write(a, text_word, detail) || !result->write(b, number, detail)) return {};
        REQUIRE_UNARY(collect()); // Both input and partial/full result roots are live.
        return result;
    }
    auto builder() { return [this](auto& p, auto* lease, auto* captured, auto completion, auto& detail) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(p)>>);
        return build(p, lease, captured, completion, detail);
    }; }
};

void test_full_result_roots_and_resource_order() {
    Fixture f;
    const auto input = *f.domain->heap->make_string(f.word(0), "captured native input", f.error);
    auto capture = f.value(0); const std::uint64_t words[]{input.payload};
    REQUIRE_UNARY(capture->write({}, words, f.error)); auto owned = capture->seal(f.error); REQUIRE_UNARY(owned);
    auto publication = f.issue(3, std::move(owned), f.word(0));
    ComponentReadyQueue ready; auto token = ready.token(f.error);
    REQUIRE_UNARY(f.domain->tasks->watch(publication.task, token, f.error));
    std::latch running(1), finish(1);
    std::thread worker([ticket = std::move(publication.ticket), &running, &finish]() mutable {
        running.count_down(); finish.wait(); REQUIRE_UNARY(ticket.post(Payload{std::string("a\0b", 3), 42}));
    }); running.wait();
    REQUIRE_UNARY(f.collect()); // No caller or external Task root remains.
    REQUIRE_UNARY(f.domain->heap->string(input, f.error));
    REQUIRE_UNARY(f.domain->tasks->state(publication.task, f.error) == ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(!f.operations->wait_for(std::chrono::milliseconds(1), f.error));
    REQUIRE_UNARY(f.counter->releases == 0 && f.operations->quiescent(f.error) == false);
    finish.count_down(); worker.join();
    REQUIRE_UNARY(!ready.pop(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(publication.task, f.error) == ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
    REQUIRE_UNARY(f.counter->releases == 1 && f.operations->quiescent(f.error) == true);
    REQUIRE_UNARY(ready.pop(f.error) == token && token->taken());
    const VjValue external[]{publication.task}; REQUIRE_UNARY(f.collect(external));
    REQUIRE_UNARY(!f.domain->heap->string(input, f.error));
    REQUIRE_UNARY(f.domain->tasks->borrow_result(publication.task, [&](auto result, auto& detail) {
        REQUIRE_UNARY(result.size() == 2 && result[1] == 42);
        const VjValue text{VJ_VALUE_HEAP_HANDLE, f.refs->value_arena, result[0]};
        REQUIRE_UNARY(f.domain->heap->string(text, detail) == std::string("a\0b", 3)); return true;
    }, f.error));
    REQUIRE_UNARY(!f.operations->cancel(publication.handle, f.error));
}

void test_retry_and_close() {
    Fixture f;
    auto publication = f.issue(); REQUIRE_UNARY(publication.ticket.post(Payload{"retained", 3}));
    auto wrong = [&](auto&, auto*, auto*, auto, auto&) {
        auto result = f.value(1); const std::uint64_t number[]{1}; REQUIRE_UNARY(result->write({}, number, f.error)); return result;
    };
    REQUIRE_UNARY(!f.operations->drain(wrong, f.error));
    REQUIRE_UNARY(f.counter->releases == 0 && f.operations->quiescent(f.error) == false);
    REQUIRE_UNARY(f.collect());
    REQUIRE_UNARY(!f.operations->issue(f.word(3), {}, 0, {}, f.error));
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1 && f.counter->releases == 1);
    auto rejected = f.issue(); REQUIRE_UNARY(rejected.ticket.fail(-29));
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
    REQUIRE_UNARY(f.domain->tasks->diagnostic(rejected.task, f.error) == "native operation failed: -29");
    auto abandoned = f.issue(); { auto ticket = std::move(abandoned.ticket); }
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
    REQUIRE_UNARY(f.domain->tasks->diagnostic(abandoned.task, f.error) == "native producer abandoned its operation");
    auto sleeping = f.issue(); REQUIRE_UNARY(f.operations->request_close(f.error));
    REQUIRE_UNARY(!f.operations->issue(f.word(3), {}, 0, {}, f.error));
    REQUIRE_UNARY(f.operations->quiescent(f.error) == false && f.counter->releases == 3);
    REQUIRE_UNARY(f.collect()); REQUIRE_UNARY(sleeping.ticket.acknowledge_cancel());
    auto unused = [](auto&, auto*, auto*, auto, auto&) -> std::unique_ptr<ValueConstruction> { REQUIRE_UNARY(false); return {}; };
    REQUIRE_UNARY(f.operations->drain(unused, f.error) == 1);
    REQUIRE_UNARY(f.counter->releases == 4 && f.operations->quiescent(f.error) == true);
    REQUIRE_UNARY(f.domain->tasks->state(sleeping.task, f.error) == ComponentTaskStore::State::Cancelled);
}

void test_oom_and_retained_cancellation() {
    Fixture f;
    auto publication = f.issue(); REQUIRE_UNARY(publication.ticket.post(Payload{"retry after OOM", 9}));
    bool failed = false;
    fail_after = 0;
    try { (void)f.operations->drain(f.builder(), f.error); } catch (const std::bad_alloc&) { failed = true; }
    fail_after = -1; REQUIRE_UNARY(failed);
    REQUIRE_UNARY(f.counter->releases == 0 && f.collect());
    REQUIRE_UNARY(f.domain->tasks->state(publication.task, f.error) == ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
    auto second = f.issue(); REQUIRE_UNARY(second.ticket.post(Payload{"seal failure", 7}));
    failed = false;
    auto fail_seal = [&](auto& payload, auto* lease, auto* captured, auto completion, auto& detail) {
        auto result = f.build(payload, lease, captured, completion, detail); fail_after = 0; return result;
    };
    try { (void)f.operations->drain(fail_seal, f.error); } catch (const std::bad_alloc&) { failed = true; }
    fail_after = -1; REQUIRE_UNARY(failed && f.counter->releases == 1 && f.collect());
    REQUIRE_UNARY(f.operations->cancel(second.handle, f.error));
    auto unused = [](auto&, auto*, auto*, auto, auto&) -> std::unique_ptr<ValueConstruction> { REQUIRE_UNARY(false); return {}; };
    REQUIRE_UNARY(f.operations->drain(unused, f.error) == 1 && f.counter->releases == 2);
    REQUIRE_UNARY(f.domain->tasks->state(second.task, f.error) == ComponentTaskStore::State::Cancelled);
    auto third = f.issue(); REQUIRE_UNARY(third.ticket.fail(-12)); failed = false; fail_after = 0;
    try { (void)f.operations->drain(unused, f.error); } catch (const std::bad_alloc&) { failed = true; }
    fail_after = -1; REQUIRE_UNARY(failed && f.counter->releases == 2);
    REQUIRE_UNARY(f.operations->request_close(f.error));
    REQUIRE_UNARY(f.operations->drain(unused, f.error) == 1 && f.counter->releases == 3);
}

void test_void_identity_reentry_and_affinity() {
    Fixture f, other;
    auto foreign = other.issue(); REQUIRE_UNARY(!f.operations->cancel(foreign.handle, f.error));
    REQUIRE_UNARY(foreign.ticket.fail(-1)); REQUIRE_UNARY(other.operations->drain(other.builder(), other.error) == 1);
    auto publication = f.issue(5); REQUIRE_UNARY(publication.ticket.post(Payload{{}, 0}));
    auto builder = [&](auto&, auto*, auto*, auto completion, auto& detail) {
        REQUIRE_UNARY(completion == f.word(4));
        REQUIRE_UNARY(!f.operations->request_close(detail));
        return f.value(4);
    };
    REQUIRE_UNARY(f.operations->drain(builder, f.error) == 1);
    REQUIRE_UNARY(f.domain->tasks->borrow_result(publication.task, [](auto words, auto&) { return words.empty(); }, f.error));
    std::thread worker([&] {
        std::string detail;
        REQUIRE_UNARY(!f.operations->request_close(detail));
        REQUIRE_UNARY(!f.operations->quiescent(detail));
        REQUIRE_UNARY(!f.operations->wait_for(std::chrono::milliseconds(1), detail));
    }); worker.join();
    auto different = std::make_shared<const ComponentReferenceOwner>(*f.refs);
    REQUIRE_UNARY(!Operations::create(f.shapes, different, f.roots, f.domain->tasks, 2, f.error));
    auto frozen = ConstructionRoots::freeze(f.roots, f.error); REQUIRE_UNARY(frozen);
    REQUIRE_UNARY(!f.operations->request_close(f.error)); frozen.reset();
    for (unsigned i = 0; i < 24; ++i) {
        auto current = f.issue(); REQUIRE_UNARY(current.ticket.post(Payload{"reuse", i}));
        REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
        REQUIRE_UNARY(!f.operations->cancel(publication.handle, f.error));
    }
}

void test_foreign_root_domain_and_stale_publication() {
    Fixture f;
    auto other_roots = std::make_shared<ConstructionRoots>(f.refs);
    auto publication = f.issue(); REQUIRE_UNARY(publication.ticket.post(Payload{"must not publish a swept reference", 7}));
    auto foreign = [&](auto& payload, auto*, auto*, auto completion, auto& detail) {
        auto result = ValueConstruction::create(f.shapes, other_roots, completion, detail); REQUIRE_UNARY(result);
        const auto text = *f.domain->heap->make_string(f.word(0), payload.text, detail);
        const std::uint32_t a[]{0}, b[]{1}; const std::uint64_t text_word[]{text.payload}, number[]{7};
        REQUIRE_UNARY(result->write(a, text_word, detail) && result->write(b, number, detail));
        REQUIRE_UNARY(f.collect()); REQUIRE_UNARY(!f.domain->heap->string(text, detail)); return result;
    };
    REQUIRE_UNARY(!f.operations->drain(foreign, f.error));
    REQUIRE_UNARY(f.domain->tasks->state(publication.task, f.error) == ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1 && f.counter->releases == 1);
    // Seal itself must reject references swept after a write, independently of
    // the native owner. Initialization/type bits alone are not validity proof.
    auto stale = ValueConstruction::create(f.shapes, other_roots, f.word(0), f.error); REQUIRE_UNARY(stale);
    const auto text = *f.domain->heap->make_string(f.word(0), "stale", f.error);
    const std::uint64_t word[]{text.payload}; REQUIRE_UNARY(stale->write({}, word, f.error));
    REQUIRE_UNARY(f.collect()); REQUIRE_UNARY(!stale->seal(f.error)); REQUIRE_UNARY(stale->abort(f.error));
    // A completed conversion followed by seal OOM must retain identical input.
    auto retry = f.issue(); REQUIRE_UNARY(retry.ticket.post(Payload{"identical retry", 99}));
    auto fail_seal = [&](auto& p, auto* lease, auto* captured, auto completion, auto& detail) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(p)>>);
        auto value = f.build(p, lease, captured, completion, detail); fail_after = 0; return value;
    };
    bool failed = false;
    try { (void)f.operations->drain(fail_seal, f.error); } catch (const std::bad_alloc&) { failed = true; }
    fail_after = -1; REQUIRE_UNARY(failed && f.counter->releases == 1);
    REQUIRE_UNARY(f.operations->drain(f.builder(), f.error) == 1);
    REQUIRE_UNARY(f.domain->tasks->borrow_result(retry.task, [&](auto words, auto& detail) {
        REQUIRE_UNARY(words[1] == 99);
        const VjValue text{VJ_VALUE_HEAP_HANDLE, f.refs->value_arena, words[0]};
        REQUIRE_UNARY(f.domain->heap->string(text, detail) == "identical retry"); return true;
    }, f.error));
}

TEST_CASE("Native operations preserve ownership and retry behavior") {
    test_full_result_roots_and_resource_order();
    test_retry_and_close();
    test_oom_and_retained_cancellation();
    test_void_identity_reentry_and_affinity();
    test_foreign_root_domain_and_stale_publication();
}
