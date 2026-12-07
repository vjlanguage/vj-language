#pragma once

#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>
extern "C" char** environ;
#endif

namespace vj::test {

inline constexpr const char* module_output_variables[] = {
    "VJ_CPP_AOT_PREPARATION_PROFILE_FILE",
    "VJ_CPP_COMPILATION_TIMELINE_FILE",
    "VJ_CPP_DATABASE_TASK_TIMELINE_FILE",
    "VJ_CPP_HTTP_TASK_TIMELINE_FILE",
    "VJ_CPP_SQLITE_COST_PROFILE_FILE",
    "VJ_CPP_VALUE_FLOW_PROFILE_FILE",
    "VJ_COMPONENT_COST_PROFILE_FILE",
    "VJ_COMPONENT_TIER_COUNTER_FILE",
    "VJ_CPP_CODE_PROFILE_FILE",
    "VJ_IR_FUNCTION_PROFILE_FILE",
    "VJ_IR_MODULE_TRACE_FILE",
    "VJ_IR_PHASE_TRACE_FILE",
    "VJ_LOG_FILE",
    "VJ_NATIVE_FEEDBACK_FILE",
    "VJ_NATIVE_PIPELINE_TRACE_FILE",
    "VJ_NATIVE_RESULT_ROOT_TRACE_FILE",
    "VJ_REGION_INLINE_DIAGNOSTIC_FILE",
    "VJ_JS_PROMISE_REFERENCE_TRACE_FILE",
    "VJ_STARTUP_TRACE_FILE",
    "VJ_STARTUP_PROFILE_READY_FILE",
    "VJ_VM_BASELINE_TIER_TRACE_FILE",
    "VJ_VM_STATS_FILE",
    "VJ_TEST_CHECKED_CALL_FALLBACK_PROFILE_FILE",
    "VJ_TEST_HTTP_CHECKED_CALL_FALLBACK_PROFILE_FILE",
    "VJ_TEST_HTTP_TIER_PROFILE_FILE",
    "VJ_TEST_HTTP_TIER_FAULT_PROBE_FILE",
    "VJ_TEST_MODULE_OUTPUT_PROBE_FILE",
};

inline constexpr const char* module_input_variables[] = {
    "PATH",
    "LD_LIBRARY_PATH",
    "DYLD_LIBRARY_PATH",
    "DYLD_FALLBACK_LIBRARY_PATH",
    "VJ_ARTIFACT_ROOT",
    "VJ_VJ_BINARY",
    "VJ_STDLIB_PATH",
    "VJ_DISABLE_INSTALLED_PACKAGES",
    "VJ_SQLITE_PERSIST_RECOVERY_CHILD_MODE",
    "VJ_SQLITE_PERSIST_RECOVERY_CHILD_FILE",
    "VJ_TEST_BLOG_API_ARTIFACT",
    "VJ_TEST_BLOG_API_SOURCE",
    "VJ_TEST_BLOG_API_PRODUCER",
    "VJ_TEST_BLOG_API_ROOT",
    "VJ_TEST_BLOG_API_DIAGNOSTIC",
    "VJ_TEST_BLOG_API_EXPECT_AOT",
};

struct IsolatedModule {
    std::string_view name;
    void (*run)();
};

#if !defined(_WIN32)
inline bool clear_inherited_environment() {
    while (::environ && ::environ[0]) {
        const char* entry = ::environ[0];
        const char* separator = std::strchr(entry, '=');
        if (!separator || separator == entry) return false;
        const std::string name(entry, static_cast<std::size_t>(separator - entry));
        if (::unsetenv(name.c_str()) != 0) return false;
    }
    return true;
}
#endif

inline std::filesystem::path module_temp_root() {
    const char* root = std::getenv("VJ_GA_TEST_TEMP_ROOT");
    if (root && root[0]) return std::filesystem::path(root);
    return std::filesystem::temp_directory_path();
}

inline std::filesystem::path module_source_path(const std::filesystem::path& path) {
    if (path.is_absolute()) return path;
    const char* root = std::getenv("VJ_GA_TEST_SOURCE_ROOT");
    return (root && root[0] ? std::filesystem::path(root) : std::filesystem::current_path()) / path;
}

inline std::string module_temp_pattern(std::string_view leaf) {
    return (module_temp_root() / leaf).string();
}

inline std::filesystem::path module_output_path(std::string_view module,
    std::string_view variable, const std::filesystem::path& requested) {
    std::string module_leaf;
    module_leaf.reserve(module.size());
    for (const unsigned char ch : module) {
        module_leaf.push_back((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_'
            ? static_cast<char>(ch) : '_');
    }
    std::string variable_leaf;
    variable_leaf.reserve(variable.size());
    for (const unsigned char ch : variable) {
        variable_leaf.push_back((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_'
            ? static_cast<char>(ch) : '_');
    }
    const char* scratch = std::getenv("VJ_GA_TEST_TEMP_ROOT");
    const auto run_id = scratch ? std::filesystem::path(scratch).filename() : "unisolated";
    return requested.parent_path() / "modules" / module_leaf / run_id / variable_leaf /
        requested.filename();
}

class FixedPortLease {
public:
    explicit FixedPortLease(unsigned port) {
#if !defined(_WIN32)
        if (port == 0) return;
        requires_lock_ = true;
        const auto path = "/tmp/vj-ga-test-port-" + std::to_string(port) + ".lock";
        descriptor_ = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        int lock_result = -1;
        if (descriptor_ >= 0) {
            do { lock_result = ::flock(descriptor_, LOCK_EX); }
            while (lock_result != 0 && errno == EINTR);
        }
        if (descriptor_ < 0 || lock_result != 0) {
            if (descriptor_ >= 0) ::close(descriptor_);
            descriptor_ = -1;
        }
#else
        (void)port;
#endif
    }

    ~FixedPortLease() {
#if !defined(_WIN32)
        if (descriptor_ >= 0) ::close(descriptor_);
#endif
    }

    bool acquired() const { return !requires_lock_ || descriptor_ >= 0; }

private:
    int descriptor_ = -1;
    bool requires_lock_ = false;
};

template<class Test>
inline bool run_isolated_callback(std::string_view name, Test&& test, unsigned fixed_port) {
#if defined(_WIN32)
    (void)test;
    (void)fixed_port;
    std::fprintf(stderr,
        "GA test module isolation is unavailable on this host: %.*s\n",
        static_cast<int>(name.size()), name.data());
    return false;
#else
    FixedPortLease port_lease(fixed_port);
    if (!port_lease.acquired()) {
        std::fprintf(stderr, "cannot acquire fixed-port lease for module %.*s (%u)\n",
            static_cast<int>(name.size()), name.data(), fixed_port);
        return false;
    }
    std::filesystem::path scratch_root;
    std::filesystem::path source_root;
    std::vector<std::pair<std::string, std::string>> inherited_inputs;
    std::vector<std::pair<std::string, std::string>> requested_outputs;
    for (const char* variable : module_input_variables) {
        if (const char* value = std::getenv(variable); value && value[0])
            inherited_inputs.emplace_back(variable, value);
    }
    for (const char* variable : module_output_variables) {
        if (const char* value = std::getenv(variable); value && value[0])
            requested_outputs.emplace_back(variable, value);
    }
    try {
        source_root = std::filesystem::current_path();
        auto pattern = (std::filesystem::temp_directory_path() / "vj-ga-module-XXXXXX").string();
        std::vector<char> writable_pattern(pattern.begin(), pattern.end());
        writable_pattern.push_back('\0');
        const char* created = ::mkdtemp(writable_pattern.data());
        if (!created) {
            std::perror("mkdtemp");
            return false;
        }
        scratch_root = created;
        std::filesystem::create_directories(scratch_root / "tmp");
        std::filesystem::create_directories(scratch_root / "home");
        std::filesystem::create_directories(scratch_root / "xdg" / "cache");
        std::filesystem::create_directories(scratch_root / "xdg" / "config");
        std::filesystem::create_directories(scratch_root / "xdg" / "data");
        std::filesystem::create_directories(scratch_root / "xdg" / "state");
        std::filesystem::create_directories(scratch_root / "xdg" / "runtime");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "cannot prepare isolated test module %.*s: %s\n",
            static_cast<int>(name.size()), name.data(), error.what());
        if (!scratch_root.empty()) {
            std::error_code cleanup_error;
            std::filesystem::remove_all(scratch_root, cleanup_error);
            if (cleanup_error) {
                std::fprintf(stderr, "cannot clean incomplete module scratch %s: %s\n",
                    scratch_root.c_str(), cleanup_error.message().c_str());
            }
        }
        return false;
    }

    std::fflush(nullptr);
    const pid_t child = ::fork();
    if (child < 0) {
        std::perror("fork");
        std::error_code cleanup_error;
        std::filesystem::remove_all(scratch_root, cleanup_error);
        return false;
    }
    if (child == 0) {
        if (!clear_inherited_environment()) {
            std::perror("clear environment for isolated test module");
            ::_exit(125);
        }
        const auto scratch = scratch_root.string();
        const auto source = source_root.string();
        const auto temp = (scratch_root / "tmp").string();
        const auto home = (scratch_root / "home").string();
        const auto xdg_cache = (scratch_root / "xdg" / "cache").string();
        const auto xdg_config = (scratch_root / "xdg" / "config").string();
        const auto xdg_data = (scratch_root / "xdg" / "data").string();
        const auto xdg_state = (scratch_root / "xdg" / "state").string();
        const auto xdg_runtime = (scratch_root / "xdg" / "runtime").string();
        if (::setenv("VJ_GA_TEST_TEMP_ROOT", scratch.c_str(), 1) != 0 ||
            ::setenv("VJ_GA_TEST_SOURCE_ROOT", source.c_str(), 1) != 0 ||
            ::setenv("VJ_GA_TEST_MODULE", std::string(name).c_str(), 1) != 0 ||
            ::setenv("HOME", home.c_str(), 1) != 0 ||
            ::setenv("XDG_CACHE_HOME", xdg_cache.c_str(), 1) != 0 ||
            ::setenv("XDG_CONFIG_HOME", xdg_config.c_str(), 1) != 0 ||
            ::setenv("XDG_DATA_HOME", xdg_data.c_str(), 1) != 0 ||
            ::setenv("XDG_STATE_HOME", xdg_state.c_str(), 1) != 0 ||
            ::setenv("XDG_RUNTIME_DIR", xdg_runtime.c_str(), 1) != 0 ||
            ::setenv("TMPDIR", temp.c_str(), 1) != 0 ||
            ::setenv("TMP", temp.c_str(), 1) != 0 ||
            ::setenv("TEMP", temp.c_str(), 1) != 0) {
            std::perror("setenv isolated test module scratch");
            ::_exit(125);
        }
        for (const auto& [variable, value] : inherited_inputs) {
            if (::setenv(variable.c_str(), value.c_str(), 1) != 0) {
                std::fprintf(stderr, "cannot restore immutable input for module %.*s (%s)\n",
                    static_cast<int>(name.size()), name.data(), variable.c_str());
                ::_exit(125);
            }
        }
        for (const auto& [variable, requested] : requested_outputs) {
            std::filesystem::path requested_path(requested);
            if (requested_path.is_relative()) requested_path = scratch_root / requested_path;
            const auto scoped_path = module_output_path(name, variable, requested_path);
            std::error_code directory_error;
            std::filesystem::create_directories(scoped_path.parent_path(), directory_error);
            if (directory_error || ::setenv(variable.c_str(), scoped_path.c_str(), 1) != 0) {
                std::fprintf(stderr, "cannot isolate output for module %.*s (%s): %s\n",
                    static_cast<int>(name.size()), name.data(), variable.c_str(),
                    directory_error ? directory_error.message().c_str() : "setenv failed");
                ::_exit(125);
            }
            std::printf("module output %s: %s\n", variable.c_str(), scoped_path.c_str());
        }
        if (::chdir(scratch.c_str()) != 0) {
            std::perror("chdir isolated test module scratch");
            ::_exit(125);
        }
        test();
        std::fflush(nullptr);
        ::_exit(0);
    }
    int status = 0;
    pid_t waited;
    do { waited = ::waitpid(child, &status, 0); } while (waited < 0 && errno == EINTR);
    const bool child_passed = waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    std::error_code cleanup_error;
    std::filesystem::remove_all(scratch_root, cleanup_error);
    if (cleanup_error) {
        std::fprintf(stderr, "cannot clean isolated test module scratch %s: %s\n",
            scratch_root.c_str(), cleanup_error.message().c_str());
        return false;
    }
    if (!child_passed) {
        std::fprintf(stderr, "GA test module failed: %.*s\n",
            static_cast<int>(name.size()), name.data());
        return false;
    }
    return true;
#endif
}

class IsolatedModuleRunner {
public:
    int configure(int argc, char** argv, std::string_view suite) {
        suite_ = suite;
        if (argc == 2 && std::string_view(argv[1]) == "--list-modules") {
            list_ = true;
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--module") {
            selected_ = argv[2];
            if (selected_.empty()) return usage(argv[0]);
        } else if (argc != 1) {
            return usage(argv[0]);
        }
        if (const char* requested = std::getenv("VJ_GA_TEST_MODULE"); requested && requested[0]) {
            if (!selected_.empty() && selected_ != requested) {
                std::fprintf(stderr, "conflicting %.*s module selections\n",
                    static_cast<int>(suite_.size()), suite_.data());
                return 2;
            }
            selected_ = requested;
        }
        return 0;
    }

    template<class Test>
    void run(std::string_view name, Test&& test, unsigned fixed_port = 0) {
        if (list_) {
            std::printf("%.*s\n", static_cast<int>(name.size()), name.data());
            return;
        }
        if (!selected_.empty() && selected_ != name) return;
        if (!selected_.empty()) selected_found_ = true;
        std::printf("running test module: %.*s\n",
            static_cast<int>(name.size()), name.data());
        std::fflush(nullptr);
        if (!run_isolated_callback(name, std::forward<Test>(test), fixed_port)) {
            failed_ = true;
            return;
        }
        ++completed_;
        if (selected_.empty()) {
            std::printf("GA test module passed [+1, %zu]: %.*s\n", completed_,
                static_cast<int>(name.size()), name.data());
        } else {
            std::printf("GA test module passed [+1/1]: %.*s\n",
                static_cast<int>(name.size()), name.data());
        }
        std::fflush(stdout);
    }

    int finish() const {
        if (failed_) return 1;
        if (list_) return 0;
        if (!selected_.empty() && !selected_found_) {
            std::fprintf(stderr, "unknown %.*s test module: %.*s\n",
                static_cast<int>(suite_.size()), suite_.data(),
                static_cast<int>(selected_.size()), selected_.data());
            return 2;
        }
        std::printf("GA test modules passed [+%zu]\n", completed_);
        return 0;
    }

private:
    static int usage(const char* executable) {
        std::fprintf(stderr, "usage: %s [--list-modules | --module <name>]\n", executable);
        return 2;
    }

    std::string_view suite_;
    std::string_view selected_;
    std::size_t completed_ = 0;
    bool list_ = false;
    bool selected_found_ = false;
    bool failed_ = false;
};

template <std::size_t N>
int run_isolated_modules(int argc, char** argv, const IsolatedModule (&modules)[N]) {
    IsolatedModuleRunner runner;
    const int configured = runner.configure(argc, argv, "GA");
    if (configured != 0) return configured;
    for (const auto& module : modules) {
        runner.run(module.name, [&] { module.run(); });
    }
    return runner.finish();
}

} // namespace vj::test
