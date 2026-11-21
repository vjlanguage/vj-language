#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "vj/standalone_macho.hpp"
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace vj::standalone {

inline constexpr std::array<std::uint8_t, 8> magic{'V', 'J', 'E', 'X', 'E', '\r', '\n', 1};
inline constexpr std::size_t footer_size = magic.size() + sizeof(std::uint64_t);
inline constexpr std::size_t max_payload = 129 * 1024 * 1024;

// The footer ends at the ELF file boundary or the signed Mach-O string table.
inline std::optional<std::vector<std::uint8_t>> read(const char* executable, std::string& error) {
#if defined(__linux__) || defined(__APPLE__)
    std::ifstream stream(executable, std::ios::binary | std::ios::ate);
    std::streamoff end = stream.tellg();
    std::uint64_t beginning = 0;
#ifdef __APPLE__
    const auto layout = read_macho_layout(stream, end);
    if (!layout) return std::nullopt;
    const auto signature = layout->signature;
    beginning = layout->symbols.stroff;
    const auto strings_end = beginning + layout->symbols.strsize;
    if (strings_end > static_cast<std::uint64_t>(end) || strings_end != signature.dataoff)
        return std::nullopt;
    end = static_cast<std::streamoff>(strings_end);
#endif
    if (end < static_cast<std::streamoff>(beginning + footer_size)) return std::nullopt;
    std::array<std::uint8_t, footer_size> footer{};
    stream.seekg(end - static_cast<std::streamoff>(footer_size));
    stream.read(reinterpret_cast<char*>(footer.data()), footer.size());
    if (!stream || !std::equal(magic.begin(), magic.end(), footer.begin())) return std::nullopt;
    std::uint64_t size = 0;
    for (std::size_t i = 0; i < sizeof(size); ++i)
        size |= static_cast<std::uint64_t>(footer[magic.size() + i]) << (8 * i);
    if (size == 0 || size > max_payload || size > static_cast<std::uint64_t>(end) - beginning - footer_size) {
        error = "invalid standalone program size";
        return std::nullopt;
    }
    std::vector<std::uint8_t> payload(size);
    stream.seekg(end - static_cast<std::streamoff>(footer_size + size));
    if (!stream.read(reinterpret_cast<char*>(payload.data()), payload.size())) {
        error = "cannot read standalone program";
        return std::nullopt;
    }
    return payload;
#else
    (void)executable; (void)error;
    return std::nullopt;
#endif
}

inline std::string self_path() {
#if defined(__linux__)
    return "/proc/self/exe";
#elif defined(__APPLE__)
    std::uint32_t length = 0;
    (void)_NSGetExecutablePath(nullptr, &length);
    std::string path(length, '\0');
    if (_NSGetExecutablePath(path.data(), &length) != 0) return {};
    path.resize(std::char_traits<char>::length(path.c_str()));
    return path;
#else
    return {};
#endif
}

inline void append(std::vector<std::uint8_t>& image, std::span<const std::uint8_t> payload) {
    image.insert(image.end(), payload.begin(), payload.end());
    image.insert(image.end(), magic.begin(), magic.end());
    for (std::size_t i = 0; i < sizeof(std::uint64_t); ++i)
        image.push_back(static_cast<std::uint64_t>(payload.size()) >> (8 * i));
}

} // namespace vj::standalone
