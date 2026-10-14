#include "vj/database_statement_registry.hpp"
#include <cassert>
#include <type_traits>
#include <cstdlib>
#include <new>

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
int main() {
    using Registry = DatabaseStatementRegistry;
    static_assert(!std::is_move_constructible_v<Registry>);
    static_assert(!std::is_copy_constructible_v<Registry::Reservation>);
    Registry registry(2, 8);
    Registry::Error error{};
    {
        auto candidate = registry.prepare("abc", error); assert(candidate);
        assert(!registry.complete() && registry.bytes() == 3);
        assert(!registry.prepare("other", error) && error == Registry::Error::ActiveReservation);
        auto moved = std::move(*candidate);
        assert(!registry.complete());
    }
    assert(registry.complete() && registry.entries().empty() && registry.bytes() == 0);
    auto first = registry.prepare("abc", error); assert(first && first->commit() == 1);
    auto duplicate = registry.prepare("abc", error); assert(duplicate && duplicate->commit() == 1);
    assert(registry.bytes() == 3 && registry.entries().size() == 1);
    auto binary = registry.prepare(std::string_view("a\0b", 3), error);
    assert(binary && binary->commit() == 2);
    assert(registry.bytes() == 6 && registry.entries().size() == 2);
    assert(!registry.prepare("x", error) && error == Registry::Error::Capacity);
    assert(registry.complete() && registry.bytes() == 6);
    Registry bytes(8, 3);
    assert(!bytes.prepare("four", error) && error == Registry::Error::Capacity);
    auto exact = bytes.prepare("abc", error); assert(exact && exact->commit() == 1);
    assert(!bytes.prepare("x", error) && error == Registry::Error::Capacity);
    auto existing = bytes.prepare("abc", error); assert(existing);
    existing.reset();
    assert(bytes.complete() && bytes.entries().size() == 1 && bytes.bytes() == 3);
    Registry allocation;
    fail_allocation = true;
    assert(!allocation.prepare("long SQL statement requiring owned string allocation", error));
    assert(error == Registry::Error::Allocation && allocation.complete());
    assert(allocation.entries().empty() && allocation.bytes() == 0);
    auto retry = allocation.prepare("abc", error); assert(retry && retry->commit() == 1);
    fail_allocation = true;
    auto allocation_free = allocation.prepare("abc", error);
    assert(allocation_free && allocation_free->commit() == 1 && fail_allocation);
    fail_allocation = false;
}
