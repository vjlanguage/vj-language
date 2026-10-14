/**
 * @file vj_logger.cpp
 * @brief VJ Unified Logger facade backend selector (T-6.1)
 *
 * C++ implementation for the facade declared in include/vj/vj_logger.hpp.
 * `VJ_USE_SPDLOG` selects the spdlog-backed implementation; otherwise the same
 * facade falls back to a minimal stderr logger so callers do not lose the ABI.
 *
 * spdlog is header-only in single-header mode; vendored at
 *   third_party/vendor/spdlog/include/
 *
 * The VJ_LOG_LEVEL environment variable controls the initial log level:
 *   trace | debug | info | warn | error | off   (default: info)
 */

#include "vj/utils/vj_logger_impl.hpp"
#include "vj/platform.hpp"

#ifdef VJ_USE_SPDLOG

#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"

#include <memory>
#include <cstdlib>
#include <cstring>

namespace vj::utils {

static std::shared_ptr<spdlog::logger> g_logger;

static spdlog::level::level_enum parse_level(const char* name) {
    if (!name)
        return spdlog::level::info;
    if (std::strcmp(name, "trace") == 0)
        return spdlog::level::trace;
    if (std::strcmp(name, "debug") == 0)
        return spdlog::level::debug;
    if (std::strcmp(name, "info") == 0)
        return spdlog::level::info;
    if (std::strcmp(name, "warn") == 0)
        return spdlog::level::warn;
    if (std::strcmp(name, "error") == 0)
        return spdlog::level::err;
    if (std::strcmp(name, "off") == 0)
        return spdlog::level::off;
    return spdlog::level::info;
}

void vj_log_init_impl(void) {
    if (g_logger)
        return;
    g_logger = spdlog::stdout_color_mt("vj");
    const char* env = vj_platform_getenv("VJ_LOG_LEVEL");
    g_logger->set_level(parse_level(env));
    spdlog::set_default_logger(g_logger);
}

void vj_log_shutdown_impl(void) {
    spdlog::shutdown();
    g_logger.reset();
}

void vj_log_trace_impl(const char* msg) {
    if (!g_logger)
        vj_log_init_impl();
    g_logger->trace(msg);
}

void vj_log_debug_impl(const char* msg) {
    if (!g_logger)
        vj_log_init_impl();
    g_logger->debug(msg);
}

void vj_log_info_impl(const char* msg) {
    if (!g_logger)
        vj_log_init_impl();
    g_logger->info(msg);
}

void vj_log_warn_impl(const char* msg) {
    if (!g_logger)
        vj_log_init_impl();
    g_logger->warn(msg);
}

void vj_log_error_impl(const char* msg) {
    if (!g_logger)
        vj_log_init_impl();
    g_logger->error(msg);
}

}  // namespace vj::utils

#else  // !VJ_USE_SPDLOG

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

namespace vj::utils {

enum VjFallbackLogLevel : uint8_t {
    VJ_FALLBACK_TRACE = 0,
    VJ_FALLBACK_DEBUG = 1,
    VJ_FALLBACK_INFO = 2,
    VJ_FALLBACK_WARN = 3,
    VJ_FALLBACK_ERROR = 4,
    VJ_FALLBACK_OFF = 5,
};

static VjFallbackLogLevel g_level = VJ_FALLBACK_INFO;
static bool g_initialized = false;

static bool equals_ignore_case(const char* lhs, const char* rhs) {
    if (!lhs || !rhs) {
        return false;
    }
    while (*lhs && *rhs) {
        unsigned char left = static_cast<unsigned char>(*lhs);
        unsigned char right = static_cast<unsigned char>(*rhs);
        if (left >= 'A' && left <= 'Z') {
            left = static_cast<unsigned char>(left - 'A' + 'a');
        }
        if (right >= 'A' && right <= 'Z') {
            right = static_cast<unsigned char>(right - 'A' + 'a');
        }
        if (left != right) {
            return false;
        }
        ++lhs;
        ++rhs;
    }
    return *lhs == '\0' && *rhs == '\0';
}

static VjFallbackLogLevel parse_level(const char* name) {
    if (!name) {
        return VJ_FALLBACK_INFO;
    }
    if (equals_ignore_case(name, "trace")) {
        return VJ_FALLBACK_TRACE;
    }
    if (equals_ignore_case(name, "debug")) {
        return VJ_FALLBACK_DEBUG;
    }
    if (equals_ignore_case(name, "info")) {
        return VJ_FALLBACK_INFO;
    }
    if (equals_ignore_case(name, "warn") || equals_ignore_case(name, "warning")) {
        return VJ_FALLBACK_WARN;
    }
    if (equals_ignore_case(name, "error")) {
        return VJ_FALLBACK_ERROR;
    }
    if (equals_ignore_case(name, "off")) {
        return VJ_FALLBACK_OFF;
    }
    return VJ_FALLBACK_INFO;
}

static const char* level_name(VjFallbackLogLevel level) {
    switch (level) {
        case VJ_FALLBACK_TRACE:
            return "TRACE";
        case VJ_FALLBACK_DEBUG:
            return "DEBUG";
        case VJ_FALLBACK_INFO:
            return "INFO";
        case VJ_FALLBACK_WARN:
            return "WARN";
        case VJ_FALLBACK_ERROR:
            return "ERROR";
        case VJ_FALLBACK_OFF:
            return "OFF";
        default:
            return "INFO";
    }
}

static bool should_log(VjFallbackLogLevel level) {
    return g_level != VJ_FALLBACK_OFF && level >= g_level;
}

static void fallback_log(VjFallbackLogLevel level, const char* msg) {
    if (!g_initialized) {
        vj_log_init_impl();
    }
    if (!msg || !should_log(level)) {
        return;
    }
    std::fprintf(stderr, "[vj][%s] %s\n", level_name(level), msg);
    std::fflush(stderr);
}

void vj_log_init_impl(void) {
    g_level = parse_level(vj_platform_getenv("VJ_LOG_LEVEL"));
    g_initialized = true;
}

void vj_log_shutdown_impl(void) {
    std::fflush(stderr);
    g_level = VJ_FALLBACK_INFO;
    g_initialized = false;
}

void vj_log_trace_impl(const char* msg) {
    fallback_log(VJ_FALLBACK_TRACE, msg);
}

void vj_log_debug_impl(const char* msg) {
    fallback_log(VJ_FALLBACK_DEBUG, msg);
}

void vj_log_info_impl(const char* msg) {
    fallback_log(VJ_FALLBACK_INFO, msg);
}

void vj_log_warn_impl(const char* msg) {
    fallback_log(VJ_FALLBACK_WARN, msg);
}

void vj_log_error_impl(const char* msg) {
    fallback_log(VJ_FALLBACK_ERROR, msg);
}

}  // namespace vj::utils

#endif  // VJ_USE_SPDLOG
