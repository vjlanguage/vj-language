#include "doctest/doctest.h"

#include "vj/http_request_framing.hpp"

#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;
using vj::engine::cpp::HttpRequestFramingError;
using vj::engine::cpp::validate_http_request_framing;

TEST_CASE("HTTP request framing accepts only unambiguous supported inputs") {
    CHECK(validate_http_request_framing(Headers{{"host", "example.test"}}) ==
        HttpRequestFramingError::none);
    CHECK(validate_http_request_framing(
        Headers{{"Host", "example.test"}, {"Content-Length", "4"}}) ==
        HttpRequestFramingError::none);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4"}}) ==
        HttpRequestFramingError::none);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"transfer-encoding", " Chunked\t"}}) ==
        HttpRequestFramingError::none);
}

TEST_CASE("HTTP request framing rejects ambiguity before route dispatch") {
    CHECK(validate_http_request_framing(Headers{}) ==
        HttpRequestFramingError::missing_or_duplicate_host);
    CHECK(validate_http_request_framing(Headers{}, false) ==
          HttpRequestFramingError::none);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"HOST", "other.test"}}) ==
        HttpRequestFramingError::missing_or_duplicate_host);
    CHECK(validate_http_request_framing(Headers{{"host", "bad host"}}) ==
        HttpRequestFramingError::invalid_host);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4"},
            {"Content-Length", "4"}}) == HttpRequestFramingError::invalid_content_length);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4, 5"}}) ==
        HttpRequestFramingError::invalid_content_length);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"transfer-encoding", "chunked"},
            {"Transfer-Encoding", "chunked"}}) ==
        HttpRequestFramingError::unsupported_transfer_encoding);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"transfer-encoding", "gzip, chunked"}}) ==
        HttpRequestFramingError::unsupported_transfer_encoding);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4"},
            {"transfer-encoding", "chunked"}}) ==
        HttpRequestFramingError::conflicting_framing);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4"},
            {"transfer-encoding", "gzip"}}) ==
        HttpRequestFramingError::conflicting_framing);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "4"},
            {"transfer-encoding", "chunked"}, {"Transfer-Encoding", "chunked"}}) ==
        HttpRequestFramingError::conflicting_framing);
    CHECK(validate_http_request_framing(
        Headers{{"host", "example.test"}, {"content-length", "18446744073709551616"}}) ==
        HttpRequestFramingError::invalid_content_length);
}
