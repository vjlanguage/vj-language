#include "vj/http_multipart_framing.hpp"
#include "doctest/doctest.h"
#include <string>

TEST_CASE("http multipart framing behavior") {
    using namespace vj::cpp_runtime;
    std::string error;
    const std::string payload = std::string("abc\0", 4) + "\r\n--boundaryXdef";
    const std::string body = "preamble\r\n--boundary\r\nContent-Disposition: form-data; name=\"file\"\r\n\r\n" + payload + "\r\n--boundary--\r\nepilogue";
    auto parts = http_multipart_framing(body, "boundary", {}, error);
    REQUIRE((parts && parts->size() == 1 && (*parts)[0].bytes == payload));
    REQUIRE((*parts)[0].headers == "Content-Disposition: form-data; name=\"file\"");
    REQUIRE(error.empty());
    auto empty = http_multipart_framing("--b--", "b", {}, error);
    REQUIRE((empty && empty->empty()));
    auto pair = http_multipart_framing("--b\r\n\r\nx\r\n--b \t\r\n\r\n\r\n--b--", "b", {}, error);
    REQUIRE((pair && pair->size() == 2 && (*pair)[0].bytes == "x" && (*pair)[1].bytes.empty()));
    for (std::size_t cut = 0; cut < body.find("--boundary--") + 12; ++cut) {
        REQUIRE(!http_multipart_framing(std::string_view(body).substr(0, cut), "boundary", {}, error));
    }
    REQUIRE(!http_multipart_framing(body, "boundary", {0, 65536}, error));
    REQUIRE(!http_multipart_framing(body, "boundary", {1000, 1}, error));
    REQUIRE(!http_multipart_framing(body, "bad\r\n", {}, error));
    REQUIRE(!http_multipart_framing(body, "", {}, error));
    REQUIRE(!http_multipart_framing(body, std::string(71, 'b'), {}, error));
    REQUIRE(!http_multipart_framing("--b\r\nBroken\r\n--b\r\nX: y\r\n\r\nz\r\n--b--", "b", {}, error));
}
