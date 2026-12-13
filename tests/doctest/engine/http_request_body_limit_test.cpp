#include "doctest/doctest.h"

#include "vj/http_request_body_limit.hpp"

#include <cstddef>
#include <limits>

TEST_CASE("HTTP request body limit uses the shared bounded configuration range") {
    using namespace vj::engine::cpp;

    CHECK(http_max_request_body_bytes == 4097ULL * 1024 * 1024);
    CHECK_FALSE(valid_http_request_body_limit(0));
    CHECK(valid_http_request_body_limit(1));
    CHECK(valid_http_request_body_limit(http_max_request_body_bytes));
    CHECK_FALSE(valid_http_request_body_limit(http_max_request_body_bytes + 1));
    CHECK_FALSE(valid_http_request_body_limit(std::numeric_limits<std::size_t>::max()));
}
