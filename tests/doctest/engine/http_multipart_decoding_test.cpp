#include "vj/http_multipart_decoding.hpp"
#include "doctest/doctest.h"
TEST_CASE("http multipart decoding behavior") {
    using namespace vj::engine::cpp;
    std::string error;
    auto parameters = http_mime_parameters("Multipart/Form-Data; boundary=\"a;b\"; x=\"a\\\"b\"", error);
    REQUIRE((parameters && parameters->type == "multipart/form-data" && parameters->parameters.at("boundary") == "a;b" && parameters->parameters.at("x") == "a\"b"));
    REQUIRE(!http_mime_parameters("x; a=b; A=c", error));
    REQUIRE(!http_mime_parameters("x; a=b; A=b", error));
    REQUIRE(!http_mime_parameters("x; a=\"bad", error));
    REQUIRE(!http_mime_parameters("x; a=\"bad\r\n\"", error));
    const std::string binary("\0\xff", 2);
    auto body = std::string("--b\r\nContent-Disposition: form-data; name=\"upload\"; filename=\"dir/file.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n") + binary + "\r\n--b\r\nContent-Disposition: form-data; name=text\r\n\r\n" + binary + "\r\n--b--";
    auto decoded = http_decode_multipart(body, "multipart/form-data; boundary=\"b\"", {}, error);
    REQUIRE((decoded && decoded->size() == 2));
    REQUIRE(((*decoded)[0].file_name == "file.bin" && !(*decoded)[0].text && (*decoded)[0].bytes == std::vector<std::uint8_t>({0,255})));
    REQUIRE(((*decoded)[1].text == std::string("\0\xef\xbf\xbd",4) && !(*decoded)[1].file_name));
    REQUIRE(!http_decode_multipart(body, "multipart/form-data", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Disposition: form-data; name=y\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain\r\nContent-Type: application/json\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x; filename*=utf-8''x\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    auto extension_parameter = http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x; creation-date*=utf-8''today\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error);
    REQUIRE((extension_parameter && extension_parameter->size() == 1 && (*extension_parameter)[0].text == "z"));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x; filename*0*=utf-8''x\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    auto unicode_metadata = http_decode_multipart("--b\r\nContent-Disposition: FORM-DATA; NAME=\"头像\"; FILENAME=\"目录/照片.png\"\r\n\r\ndata\r\n--b--", "multipart/form-data; boundary=b", {}, error);
    REQUIRE((unicode_metadata && unicode_metadata->size() == 1 && (*unicode_metadata)[0].field_name == "头像" && (*unicode_metadata)[0].file_name == "照片.png"));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain; charset=iso-8859-1\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Transfer-Encoding: base64\r\n\r\neg==\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart(body, "multipart/form-data; boundary=b", {1,65536}, error));
    const auto bad_second = std::string("--b\r\nContent-Disposition: form-data; name=x\r\n\r\nok\r\n--b\r\nMissing-colon\r\n\r\nz\r\n--b--");
    REQUIRE(!http_decode_multipart(bad_second, "multipart/form-data; boundary=b", {}, error));
}

TEST_CASE("http multipart UTF-8 charset labels") {
    using namespace vj::engine::cpp;
    std::string error;
    for (const auto label : {"unicode-1-1-utf-8", "unicode11utf8", "unicode20utf8", "utf-8", "utf8", "UTF8", "x-unicode20utf8"}) {
        const auto input = std::string("--b\r\nContent-Disposition: form-data; name=_charset_\r\n\r\n") + label + "\r\n--b--";
        auto utf8_charset = http_decode_multipart(input, "multipart/form-data; boundary=b", {}, error);
        REQUIRE((utf8_charset && utf8_charset->size() == 1 && (*utf8_charset)[0].text == label));

        const auto part_input = std::string("--b\r\nContent-Disposition: form-data; name=value\r\nContent-Type: text/plain; charset=") + label + "\r\n\r\ntext\r\n--b--";
        auto utf8_part = http_decode_multipart(part_input, "multipart/form-data; boundary=b", {}, error);
        REQUIRE((utf8_part && utf8_part->size() == 1 && (*utf8_part)[0].text == "text"));
    }
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=_charset_\r\n\r\niso-8859-1\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain; charset=iso-8859-1\r\n\r\nz\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE((http_decode_multipart("--b\r\nContent-Disposition: form-data; name=_charset_\r\n\r\n\t\n\f\rUTF8\f\n\r \r\n--b--", "multipart/form-data; boundary=b", {}, error).has_value()));
    REQUIRE((http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Type: text/plain; charset=\" UTF8\t\"\r\n\r\ntext\r\n--b--", "multipart/form-data; boundary=b", {}, error).has_value()));
}

TEST_CASE("http multipart quoted-pair decodes obs-text after parameter parsing") {
    using namespace vj::engine::cpp;
    std::string error;
    std::string body =
        "--VjBoundary\r\nContent-Disposition: form-data; name=\"left\\";
    body.push_back(static_cast<char>(0xff));
    body += "right\"; filename=\"dir/file\\";
    body.push_back(static_cast<char>(0xff));
    body += ".txt\"\r\n\r\npayload\r\n--VjBoundary--\r\n";

    const auto decoded =
        http_decode_multipart(body, "multipart/form-data; boundary=VjBoundary", {}, error);
    REQUIRE(decoded.has_value());
    REQUIRE(decoded->size() == 1);
    CHECK((*decoded)[0].field_name == "left\xef\xbf\xbdright");
    CHECK((*decoded)[0].file_name == "file\xef\xbf\xbd.txt");
    CHECK((*decoded)[0].bytes == std::vector<std::uint8_t>({'p', 'a', 'y', 'l', 'o', 'a', 'd'}));
}
