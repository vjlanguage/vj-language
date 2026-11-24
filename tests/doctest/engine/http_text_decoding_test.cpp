#include "doctest/doctest.h"

#include "vj/http_text_decoding.hpp"
#include "vj/utf8_scalars.hpp"

#include <string>
#include <string_view>

using namespace vj::engine::cpp;

TEST_CASE("HTTP text decoding preserves valid text and repairs invalid UTF-8") {
    const std::string replacement = "\xef\xbf\xbd";
    CHECK(http_utf8_text(std::string("a\0b", 3)) == std::string("a\0b", 3));
    CHECK(http_utf8_text("\xe2\x82") == replacement);
    CHECK(http_utf8_text("\xe2\x82" "A") == replacement + "A");
    CHECK(http_utf8_text("\xed\xa0\x80") == replacement + replacement + replacement);
    CHECK(http_utf8_text("\xf4\x90\x80\x80") == replacement + replacement + replacement + replacement);
    CHECK(http_utf8_text("\xef\xbb\xbf") == "\xef\xbb\xbf");
    CHECK(http_utf8_text("\xf0\x9f\x98\x80") == "\xf0\x9f\x98\x80");
    CHECK(http_latin1_text(std::string("\0\xff", 2)) == std::string("\0\xc3\xbf", 3));

    for (unsigned first = 0; first < 256; ++first) {
        const std::string input(1, static_cast<char>(first));
        const auto utf8 = http_utf8_text(input);
        const auto latin1 = http_latin1_text(input);
        CHECK(valid_utf8(utf8));
        CHECK(valid_utf8(latin1));
        for (unsigned second = 0; second < 256; ++second) {
            std::string pair = input;
            pair.push_back(static_cast<char>(second));
            CHECK(valid_utf8(http_utf8_text(pair)));
        }
    }

    // Vary every continuation byte around restricted first-continuation bounds.
    for (unsigned first : {0xe0u, 0xedu, 0xf0u, 0xf4u}) {
        for (unsigned second = 0; second < 256; ++second) {
            for (unsigned third : {0u, 0x7fu, 0x80u, 0xbfu, 0xc0u, 0xffu}) {
                std::string input;
                for (unsigned byte : {first, second, third}) input.push_back(static_cast<char>(byte));
                if (first >= 0xf0) input.push_back(static_cast<char>(0x80));
                CHECK(valid_utf8(http_utf8_text(input)));
            }
        }
    }
}
