#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <fcntl.h>
#if defined(_WIN32)
#include <io.h>
#include <sys/stat.h>
#include <process.h>
#else
#include <unistd.h>
#endif

namespace vj::engine::cpp {

[[noreturn]] inline void jit_code_profile_failure(const char* message) noexcept {
    std::fprintf(stderr, "C++ JIT profile invalid: %s\n", message);
    std::abort();
}

// An optional diagnostic owner. It never owns or borrows executable memory.
class JitCodeProfileSink final {
public:
    explicit JitCodeProfileSink(const char* path) {
#if defined(_WIN32)
        descriptor_ = ::_open(path, _O_WRONLY | _O_CREAT | _O_APPEND | _O_BINARY | _O_NOINHERIT,
            _S_IREAD | _S_IWRITE);
#else
        descriptor_ = ::open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
#endif
    }
    ~JitCodeProfileSink() {
        if (descriptor_ < 0) return;
#if defined(__cpp_exceptions)
        try {
#endif
            (void)emit("\"event\":\"sink_close\"");
#if defined(__cpp_exceptions)
        } catch (...) { jit_code_profile_failure("sink completion allocation failed"); }
#endif
#if defined(_WIN32)
        ::_close(descriptor_);
#else
        ::close(descriptor_);
#endif
    }
    JitCodeProfileSink(const JitCodeProfileSink&) = delete;
    JitCodeProfileSink& operator=(const JitCodeProfileSink&) = delete;
    [[nodiscard]] bool opened() const noexcept { return descriptor_ >= 0; }
    [[nodiscard]] bool emit(std::string fields) {
        std::lock_guard lock(mutex_);
        if (descriptor_ < 0) jit_code_profile_failure("file is unavailable");
        const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
#if defined(_WIN32)
        const auto pid = ::_getpid();
#else
        const auto pid = ::getpid();
#endif
        std::string record = "{\"schema\":1,\"pid\":" + std::to_string(pid) +
            ",\"sink\":" + std::to_string(reinterpret_cast<std::uintptr_t>(this)) +
            ",\"sequence\":" + std::to_string(sequence_++) +
            ",\"timeNs\":" + std::to_string(now) + "," + fields + "}\n";
#if defined(_WIN32)
        if (record.size() > std::numeric_limits<unsigned>::max()) jit_code_profile_failure("record is too large");
        const auto written = ::_write(descriptor_, record.data(), static_cast<unsigned>(record.size()));
#else
        const auto written = ::write(descriptor_, record.data(), record.size());
#endif
        // A short record is invalid evidence; do not append its remainder after
        // another compiler image may have appended a complete record.
        if (written < 0 || static_cast<std::size_t>(written) != record.size())
            jit_code_profile_failure("record write failed or was incomplete");
        return true;
    }
    [[nodiscard]] static std::string quote(std::string_view value) {
        constexpr char hex[] = "0123456789abcdef";
        std::string result = "\"";
        for (const unsigned char byte : value) {
            if (byte == '"' || byte == '\\') { result += '\\'; result += static_cast<char>(byte); }
            else if (byte < 0x20) {
                result += "\\u00"; result += hex[byte >> 4]; result += hex[byte & 15];
            } else result += static_cast<char>(byte);
        }
        result += '"';
        return result;
    }
private:
    int descriptor_ = -1;
    std::uint64_t sequence_ = 0;
    std::mutex mutex_;
};

// Each component image retains its sink until its last linker observer dies.
// Multiple images append whole records to the same file without buffering.
[[nodiscard]] inline std::shared_ptr<JitCodeProfileSink> jit_code_profile_sink() {
    static const auto sink = []() -> std::shared_ptr<JitCodeProfileSink> {
#if defined(__cpp_exceptions)
        try {
#endif
        const char* path = std::getenv("VJ_CPP_CODE_PROFILE_FILE");
        if (!path || !*path) return nullptr;
        auto owner = std::make_shared<JitCodeProfileSink>(path);
        if (!owner->opened()) jit_code_profile_failure("file could not be opened");
        (void)owner->emit("\"event\":\"sink_open\"");
        return owner;
#if defined(__cpp_exceptions)
        } catch (...) { jit_code_profile_failure("sink factory allocation failed"); }
#endif
    }();
    return sink;
}

[[nodiscard]] inline bool profile_checked_code_binding(std::uintptr_t entry,
    const void* layout, std::uint32_t function) {
#if defined(__cpp_exceptions)
    try {
#endif
    const auto sink = jit_code_profile_sink();
    return !sink || sink->emit("\"event\":\"source_binding\",\"entry\":" + std::to_string(entry) +
        ",\"program\":" + std::to_string(reinterpret_cast<std::uintptr_t>(layout)) +
        ",\"function\":" + std::to_string(function));
#if defined(__cpp_exceptions)
    } catch (...) { jit_code_profile_failure("source binding allocation failed"); }
#endif
}

} // namespace vj::engine::cpp
