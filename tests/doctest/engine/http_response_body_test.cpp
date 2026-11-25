#include "doctest/doctest.h"

#include "vj/http_response_body.hpp"

using vj::engine::cpp::HttpResponseBodyPolicy;
using vj::engine::cpp::http_response_body_policy;

TEST_CASE("HTTP HEAD suppresses content and reports representation length") {
    const HttpResponseBodyPolicy expected{true, 7};
    CHECK(http_response_body_policy(200, true, 7) == expected);
}

TEST_CASE("HTTP no-content statuses use their required framing") {
    const HttpResponseBodyPolicy no_length{true, std::nullopt};
    const HttpResponseBodyPolicy zero_length{true, 0};
    CHECK(http_response_body_policy(204, false, 7) == no_length);
    CHECK(http_response_body_policy(205, false, 7) == zero_length);
    CHECK(http_response_body_policy(304, false, 7) == no_length);
}

TEST_CASE("HTTP ordinary responses retain content") {
    const HttpResponseBodyPolicy ordinary{};
    CHECK(http_response_body_policy(200, false, 7) == ordinary);
}
