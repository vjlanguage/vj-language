#include "vj/component_operation_plan.hpp"
#include <array>
#include <atomic>
#include <barrier>
#include "support/require.hpp"
#include <iostream>
#include <latch>
#include <thread>

using namespace vj::engine::cpp;

static void eager_and_deferred_reads() {
    ComponentOperationTable eager;
    VJ_TEST_REQUIRE(eager.empty());
    eager.reserve(2);
    eager.push_back({});
    eager.push_back({});
    VJ_TEST_REQUIRE(eager.size() == 2 && eager.end() - eager.begin() == 2);
    const auto* canonical = eager.data();
    VJ_TEST_REQUIRE(&eager[0] == canonical && &eager[1] == canonical + 1);

    ComponentOperationTable lazy;
    unsigned calls = 0;
    lazy.set_lazy(3, [&](auto& values) { ++calls; values.resize(3); });
    VJ_TEST_REQUIRE(calls == 0 && lazy.size() == 3 && !lazy.empty());
    const auto& readonly = lazy;
    canonical = readonly.data();
    VJ_TEST_REQUIRE(calls == 1 && canonical && &readonly[2] == canonical + 2);
    VJ_TEST_REQUIRE(lazy.data() == canonical && &lazy[0] == canonical);
    VJ_TEST_REQUIRE(readonly.end() - readonly.begin() == 3);
    VJ_TEST_REQUIRE(lazy.end() - lazy.begin() == 3);
    const auto& view = readonly;
    VJ_TEST_REQUIRE(view.data() == canonical && view.size() == 3 && calls == 1);
}

static void concurrent_first_publication() {
    ComponentOperationTable table;
    std::atomic<unsigned> calls{0};
    std::latch entered(1), release(1);
    std::barrier start(9);
    table.set_lazy(64, [&](auto& values) {
        ++calls;
        entered.count_down();
        release.wait();
        values.resize(64);
    });
    std::array<const ComponentOperationPlan*, 8> observed{};
    std::array<std::thread, 8> readers;
    for (unsigned i = 0; i < readers.size(); ++i) {
        readers[i] = std::thread([&, i] {
            start.arrive_and_wait();
            const auto& published = table;
            observed[i] = published.data();
            VJ_TEST_REQUIRE(observed[i] && &published[63] == observed[i] + 63);
            VJ_TEST_REQUIRE(published.end() - published.begin() == 64);
        });
    }
    start.arrive_and_wait();
    entered.wait();
    release.count_down();
    for (auto& reader : readers) reader.join();
    VJ_TEST_REQUIRE(calls == 1);
    for (const auto* pointer : observed) VJ_TEST_REQUIRE(pointer == table.data());
}

static void failure_does_not_publish() {
    ComponentOperationTable table;
    unsigned calls = 0;
    table.set_lazy(3, [&](auto& values) {
        if (++calls == 1) {
            values.resize(1);
            throw std::runtime_error("retry operation hydration");
        }
        values.resize(3);
    });
    bool failed = false;
    try { (void)table.data(); }
    catch (const std::runtime_error&) { failed = true; }
    VJ_TEST_REQUIRE(failed && calls == 1);
    const auto* pointer = table.data();
    VJ_TEST_REQUIRE(pointer && calls == 2 && &table[2] == pointer + 2);
    VJ_TEST_REQUIRE(table.data() == pointer && calls == 2);

    ComponentOperationTable wrong_size;
    calls = 0;
    wrong_size.set_lazy(3, [&](auto& values) { values.resize(++calls == 1 ? 1 : 3); });
    failed = false;
    try { (void)wrong_size.data(); }
    catch (const std::logic_error&) { failed = true; }
    VJ_TEST_REQUIRE(failed && calls == 1);
    VJ_TEST_REQUIRE(wrong_size.data() && calls == 2);
}

static void empty_initialization() {
    ComponentOperationTable table;
    unsigned calls = 0;
    table.set_lazy(0, [&](auto&) { ++calls; });
    VJ_TEST_REQUIRE(table.empty() && calls == 0);
    VJ_TEST_REQUIRE(table.begin() == table.end() && calls == 1);
    (void)table.data();
    VJ_TEST_REQUIRE(calls == 1);
}

static void moves_preserve_published_identity_and_capture_lifetime() {
    std::weak_ptr<const ComponentFrameLayout> retained_frame;
    std::weak_ptr<std::vector<VjCppScalarCfgCallArgument>> retained_operands;
    unsigned calls = 0;
    {
        std::string error;
        CheckedTypeNode integer;
        integer.kind = IR_TYPE_I64;
        auto graph = CheckedTypeGraph::admit_owned({integer}, {0}, error);
        VJ_TEST_REQUIRE(graph && error.empty());
        auto layouts = CheckedValueLayouts::build(std::move(*graph), 4096, error);
        VJ_TEST_REQUIRE(layouts && error.empty());
        auto owner = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
        const std::array<std::uint32_t, 1> words{1};
        auto frame = ComponentFrameLayout::freeze(owner, words, 4096, error);
        VJ_TEST_REQUIRE(frame && error.empty());
        auto operands = std::make_shared<std::vector<VjCppScalarCfgCallArgument>>(1);
        (*operands)[0].value = 0;
        retained_frame = frame;
        retained_operands = operands;
        const auto* frame_identity = frame.get();
        const auto* operand_identity = operands->data();
        ComponentOperationTable source;
        source.set_lazy(1, [frame, operands, &calls](auto& values) {
            ++calls;
            values.push_back(ComponentOperationPlan::restore_authenticated(
                7, 11, ComponentOperationPlan::Kind::Boundary, UINT32_MAX,
                0, 0, 91, static_cast<VJCompilerHostIdentity>(0), 0, *frame, *operands));
        });
        frame.reset();
        operands.reset();
        owner.reset();
        ComponentOperationTable before(std::move(source));
        VJ_TEST_REQUIRE(!retained_frame.expired() && !retained_operands.expired() && calls == 0);
        const auto* canonical = before.data();
        VJ_TEST_REQUIRE(canonical && calls == 1);
        ComponentOperationTable after;
        after = std::move(before);
        VJ_TEST_REQUIRE(after.data() == canonical && &after[0] == canonical);
        VJ_TEST_REQUIRE(after[0].function() == 7 && after[0].instruction() == 11 && after[0].literal() == 91);
        VJ_TEST_REQUIRE(after[0].frame() == frame_identity);
        VJ_TEST_REQUIRE(after[0].operands().data() == operand_identity && after[0].operands()[0].value == 0);
        VJ_TEST_REQUIRE(calls == 1 && !retained_frame.expired() && !retained_operands.expired());
    }
    VJ_TEST_REQUIRE(retained_frame.expired() && retained_operands.expired());
}

static void candidate_lazy_materializer_budget() {
    for (std::size_t limit = 1; limit <= 2048; limit += 17) {
        auto memory = std::make_shared<ComponentCandidateMemory>(limit);
        try {
            ComponentOperationTable table(memory);
            table.set_lazy(2, [memory, payload = component_candidate_make_shared<int>(memory, 42)](auto& values) {
                VJ_TEST_REQUIRE(*payload == 42);
                values.resize(2);
            });
            VJ_TEST_REQUIRE(table.size() == 2);
            (void)table.data();
        } catch (const ComponentCandidateMemory::LimitExceeded&) {}
        VJ_TEST_REQUIRE(memory->reserved_bytes() == 0);
    }
}

int main() {
    eager_and_deferred_reads();
    concurrent_first_publication();
    failure_does_not_publish();
    empty_initialization();
    moves_preserve_published_identity_and_capture_lifetime();
    candidate_lazy_materializer_budget();
    std::cout << "operation-table publication: 6 contract groups passed\n";
}
