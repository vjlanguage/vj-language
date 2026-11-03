#include "vj/http_rate_limit.hpp"
#include <cassert>
#include <string>
#include <string_view>
int main() {
    using namespace vj::engine::cpp;
    HttpRateLimitStore limits;
    std::string error;
    auto first = limits.consume_at("api", "127.0.0.1", 1000, 2, 100, error);
    assert(first && first->allowed && first->remaining == 1 && first->retry_after_milliseconds == 0);
    auto second = limits.consume_at("api", "127.0.0.1", 1000, 2, 200, error);
    assert(second && second->allowed && second->remaining == 0);
    auto denied = limits.consume_at("api", "127.0.0.1", 1000, 2, 300, error);
    assert(denied && !denied->allowed && denied->retry_after_milliseconds == 800);
    assert(limits.consume_at("api", "127.0.0.2", 1000, 2, 300, error)->allowed);
    assert(limits.consume_at("other", "127.0.0.1", 1000, 2, 300, error)->allowed);
    assert(!limits.consume_at("api", "127.0.0.1", 1000, 2, 1099, error)->allowed);
    assert(limits.consume_at("api", "127.0.0.1", 1000, 2, 1100, error)->allowed);
    assert(!limits.consume_at("api", "127.0.0.1", 0, 2, 1100, error));
    assert(!limits.consume_at("api", "127.0.0.1", 1000, -1, 1100, error));
    assert(!limits.consume_at("api", "127.0.0.1", 1000, 2, 1099, error));
    assert(!limits.consume_at("api", "127.0.0.1", 1000, 0, 1100, error)->allowed);
    for (unsigned i=0; i<1000; ++i) assert(limits.consume_at("bulk", std::to_string(i), 1, 1, 1200, error)->allowed);
    assert(limits.active_bucket_count() >= 1000);
    assert(limits.consume_at("bulk", "new", 1, 1, 3000, error)->allowed);
    assert(limits.active_bucket_count() == 1);
    assert(!limits.consume_at("x", "y", 1000, 1, UINT64_MAX, error));
    HttpRateLimitStore staged;
    auto pending = staged.prepare_consume_at("stage", "remote", 1000, 1, 100, error); assert(pending);
    assert(staged.active_bucket_count() == 0 && pending->decision().allowed);
    assert(!staged.consume_at("stage", "remote", 1000, 1, 100, error));
    pending.reset();
    assert(staged.consume_at("stage", "remote", 1000, 1, 100, error)->allowed);
    auto expired = staged.prepare_consume_at("stage", "remote", 1000, 1, 1100, error); assert(expired);
    assert(expired->decision().allowed && staged.active_bucket_count() == 1);
    expired.reset(); // Withdrawal preserves both the old bucket and clock frontier.
    assert(!staged.consume_at("stage", "remote", 1000, 1, 200, error)->allowed);
    HttpRateLimitStore extreme;
    auto decision = extreme.consume_at("x", "y", INT64_MAX, INT64_MAX, 0, error);
    assert(decision && decision->remaining == INT64_MAX-1);
    HttpRateLimitStore keys;
    assert(keys.consume_at("a:b", "c", 1, 1, 0, error)->allowed);
    assert(keys.consume_at("a", "b:c", 1, 1, 0, error)->allowed);
    const std::string scope_storage = "!api!suffix";
    const std::string remote_storage = "!127.0.0.1!suffix";
    const std::string_view scope_view(scope_storage.data() + 1, 3);
    const std::string_view remote_view(remote_storage.data() + 1, 9);
    assert(keys.consume_at(scope_view, remote_view, 1000, 2, 0, error)->remaining == 1);
    assert(keys.consume_at("api", "127.0.0.1", 1000, 2, 1, error)->remaining == 0);
    assert(!keys.consume_at("api", "127.0.0.1", 1000, 2, 2, error)->allowed);
}
