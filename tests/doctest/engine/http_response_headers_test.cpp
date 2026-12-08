#include "doctest/doctest.h"

#include "vj/http_response_headers.hpp"
#include "vj/http_transport.hpp"

#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;
using vj::engine::cpp::validate_http_response_headers;

TEST_CASE("HTTP response headers preserve UTF-8 strings") {
    const Headers headers{{"content-type", "text/plain"}, {"x-text", "雪"}, {"x-tab", "a\tb"}};
    const auto result = validate_http_response_headers(headers);
    CHECK(result.valid);
    CHECK(result.invalid_header_index == headers.size());
}

TEST_CASE("HTTP transport validates retained header bytes after their source is released") {
    using vj::engine::cpp::HttpTransportText;
    auto storage = std::make_shared<const std::string>("abcdefghijklmnopqrstuvwxyz雪");
    const auto size = storage->size();
    const auto* pointer = storage->data();
    HttpTransportText text(std::shared_ptr<const char>(storage, pointer), size);
    storage.reset();
    std::vector<std::pair<HttpTransportText, HttpTransportText>> headers;
    headers.emplace_back("x-text", std::move(text));
    CHECK(headers[0].second.view().data() == pointer);
    CHECK(validate_http_response_headers(headers).valid);
    headers.emplace_back("X-Text", "duplicate");
    const auto repeated = validate_http_response_headers(headers);
    CHECK(repeated.valid);
    CHECK(repeated.invalid_header_index == headers.size());
}

TEST_CASE("HTTP response framing fields remain transport-owned for HEAD") {
    const Headers head_length{{"Content-Length", "12"}};
    const auto rejected = validate_http_response_headers(head_length);
    CHECK_FALSE(rejected.valid);
    CHECK(rejected.invalid_header_index == 0);
}

TEST_CASE("HTTP response headers reject invalid syntax and transport-owned framing") {
    CHECK_FALSE(validate_http_response_headers(Headers{{"bad name", "value"}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"x-test", "bad\nvalue"}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"x-test", std::string(1, '\x7f')}}).valid);
    CHECK_FALSE(
        validate_http_response_headers(Headers{{"x-text", std::string(1, static_cast<char>(0x80))}})
            .valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"content-length", "1"}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"transfer-encoding", "chunked"}}).valid);
}

TEST_CASE("HTTP response headers reject repeated Content-Type and preserve list fields") {
    const auto repeated_content_type = validate_http_response_headers(
        Headers{{"content-type", "text/plain"}, {"Content-Type", "application/json"}});
    CHECK_FALSE(repeated_content_type.valid);
    CHECK(repeated_content_type.invalid_header_index == 1);
    CHECK(validate_http_response_headers(
              Headers{{"x-custom", "one"}, {"X-CUSTOM", "two"},
                      {"set-cookie", "a=1; Path=/"}, {"Set-Cookie", "b=2; Path=/"}})
              .valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"Date", "caller-value"}}).valid);
    CHECK(validate_http_response_headers(Headers{{"uWebSockets", "caller-value"}}).valid);

    Headers many_unique_headers;
    many_unique_headers.reserve(4097);
    for (std::size_t index = 0; index < 4096; ++index)
        many_unique_headers.emplace_back("x-" + std::to_string(index), "value");
    const auto many_unique_result = validate_http_response_headers(many_unique_headers);
    CHECK(many_unique_result.valid);

    many_unique_headers.emplace_back("X-0", "duplicate");
    const auto repeated = validate_http_response_headers(many_unique_headers);
    CHECK(repeated.valid);
    CHECK(repeated.invalid_header_index == many_unique_headers.size());
}

TEST_CASE("HTTP response headers retain invalid field indexes after repeated fields") {
    const Headers common_first{{"x-custom", "a"}, {"Cache-Control", "no-store"},
        {"CACHE-CONTROL", "private"}, {"X-CUSTOM", "b"}};
    CHECK(validate_http_response_headers(common_first).valid);

    auto unknown_first = common_first;
    std::swap(unknown_first[2], unknown_first[3]);
    CHECK(validate_http_response_headers(unknown_first).valid);

    unknown_first.emplace_back("x-invalid", "line\nbreak");
    const auto invalid = validate_http_response_headers(unknown_first);
    CHECK_FALSE(invalid.valid);
    CHECK(invalid.invalid_header_index == 4);
}
