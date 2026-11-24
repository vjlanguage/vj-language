#include "vj/component_operation_plan.hpp"
#include <array>
#include <atomic>
#include <barrier>
#include "doctest/doctest.h"
#include <latch>
#include <thread>

using namespace vj::engine::cpp;

TEST_CASE("Eager and deferred operation tables expose stable reads") {
    ComponentOperationTable eager;
    REQUIRE_UNARY(eager.empty());
    eager.reserve(2);
    eager.push_back({});
    eager.push_back({});
    REQUIRE_UNARY(eager.size() == 2 && eager.end() - eager.begin() == 2);
    const auto* canonical = eager.data();
    REQUIRE_UNARY(&eager[0] == canonical && &eager[1] == canonical + 1);

    ComponentOperationTable lazy;
    unsigned calls = 0;
    lazy.set_lazy(3, [&](auto& values) { ++calls; values.resize(3); });
    REQUIRE_UNARY(calls == 0 && lazy.size() == 3 && !lazy.empty());
    const auto& readonly = lazy;
    canonical = readonly.data();
    REQUIRE_UNARY(calls == 1 && canonical && &readonly[2] == canonical + 2);
    REQUIRE_UNARY(lazy.data() == canonical && &lazy[0] == canonical);
    REQUIRE_UNARY(readonly.end() - readonly.begin() == 3);
    REQUIRE_UNARY(lazy.end() - lazy.begin() == 3);
    const auto& view = readonly;
    REQUIRE_UNARY(view.data() == canonical && view.size() == 3 && calls == 1);
}

TEST_CASE("Concurrent first reads publish one operation table") {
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
    std::array<bool, 8> last_entry_matches{};
    std::array<std::ptrdiff_t, 8> entry_counts{};
    std::array<std::thread, 8> readers;
    for (unsigned i = 0; i < readers.size(); ++i) {
        readers[i] = std::thread([&, i] {
            start.arrive_and_wait();
            const auto& published = table;
            observed[i] = published.data();
            last_entry_matches[i] = observed[i] && &published[63] == observed[i] + 63;
            entry_counts[i] = published.end() - published.begin();
        });
    }
    start.arrive_and_wait();
    entered.wait();
    release.count_down();
    for (auto& reader : readers) reader.join();
    REQUIRE_UNARY(calls == 1);
    for (unsigned i = 0; i < observed.size(); ++i) {
        CAPTURE(i);
        REQUIRE(last_entry_matches[i]);
        REQUIRE(entry_counts[i] == 64);
        REQUIRE(observed[i] == table.data());
    }
}

TEST_CASE("Failed materialization leaves the operation table unpublished") {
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
    REQUIRE_UNARY(failed && calls == 1);
    const auto* pointer = table.data();
    REQUIRE_UNARY(pointer && calls == 2 && &table[2] == pointer + 2);
    REQUIRE_UNARY(table.data() == pointer && calls == 2);

    ComponentOperationTable wrong_size;
    calls = 0;
    wrong_size.set_lazy(3, [&](auto& values) { values.resize(++calls == 1 ? 1 : 3); });
    failed = false;
    try { (void)wrong_size.data(); }
    catch (const std::logic_error&) { failed = true; }
    REQUIRE_UNARY(failed && calls == 1);
    REQUIRE_UNARY(wrong_size.data() && calls == 2);
}

TEST_CASE("Empty table materialization runs once") {
    ComponentOperationTable table;
    unsigned calls = 0;
    table.set_lazy(0, [&](auto&) { ++calls; });
    REQUIRE_UNARY(table.empty() && calls == 0);
    REQUIRE_UNARY(table.begin() == table.end() && calls == 1);
    (void)table.data();
    REQUIRE_UNARY(calls == 1);
}

TEST_CASE("Moving operation tables preserves identity and capture lifetime") {
    std::weak_ptr<const ComponentFrameLayout> retained_frame;
    std::weak_ptr<std::vector<VjCppScalarCfgCallArgument>> retained_operands;
    unsigned calls = 0;
    {
        std::string error;
        CheckedTypeNode integer;
        integer.kind = IR_TYPE_I64;
        auto graph = CheckedTypeGraph::admit_owned({integer}, {0}, error);
        REQUIRE_UNARY(graph && error.empty());
        auto layouts = CheckedValueLayouts::build(std::move(*graph), 4096, error);
        REQUIRE_UNARY(layouts && error.empty());
        auto owner = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
        const std::array<std::uint32_t, 1> words{1};
        auto frame = ComponentFrameLayout::freeze(owner, words, 4096, error);
        REQUIRE_UNARY(frame && error.empty());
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
                7, 11, ComponentOperationPlan::Kind::Literal, UINT32_MAX,
                0, 0, 91, static_cast<VJCompilerHostIdentity>(0), 0, *frame, *operands));
        });
        frame.reset();
        operands.reset();
        owner.reset();
        ComponentOperationTable before(std::move(source));
        REQUIRE_UNARY(!retained_frame.expired() && !retained_operands.expired() && calls == 0);
        const auto* canonical = before.data();
        REQUIRE_UNARY(canonical && calls == 1);
        ComponentOperationTable after;
        after = std::move(before);
        REQUIRE_UNARY(after.data() == canonical && &after[0] == canonical);
        REQUIRE_UNARY(after[0].function() == 7 && after[0].instruction() == 11 && after[0].literal() == 91);
        REQUIRE_UNARY(after[0].frame() == frame_identity);
        REQUIRE_UNARY(after[0].operands().data() == operand_identity && after[0].operands()[0].value == 0);
        REQUIRE_UNARY(calls == 1 && !retained_frame.expired() && !retained_operands.expired());
    }
    REQUIRE_UNARY(retained_frame.expired() && retained_operands.expired());
}

TEST_CASE("Candidate memory accounts for lazy table materialization") {
    for (std::size_t limit = 1; limit <= 2048; limit += 17) {
        auto memory = std::make_shared<ComponentCandidateMemory>(limit);
        try {
            ComponentOperationTable table(memory);
            table.set_lazy(2, [memory, payload = component_candidate_make_shared<int>(memory, 42)](auto& values) {
                REQUIRE_UNARY(*payload == 42);
                values.resize(2);
            });
            REQUIRE_UNARY(table.size() == 2);
            (void)table.data();
        } catch (const ComponentCandidateMemory::LimitExceeded&) {}
        REQUIRE_UNARY(memory->reserved_bytes() == 0);
    }
}
