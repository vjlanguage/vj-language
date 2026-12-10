#include "doctest/doctest.h"
#include "vj/http_transport.hpp"
#include "vj/entity_decoding.hpp"
#include "vj/entity_sha1.hpp"
#include "vj/text_decoding.hpp"
#include "iconv_lite_0_7_3_sbcs_reference.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <filesystem>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("HTTP listener preserves encoded request bytes and honors response connection closure") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    unsigned admitted = 0;
    unsigned aborted = 0;
    std::vector<std::string> responses;
    std::string fileTemplate = (std::filesystem::temp_directory_path() / "vj-http-close-XXXXXX").string();
    const int file = ::mkstemp(fileTemplate.data());
    REQUIRE(file >= 0);
    struct Cleanup {
        std::string path;
        ~Cleanup() { ::unlink(path.c_str()); }
    } cleanup{fileTemplate};
    const std::string fileBody(128 * 1024 + 1, 'f');
    const auto fileSize = ::write(file, fileBody.data(), fileBody.size());
    ::close(file);
    REQUIRE(fileSize == static_cast<ssize_t>(fileBody.size()));

    const std::string binaryBody("\x1f\x8b\0\xff", 4);
    unsigned encoded = 0;
    HttpTransport transport(loop, [&](auto id, auto request) {
        if (request.path == "/encoded") {
            ++encoded;
            CHECK(request.body == binaryBody);
            CHECK(request.headers.end() != std::find(request.headers.begin(), request.headers.end(),
                std::pair<std::string, std::string>{"content-encoding", "gzip"}));
        }
        REQUIRE(id == ++admitted);
        const auto status = request.path == "/status600" ? 600u :
            request.path == "/status799" ? 799u : request.path == "/status999" ? 999u : 200u;
        const bool fileResponse = request.path == "/file";
        REQUIRE(owner->respond(id, {status, {{"Connection", "keep-alive, CLOSE"}},
            fileResponse ? "" : "accepted", fileResponse ? fileTemplate : "", false}, transport_error));
        if (request.path == "/stop") owner->close();
    }, [&](auto) { ++aborted; });
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::thread client([&] {
        const auto request = [&](const std::string& method, const std::string& path,
                                 const std::string& headers, const std::string& body,
                                 bool framed = true) {
            const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
            if (socket < 0) {
                client_error = "could not create loopback socket";
                return std::string{};
            }
            timeval timeout{5, 0};
            if (::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0) {
                client_error = "could not set loopback socket timeout";
                ::close(socket);
                return std::string{};
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(static_cast<unsigned short>(port));
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
                client_error = "could not connect to loopback HTTP listener";
                ::close(socket);
                return std::string{};
            }
            const auto bytes = method + " " + path + " HTTP/1.1\r\nHost: localhost\r\n" + headers +
                (framed ? "Content-Length: " + std::to_string(body.size()) + "\r\n" : "") +
                "Connection: keep-alive\r\n\r\n" + body;
            std::size_t offset = 0;
            while (offset < bytes.size()) {
                const auto sent = ::send(socket, bytes.data() + offset, bytes.size() - offset, 0);
                if (sent <= 0) {
                    client_error = "could not send loopback HTTP request";
                    ::close(socket);
                    return std::string{};
                }
                offset += static_cast<std::size_t>(sent);
            }
            std::string response;
            char buffer[1024];
            for (;;) {
                const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
                if (count == 0) break;
                if (count < 0) {
                    client_error = "could not read loopback HTTP response";
                    break;
                }
                response.append(buffer, static_cast<std::size_t>(count));
            }
            ::close(socket);
            return response;
        };
        responses.push_back(request("POST", "/encoded", "Content-Encoding: gzip\r\n", binaryBody));
        responses.push_back(request("POST", "/encoded", "cOnTeNt-EnCoDiNg: gzip\r\n", binaryBody));
        responses.push_back(request("POST", "/identity", "Content-Encoding: Identity\r\n", "{}"));
        responses.push_back(request("GET", "/empty", "Content-Encoding: br\r\n", "", false));
        responses.push_back(request("HEAD", "/empty", "Content-Encoding: br\r\n", "", false));
        responses.push_back(request("GET", "/file", "", "", false));
        responses.push_back(request("GET", "/status600", "", "", false));
        responses.push_back(request("GET", "/status799", "", "", false));
        responses.push_back(request("GET", "/status999", "", "", false));
        responses.push_back(request("GET", "/stop", "", "", false));
        if (!client_error.empty()) {
            try { loop.post([&transport] { transport.close(); }); }
            catch (...) { client_error += "; could not stop the HTTP event loop"; }
        }
    });

    transport.run();
    client.join();

    CHECK(client_error.empty());
    CHECK(transport_error.empty());
    CHECK(admitted == 10);
    CHECK(encoded == 2);
    CHECK(aborted == 0);
    constexpr std::array statuses{200, 200, 200, 200, 200, 200, 600, 799, 999, 200};
    REQUIRE(responses.size() == statuses.size());
    for (std::size_t index = 0; index < responses.size(); ++index) {
        const auto& response = responses[index];
        CHECK(response.starts_with("HTTP/1.1 " + std::to_string(statuses[index]) + " "));
        const auto headerEnd = response.find("\r\n\r\n");
        REQUIRE(headerEnd != std::string::npos);
        const std::string_view headers(response.data(), headerEnd + 2);
        const auto closeHeader = headers.find("\r\nConnection: close\r\n");
        REQUIRE(closeHeader != std::string::npos);
        CHECK(headers.find("\r\nConnection: ", closeHeader + 2) == std::string::npos);
        const auto payload = std::string_view(response).substr(headerEnd + 4);
        if (index == 4) CHECK(payload.empty());
        else if (index == 5) CHECK(payload == fileBody);
        else CHECK(payload == "accepted");
    }
}

TEST_CASE("HTTP entity primitives decode known representations within the output limit") {
    constexpr std::uint8_t gzip[] = {0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x13, 0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x07, 0x00, 0x86, 0xa6, 0x10,
        0x36, 0x05, 0x00, 0x00, 0x00};
    constexpr std::uint8_t deflate[] = {0x78, 0x9c, 0xcb, 0x48, 0xcd, 0xc9, 0xc9,
        0x07, 0x00, 0x06, 0x2c, 0x02, 0x15};
    constexpr std::uint8_t brotli[] = {0x0b, 0x02, 0x80, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x03};
    for (const auto& [name, input] : std::array<std::pair<std::string_view, std::span<const std::uint8_t>>, 3>{
             {{"gzip", gzip}, {"deflate", deflate}, {"br", brotli}}}) {
        CAPTURE(name);
        const auto inflated = inflateEntity(input, name, 5);
        CHECK(inflated.status == 0);
        CHECK(std::string(inflated.bytes.begin(), inflated.bytes.end()) == "hello");
        const auto oversized = inflateEntity(input, name, 4);
        CHECK(oversized.status == 413);
        CHECK(oversized.bytes.empty());
        const auto truncated = inflateEntity(input.first(input.size() - 1), name, 5);
        CHECK(truncated.status == 400);
        CHECK(truncated.bytes.empty());
        std::vector<std::uint8_t> trailing(input.begin(), input.end());
        trailing.push_back(0);
        CHECK(inflateEntity(trailing, name, 5).bytes == inflated.bytes);
        trailing.back() = 1;
        if (name == "gzip") CHECK(inflateEntity(trailing, name, 5).status == 400);
        else CHECK(inflateEntity(trailing, name, 5).bytes == inflated.bytes);
    }
    CHECK(inflateEntity(gzip, "unknown", 5).status == 415);
    std::vector<std::uint8_t> concatenated(std::begin(gzip), std::end(gzip));
    concatenated.insert(concatenated.end(), std::begin(gzip), std::end(gzip));
    CHECK(inflateEntity(concatenated, "gzip", 10).bytes.size() == 10);
    CHECK(inflateEntity(concatenated, "gzip", 9).status == 413);

    CHECK(decodeEntityText("\xef\xbb\xbf" "x\xe2\x82", "UTF-8") == "x\xef\xbf\xbd");
    CHECK(decodeEntityText(std::string_view("\xfe\xff\0" "A\xd8\x3d\xde\x00", 8),
                           "utf-16") == "A😀");
    CHECK(decodeEntityText(std::string_view("\xff\xfe\x3d\xd8\x00\xde", 6),
                           "utf-16le") == "😀");
    CHECK(decodeEntityText("\xe9", "iso-8859-1") == "é");
    CHECK(decodeEntityText("\x80", "windows-1252") == "€");
    CHECK(decodeEntityText(std::string_view("\0\x80\xff", 3), "base64") == "AID/");
    CHECK(decodeEntityText(std::string_view("\0\x80\xff", 3), "hex") == "0080ff");
    CHECK(decodeEntityText("\xed\xa0\xbd\xed\xb8\x80", "cesu8") == "\xf0\x9f\x98\x80");
    CHECK(decodeEntityText("\xed\xa0\x80", "cesu8") == "\xed\xa0\x80");
    CHECK(decodeEntityText("\xed\xb0\x80", "cesu8") == "\xed\xb0\x80");
    CHECK(decodeEntityText("\xe2\x82", "cesu8") == "0\xef\xbf\xbd");
    CHECK(decodeEntityText("+AOk-", "utf7") == "\xc3\xa9");
    CHECK(decodeEntityText("+2AA-", "utf7") == "\xed\xa0\x80");
    CHECK(decodeEntityText("+AA-", "utf7") == std::optional<std::string>(""));
    CHECK(decodeEntityText("&AOk-", "utf7imap") == "\xc3\xa9");
    CHECK(decodeEntityText("&2AA-", "utf7imap") == "\xed\xa0\x80");
    CHECK(decodeEntityText("&AA-", "utf7imap") == std::optional<std::string>(""));
    CHECK(decodeEntityText(std::string_view("\0\xd8", 2), "utf16le") == "\xed\xa0\x80");
    CHECK(decodeEntityText("\x82", "cp720") == "\xc3\xa9");
    CHECK(decodeEntityText("\x8e", "10000") == "\xc3\xa9");
    CHECK(decodeEntityText("\x80", "10007") == "\xd0\x90");
    CHECK(decodeEntityText("\xa1", "10006") == "\xce\x93");
    CHECK(decodeEntityText("\x81", "10029") == "\xc4\x80");
    CHECK(decodeEntityText("\xa1", "macthai") == "\xe0\xb8\x81");
    CHECK(decodeEntityText("\x86", "cp808") == "\xd0\x96");
    CHECK(decodeEntityText("\x80", "mik") == "\xd0\x90");
    CHECK(decodeEntityText("\x86", "cp869") == "\xce\x86");
    CHECK(decodeEntityText("\x86", "csibm869") == "\xce\x86");
    CHECK(decodeEntityText("\xa1", "tis620") == "\xe0\xb8\x81");
    CHECK(decodeEntityText("\x80", "tcvn5712") == "\xc3\x80");
    CHECK(decodeEntityText("\x80", "msansi") == "\xe2\x82\xac");
    CHECK(decodeEntityText("\x80", "1252") == "\xe2\x82\xac");
#if !defined(_WIN32)
    CHECK(decodeEntityText("\xd0", "TURKISH8") == "\xc4\x9e");
    CHECK(decodeEntityText(std::string_view("\xff\xfe\0\0\xe9\0\0\0", 8), "UCS4") == "\xc3\xa9");
    CHECK(decodeEntityText(std::string_view("\0\0\xfe\xff\0\0\0\xe9", 8), "UCS4") == "\xc3\xa9");
    CHECK(decodeEntityText(std::string_view("\0\0\0\xe9", 4), "UCS4") == "\xc3\xa9");
    CHECK(decodeEntityText(std::string_view("\xe9\0\0\0", 4), "UCS4") == "\xc3\xa9");
    CHECK(decodeEntityText(std::string_view("\xff\xfe\0\0\0\0\x11\0", 8), "UCS4") == "\xef\xbf\xbd");
    for (std::size_t trailing_bytes = 1; trailing_bytes <= 3; ++trailing_bytes) {
        std::string input("\xff\xfe\0\0", 4);
        input.append("\xe9\0\0", trailing_bytes);
        CHECK(decodeEntityText(input, "UCS4") == "\xef\xbf\xbd");
    }
    CHECK(decodeEntityText("\xa1", "iso88592") == "\xc4\x84");
    CHECK(decodeEntityText("\xc0", "windows1251") == "\xd0\x90");
    CHECK(decodeEntityText("\x93\xfa", "shiftjis") == "\xe6\x97\xa5");
    CHECK(decodeEntityText("\x93\xfa", "windows932") == "\xe6\x97\xa5");
    CHECK(decodeEntityText("\x88\x6d", "big5") == "\xc3\xa9");
#endif
    CHECK(!decodeEntityText("x", "unknown"));

    std::string error;
    CHECK(sha1Base64("", error) == "2jmj7l5rSw0yVb/vlWAYkK/YBwk");
    CHECK(sha1Base64("hello", error) == "qvTGHdzF6KLavt4PO0gs2a6pQ00");
}

TEST_CASE("single-byte text decoding matches every iconv-lite 0.7.3 SBCS byte and alias") {
    std::string input(256, '\0');
    std::vector<char16_t> expectedUnits(256);
    for (std::size_t byte = 0; byte < 256; ++byte) {
        input[byte] = static_cast<char>(byte);
        if (byte < 128) expectedUnits[byte] = static_cast<char16_t>(byte);
    }
    for (const auto& codec : test_reference::iconv_lite_0_7_3::sbcsCodecs) {
        std::copy(codec.highBytes.begin(), codec.highBytes.end(), expectedUnits.begin() + 128);
        const auto expected = encode_utf16_wtf8(expectedUnits);
        CAPTURE(codec.name);
        for (const auto alias : codec.aliases) {
            CAPTURE(alias);
            CHECK(decodeEntityText(input, alias) == expected);
        }
    }
}

TEST_CASE("single-byte text decoding covers the complete iconv-lite 0.7.3 table") {
    std::string input(256, '\0');
    for (std::size_t byte = 0; byte < input.size(); ++byte) {
        input[byte] = static_cast<char>(byte);
    }
    for (const auto& alias : iconv_lite_0_7_3::aliases) {
        CAPTURE(alias.name);
        const auto& codec = iconv_lite_0_7_3::codecs[alias.codecIndex];
        const std::vector<char16_t> expectedUnits(codec.chars.begin(), codec.chars.end());
        CHECK(decodeEntityText(input, alias.name) == encode_utf16_wtf8(expectedUnits));
    }
    CHECK(decodeEntityText(std::string_view("\x8f\xab\xb1", 3), "EUCJP") == "é");
    CHECK(decodeEntityText("\x80", "ISO-8859-1:1987") == decodeEntityText("\x80", "iso88591"));
    CHECK(decodeEntityText("\xac\xa8", "cseuckr") == "Ж");
    CHECK(decodeEntityText("\xa8\xa6", "csgb2312") == "é");
    CHECK(decodeEntityText("\x84\x47", "csshiftjis") == "Ж");
    CHECK(decodeEntityText("\xa8\xa6", "euccn") == "é");
    CHECK(decodeEntityText("\x84\x47", "ms932") == "Ж");
    CHECK(decodeEntityText("\xa8\xa6", "ms936") == "é");
    CHECK(decodeEntityText("\x84\x47", "mskanji") == "Ж");
    CHECK(decodeEntityText("\x84\x47", "windows31j") == "Ж");
}

TEST_CASE("EUC-JP 0212 decoder consumes all generated mappings") {
    for (std::size_t lead = 0; lead < 94; ++lead) {
        for (std::size_t trail = 0; trail < 94; ++trail) {
            const auto index = lead * 94 + trail;
            const auto& mapping = iconv_lite_0_7_3::eucJp0212Mappings[index];
            const std::string expected(iconv_lite_0_7_3::eucJp0212Utf8 + mapping.offset, mapping.length);
            const char input[] = {static_cast<char>(0x8f), static_cast<char>(0xa1 + lead),
                                  static_cast<char>(0xa1 + trail)};
            CAPTURE(lead);
            CAPTURE(trail);
            CHECK(decodeEntityText(std::string_view(input, sizeof(input)), "eucjp") == expected);
        }
    }
    CHECK(decodeEntityText(std::string_view("\xa4\xa2\x8f\xab\xb1\xa4\xa4", 7), "EUCJP") == "あéい");
}
