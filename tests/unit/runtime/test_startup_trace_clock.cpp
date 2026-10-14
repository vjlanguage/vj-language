#include "vj/runtime/startup_trace_impl.hpp"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <fstream>
#include <string>

namespace {
long long integer_field(const std::string& line, const char* name) {
    const std::string key = std::string("\"") + name + "\":";
    const auto offset = line.find(key);
    assert(offset != std::string::npos);
    const char* begin = line.c_str() + offset + key.size();
    char* end = nullptr;
    errno = 0;
    const auto value = std::strtoll(begin, &end, 10);
    assert(errno == 0 && end != begin && (*end == ',' || *end == '}'));
    return value;
}
void set_environment(const char* name, const char* value) {
#ifdef _WIN32
    assert(_putenv_s(name, value ? value : "") == 0);
#else
    assert(value ? setenv(name, value, 1) == 0 : unsetenv(name) == 0);
#endif
}
}

int main(int argc, char** argv) {
    assert(argc == 3);
    const bool enabled = std::strcmp(argv[1], "enabled") == 0;
    const bool empty = std::strcmp(argv[1], "empty") == 0;
    assert(enabled || empty || std::strcmp(argv[1], "disabled") == 0);
    set_environment("VJ_STARTUP_TRACE_FILE", enabled ? argv[2] : empty ? "" : nullptr);
    set_environment("VJ_STARTUP_TRACE_PRESERVE", nullptr);
    vj::runtime::startup_trace_mark_process_entry();
    vj::runtime::StartupTraceState parent;
    vj::runtime::startup_trace_init(&parent);
    assert((parent.output != nullptr) == enabled);
    vj::runtime::startup_trace_event(&parent, "parent.before", 0.0);
    if (enabled) {
        // A later observation must not replace the original main-entry anchor.
        vj::runtime::startup_trace_mark_process_entry();
        vj::runtime::StartupTraceState child;
        vj::runtime::startup_trace_init(&child);
        assert(child.output == parent.output && !child.owns_output);
        assert(child.started == parent.started);
        vj::runtime::startup_trace_event(&child, "child.event", 0.0);
        vj::runtime::startup_trace_process_phase("child.phase", 1.0, 0.5, "test");
        vj::runtime::startup_trace_close(&child);
    }
    vj::runtime::startup_trace_event(&parent, "parent.after", 0.0);
    vj::runtime::startup_trace_close(&parent);
    if (enabled) vj::runtime::startup_trace_process_event("fallback.event", 0.0);
    std::ifstream input(argv[2]);
    assert(input.is_open() == enabled);
    if (enabled) {
        std::string line;
        long long anchor = 0;
        std::size_t records = 0;
        while (std::getline(input, line)) {
            assert(line.find("\"schema\":\"vj.startup.v1\"") != std::string::npos);
            const auto entry = integer_field(line, "process_entry_unix_us");
            const auto observed = integer_field(line, "observed_unix_us");
            if (anchor == 0) anchor = entry;
            assert(entry == anchor && anchor > 0 && observed >= anchor);
            assert(integer_field(line, "trace_pid") > 0);
            ++records;
        }
        assert(input.eof() && records == 7);
    }
    return 0;
}
