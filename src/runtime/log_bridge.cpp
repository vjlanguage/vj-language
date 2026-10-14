/**
 * @file log_bridge.cpp
 * @brief Shared std.log bridge over include/vj/logging.hpp sinks.
 */

#include "vj/runtime/log_bridge_impl.hpp"
#include "vj/logging.hpp"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
// macOS exposes strcasecmp through this POSIX header, but clang-tidy's
// include-cleaner does not model the SDK declaration boundary correctly.
// NOLINTNEXTLINE(misc-include-cleaner)
#include <strings.h>
#include <vector>

namespace vj::runtime {
namespace {

static std::mutex& bridge_mutex() {
    static std::mutex mutex;
    return mutex;
}

bool g_default_configured = false;
bool g_capture_enabled = false;
VjLogHandler* g_capture_handler = nullptr;
static std::vector<std::string>& capture_lines() {
    static std::vector<std::string> lines;
    return lines;
}
char g_level_name_buf[16] = "info";

const char* lowercase_level_name(VjLogLevel level) {
    switch (level) {
        case VJ_LOG_TRACE:
            return "trace";
        case VJ_LOG_DEBUG:
            return "debug";
        case VJ_LOG_INFO:
            return "info";
        case VJ_LOG_WARN:
            return "warn";
        case VJ_LOG_ERROR:
            return "error";
        case VJ_LOG_FATAL:
            return "fatal";
        case VJ_LOG_OFF:
            return "off";
        default:
            return "info";
    }
}

void capture_callback(VjLogHandler* handler, const VjLogRecord* record) {
    (void)handler;
    if (!record || !record->message) {
        return;
    }
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    if (!g_capture_enabled) {
        return;
    }
    capture_lines().emplace_back(record->message);
}

}  // namespace

void log_bridge_ensure_default_impl(void) {
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    if (g_default_configured) {
        return;
    }
    VjLogger* root = vj_logger_root();
    vj_logger_set_level(root, VJ_LOG_INFO);
    if (vj_logger_handler_count(root) == 0) {
        vj_logger_add_handler(root, vj_log_handler_console(false));
    }
    g_default_configured = true;
    std::snprintf(g_level_name_buf, sizeof(g_level_name_buf), "%s",
                  lowercase_level_name(vj_logger_get_level(root)));
}

bool log_bridge_emit_impl(const char* level, const char* logger_name, const char* message) {
    log_bridge_ensure_default_impl();
    if (!message) {
        message = "";
    }
    (void)logger_name;
    VjLogLevel const lv = vj_log_level_parse(level);
    VjLogger* logger = vj_logger_root();
    if (!logger) {
        return false;
    }
    vj_log(logger, lv, nullptr, 0, nullptr, "%s", message);
    return true;
}

bool log_bridge_set_level_impl(const char* level) {
    log_bridge_ensure_default_impl();
    if (!level || level[0] == '\0') {
        return false;
    }
    VjLogLevel const lv = vj_log_level_parse(level);
    static const char* known[] = {"trace", "debug", "info", "warn", "warning",
                                  "error", "fatal", "off",  nullptr};
    bool ok = false;
    for (int i = 0; known[i]; ++i) {
        // NOLINTNEXTLINE(misc-include-cleaner): POSIX SDK declaration boundary.
        if (strcasecmp(level, known[i]) == 0) {
            ok = true;
            break;
        }
    }
    if (!ok) {
        return false;
    }
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    VjLogger* root = vj_logger_root();
    vj_logger_set_level(root, lv);
    std::snprintf(g_level_name_buf, sizeof(g_level_name_buf), "%s", lowercase_level_name(lv));
    return true;
}

const char* log_bridge_get_level_impl(void) {
    log_bridge_ensure_default_impl();
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    std::snprintf(g_level_name_buf, sizeof(g_level_name_buf), "%s",
                  lowercase_level_name(vj_logger_get_level(vj_logger_root())));
    return g_level_name_buf;
}

void log_bridge_flush_impl(void) {
    log_bridge_ensure_default_impl();
    vj_logger_flush(vj_logger_root());
}

void log_bridge_use_capture_impl(int enabled) {
    log_bridge_ensure_default_impl();
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    g_capture_enabled = enabled != 0;
    if (g_capture_enabled) {
        if (!g_capture_handler) {
            g_capture_handler = vj_log_handler_callback(capture_callback, nullptr);
            vj_logger_add_handler(vj_logger_root(), g_capture_handler);
        }
    }
    capture_lines().clear();
}

size_t log_bridge_capture_count_impl(void) {
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    return capture_lines().size();
}

const char* log_bridge_capture_at_impl(size_t index) {
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    if (index >= capture_lines().size()) {
        return "";
    }
    return capture_lines()[index].c_str();
}

void log_bridge_capture_clear_impl(void) {
    std::lock_guard<std::mutex> const lock(bridge_mutex());
    capture_lines().clear();
}

}  // namespace vj::runtime
