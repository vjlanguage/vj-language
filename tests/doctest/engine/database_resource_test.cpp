#include "doctest/doctest.h"

#include "vj/database_resource.hpp"

#include <array>
#include <chrono>
#include <thread>

using namespace vj::engine::cpp;

namespace {

struct Collision final : NativeResource {
    std::uint32_t kind() const noexcept override { return 20; }
};

} // namespace

TEST_CASE("database resource leases retain ownership through asynchronous close") {
    SqliteCleanupQueue cleanup;
    SqliteError failure;
    auto pool = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, failure);
    REQUIRE(pool);
    auto native = std::make_shared<DatabaseResource>(std::move(pool));
    ValueStore values;
    std::string error;
    const auto layout = values.register_record_layout(std::array{ValueType{ValueKind::Int}}, error);
    REQUIRE(layout.has_value());
    const std::array fields{VjValue{VJ_VALUE_INT, 0, 0}};
    const auto carrier = values.make_native_record(*layout, fields, native, error);
    REQUIRE(carrier.has_value());
    const auto copy = values.copy_value(*carrier, error);
    REQUIRE(copy.has_value());
    CHECK(database_resource(values, *copy, error) == native);
    const auto forged = values.make_record(*layout, fields, error);
    REQUIRE(forged.has_value());
    CHECK_FALSE(database_resource(values, *forged, error));
    const auto collision = values.make_native_record(*layout, fields, std::make_shared<Collision>(), error);
    REQUIRE(collision.has_value());
    CHECK_FALSE(database_resource(values, *collision, error));

    auto lease = native->acquire(failure);
    REQUIRE(lease);
    REQUIRE(lease->execute("CREATE TABLE data (value INTEGER)", {}, failure));
    REQUIRE(lease->control(SqliteTransactionControl::Begin, failure));
    REQUIRE(lease->execute("INSERT INTO data VALUES (42)", {}, failure));
    native->begin_close();
    CHECK_FALSE(native->acquire(failure));
    CHECK(native->status().leased == 1);
    CHECK(lease->query("SELECT value FROM data", {}, failure));
    lease.reset();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!native->status().closed) {
        REQUIRE(std::chrono::steady_clock::now() < deadline);
        std::this_thread::yield();
    }
    CHECK(native->status().leased == 0);
    CHECK(native->status().available == 0);
    CHECK_FALSE(native->status().cleanup_error);

    auto second_pool = SqlitePool::open(":memory:", 1, {SqliteStorageProfile::RollbackFull, 100}, cleanup, failure);
    REQUIRE(second_pool);
    auto second_owner = std::make_shared<DatabaseResource>(std::move(second_pool));
    auto retained_lease = second_owner->acquire(failure);
    REQUIRE(retained_lease);
    second_owner.reset();
    CHECK(retained_lease->query("SELECT 42", {}, failure));
    retained_lease.reset();
}
