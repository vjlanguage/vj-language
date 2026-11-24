#include "doctest/doctest.h"

#include "vj/database_statement_registry.hpp"

#include <cstdlib>
#include <new>
#include <type_traits>

static thread_local bool fail_allocation = false;
void* operator new(std::size_t size) {
    if (fail_allocation) { fail_allocation = false; throw std::bad_alloc(); }
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

using namespace vj::engine::cpp;

TEST_CASE("database statement registry reservation commit and rollback") {
    using Registry = DatabaseStatementRegistry;
    static_assert(!std::is_move_constructible_v<Registry>);
    static_assert(!std::is_copy_constructible_v<Registry::Reservation>);
    Registry registry(2, 8);
    Registry::Error error{};
    {
        auto candidate = registry.prepare("abc", error);
        REQUIRE(candidate);
        CHECK_FALSE(registry.complete());
        CHECK(registry.bytes() == 3);
        CHECK_FALSE(registry.prepare("other", error));
        CHECK(error == Registry::Error::ActiveReservation);
        [[maybe_unused]] auto moved = std::move(*candidate);
        CHECK_FALSE(registry.complete());
    }
    CHECK(registry.complete());
    CHECK(registry.entries().empty());
    CHECK(registry.bytes() == 0);

    auto first = registry.prepare("abc", error);
    REQUIRE(first);
    CHECK(first->commit() == 1);
    auto duplicate = registry.prepare("abc", error);
    REQUIRE(duplicate);
    CHECK(duplicate->commit() == 1);
    CHECK(registry.bytes() == 3);
    CHECK(registry.entries().size() == 1);
    auto binary = registry.prepare(std::string_view("a\0b", 3), error);
    REQUIRE(binary);
    CHECK(binary->commit() == 2);
    CHECK(registry.bytes() == 6);
    CHECK(registry.entries().size() == 2);
    CHECK_FALSE(registry.prepare("x", error));
    CHECK(error == Registry::Error::Capacity);
    CHECK(registry.complete());
    CHECK(registry.bytes() == 6);

    Registry bytes(8, 3);
    CHECK_FALSE(bytes.prepare("four", error));
    CHECK(error == Registry::Error::Capacity);
    auto exact = bytes.prepare("abc", error);
    REQUIRE(exact);
    CHECK(exact->commit() == 1);
    CHECK_FALSE(bytes.prepare("x", error));
    CHECK(error == Registry::Error::Capacity);
    auto existing = bytes.prepare("abc", error);
    REQUIRE(existing);
    existing.reset();
    CHECK(bytes.complete());
    CHECK(bytes.entries().size() == 1);
    CHECK(bytes.bytes() == 3);

    Registry allocation;
    fail_allocation = true;
    CHECK_FALSE(allocation.prepare("long SQL statement requiring owned string allocation", error));
    CHECK(error == Registry::Error::Allocation);
    CHECK(allocation.complete());
    CHECK(allocation.entries().empty());
    CHECK(allocation.bytes() == 0);
    auto retry = allocation.prepare("abc", error);
    REQUIRE(retry);
    CHECK(retry->commit() == 1);
    fail_allocation = true;
    auto allocation_free = allocation.prepare("abc", error);
    REQUIRE(allocation_free);
    CHECK(allocation_free->commit() == 1);
    CHECK(fail_allocation);
    fail_allocation = false;
}
