/**
 * @file vjbuild.cpp
 * @brief VJ Build Tool - Project build system
 * @author VJ Language Team
 * @version 1.0.0
 * @date 2026-02-06
 * 
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the build-tool contract itself is the broken
 * surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the dedicated build-tool contract itself is the
 * broken surface.
 * 
 * Command-line interface for building VJ projects.
 * Manages compilation, linking, and project configuration.
 * 
 * Usage:
 *   vjbuild                    Build default target (debug)
 *   vjbuild --release          Build release target
 *   vjbuild run                Build and run executable
 *   vjbuild clean              Clean build artifacts
 *   vjbuild check              Type check without building
 *   vjbuild -j 8               Build with 8 parallel jobs
 *   vjbuild --target custom    Build specific target
 *   vjbuild --verbose          Verbose build output
 */

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <getopt.h>
#include <unistd.h>
#include <sys/stat.h>
#include <ctime>
#ifndef _WIN32
#include <sys/types.h>
#include <sys/wait.h>
#else
#include <windows.h>
#endif
#include "vj/version.hpp"
#include "vj/build.hpp"
#include "vj/arena.hpp"

#define DEFAULT_CONFIG_FILE "vj.build.json"

// ============================================================================
// Build Commands
// ============================================================================

enum class BuildCommand : uint8_t {
    CMD_BUILD,          // Build project (default)
    CMD_RUN,            // Build and run
    CMD_CHECK,          // Type check only
    CMD_CLEAN,          // Clean build artifacts
    CMD_HELP,           // Show help
    CMD_VERSION,        // Show version
};

using enum BuildCommand;

// ============================================================================
// CLI Options
// ============================================================================

struct BuildOptions {
    BuildCommand command;           // Command to execute
    const char* config_file;        // Config file path
    const char* target_name;        // Target to build
    const char* cross_target;       // Cross-compilation target
    int parallel_jobs;              // Number of parallel jobs (-j)
    bool release;                   // Build release mode (--release)
    bool verbose;                   // Verbose output
    bool force_rebuild;             // Force full rebuild
    bool show_stats;                // Show build statistics
};

// ============================================================================
// Utility Functions
// ============================================================================

static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}


static const char* find_config_file(void) {
    // Look for vj.build.json in current directory
    if (file_exists(DEFAULT_CONFIG_FILE)) {
        return DEFAULT_CONFIG_FILE;
    }
    
    // Look for .vj/build.json
    if (file_exists(".vj/build.json")) {
        return ".vj/build.json";
    }
    
    // Look for build.json
    if (file_exists("build.json")) {
        return "build.json";
    }
    
    return nullptr;
}

static void print_version(void) {
    printf("vjbuild %s\n", VJ_RELEASE_TAG);
    printf("VJ Language Build Tool\n");
}

static void print_help(void) {
    printf("VJ Build Tool - Project build system\n\n");
    printf("USAGE:\n");
    printf("    vjbuild [OPTIONS] [COMMAND]\n\n");
    printf("COMMANDS:\n");
    printf("    build      Build the project (default)\n");
    printf("    run        Build and run the executable\n");
    printf("    check      Type check the project without building\n");
    printf("    clean      Remove build artifacts\n");
    printf("    help       Show this help message\n");
    printf("    version    Show version information\n\n");
    printf("OPTIONS:\n");
    printf("    -c, --config <FILE>      Specify config file (default: vj.build.json)\n");
    printf("    -t, --target <TARGET>    Build specific target (default: debug)\n");
    printf("        --cross <PLATFORM>   Cross-compile for platform\n");
    printf("                               (x86_64-linux, aarch64-linux,\n");
    printf("                                x86_64-macos, aarch64-macos,\n");
    printf("                                x86_64-windows)\n");
    printf("    -j, --jobs <N>           Number of parallel jobs (default: CPU count)\n");
    printf("    -r, --release            Build in release mode\n");
    printf("    -v, --verbose            Verbose output\n");
    printf("    -f, --force              Force full rebuild (ignore cache)\n");
    printf("    -s, --stats              Show build statistics\n");
    printf("    -h, --help               Show this help message\n");
    printf("    -V, --version            Show version information\n\n");
    printf("EXAMPLES:\n");
    printf("    vjbuild                  # Build debug target\n");
    printf("    vjbuild --release        # Build release target\n");
    printf("    vjbuild run              # Build and run\n");
    printf("    vjbuild check            # Type check without building\n");
    printf("    vjbuild clean            # Clean build artifacts\n");
    printf("    vjbuild -j 8             # Build with 8 parallel jobs\n");
    printf("    vjbuild --target test    # Build test target\n");
    printf("    vjbuild --cross x86_64-linux  # Cross-compile for Linux x86_64\n\n");
    printf("CONFIGURATION:\n");
    printf("    vjbuild looks for configuration in these files (in order):\n");
    printf("    1. vj.build.json\n");
    printf("    2. .vj/build.json\n");
    printf("    3. build.json\n\n");
}

// ============================================================================
// Progress Display
// ============================================================================



// ============================================================================
// Build Execution
// ============================================================================

static int run_build_target(VJBuildSystem* build_system, BuildOptions* opts,
                            Arena* arena) {
    printf("Building target '%s'...\n", opts->target_name);
    time_t const start_time = time(nullptr);
    VJBuildResult const* result = opts->force_rebuild
                                      ? build_system_rebuild(build_system, opts->target_name)
                                      : build_system_build(build_system, opts->target_name);
    time_t const end_time = time(nullptr);
    double const elapsed = difftime(end_time, start_time);
    (void)elapsed;

    if (!result || !result->success) {
        fprintf(stderr, "\nBuild failed!\n");
        if (result && result->error_count > 0) {
            fprintf(stderr, "Errors:\n");
            for (size_t i = 0; i < result->error_count; ++i) {
                fprintf(stderr, "  %s\n", result->errors[i]);
            }
        }
        if (result) {
            printf("\nBuild Summary:\n");
            printf("  Files compiled: %d\n", result->files_compiled);
            printf("  Files skipped: %d\n", result->files_skipped);
            printf("  Files failed: %d\n", result->files_failed);
        }
        arena_destroy(arena);
        return 1;
    }

    printf("\n✓ Build completed successfully\n");
    if (opts->show_stats || opts->verbose) {
        printf("\nBuild Summary:\n");
        printf("  Files compiled: %d\n", result->files_compiled);
        printf("  Files skipped (cached): %d\n", result->files_skipped);
        printf("  Files failed: %d\n", result->files_failed);
        printf("  Compile time: %.2f seconds\n", result->compile_time_seconds);
        printf("  Link time: %.2f seconds\n", result->link_time_seconds);
        printf("  Total time: %.2f seconds\n", result->total_time_seconds);
        if (result->output_path) printf("  Output: %s\n", result->output_path);
    }
    arena_destroy(arena);
    return 0;
}

static void apply_build_options(BuildOptions* opts, VJBuildConfig* config) {
    if (opts->release && !opts->target_name) opts->target_name = "release";
    if (!opts->target_name) opts->target_name = "debug";
    if (opts->parallel_jobs > 0) config->max_parallel_jobs = opts->parallel_jobs;
    if (opts->verbose) config->verbose = true;
    if (opts->cross_target) {
        if (opts->verbose) printf("Cross-compiling for: %s\n", opts->cross_target);
#ifdef _WIN32
        SetEnvironmentVariableA("VJ_TARGET_PLATFORM", opts->cross_target);
#else
        setenv("VJ_TARGET_PLATFORM", opts->cross_target, 1); // NOLINT(concurrency-mt-unsafe): before worker creation
#endif
    }
}

static void print_build_context(const VJBuildConfig* config, const VJBuildTarget* target) {
    printf("Building project '%s' version %s\n", config->project_name, config->version);
    printf("Target: %s\n", target->name);
    printf("Source directory: %s\n", config->source_dir);
    printf("Build directory: %s\n", config->build_dir);
    printf("Parallel jobs: %d\n", config->max_parallel_jobs);
}

static int execute_build(BuildOptions* opts) {
    // Find config file
    const char* config_path = opts->config_file;
    if (!config_path) {
        config_path = find_config_file();
        if (!config_path) {
            fprintf(stderr, "Error: No build configuration found.\n");
            fprintf(stderr, "Expected one of: vj.build.json, .vj/build.json, build.json\n");
            fprintf(stderr, "\nCreate a vj.build.json file:\n");
            fprintf(stderr, "{\n");
            fprintf(stderr, "  \"name\": \"my-project\",\n");
            fprintf(stderr, "  \"version\": \"1.0.0\",\n");
            fprintf(stderr, "  \"main\": \"main.vj\"\n");
            fprintf(stderr, "}\n");
            return 1;
        }
    }
    
    if (!file_exists(config_path)) {
        fprintf(stderr, "Error: Config file not found: %s\n", config_path);
        return 1;
    }
    
    if (opts->verbose) {
        printf("Using config file: %s\n", config_path);
    }
    
    // Create arena for build system
    Arena* arena = arena_create(static_cast<size_t>(16) * 1024 * 1024);  // 16MB arena
    if (!arena) {
        fprintf(stderr, "Error: Failed to create memory arena\n");
        return 1;
    }
    
    // Load configuration
    if (opts->verbose) {
        printf("Loading build configuration...\n");
    }
    
    VJBuildConfig* config = build_config_load(arena, config_path);
    if (!config) {
        fprintf(stderr, "Error: Failed to load build configuration from %s\n", config_path);
        fprintf(stderr, "Check that the file contains valid JSON.\n");
        arena_destroy(arena);
        return 1;
    }
    
    apply_build_options(opts, config);
    
    // Find target
    VJBuildTarget const* target = build_config_get_target(config, opts->target_name);
    if (!target) {
        fprintf(stderr, "Error: Target '%s' not found in configuration\n", opts->target_name);
        fprintf(stderr, "Available targets:\n");
        for (size_t i = 0; i < config->target_count; i++) {
            fprintf(stderr, "  - %s\n", config->targets[i].name);
        }
        arena_destroy(arena);
        return 1;
    }
    
    if (opts->verbose) {
        print_build_context(config, target);
    }
    
    // Create build system
    VJBuildSystem* build_system = build_system_create(arena, config);
    if (!build_system) {
        fprintf(stderr, "Error: Failed to create build system\n");
        const char* error = build_system_get_error(build_system);
        if (error) {
            fprintf(stderr, "Details: %s\n", error);
        }
        arena_destroy(arena);
        return 1;
    }
    
    // Discover source files
    if (opts->verbose) {
        printf("Discovering source files...\n");
    }

    int const source_count = build_system_discover_sources(build_system);
    if (source_count < 0) {
        fprintf(stderr, "Error: Failed to discover source files\n");
        const char* error = build_system_get_error(build_system);
        if (error) {
            fprintf(stderr, "Details: %s\n", error);
        }
        arena_destroy(arena);
        return 1;
    }
    
    if (source_count == 0) {
        fprintf(stderr, "Warning: No source files found in %s\n", config->source_dir);
        arena_destroy(arena);
        return 0;
    }
    
    if (opts->verbose) {
        printf("Found %d source file%s\n", source_count, source_count == 1 ? "" : "s");
    }
    
    // Analyze dependencies
    if (opts->verbose) {
        printf("Analyzing dependencies...\n");
    }
    
    if (!build_system_analyze_dependencies(build_system)) {
        fprintf(stderr, "Error: Failed to analyze dependencies\n");
        const char* error = build_system_get_error(build_system);
        if (error) {
            fprintf(stderr, "Details: %s\n", error);
        }
        arena_destroy(arena);
        return 1;
    }
    
    return run_build_target(build_system, opts, arena);
}

static int execute_run(BuildOptions* opts) {
    // First build the project
    printf("Building before run...\n");
    int const build_result = execute_build(opts);

    if (build_result != 0) {
        return build_result;
    }
    
    // Load config to find the output binary
    const char* config_path = opts->config_file;
    if (!config_path) {
        config_path = find_config_file();
        if (!config_path) {
            fprintf(stderr, "Error: No build configuration found\n");
            return 1;
        }
    }
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) {
        fprintf(stderr, "Error: Failed to create memory arena\n");
        return 1;
    }
    
    VJBuildConfig* config = build_config_load(arena, config_path);
    if (!config) {
        fprintf(stderr, "Error: Failed to load configuration\n");
        arena_destroy(arena);
        return 1;
    }
    
    // Find target
    const char* target_name = opts->target_name ? opts->target_name : "debug";
    VJBuildTarget const* target = build_config_get_target(config, target_name);
    if (!target) {
        fprintf(stderr, "Error: Target '%s' not found\n", target_name);
        arena_destroy(arena);
        return 1;
    }
    
    // Construct executable path
    char exe_path[1024];
    const char* output_name = target->output_name ? target->output_name : config->project_name;
    
    if (target->output_path) {
        snprintf(exe_path, sizeof(exe_path), "%s/%s", target->output_path, output_name);
    } else {
        snprintf(exe_path, sizeof(exe_path), "%s/%s/%s", 
                 config->build_dir, target_name, output_name);
    }
    
    // Check if executable exists
    if (!file_exists(exe_path)) {
        fprintf(stderr, "Error: Executable not found: %s\n", exe_path);
        fprintf(stderr, "The build may have failed or produced a different output.\n");
        arena_destroy(arena);
        return 1;
    }
    
    // Make executable have execute permissions (Unix-like systems)
    #ifndef _WIN32
    chmod(exe_path, 0755);
    #endif
    
    printf("\n――――――――――――――――――――――――――――――――――――――――――――\n");
    printf("Running: %s\n", exe_path);
    printf("――――――――――――――――――――――――――――――――――――――――――――\n\n");
    
    // Execute the binary
    fflush(stdout);
    fflush(stderr);
    
    #ifdef _WIN32
    // Windows: Use system() call
    {
        int exit_code = system(exe_path);
        printf("\n\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n");
        if (exit_code == 0) {
            printf("Program exited successfully (code %d)\n", exit_code);
        } else {
            printf("Program exited with code %d\n", exit_code);
        }
        printf("\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n");
        arena_destroy(arena);
        return exit_code;
    }
    #else
    // Unix: Use fork/exec for better control
    pid_t const pid = fork();

    if (pid < 0) {
        fprintf(stderr, "Error: Failed to fork process (errno=%d)\n", errno);
        arena_destroy(arena);
        return 1;
    }
    if (pid == 0) {
        // Child process - execute the binary
        // NOLINTNEXTLINE(misc-const-correctness): execv requires mutable argv slots.
        char* argv[] = {const_cast<char*>(exe_path), nullptr};
        execv(exe_path, argv);

        // If execv returns, there was an error
        fprintf(stderr, "Error: Failed to execute %s (errno=%d)\n", exe_path, errno);
        _exit(127);
    } else {
        // Parent process - wait for child
        int status;
        if (waitpid(pid, &status, 0) < 0) {
            fprintf(stderr, "Error: Failed to wait for child process (errno=%d)\n", errno);
            arena_destroy(arena);
            return 1;
        }

        int exit_code;
        if (WIFEXITED(status)) {
            exit_code = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            fprintf(stderr, "\nProcess terminated by signal %d\n", WTERMSIG(status));
            exit_code = 128 + WTERMSIG(status);
        } else {
            exit_code = 1;
        }

        printf("\n――――――――――――――――――――――――――――――――――――――――――――\n");
        if (exit_code == 0) {
            printf("Program exited successfully (code %d)\n", exit_code);
        } else {
            printf("Program exited with code %d\n", exit_code);
        }
        printf("――――――――――――――――――――――――――――――――――――――――――――\n");

        arena_destroy(arena);
        return exit_code;
    }
#endif
    
    arena_destroy(arena);
    return 0;
}

static int run_vjc_check(const char* file_path, bool verbose) {
#ifdef _WIN32
    SECURITY_ATTRIBUTES security_attributes{};
    security_attributes.nLength = sizeof(security_attributes);
    security_attributes.bInheritHandle = TRUE;
    HANDLE read_handle = nullptr;
    HANDLE write_handle = nullptr;
    if (!CreatePipe(&read_handle, &write_handle, &security_attributes, 0) ||
        !SetHandleInformation(read_handle, HANDLE_FLAG_INHERIT, 0)) {
        if (read_handle) CloseHandle(read_handle);
        if (write_handle) CloseHandle(write_handle);
        return -1;
    }
    char command_line[2048];
    snprintf(command_line, sizeof(command_line), "vjc.exe --check \"%s\"", file_path);
    STARTUPINFOA startup_info{};
    startup_info.cb = sizeof(startup_info);
    startup_info.dwFlags = STARTF_USESTDHANDLES;
    startup_info.hStdOutput = write_handle;
    startup_info.hStdError = write_handle;
    PROCESS_INFORMATION process_info{};
    if (!CreateProcessA(nullptr, command_line, nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                        &startup_info, &process_info)) {
        CloseHandle(read_handle);
        CloseHandle(write_handle);
        return -1;
    }
    CloseHandle(write_handle);
    char output[4096];
    DWORD bytes_read = 0;
    bool has_errors = false;
    while (ReadFile(read_handle, output, sizeof(output) - 1, &bytes_read, nullptr) && bytes_read > 0) {
        output[bytes_read] = '\0';
        if (strstr(output, "Error:") || strstr(output, "error:")) {
            has_errors = true;
            if (!verbose) printf("\n");
            printf("%s", output);
        }
    }
    CloseHandle(read_handle);
    WaitForSingleObject(process_info.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(process_info.hProcess, &exit_code);
    CloseHandle(process_info.hProcess);
    CloseHandle(process_info.hThread);
    return exit_code != 0 || has_errors ? 1 : 0;
#else
    int output_pipe[2];
    if (pipe(output_pipe) != 0) return -1;
    pid_t const child = fork();
    if (child < 0) {
        close(output_pipe[0]);
        close(output_pipe[1]);
        return -1;
    }
    if (child == 0) {
        close(output_pipe[0]);
        if (dup2(output_pipe[1], STDOUT_FILENO) < 0 ||
            dup2(output_pipe[1], STDERR_FILENO) < 0) {
            _exit(127);
        }
        close(output_pipe[1]);
        execlp("vjc", "vjc", "--check", file_path, static_cast<char*>(nullptr));
        _exit(127);
    }
    close(output_pipe[1]);
    char output[4096];
    auto bytes_read = read(output_pipe[0], output, sizeof(output) - 1);
    bool has_errors = false;
    while (bytes_read > 0) {
        output[bytes_read] = '\0';
        if (strstr(output, "Error:") || strstr(output, "error:")) {
            has_errors = true;
            if (!verbose) printf("\n");
            printf("%s", output);
        }
        bytes_read = read(output_pipe[0], output, sizeof(output) - 1);
    }
    close(output_pipe[0]);
    int status = 1;
    if (waitpid(child, &status, 0) < 0) return -1;
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0 || has_errors ? 1 : 0;
#endif
}

static int execute_check(BuildOptions* opts) {
    // Find config file
    const char* config_path = opts->config_file;
    if (!config_path) {
        config_path = find_config_file();
        if (!config_path) {
            fprintf(stderr, "Error: No build configuration found\n");
            return 1;
        }
    }
    
    if (!file_exists(config_path)) {
        fprintf(stderr, "Error: Config file not found: %s\n", config_path);
        return 1;
    }
    
    // Create arena for build system
    Arena* arena = arena_create(static_cast<size_t>(16) * 1024 * 1024);
    if (!arena) {
        fprintf(stderr, "Error: Failed to create memory arena\n");
        return 1;
    }
    
    // Load configuration
    if (opts->verbose) {
        printf("Loading build configuration...\n");
    }
    
    VJBuildConfig* config = build_config_load(arena, config_path);
    if (!config) {
        fprintf(stderr, "Error: Failed to load build configuration\n");
        arena_destroy(arena);
        return 1;
    }
    
    // Create build system
    VJBuildSystem* build_system = build_system_create(arena, config);
    if (!build_system) {
        fprintf(stderr, "Error: Failed to create build system\n");
        arena_destroy(arena);
        return 1;
    }
    
    // Discover source files
    if (opts->verbose) {
        printf("Discovering source files...\n");
    }

    int const source_count = build_system_discover_sources(build_system);
    if (source_count < 0) {
        fprintf(stderr, "Error: Failed to discover source files\n");
        arena_destroy(arena);
        return 1;
    }
    
    if (source_count == 0) {
        fprintf(stderr, "Warning: No source files found in %s\n", config->source_dir);
        arena_destroy(arena);
        return 0;
    }
    
    printf("Type checking %d source file%s...\n", source_count, source_count == 1 ? "" : "s");
    
    // Check each source file using vjc --check
    int errors = 0;
    int checked = 0;
    
    // Get source files from build system
    // Note: This is a simplified implementation that assumes we can iterate source files
    // In a real implementation, we'd need to access the internal source file list
    
    // Scan the source directory without invoking a shell.
    std::error_code scan_error;
    std::filesystem::recursive_directory_iterator const source_files(
        config->source_dir, scan_error);
    if (scan_error) {
        fprintf(stderr, "Error: Failed to enumerate source files: %s\n",
                scan_error.message().c_str());
        arena_destroy(arena);
        return 1;
    }
    for (const std::filesystem::directory_entry& source_entry : source_files) {
        if (!source_entry.is_regular_file(scan_error) || scan_error ||
            source_entry.path().extension() != ".vj") {
            scan_error.clear();
            continue;
        }
        std::string const file_path = source_entry.path().string();
        
        checked++;
        
        if (opts->verbose) {
            printf("Checking: %s\n", file_path.c_str());
        } else {
            printf("\r[%d/%d] Checking...", checked, source_count);
            fflush(stdout);
        }
        
        int const check_status = run_vjc_check(file_path.c_str(), opts->verbose);
        if (check_status < 0) {
            fprintf(stderr, "\nWarning: Could not check %s\n", file_path.c_str());
            errors++;
        } else if (check_status != 0) {
            errors++;
        }
    }
    
    if (!opts->verbose) {
        printf("\r");  // Clear progress line
    }
    
    printf("――――――――――――――――――――――――――――――――――――――――――――\n");
    if (errors == 0) {
        printf("✓ Type checking passed (%d file%s checked)\n", 
               checked, checked == 1 ? "" : "s");
    } else {
        printf("✗ Type checking failed: %d error%s in %d file%s\n",
               errors, errors == 1 ? "" : "s",
               checked, checked == 1 ? "" : "s");
    }
    printf("――――――――――――――――――――――――――――――――――――――――――――\n");
    
    arena_destroy(arena);
    return errors > 0 ? 1 : 0;
}

static int execute_clean(BuildOptions* opts) {
    // Find config file
    const char* config_path = opts->config_file;
    if (!config_path) {
        config_path = find_config_file();
        if (!config_path) {
            fprintf(stderr, "Error: No build configuration found\n");
            return 1;
        }
    }
    
    // Create arena
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) {
        fprintf(stderr, "Error: Failed to create memory arena\n");
        return 1;
    }
    
    // Load config to get build directory
    VJBuildConfig* config = build_config_load(arena, config_path);
    if (!config) {
        fprintf(stderr, "Error: Failed to load configuration\n");
        arena_destroy(arena);
        return 1;
    }
    
    // Create build system
    VJBuildSystem* build_system = build_system_create(arena, config);
    if (!build_system) {
        fprintf(stderr, "Error: Failed to create build system\n");
        arena_destroy(arena);
        return 1;
    }
    
    printf("Cleaning build artifacts...\n");
    
    const char* target_name = opts->target_name;
    bool const success = build_system_clean(build_system, target_name);

    if (success) {
        printf("✓ Clean completed successfully\n");
        arena_destroy(arena);
        return 0;
    }
    fprintf(stderr, "Error: Clean failed\n");
    const char* error = build_system_get_error(build_system);
    if (error) {
        fprintf(stderr, "Details: %s\n", error);
    }
    arena_destroy(arena);
    return 1;
}

// ============================================================================
// Main Entry Point
// ============================================================================

int main(int argc, char** argv) { // NOLINT(bugprone-exception-escape): process entrypoint
    BuildOptions opts = {
        .command = CMD_BUILD,
        .config_file = nullptr,
        .target_name = nullptr,
        .cross_target = nullptr,
        .parallel_jobs = 0,  // 0 = auto-detect
        .release = false,
        .verbose = false,
        .force_rebuild = false,
        .show_stats = false,
    };
    
    // Parse command (if provided as first non-option argument)
    if (argc > 1 && argv[1][0] != '-') {
        if (strcmp(argv[1], "build") == 0) {
            opts.command = CMD_BUILD;
            argv++; argc--;  // Skip command
        } else if (strcmp(argv[1], "run") == 0) {
            opts.command = CMD_RUN;
            argv++; argc--;
        } else if (strcmp(argv[1], "check") == 0) {
            opts.command = CMD_CHECK;
            argv++; argc--;
        } else if (strcmp(argv[1], "clean") == 0) {
            opts.command = CMD_CLEAN;
            argv++; argc--;
        } else if (strcmp(argv[1], "help") == 0) {
            print_help();
            return 0;
        } else if (strcmp(argv[1], "version") == 0) {
            print_version();
            return 0;
        }
    }
    
    // Parse options
    struct option long_options[] = {{"config", required_argument, nullptr, 'c'},
                                    {"target", required_argument, nullptr, 't'},
                                    {"cross", required_argument, nullptr, 'x'},
                                    {"jobs", required_argument, nullptr, 'j'},
                                    {"release", no_argument, nullptr, 'r'},
                                    {"verbose", no_argument, nullptr, 'v'},
                                    {"force", no_argument, nullptr, 'f'},
                                    {"stats", no_argument, nullptr, 's'},
                                    {"help", no_argument, nullptr, 'h'},
                                    {"version", no_argument, nullptr, 'V'},
                                    {nullptr, 0, nullptr, 0}};

    int c;
    while ((c = getopt_long(argc, argv, "c:t:x:j:rvfshV", long_options, nullptr)) != -1) { // NOLINT(concurrency-mt-unsafe): single-threaded CLI parsing
        switch (c) {
            case 'c':
                opts.config_file = optarg;
                break;
            case 't':
                opts.target_name = optarg;
                break;
            case 'x':
                opts.cross_target = optarg;
                // Validate cross-compilation target
                if (strcmp(optarg, "x86_64-linux") != 0 &&
                    strcmp(optarg, "aarch64-linux") != 0 &&
                    strcmp(optarg, "x86_64-macos") != 0 &&
                    strcmp(optarg, "aarch64-macos") != 0 &&
                    strcmp(optarg, "x86_64-windows") != 0) {
                    fprintf(stderr, "Error: Unsupported cross-compilation target: %s\n", optarg);
                    fprintf(stderr, "Supported targets: x86_64-linux, aarch64-linux, "
                                    "x86_64-macos, aarch64-macos, x86_64-windows\n");
                    return 1;
                }
                break;
            case 'j': {
                char* jobs_end = nullptr;
                errno = 0;
                long const parsed_jobs = std::strtol(optarg, &jobs_end, 10);
                if (jobs_end == optarg || *jobs_end != '\0' || errno == ERANGE ||
                    parsed_jobs < 1 || parsed_jobs > INT_MAX) {
                    fprintf(stderr, "Error: Invalid job count: %s\n", optarg);
                    return 1;
                }
                opts.parallel_jobs = static_cast<int>(parsed_jobs);
                break;
            }
            case 'r':
                opts.release = true;
                break;
            case 'v':
                opts.verbose = true;
                break;
            case 'f':
                opts.force_rebuild = true;
                break;
            case 's':
                opts.show_stats = true;
                break;
            case 'h':
                print_help();
                return 0;
            case 'V':
                print_version();
                return 0;
            case '?':
                fprintf(stderr, "Try 'vjbuild --help' for more information.\n");
                return 1;
            default:
                return 1;
        }
    }
    
    // Execute command
    switch (opts.command) {
        case CMD_BUILD:
            return execute_build(&opts);
        case CMD_RUN:
            return execute_run(&opts);
        case CMD_CHECK:
            return execute_check(&opts);
        case CMD_CLEAN:
            return execute_clean(&opts);
        case CMD_HELP:
            print_help();
            return 0;
        case CMD_VERSION:
            print_version();
            return 0;
        default:
            fprintf(stderr, "Error: Unknown command\n");
            return 1;
    }
}
