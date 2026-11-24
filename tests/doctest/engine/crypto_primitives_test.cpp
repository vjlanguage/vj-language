#include "vj/crypto_primitives.hpp"
#include "doctest/doctest.h"
#include <iostream>

TEST_CASE("crypto primitives Ed25519") {
    using namespace vj::engine::cpp;
    std::string error = "stale failure";
    auto pair = ed25519_keypair_hex(error);
    REQUIRE((pair && error.empty() && pair->size() == 193 && (*pair)[64] == '|'));
    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> public_key{}, derived_public{};
    CryptoSecretBuffer<crypto_sign_SECRETKEYBYTES> secret_key, derived_secret;
    REQUIRE(sodium_hex2bin(public_key.data(), public_key.size(), pair->data(), 64,
        nullptr, nullptr, nullptr) == 0);
    REQUIRE(sodium_hex2bin(secret_key.bytes.data(), secret_key.bytes.size(), pair->data() + 65,
        128, nullptr, nullptr, nullptr) == 0);
    REQUIRE(crypto_sign_seed_keypair(derived_public.data(), derived_secret.bytes.data(),
        secret_key.bytes.data()) == 0);
    REQUIRE((public_key == derived_public && secret_key.bytes == derived_secret.bytes));
    const unsigned char message[]{'a', 0, 'b'};
    std::array<unsigned char, crypto_sign_BYTES> signature{};
    REQUIRE(crypto_sign_detached(signature.data(), nullptr, message, sizeof(message),
        secret_key.bytes.data()) == 0);
    REQUIRE(crypto_sign_verify_detached(signature.data(), message, sizeof(message), public_key.data()) == 0);
    signature[0] ^= 1;
    REQUIRE(crypto_sign_verify_detached(signature.data(), message, sizeof(message), public_key.data()) != 0);
    sodium_memzero(pair->data(), pair->size());
    std::cout << "C++ crypto keypair primitive tests passed\n";
}
