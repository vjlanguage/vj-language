#include "doctest/doctest.h"

#include "vj/http_response_body.hpp"

using vj::engine::cpp::HttpResponseBodyPolicy;
using vj::engine::cpp::http_response_body_policy;

TEST_CASE("HTTP HEAD suppresses content and reports representation length") {
    const HttpResponseBodyPolicy expected{true, 7};
    CHECK(http_response_body_policy(200, true, 7) == expected);
}

TEST_CASE("HTTP no-content statuses suppress content") {
    const HttpResponseBodyPolicy no_length{true, std::nullopt};
    CHECK(http_response_body_policy(204, false, 7) == no_length);
    CHECK(http_response_body_policy(304, false, 7) == no_length);
}

TEST_CASE("HTTP 205 responses retain explicit body data") {
    const HttpResponseBodyPolicy ordinary{};
    CHECK(http_response_body_policy(205, false, 7) == ordinary);
}

TEST_CASE("HTTP ordinary responses retain content") {
    const HttpResponseBodyPolicy ordinary{};
    CHECK(http_response_body_policy(200, false, 7) == ordinary);
}
