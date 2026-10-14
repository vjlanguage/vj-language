#include "runtime/optional_backend_integrity.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

#include <mbedtls/sha256.h>

namespace {

constexpr size_t SHA256_BYTES = 32;
constexpr size_t SHA256_HEX_LENGTH = SHA256_BYTES * 2;

bool is_sha256_hex(const char* value) {
    if (!value) return false;
    for (size_t index = 0; index < SHA256_HEX_LENGTH; ++index) {
        if (!std::isxdigit(static_cast<unsigned char>(value[index]))) return false;
    }
    return value[SHA256_HEX_LENGTH] == '\0';
}

bool sha256_file(const char* path, std::array<unsigned char, SHA256_BYTES>* digest) {
    FILE* input = std::fopen(path, "rb");
    if (!input) return false;
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    bool ok = mbedtls_sha256_starts(&context, 0) == 0;
    std::array<unsigned char, 16384> buffer{};
    while (ok) {
        const size_t bytes = std::fread(buffer.data(), 1, buffer.size(), input);
        if (bytes > 0 && mbedtls_sha256_update(&context, buffer.data(), bytes) != 0) ok = false;
        if (bytes < buffer.size()) {
            if (std::ferror(input)) ok = false;
            break;
        }
    }
    if (ok && mbedtls_sha256_finish(&context, digest->data()) != 0) ok = false;
    mbedtls_sha256_free(&context);
    std::fclose(input);
    return ok;
}

std::string sha256_hex(const std::array<unsigned char, SHA256_BYTES>& digest) {
    static constexpr char hex[] = "0123456789abcdef";
    std::string value(SHA256_HEX_LENGTH, '0');
    for (size_t index = 0; index < digest.size(); ++index) {
        value[index * 2] = hex[digest[index] >> 4];
        value[(index * 2) + 1] = hex[digest[index] & 0x0f];
    }
    return value;
}

bool package_root_for_module(const char* module_path, const char* module_name,
                             std::string* out_root) {
    if (!module_path || !module_name || module_name[0] == '\0') return false;
    const std::string suffix = std::string("/lib/vj/") + module_name;
    const std::string path(module_path);
    if (path.size() <= suffix.size() ||
        path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return false;
    }
    *out_root = path.substr(0, path.size() - suffix.size());
    return !out_root->empty();
}

} // namespace

bool vj_verify_optional_backend_integrity(const char* module_path,
                                          const char* module_name,
                                          std::string* out_error) {
    if (!out_error) return false;
    out_error->clear();
    std::string package_root;
    if (!package_root_for_module(module_path, module_name, &package_root)) {
        *out_error = "VJ optional backend integrity path is invalid: ";
        *out_error += module_path ? module_path : "(null)";
        return false;
    }
    const std::string manifest_path = package_root + "/MODULES.sha256";
    FILE* manifest = std::fopen(manifest_path.c_str(), "rb");
    if (!manifest) {
        *out_error = "VJ optional backend integrity manifest is missing: ";
        *out_error += manifest_path;
        return false;
    }
    const std::string expected_path = std::string("lib/vj/") + module_name;
    std::array<char, 512> line{};
    std::string expected_hash;
    bool malformed = false;
    while (std::fgets(line.data(), static_cast<int>(line.size()), manifest)) {
        const size_t length = std::strlen(line.data());
        if (length == line.size() - 1 && line[length - 1] != '\n') {
            malformed = true;
            break;
        }
        if (length == 0 || line[0] == '\n' || length < SHA256_HEX_LENGTH + 4 ||
            line[SHA256_HEX_LENGTH] != ' ' || line[SHA256_HEX_LENGTH + 1] != ' ') {
            malformed = true;
            break;
        }
        line[SHA256_HEX_LENGTH] = '\0';
        char* path = line.data() + SHA256_HEX_LENGTH + 2;
        const size_t path_length = std::strlen(path);
        if (path_length == 0 || path[path_length - 1] != '\n' ||
            !is_sha256_hex(line.data())) {
            malformed = true;
            break;
        }
        path[path_length - 1] = '\0';
        if (std::strcmp(path, expected_path.c_str()) == 0) {
            if (!expected_hash.empty()) {
                malformed = true;
                break;
            }
            expected_hash = line.data();
        }
    }
    if (std::ferror(manifest)) malformed = true;
    std::fclose(manifest);
    if (malformed || expected_hash.empty()) {
        *out_error = "VJ optional backend integrity manifest is invalid for ";
        *out_error += expected_path;
        return false;
    }
    std::array<unsigned char, SHA256_BYTES> digest{};
    if (!sha256_file(module_path, &digest)) {
        *out_error = "VJ optional backend integrity hash could not be calculated: ";
        *out_error += module_path;
        return false;
    }
    if (sha256_hex(digest) != expected_hash) {
        *out_error = "VJ optional backend integrity hash mismatch: ";
        *out_error += module_path;
        return false;
    }
    return true;
}
