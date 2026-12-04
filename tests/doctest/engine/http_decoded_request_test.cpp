#include "doctest/doctest.h"

#include "vj/http_decoded_request.hpp"

#include <cstdint>
#include <string>
#include <vector>

TEST_CASE("HTTP decoded request owns multipart and duplicate media type semantics") {
    using namespace vj::engine::cpp;

    HttpTransportRequest multipart;
    multipart.method = "POST";
    multipart.path = "/upload";
    multipart.headers.emplace_back("Content-Type", "multipart/form-data; boundary=b");
    multipart.body = "--b\r\nContent-Disposition: form-data; name=file; filename=x.bin\r\n\r\n";
    multipart.body.append("\0\xff", 2);
    multipart.body += "\r\n--b--";
    const auto decoded_multipart = http_decode_request(multipart);
    CHECK(decoded_multipart.body_text.empty());
    CHECK(decoded_multipart.body_bytes.size() == multipart.body.size());
    CHECK(decoded_multipart.multipart_parts.size() == 1);
    CHECK((decoded_multipart.multipart_parts[0].bytes == std::vector<std::uint8_t>{0, 255}));
    CHECK_FALSE(decoded_multipart.multipart_error.has_value());

    HttpTransportRequest ordinary;
    ordinary.headers.emplace_back("Content-Type", "text/plain");
    ordinary.body = "hello";
    const auto decoded_ordinary = http_decode_request(ordinary);
    CHECK(decoded_ordinary.body_text == "hello");
    CHECK(decoded_ordinary.body_bytes.size() == ordinary.body.size());

    HttpTransportRequest similar_media_type;
    similar_media_type.headers.emplace_back("Content-Type", "multipart/form-datax; boundary=b");
    similar_media_type.body = "ordinary text";
    const auto decoded_similar = http_decode_request(similar_media_type);
    CHECK(decoded_similar.body_text == "ordinary text");
    CHECK(decoded_similar.multipart_parts.empty());
    CHECK_FALSE(decoded_similar.multipart_error.has_value());

    HttpTransportRequest duplicate;
    duplicate.headers.emplace_back("Content-Type", "multipart/form-data; boundary=b");
    duplicate.headers.emplace_back("content-type", "text/plain");
    duplicate.body = "ambiguous";
    const auto decoded_duplicate = http_decode_request(duplicate);
    CHECK(decoded_duplicate.body_text == "ambiguous");
    CHECK(decoded_duplicate.multipart_parts.empty());
    REQUIRE(decoded_duplicate.multipart_error.has_value());
    CHECK(*decoded_duplicate.multipart_error == "Duplicate request Content-Type");
}

TEST_CASE("HTTP decoded request applies UTF-8 replacement and body BOM policy") {
    using namespace vj::engine::cpp;

    const std::string raw = "\xef\xbb\xbf\xff";
    HttpTransportRequest request;
    request.body = raw;

    const auto decoded = http_decode_request(request);
    CHECK(decoded.body_text == "\xef\xbf\xbd");
    CHECK(decoded.body_bytes == std::vector<std::uint8_t>(raw.begin(), raw.end()));

    const std::string embedded_bom =
        "A"
        "\xef\xbb\xbf"
        "B"
        "\xe2\x82";
    request.body = embedded_bom;
    const auto decoded_embedded_bom = http_decode_request(request);
    CHECK(decoded_embedded_bom.body_text ==
          "A"
          "\xef\xbb\xbf"
          "B"
          "\xef\xbf\xbd");
    CHECK(decoded_embedded_bom.body_bytes ==
          std::vector<std::uint8_t>(embedded_bom.begin(), embedded_bom.end()));
}

TEST_CASE("HTTP multipart decoding accepts a configured larger part") {
    using namespace vj::engine::cpp;

    HttpTransportRequest request;
    request.headers.emplace_back("Content-Type", "multipart/form-data; boundary=b");
    request.body = "--b\r\nContent-Disposition: form-data; name=file; filename=x.bin\r\n\r\n";
    constexpr std::size_t payload_size = 10 * 1024 * 1024 + 1;
    request.body.append(payload_size, 'x');
    request.body += "\r\n--b--";
    vj::cpp_runtime::HttpMultipartFramingLimits limits;
    limits.maximum_part_bytes = request.body.size();
    const auto decoded = http_decode_request(std::move(request), limits);
    REQUIRE_FALSE(decoded.multipart_error.has_value());
    REQUIRE(decoded.multipart_parts.size() == 1);
    CHECK(decoded.multipart_parts[0].bytes.size() == payload_size);
}

TEST_CASE("HTTP request decoding consumes the ordered header buffer") {
    using namespace vj::engine::cpp;

    HttpTransportRequest request;
    request.headers.emplace_back("X-Example", std::string(128, 'A'));
    request.headers.emplace_back("x-example", "\xe9");
    const auto* rows = request.headers.data();
    const auto* ascii = request.headers[0].second.data();

    const auto decoded = http_decode_request(std::move(request));
    REQUIRE(decoded.headers.size() == 2);
    CHECK(decoded.headers.data() == rows);
    CHECK(decoded.headers[0].second.data() == ascii);
    CHECK(decoded.headers[0].first == "x-example");
    CHECK(decoded.headers[0].second == std::string(128, 'A'));
    CHECK(decoded.headers[1].first == "x-example");
    CHECK(decoded.headers[1].second == "\xc3\xa9");
}
