#include "vj/entity_sha1.hpp"

#include <mbedtls/sha1.h>
#include <sodium.h>

#include <array>

namespace vj::engine::cpp {

std::optional<std::string> sha1Base64(std::string_view message, std::string& error) {
    std::array<unsigned char, 20> digest{};
    if (mbedtls_sha1(reinterpret_cast<const unsigned char*>(message.data()), message.size(),
            digest.data()) != 0) {
        error = "SHA-1 provider failed";
        return std::nullopt;
    }
    std::array<char, sodium_base64_ENCODED_LEN(20, sodium_base64_VARIANT_ORIGINAL_NO_PADDING)> encoded{};
    sodium_bin2base64(encoded.data(), encoded.size(), digest.data(), digest.size(),
        sodium_base64_VARIANT_ORIGINAL_NO_PADDING);
    return std::string(encoded.data(), encoded.size() - 1);
}

} // namespace vj::engine::cpp
