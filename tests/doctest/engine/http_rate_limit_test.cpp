#include "doctest/doctest.h"

#include "vj/http_rate_limit.hpp"

#include <string>
#include <string_view>

using namespace vj::engine::cpp;

TEST_CASE("HTTP rate limits enforce fixed windows and prepared commits") {
    HttpRateLimitStore limits;
    std::string error;
    auto first = limits.consume_at("api", "127.0.0.1", 1000, 2, 100, error);
    REQUIRE(first);
    CHECK(first->allowed);
    CHECK(first->remaining == 1);
    CHECK(first->retry_after_milliseconds == 0);
    auto second = limits.consume_at("api", "127.0.0.1", 1000, 2, 200, error);
    REQUIRE(second);
    CHECK(second->allowed);
    CHECK(second->remaining == 0);
    auto denied = limits.consume_at("api", "127.0.0.1", 1000, 2, 300, error);
    REQUIRE(denied);
    CHECK_FALSE(denied->allowed);
    CHECK(denied->retry_after_milliseconds == 800);
    auto other_remote = limits.consume_at("api", "127.0.0.2", 1000, 2, 300, error);
    REQUIRE(other_remote);
    CHECK(other_remote->allowed);
    auto other_scope = limits.consume_at("other", "127.0.0.1", 1000, 2, 300, error);
    REQUIRE(other_scope);
    CHECK(other_scope->allowed);
    auto before_expiry = limits.consume_at("api", "127.0.0.1", 1000, 2, 1099, error);
    REQUIRE(before_expiry);
    CHECK_FALSE(before_expiry->allowed);
    auto at_expiry = limits.consume_at("api", "127.0.0.1", 1000, 2, 1100, error);
    REQUIRE(at_expiry);
    CHECK(at_expiry->allowed);
    CHECK_FALSE(limits.consume_at("api", "127.0.0.1", 0, 2, 1100, error));
    CHECK_FALSE(limits.consume_at("api", "127.0.0.1", 1000, -1, 1100, error));
    CHECK_FALSE(limits.consume_at("api", "127.0.0.1", 1000, 2, 1099, error));
    auto zero_limit = limits.consume_at("api", "127.0.0.1", 1000, 0, 1100, error);
    REQUIRE(zero_limit);
    CHECK_FALSE(zero_limit->allowed);

    for (unsigned i = 0; i < 1000; ++i) {
        auto decision = limits.consume_at("bulk", std::to_string(i), 1, 1, 1200, error);
        REQUIRE(decision);
        CHECK(decision->allowed);
    }
    CHECK(limits.active_bucket_count() >= 1000);
    auto after_cleanup = limits.consume_at("bulk", "new", 1, 1, 3000, error);
    REQUIRE(after_cleanup);
    CHECK(after_cleanup->allowed);
    CHECK(limits.active_bucket_count() == 1);
    CHECK_FALSE(limits.consume_at("x", "y", 1000, 1, UINT64_MAX, error));

    HttpRateLimitStore staged;
    auto pending = staged.prepare_consume_at("stage", "remote", 1000, 1, 100, error);
    REQUIRE(pending);
    CHECK(staged.active_bucket_count() == 0);
    CHECK(pending->decision().allowed);
    CHECK_FALSE(staged.consume_at("stage", "remote", 1000, 1, 100, error));
    pending.reset();
    auto after_withdrawal = staged.consume_at("stage", "remote", 1000, 1, 100, error);
    REQUIRE(after_withdrawal);
    CHECK(after_withdrawal->allowed);
    auto expired = staged.prepare_consume_at("stage", "remote", 1000, 1, 1100, error);
    REQUIRE(expired);
    CHECK(expired->decision().allowed);
    CHECK(staged.active_bucket_count() == 1);
    expired.reset(); // Withdrawal preserves both the old bucket and clock frontier.
    auto clock_frontier = staged.consume_at("stage", "remote", 1000, 1, 200, error);
    REQUIRE(clock_frontier);
    CHECK_FALSE(clock_frontier->allowed);

    HttpRateLimitStore extreme;
    auto decision = extreme.consume_at("x", "y", INT64_MAX, INT64_MAX, 0, error);
    REQUIRE(decision);
    CHECK(decision->remaining == INT64_MAX - 1);
    HttpRateLimitStore keys;
    auto first_key = keys.consume_at("a:b", "c", 1, 1, 0, error);
    REQUIRE(first_key);
    CHECK(first_key->allowed);
    auto second_key = keys.consume_at("a", "b:c", 1, 1, 0, error);
    REQUIRE(second_key);
    CHECK(second_key->allowed);
    const std::string scope_storage = "!api!suffix";
    const std::string remote_storage = "!127.0.0.1!suffix";
    const std::string_view scope_view(scope_storage.data() + 1, 3);
    const std::string_view remote_view(remote_storage.data() + 1, 9);
    auto view_first = keys.consume_at(scope_view, remote_view, 1000, 2, 0, error);
    REQUIRE(view_first);
    CHECK(view_first->remaining == 1);
    auto view_second = keys.consume_at("api", "127.0.0.1", 1000, 2, 1, error);
    REQUIRE(view_second);
    CHECK(view_second->remaining == 0);
    auto view_denied = keys.consume_at("api", "127.0.0.1", 1000, 2, 2, error);
    REQUIRE(view_denied);
    CHECK_FALSE(view_denied->allowed);
}
