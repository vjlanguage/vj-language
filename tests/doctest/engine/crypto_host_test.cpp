#include "doctest/doctest.h"

#include "vj/crypto_host.hpp"

using namespace vj::engine::cpp;

namespace {

struct CollidingResource final : NativeResource {
    std::uint32_t kind() const noexcept override { return 33; }
};

} // namespace

TEST_CASE("Ed25519 host matches the RFC vector and enforces key capabilities") {
    ValueStore values;
    std::string error;
    const auto layout = values.register_record_layout(std::array{ValueType{ValueKind::Int}}, error);
    REQUIRE(layout.has_value());
    const auto seed = values.make_string("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60", error);
    const auto public_key = values.make_string("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", error);
    const auto message = values.make_string("", error);
    REQUIRE(seed.has_value());
    REQUIRE(public_key.has_value());
    REQUIRE(message.has_value());
    VjValue signing{}, verification{}, signature{}, answer{};
    using I = VJCompilerHostIdentity;
    REQUIRE(call_ed25519_host(values, I::CryptoLoadSigningKey, *layout,
        std::array{*seed, *public_key}, signing, error) == VJ_STATUS_OK);
    REQUIRE(call_ed25519_host(values, I::CryptoLoadVerificationKey, *layout,
        std::array{*public_key}, verification, error) == VJ_STATUS_OK);
    REQUIRE(call_ed25519_host(values, I::CryptoSignEd25519, 1,
        std::array{signing, *message}, signature, error) == VJ_STATUS_OK);
    const auto encoded = values.string_view(signature, error);
    REQUIRE(encoded.has_value());
    std::array<unsigned char, 64> actual{}, expected{};
    CHECK(sodium_base642bin(actual.data(), actual.size(), encoded->data(), encoded->size(),
        nullptr, nullptr, nullptr, sodium_base64_VARIANT_URLSAFE_NO_PADDING) == 0);
    CHECK(decode_key_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b", expected));
    CHECK(actual == expected);
    REQUIRE(call_ed25519_host(values, I::CryptoVerifyEd25519, 2,
        std::array{verification, *message, signature}, answer, error) == VJ_STATUS_OK);
    CHECK(answer.payload == 1);
    const auto collision = values.make_native_record(*layout, std::array{VjValue{VJ_VALUE_INT, 0, 0}},
        std::make_shared<CollidingResource>(), error);
    REQUIRE(collision.has_value());
    CHECK(call_ed25519_host(values, I::CryptoVerifyEd25519, 2,
        std::array{*collision, *message, signature}, answer, error) == VJ_STATUS_FAILED);
    CHECK(error == "C++ Ed25519 native resource type mismatch");
    const auto bad = values.make_string("00", error);
    REQUIRE(bad.has_value());
    CHECK(call_ed25519_host(values, I::CryptoLoadVerificationKey, *layout,
        std::array{*bad}, answer, error) == VJ_STATUS_FAILED);
    CHECK(call_ed25519_host(values, I::CryptoLoadSigningKey, *layout,
        std::array{*public_key, *public_key}, answer, error) == VJ_STATUS_FAILED);
}
