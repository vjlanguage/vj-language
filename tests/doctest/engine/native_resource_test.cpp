#include "vj/value_store.hpp"
#include <array>
#include "doctest/doctest.h"
#include <iostream>

using namespace vj::engine::cpp;
struct Resource final : NativeResource {
    int& destroyed;
    explicit Resource(int& count) : destroyed(count) {}
    ~Resource() override { ++destroyed; }
    std::uint32_t kind() const noexcept override { return 1; }
};
TEST_CASE("native resource ownership and collection") {
    int destroyed = 0;
    ValueStore store, other;
    std::string error;
    const std::array fields{ValueType{ValueKind::Int}};
    auto layout = store.register_record_layout(fields, error); REQUIRE(layout);
    const std::array values{VjValue{VJ_VALUE_INT, 0, 0}};
    auto native = store.make_native_record(*layout, values, std::make_shared<Resource>(destroyed), error);
    REQUIRE(native);
    auto copy = store.copy_value(*native, error); REQUIRE((copy && copy->payload == native->payload));
    REQUIRE(store.native_resource(*copy, 1, error));
    REQUIRE(!store.native_resource(*copy, 2, error));
    REQUIRE(!other.native_resource(*copy, 1, error));
    auto forged = store.make_record(*layout, values, error); REQUIRE(forged);
    REQUIRE(!store.native_resource(*forged, 1, error));
    REQUIRE(!store.record_set(*copy, *layout, 0, {VJ_VALUE_INT, 0, 1}, error));
    const std::array roots{*copy};
    REQUIRE(store.collect(roots, error));
    REQUIRE((destroyed == 0 && store.native_resource(*copy, 1, error)));
    REQUIRE(store.native_resource(*native, 1, error));
    REQUIRE(store.collect({}, error));
    REQUIRE((destroyed == 1 && !store.native_resource(*copy, 1, error)));
    std::cout << "C++ native resource ownership tests passed\n";
}
