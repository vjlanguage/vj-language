#ifndef VJ_VJAPP_LAUNCHER_HPP
#define VJ_VJAPP_LAUNCHER_HPP

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "vj/crypto.hpp"
#include "vj/version.hpp"

#ifndef _WIN32
#include <unistd.h>
#else
#include <process.h>
#endif

namespace vj::cli {

inline bool vjapp_hex_digest(const std::vector<uint8_t>& bytes, std::string* output) {
    if (!output || bytes.empty()) return false;
    uint8_t digest[32] = {};
    vj_sha256(bytes.data(), bytes.size(), digest);
    static constexpr char digits[] = "0123456789abcdef";
    output->clear();
    output->reserve(64);
    for (uint8_t byte : digest) {
        output->push_back(digits[byte >> 4]);
        output->push_back(digits[byte & 0x0f]);
    }
    return true;
}

inline bool vjapp_read_manifest(const std::filesystem::path& path,
                                std::map<std::string, std::string>* values) {
    if (!values) return false;
    std::ifstream input(path);
    if (!input) return false;
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const size_t separator = line.find('=');
        if (separator == std::string::npos || separator == 0 || separator + 1 >= line.size()) {
            return false;
        }
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        if (!values->emplace(key, value).second) return false;
    }
    return input.eof();
}

inline bool vjapp_relative_entry(const std::string& entry, const std::string& entry_kind) {
    if (entry.empty() || entry.front() == '/' || entry.find('\\') != std::string::npos) {
        return false;
    }
    const bool is_portable_bytecode = entry_kind == "portable-bytecode";
    const bool is_prepared_startup_image = entry_kind == "prepared-startup-image";
    if (!is_portable_bytecode && !is_prepared_startup_image) {
        return false;
    }
    const std::filesystem::path path(entry);
    const std::string expected_extension =
        is_portable_bytecode ? ".vjbc" : ".vjimg";
    if (path.is_absolute() || path.lexically_normal() != path ||
        path.extension() != expected_extension) {
        return false;
    }
    for (const auto& part : path) {
        if (part == ".." || part == ".") return false;
    }
    return true;
}

inline int vj_start_vjapp(const char* package_path, const char* executable_path) {
    if (!package_path || !executable_path || package_path[0] == '\0' || executable_path[0] == '\0') {
        std::fprintf(stderr, "Error: vj start requires an app.vjapp bundle\n");
        return 1;
    }
    const std::filesystem::path root = std::filesystem::absolute(package_path);
    std::error_code status_error;
    if (!std::filesystem::is_directory(root, status_error) || status_error) {
        std::fprintf(stderr, "Error: app.vjapp must be a bundle directory: %s\n", package_path);
        return 1;
    }

    std::map<std::string, std::string> manifest;
    if (!vjapp_read_manifest(root / "manifest", &manifest) ||
        manifest["format"] != "vjapp-1" ||
        (manifest["entry_kind"] != "portable-bytecode" &&
         manifest["entry_kind"] != "prepared-startup-image") ||
        manifest["runtime"] != VJ_VERSION_STRING ||
        !vjapp_relative_entry(manifest["entry"], manifest["entry_kind"]) ||
        manifest["entry_sha256"].size() != 64) {
        std::fprintf(stderr, "Error: invalid app.vjapp manifest: %s\n", package_path);
        return 1;
    }

    const std::filesystem::path entry = root / manifest["entry"];
    std::ifstream input(entry, std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "Error: app.vjapp entry is missing: %s\n", entry.string().c_str());
        return 1;
    }
    input.seekg(0, std::ios::end);
    const std::streamoff end = input.tellg();
    if (end <= 0) {
        std::fprintf(stderr, "Error: app.vjapp entry is empty: %s\n", entry.string().c_str());
        return 1;
    }
    input.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(end));
    if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        std::fprintf(stderr, "Error: app.vjapp entry cannot be read: %s\n", entry.string().c_str());
        return 1;
    }
    std::string actual_digest;
    if (!vjapp_hex_digest(bytes, &actual_digest) || actual_digest != manifest["entry_sha256"]) {
        std::fprintf(stderr, "Error: app.vjapp entry digest mismatch: %s\n", entry.string().c_str());
        return 1;
    }

    const std::filesystem::path executable(executable_path);
    const std::filesystem::path server = executable.parent_path() / "vj-server";
#ifndef _WIN32
    const bool server_available = ::access(server.c_str(), X_OK) == 0;
#else
    const bool server_available = _access(server.string().c_str(), 0) == 0;
#endif
    if (!server_available) {
        std::fprintf(stderr, "Error: vj-server runtime is unavailable beside vj: %s\n", server.string().c_str());
        return 1;
    }

    std::string server_text = server.string();
    std::string entry_text = entry.string();
    std::string root_text = root.string();
    std::vector<char*> arguments;
    arguments.push_back(server_text.data());
    arguments.push_back(entry_text.data());
    arguments.push_back(const_cast<char*>("--package-root"));
    arguments.push_back(root_text.data());
    arguments.push_back(nullptr);
#ifndef _WIN32
    ::execv(server_text.c_str(), arguments.data());
    std::fprintf(stderr, "Error: failed to start vj-server: %s\n", std::strerror(errno));
    return 1;
#else
    const int result = _spawnv(_P_WAIT, server_text.c_str(), arguments.data());
    if (result < 0) {
        std::fprintf(stderr, "Error: failed to start vj-server: %s\n", std::strerror(errno));
        return 1;
    }
    return result;
#endif
}

}  // namespace vj::cli

#endif
