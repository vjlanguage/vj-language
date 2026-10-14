/**
 * vjlanguage Debug Logging Utilities — C++20 implementation
 */

#include "vj/utils/raii_guards.hpp"
#include "vj/utils/debug.hpp"
#include "vj/debug.hpp"
#include "vj/platform.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "vj_alloc.hpp"
// ANSI color codes
static constexpr const char* ANSI_RESET = "\033[0m";
static constexpr const char* ANSI_DIM = "\033[2m";

// Global configuration (same file-static semantics as C version)
static VJDebugConfig g_debug_config = {.min_level = VJ_LOG_DEBUG,
                                       .show_timestamp = true,
                                       .show_level = true,
                                       .show_location = true,
                                       .show_function = false,
                                       .use_colors = true,
                                       .output = nullptr,
                                       .file_output = nullptr,
                                       .prefix = nullptr};

static bool g_initialized = false;
static vj::utils::HeapCStr g_file_path;
static vj::utils::FileHandle g_log_file;

static constexpr const char* LEVEL_NAMES[] = {"TRACE", "DEBUG", "INFO", "WARN",
                                              "ERROR", "FATAL", "OFF"};

static constexpr const char* LEVEL_COLORS[] = {
    "\033[2m\033[0;37m",  // TRACE - dim white
    "\033[0;36m",         // DEBUG - cyan
    "\033[0;32m",         // INFO  - green
    "\033[0;33m",         // WARN  - yellow
    "\033[0;31m",         // ERROR - red
    "\033[1;31m",         // FATAL - bold red
    "\033[0m"             // OFF
};

namespace vj::utils {

// ── internal helpers ──────────────────────────────────────────────────────────

static const char* get_basename(const char* path) {
    if (!path) {
        return "unknown";
    }
    const char* slash = strrchr(path, '/');
    if (slash) {
        return slash + 1;
    }
    slash = strrchr(path, '\\');
    if (slash) {
        return slash + 1;
    }
    return path;
}

static void format_timestamp(char* buf, size_t size) {
    time_t const now = time(nullptr);
    struct tm tm_info_storage{};
    struct tm const* tm_info = nullptr;
#ifdef _WIN32
    tm_info = localtime_s(&tm_info_storage, &now) == 0 ? &tm_info_storage : nullptr;
#else
    tm_info = localtime_r(&now, &tm_info_storage) ? &tm_info_storage : nullptr;
#endif
    strftime(buf, size, "%Y-%m-%d %H:%M:%S", tm_info);
}

static void output_log(FILE* stream, bool use_colors, VJLogLevel level, const char* timestamp,
                       const char* location, const char* func, const char* prefix,
                       const char* message) {
    if (!stream) {
        return;
    }

    if (use_colors) {
        fputs(LEVEL_COLORS[level], stream);
    }
    if (timestamp) {
        fprintf(stream, "[%s] ", timestamp);
    }

    fprintf(stream, "[%-5s] ", LEVEL_NAMES[level]);

    if (use_colors) {
        fputs(ANSI_RESET, stream);
    }

    if (location) {
        if (use_colors) {
            fputs(ANSI_DIM, stream);
        }
        fprintf(stream, "%s ", location);
        if (use_colors) {
            fputs(ANSI_RESET, stream);
        }
    }
    if (func) {
        if (use_colors) {
            fputs(ANSI_DIM, stream);
        }
        fprintf(stream, "(%s) ", func);
        if (use_colors) {
            fputs(ANSI_RESET, stream);
        }
    }
    if (prefix) {
        fprintf(stream, "%s: ", prefix);
    }

    if (use_colors && level >= VJ_LOG_WARN) {
        fputs(LEVEL_COLORS[level], stream);
    }
    fputs(message, stream);
    if (use_colors && level >= VJ_LOG_WARN) {
        fputs(ANSI_RESET, stream);
    }

    fputs("\n", stream);
    fflush(stream);
}

// ── public impl functions ─────────────────────────────────────────────────────

void debug_init_impl() {
    if (g_initialized) {
        return;
    }
    g_debug_config.output = stderr;
    g_initialized = true;

    const char* env_level = vj_platform_getenv("VJ_LOG_LEVEL");
    if (env_level) {
        if (strcmp(env_level, "TRACE") == 0 || strcmp(env_level, "trace") == 0) {
            g_debug_config.min_level = VJ_LOG_TRACE;
        } else if (strcmp(env_level, "DEBUG") == 0 || strcmp(env_level, "debug") == 0) {
            g_debug_config.min_level = VJ_LOG_DEBUG;
        } else if (strcmp(env_level, "INFO") == 0 || strcmp(env_level, "info") == 0) {
            g_debug_config.min_level = VJ_LOG_INFO;
        } else if (strcmp(env_level, "WARN") == 0 || strcmp(env_level, "warn") == 0) {
            g_debug_config.min_level = VJ_LOG_WARN;
        } else if (strcmp(env_level, "ERROR") == 0 || strcmp(env_level, "error") == 0) {
            g_debug_config.min_level = VJ_LOG_ERROR;
        } else if (strcmp(env_level, "OFF") == 0 || strcmp(env_level, "off") == 0) {
            g_debug_config.min_level = VJ_LOG_OFF;
        }
    }

    const char* no_color = vj_platform_getenv("NO_COLOR");
    if (no_color && *no_color) {
        g_debug_config.use_colors = false;
    }

    const char* log_file = vj_platform_getenv("VJ_LOG_FILE");
    if (log_file && *log_file) {
        debug_set_file_impl(log_file);
    }
}

void debug_shutdown_impl() {
    if (!g_initialized) {
        return;
    }

    if (g_log_file) {
        fflush(g_log_file.get());
    }
    g_log_file = vj::utils::FileHandle{};
    g_debug_config.file_output = nullptr;
    g_file_path = vj::utils::HeapCStr{};
    g_initialized = false;
}

VJDebugConfig* debug_get_config_impl() {
    if (!g_initialized) {
        debug_init_impl();
    }
    return &g_debug_config;
}

void debug_set_level_impl(VJLogLevel level) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.min_level = level;
}

VJLogLevel debug_get_level_impl() {
    if (!g_initialized) {
        debug_init_impl();
    }
    return g_debug_config.min_level;
}

void debug_set_colors_impl(bool enabled) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.use_colors = enabled;
}

void debug_set_timestamp_impl(bool enabled) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.show_timestamp = enabled;
}

void debug_set_location_impl(bool enabled) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.show_location = enabled;
}

void debug_set_output_impl(FILE* stream) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.output = stream ? stream : stderr;
}

void debug_set_file_impl(const char* filename) {
    if (!g_initialized) {
        debug_init_impl();
    }

    g_log_file = vj::utils::FileHandle{};
    g_debug_config.file_output = nullptr;
    g_file_path = vj::utils::HeapCStr{};

    if (filename) {
        g_file_path = vj::utils::HeapCStr(vj_heap_strdup(filename));
        g_log_file = vj::utils::FileHandle(filename, "a");
        g_debug_config.file_output = g_log_file.get();
        if (!g_log_file) {
            fprintf(stderr, "[WARN] Failed to open log file: %s\n", filename);
        }
    }
}

void debug_set_prefix_impl(const char* prefix) {
    if (!g_initialized) {
        debug_init_impl();
    }
    g_debug_config.prefix = prefix;
}

bool debug_is_enabled_impl(VJLogLevel level) {
    if (!g_initialized) {
        debug_init_impl();
    }
    return level >= g_debug_config.min_level;
}

const char* debug_level_name_impl(VJLogLevel level) {
    if (level < VJ_LOG_TRACE || level > VJ_LOG_OFF) {
        return "UNKNOWN";
    }
    return LEVEL_NAMES[static_cast<int>(level)];
}

void debug_logv_impl(VJLogLevel level, const char* file, int line, const char* func,
                     const char* fmt, va_list args) {
    if (!g_initialized) {
        debug_init_impl();
    }
    if (level < g_debug_config.min_level) {
        return;
    }

    char message[4096];
    vsnprintf(message, sizeof(message), fmt, args);

    char timestamp[32] = "";
    if (g_debug_config.show_timestamp) {
        format_timestamp(timestamp, sizeof(timestamp));
    }

    char location[256] = "";
    if (g_debug_config.show_location && file) {
        snprintf(location, sizeof(location), "%s:%d", get_basename(file), line);
    }

    output_log(g_debug_config.output, g_debug_config.use_colors, level,
               g_debug_config.show_timestamp ? timestamp : nullptr,
               g_debug_config.show_location ? location : nullptr,
               g_debug_config.show_function ? func : nullptr, g_debug_config.prefix, message);

    if (g_debug_config.file_output) {
        output_log(g_debug_config.file_output, false, level,
                   g_debug_config.show_timestamp ? timestamp : nullptr,
                   g_debug_config.show_location ? location : nullptr,
                   g_debug_config.show_function ? func : nullptr, g_debug_config.prefix, message);
    }

    if (level == VJ_LOG_FATAL) {
        debug_shutdown_impl();
        exit(1);  // NOLINT(concurrency-mt-unsafe)
    }
}

// C ABI variadic entry point required by the public logging API.
// NOLINTNEXTLINE(cert-dcl50-cpp)
void debug_log_impl(VJLogLevel level, const char* file, int line, const char* func, const char* fmt,
                    ...) {
    va_list args;
    va_start(args, fmt);
    debug_logv_impl(level, file, line, func, fmt, args);
    va_end(args);
}

void debug_hexdump_impl(VJLogLevel level, const char* file, int line, const char* func,
                        const void* data, size_t size, const char* label) {
    if (!g_initialized) {
        debug_init_impl();
    }
    if (level < g_debug_config.min_level) {
        return;
    }

    const auto* bytes = static_cast<const unsigned char*>(data);

    debug_log_impl(level, file, line, func, "Hexdump of %s (%zu bytes):", label ? label : "data",
                   size);

    char line_buf[128];
    char ascii_buf[17];

    for (size_t i = 0; i < size; i += 16) {
        int pos = 0;
        pos += snprintf(line_buf + pos, sizeof(line_buf) - pos, "%08zx  ", i);

        for (size_t j = 0; j < 16; j++) {
            if (i + j < size) {
                pos += snprintf(line_buf + pos, sizeof(line_buf) - pos, "%02x ", bytes[i + j]);
                ascii_buf[j] = (bytes[i + j] >= 32 && bytes[i + j] < 127)
                                   ? static_cast<char>(bytes[i + j])
                                   : '.';
            } else {
                pos += snprintf(line_buf + pos, sizeof(line_buf) - pos, "   ");
                ascii_buf[j] = ' ';
            }
            if (j == 7) {
                pos += snprintf(line_buf + pos, sizeof(line_buf) - pos, " ");
            }
        }
        ascii_buf[16] = '\0';
        snprintf(line_buf + pos, sizeof(line_buf) - pos, " |%s|", ascii_buf);

        fprintf(g_debug_config.output, "  %s\n", line_buf);
        if (g_debug_config.file_output) {
            fprintf(g_debug_config.file_output, "  %s\n", line_buf);
        }
    }
}

}  // namespace vj::utils
