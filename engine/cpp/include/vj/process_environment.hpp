#pragma once
#include "vj/utf8_scalars.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <limits>
#if defined(__APPLE__)
#include <crt_externs.h>
#elif defined(_WIN32)
#include <windows.h>
#else
// POSIX exposes `environ` with C linkage.  Keep the declaration explicit so
// cross-target libc headers and the C++ product agree on one symbol rather
// than introducing a conflicting C++-linkage declaration.
extern "C" {
extern char** environ;
}
#endif
namespace vj::engine::cpp::process_environment {
using Entry=std::pair<std::string,std::string>;
// Capture requires serialized process mutation; subsequent runtime calls use
// execution-owned copies. Invalid native Unicode records are skipped.
inline bool valid_name(std::string_view name) {
    return !name.empty() && name.find('=') == std::string_view::npos &&
        name.find('\0') == std::string_view::npos && valid_utf8(name);
}

inline bool valid_value(std::string_view value) {
    return value.find('\0') == std::string_view::npos && valid_utf8(value);
}


inline std::optional<std::vector<Entry>> capture_process(std::string& error) {
    error.clear();
    try {
        std::vector<Entry> snapshot;
#if defined(_WIN32)
        struct NativeEnvironment {
            wchar_t* data = GetEnvironmentStringsW();
            ~NativeEnvironment() { if (data) FreeEnvironmentStringsW(data); }
        } native;
        if (!native.data) {
            error = "cannot capture native Windows environment";
            return std::nullopt;
        }
        for (const wchar_t* entry = native.data; *entry; ) {
            const std::wstring_view text(entry);
            entry += text.size() + 1;
            // Native drive-directory records are not user environment names.
            if (text.starts_with(L'=')) continue;
            if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
                error = "Windows environment entry is too large";
                return std::nullopt;
            }
            const auto length = static_cast<int>(text.size());
            const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                text.data(), length, nullptr, 0, nullptr, nullptr);
            if (size == 0) {
                if (GetLastError() == ERROR_NO_UNICODE_TRANSLATION) continue;
                error = "Windows environment Unicode conversion failed";
                return std::nullopt;
            }
            std::string encoded(static_cast<std::size_t>(size), '\0');
            if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                    length, encoded.data(), size, nullptr, nullptr) != size) {
                error = "Windows environment Unicode conversion failed";
                return std::nullopt;
            }
            const auto separator = encoded.find('=');
            if (separator == std::string::npos || separator == 0) {
                error = "malformed process environment entry";
                return std::nullopt;
            }
            snapshot.emplace_back(encoded.substr(0, separator), encoded.substr(separator + 1));
        }
#else
#if defined(__APPLE__)
        char** entries = *_NSGetEnviron();
#else
        char** entries = environ;
#endif
        if (entries != nullptr) {
            for (auto** entry = entries; *entry != nullptr; ++entry) {
                const std::string_view text(*entry);
                const auto separator = text.find('=');
                if (separator == std::string_view::npos || separator == 0) {
                    error = "malformed process environment entry";
                    return std::nullopt;
                }
                const auto name = text.substr(0, separator);
                const auto value = text.substr(separator + 1);
                if (!valid_utf8(name) || !valid_utf8(value)) continue;
                snapshot.emplace_back(name, value);
            }
        }
#endif
        return snapshot;
    } catch (const std::bad_alloc&) {
        error = "process environment capture allocation failed";
        return std::nullopt;
    }
}

}
