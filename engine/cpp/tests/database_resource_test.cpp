#include "vj/database_resource.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <chrono>
#include <thread>
using namespace vj::engine::cpp;
struct Collision final : NativeResource { std::uint32_t kind() const noexcept override { return 20; } };
int main() {
    SqliteCleanupQueue cleanup;
    SqliteError failure;
    auto pool = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, failure); assert(pool);
    auto native = std::make_shared<DatabaseResource>(std::move(pool));
    ValueStore values;
    std::string error;
    auto layout = values.register_record_layout(std::array{ValueType{ValueKind::Int}}, error); assert(layout);
    const std::array fields{VjValue{VJ_VALUE_INT,0,0}};
    auto carrier = values.make_native_record(*layout, fields, native, error); assert(carrier);
    auto copy = values.copy_value(*carrier, error); assert(copy);
    assert(database_resource(values, *copy, error) == native);
    auto forged = values.make_record(*layout, fields, error); assert(forged);
    assert(!database_resource(values, *forged, error));
    auto collision = values.make_native_record(*layout, fields, std::make_shared<Collision>(), error);
    assert(collision && !database_resource(values, *collision, error));
    auto lease = native->acquire(failure); assert(lease);
    assert(lease->execute("CREATE TABLE data (value INTEGER)", {}, failure));
    assert(lease->control(SqliteTransactionControl::Begin, failure));
    assert(lease->execute("INSERT INTO data VALUES (42)", {}, failure));
    native->begin_close();
    assert(!native->acquire(failure) && native->status().leased == 1);
    assert(lease->query("SELECT value FROM data", {}, failure));
    lease.reset();
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while (!native->status().closed) {
        assert(std::chrono::steady_clock::now()<deadline);std::this_thread::yield();
    }
    assert(native->status().leased == 0 && native->status().available == 0);
    assert(!native->status().cleanup_error);
    auto second_pool = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, failure); assert(second_pool);
    auto second_owner = std::make_shared<DatabaseResource>(std::move(second_pool));
    auto retained_lease = second_owner->acquire(failure); assert(retained_lease);
    second_owner.reset();
    assert(retained_lease->query("SELECT 42", {}, failure));
    retained_lease.reset();
    std::cout << "C++ database capability lifecycle tests passed\n";
}
