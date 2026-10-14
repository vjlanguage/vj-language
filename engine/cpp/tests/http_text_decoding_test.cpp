#include "vj/http_text_decoding.hpp"
#include "vj/utf8_scalars.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace vj::engine::cpp;
void emit(std::string_view result) {
    assert(result.size() <= 255);
    const unsigned char length = static_cast<unsigned char>(result.size());
    assert(std::fwrite(&length, 1, 1, stdout) == 1);
    assert(std::fwrite(result.data(), 1, result.size(), stdout) == result.size());
}
int main(int argc, char** argv) {
    const std::string replacement = "\xef\xbf\xbd";
    assert(http_utf8_text(std::string("a\0b", 3)) == std::string("a\0b", 3));
    assert(http_utf8_text("\xe2\x82") == replacement);
    assert(http_utf8_text("\xe2\x82" "A") == replacement + "A");
    assert(http_utf8_text("\xed\xa0\x80") == replacement + replacement + replacement);
    assert(http_utf8_text("\xf4\x90\x80\x80") == replacement + replacement + replacement + replacement);
    assert(http_utf8_text("\xef\xbb\xbf") == "\xef\xbb\xbf");
    assert(http_utf8_text("\xf0\x9f\x98\x80") == "\xf0\x9f\x98\x80");
    assert(http_latin1_text(std::string("\0\xff", 2)) == std::string("\0\xc3\xbf", 3));
    const bool corpus = argc == 2 && std::strcmp(argv[1], "--corpus") == 0;
    for (unsigned first = 0; first < 256; ++first) {
        const std::string input(1, static_cast<char>(first));
        const auto utf8 = http_utf8_text(input), latin1 = http_latin1_text(input);
        assert(valid_utf8(utf8) && valid_utf8(latin1));
        if (corpus) { emit(utf8); emit(latin1); }
        for (unsigned second = 0; second < 256; ++second) {
            std::string pair = input;
            pair.push_back(static_cast<char>(second));
            const auto decoded = http_utf8_text(pair);
            assert(valid_utf8(decoded));
            if (corpus) emit(decoded);
        }
    }
    // Vary every continuation byte around restricted first-continuation bounds.
    for (unsigned first : {0xe0u, 0xedu, 0xf0u, 0xf4u})
        for (unsigned second = 0; second < 256; ++second)
            for (unsigned third : {0u, 0x7fu, 0x80u, 0xbfu, 0xc0u, 0xffu}) {
                std::string input;
                for (unsigned byte : {first, second, third}) input.push_back(static_cast<char>(byte));
                if (first >= 0xf0) input.push_back(static_cast<char>(0x80));
                const auto decoded = http_utf8_text(input);
                assert(valid_utf8(decoded));
                if (corpus) emit(decoded);
            }
}
