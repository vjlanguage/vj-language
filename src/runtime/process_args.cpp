/**
 * @file process_args.cpp
 * @brief Process-wide argv snapshot + current-process exit (modulo 256).
 */

#include "vj/runtime/process_args_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#ifdef __APPLE__
#include <crt_externs.h>
#endif

namespace vj::runtime {
namespace {

std::mutex& process_args_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::vector<std::string>& process_args_storage() {
    static std::vector<std::string> args;
    return args;
}

bool g_explicit = false;

void set_unlocked(int argc, char* const* argv) {
    process_args_storage().clear();
    if (argc <= 0 || !argv) {
        g_explicit = true;
        return;
    }
    process_args_storage().reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        if (argv[i]) {
            process_args_storage().emplace_back(argv[i]);
        } else {
            process_args_storage().emplace_back();
        }
    }
    g_explicit = true;
}

#ifdef __linux__
bool capture_linux_cmdline(std::vector<std::string>& out) {
    FILE* fp = std::fopen("/proc/self/cmdline", "rb");
    if (!fp) return false;
    std::string buf;
    char chunk[4096];
    while (true) {
        size_t n = std::fread(chunk, 1, sizeof(chunk), fp);
        if (n == 0) break;
        buf.append(chunk, n);
    }
    std::fclose(fp);
    if (buf.empty()) return false;
    size_t start = 0;
    for (size_t i = 0; i < buf.size(); ++i) {
        if (buf[i] == '\0') {
            out.emplace_back(buf.data() + start, i - start);
            start = i + 1;
        }
    }
    if (start < buf.size()) {
        out.emplace_back(buf.data() + start, buf.size() - start);
    }
    return !out.empty();
}
#endif

void ensure_os_unlocked() {
    if (g_explicit) return;
#ifdef __APPLE__
    int const* argc_ptr = _NSGetArgc();
    char** const* argv_ptr = _NSGetArgv();
    if (argc_ptr && argv_ptr && *argv_ptr) {
        set_unlocked(*argc_ptr, *argv_ptr);
        return;
    }
#elif defined(__linux__)
    std::vector<std::string> captured;
    if (capture_linux_cmdline(captured)) {
        process_args_storage() = std::move(captured);
        g_explicit = true;
        return;
    }
#endif
    g_explicit = true;
}

}  // namespace

void process_args_set_impl(int argc, char* const* argv) {
    std::lock_guard<std::mutex> const lock(process_args_mutex());
    set_unlocked(argc, argv);
}

void process_args_clear_impl(void) {
    std::lock_guard<std::mutex> const lock(process_args_mutex());
    process_args_storage().clear();
    g_explicit = true;
}

void process_args_ensure_os_impl(void) {
    std::lock_guard<std::mutex> const lock(process_args_mutex());
    ensure_os_unlocked();
}

size_t process_args_count_impl(void) {
    std::lock_guard<std::mutex> const lock(process_args_mutex());
    ensure_os_unlocked();
    return process_args_storage().size();
}

const char* process_args_at_impl(size_t index) {
    std::lock_guard<std::mutex> const lock(process_args_mutex());
    ensure_os_unlocked();
    if (index >= process_args_storage().size()) return nullptr;
    return process_args_storage()[index].c_str();
}

void process_exit_current_impl(int code) {
    unsigned const reduced = static_cast<unsigned>(code) % 256U;
    std::fflush(stdout);
    std::fflush(stderr);
    std::_Exit(static_cast<int>(reduced));
}

}  // namespace vj::runtime
