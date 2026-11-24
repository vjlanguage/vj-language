#include "doctest/doctest.h"

#include "vj/url_runtime.hpp"

#include <string_view>
#include <utility>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("URL path segment decoding agrees with strict UTF-8 contract") {
    const std::vector<std::pair<std::string_view, std::string_view>> valid{
        {"a+b%20%C3%A9", "a+b é"},
        {"%2B%252F", "+%2F"},
        {"raw+plus", "raw+plus"},
        {"é", "é"},
    };
    for (const auto& [encoded, expected] : valid) {
        const auto decoded = url_detail::decode_path_segment(encoded);
        REQUIRE((decoded));
        CHECK(*decoded == expected);
    }

    const std::vector<std::string_view> invalid{
        "%", "%ZZ", "%ED%A0%80", "%F0%9F", "%C0%AF", "%E0%80%AF", "%F4%90%80%80",
    };
    for (const auto encoded : invalid) CHECK_FALSE(url_detail::decode_path_segment(encoded));
}
