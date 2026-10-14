#include "vj/value_store.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace vj::engine::cpp;
struct Resource final : NativeResource {
    int& destroyed;
    explicit Resource(int& count) : destroyed(count) {}
    ~Resource() override { ++destroyed; }
    std::uint32_t kind() const noexcept override { return 1; }
};
int main() {
    int destroyed = 0;
    ValueStore store, other;
    std::string error;
    const std::array fields{ValueType{ValueKind::Int}};
    auto layout = store.register_record_layout(fields, error); assert(layout);
    const std::array values{VjValue{VJ_VALUE_INT, 0, 0}};
    auto native = store.make_native_record(*layout, values, std::make_shared<Resource>(destroyed), error);
    assert(native);
    auto copy = store.copy_value(*native, error); assert(copy && copy->payload == native->payload);
    assert(store.native_resource(*copy, 1, error));
    assert(!store.native_resource(*copy, 2, error));
    assert(!other.native_resource(*copy, 1, error));
    auto forged = store.make_record(*layout, values, error); assert(forged);
    assert(!store.native_resource(*forged, 1, error));
    assert(!store.record_set(*copy, *layout, 0, {VJ_VALUE_INT, 0, 1}, error));
    const std::array roots{*copy};
    assert(store.collect(roots, error));
    assert(destroyed == 0 && store.native_resource(*copy, 1, error));
    assert(store.native_resource(*native, 1, error));
    assert(store.collect({}, error));
    assert(destroyed == 1 && !store.native_resource(*copy, 1, error));
    std::cout << "C++ native resource ownership tests passed\n";
}
