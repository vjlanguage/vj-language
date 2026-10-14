#include "vj/crypto_host.hpp"
#include <cassert>
#include <iostream>
using namespace vj::engine::cpp;
struct CollidingResource final : NativeResource {
    std::uint32_t kind() const noexcept override { return 33; }
};
int main() {
    ValueStore values;
    std::string error;
    auto layout = values.register_record_layout(std::array{ValueType{ValueKind::Int}}, error);
    assert(layout);
    auto seed = values.make_string("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60", error);
    auto public_key = values.make_string("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", error);
    auto message = values.make_string("", error);
    assert(seed && public_key && message);
    VjValue signing{}, verification{}, signature{}, answer{};
    using I = VJCompilerHostIdentity;
    assert(call_ed25519_host(values, I::CryptoLoadSigningKey, *layout,
        std::array{*seed, *public_key}, signing, error) == VJ_STATUS_OK);
    assert(call_ed25519_host(values, I::CryptoLoadVerificationKey, *layout,
        std::array{*public_key}, verification, error) == VJ_STATUS_OK);
    assert(call_ed25519_host(values, I::CryptoSignEd25519, 1,
        std::array{signing, *message}, signature, error) == VJ_STATUS_OK);
    auto text = values.string_view(signature, error); assert(text);
    std::array<unsigned char,64> actual{}, expected{};
    assert(sodium_base642bin(actual.data(), actual.size(), text->data(), text->size(),
        nullptr, nullptr, nullptr, sodium_base64_VARIANT_URLSAFE_NO_PADDING) == 0);
    assert(decode_key_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b", expected));
    assert(actual == expected);
    assert(call_ed25519_host(values, I::CryptoVerifyEd25519, 2,
        std::array{verification, *message, signature}, answer, error) == VJ_STATUS_OK && answer.payload == 1);
    auto collision = values.make_native_record(*layout, std::array{VjValue{VJ_VALUE_INT,0,0}},
        std::make_shared<CollidingResource>(), error); assert(collision);
    assert(call_ed25519_host(values, I::CryptoVerifyEd25519, 2,
        std::array{*collision, *message, signature}, answer, error) == VJ_STATUS_FAILED);
    assert(error == "C++ Ed25519 native resource type mismatch");
    auto bad = values.make_string("00", error); assert(bad);
    assert(call_ed25519_host(values, I::CryptoLoadVerificationKey, *layout,
        std::array{*bad}, answer, error) == VJ_STATUS_FAILED);
    assert(call_ed25519_host(values, I::CryptoLoadSigningKey, *layout,
        std::array{*public_key, *public_key}, answer, error) == VJ_STATUS_FAILED);
    std::cout << "C++ crypto host vector and capability tests passed\n";
}
