#pragma once

#include <cstdio>
#include <string>
#include <string_view>

namespace vj::engine::cpp {

// Borrows the caller's stream and bytes for one synchronous, flushed effect.
inline bool native_write_stdout(std::FILE* output, std::string_view bytes,
    std::string& error) {
    error.clear();
    if (!output) { error = "stdout write requires a borrowed output stream"; return false; }
    std::size_t written = 0;
    while (written < bytes.size()) {
        const auto count = std::fwrite(bytes.data() + written, 1, bytes.size() - written, output);
        if (!count || std::ferror(output)) { error = "stdout write failed"; return false; }
        written += count;
    }
    if (std::fflush(output) != 0) { error = "stdout flush failed"; return false; }
    return true;
}

} // namespace vj::engine::cpp
