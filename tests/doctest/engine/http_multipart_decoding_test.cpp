#include "vj/http_multipart_decoding.hpp"
#include "doctest/doctest.h"
TEST_CASE("http multipart decoding behavior") {
    using namespace vj::engine::cpp;
    std::string error;
    auto parameters = http_mime_parameters("Multipart/Form-Data; boundary=\"a;b\"; x=\"a\\\"b\"", error);
    REQUIRE((parameters && parameters->type == "multipart/form-data" && parameters->parameters.at("boundary") == "a;b" && parameters->parameters.at("x") == "a\"b"));
    REQUIRE(!http_mime_parameters("x; a=b; A=c", error));
    REQUIRE(http_mime_parameters("x; a=b; A=b", error));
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
    auto utf8_charset = http_decode_multipart("--b\r\nContent-Disposition: form-data; name=_charset_\r\n\r\nutf-8\r\n--b--", "multipart/form-data; boundary=b", {}, error);
    REQUIRE((utf8_charset && utf8_charset->size() == 1 && (*utf8_charset)[0].text == "utf-8"));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=_charset_\r\n\r\niso-8859-1\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart("--b\r\nContent-Disposition: form-data; name=x\r\nContent-Transfer-Encoding: base64\r\n\r\neg==\r\n--b--", "multipart/form-data; boundary=b", {}, error));
    REQUIRE(!http_decode_multipart(body, "multipart/form-data; boundary=b", {1,65536}, error));
    const auto bad_second = std::string("--b\r\nContent-Disposition: form-data; name=x\r\n\r\nok\r\n--b\r\nMissing-colon\r\n\r\nz\r\n--b--");
    REQUIRE(!http_decode_multipart(bad_second, "multipart/form-data; boundary=b", {}, error));
}
