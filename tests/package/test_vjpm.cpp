/**
 * @file test_vjpm.cpp
 * @brief Tests for VJ Package Manager CLI
 */

#include "vj/package.hpp"
#include "vj/arena.hpp"
#include "vj/version.hpp"

#include "../process_utils.h"

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <cerrno>
#include <filesystem>
#include <system_error>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MKDIR(path) _mkdir(path)
#define getpid _getpid
#define PATH_SEPARATOR '\\'
#else
#include <unistd.h>
#define MKDIR(path) mkdir(path, 0755)
#define PATH_SEPARATOR '/'
#endif

// Test framework macros
#define TEST(name) [[maybe_unused]] static int test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test: %s... ", #name); \
    fflush(stdout); \
    if (test_##name() == 0) { \
        printf("PASSED\n"); \
        passed++; \
    } else { \
        printf("FAILED\n"); \
        failed++; \
    } \
    total++; \
} while(0)

#define ASSERT(cond) do { if (static_cast<bool>(cond) == false) { printf("Assertion failed: %s at line %d\n", #cond, __LINE__); return 1; } } while(0)
#define ASSERT_EQ(a, b) do { if ((a) != (b)) { printf("Assertion failed: %s != %s at line %d\n", #a, #b, __LINE__); return 1; } } while(0)
#define ASSERT_STR_EQ(a, b) do { if (strcmp((a), (b)) != 0) { printf("Assertion failed: \"%s\" != \"%s\" at line %d\n", (a), (b), __LINE__); return 1; } } while(0)
#define ASSERT_NOT_NULL(ptr) do { if ((ptr) == nullptr) { printf("Assertion failed: %s is nullptr at line %d\n", #ptr, __LINE__); return 1; } } while(0)

static int total = 0, passed = 0, failed = 0;
static int temp_dir_counter = 0;

// Helper: Get platform-appropriate temp directory base
static const char* get_temp_base(void) {
#ifdef _WIN32
    const char* base = getenv("TEMP"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    if (!base) base = getenv("TMP"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    if (!base) base = "C:\\Temp";
    return base;
#else
    return "/tmp";
#endif
}

// Helper: Create a temp directory for testing
static char* create_temp_dir(void) {
    static char temp_dir[512];
    temp_dir_counter++;
#ifdef _WIN32
    snprintf(temp_dir, sizeof(temp_dir), "%s\\vjpm_test_%d_%d", get_temp_base(), (int)getpid(),
             temp_dir_counter);
#else
    snprintf(temp_dir, sizeof(temp_dir), "%s/vjpm_test_%d_%d", get_temp_base(), (int)getpid(),
             temp_dir_counter);
#endif
    MKDIR(temp_dir);
    return temp_dir;
}

// Helper: Remove temp directory
static void remove_temp_dir(const char* dir) {
    std::error_code error;
    std::filesystem::remove_all(dir, error);
}

// Helper: Create a vj.json file
static void create_vj_json(const char* dir, const char* content) {
    char path[512];
    snprintf(path, sizeof(path), "%s/vj.json", dir);
    FILE* f = fopen(path, "w");
    if (f) {
        fprintf(f, "%s", content);
        fclose(f);
    }
}

static void write_text_file(const char* path, const char* content) {
    FILE* f = fopen(path, "w");
    if (f) {
        fprintf(f, "%s", content);
        fclose(f);
    }
}

// Helper: Check if file exists
static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static bool read_text_file(const char* path, char* buffer, size_t buffer_size) {
    if (!path || !buffer || buffer_size == 0) {
        return false;
    }

    FILE* f = fopen(path, "rb");
    if (!f) {
        return false;
    }

    size_t const read = fread(buffer, 1, buffer_size - 1, f);
    fclose(f);
    buffer[read] = '\0';
    return true;
}

static bool run_vjpm_cli_in_dir(const char* project_dir, const char* args, char* stdout_path,
                                size_t stdout_path_size);

static bool read_vjpm_help(const char* temp_dir, char* help_text, size_t help_text_size) {
    char stdout_path[512];
    return run_vjpm_cli_in_dir(temp_dir, "--help", stdout_path, sizeof(stdout_path)) &&
           read_text_file(stdout_path, help_text, help_text_size);
}

static bool read_package_manager_doc(char* doc_text, size_t doc_text_size) {
    char doc_path[512];
    if (getcwd(doc_path, sizeof(doc_path)) == nullptr) {
        return false;
    }
    strncat(doc_path, "/docs/features/package-manager.md",
            sizeof(doc_path) - strlen(doc_path) - 1);
    return read_text_file(doc_path, doc_text, doc_text_size);
}

static int assert_contains_all(const char* text, const char* const* fragments, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        ASSERT(strstr(text, fragments[i]) != nullptr);
    }
    return 0;
}

static int assert_contains_none(const char* text, const char* const* fragments, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        ASSERT(strstr(text, fragments[i]) == nullptr);
    }
    return 0;
}

static void join_path(char* out, size_t out_size, const char* base, const char* leaf) {
    snprintf(out, out_size, "%s%c%s", base, PATH_SEPARATOR, leaf);
}

static void create_registry_package(const char* registry_dir, const char* package_name,
                                    const char* version) {
    char package_dir[512];
    join_path(package_dir, sizeof(package_dir), registry_dir, package_name);
    MKDIR(package_dir);

    char manifest_path[512];
    join_path(manifest_path, sizeof(manifest_path), package_dir, "vj.json");

    FILE* f = fopen(manifest_path, "w");
    if (!f) {
        return;
    }

    fprintf(f,
            "{\n"
            "  \"name\": \"%s\",\n"
            "  \"version\": \"%s\",\n"
            "  \"description\": \"registry package %s\",\n"
            "  \"main\": \"src/main.vj\"\n"
            "}\n",
            package_name, version, package_name);
    fclose(f);
}

static void create_registry_package_with_dependency(const char* registry_dir,
                                                    const char* package_name,
                                                    const char* version,
                                                    const char* dependency_name,
                                                    const char* dependency_constraint);

struct DependencyRegistryFixture {
    char const* temp_dir;
    char registry_dir[512];
    char registry_url[512];
};

static bool create_dependency_registry_fixture(DependencyRegistryFixture* fixture,
                                               const char* constraint) {
    if (fixture == nullptr || constraint == nullptr) {
        return false;
    }
    fixture->temp_dir = create_temp_dir();
    snprintf(fixture->registry_dir, sizeof(fixture->registry_dir), "%s/registry",
             fixture->temp_dir);
    if (MKDIR(fixture->registry_dir) != 0) {
        return false;
    }
    create_registry_package(fixture->registry_dir, "leaf-pkg", "1.0.1");
    create_registry_package_with_dependency(fixture->registry_dir, "demo-pkg", "1.2.3",
                                            "leaf-pkg", "1.0.1");
    snprintf(fixture->registry_url, sizeof(fixture->registry_url), "file://%s",
             fixture->registry_dir);
    char manifest[512];
    snprintf(manifest, sizeof(manifest),
             "{\n"
             "  \"name\": \"test\",\n"
             "  \"version\": \"1.0.0\",\n"
             "  \"dependencies\": {\n"
             "    \"demo-pkg\": \"%s\"\n"
             "  }\n"
             "}\n",
             constraint);
    create_vj_json(fixture->temp_dir, manifest);
    return true;
}

static bool lockfile_records_demo_leaf_graph(const char* lock_path, Arena* arena) {
    if (lock_path == nullptr || arena == nullptr) {
        return false;
    }
    VJLockFile* lockfile = lockfile_load(arena, lock_path).value;
    if (lockfile == nullptr || lockfile->entry_count != 2) {
        return false;
    }
    VJLockEntry const* demo_entry = lockfile_get_entry(lockfile, "demo-pkg", 8).value;
    VJLockEntry const* leaf_entry = lockfile_get_entry(lockfile, "leaf-pkg", 8).value;
    return demo_entry != nullptr && demo_entry->version.major == 1 &&
           demo_entry->version.minor == 2 && demo_entry->version.patch == 3 &&
           demo_entry->dependency_count == 1 && demo_entry->dependencies != nullptr &&
           strcmp(demo_entry->dependencies[0], "leaf-pkg") == 0 &&
           strcmp(demo_entry->resolved_url, "vj_packages/demo-pkg") == 0 &&
           leaf_entry != nullptr && leaf_entry->version.major == 1 &&
           leaf_entry->version.minor == 0 && leaf_entry->version.patch == 1 &&
           leaf_entry->dependency_count == 0 &&
           strcmp(leaf_entry->resolved_url, "vj_packages/leaf-pkg") == 0;
}

static bool package_manifest_has_version(Arena* arena, const char* path, uint32_t major,
                                         uint32_t minor, uint32_t patch) {
    if (arena == nullptr || path == nullptr) {
        return false;
    }
    VJPackage const* package = package_load_manifest(arena, path).value;
    return package != nullptr && package->version.major == major &&
           package->version.minor == minor && package->version.patch == patch;
}

static bool run_vjpm_cli_in_dir_with_registry(const char* project_dir, const char* args,
                                              const char* registry_url, char* stdout_path,
                                              size_t stdout_path_size);

static int verify_add_dependency_install(const char* temp_dir, const char* package_name,
                                         bool dev_dependency, uint32_t major, uint32_t minor,
                                         uint32_t patch) {
    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    Arena arena;
    arena_init(&arena, 8192);
    VJPackage const* project = package_load_manifest(&arena, manifest_path).value;
    ASSERT_NOT_NULL(project);
    ASSERT_EQ(project->dependency_count, dev_dependency ? 0U : 1U);
    ASSERT_EQ(project->dev_dependency_count, dev_dependency ? 1U : 0U);
    VJDependency const* dependency =
        dev_dependency ? &project->dev_dependencies[0] : &project->dependencies[0];
    ASSERT_EQ(dependency->name_length, strlen(package_name));
    ASSERT(strncmp(dependency->name, package_name, dependency->name_length) == 0);

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/%s/vj.json", temp_dir, package_name);
    ASSERT(file_exists(installed_manifest_path));
    VJPackage const* installed_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(installed_pkg);
    ASSERT_EQ(installed_pkg->version.major, major);
    ASSERT_EQ(installed_pkg->version.minor, minor);
    ASSERT_EQ(installed_pkg->version.patch, patch);
    arena_destroy_contents(&arena);
    return 0;
}

static int run_add_dependency_cli_case(const char* package_name, const char* version,
                                       const char* command, const char* expected_message,
                                       bool dev_dependency, uint32_t major, uint32_t minor,
                                       uint32_t patch) {
    char const* temp_dir = create_temp_dir();
    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, package_name, version);

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);
    create_vj_json(temp_dir,
                   "{\n"
                   "  \"name\": \"test\",\n"
                   "  \"version\": \"1.0.0\"\n"
                   "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, command, registry_url, stdout_path,
                                             sizeof(stdout_path)));
    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, expected_message) != nullptr);
    ASSERT(strstr(stdout_text, "Installing dependencies...") != nullptr);

    ASSERT(verify_add_dependency_install(temp_dir, package_name, dev_dependency, major, minor,
                                         patch) == 0);

    remove_temp_dir(temp_dir);
    return 0;
}

static void create_registry_package_with_dependency(const char* registry_dir, const char* package_name,
                                                    const char* version, const char* dependency_name,
                                                    const char* dependency_constraint) {
    char package_dir[512];
    join_path(package_dir, sizeof(package_dir), registry_dir, package_name);
    MKDIR(package_dir);

    char manifest_path[512];
    join_path(manifest_path, sizeof(manifest_path), package_dir, "vj.json");

    FILE* f = fopen(manifest_path, "w");
    if (!f) {
        return;
    }

    fprintf(f,
            "{\n"
            "  \"name\": \"%s\",\n"
            "  \"version\": \"%s\",\n"
            "  \"description\": \"registry package %s\",\n"
            "  \"main\": \"src/main.vj\",\n"
            "  \"dependencies\": {\n"
            "    \"%s\": \"%s\"\n"
            "  }\n"
            "}\n",
            package_name, version, package_name, dependency_name, dependency_constraint);
    fclose(f);
}

static void create_staged_local_package(const char* project_dir, const char* package_name,
                                        const char* version) {
    char packages_dir[512];
    join_path(packages_dir, sizeof(packages_dir), project_dir, "vj_packages");
    MKDIR(packages_dir);

    char package_dir[512];
    join_path(package_dir, sizeof(package_dir), packages_dir, package_name);
    MKDIR(package_dir);

    char manifest_path[512];
    join_path(manifest_path, sizeof(manifest_path), package_dir, "vj.json");

    FILE* f = fopen(manifest_path, "w");
    if (!f) {
        return;
    }

    fprintf(f,
            "{\n"
            "  \"name\": \"%s\",\n"
            "  \"version\": \"%s\",\n"
            "  \"description\": \"staged local package %s\",\n"
            "  \"main\": \"src/main.vj\"\n"
            "}\n",
            package_name, version, package_name);
    fclose(f);
}

static int run_vjpm_cli_status_in_dir(const char* project_dir, const char* args, char* stdout_path,
                                      size_t stdout_path_size) {
    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root == nullptr) {
        return -1;
    }

    char vjpm_path[640];
#ifdef _WIN32
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm.exe", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s\\vjpm-init.stdout", project_dir);
#else
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s/vjpm-init.stdout", project_dir);
#endif
    std::vector<std::string> storage{vjpm_path};
    std::istringstream input(args ? args : "");
    for (std::string argument; input >> argument;) storage.push_back(argument);
    std::vector<char*> argv;
    argv.reserve(storage.size() + 1);
    for (std::string& argument : storage) argv.push_back(argument.data());
    argv.push_back(nullptr);
    return vj_test_run_process_in_directory(vjpm_path, argv.data(), project_dir, stdout_path,
                                            nullptr, false)
               ? 0
               : -1;
}

static bool run_vjpm_cli_in_dir(const char* project_dir, const char* args, char* stdout_path,
                                size_t stdout_path_size) {
    return run_vjpm_cli_status_in_dir(project_dir, args, stdout_path, stdout_path_size) == 0;
}

static int run_vjpm_cli_status_in_dir_with_registry(const char* project_dir, const char* args,
                                                    const char* registry_url,
                                                    char* stdout_path,
                                                    size_t stdout_path_size,
                                                    bool capture_errors = false,
                                                    unsigned cpu_seconds = 0) {
    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root == nullptr) {
        return -1;
    }

    char vjpm_path[640];
#ifdef _WIN32
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm.exe", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s\\vjpm-registry.stdout", project_dir);
#else
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s/vjpm-registry.stdout", project_dir);
#endif
    std::vector<std::string> storage;
#ifndef _WIN32
    if (cpu_seconds != 0) {
        storage = {"/bin/sh", "-c", "ulimit -t \"$1\" || exit; shift; exec \"$@\" 2>&1",
                   "sh", std::to_string(cpu_seconds)};
    } else if (capture_errors) {
        storage = {"/bin/sh", "-c", "exec \"$@\" 2>&1", "sh"};
    }
#else
    (void)capture_errors;
    (void)cpu_seconds;
#endif
    storage.emplace_back(vjpm_path);
    std::istringstream input(args ? args : "");
    for (std::string argument; input >> argument;) storage.push_back(argument);
    std::vector<char*> argv;
    argv.reserve(storage.size() + 1);
    for (std::string& argument : storage) argv.push_back(argument.data());
    argv.push_back(nullptr);
    return vj_test_run_process_in_directory(argv.front(), argv.data(), project_dir, stdout_path,
                                            registry_url, false)
               ? 0
               : -1;
}

static bool run_vjpm_cli_in_dir_with_registry(const char* project_dir, const char* args,
                                              const char* registry_url, char* stdout_path,
                                              size_t stdout_path_size) {
    return run_vjpm_cli_status_in_dir_with_registry(project_dir, args, registry_url, stdout_path,
                                                    stdout_path_size) == 0;
}

static int run_vjpm_cli_status_in_dir_with_registry_min_env(const char* project_dir,
                                                            const char* args,
                                                            const char* registry_url,
                                                            char* stdout_path,
                                                            size_t stdout_path_size) {
    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root == nullptr) {
        return -1;
    }

    char vjpm_path[640];
#ifdef _WIN32
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm.exe", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s\\vjpm-clean-env.stdout", project_dir);
#else
    snprintf(vjpm_path, sizeof(vjpm_path), "%s/bin/vjpm", artifact_root);
    snprintf(stdout_path, stdout_path_size, "%s/vjpm-clean-env.stdout", project_dir);
#endif
    std::vector<std::string> storage{vjpm_path};
    std::istringstream input(args ? args : "");
    for (std::string argument; input >> argument;) storage.push_back(argument);
    std::vector<char*> argv;
    argv.reserve(storage.size() + 1);
    for (std::string& argument : storage) argv.push_back(argument.data());
    argv.push_back(nullptr);
    return vj_test_run_process_in_directory(vjpm_path, argv.data(), project_dir, stdout_path,
                                            registry_url, true)
               ? 0
               : -1;
}

static bool run_vjpm_cli_in_dir_with_registry_min_env(const char* project_dir, const char* args,
                                                      const char* registry_url,
                                                      char* stdout_path,
                                                      size_t stdout_path_size) {
    return run_vjpm_cli_status_in_dir_with_registry_min_env(project_dir, args, registry_url,
                                                            stdout_path, stdout_path_size) == 0;
}

// Helper: Create config with proper defaults
static VJPackageManagerConfig make_config(const char* project_root) {
    VJPackageManagerConfig config = {
        .project_root = project_root,
        .packages_dir = "vj_packages",
        .global_dir = nullptr,
        .registries = nullptr,
        .registry_count = 0,
        .save_exact = false,
        .production = false,
        .frozen_lockfile = false
    };
    return config;
}

// ============================================================================
// Package Manager Creation Tests
// ============================================================================

TEST(pm_create_with_config) {
    Arena arena;
    arena_init(&arena, 4096);

    VJPackageManagerConfig const config = make_config(get_temp_base());

    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    
    pm_free(pm);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_create_null_config) {
    Arena arena;
    arena_init(&arena, 4096);
    
    VJPackageManager* pm = pm_create(&arena, nullptr).value;
    ASSERT_NOT_NULL(pm);
    
    pm_free(pm);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_create_result_classifies_failures) {
    VJPackageManagerCreateResult const invalid = pm_create(nullptr, nullptr);
    ASSERT(invalid.value == nullptr);
    ASSERT_EQ(invalid.error, VJPackageManagerCreateError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "arena is required");
    return 0;
}

// ============================================================================
// Init Command Tests
// ============================================================================

TEST(pm_init_creates_vj_json) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig const config = make_config(temp_dir);

    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageInitResult const initialized = pm_init(pm, false);  // non-interactive
    ASSERT_EQ(initialized.error, VJPackageInitError::NONE);
    ASSERT(initialized.message == nullptr);
    VJPackage const* pkg = initialized.value;
    ASSERT_NOT_NULL(pkg);
    
    // Check that vj.json was created
    char vj_json_path[512];
    snprintf(vj_json_path, sizeof(vj_json_path), "%s/vj.json", temp_dir);
    ASSERT(file_exists(vj_json_path));
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_init_default_values) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig const config = make_config(temp_dir);

    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageInitResult const initialized = pm_init(pm, false);
    ASSERT_EQ(initialized.error, VJPackageInitError::NONE);
    VJPackage const* pkg = initialized.value;
    ASSERT_NOT_NULL(pkg);
    
    // Default version should be 1.0.0
    ASSERT_EQ(pkg->version.major, 1);
    ASSERT_EQ(pkg->version.minor, 0);
    ASSERT_EQ(pkg->version.patch, 0);
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_init_result_classifies_failures) {
    VJPackageInitResult const invalid = pm_init(nullptr, false);
    ASSERT(invalid.value == nullptr);
    ASSERT_EQ(invalid.error, VJPackageInitError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 4096);
    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig config = make_config(temp_dir);
    config.project_root = "/path/that/does/not/exist/vj-init";

    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    VJPackageInitResult const failed = pm_init(pm, false);
    ASSERT(failed.value == nullptr);
    ASSERT_EQ(failed.error, VJPackageInitError::SAVE_FAILED);
    ASSERT_STR_EQ(failed.message, "manifest file could not be opened for writing");
    ASSERT_STR_EQ(pm_get_error(pm), failed.message);

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_init_cli_creates_manifest_with_defaults) {
    char const* temp_dir = create_temp_dir();

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "init -y", stdout_path, sizeof(stdout_path)));

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    ASSERT(file_exists(manifest_path));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Created vj.json") != nullptr);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* package = package_load_manifest(&arena, manifest_path).value;
    ASSERT_NOT_NULL(package);
    ASSERT_STR_EQ(package->name, "my-project");
    ASSERT_EQ(package->version.major, 1);
    ASSERT_EQ(package->version.minor, 0);
    ASSERT_EQ(package->version.patch, 0);
    ASSERT_NOT_NULL(package->license);
    ASSERT_STR_EQ(package->license, "MIT");
    ASSERT_NOT_NULL(package->main);
    ASSERT_STR_EQ(package->main, "src/main.vj");

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults) {
    char const* temp_dir = create_temp_dir();

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "init --yes", stdout_path, sizeof(stdout_path)));

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    ASSERT(file_exists(manifest_path));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Created vj.json") != nullptr);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* package = package_load_manifest(&arena, manifest_path).value;
    ASSERT_NOT_NULL(package);
    ASSERT_STR_EQ(package->name, "my-project");
    ASSERT_EQ(package->version.major, 1);
    ASSERT_EQ(package->version.minor, 0);
    ASSERT_EQ(package->version.patch, 0);
    ASSERT_NOT_NULL(package->license);
    ASSERT_STR_EQ(package->license, "MIT");
    ASSERT_NOT_NULL(package->main);
    ASSERT_STR_EQ(package->main, "src/main.vj");

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

// ============================================================================
// Dependency Management Tests
// ============================================================================

TEST(pm_add_dependency) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageAddResult const added = pm_add(pm, "test-pkg", "^1.0.0", false);
    bool const result = added.value;
    // This may fail without a real registry, but shouldn't crash
    (void)result;
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_add_dev_dependency) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageAddResult const added = pm_add(pm, "test-pkg", "^1.0.0", true);  // dev dependency
    bool const result = added.value;
    (void)result;
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_remove_dependency) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\",\"dependencies\":{\"lodash\":\"^4.0.0\"}}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageRemoveResult const removed = pm_remove(pm, "lodash");
    bool const result = removed.value;
    ASSERT(result);
    (void)result;
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_remove_result_classifies_failures) {
    VJPackageRemoveResult const invalid = pm_remove(nullptr, "demo-pkg");
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJPackageRemoveError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager and dependency name are required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageRemoveResult const missing = pm_remove(pm, "missing");
    ASSERT(!missing.value);
    ASSERT_EQ(missing.error, VJPackageRemoveError::NOT_FOUND);
    ASSERT_STR_EQ(missing.message, "Package not found in dependencies");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_update_result_classifies_failures) {
    VJPackageUpdateResult const invalid = pm_update(nullptr, nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJPackageUpdateError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageUpdateResult const missing = pm_update(pm, "missing");
    ASSERT(!missing.value);
    ASSERT_EQ(missing.error, VJPackageUpdateError::PACKAGE_NOT_FOUND);
    ASSERT_STR_EQ(missing.message, "Package not found in dependencies");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_publish_result_classifies_failures) {
    VJPackagePublishResult const invalid = pm_publish(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJPackagePublishError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackagePublishResult const unconfigured = pm_publish(pm);
    ASSERT(!unconfigured.value);
    ASSERT_EQ(unconfigured.error, VJPackagePublishError::REGISTRY_UNCONFIGURED);
    ASSERT_STR_EQ(unconfigured.message,
                  "Publish requires VJPM_REGISTRY=file://... until a shipped public registry exists");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(registry_publish_result_classifies_invalid_argument) {
    VJRegistryPublishResult const invalid = registry_publish_package(nullptr, nullptr, nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJRegistryPublishError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "registry, package, and package root are required");
    return 0;
}

TEST(pm_run_result_classifies_failures) {
    VJPackageRunResult const invalid = pm_run(nullptr, "build");
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.exit_code, -1);
    ASSERT_EQ(invalid.error, VJPackageRunError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager and script name are required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageRunResult const missing = pm_run(pm, "build");
    ASSERT(!missing.value);
    ASSERT_EQ(missing.exit_code, -1);
    ASSERT_EQ(missing.error, VJPackageRunError::SCRIPT_NOT_FOUND);
    ASSERT_STR_EQ(missing.message, "Requested script was not found in vj.json");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_outdated_result_classifies_failures) {
    VJPackageOutdatedResult const invalid = pm_outdated(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.outdated_count, 0);
    ASSERT_EQ(invalid.error, VJPackageOutdatedError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageOutdatedResult const missing = pm_outdated(pm);
    ASSERT(!missing.value);
    ASSERT_EQ(missing.error, VJPackageOutdatedError::MANIFEST_LOAD_FAILED);
    ASSERT_STR_EQ(missing.message, "manifest file was not found");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_audit_result_classifies_failures) {
    VJPackageAuditResult const invalid = pm_audit(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.vulnerability_count, 0);
    ASSERT_EQ(invalid.error, VJPackageAuditError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageAuditResult const missing = pm_audit(pm);
    ASSERT(!missing.value);
    ASSERT_EQ(missing.error, VJPackageAuditError::MANIFEST_LOAD_FAILED);
    ASSERT_STR_EQ(missing.message, "manifest file was not found");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

// ============================================================================
// List Command Tests
// ============================================================================

TEST(pm_list_empty) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    
    // List with no dependencies should not crash
    pm_list(pm);
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_list_with_deps) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\",\"dependencies\":{\"lodash\":\"^4.0.0\",\"axios\":\"^1.0.0\"}}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    
    pm_list(pm);
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_list_result_classifies_failures) {
    VJPackageListResult const invalid = pm_list(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.packages_listed, 0);
    ASSERT_EQ(invalid.error, VJPackageListError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageListResult const missing = pm_list(pm);
    ASSERT(!missing.value);
    ASSERT_EQ(missing.error, VJPackageListError::MANIFEST_LOAD_FAILED);
    ASSERT_STR_EQ(missing.message, "manifest file was not found");

    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");
    VJPackageListResult const empty = pm_list(pm);
    ASSERT(empty.value);
    ASSERT_EQ(empty.packages_listed, 0);
    ASSERT_EQ(empty.error, VJPackageListError::NONE);
    ASSERT(empty.message == nullptr);

    char packages_dir[512];
    join_path(packages_dir, sizeof(packages_dir), temp_dir, "vj_packages");
    ASSERT_EQ(MKDIR(packages_dir), 0);
    char installed_dir[512];
    join_path(installed_dir, sizeof(installed_dir), packages_dir, "demo-pkg");
    ASSERT_EQ(MKDIR(installed_dir), 0);
    char manifest_path[512];
    join_path(manifest_path, sizeof(manifest_path), installed_dir, "vj.json");
    write_text_file(manifest_path,
                    "{\"name\":\"demo-pkg\",\"version\":\"1.2.3\","
                    "\"main\":\"src/main.vj\"}");

    VJPackageListResult const listed = pm_list(pm);
    ASSERT(listed.value);
    ASSERT_EQ(listed.packages_listed, 1);
    ASSERT_EQ(listed.error, VJPackageListError::NONE);
    ASSERT(listed.message == nullptr);

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

// ============================================================================
// Install Command Tests
// ============================================================================

TEST(pm_install_no_deps) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageInstallResult const installed = pm_install(pm);
    bool const result = installed.value;
    ASSERT(result);  // Should succeed with no dependencies
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_install_creates_lock) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    
    VJPackageInstallResult const installed = pm_install(pm);
    ASSERT(installed.value);
    
    // Lock file should be created after install
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_creates_lock_and_packages_dir) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Installing dependencies...") != nullptr);
    ASSERT(strstr(stdout_text, "Installed 0 packages.") != nullptr);

    char packages_path[512];
    snprintf(packages_path, sizeof(packages_path), "%s/vj_packages", temp_dir);
    ASSERT(file_exists(packages_path));

    char cache_path[512];
    snprintf(cache_path, sizeof(cache_path), "%s/vj_packages/.cache", temp_dir);
    ASSERT(file_exists(cache_path));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));

    char lock_text[512];
    ASSERT(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    ASSERT(strstr(lock_text, "# VJ Language Lock File (vj.lock)") != nullptr);
    ASSERT(strstr(lock_text, "lockfile_version: 1") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_alias_creates_lock) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"test\",\"version\":\"1.0.0\"}");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "i", stdout_path, sizeof(stdout_path)));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_first_install_records_expected_lockfile_state) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    char const* temp_dir = fixture.temp_dir;

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", fixture.registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));

    Arena arena;
    arena_init(&arena, 8192);

    ASSERT(lockfile_records_demo_leaf_graph(lock_path, &arena));

    char lock_text[1024];
    ASSERT(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    ASSERT(strstr(lock_text, "name = \"demo-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "version = \"1.2.3\"") != nullptr);
    ASSERT(strstr(lock_text, "source = \"vj_packages/demo-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "dependencies = [\"leaf-pkg\"]") != nullptr);
    ASSERT(strstr(lock_text, "name = \"leaf-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "version = \"1.0.1\"") != nullptr);
    ASSERT(strstr(lock_text, "source = \"vj_packages/leaf-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "dependencies = []") != nullptr);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_records_and_restores_transitive_chain) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_registry_package_with_dependency(fixture.registry_dir, "leaf-pkg", "1.0.1",
                                            "core-pkg", "2.0.0");
    create_registry_package(fixture.registry_dir, "core-pkg", "2.0.0");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    auto const lock_path = root / "vj.lock";
    Arena arena;
    arena_init(&arena, 8192);
    VJLockFile* lockfile = lockfile_load(&arena, lock_path.string().c_str()).value;
    ASSERT_NOT_NULL(lockfile);
    ASSERT_EQ(lockfile->entry_count, 3U);
    VJLockEntry const* demo = lockfile_get_entry(lockfile, "demo-pkg", 8).value;
    VJLockEntry const* leaf = lockfile_get_entry(lockfile, "leaf-pkg", 8).value;
    VJLockEntry const* core = lockfile_get_entry(lockfile, "core-pkg", 8).value;
    ASSERT_NOT_NULL(demo);
    ASSERT_NOT_NULL(leaf);
    ASSERT_NOT_NULL(core);
    ASSERT_EQ(demo->dependency_count, 1U);
    ASSERT_STR_EQ(demo->dependencies[0], "leaf-pkg");
    ASSERT_EQ(leaf->dependency_count, 1U);
    ASSERT_STR_EQ(leaf->dependencies[0], "core-pkg");
    ASSERT_EQ(core->dependency_count, 0U);
    ASSERT_EQ(core->version.major, 2U);

    auto const packages_dir = root / "vj_packages";
    ASSERT(file_exists((packages_dir / "core-pkg/vj.json").string().c_str()));
    char lock_before[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_before, sizeof(lock_before)));
    remove_temp_dir(packages_dir.string().c_str());
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install --frozen",
                                             fixture.registry_url, stdout_path, sizeof(stdout_path)));
    ASSERT(package_manifest_has_version(&arena, (packages_dir / "core-pkg/vj.json").string().c_str(),
                                        2, 0, 0));
    char lock_after[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(fixture.temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_locks_shared_dependency_once) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_registry_package_with_dependency(fixture.registry_dir, "other-pkg", "2.0.0",
                                            "leaf-pkg", "^1.0.0");
    create_vj_json(fixture.temp_dir,
                   R"({"name":"test","version":"1.0.0","dependencies":{"demo-pkg":"1.2.3","other-pkg":"2.0.0"}})");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    Arena arena;
    arena_init(&arena, 8192);
    VJLockFile* lockfile = lockfile_load(&arena, (root / "vj.lock").string().c_str()).value;
    ASSERT_NOT_NULL(lockfile);
    ASSERT_EQ(lockfile->entry_count, 3U);
    for (const char* name : {"demo-pkg", "other-pkg"}) {
        VJLockEntry const* parent = lockfile_get_entry(lockfile, name, strlen(name)).value;
        ASSERT_NOT_NULL(parent);
        ASSERT_EQ(parent->dependency_count, 1U);
        ASSERT_STR_EQ(parent->dependencies[0], "leaf-pkg");
    }
    ASSERT(package_manifest_has_version(&arena, (root / "vj_packages/leaf-pkg/vj.json").string().c_str(),
                                        1, 0, 1));

    remove_temp_dir(fixture.temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_rejects_incompatible_shared_dependency) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_staged_local_package(fixture.temp_dir, "leaf-pkg", "1.0.1");
    create_registry_package(fixture.registry_dir, "leaf-pkg", "2.0.0");
    create_registry_package_with_dependency(fixture.registry_dir, "other-pkg", "2.0.0",
                                            "leaf-pkg", "2.0.0");
    create_vj_json(fixture.temp_dir,
                   R"({"name":"test","version":"1.0.0","dependencies":{"demo-pkg":"1.2.3","other-pkg":"2.0.0"}})");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                                    stdout_path, sizeof(stdout_path), true) != 0);
    char output[2048];
    ASSERT(read_text_file(stdout_path, output, sizeof(output)));
    ASSERT(strstr(output, "Dependency version conflict: other-pkg -> leaf-pkg") != nullptr);
    auto const root = std::filesystem::path(fixture.temp_dir);
    ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    Arena arena;
    arena_init(&arena, 8192);
    ASSERT(package_manifest_has_version(&arena, (root / "vj_packages/leaf-pkg/vj.json").string().c_str(),
                                        1, 0, 1));

    remove_temp_dir(fixture.temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_reports_missing_root_with_many_candidates) {
    char const* temp_dir = create_temp_dir();
    auto const root = std::filesystem::path(temp_dir);
    auto const registry_dir = (root / "registry").string();
    ASSERT(MKDIR(registry_dir.c_str()) == 0);
    auto const registry_url = "file://" + registry_dir;

    std::string manifest = R"({"name":"test","version":"1.0.0","dependencies":{)";
    for (unsigned i = 0; i < 30; ++i) {
        auto const name = "candidate-" + std::to_string(i);
        create_staged_local_package(temp_dir, name.c_str(), "1.1.0");
        create_registry_package(registry_dir.c_str(), name.c_str(), "1.2.0");
        manifest += '"' + name + "\":\"^1.0.0\",";
    }
    manifest += R"("zz-missing":"^1.0.0"}})";
    create_vj_json(temp_dir, manifest.c_str());

    char stdout_path[512];
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(temp_dir, "install", registry_url.c_str(),
                                                    stdout_path, sizeof(stdout_path), true, 5) != 0);
    char output[1024];
    ASSERT(read_text_file(stdout_path, output, sizeof(output)));
    ASSERT(strstr(output, "Package not found in staged local packages or configured registries: "
                          "zz-missing") != nullptr);
    ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_selects_version_satisfying_both_branches) {
    const char* manifests[] = {
        R"({"name":"test","version":"1.0.0","dependencies":{"demo-pkg":"1.2.3","other-pkg":"2.0.0"}})",
        R"({"name":"test","version":"1.0.0","dependencies":{"other-pkg":"2.0.0","demo-pkg":"1.2.3"}})",
    };
    for (const char* manifest : manifests) {
        DependencyRegistryFixture fixture{};
        ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
        create_staged_local_package(fixture.temp_dir, "leaf-pkg", "1.0.0");
        create_registry_package(fixture.registry_dir, "leaf-pkg", "1.1.0");
        create_registry_package_with_dependency(fixture.registry_dir, "demo-pkg", "1.2.3",
                                                "leaf-pkg", "^1.0.0");
        create_registry_package_with_dependency(fixture.registry_dir, "other-pkg", "2.0.0",
                                                "leaf-pkg", "1.1.0");
        create_vj_json(fixture.temp_dir, manifest);

        char stdout_path[512];
        ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                                stdout_path, sizeof(stdout_path)));
        auto const root = std::filesystem::path(fixture.temp_dir);
        Arena arena;
        arena_init(&arena, 8192);
        ASSERT(package_manifest_has_version(&arena, (root / "vj_packages/leaf-pkg/vj.json").string().c_str(),
                                            1, 1, 0));
        VJLockFile* const lockfile = lockfile_load(&arena, (root / "vj.lock").string().c_str()).value;
        ASSERT_NOT_NULL(lockfile);
        VJLockEntry const* leaf = lockfile_get_entry(lockfile, "leaf-pkg", 8).value;
        ASSERT_NOT_NULL(leaf);
        ASSERT_EQ(leaf->version.minor, 1U);

        arena_destroy_contents(&arena);
        remove_temp_dir(fixture.temp_dir);
    }
    return 0;
}

TEST(vjpm_install_cli_resolves_runtime_children_of_dev_dependencies) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_vj_json(fixture.temp_dir,
                   R"({"name":"test","version":"1.0.0","devDependencies":{"demo-pkg":"1.2.3"}})");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    Arena arena;
    arena_init(&arena, 8192);
    ASSERT(package_manifest_has_version(&arena, (root / "vj_packages/leaf-pkg/vj.json").string().c_str(),
                                        1, 0, 1));
    ASSERT(lockfile_records_demo_leaf_graph((root / "vj.lock").string().c_str(), &arena));

    remove_temp_dir(fixture.temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_rejects_unavailable_frozen_transitive_dependency) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_registry_package_with_dependency(fixture.registry_dir, "leaf-pkg", "1.0.1",
                                            "core-pkg", "2.0.0");
    create_registry_package(fixture.registry_dir, "core-pkg", "2.0.0");
    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    auto const packages_dir = root / "vj_packages";
    create_staged_local_package(fixture.temp_dir, "leaf-pkg", "1.0.0");
    remove_temp_dir((packages_dir / "core-pkg").string().c_str());
    remove_temp_dir((packages_dir / ".cache/core-pkg").string().c_str());
    remove_temp_dir((std::filesystem::path(fixture.registry_dir) / "core-pkg").string().c_str());
    auto const lock_path = root / "vj.lock";
    char lock_before[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_before, sizeof(lock_before)));
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install --frozen",
                                                    fixture.registry_url, stdout_path,
                                                    sizeof(stdout_path)) != 0);
    char lock_after[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);
    Arena arena;
    arena_init(&arena, 8192);
    ASSERT(package_manifest_has_version(&arena, (packages_dir / "leaf-pkg/vj.json").string().c_str(),
                                        1, 0, 0));
    arena_destroy_contents(&arena);

    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_cli_rejects_same_version_with_changed_locked_edges) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                            stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    auto const lock_path = root / "vj.lock";
    char lock_before[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_before, sizeof(lock_before)));
    create_staged_local_package(fixture.temp_dir, "demo-pkg", "1.2.3");
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install --frozen",
                                                    fixture.registry_url, stdout_path,
                                                    sizeof(stdout_path)) != 0);
    char lock_after[2048];
    ASSERT(read_text_file(lock_path.string().c_str(), lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_cli_reports_dependency_cycle) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_registry_package_with_dependency(fixture.registry_dir, "leaf-pkg", "1.0.1",
                                            "demo-pkg", "1.2.3");
    char stdout_path[512];
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                                    stdout_path, sizeof(stdout_path), true) != 0);
    char output[2048];
    ASSERT(read_text_file(stdout_path, output, sizeof(output)));
    ASSERT(strstr(output, "Dependency cycle: demo-pkg -> leaf-pkg -> demo-pkg") != nullptr);
    ASSERT(!file_exists((std::filesystem::path(fixture.temp_dir) / "vj.lock").string().c_str()));

    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_cli_reinstalls_locked_version_from_vj_lock) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.0.0");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char lock_before[1024];
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path), "%s/vj_packages/demo-pkg/vj.json",
             temp_dir);
    ASSERT(file_exists(installed_manifest_path));

    write_text_file(installed_manifest_path,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"9.9.9\",\n"
                    "  \"description\": \"mutated install\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install --frozen", registry_url,
                                             stdout_path, sizeof(stdout_path)));

    char lock_after[1024];
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* locked_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(locked_pkg);
    ASSERT_EQ(locked_pkg->version.major, 1);
    ASSERT_EQ(locked_pkg->version.minor, 0);
    ASSERT_EQ(locked_pkg->version.patch, 0);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "*"));
    char const* temp_dir = fixture.temp_dir;

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", fixture.registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char lock_before[1024];
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    char installed_demo_manifest_path[512];
    snprintf(installed_demo_manifest_path, sizeof(installed_demo_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(file_exists(installed_demo_manifest_path));
    write_text_file(installed_demo_manifest_path,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"9.9.9\",\n"
                    "  \"description\": \"mutated install\",\n"
                    "  \"main\": \"src/main.vj\",\n"
                    "  \"dependencies\": {\n"
                    "    \"leaf-pkg\": \"9.9.9\"\n"
                    "  }\n"
                    "}\n");

    create_registry_package(fixture.registry_dir, "leaf-pkg", "2.0.0");
    create_registry_package_with_dependency(fixture.registry_dir, "demo-pkg", "1.2.3", "leaf-pkg",
                                            "2.0.0");

    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", fixture.registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char lock_after[1024];
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    Arena arena;
    arena_init(&arena, 8192);

    ASSERT(lockfile_records_demo_leaf_graph(lock_path, &arena));

    char installed_leaf_manifest_path[512];
    snprintf(installed_leaf_manifest_path, sizeof(installed_leaf_manifest_path),
             "%s/vj_packages/leaf-pkg/vj.json", temp_dir);
    ASSERT(package_manifest_has_version(&arena, installed_demo_manifest_path, 1, 2, 3));
    ASSERT(package_manifest_has_version(&arena, installed_leaf_manifest_path, 1, 0, 1));

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_cli_rejects_missing_locked_version_without_upgrading) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "*"));
    auto const root = std::filesystem::path(fixture.temp_dir);
    char output[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             output, sizeof(output)));
    auto const lock = (root / "vj.lock").string();
    char before[4096];
    ASSERT(read_text_file(lock.c_str(), before, sizeof(before)));
    remove_temp_dir((root / "vj_packages").string().c_str());
    create_registry_package(fixture.registry_dir, "demo-pkg", "2.0.0");

    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install",
                                                    fixture.registry_url, output, sizeof(output),
                                                    true) != 0);
#ifndef _WIN32
    char diagnostic[1024];
    ASSERT(read_text_file(output, diagnostic, sizeof(diagnostic)));
    ASSERT(strstr(diagnostic, "Locked dependency version is unavailable: demo-pkg") != nullptr);
#endif
    char after[4096];
    ASSERT(read_text_file(lock.c_str(), after, sizeof(after)));
    ASSERT_STR_EQ(before, after);
    ASSERT(!file_exists((root / "vj_packages/demo-pkg").string().c_str()));
    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_cli_replaces_missing_lock_version_excluded_by_new_branch) {
    for (bool broad_first : {true, false}) {
        DependencyRegistryFixture fixture{};
        ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
        const char* broad = broad_first ? "alpha-pkg" : "zulu-pkg";
        const char* exact = broad_first ? "zulu-pkg" : "alpha-pkg";
        create_registry_package_with_dependency(fixture.registry_dir, broad, "1.0.0",
                                                "leaf-pkg", "^1.0.0");
        create_registry_package(fixture.registry_dir, "leaf-pkg", "1.0.0");
        auto const initial = std::string(R"({"name":"test","version":"1.0.0","dependencies":{")") +
                             broad + R"(":"1.0.0"}})";
        create_vj_json(fixture.temp_dir, initial.c_str());
        char output[512];
        ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                                output, sizeof(output)));
        auto const root = std::filesystem::path(fixture.temp_dir);
        auto const packages = root / "vj_packages";
        remove_temp_dir(packages.string().c_str());
        create_registry_package_with_dependency(fixture.registry_dir, exact, "1.0.0",
                                                "leaf-pkg", "1.1.0");
        create_registry_package(fixture.registry_dir, "leaf-pkg", "1.1.0");
        create_vj_json(fixture.temp_dir,
                       R"({"name":"test","version":"1.0.0","dependencies":{"alpha-pkg":"1.0.0","zulu-pkg":"1.0.0"}})");

        ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                                output, sizeof(output)));
        Arena arena;
        arena_init(&arena, 8192);
        ASSERT(package_manifest_has_version(&arena, (packages / "leaf-pkg/vj.json").string().c_str(),
                                            1, 1, 0));
        auto const lockfile = lockfile_load(&arena, (root / "vj.lock").string().c_str());
        ASSERT_NOT_NULL(lockfile.value);
        auto const leaf = lockfile_get_entry(lockfile.value, "leaf-pkg", 8);
        ASSERT_NOT_NULL(leaf.value);
        ASSERT_EQ(leaf.value->version.minor, 1U);
        arena_destroy_contents(&arena);
        remove_temp_dir(fixture.temp_dir);
    }
    return 0;
}

TEST(vjpm_install_cli_honors_registry_env_for_focused_validation) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.2.3");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"1.2.3\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(file_exists(installed_manifest_path));

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* installed_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(installed_pkg);
    ASSERT_EQ(installed_pkg->version.major, 1);
    ASSERT_EQ(installed_pkg->version.minor, 2);
    ASSERT_EQ(installed_pkg->version.patch, 3);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.2.3");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(file_exists(installed_manifest_path));

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* installed_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(installed_pkg);
    ASSERT_EQ(installed_pkg->version.major, 1);
    ASSERT_EQ(installed_pkg->version.minor, 2);
    ASSERT_EQ(installed_pkg->version.patch, 3);

    create_registry_package(registry_dir, "demo-pkg", "1.2.4");

    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "update demo-pkg", registry_url,
                                             stdout_path, sizeof(stdout_path)));

    VJPackage const* updated_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(updated_pkg);
    ASSERT_EQ(updated_pkg->version.major, 1);
    ASSERT_EQ(updated_pkg->version.minor, 2);
    ASSERT_EQ(updated_pkg->version.patch, 4);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

static int verify_published_package_install(const char* temp_dir, const char* registry_url,
                                            char* stdout_path, size_t stdout_path_size) {
    char consumer_dir[512];
    join_path(consumer_dir, sizeof(consumer_dir), temp_dir, "consumer");
    MKDIR(consumer_dir);
    create_vj_json(
        consumer_dir,
        "{\n"
        "  \"name\": \"consumer\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"1.2.3\"\n"
        "  }\n"
        "}\n");
    ASSERT(run_vjpm_cli_in_dir_with_registry(consumer_dir, "install", registry_url, stdout_path,
                                             stdout_path_size));
    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", consumer_dir);
    ASSERT(file_exists(installed_manifest_path));
    char installed_main_path[512];
    snprintf(installed_main_path, sizeof(installed_main_path),
             "%s/vj_packages/demo-pkg/src/main.vj", consumer_dir);
    ASSERT(file_exists(installed_main_path));
    Arena arena;
    arena_init(&arena, 8192);
    VJPackage const* installed_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(installed_pkg);
    ASSERT_EQ(installed_pkg->version.major, 1);
    ASSERT_EQ(installed_pkg->version.minor, 2);
    ASSERT_EQ(installed_pkg->version.patch, 3);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_publish_and_install_cli_roundtrip_via_file_registry_on_clean_projects) {
    char const* temp_dir = create_temp_dir();

    char producer_dir[512];
    join_path(producer_dir, sizeof(producer_dir), temp_dir, "producer");
    MKDIR(producer_dir);

    char producer_src_dir[512];
    join_path(producer_src_dir, sizeof(producer_src_dir), producer_dir, "src");
    MKDIR(producer_src_dir);

    char producer_main_path[512];
    join_path(producer_main_path, sizeof(producer_main_path), producer_src_dir, "main.vj");
    write_text_file(producer_main_path, "func main() -> int {\n    return 0\n}\n");

    create_vj_json(
        producer_dir,
        "{\n"
        "  \"name\": \"demo-pkg\",\n"
        "  \"version\": \"1.2.3\",\n"
        "  \"description\": \"publish fixture\",\n"
        "  \"main\": \"src/main.vj\"\n"
        "}\n");

    char registry_dir[512];
    join_path(registry_dir, sizeof(registry_dir), temp_dir, "registry");
    MKDIR(registry_dir);

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(producer_dir, "publish", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char publish_stdout[1024];
    ASSERT(read_text_file(stdout_path, publish_stdout, sizeof(publish_stdout)));
    ASSERT(strstr(publish_stdout, "Publishing package...") != nullptr);
    ASSERT(strstr(publish_stdout, "Published demo-pkg@1.2.3") != nullptr);

    char published_manifest_path[512];
    snprintf(published_manifest_path, sizeof(published_manifest_path), "%s/demo-pkg/vj.json",
             registry_dir);
    ASSERT(file_exists(published_manifest_path));

    char published_main_path[512];
    snprintf(published_main_path, sizeof(published_main_path), "%s/demo-pkg/src/main.vj",
             registry_dir);
    ASSERT(file_exists(published_main_path));

    ASSERT_EQ(verify_published_package_install(temp_dir, registry_url, stdout_path,
                                               sizeof(stdout_path)), 0);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)) != 0);

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(!file_exists(installed_manifest_path));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(!file_exists(lock_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_uses_staged_local_package_without_registry) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");
    create_staged_local_package(temp_dir, "demo-pkg", "1.2.3");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Installing dependencies...") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg@1.2.3") != nullptr);

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(file_exists(installed_manifest_path));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));

    char lock_text[1024];
    ASSERT(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    ASSERT(strstr(lock_text, "name = \"demo-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "source = \"vj_packages/demo-pkg\"") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_runs_lifecycle_scripts_from_project_root) {
    char const* temp_dir = create_temp_dir();

#ifdef _WIN32
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"scripts\": {\n"
        "    \"preinstall\": \"cmd /C \\\"echo preinstall> preinstall.marker\\\"\",\n"
        "    \"postinstall\": \"cmd /C \\\"echo postinstall> postinstall.marker\\\"\"\n"
        "  }\n"
        "}\n");
#else
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"scripts\": {\n"
        "    \"preinstall\": \"sh -c 'printf preinstall > preinstall.marker'\",\n"
        "    \"postinstall\": \"sh -c 'printf postinstall > postinstall.marker'\"\n"
        "  }\n"
        "}\n");
#endif

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char stdout_text[2048];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Running script 'preinstall'") != nullptr);
    ASSERT(strstr(stdout_text, "Running script 'postinstall'") != nullptr);

    char preinstall_marker_path[512];
    snprintf(preinstall_marker_path, sizeof(preinstall_marker_path), "%s/preinstall.marker",
             temp_dir);
    ASSERT(file_exists(preinstall_marker_path));

    char postinstall_marker_path[512];
    snprintf(postinstall_marker_path, sizeof(postinstall_marker_path), "%s/postinstall.marker",
             temp_dir);
    ASSERT(file_exists(postinstall_marker_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_production_omits_dev_dependencies) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.2.3");
    create_registry_package(registry_dir, "demo-dev-tool", "0.4.0");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"1.2.3\"\n"
        "  },\n"
        "  \"devDependencies\": {\n"
        "    \"demo-dev-tool\": \"0.4.0\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install --production", registry_url,
                                             stdout_path, sizeof(stdout_path)));

    char stdout_text[2048];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Installing dependencies...") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg@1.2.3") != nullptr);
    ASSERT(strstr(stdout_text, "demo-dev-tool") == nullptr);
    ASSERT(strstr(stdout_text, "Installed 1 packages.") != nullptr);

    char runtime_manifest_path[512];
    snprintf(runtime_manifest_path, sizeof(runtime_manifest_path), "%s/vj_packages/demo-pkg/vj.json",
             temp_dir);
    ASSERT(file_exists(runtime_manifest_path));

    char dev_manifest_path[512];
    snprintf(dev_manifest_path, sizeof(dev_manifest_path),
             "%s/vj_packages/demo-dev-tool/vj.json", temp_dir);
    ASSERT(!file_exists(dev_manifest_path));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(file_exists(lock_path));

    char lock_text[2048];
    ASSERT(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    ASSERT(strstr(lock_text, "name = \"demo-pkg\"") != nullptr);
    ASSERT(strstr(lock_text, "name = \"demo-dev-tool\"") == nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_run_cli_executes_named_script_from_project_root) {
    char const* temp_dir = create_temp_dir();

#ifdef _WIN32
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"scripts\": {\n"
        "    \"test\": \"cmd /C \\\"echo run-script-test > run.marker\\\"\"\n"
        "  }\n"
        "}\n");
#else
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"scripts\": {\n"
        "    \"test\": \"sh -c 'printf run-script-test > run.marker'\"\n"
        "  }\n"
        "}\n");
#endif

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "run test", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Running script 'test'") != nullptr);

    char marker_path[512];
    snprintf(marker_path, sizeof(marker_path), "%s/run.marker", temp_dir);
    ASSERT(file_exists(marker_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {}\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "outdated", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Checking for outdated packages...") != nullptr);
    ASSERT(strstr(stdout_text, "No dependencies to check.") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_audit_cli_reports_clean_audit_state_for_installed_package) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char package_dir[512];
    join_path(package_dir, sizeof(package_dir), temp_dir, "vj_packages");
    MKDIR(package_dir);

    char staged_package_dir[512];
    join_path(staged_package_dir, sizeof(staged_package_dir), package_dir, "demo-pkg");
    MKDIR(staged_package_dir);

    char manifest_path[512];
    join_path(manifest_path, sizeof(manifest_path), staged_package_dir, "vj.json");
    write_text_file(
        manifest_path,
        "{\n"
        "  \"name\": \"demo-pkg\",\n"
        "  \"version\": \"1.2.3\",\n"
        "  \"license\": \"MIT\",\n"
        "  \"description\": \"audit fixture\",\n"
        "  \"main\": \"src/main.vj\"\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "audit", stdout_path, sizeof(stdout_path)));

    char stdout_text[2048];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Auditing packages for security vulnerabilities...") != nullptr);
    ASSERT(strstr(stdout_text, "Scanned 1 package(s)") != nullptr);
    ASSERT(strstr(stdout_text, "✓ No known vulnerabilities found.") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_cache_clean_cli_cleans_project_cache_directory) {
    char const* temp_dir = create_temp_dir();

    char package_dir[512];
    join_path(package_dir, sizeof(package_dir), temp_dir, "vj_packages");
    MKDIR(package_dir);

    char cache_dir[512];
    join_path(cache_dir, sizeof(cache_dir), package_dir, ".cache");
    MKDIR(cache_dir);

    char cache_file[512];
    join_path(cache_file, sizeof(cache_file), cache_dir, "stale-cache-entry.bin");
    write_text_file(cache_file, "stale");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "cache clean", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Cleaning package cache...") != nullptr);
    ASSERT(strstr(stdout_text, "Found 1 cached package(s).") != nullptr);
    ASSERT(strstr(stdout_text, "✓ Cleaned 1 cached package(s).") != nullptr);
    ASSERT(strstr(stdout_text, "Cache cleaned successfully.") != nullptr);
    ASSERT(!file_exists(cache_file));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(pm_cache_clean_result_classifies_failures) {
    VJPackageCacheCleanResult const invalid = pm_cache_clean(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.removed_entries, 0);
    ASSERT_EQ(invalid.error, VJPackageCacheCleanError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");

    Arena arena;
    arena_init(&arena, 8192);
    char const* temp_dir = create_temp_dir();
    char packages_dir[512];
    join_path(packages_dir, sizeof(packages_dir), temp_dir, "vj_packages");

    VJPackageManagerConfig config = make_config(temp_dir);
    config.packages_dir = packages_dir;
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageCacheCleanResult const missing = pm_cache_clean(pm);
    ASSERT(missing.value);
    ASSERT_EQ(missing.removed_entries, 0);
    ASSERT_EQ(missing.error, VJPackageCacheCleanError::NONE);
    ASSERT(missing.message == nullptr);

    ASSERT_EQ(MKDIR(packages_dir), 0);
    char cache_path[512];
    join_path(cache_path, sizeof(cache_path), packages_dir, ".cache");
    write_text_file(cache_path, "not a directory");

    VJPackageCacheCleanResult const invalid_cache = pm_cache_clean(pm);
    ASSERT(!invalid_cache.value);
    ASSERT_EQ(invalid_cache.error, VJPackageCacheCleanError::CACHE_SCAN_FAILED);
    ASSERT_STR_EQ(invalid_cache.message, "package cache path is not a directory");

    ASSERT(std::remove(cache_path) == 0);
    ASSERT_EQ(MKDIR(cache_path), 0);
    char cache_entry[512];
    join_path(cache_entry, sizeof(cache_entry), cache_path, "entry.bin");
    write_text_file(cache_entry, "stale");

    VJPackageCacheCleanResult const cleaned = pm_cache_clean(pm);
    ASSERT(cleaned.value);
    ASSERT_EQ(cleaned.removed_entries, 1);
    ASSERT_EQ(cleaned.error, VJPackageCacheCleanError::NONE);
    ASSERT(cleaned.message == nullptr);
    ASSERT(!file_exists(cache_entry));

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_help_examples_match_manual_stage9_source_contract) {
    char const* temp_dir = create_temp_dir();

    char stdout_text[16384];
    ASSERT(read_vjpm_help(temp_dir, stdout_text, sizeof(stdout_text)));
    const char* required[] = {
        "Add and install a dependency from staged vj_packages/ or VJPM_REGISTRY",
        "demo-pkg@1.2.3", "demo-dev-tool@0.4.0", "VJPM_REGISTRY=file:///tmp/vj-registry",
        "HTTPS installs require exact versions and a matching VJ release and target.",
        "Install legacy staged packages or resolve a v1 workspace",
        "Unsupported VJPM_REGISTRY schemes fail closed. HTTPS redirects stay within",
        "VJPM_ARTIFACT_ORIGIN and frozen installs replay each locked registry artifact URL.",
        "Public publication and discovery surfaces still not shipped at Stage 9:",
        "publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,",
        "not a shipped default-onboarding or public package-distribution command.",
        "Shipped VJ-owned public registry endpoint: UNASSIGNED",
        "Shipped VJ-owned public registry environment: UNASSIGNED",
    };
    ASSERT(assert_contains_all(stdout_text, required, sizeof(required) / sizeof(required[0])) == 0);
    ASSERT(strstr(stdout_text, "Shipped VJ-owned public registry endpoint: UNASSIGNED") < strstr(stdout_text, "Shipped VJ-owned public registry environment: UNASSIGNED"));
    const char* lifecycle[] = {
        "These `UNASSIGNED` VJ-owned public registry placeholders are reserved only for a future",
        "VJ-owned public registry lane; an npm-style first-GA package-distribution lane does not",
        "fulfill or rewrite them.", "Stage 9 stdlib package API SemVer contract:",
        "Compatibility is measured at the exported package API boundary: public package names,",
        "exported functions/types, required package entrypoints, and documented observable behavior.",
        "MAJOR: breaking that public API boundary in a published stdlib package.",
        "MINOR: backward-compatible exported API additions.",
        "PATCH: compatible behavior, fix, or documentation updates that preserve the exported API shape.",
        "vjpm is bundled with the VJ release for local package and workspace installation.",
        "Exact-version HTTPS registry installation requires an explicit registry and trusted artifact origin.",
        "Third-party publishing is not supported yet.",
        "Without a shipped public package-distribution lane, this package-manager lane remains a Beta/manual source contract,",
        "and it does not by itself close the GA distribution gate.",
        "Automatic lifecycle hooks are limited to the install path only: vjpm install, and",
        "vjpm add because it saves the manifest and then delegates to install.",
        "Other scripts run only when explicitly invoked with vjpm run <script>; remove/update/list/",
        "outdated/audit/cache clean do not auto-dispatch package scripts or extra lifecycle stages.",
        "Remove a dependency; does not run package scripts", "Update dependencies only; does not run package scripts",
        "List installed packages; read-only, no package scripts", "Check for outdated packages; no package scripts",
        "Check for security vulnerabilities; no package scripts", "Clean the package cache; no package scripts",
    };
    ASSERT(assert_contains_all(stdout_text, lifecycle, sizeof(lifecycle) / sizeof(lifecycle[0])) == 0);
    const char* forbidden[] = {"vjpm add lodash", "vjpm add -D jest"};
    ASSERT(assert_contains_none(stdout_text, forbidden, sizeof(forbidden) / sizeof(forbidden[0])) == 0);

    remove_temp_dir(temp_dir);
    return 0;
}

static int verify_cli_semver_help(const char* temp_dir, char* stdout_path, size_t stdout_path_size) {
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "help", stdout_path, stdout_path_size) == 0);
    char help_text[8192];
    ASSERT(read_text_file(stdout_path, help_text, sizeof(help_text)));
    ASSERT(strstr(help_text, "Usage: vjpm <command> [options]") != nullptr);
    ASSERT(strstr(help_text, "Stage 9 CLI flag/exit-code/behavior SemVer contract:") != nullptr);
    ASSERT(strstr(help_text, "Compatibility is measured at the shipped vjpm command boundary: documented command names,") != nullptr);
    ASSERT(strstr(help_text, "documented aliases and global flags, success-vs-error exit code class, and the documented") != nullptr);
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "-h", stdout_path, stdout_path_size) == 0);
    char short_help_text[8192];
    ASSERT(read_text_file(stdout_path, short_help_text, sizeof(short_help_text)));
    ASSERT(strstr(short_help_text, "Usage: vjpm <command> [options]") != nullptr);
    return 0;
}

static int verify_cli_semver_version(const char* temp_dir, char* stdout_path, size_t stdout_path_size) {
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "--version", stdout_path, stdout_path_size) == 0);
    char version_text[256];
    ASSERT(read_text_file(stdout_path, version_text, sizeof(version_text)));
    ASSERT_STR_EQ(version_text, "vjpm " VJ_RELEASE_TAG "\n");
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "-v", stdout_path, stdout_path_size) == 0);
    char short_version_text[256];
    ASSERT(read_text_file(stdout_path, short_version_text, sizeof(short_version_text)));
    ASSERT_STR_EQ(version_text, short_version_text);
    return 0;
}

static int verify_cli_semver_contract(const char* temp_dir) {
    char stdout_path[512];
    ASSERT(verify_cli_semver_help(temp_dir, stdout_path, sizeof(stdout_path)) == 0);
    ASSERT(verify_cli_semver_version(temp_dir, stdout_path, sizeof(stdout_path)) == 0);
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "unknown-command", stdout_path, sizeof(stdout_path)) != 0);
    return 0;
}

TEST(vjpm_cli_semver_contract_preserves_help_version_and_exit_code_behavior) {
    char const* temp_dir = create_temp_dir();
    ASSERT(verify_cli_semver_contract(temp_dir) == 0);
    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract) {
    char doc_text[65536];
    ASSERT(read_package_manager_doc(doc_text, sizeof(doc_text)));
    const char* required[] = {
        "At Stage 9, this is not a turnkey public-registry flow.",
        "Package-name examples below are illustrative only; they are not promises of a live public",
        "vjpm` itself remains a source/dev-install-only auxiliary tool at Stage 9; supported public",
        "release onboarding still starts from the unpacked release bundle `bin/vj` path, not from a",
        "VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install",
        "non-`file://` values are rejected by the shipped CLI; `https://...`, authenticated remote",
        "registries, and private-registry login/token flows are not a shipped Stage 9 contract yet.",
        "vjpm add demo-pkg@1.2.3", "vjpm add -D demo-dev-tool@0.4.0",
        "## Stage 9 Stdlib Package API SemVer Contract",
        "At Stage 9, stdlib package API compatibility is measured at the exported package boundary:",
        "- public package names", "- exported functions and exported types",
        "- required package entrypoints that downstream packages import or invoke",
        "- documented observable behavior that those exported APIs promise to callers",
        "- `MAJOR`: breaking change to the exported stdlib package API boundary above",
        "- `MINOR`: backward-compatible exported API addition",
        "- `PATCH`: compatible behavior fix, implementation fix, or documentation clarification that keeps",
        "Manifest/lockfile schema", "evolution and `vjpm` CLI behavior/versioning remain separate semver children",
        "Scripts run from the project root.", "Only `vjpm run <script>` executes arbitrary named scripts on demand.",
        "`preinstall` and `postinstall` are the currently shipped lifecycle hooks on `vjpm install`.",
        "`vjpm add` saves the manifest and then delegates to the same install path, so it also reuses this",
        "No other shipped `vjpm` command auto-dispatches package scripts:",
        "This command only rewrites dependency state; it does not auto-run package scripts or lifecycle hooks.",
        "This command only refreshes installed packages; it does not auto-run package scripts or extra lifecycle stages.",
        "This command is read-only; it does not auto-run package scripts or lifecycle hooks.",
        "This command only reports package state; it does not auto-run package scripts or lifecycle hooks.",
        "This command only reports audit results; it does not auto-run package scripts or lifecycle hooks.",
        "This maintenance command does not auto-run package scripts or lifecycle hooks.", "none of them",
        "adds npm-style lifecycle stages or implicit script execution beyond the install-path contract above.",
        "If you want a non-lifecycle script such as `test`, `build`, `start`, or `lint`, invoke it",
        "that means the package-manager lane remains Beta/manual only", "does not by itself close the GA distribution gate.",
        "At Stage 9, the shipped `vjpm` CLI does not support authenticated remote registries",
        "registry login/token recovery flows. `VJPM_REGISTRY` is limited to `file://...` local registry",
        "paths for focused validation, and non-`file://` values fail closed instead of attempting a remote",
        "registry handshake.",
    };
    ASSERT(assert_contains_all(doc_text, required, sizeof(required) / sizeof(required[0])) == 0);
    const char* forbidden[] = {"vjpm add lodash", "vjpm add -D jest", "\"lodash\":", "\"axios\":", "\"test-framework\":"};
    ASSERT(assert_contains_none(doc_text, forbidden, sizeof(forbidden) / sizeof(forbidden[0])) == 0);

    return 0;
}

static int verify_local_path_help_contract(const char* temp_dir) {
    char help_text[16384];
    ASSERT(read_vjpm_help(temp_dir, help_text, sizeof(help_text)));
    const char* required[] = {
        "Legacy unversioned manifests install from vj_packages/<name> or a configured",
        "Workspace install writes one root vj.lock and does not copy member packages.",
        "Workspace dependencies must point to listed members and match their package names.",
        "add, update, remove, list, and package scripts are not workspace commands.",
        "Standalone path dependencies and workspace registry dependencies are not supported.",
        "Standalone exact-version HTTPS dependencies install as source-free checked packages.",
        "Older development vjpm versions wrote v1 lock versions without prerelease/build",
        "the package sources available, review the regenerated lock, then run install --frozen.",
    };
    return assert_contains_all(help_text, required, sizeof(required) / sizeof(required[0]));
}

static int verify_local_path_doc_contract(void) {
    char doc_text[65536];
    ASSERT(read_package_manager_doc(doc_text, sizeof(doc_text)));
    const char* required[] = {
        "## Local package sources",
        "Legacy unversioned `vj.json` manifests install packages staged under `vj_packages/<name>`",
        "A schema-marked v1 workspace root supports `vjpm install` and `vjpm install --frozen`",
        "Each member declares a local dependency with `{ \"path\": \"relative/path\" }`.",
        "The root owns one `vj.lock` containing all members and their dependency edges.",
        "Installation validates the graph and does not copy workspace members into `vj_packages`.",
        "Workspace install is a local path workflow.",
        "Standalone manifest path dependencies, registry dependencies inside workspaces, and remote registry installs are not supported.",
        "## Refreshing older vjpm lock files",
        "Older development `vjpm` builds wrote lockfile version `1` without prerelease or build suffixes.",
        "Back up or remove `vj.lock`, run ordinary `vjpm install` while the declared package sources are available",
        "review the regenerated full versions and dependency graph, then run `vjpm install --frozen`.",
    };
    return assert_contains_all(doc_text, required, sizeof(required) / sizeof(required[0]));
}

TEST(vjpm_help_and_package_docs_define_local_path_source_behavior) {
    char const* temp_dir = create_temp_dir();
    ASSERT(verify_local_path_help_contract(temp_dir) == 0);
    ASSERT(verify_local_path_doc_contract() == 0);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_help_and_package_docs_define_remote_source_behavior) {
    char const* temp_dir = create_temp_dir();

    char help_text[8192];
    ASSERT(read_vjpm_help(temp_dir, help_text, sizeof(help_text)));
    ASSERT(strstr(help_text, "file:// local source or an explicit HTTPS registry origin") != nullptr);
    ASSERT(strstr(help_text, "Trusted HTTPS origin for registry artifact redirects") != nullptr);
    ASSERT(strstr(help_text, "HTTPS installs require exact versions and a matching VJ release and target.") != nullptr);
    ASSERT(strstr(help_text, "Unsupported VJPM_REGISTRY schemes fail closed") != nullptr);

    char doc_text[65536];
    ASSERT(read_package_manager_doc(doc_text, sizeof(doc_text)));
    ASSERT(strstr(doc_text, "## Stage 9 Remote Source Behavior") != nullptr);
    ASSERT(strstr(doc_text, "Treat `docs/project/RELEASE.md#stage-9-vjpm-remote-source-behavior` as the canonical owner") != nullptr);
    ASSERT(strstr(doc_text, "At Stage 9, the only shipped remote package source behavior is the focused") != nullptr);
    ASSERT(strstr(doc_text, "`VJPM_REGISTRY=file://...` environment hook for a local file-backed registry.") != nullptr);
    ASSERT(strstr(doc_text, "Non-`file://` registry URLs, including `https://...` and other network registry") != nullptr);
    ASSERT(strstr(doc_text, "rejected by the shipped CLI instead of attempting a remote fetch.") != nullptr);
    ASSERT(strstr(doc_text, "This child defines remote-source behavior only; private/authenticated registry") != nullptr);
    ASSERT(strstr(doc_text, "on the separate Stage 9 child for source/auth behavior.") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_help_and_package_docs_define_private_source_auth_expectations) {
    char const* temp_dir = create_temp_dir();

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "--help", stdout_path, sizeof(stdout_path)));

    char help_text[8192];
    ASSERT(read_text_file(stdout_path, help_text, sizeof(help_text)));
    ASSERT(strstr(help_text, "private/authenticated registry login, token, or credential recovery workflows") != nullptr);
    ASSERT(strstr(help_text, "No shipped auth input is wired into vjpm yet: login/token/credential workflows stay") != nullptr);
    ASSERT(strstr(help_text, "future work until the real CLI dispatches and verifies private registry auth.") != nullptr);

    char doc_path[512];
    ASSERT(getcwd(doc_path, sizeof(doc_path)) != nullptr);
    strncat(doc_path, "/docs/features/package-manager.md", sizeof(doc_path) - strlen(doc_path) - 1);

    char doc_text[65536];
    ASSERT(read_text_file(doc_path, doc_text, sizeof(doc_text)));
    ASSERT(strstr(doc_text, "## Stage 9 Private Source/Auth Expectations") != nullptr);
    ASSERT(strstr(doc_text, "Treat `docs/project/RELEASE.md#stage-9-vjpm-private-sourceauth-expectations` as the canonical owner") != nullptr);
    ASSERT(strstr(doc_text, "At Stage 9, private/authenticated package-source expectations are intentionally fail-closed:") != nullptr);
    ASSERT(strstr(doc_text, "The shipped `vjpm` CLI does not implement `login`, token bootstrap, credential prompts, or") != nullptr);
    ASSERT(strstr(doc_text, "private-registry session recovery as a supported workflow.") != nullptr);
    ASSERT(strstr(doc_text, "The low-level `VJRegistryConfig.auth_token` field in `include/vj/package.hpp` remains a future") != nullptr);
    ASSERT(strstr(doc_text, "implementation hook only; it is not proof of a shipped Stage 9 auth contract.") != nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_cli_rejects_non_file_registry_env) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    int const status = run_vjpm_cli_status_in_dir_with_registry(
        temp_dir, "install", "https://registry.example.invalid", stdout_path, sizeof(stdout_path));
    ASSERT(status != 0);

    char installed_manifest[512];
    snprintf(installed_manifest, sizeof(installed_manifest), "%s/vj_packages/demo-pkg/vj.json",
             temp_dir);
    ASSERT(!file_exists(installed_manifest));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_frozen_cli_requires_existing_lockfile) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "install --frozen", stdout_path,
                                      sizeof(stdout_path)) != 0);

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    ASSERT(!file_exists(lock_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.0.0");
    create_registry_package(registry_dir, "extra-pkg", "2.0.0");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char lock_before[1024];
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\",\n"
        "    \"extra-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    ASSERT(run_vjpm_cli_status_in_dir_with_registry(temp_dir, "install --frozen", registry_url,
                                                    stdout_path, sizeof(stdout_path)) != 0);

    char lock_after[1024];
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    char extra_manifest_path[512];
    snprintf(extra_manifest_path, sizeof(extra_manifest_path), "%s/vj_packages/extra-pkg/vj.json",
             temp_dir);
    ASSERT(!file_exists(extra_manifest_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_install_frozen_cli_rejects_removed_dependency) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    auto const lock_path = (root / "vj.lock").string();
    char lock_before[2048];
    ASSERT(read_text_file(lock_path.c_str(), lock_before, sizeof(lock_before)));

    create_vj_json(fixture.temp_dir, R"({"name":"test","version":"1.0.0"})");
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(fixture.temp_dir, "install --frozen",
                                                    fixture.registry_url, stdout_path,
                                                    sizeof(stdout_path), true) != 0);
    char output[1024];
    ASSERT(read_text_file(stdout_path, output, sizeof(output)));
    ASSERT(strstr(output, "Frozen install found an unused vj.lock entry: demo-pkg") != nullptr);
    char lock_after[2048];
    ASSERT(read_text_file(lock_path.c_str(), lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_frozen_production_cli_accepts_dev_entries_in_lock) {
    DependencyRegistryFixture fixture{};
    ASSERT(create_dependency_registry_fixture(&fixture, "1.2.3"));
    create_registry_package(fixture.registry_dir, "dev-pkg", "2.0.0");
    create_vj_json(fixture.temp_dir,
                   R"({"name":"test","version":"1.0.0","dependencies":{"demo-pkg":"1.2.3"},"devDependencies":{"dev-pkg":"2.0.0"}})");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install", fixture.registry_url,
                                             stdout_path, sizeof(stdout_path)));
    auto const root = std::filesystem::path(fixture.temp_dir);
    auto const packages = root / "vj_packages";
    ASSERT(file_exists((packages / "dev-pkg/vj.json").string().c_str()));
    remove_temp_dir(packages.string().c_str());

    ASSERT(run_vjpm_cli_in_dir_with_registry(fixture.temp_dir, "install --frozen --production",
                                             fixture.registry_url, stdout_path, sizeof(stdout_path)));
    ASSERT(file_exists((packages / "demo-pkg/vj.json").string().c_str()));
    ASSERT(!file_exists((packages / "dev-pkg/vj.json").string().c_str()));
    remove_temp_dir(fixture.temp_dir);
    return 0;
}

TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.0.0");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry_min_env(temp_dir, "install", registry_url,
                                                     stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Installed 1 packages.") != nullptr);

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char lock_before[1024];
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    ASSERT(run_vjpm_cli_in_dir_with_registry_min_env(temp_dir, "install --frozen", registry_url,
                                                     stdout_path, sizeof(stdout_path)));

    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Installed 1 packages.") != nullptr);

    char lock_after[1024];
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(lock_before, lock_after);

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    ASSERT(file_exists(manifest_path));

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_remove_cli_rewrites_manifest_dependencies) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "remove demo-pkg", stdout_path, sizeof(stdout_path)));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Removed demo-pkg") != nullptr);

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* project = package_load_manifest(&arena, manifest_path).value;
    ASSERT_NOT_NULL(project);
    ASSERT_EQ(project->dependency_count, 0);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "rm demo-pkg", stdout_path, sizeof(stdout_path)));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Removed demo-pkg") != nullptr);

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* project = package_load_manifest(&arena, manifest_path).value;
    ASSERT_NOT_NULL(project);
    ASSERT_EQ(project->dependency_count, 0);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency) {
    return run_add_dependency_cli_case("demo-pkg", "1.2.3", "add demo-pkg@1.2.3",
                                       "Added demo-pkg to dependencies", false, 1, 2, 3);
}

TEST(vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency) {
    return run_add_dependency_cli_case(
        "demo-dev-tool", "0.4.0", "add -D demo-dev-tool@0.4.0",
        "Added demo-dev-tool to devDependencies", true, 0, 4, 0);
}

TEST(vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency) {
    return run_add_dependency_cli_case(
        "demo-dev-tool", "0.4.0", "add --dev demo-dev-tool@0.4.0",
        "Added demo-dev-tool to devDependencies", true, 0, 4, 0);
}

TEST(vjpm_update_cli_reinstalls_specific_package_from_constraint) {
    char const* temp_dir = create_temp_dir();

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "1.0.0");

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "install", registry_url, stdout_path,
                                             sizeof(stdout_path)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path), "%s/vj_packages/demo-pkg/vj.json",
             temp_dir);
    ASSERT(file_exists(installed_manifest_path));

    write_text_file(installed_manifest_path,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"9.9.9\",\n"
                    "  \"description\": \"mutated install\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    ASSERT(run_vjpm_cli_in_dir_with_registry(temp_dir, "update demo-pkg", registry_url,
                                             stdout_path, sizeof(stdout_path)));

    char stdout_text[512];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "Updating package: demo-pkg") != nullptr);
    ASSERT(strstr(stdout_text, "Updated 1 package(s).") != nullptr);

    Arena arena;
    arena_init(&arena, 8192);

    VJPackage const* updated_pkg = package_load_manifest(&arena, installed_manifest_path).value;
    ASSERT_NOT_NULL(updated_pkg);
    ASSERT_EQ(updated_pkg->version.major, 1);
    ASSERT_EQ(updated_pkg->version.minor, 0);
    ASSERT_EQ(updated_pkg->version.patch, 0);

    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

static int update_without_registry_preserves_staged_package(const char* command) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir,
                   "{\n"
                   "  \"name\": \"test\",\n"
                   "  \"version\": \"1.0.0\",\n"
                   "  \"dependencies\": {\"demo-pkg\": \"*\"}\n"
                   "}\n");
    create_staged_local_package(temp_dir, "demo-pkg", "1.2.3");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char manifest_before[1024];
    char lock_before[1024];
    ASSERT(read_text_file(manifest_path, manifest_before, sizeof(manifest_before)));
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    ASSERT(!run_vjpm_cli_in_dir(temp_dir, command, stdout_path, sizeof(stdout_path)));
    char manifest_after[1024];
    char lock_after[1024];
    ASSERT(read_text_file(manifest_path, manifest_after, sizeof(manifest_after)));
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(manifest_before, manifest_after);
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_update_cli_preserves_staged_package_when_no_registry_candidate) {
    return update_without_registry_preserves_staged_package("update demo-pkg");
}

TEST(vjpm_update_all_cli_preserves_staged_package_when_no_registry_candidate) {
    return update_without_registry_preserves_staged_package("update");
}

TEST(vjpm_update_all_cli_preserves_graph_when_one_candidate_is_missing) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir,
                   "{\n"
                   "  \"name\": \"test\",\n"
                   "  \"version\": \"1.0.0\",\n"
                   "  \"dependencies\": {\"first-pkg\": \"*\", \"second-pkg\": \"*\"}\n"
                   "}\n");
    create_staged_local_package(temp_dir, "first-pkg", "1.0.0");
    create_staged_local_package(temp_dir, "second-pkg", "1.0.0");
    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "first-pkg", "2.0.0");
    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    char first_path[512];
    snprintf(first_path, sizeof(first_path), "%s/vj_packages/first-pkg/vj.json", temp_dir);
    char second_path[512];
    snprintf(second_path, sizeof(second_path), "%s/vj_packages/second-pkg/vj.json", temp_dir);
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char first_before[1024];
    char second_before[1024];
    char lock_before[2048];
    ASSERT(read_text_file(first_path, first_before, sizeof(first_before)));
    ASSERT(read_text_file(second_path, second_before, sizeof(second_before)));
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    ASSERT(!run_vjpm_cli_in_dir_with_registry(temp_dir, "update", registry_url, stdout_path,
                                              sizeof(stdout_path)));
    char first_after[1024];
    char second_after[1024];
    char lock_after[2048];
    ASSERT(read_text_file(first_path, first_after, sizeof(first_after)));
    ASSERT(read_text_file(second_path, second_after, sizeof(second_after)));
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(first_before, first_after);
    ASSERT_STR_EQ(second_before, second_after);
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_update_cli_rejects_frozen_before_replacing_package) {
    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir,
                   "{\n"
                   "  \"name\": \"test\",\n"
                   "  \"version\": \"1.0.0\",\n"
                   "  \"dependencies\": {\"demo-pkg\": \"*\"}\n"
                   "}\n");
    create_staged_local_package(temp_dir, "demo-pkg", "1.0.0");
    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);
    create_registry_package(registry_dir, "demo-pkg", "2.0.0");
    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    char manifest_before[1024];
    char lock_before[1024];
    ASSERT(read_text_file(manifest_path, manifest_before, sizeof(manifest_before)));
    ASSERT(read_text_file(lock_path, lock_before, sizeof(lock_before)));

    ASSERT(!run_vjpm_cli_in_dir_with_registry(temp_dir, "update demo-pkg --frozen", registry_url,
                                              stdout_path, sizeof(stdout_path)));
    char manifest_after[1024];
    char lock_after[1024];
    ASSERT(read_text_file(manifest_path, manifest_after, sizeof(manifest_after)));
    ASSERT(read_text_file(lock_path, lock_after, sizeof(lock_after)));
    ASSERT_STR_EQ(manifest_before, manifest_after);
    ASSERT_STR_EQ(lock_before, lock_after);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_list_cli_reports_installed_package_manifests) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");
    create_staged_local_package(temp_dir, "demo-pkg", "1.2.3");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    write_text_file(installed_manifest_path,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"4.5.6\",\n"
                    "  \"description\": \"mutated installed package\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    ASSERT(run_vjpm_cli_in_dir(temp_dir, "list", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "test@1.0.0") != nullptr);
    ASSERT(strstr(stdout_text, "Installed packages:") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg@4.5.6") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg: *") == nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

TEST(vjpm_list_cli_ls_alias_reports_installed_package_manifests) {
    char const* temp_dir = create_temp_dir();

    create_vj_json(
        temp_dir,
        "{\n"
        "  \"name\": \"test\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"dependencies\": {\n"
        "    \"demo-pkg\": \"*\"\n"
        "  }\n"
        "}\n");
    create_staged_local_package(temp_dir, "demo-pkg", "1.2.3");

    char stdout_path[512];
    ASSERT(run_vjpm_cli_in_dir(temp_dir, "install", stdout_path, sizeof(stdout_path)));

    char installed_manifest_path[512];
    snprintf(installed_manifest_path, sizeof(installed_manifest_path),
             "%s/vj_packages/demo-pkg/vj.json", temp_dir);
    write_text_file(installed_manifest_path,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"7.8.9\",\n"
                    "  \"description\": \"ls alias mutated installed package\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    ASSERT(run_vjpm_cli_in_dir(temp_dir, "ls", stdout_path, sizeof(stdout_path)));

    char stdout_text[1024];
    ASSERT(read_text_file(stdout_path, stdout_text, sizeof(stdout_text)));
    ASSERT(strstr(stdout_text, "test@1.0.0") != nullptr);
    ASSERT(strstr(stdout_text, "Installed packages:") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg@7.8.9") != nullptr);
    ASSERT(strstr(stdout_text, "demo-pkg: *") == nullptr);

    remove_temp_dir(temp_dir);
    return 0;
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(pm_get_error_initially_empty) {
    Arena arena;
    arena_init(&arena, 4096);

    VJPackageManagerConfig const config = make_config(get_temp_base());
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    
    const char* error = pm_get_error(pm);
    // Error should be nullptr or empty initially
    ASSERT(error == nullptr || strlen(error) == 0);
    
    pm_free(pm);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_install_result_classifies_invalid_argument) {
    VJPackageInstallResult const invalid = pm_install(nullptr);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJPackageInstallError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager is required");
    return 0;
}

TEST(pm_add_result_classifies_invalid_argument) {
    VJPackageAddResult const invalid = pm_add(nullptr, "demo-pkg", nullptr, false);
    ASSERT(!invalid.value);
    ASSERT_EQ(invalid.error, VJPackageAddError::INVALID_ARGUMENT);
    ASSERT_STR_EQ(invalid.message, "package manager and dependency name are required");
    return 0;
}

TEST(pm_install_no_manifest_error) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    // Don't create vj.json

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);

    VJPackageInstallResult const installed = pm_install(pm);
    bool const result = installed.value;
    ASSERT_EQ(installed.error, VJPackageInstallError::MANIFEST_LOAD_FAILED);
    // Should fail without vj.json
    if (!result) {
        const char* error = pm_get_error(pm);
        ASSERT_NOT_NULL(error);
        ASSERT(strlen(error) > 0);
    }
    
    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

TEST(pm_install_malformed_manifest_reports_structured_error) {
    Arena arena;
    arena_init(&arena, 8192);

    char const* temp_dir = create_temp_dir();
    create_vj_json(temp_dir, "{\"name\":\"broken\"");

    VJPackageManagerConfig const config = make_config(temp_dir);
    VJPackageManager* pm = pm_create(&arena, &config).value;
    ASSERT_NOT_NULL(pm);
    VJPackageInstallResult const installed = pm_install(pm);
    ASSERT(!installed.value);
    ASSERT_EQ(installed.error, VJPackageInstallError::MANIFEST_LOAD_FAILED);
    ASSERT_STR_EQ(pm_get_error(pm), "manifest must contain a complete named object");

    pm_free(pm);
    remove_temp_dir(temp_dir);
    arena_destroy_contents(&arena);
    return 0;
}

// ============================================================================
// Version String Parsing in CLI Context
// ============================================================================

TEST(version_compare_orders_semver_prereleases) {
    const char* ordered[] = {
        "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta",
        "1.0.0-beta.2", "1.0.0-beta.10", "1.0.0-beta.11", "1.0.0-rc.1",
        "1.0.0-rc.2", "1.0.0-rc.10", "1.0.0",
    };
    for (size_t i = 1; i < sizeof(ordered) / sizeof(ordered[0]); ++i) {
        VJVersionParseResult const previous = version_parse(ordered[i - 1], strlen(ordered[i - 1]));
        VJVersionParseResult const current = version_parse(ordered[i], strlen(ordered[i]));
        ASSERT_EQ(previous.error, VJVersionParseError::NONE);
        ASSERT_EQ(current.error, VJVersionParseError::NONE);
        ASSERT(version_compare(&previous.value, &current.value) < 0);
        ASSERT(version_compare(&current.value, &previous.value) > 0);
    }

    VJVersionParseResult const numeric = version_parse("1.0.0-2", strlen("1.0.0-2"));
    VJVersionParseResult const alphabetic = version_parse("1.0.0-alpha", strlen("1.0.0-alpha"));
    ASSERT_EQ(numeric.error, VJVersionParseError::NONE);
    ASSERT_EQ(alphabetic.error, VJVersionParseError::NONE);
    ASSERT(version_compare(&numeric.value, &alphabetic.value) < 0);
    return 0;
}

TEST(version_compare_ignores_build_metadata_for_precedence) {
    const char* firstText = "1.0.0-rc.2+build.1";
    const char* secondText = "1.0.0-rc.2+build.2";
    VJVersionParseResult const first = version_parse(firstText, strlen(firstText));
    VJVersionParseResult const second = version_parse(secondText, strlen(secondText));
    ASSERT_EQ(first.error, VJVersionParseError::NONE);
    ASSERT_EQ(second.error, VJVersionParseError::NONE);
    ASSERT_EQ(version_compare(&first.value, &second.value), 0);
    return 0;
}

TEST(version_parse_rejects_empty_prerelease_identifiers) {
    const char* invalid[] = {"1.0.0-", "1.0.0-alpha.", "1.0.0-.alpha", "1.0.0-alpha..1"};
    for (const char* text : invalid) {
        ASSERT_EQ(version_parse(text, strlen(text)).error, VJVersionParseError::INVALID_FORMAT);
    }
    return 0;
}

TEST(parse_version_constraint_from_add) {
    // Test version constraint parsing like "lodash@^4.0.0"
    const char* input = "lodash@^4.0.0";
    
    // Find @ symbol
    const char* at = strchr(input, '@');
    ASSERT_NOT_NULL(at);

    size_t const name_len = (size_t)(at - input);
    ASSERT_EQ(name_len, 6);  // "lodash" is 6 chars
    
    const char* version = at + 1;
    ASSERT_STR_EQ(version, "^4.0.0");
    
    return 0;
}

TEST(parse_package_name_no_version) {
    const char* input = "lodash";
    const char* at = strchr(input, '@');
    ASSERT(at == nullptr);
    
    // Should use latest version
    return 0;
}

TEST(parse_scoped_package) {
    // Scoped packages like @org/package
    const char* input = "@org/package";
    
    // First @ is scope, not version separator
    ASSERT(input[0] == '@');
    
    const char* at = strchr(input + 1, '@');  // Look for version @
    ASSERT(at == nullptr);  // No version specified
    
    return 0;
}

TEST(parse_scoped_package_with_version) {
    const char* input = "@org/package@^1.0.0";
    
    // Find the last @ which is the version separator
    const char* last_at = strrchr(input, '@');
    ASSERT_NOT_NULL(last_at);
    ASSERT_STR_EQ(last_at, "@^1.0.0");
    
    return 0;
}

// ============================================================================
// Main
// ============================================================================

static void run_pm_creation_tests() {
    RUN_TEST(pm_create_with_config);
    RUN_TEST(pm_create_null_config);
    RUN_TEST(pm_create_result_classifies_failures);
}

static void run_pm_init_and_dependency_tests() {
    RUN_TEST(pm_init_creates_vj_json);
    RUN_TEST(pm_init_default_values);
    RUN_TEST(pm_init_result_classifies_failures);
    RUN_TEST(vjpm_init_cli_creates_manifest_with_defaults);
    RUN_TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults);
    RUN_TEST(pm_add_dependency);
    RUN_TEST(pm_add_dev_dependency);
    RUN_TEST(pm_remove_dependency);
    RUN_TEST(pm_remove_result_classifies_failures);
    RUN_TEST(pm_update_result_classifies_failures);
    RUN_TEST(pm_publish_result_classifies_failures);
    RUN_TEST(registry_publish_result_classifies_invalid_argument);
    RUN_TEST(pm_run_result_classifies_failures);
    RUN_TEST(pm_outdated_result_classifies_failures);
    RUN_TEST(pm_audit_result_classifies_failures);
}

static void write_workspace_member(const std::filesystem::path& root, const char* path,
                                   const char* name, const char* version, const char* dependencies) {
    auto const directory = root / path;
    std::filesystem::create_directories(directory);
    auto const manifest = std::string(R"({"manifestVersion":1,"name":")") + name +
                          R"(","version":")" + version +
                          R"(","entry":"main.vj","exports":{".":"main.vj"},"dependencies":)" +
                          dependencies + "}";
    create_vj_json(directory.string().c_str(), manifest.c_str());
}

static void write_workspace(const std::filesystem::path& root) {
    create_vj_json(root.string().c_str(),
                   R"({"manifestVersion":1,"workspace":{"members":["tools/isolated","packages/store","apps/api","packages/domain"]}})");
    write_workspace_member(root, "apps/api", "api", "1.0.0",
                           R"({"domain":{"path":"../../packages/domain"}})");
    write_workspace_member(root, "packages/domain", "domain", "1.2.3-beta.1+local",
                           R"({"store":{"path":"../store"}})");
    write_workspace_member(root, "packages/store", "store", "2.0.0", "{}");
    write_workspace_member(root, "tools/isolated", "isolated", "0.1.0", "{}");
}

TEST(vjpm_install_cli_locks_workspace_members_and_path_edges) {
    auto const root = std::filesystem::path(create_temp_dir());
    write_workspace(root);

    char output[512];
    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    auto const lock = (root / "vj.lock").string();
    char before[4096];
    ASSERT(read_text_file(lock.c_str(), before, sizeof(before)));
    ASSERT(strstr(before, "name = \"api\"\nversion = \"1.0.0\"\nsource = \"apps/api\"\n"
                          "dependencies = [\"domain\"]\n") != nullptr);
    ASSERT(strstr(before, "name = \"domain\"\nversion = \"1.2.3-beta.1+local\"\n"
                          "source = \"packages/domain\"\ndependencies = [\"store\"]\n") != nullptr);
    ASSERT(strstr(before, "name = \"store\"\nversion = \"2.0.0\"\nsource = \"packages/store\"\n"
                          "dependencies = []\n") != nullptr);
    ASSERT(strstr(before, "name = \"isolated\"\nversion = \"0.1.0\"\n"
                          "source = \"tools/isolated\"\ndependencies = []\n") != nullptr);
    ASSERT(!file_exists((root / "vj_packages").string().c_str()));
    ASSERT(!file_exists((root / "apps/api/vj.lock").string().c_str()));

    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));
    char after[4096];
    ASSERT(read_text_file(lock.c_str(), after, sizeof(after)));
    ASSERT_STR_EQ(before, after);
    remove_temp_dir(root.string().c_str());
    return 0;
}

TEST(vjpm_install_cli_locks_named_workspace_root_once) {
    auto const root = std::filesystem::path(create_temp_dir());
    write_workspace_member(root, "packages/store", "store", "2.0.0", "{}");
    const char* manifests[] = {
        R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"store":{"path":"packages/store"}},"workspace":{"members":["packages/store"]}})",
        R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"store":{"path":"packages/store"}},"workspace":{"members":[".","packages/store"]}})",
    };
    auto const lock = (root / "vj.lock").string();
    char output[512];
    for (const char* manifest : manifests) {
        create_vj_json(root.string().c_str(), manifest);
        ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
        Arena arena;
        arena_init(&arena, 8192);
        auto const result = lockfile_load(&arena, lock.c_str());
        ASSERT_NOT_NULL(result.value);
        ASSERT_EQ(result.value->entry_count, 2U);
        auto const app = lockfile_get_entry(result.value, "app", 3);
        ASSERT_NOT_NULL(app.value);
        ASSERT_NOT_NULL(app.value->resolved_url);
        ASSERT_STR_EQ(app.value->resolved_url, ".");
        ASSERT_EQ(app.value->dependency_count, 1U);
        ASSERT_STR_EQ(app.value->dependencies[0], "store");
        arena_destroy_contents(&arena);
        ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output,
                                  sizeof(output)));
    }
    char before[4096];
    ASSERT(read_text_file(lock.c_str(), before, sizeof(before)));
    create_vj_json(root.string().c_str(),
                   R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"store":{"path":"missing"}},"workspace":{"members":["packages/store"]}})");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    char after[4096];
    ASSERT(read_text_file(lock.c_str(), after, sizeof(after)));
    ASSERT_STR_EQ(before, after);
    remove_temp_dir(root.string().c_str());
    return 0;
}

TEST(vjpm_install_frozen_cli_rejects_missing_workspace_lock_version) {
    auto const root = std::filesystem::path(create_temp_dir());
    create_vj_json(root.string().c_str(),
                   R"({"manifestVersion":1,"workspace":{"members":["packages/leaf"]}})");
    write_workspace_member(root, "packages/leaf", "leaf", "0.0.0", "{}");
    char output[512];
    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));

    auto const lock = (root / "vj.lock").string();
    char before[4096];
    ASSERT(read_text_file(lock.c_str(), before, sizeof(before)));
    std::string invalid(before);
    std::string_view const version_line = "version = \"0.0.0\"\n";
    auto const position = invalid.find(version_line);
    ASSERT(position != std::string::npos);
    invalid.erase(position, version_line.size());
    write_text_file(lock.c_str(), invalid.c_str());

    ASSERT(run_vjpm_cli_status_in_dir_with_registry(root.string().c_str(), "install --frozen",
                                                    nullptr, output, sizeof(output), true) != 0);
#ifndef _WIN32
    char diagnostic[1024];
    ASSERT(read_text_file(output, diagnostic, sizeof(diagnostic)));
    ASSERT(strstr(diagnostic, "lockfile package version is required") != nullptr);
#endif
    char after[4096];
    ASSERT(read_text_file(lock.c_str(), after, sizeof(after)));
    ASSERT_STR_EQ(invalid.c_str(), after);
    remove_temp_dir(root.string().c_str());
    return 0;
}

TEST(vjpm_install_frozen_cli_rejects_workspace_version_path_and_edge_drift) {
    auto const root = std::filesystem::path(create_temp_dir());
    write_workspace(root);
    char output[512];
    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    auto const lock = (root / "vj.lock").string();
    char before[4096];
    ASSERT(read_text_file(lock.c_str(), before, sizeof(before)));

    write_workspace_member(root, "packages/domain", "domain", "1.2.3-beta.1+other",
                           R"({"store":{"path":"../store"}})");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));
    write_workspace_member(root, "packages/domain", "domain", "1.2.3-beta.1.+local",
                           R"({"store":{"path":"../store"}})");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));
    write_workspace_member(root, "packages/domain", "domain", "1.2.3-beta.1+local", "{}");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));
    write_workspace(root);
    ASSERT(run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));
    std::filesystem::rename(root / "tools/isolated", root / "tools/moved");
    create_vj_json(root.string().c_str(),
                   R"({"manifestVersion":1,"workspace":{"members":["apps/api","packages/domain","packages/store","tools/moved"]}})");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install --frozen", output, sizeof(output)));

    char after[4096];
    ASSERT(read_text_file(lock.c_str(), after, sizeof(after)));
    ASSERT_STR_EQ(before, after);
    remove_temp_dir(root.string().c_str());
    return 0;
}

TEST(vjpm_install_cli_rejects_workspace_cycle_without_writing_lock) {
    auto const root = std::filesystem::path(create_temp_dir());
    write_workspace(root);
    write_workspace_member(root, "packages/store", "store", "2.0.0",
                           R"({"api":{"path":"../../apps/api"}})");

    char output[512];
    ASSERT(run_vjpm_cli_status_in_dir_with_registry(root.string().c_str(), "install", nullptr,
                                                    output, sizeof(output), true) != 0);
#ifndef _WIN32
    char diagnostic[1024];
    ASSERT(read_text_file(output, diagnostic, sizeof(diagnostic)));
    ASSERT(strstr(diagnostic, "api -> domain -> store -> api") != nullptr);
#endif
    ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    ASSERT(!file_exists((root / "vj_packages").string().c_str()));
    remove_temp_dir(root.string().c_str());
    return 0;
}

TEST(vjpm_install_cli_rejects_unlisted_and_mismatched_workspace_paths) {
    auto const root = std::filesystem::path(create_temp_dir());
    write_workspace(root);
    write_workspace_member(root, "packages/unlisted", "unlisted", "1.0.0", "{}");
    const char* invalid_dependencies[] = {
        R"({"unlisted":{"path":"../../packages/unlisted"}})",
        R"({"alias":{"path":"../../packages/domain"}})",
        R"({"domain":{"path":"../../packages/Domain"}})",
        R"({"domain":"1.2.3"})",
    };
    char output[512];
    for (const char* dependencies : invalid_dependencies) {
        write_workspace_member(root, "apps/api", "api", "1.0.0", dependencies);
        ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
        ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    }
    write_workspace(root);
    write_workspace_member(root, "tools/isolated", "store", "0.1.0", "{}");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    write_workspace(root);
    create_vj_json(root.string().c_str(),
                   R"({"manifestVersion":1,"workspace":{"members":["apps/api","./apps/api","packages/domain","packages/store"]}})");
    ASSERT(!run_vjpm_cli_in_dir(root.string().c_str(), "install", output, sizeof(output)));
    ASSERT(!file_exists((root / "vj.lock").string().c_str()));
    remove_temp_dir(root.string().c_str());
    return 0;
}

static void run_pm_install_core_tests() {
    RUN_TEST(pm_install_no_deps);
    RUN_TEST(pm_install_creates_lock);
    RUN_TEST(vjpm_install_cli_creates_lock_and_packages_dir);
    RUN_TEST(vjpm_install_cli_alias_creates_lock);
    RUN_TEST(vjpm_install_cli_first_install_records_expected_lockfile_state);
    RUN_TEST(vjpm_install_cli_reinstalls_locked_version_from_vj_lock);
    RUN_TEST(vjpm_install_cli_locks_workspace_members_and_path_edges);
    RUN_TEST(vjpm_install_cli_locks_named_workspace_root_once);
    RUN_TEST(vjpm_install_frozen_cli_rejects_missing_workspace_lock_version);
    RUN_TEST(vjpm_install_frozen_cli_rejects_workspace_version_path_and_edge_drift);
    RUN_TEST(vjpm_install_cli_rejects_workspace_cycle_without_writing_lock);
    RUN_TEST(vjpm_install_cli_rejects_unlisted_and_mismatched_workspace_paths);
}

static void run_pm_install_registry_tests() {
    RUN_TEST(vjpm_install_cli_records_and_restores_transitive_chain);
    RUN_TEST(vjpm_install_cli_locks_shared_dependency_once);
    RUN_TEST(vjpm_install_cli_rejects_incompatible_shared_dependency);
    RUN_TEST(vjpm_install_cli_reports_missing_root_with_many_candidates);
    RUN_TEST(vjpm_install_cli_selects_version_satisfying_both_branches);
    RUN_TEST(vjpm_install_cli_resolves_runtime_children_of_dev_dependencies);
    RUN_TEST(vjpm_install_cli_rejects_unavailable_frozen_transitive_dependency);
    RUN_TEST(vjpm_install_cli_rejects_same_version_with_changed_locked_edges);
    RUN_TEST(vjpm_install_cli_reports_dependency_cycle);
    RUN_TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state);
    RUN_TEST(vjpm_install_cli_rejects_missing_locked_version_without_upgrading);
    RUN_TEST(vjpm_install_cli_replaces_missing_lock_version_excluded_by_new_branch);
    RUN_TEST(vjpm_install_cli_honors_registry_env_for_focused_validation);
    RUN_TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project);
    RUN_TEST(vjpm_publish_and_install_cli_roundtrip_via_file_registry_on_clean_projects);
    RUN_TEST(vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package);
    RUN_TEST(vjpm_install_cli_uses_staged_local_package_without_registry);
    RUN_TEST(vjpm_install_cli_runs_lifecycle_scripts_from_project_root);
    RUN_TEST(vjpm_install_cli_production_omits_dev_dependencies);
}

static void run_pm_install_docs_tests() {
    RUN_TEST(vjpm_run_cli_executes_named_script_from_project_root);
    RUN_TEST(vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest);
    RUN_TEST(vjpm_audit_cli_reports_clean_audit_state_for_installed_package);
    RUN_TEST(vjpm_cache_clean_cli_cleans_project_cache_directory);
    RUN_TEST(pm_cache_clean_result_classifies_failures);
}

static void run_pm_install_documentation_tests() {
    RUN_TEST(vjpm_help_examples_match_manual_stage9_source_contract);
    RUN_TEST(vjpm_cli_semver_contract_preserves_help_version_and_exit_code_behavior);
    RUN_TEST(vjpm_help_and_package_docs_define_local_path_source_behavior);
}

static void run_pm_install_lock_tests() {
    RUN_TEST(vjpm_install_cli_rejects_non_file_registry_env);
    RUN_TEST(vjpm_install_frozen_cli_requires_existing_lockfile);
    RUN_TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock);
    RUN_TEST(vjpm_install_frozen_cli_rejects_removed_dependency);
    RUN_TEST(vjpm_install_frozen_production_cli_accepts_dev_entries_in_lock);
    RUN_TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment);
}

static void run_pm_dependency_command_tests() {
    RUN_TEST(vjpm_remove_cli_rewrites_manifest_dependencies);
    RUN_TEST(vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies);
    RUN_TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency);
    RUN_TEST(vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency);
    RUN_TEST(vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency);
    RUN_TEST(vjpm_update_cli_reinstalls_specific_package_from_constraint);
    RUN_TEST(vjpm_update_cli_preserves_staged_package_when_no_registry_candidate);
    RUN_TEST(vjpm_update_all_cli_preserves_staged_package_when_no_registry_candidate);
    RUN_TEST(vjpm_update_all_cli_preserves_graph_when_one_candidate_is_missing);
    RUN_TEST(vjpm_update_cli_rejects_frozen_before_replacing_package);
    RUN_TEST(vjpm_list_cli_reports_installed_package_manifests);
    RUN_TEST(vjpm_list_cli_ls_alias_reports_installed_package_manifests);
}

static void run_pm_listing_and_error_tests() {
    RUN_TEST(pm_list_empty);
    RUN_TEST(pm_list_with_deps);
    RUN_TEST(pm_list_result_classifies_failures);
    RUN_TEST(pm_get_error_initially_empty);
    RUN_TEST(pm_install_result_classifies_invalid_argument);
    RUN_TEST(pm_add_result_classifies_invalid_argument);
    RUN_TEST(pm_install_no_manifest_error);
    RUN_TEST(pm_install_malformed_manifest_reports_structured_error);
}

static void run_pm_parser_tests() {
    RUN_TEST(version_compare_orders_semver_prereleases);
    RUN_TEST(version_compare_ignores_build_metadata_for_precedence);
    RUN_TEST(version_parse_rejects_empty_prerelease_identifiers);
    RUN_TEST(parse_version_constraint_from_add);
    RUN_TEST(parse_package_name_no_version);
    RUN_TEST(parse_scoped_package);
    RUN_TEST(parse_scoped_package_with_version);
}

int main(void) noexcept {
    try {
    printf("\n=== VJ Package Manager CLI Tests ===\n\n");
    
    run_pm_creation_tests();
    run_pm_init_and_dependency_tests();
    run_pm_install_core_tests();
    run_pm_install_registry_tests();
    run_pm_install_docs_tests();
    run_pm_install_documentation_tests();
    run_pm_install_lock_tests();
    run_pm_dependency_command_tests();
    run_pm_listing_and_error_tests();
    run_pm_parser_tests();
    printf("\n=== Test Results ===\n");
    printf("Total:  %d\n", total);
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    printf("==================\n\n");
    
    return failed > 0 ? 1 : 0;
    } catch (...) {
        return 1;
    }
}
