#include "doctest/doctest.h"

#include "vj/url_runtime.hpp"

using namespace vj::engine::cpp;

TEST_CASE("URL query pairs follow form decoding semantics") {
    const auto pairs = url_detail::parse_query_pairs(
        "?a=one&a=two&space=x+y&utf=%C3%A9&bad=%E0%A4&literal=%ZZ&eq=x=y&&empty&bom=%EF%BB%BF");

    REQUIRE(pairs.size() == 9);
    CHECK(pairs[0].first == "a");
    CHECK(pairs[0].second == "one");
    CHECK(pairs[1].first == "a");
    CHECK(pairs[1].second == "two");
    CHECK(pairs[2].first == "space");
    CHECK(pairs[2].second == "x y");
    CHECK(pairs[3].first == "utf");
    CHECK(pairs[3].second == "é");
    CHECK(pairs[4].first == "bad");
    CHECK(pairs[4].second == "�");
    CHECK(pairs[5].first == "literal");
    CHECK(pairs[5].second == "%ZZ");
    CHECK(pairs[6].first == "eq");
    CHECK(pairs[6].second == "x=y");
    CHECK(pairs[7].first == "empty");
    CHECK(pairs[7].second.empty());
    CHECK(pairs[8].first == "bom");
    CHECK(pairs[8].second == "﻿");
    CHECK(url_detail::parse_query_pairs("").empty());
}
