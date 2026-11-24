#include "doctest/doctest.h"

#include "vj/http_decoded_request.hpp"

TEST_CASE("HTTP decoded request owns multipart and duplicate media type semantics") {
    using namespace vj::engine::cpp;

    HttpTransportRequest multipart;
    multipart.method = "POST";
    multipart.path = "/upload";
    multipart.headers.emplace_back(
        "Content-Type", "multipart/form-data; boundary=b");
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
    similar_media_type.headers.emplace_back(
        "Content-Type", "multipart/form-datax; boundary=b");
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
