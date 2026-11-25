#include "doctest/doctest.h"

#include "vj/http_host_authority.hpp"

#include <string_view>

using vj::engine::cpp::is_valid_http_host_authority;

TEST_CASE("HTTP Host authority accepts RFC host forms") {
    for (const auto host : {"example.test", "example.test:8080", "127.0.0.1", "[::1]",
             "[2001:db8::1]:443", "[v1.fe80]", "exa%6Dple.test"}) {
        CHECK(is_valid_http_host_authority(host));
    }
}

TEST_CASE("HTTP Host authority rejects malformed forms") {
    for (const auto host : {":80", "bad host", "user@example.test", "example.test:abc",
             "example.test:80:90", "[bad]", "[::1", "[::1]suffix", "[fe80::1%en0]", "bad%2"}) {
        CHECK_FALSE(is_valid_http_host_authority(host));
    }
}
