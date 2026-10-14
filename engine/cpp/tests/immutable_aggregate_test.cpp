#include "vj/value_store.hpp"

#include <array>
#include <cassert>
#include <cstdlib>
#include <new>
#include <vector>

using namespace vj::engine::cpp;

namespace {
// Failure is consumed once so reporting the error can allocate normally.
thread_local int allocation_failure = -1;
bool same(VjValue left, VjValue right) {
    return left.tag == right.tag && left.auxiliary == right.auxiliary && left.payload == right.payload;
}
VjValue integer(std::size_t value) { return {VJ_VALUE_INT, 0, value}; }
}

void* operator new(std::size_t size) {
    if (allocation_failure >= 0 && allocation_failure-- == 0) {
        allocation_failure = -1;
        throw std::bad_alloc();
    }
    if (void* result = std::malloc(size ? size : 1)) return result;
    throw std::bad_alloc();
}
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }

int main() {
    ValueStore values;
    std::string error;
    const auto layout = *values.register_aggregate_layouts(std::array{
        AggregateLayout{AggregateKind::Array, {{ValueKind::Int}}}}, error);
    for (const std::size_t length : {31U,32U,33U,1023U,1024U,1025U,32767U,32768U,32769U}) {
        std::vector<VjValue> items;
        for (std::size_t index = 0; index < length; ++index) items.push_back(integer(index));
        const auto original = *values.make_typed_array(layout[0], items, error);
        const auto allocations = values.allocation_count();
        auto changed = *values.copy_value(original, error);
        assert(same(changed, original) && values.allocation_count() == allocations);
        assert(values.array_set(changed, length - 1, integer(999999), error));
        auto appended = changed;
        assert(values.array_append(appended, integer(777777), error));
        assert(values.array_length(original, error) == length);
        assert(values.array_length(changed, error) == length);
        assert(values.array_length(appended, error) == length + 1);
        for (std::size_t index = 0; index < length; ++index) {
            assert(values.array_get(original, index, error)->payload == index);
            assert(values.array_get(changed, index, error)->payload == (index == length - 1 ? 999999 : index));
            assert(values.array_get(appended, index, error)->payload == (index == length - 1 ? 999999 : index));
        }
        assert(values.array_get(appended, length, error)->payload == 777777);
        assert(values.collect(std::array{original,changed,appended}, error));
        assert(values.array_get(original, length - 1, error)->payload == length - 1);
        assert(values.collect(std::span<const VjValue>{}, error));
        error.clear();
        assert(!values.array_length(original, error));
        error.clear();
    }
    // Exercise failures while cloning branches and while growing a new root.
    for (const std::size_t length : {32U, 1024U, 1025U, 32768U}) {
        std::vector<VjValue> items(length, integer(1));
        const auto base = *values.make_typed_array(layout[0], items, error);
        for (unsigned operation = 0; operation < 2; ++operation) {
            unsigned failures = 0, successes = 0;
            for (int budget = 0; budget < 40; ++budget) {
                auto slot = base;
                allocation_failure = budget;
                const bool ok = operation == 0
                    ? values.array_set(slot, length - 1, integer(9), error)
                    : values.array_append(slot, integer(9), error);
                allocation_failure = -1;
                if (ok) {
                    ++successes;
                    assert(!same(slot, base));
                    assert(values.array_get(slot, operation == 0 ? length - 1 : length, error)->payload == 9);
                } else {
                    ++failures;
                    assert(same(slot, base) && !error.empty());
                }
                error.clear();
                assert(values.array_length(base, error) == length);
                assert(values.array_get(base, length - 1, error)->payload == 1);
            }
            assert(failures && successes);
        }
        assert(values.collect(std::span<const VjValue>{}, error));
    }
    const auto array = *values.make_typed_array(layout[0], std::array{integer(1)}, error);
    const auto record_layout = *values.register_record_layout(std::array{ValueType{ValueKind::Int}}, error);
    const auto record = *values.make_record(record_layout, std::array{integer(1)}, error);
    const auto object = *values.make_object(error);
    for (unsigned operation = 0; operation < 4; ++operation) {
        unsigned failures = 0, successes = 0;
        for (int budget = 0; budget < 20; ++budget) {
            auto slot = operation < 2 ? array : operation == 2 ? record : object;
            const auto before = slot;
            allocation_failure = budget;
            const bool ok = operation == 0 ? values.array_set(slot, 0, integer(9), error)
                : operation == 1 ? values.array_append(slot, integer(9), error)
                : operation == 2 ? values.record_set(slot, record_layout, 0, integer(9), error)
                : values.object_set(slot, "field", integer(9), error);
            allocation_failure = -1;
            if (ok) { ++successes; assert(!same(slot, before)); }
            else { ++failures; assert(same(slot, before)); assert(!error.empty()); }
            error.clear();
            assert(values.array_get(array, 0, error)->payload == 1);
            assert(values.array_length(array, error) == 1);
            assert(values.record_get(record, record_layout, 0, error)->payload == 1);
        }
        assert(failures && successes);
    }
    assert(values.collect(std::span<const VjValue>{}, error));
    assert(values.live_allocation_count() == 0);
}
