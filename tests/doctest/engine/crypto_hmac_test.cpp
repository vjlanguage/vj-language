#include "doctest/doctest.h"

#include <sodium.h>

namespace {
int initialization_calls = 0;
}

int test_sodium_init() {
    ++initialization_calls;
    return sodium_init();
}

#include "vj/crypto_scalar_host.hpp"

TEST_CASE("HMAC-SHA256 initializes libsodium and matches RFC 4231") {
    using namespace vj::engine::cpp;

    std::array<std::uint8_t, 20> key{};
    key.fill(0x0b);
    constexpr std::array<std::uint8_t, 8> message{
        'H', 'i', ' ', 'T', 'h', 'e', 'r', 'e',
    };
    constexpr std::array<std::uint8_t, 32> expected{
        0xb0, 0x34, 0x4c, 0x61, 0xd8, 0xdb, 0x38, 0x53,
        0x5c, 0xa8, 0xaf, 0xce, 0xaf, 0x0b, 0xf1, 0x2b,
        0x88, 0x1d, 0xc2, 0x00, 0xc9, 0x83, 0x3d, 0xa7,
        0x26, 0xe9, 0x37, 0x6c, 0x2e, 0x32, 0xcf, 0xf7,
    };
    std::array<std::uint8_t, crypto_auth_hmacsha256_BYTES> actual{};

    CHECK(detail::crypto_hmac_sha256_using<&test_sodium_init>(key, message, actual) ==
          CryptoHmacSha256Status::Success);
    CHECK(initialization_calls == 1);
    CHECK(actual == expected);
}
