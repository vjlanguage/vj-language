/**
 * @file package_api_test.cpp
 * @brief Tests for the vjlanguage package manager
 */

#include "doctest/doctest.h"
#include "vj/package.hpp"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <filesystem>
#include <system_error>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MKDIR(path) _mkdir(path)
#define getpid _getpid
#else
#include <unistd.h>
#define MKDIR(path) mkdir(path, 0755)
#endif


static int temp_dir_counter = 0;

static char* create_temp_dir(void) {
    static char temp_dir[512];
    temp_dir_counter++;
#ifdef _WIN32
    const char* temp_base = getenv("TEMP"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    if (!temp_base) {
        temp_base = "C:\\Temp";
    }
    snprintf(temp_dir, sizeof(temp_dir), "%s\\vj_package_test_%d_%d", temp_base, (int)getpid(),
             temp_dir_counter);
#else
    snprintf(temp_dir, sizeof(temp_dir), "/tmp/vj_package_test_%d_%d", (int)getpid(),
             temp_dir_counter);
#endif
    MKDIR(temp_dir);
    return temp_dir;
}

static void remove_temp_dir(const char* dir) {
    std::error_code error;
    std::filesystem::remove_all(dir, error);
}

static void write_text_file(const char* path, const char* content) {
    FILE* f = fopen(path, "w");
    if (!f) {
        return;
    }
    fprintf(f, "%s", content);
    fclose(f);
}

static bool read_text_file(const char* path, char* buffer, size_t buffer_size) {
    if (!path || !buffer || buffer_size == 0) {
        return false;
    }

    FILE* f = fopen(path, "rb");
    if (!f) {
        return false;
    }

    size_t const bytes = fread(buffer, 1, buffer_size - 1, f);
    fclose(f);
    buffer[bytes] = '\0';
    return true;
}

static bool path_exists(const char* path) {
    struct stat st;
    return (path != nullptr) && stat(path, &st) == 0;
}

static void remove_path_recursive(const char* path) {
    std::error_code error;
    std::filesystem::remove_all(path, error);
}

// ============================================================================
// Version Parsing Tests
// ============================================================================

TEST_CASE("package_version_parse_simple") {
    VJVersionParseResult const parsed = version_parse("1.2.3", 5);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (1));
    REQUIRE((v.minor) == (2));
    REQUIRE((v.patch) == (3));
    REQUIRE((v.prerelease) == nullptr);
    REQUIRE((v.build) == nullptr);
}

TEST_CASE("package_version_parse_with_v_prefix") {
    VJVersionParseResult const parsed = version_parse("v2.0.0", 6);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (2));
    REQUIRE((v.minor) == (0));
    REQUIRE((v.patch) == (0));
}

TEST_CASE("package_version_parse_with_prerelease") {
    VJVersionParseResult const parsed = version_parse("1.0.0-alpha", 11);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (1));
    REQUIRE((v.minor) == (0));
    REQUIRE((v.patch) == (0));
    REQUIRE((v.prerelease) != nullptr);
    REQUIRE((v.prerelease_length) == (5));
}

TEST_CASE("package_version_parse_with_build") {
    VJVersionParseResult const parsed = version_parse("1.0.0+build.123", 15);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (1));
    REQUIRE((v.minor) == (0));
    REQUIRE((v.patch) == (0));
    REQUIRE((v.build) != nullptr);
}

TEST_CASE("package_version_parse_full") {
    VJVersionParseResult const parsed = version_parse("1.2.3-beta.1+20210101", 21);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (1));
    REQUIRE((v.minor) == (2));
    REQUIRE((v.patch) == (3));
    REQUIRE((v.prerelease) != nullptr);
    REQUIRE((v.build) != nullptr);
}

TEST_CASE("package_version_parse_major_only") {
    VJVersionParseResult const parsed = version_parse("5", 1);
    REQUIRE((parsed.error) == (VJVersionParseError::NONE));
    VJVersion const v = parsed.value;
    REQUIRE((v.major) == (5));
    REQUIRE((v.minor) == (0));
    REQUIRE((v.patch) == (0));
}

TEST_CASE("package_version_parse_result_classifies_failures") {
    VJVersionParseResult const invalid_argument = version_parse(nullptr, 0);
    REQUIRE((invalid_argument.error) == (VJVersionParseError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_argument.message), ("version string and length are required")) == 0);

    VJVersionParseResult const invalid_format = version_parse("1.2.x", 5);
    REQUIRE((invalid_format.error) == (VJVersionParseError::INVALID_FORMAT));
    REQUIRE(strcmp((invalid_format.message), ("version string has invalid format")) == 0);

    VJVersionParseResult const trailing_input = version_parse("1x", 2);
    REQUIRE((trailing_input.error) == (VJVersionParseError::INVALID_FORMAT));
    REQUIRE(strcmp((trailing_input.message), ("version string has invalid format")) == 0);
}

// ============================================================================
// Version Comparison Tests
// ============================================================================

TEST_CASE("package_version_compare_equal") {
    VJVersion const a = {1, 2, 3, nullptr, 0, nullptr, 0};
    VJVersion const b = {1, 2, 3, nullptr, 0, nullptr, 0};
    REQUIRE((version_compare(&a, &b)) == (0));
}

TEST_CASE("package_version_compare_major_diff") {
    VJVersion const a = {2, 0, 0, nullptr, 0, nullptr, 0};
    VJVersion const b = {1, 0, 0, nullptr, 0, nullptr, 0};
    REQUIRE(version_compare(&a, &b) > 0);
    REQUIRE(version_compare(&b, &a) < 0);
}

TEST_CASE("package_version_compare_minor_diff") {
    VJVersion const a = {1, 2, 0, nullptr, 0, nullptr, 0};
    VJVersion const b = {1, 1, 0, nullptr, 0, nullptr, 0};
    REQUIRE(version_compare(&a, &b) > 0);
}

TEST_CASE("package_version_compare_patch_diff") {
    VJVersion const a = {1, 0, 2, nullptr, 0, nullptr, 0};
    VJVersion const b = {1, 0, 1, nullptr, 0, nullptr, 0};
    REQUIRE(version_compare(&a, &b) > 0);
}

TEST_CASE("package_version_compare_prerelease") {
    VJVersion const a = {1, 0, 0, nullptr, 0, nullptr, 0};
    VJVersion const b = {1, 0, 0, "alpha", 5, nullptr, 0};
    // Release > prerelease
    REQUIRE(version_compare(&a, &b) > 0);
    REQUIRE(version_compare(&b, &a) < 0);
}

// ============================================================================
// Version Constraint Tests
// ============================================================================

TEST_CASE("package_constraint_parse_exact") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("1.2.3", 5, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    REQUIRE((c) != nullptr);
    REQUIRE((c->op) == (VJVersionOp::VERSION_OP_EQ));
    REQUIRE((c->version.major) == (1));
    REQUIRE((c->version.minor) == (2));
    REQUIRE((c->version.patch) == (3));
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_parse_caret") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("^1.2.3", 6, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    REQUIRE((c) != nullptr);
    REQUIRE((c->op) == (VJVersionOp::VERSION_OP_CARET));
    REQUIRE((c->version.major) == (1));
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_parse_tilde") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("~1.2.3", 6, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    REQUIRE((c) != nullptr);
    REQUIRE((c->op) == (VJVersionOp::VERSION_OP_TILDE));
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_parse_range") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed =
        version_constraint_parse(">=1.0.0 <2.0.0", 14, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    REQUIRE((c) != nullptr);
    REQUIRE((c->op) == (VJVersionOp::VERSION_OP_GE));
    REQUIRE((c->next) != nullptr);
    REQUIRE((c->next->op) == (VJVersionOp::VERSION_OP_LT));
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_parse_star") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("*", 1, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    REQUIRE((c) != nullptr);
    REQUIRE((c->op) == (VJVersionOp::VERSION_OP_STAR));
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_parse_result_classifies_failures") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const invalid_argument =
        version_constraint_parse(nullptr, 0, arena);
    REQUIRE((invalid_argument.error) == (VJVersionConstraintParseError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_argument.message), ("constraint string, length, and arena are required")) == 0);

    VJVersionConstraintParseResult const invalid_format =
        version_constraint_parse("^", 1, arena);
    REQUIRE((invalid_format.error) == (VJVersionConstraintParseError::INVALID_FORMAT));
    REQUIRE(strcmp((invalid_format.message), ("version constraint is missing a version")) == 0);

    VJVersionConstraintParseResult const invalid_compound =
        version_constraint_parse(">=1.0.0 <", 9, arena);
    REQUIRE((invalid_compound.error) == (VJVersionConstraintParseError::INVALID_FORMAT));
    REQUIRE(strcmp((invalid_compound.message), ("version constraint is missing a version")) == 0);

    VJVersionConstraintParseResult const missing_arena =
        version_constraint_parse("1.0.0", 5, nullptr);
    REQUIRE((missing_arena.error) == (VJVersionConstraintParseError::INVALID_ARGUMENT));

    arena_destroy(arena);
}

// ============================================================================
// Version Satisfies Tests
// ============================================================================

TEST_CASE("package_version_satisfies_exact") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("1.2.3", 5, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;

    VJVersion const v1 = {1, 2, 3, nullptr, 0, nullptr, 0};
    VJVersion const v2 = {1, 2, 4, nullptr, 0, nullptr, 0};

    REQUIRE(version_satisfies(&v1, c));
    REQUIRE(!version_satisfies(&v2, c));
    
    arena_destroy(arena);
}

TEST_CASE("package_version_satisfies_caret") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("^1.2.3", 6, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;

    VJVersion const v1 = {1, 2, 3, nullptr, 0, nullptr, 0};  // exact match
    VJVersion const v2 = {1, 3, 0, nullptr, 0, nullptr, 0};  // minor bump OK
    VJVersion const v3 = {1, 9, 9, nullptr, 0, nullptr, 0};  // still 1.x.x
    VJVersion const v4 = {2, 0, 0, nullptr, 0, nullptr, 0};  // major bump NOT OK
    VJVersion const v5 = {1, 2, 2, nullptr, 0, nullptr, 0};  // lower patch NOT OK

    REQUIRE(version_satisfies(&v1, c));
    REQUIRE(version_satisfies(&v2, c));
    REQUIRE(version_satisfies(&v3, c));
    REQUIRE(!version_satisfies(&v4, c));
    REQUIRE(!version_satisfies(&v5, c));
    
    arena_destroy(arena);
}

TEST_CASE("package_version_satisfies_tilde") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("~1.2.3", 6, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;

    VJVersion const v1 = {1, 2, 3, nullptr, 0, nullptr, 0};  // exact match
    VJVersion const v2 = {1, 2, 9, nullptr, 0, nullptr, 0};  // patch bump OK
    VJVersion const v3 = {1, 3, 0, nullptr, 0, nullptr, 0};  // minor bump NOT OK

    REQUIRE(version_satisfies(&v1, c));
    REQUIRE(version_satisfies(&v2, c));
    REQUIRE(!version_satisfies(&v3, c));
    
    arena_destroy(arena);
}

TEST_CASE("package_version_satisfies_star") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("*", 1, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;

    VJVersion const v1 = {0, 0, 1, nullptr, 0, nullptr, 0};
    VJVersion const v2 = {99, 99, 99, nullptr, 0, nullptr, 0};

    REQUIRE(version_satisfies(&v1, c));
    REQUIRE(version_satisfies(&v2, c));
    
    arena_destroy(arena);
}

TEST_CASE("package_version_satisfies_range") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed =
        version_constraint_parse(">=1.0.0 <2.0.0", 14, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;

    VJVersion const v1 = {1, 0, 0, nullptr, 0, nullptr, 0};  // exact lower bound
    VJVersion const v2 = {1, 5, 0, nullptr, 0, nullptr, 0};  // in range
    VJVersion const v3 = {2, 0, 0, nullptr, 0, nullptr, 0};  // exact upper (excluded)
    VJVersion const v4 = {0, 9, 9, nullptr, 0, nullptr, 0};  // below range

    REQUIRE(version_satisfies(&v1, c));
    REQUIRE(version_satisfies(&v2, c));
    REQUIRE(!version_satisfies(&v3, c));
    REQUIRE(!version_satisfies(&v4, c));
    
    arena_destroy(arena);
}

// ============================================================================
// Package Creation Tests
// ============================================================================

TEST_CASE("package_package_create_basic") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJPackageCreateResult const created = package_create(arena, "my-package", 10);
    REQUIRE((created.error) == (VJPackageCreateError::NONE));
    REQUIRE(created.message == nullptr);
    VJPackage const* pkg = created.value;
    REQUIRE((pkg) != nullptr);
    REQUIRE((pkg->name_length) == (10));
    REQUIRE((pkg->version.major) == (1));
    REQUIRE((pkg->version.minor) == (0));
    REQUIRE((pkg->version.patch) == (0));
    REQUIRE((pkg->dependency_count) == (0));
    
    arena_destroy(arena);
}

TEST_CASE("package_package_create_result_classifies_invalid_arguments") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJPackageCreateResult const missing_arena = package_create(nullptr, "pkg", 3);
    REQUIRE((missing_arena.value) == nullptr);
    REQUIRE((missing_arena.error) == (VJPackageCreateError::INVALID_ARGUMENT));
    REQUIRE(strcmp((missing_arena.message), ("arena, package name, and name length are required")) == 0);

    VJPackageCreateResult const missing_name = package_create(arena, nullptr, 0);
    REQUIRE((missing_name.value) == nullptr);
    REQUIRE((missing_name.error) == (VJPackageCreateError::INVALID_ARGUMENT));
    REQUIRE(strcmp((missing_name.message), ("arena, package name, and name length are required")) == 0);

    VJPackageCreateResult const empty_name = package_create(arena, "", 0);
    REQUIRE((empty_name.value) == nullptr);
    REQUIRE((empty_name.error) == (VJPackageCreateError::INVALID_ARGUMENT));
    REQUIRE(strcmp((empty_name.message), ("arena, package name, and name length are required")) == 0);

    arena_destroy(arena);
}

TEST_CASE("package_package_manifest_result_success") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    char const* temp_dir = create_temp_dir();
    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    write_text_file(manifest_path,
                    "{\n"
                    "  \"version\": \"2.3.4\",\n"
                    "  \"name\": \"result-pkg\"\n"
                    "}\n");

    VJPackageLoadResult const result = package_load_manifest(arena, manifest_path);
    REQUIRE((result.error) == (VJPackageLoadError::NONE));
    REQUIRE((result.value) != nullptr);
    REQUIRE(result.message == nullptr);
    REQUIRE((result.value->name_length) == (10));
    REQUIRE((result.value->version.major) == (2));
    REQUIRE((result.value->version.minor) == (3));
    REQUIRE((result.value->version.patch) == (4));

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_package_manifest_result_classifies_failures") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    char const* temp_dir = create_temp_dir();
    char missing_path[512];
    snprintf(missing_path, sizeof(missing_path), "%s/missing.json", temp_dir);
    VJPackageLoadResult const missing = package_load_manifest(arena, missing_path);
    REQUIRE((missing.error) == (VJPackageLoadError::NOT_FOUND));
    REQUIRE((missing.value) == nullptr);
    REQUIRE((missing.message) != nullptr);

    char malformed_path[512];
    snprintf(malformed_path, sizeof(malformed_path), "%s/malformed.json", temp_dir);
    write_text_file(malformed_path, "{\"name\":\"broken\"");
    VJPackageLoadResult const malformed = package_load_manifest(arena, malformed_path);
    REQUIRE((malformed.error) == (VJPackageLoadError::INVALID_MANIFEST));
    REQUIRE((malformed.value) == nullptr);
    REQUIRE((malformed.message) != nullptr);

    VJPackageLoadResult const invalid_argument = package_load_manifest(nullptr, malformed_path);
    REQUIRE((invalid_argument.error) == (VJPackageLoadError::INVALID_ARGUMENT));
    REQUIRE((invalid_argument.value) == nullptr);

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_package_manifest_save_result_success") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJPackage* package = package_create(arena, "saved-pkg", 9).value;
    REQUIRE((package) != nullptr);
    package->version.major = 3;
    package->version.minor = 2;
    package->version.patch = 1;

    char const* temp_dir = create_temp_dir();
    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    VJPackageSaveResult const saved = package_save_manifest(package, manifest_path);
    REQUIRE((saved.error) == (VJPackageSaveError::NONE));
    REQUIRE(saved.message == nullptr);

    VJPackageLoadResult const loaded = package_load_manifest(arena, manifest_path);
    REQUIRE((loaded.error) == (VJPackageLoadError::NONE));
    REQUIRE((loaded.value) != nullptr);
    REQUIRE((loaded.value->version.major) == (3));
    REQUIRE((loaded.value->version.minor) == (2));
    REQUIRE((loaded.value->version.patch) == (1));

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_package_manifest_save_result_classifies_failures") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJPackageSaveResult const invalid_argument = package_save_manifest(nullptr, nullptr);
    REQUIRE((invalid_argument.error) == (VJPackageSaveError::INVALID_ARGUMENT));
    REQUIRE((invalid_argument.message) != nullptr);

    VJPackage* package = package_create(arena, "saved-pkg", 9).value;
    REQUIRE((package) != nullptr);
    char const* temp_dir = create_temp_dir();
    char missing_parent_path[512];
    snprintf(missing_parent_path, sizeof(missing_parent_path), "%s/missing/vj.json", temp_dir);
    VJPackageSaveResult const open_failed =
        package_save_manifest(package, missing_parent_path);
    REQUIRE((open_failed.error) == (VJPackageSaveError::OPEN_FAILED));
    REQUIRE((open_failed.message) != nullptr);

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_package_add_dependency") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);
    
    VJPackage* pkg = package_create(arena, "test", 4).value;
    REQUIRE((pkg) != nullptr);
    
    VJDependency dep;
    dep.name = "lodash";
    dep.name_length = 6;
    VJVersionConstraintParseResult const parsed_constraint =
        version_constraint_parse("^4.0.0", 6, arena);
    REQUIRE((parsed_constraint.error) == (VJVersionConstraintParseError::NONE));
    dep.constraint = parsed_constraint.value;
    dep.type = VJDependencyType::DEP_RUNTIME;
    dep.is_resolved = false;
    dep.resolved_package = nullptr;
    
    VJPackageDependencyAddResult const added = package_add_dependency(pkg, &dep, arena);
    REQUIRE(added.value);
    REQUIRE((added.error) == (VJPackageDependencyAddError::NONE));
    REQUIRE(added.message == nullptr);
    
    REQUIRE((pkg->dependency_count) == (1));

    VJPackageDependencyLookupResult const found_result =
        package_get_dependency(pkg, "lodash", 6);
    VJDependency const* found = found_result.value;
    REQUIRE((found) != nullptr);
    REQUIRE((found_result.error) == (VJPackageDependencyLookupError::NONE));
    REQUIRE(found_result.message == nullptr);
    REQUIRE((found->name_length) == (6));

    VJPackageDependencyLookupResult const missing = package_get_dependency(pkg, "axios", 5);
    REQUIRE(missing.value == nullptr);
    REQUIRE((missing.error) == (VJPackageDependencyLookupError::NOT_FOUND));
    REQUIRE(strcmp((missing.message), ("dependency was not found")) == 0);

    VJPackageDependencyLookupResult const invalid = package_get_dependency(nullptr, "lodash", 6);
    REQUIRE(invalid.value == nullptr);
    REQUIRE((invalid.error) == (VJPackageDependencyLookupError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid.message), ("package, dependency name, and name length are required")) == 0);

    VJPackageDependencyAddResult const invalid_add = package_add_dependency(nullptr, &dep, arena);
    REQUIRE(!invalid_add.value);
    REQUIRE((invalid_add.error) == (VJPackageDependencyAddError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_add.message), ("package, dependency, and arena are required")) == 0);
    
    arena_destroy(arena);
}

TEST_CASE("package_package_add_dev_dependency") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);
    
    VJPackage* pkg = package_create(arena, "test", 4).value;
    REQUIRE((pkg) != nullptr);
    
    VJDependency dep;
    dep.name = "jest";
    dep.name_length = 4;
    dep.constraint = nullptr;
    dep.type = VJDependencyType::DEP_DEV;
    dep.is_resolved = false;
    dep.resolved_package = nullptr;
    
    REQUIRE(package_add_dependency(pkg, &dep, arena).value);
    
    REQUIRE((pkg->dev_dependency_count) == (1));
    
    arena_destroy(arena);
}

// ============================================================================
// Package Manager Tests
// ============================================================================

TEST_CASE("package_pm_create") {
    Arena* arena = arena_create(8192);
    REQUIRE((arena) != nullptr);

    VJPackageManagerConfig const config = {
        .project_root = ".",
        .packages_dir = "vj_packages",
        .global_dir = nullptr,
        .registries = nullptr,
        .registry_count = 0,
        .save_exact = false,
        .production = false,
        .frozen_lockfile = false,
    };

    VJPackageManager* pm = pm_create(arena, &config).value;
    REQUIRE((pm) != nullptr);
    REQUIRE((pm->installed) != nullptr);
    
    pm_free(pm);
    arena_destroy(arena);
}

// ============================================================================
// Lock File Tests
// ============================================================================

TEST_CASE("package_lockfile_create") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJLockfileCreateResult const created = lockfile_create(arena);
    REQUIRE((created.error) == (VJLockfileCreateError::NONE));
    REQUIRE(created.message == nullptr);
    VJLockFile const* lockfile = created.value;
    REQUIRE((lockfile) != nullptr);
    REQUIRE((lockfile->entry_count) == (0));
    
    arena_destroy(arena);
}

TEST_CASE("package_lockfile_create_result_classifies_invalid_arguments") {
    VJLockfileCreateResult const result = lockfile_create(nullptr);
    REQUIRE((result.value) == nullptr);
    REQUIRE((result.error) == (VJLockfileCreateError::INVALID_ARGUMENT));
    REQUIRE(strcmp((result.message), ("lockfile arena is required")) == 0);
}

TEST_CASE("package_lockfile_add_entry") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);
    
    VJLockFile* lockfile = lockfile_create(arena).value;
    REQUIRE((lockfile) != nullptr);
    
    VJLockEntry entry;
    entry.name = "lodash";
    entry.name_length = 6;
    entry.version = (VJVersion){4, 17, 21, nullptr, 0, nullptr, 0};
    entry.resolved_url = nullptr;
    entry.resolved_url_length = 0;
    entry.integrity = nullptr;
    entry.integrity_length = 0;
    entry.dependencies = nullptr;
    entry.dependency_count = 0;
    
    VJLockfileEntryAddResult const added = lockfile_add_entry(lockfile, &entry, arena);
    REQUIRE(added.value);
    REQUIRE((added.error) == (VJLockfileEntryAddError::NONE));
    REQUIRE(added.message == nullptr);
    
    REQUIRE((lockfile->entry_count) == (1));

    VJLockfileEntryLookupResult const found_result = lockfile_get_entry(lockfile, "lodash", 6);
    REQUIRE((found_result.error) == (VJLockfileEntryLookupError::NONE));
    REQUIRE(found_result.message == nullptr);
    VJLockEntry const* found = found_result.value;
    REQUIRE((found) != nullptr);
    REQUIRE((found->version.major) == (4));
    REQUIRE((found->version.minor) == (17));
    REQUIRE((found->version.patch) == (21));
    
    arena_destroy(arena);
}

TEST_CASE("package_lockfile_get_entry_result_classifies_failures") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJLockFile* lockfile = lockfile_create(arena).value;
    REQUIRE((lockfile) != nullptr);

    VJLockfileEntryLookupResult const missing = lockfile_get_entry(lockfile, "missing", 7);
    REQUIRE((missing.value) == nullptr);
    REQUIRE((missing.error) == (VJLockfileEntryLookupError::NOT_FOUND));
    REQUIRE(strcmp((missing.message), ("lockfile entry was not found")) == 0);

    VJLockfileEntryLookupResult const invalid = lockfile_get_entry(nullptr, "missing", 7);
    REQUIRE((invalid.value) == nullptr);
    REQUIRE((invalid.error) == (VJLockfileEntryLookupError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid.message), ("lockfile, entry name, and name length are required")) == 0);

    VJLockfileEntryLookupResult const empty_name = lockfile_get_entry(lockfile, "", 0);
    REQUIRE((empty_name.value) == nullptr);
    REQUIRE((empty_name.error) == (VJLockfileEntryLookupError::INVALID_ARGUMENT));
    REQUIRE(strcmp((empty_name.message), ("lockfile, entry name, and name length are required")) == 0);

    arena_destroy(arena);
}

TEST_CASE("package_lockfile_add_entry_result_classifies_invalid_arguments") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJLockFile* lockfile = lockfile_create(arena).value;
    REQUIRE((lockfile) != nullptr);

    VJLockEntry entry = {};
    entry.name = "lodash";
    entry.name_length = 6;

    VJLockfileEntryAddResult const missing_lockfile = lockfile_add_entry(nullptr, &entry, arena);
    REQUIRE(!missing_lockfile.value);
    REQUIRE((missing_lockfile.error) == (VJLockfileEntryAddError::INVALID_ARGUMENT));
    REQUIRE(strcmp((missing_lockfile.message), ("lockfile, entry, and arena are required")) == 0);

    VJLockfileEntryAddResult const missing_arena = lockfile_add_entry(lockfile, &entry, nullptr);
    REQUIRE(!missing_arena.value);
    REQUIRE((missing_arena.error) == (VJLockfileEntryAddError::INVALID_ARGUMENT));
    REQUIRE(strcmp((missing_arena.message), ("lockfile, entry, and arena are required")) == 0);

    arena_destroy(arena);
}

void add_demo_dependency_graph(VJLockFile* lockfile, Arena* arena) {
    const char** dependency_names = static_cast<const char**>(arena_alloc(arena, sizeof(char*)));
    REQUIRE((dependency_names) != nullptr);
    dependency_names[0] = "leaf-pkg";
    VJLockEntry entry;
    entry.name = "demo-pkg";
    entry.name_length = 8;
    entry.version = (VJVersion){1, 2, 3, nullptr, 0, nullptr, 0};
    entry.resolved_url = "vj_packages/demo-pkg";
    entry.resolved_url_length = strlen(entry.resolved_url);
    entry.integrity = nullptr;
    entry.integrity_length = 0;
    entry.dependencies = dependency_names;
    entry.dependency_count = 1;
    REQUIRE(lockfile_add_entry(lockfile, &entry, arena).value);
}

void assert_dependency_graph_lockfile(VJLockFile* loaded, const char* lock_text) {
    REQUIRE((loaded) != nullptr);
    VJLockEntry const* loaded_entry = lockfile_get_entry(loaded, "demo-pkg", 8).value;
    REQUIRE((loaded_entry) != nullptr);
    REQUIRE((loaded_entry->dependency_count) == (1));
    REQUIRE((loaded_entry->dependencies) != nullptr);
    REQUIRE(strcmp((loaded_entry->dependencies[0]), ("leaf-pkg")) == 0);
    REQUIRE(strcmp((loaded_entry->resolved_url), ("vj_packages/demo-pkg")) == 0);
    REQUIRE(strstr(lock_text, "dependencies = [\"leaf-pkg\"]") != nullptr);
}

void assert_transitive_demo_entry(VJLockEntry const* demo_entry) {
    REQUIRE((demo_entry) != nullptr);
    REQUIRE((demo_entry->dependency_count) == (1));
    REQUIRE((demo_entry->dependencies) != nullptr);
    REQUIRE(strcmp((demo_entry->dependencies[0]), ("leaf-pkg")) == 0);
    REQUIRE(strcmp((demo_entry->resolved_url), ("vj_packages/demo-pkg")) == 0);
}

void assert_transitive_leaf_entry(VJLockEntry const* leaf_entry) {
    REQUIRE((leaf_entry) != nullptr);
    REQUIRE((leaf_entry->version.major) == (1));
    REQUIRE((leaf_entry->version.minor) == (0));
    REQUIRE((leaf_entry->version.patch) == (1));
    REQUIRE((leaf_entry->dependency_count) == (0));
    REQUIRE(strcmp((leaf_entry->resolved_url), ("vj_packages/leaf-pkg")) == 0);
}

void assert_transitive_install_lockfile(VJLockFile* lockfile, const char* lock_text) {
    REQUIRE((lockfile) != nullptr);
    REQUIRE((lockfile->entry_count) == (2));
    assert_transitive_demo_entry(lockfile_get_entry(lockfile, "demo-pkg", 8).value);
    VJLockEntry const* leaf_entry = lockfile_get_entry(lockfile, "leaf-pkg", 8).value;
    assert_transitive_leaf_entry(leaf_entry);
    REQUIRE(strstr(lock_text, "source = \"vj_packages/demo-pkg\"") != nullptr);
    REQUIRE(strstr(lock_text, "source = \"vj_packages/leaf-pkg\"") != nullptr);
    REQUIRE(strstr(lock_text, "dependencies = []") != nullptr);
}

TEST_CASE("package_lockfile_save_and_load_dependency_graph") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    VJLockFile* lockfile = lockfile_create(arena).value;
    REQUIRE((lockfile) != nullptr);

    add_demo_dependency_graph(lockfile, arena);

    char const* temp_dir = create_temp_dir();
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    REQUIRE((lockfile_save(lockfile, lock_path).error) == (VJLockfileSaveError::NONE));

    Arena* load_arena = arena_create(4096);
    REQUIRE((load_arena) != nullptr);

    VJLockFile* loaded = lockfile_load(load_arena, lock_path).value;

    char lock_text[512];
    REQUIRE(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    assert_dependency_graph_lockfile(loaded, lock_text);

    remove_temp_dir(temp_dir);
    arena_destroy(load_arena);
    arena_destroy(arena);
}

TEST_CASE("package_lockfile_load_result_classifies_failures") {
    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);

    char const* temp_dir = create_temp_dir();
    char missing_path[512];
    snprintf(missing_path, sizeof(missing_path), "%s/missing.lock", temp_dir);
    VJLockfileLoadResult const missing = lockfile_load(arena, missing_path);
    REQUIRE((missing.error) == (VJLockfileLoadError::NOT_FOUND));
    REQUIRE((missing.value) == nullptr);
    REQUIRE((missing.message) != nullptr);

    char malformed_path[512];
    snprintf(malformed_path, sizeof(malformed_path), "%s/malformed.lock", temp_dir);
    write_text_file(malformed_path,
                    "[[package]]\n"
                    "name = \"broken\"\n"
                    "version = \"not-a-version\"\n");
    VJLockfileLoadResult const malformed = lockfile_load(arena, malformed_path);
    REQUIRE((malformed.error) == (VJLockfileLoadError::INVALID_LOCKFILE));
    REQUIRE((malformed.value) == nullptr);
    REQUIRE((malformed.message) != nullptr);

    VJLockfileLoadResult const invalid_argument = lockfile_load(nullptr, malformed_path);
    REQUIRE((invalid_argument.error) == (VJLockfileLoadError::INVALID_ARGUMENT));
    REQUIRE((invalid_argument.value) == nullptr);

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_pm_install_records_transitive_dependencies_in_lockfile") {
    Arena* arena = arena_create(16384);
    REQUIRE((arena) != nullptr);

    char const* temp_dir = create_temp_dir();
    char project_manifest[512];
    snprintf(project_manifest, sizeof(project_manifest), "%s/vj.json", temp_dir);
    write_text_file(project_manifest,
                    "{\n"
                    "  \"name\": \"root-app\",\n"
                    "  \"version\": \"1.0.0\",\n"
                    "  \"dependencies\": {\n"
                    "    \"demo-pkg\": \"*\"\n"
                    "  }\n"
                    "}\n");

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);

    char demo_pkg_dir[512];
    snprintf(demo_pkg_dir, sizeof(demo_pkg_dir), "%s/demo-pkg", registry_dir);
    MKDIR(demo_pkg_dir);
    char demo_pkg_manifest[512];
    snprintf(demo_pkg_manifest, sizeof(demo_pkg_manifest), "%s/vj.json", demo_pkg_dir);
    write_text_file(demo_pkg_manifest,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"1.2.3\",\n"
                    "  \"dependencies\": {\n"
                    "    \"leaf-pkg\": \"^1.0.0\"\n"
                    "  },\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    char leaf_pkg_dir[512];
    snprintf(leaf_pkg_dir, sizeof(leaf_pkg_dir), "%s/leaf-pkg", registry_dir);
    MKDIR(leaf_pkg_dir);
    char leaf_pkg_manifest[512];
    snprintf(leaf_pkg_manifest, sizeof(leaf_pkg_manifest), "%s/vj.json", leaf_pkg_dir);
    write_text_file(leaf_pkg_manifest,
                    "{\n"
                    "  \"name\": \"leaf-pkg\",\n"
                    "  \"version\": \"1.0.1\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    char packages_dir[512];
    snprintf(packages_dir, sizeof(packages_dir), "%s/vj_packages", temp_dir);

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    VJRegistryConfig registry_config = {};
    registry_config.url = registry_url;
    registry_config.use_cache = true;

    VJPackageManagerConfig const config = {
        .project_root = temp_dir,
        .packages_dir = packages_dir,
        .global_dir = nullptr,
        .registries = &registry_config,
        .registry_count = 1,
        .save_exact = false,
        .production = false,
        .frozen_lockfile = false,
    };

    VJPackageManager* pm = pm_create(arena, &config).value;
    REQUIRE((pm) != nullptr);

    REQUIRE(pm_install(pm).value);

    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    VJLockFile* lockfile = lockfile_load(arena, lock_path).value;

    char lock_text[1024];
    REQUIRE(read_text_file(lock_path, lock_text, sizeof(lock_text)));
    assert_transitive_install_lockfile(lockfile, lock_text);

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

void assert_locked_demo_version(VJLockFile* lockfile) {
    REQUIRE((lockfile) != nullptr);
    VJLockEntry const* locked_entry = lockfile_get_entry(lockfile, "demo-pkg", 8).value;
    REQUIRE((locked_entry) != nullptr);
    REQUIRE((locked_entry->version.major) == (1));
    REQUIRE((locked_entry->version.minor) == (2));
    REQUIRE((locked_entry->version.patch) == (3));
}

void assert_registry_drift_rejected(
    const VJPackageManagerConfig& config, const char* demo_pkg_manifest, const char* packages_dir) {
    write_text_file(demo_pkg_manifest,
                    "{\n  \"name\": \"demo-pkg\",\n  \"version\": \"2.0.0\",\n"
                    "  \"main\": \"src/main.vj\"\n}\n");
    char cache_manifest[512];
    snprintf(cache_manifest, sizeof(cache_manifest), "%s/.cache/demo-pkg/vj.json", packages_dir);
    REQUIRE(path_exists(cache_manifest));
    write_text_file(cache_manifest,
                    "{\n  \"name\": \"demo-pkg\",\n  \"version\": \"2.0.0\",\n"
                    "  \"main\": \"src/main.vj\"\n}\n");
    char installed_pkg_dir[512];
    snprintf(installed_pkg_dir, sizeof(installed_pkg_dir), "%s/demo-pkg", packages_dir);
    REQUIRE(path_exists(installed_pkg_dir));
    remove_path_recursive(installed_pkg_dir);
    REQUIRE(!path_exists(installed_pkg_dir));
    Arena* reinstall_arena = arena_create(16384);
    REQUIRE((reinstall_arena) != nullptr);
    VJPackageManager* reinstall_pm = pm_create(reinstall_arena, &config).value;
    REQUIRE((reinstall_pm) != nullptr);
    REQUIRE(!pm_install(reinstall_pm).value);
    REQUIRE(!path_exists(installed_pkg_dir));
    arena_destroy(reinstall_arena);
}

void assert_lockfile_rejects_registry_drift(
    Arena* arena, const VJPackageManagerConfig& config, const char* temp_dir,
    const char* demo_pkg_manifest, const char* packages_dir) {
    VJPackageManager* pm = pm_create(arena, &config).value;
    REQUIRE((pm) != nullptr);
    REQUIRE(pm_install(pm).value);
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", temp_dir);
    assert_locked_demo_version(lockfile_load(arena, lock_path).value);
    assert_registry_drift_rejected(config, demo_pkg_manifest, packages_dir);
}

TEST_CASE("package_pm_install_reuses_existing_lockfile_and_rejects_drifted_registry_sources") {
    Arena* arena = arena_create(16384);
    REQUIRE((arena) != nullptr);

    char const* temp_dir = create_temp_dir();
    char project_manifest[512];
    snprintf(project_manifest, sizeof(project_manifest), "%s/vj.json", temp_dir);
    write_text_file(project_manifest,
                    "{\n"
                    "  \"name\": \"root-app\",\n"
                    "  \"version\": \"1.0.0\",\n"
                    "  \"dependencies\": {\n"
                    "    \"demo-pkg\": \"*\"\n"
                    "  }\n"
                    "}\n");

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    MKDIR(registry_dir);

    char demo_pkg_dir[512];
    snprintf(demo_pkg_dir, sizeof(demo_pkg_dir), "%s/demo-pkg", registry_dir);
    MKDIR(demo_pkg_dir);
    char demo_pkg_manifest[512];
    snprintf(demo_pkg_manifest, sizeof(demo_pkg_manifest), "%s/vj.json", demo_pkg_dir);
    write_text_file(demo_pkg_manifest,
                    "{\n"
                    "  \"name\": \"demo-pkg\",\n"
                    "  \"version\": \"1.2.3\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");

    char packages_dir[512];
    snprintf(packages_dir, sizeof(packages_dir), "%s/vj_packages", temp_dir);

    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);

    VJRegistryConfig registry_config = {};
    registry_config.url = registry_url;
    registry_config.use_cache = true;

    VJPackageManagerConfig const config = {
        .project_root = temp_dir,
        .packages_dir = packages_dir,
        .global_dir = nullptr,
        .registries = &registry_config,
        .registry_count = 1,
        .save_exact = false,
        .production = false,
        .frozen_lockfile = false,
    };

    assert_lockfile_rejects_registry_drift(arena, config, temp_dir, demo_pkg_manifest,
                                           packages_dir);
    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

TEST_CASE("package_registry_publish_copies_complete_package_source_tree") {
    Arena* arena = arena_create(16384);
    REQUIRE((arena) != nullptr);

    const char* temp_dir = create_temp_dir();
    char source_dir[512];
    snprintf(source_dir, sizeof(source_dir), "%s/src/internal", temp_dir);
    REQUIRE(std::filesystem::create_directories(source_dir));

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", temp_dir);
    write_text_file(manifest_path,
                    "{\n"
                    "  \"name\": \"tree-pkg\",\n"
                    "  \"version\": \"1.0.0\",\n"
                    "  \"main\": \"src/main.vj\"\n"
                    "}\n");
    char main_path[512];
    snprintf(main_path, sizeof(main_path), "%s/src/main.vj", temp_dir);
    write_text_file(main_path, "import helper from \"tree-pkg/src/internal/helper\";\n");
    char helper_path[512];
    snprintf(helper_path, sizeof(helper_path), "%s/helper.vj", source_dir);
    write_text_file(helper_path, "export func value() -> int { return 7; }\n");
    char asset_path[512];
    snprintf(asset_path, sizeof(asset_path), "%s/template.html", temp_dir);
    write_text_file(asset_path, "<main>tree</main>\n");

    char registry_dir[512];
    snprintf(registry_dir, sizeof(registry_dir), "%s/registry", temp_dir);
    VJRegistryConfig registry_config = {};
    char registry_url[512];
    snprintf(registry_url, sizeof(registry_url), "file://%s", registry_dir);
    registry_config.url = registry_url;
    VJPackageRegistry registry = {};
    registry.config = registry_config;
    registry.arena = arena;

    VJPackageLoadResult const load = package_load_manifest(arena, manifest_path);
    REQUIRE((load.error) == (VJPackageLoadError::NONE));
    VJPackage* package = load.value;
    REQUIRE((package) != nullptr);
    VJRegistryPublishResult const published = registry_publish_package(&registry, package, temp_dir);
    REQUIRE(published.value);
    REQUIRE((published.error) == (VJRegistryPublishError::NONE));

    char published_helper[512];
    snprintf(published_helper, sizeof(published_helper), "%s/tree-pkg/src/internal/helper.vj",
             registry_dir);
    char published_asset[512];
    snprintf(published_asset, sizeof(published_asset), "%s/tree-pkg/template.html", registry_dir);
    char published_npm_manifest[512];
    snprintf(published_npm_manifest, sizeof(published_npm_manifest), "%s/tree-pkg/package.json",
             registry_dir);
    REQUIRE(path_exists(published_helper));
    REQUIRE(path_exists(published_asset));
    REQUIRE(path_exists(published_npm_manifest));

    remove_temp_dir(temp_dir);
    arena_destroy(arena);
}

// ============================================================================
// Version String Tests
// ============================================================================

TEST_CASE("package_version_to_string_simple") {
    Arena* arena = arena_create(1024);
    REQUIRE((arena) != nullptr);

    VJVersion const v = {1, 2, 3, nullptr, 0, nullptr, 0};
    VJVersionToStringResult const formatted = version_to_string(&v, arena);
    REQUIRE((formatted.error) == (VJVersionToStringError::NONE));
    const char* str = formatted.value;
    REQUIRE((str) != nullptr);
    REQUIRE(strcmp((str), ("1.2.3")) == 0);
    
    arena_destroy(arena);
}

TEST_CASE("package_version_to_string_with_prerelease") {
    Arena* arena = arena_create(1024);
    REQUIRE((arena) != nullptr);

    VJVersion const v = {1, 0, 0, "alpha", 5, nullptr, 0};
    VJVersionToStringResult const formatted = version_to_string(&v, arena);
    REQUIRE((formatted.error) == (VJVersionToStringError::NONE));
    const char* str = formatted.value;
    REQUIRE((str) != nullptr);
    REQUIRE(strcmp((str), ("1.0.0-alpha")) == 0);
    
    arena_destroy(arena);
}

TEST_CASE("package_version_to_string_result_classifies_failures") {
    Arena* arena = arena_create(1024);
    REQUIRE((arena) != nullptr);

    VJVersionToStringResult const invalid_version = version_to_string(nullptr, arena);
    REQUIRE((invalid_version.error) == (VJVersionToStringError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_version.message), ("version and arena are required")) == 0);

    VJVersion const version = {1, 0, 0, nullptr, 0, nullptr, 0};
    VJVersionToStringResult const invalid_arena = version_to_string(&version, nullptr);
    REQUIRE((invalid_arena.error) == (VJVersionToStringError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_arena.message), ("version and arena are required")) == 0);

    arena_destroy(arena);
}

TEST_CASE("package_constraint_to_string_caret") {
    Arena* arena = arena_create(1024);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintParseResult const parsed = version_constraint_parse("^1.2.3", 6, arena);
    REQUIRE((parsed.error) == (VJVersionConstraintParseError::NONE));
    VJVersionConstraint const* c = parsed.value;
    VJVersionConstraintToStringResult const formatted =
        version_constraint_to_string(c, arena);
    REQUIRE((formatted.error) == (VJVersionConstraintToStringError::NONE));
    const char* str = formatted.value;
    REQUIRE((str) != nullptr);
    REQUIRE(strcmp((str), ("^1.2.3")) == 0);
    
    arena_destroy(arena);
}

TEST_CASE("package_constraint_to_string_result_classifies_failures") {
    Arena* arena = arena_create(1024);
    REQUIRE((arena) != nullptr);

    VJVersionConstraintToStringResult const invalid_constraint =
        version_constraint_to_string(nullptr, arena);
    REQUIRE((invalid_constraint.error) == (VJVersionConstraintToStringError::INVALID_ARGUMENT));
    REQUIRE(strcmp((invalid_constraint.message), ("version constraint and arena are required")) == 0);

    VJVersionConstraint const unknown_operator = {
        static_cast<VJVersionOp>(999), {1, 0, 0, nullptr, 0, nullptr, 0}, nullptr};
    VJVersionConstraintToStringResult const invalid_format =
        version_constraint_to_string(&unknown_operator, arena);
    REQUIRE((invalid_format.error) == (VJVersionConstraintToStringError::INVALID_FORMAT));
    REQUIRE(strcmp((invalid_format.message), ("version constraint has an unknown operator")) == 0);

    VJVersionConstraintToStringResult const invalid_arena =
        version_constraint_to_string(&unknown_operator, nullptr);
    REQUIRE((invalid_arena.error) == (VJVersionConstraintToStringError::INVALID_ARGUMENT));

    arena_destroy(arena);
}

// ============================================================================
// Main Test Runner
// ============================================================================

#if defined(__clang__)
#pragma clang diagnostic pop
#endif
