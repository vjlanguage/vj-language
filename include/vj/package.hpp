/**
 * @file package.h
 * @brief Package manager for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module implements the package manager for vjlanguage, supporting:
 * - Package manifest (vj.json) parsing
 * - Dependency resolution with version constraints
 * - Package installation and removal
 * - Package registry integration
 * - Lock file generation (vj.lock)
 * 
 * Package Manifest Format (vj.json):
 * {
 *   "name": "my-package",
 *   "version": "1.0.0",
 *   "description": "My awesome package",
 *   "main": "src/main.vj",
 *   "author": "John Doe",
 *   "license": "MIT",
 *   "dependencies": {
 *     "some-package": "^1.0.0",
 *     "other-package": ">=2.0.0 <3.0.0"
 *   },
 *   "devDependencies": {
 *     "test-framework": "~1.2.0"
 *   }
 * }
 */

#ifndef VJ_PACKAGE_HPP
#define VJ_PACKAGE_HPP

#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VJPackage;
struct VJPackageManager;
struct VJPackageRegistry;
struct VJDependency;
struct VJVersion;
struct VJVersionConstraint;
struct VJLockFile;

// ============================================================================
// Package Manifest Result
// ============================================================================

/**
 * @brief Failure classification for loading a package manifest.
 */
enum class VJPackageLoadError : int {
    NONE,
    INVALID_ARGUMENT,
    NOT_FOUND,
    READ_FAILED,
    INVALID_MANIFEST,
    OUT_OF_MEMORY,
};

/**
 * @brief Structured result for package manifest loading.
 *
 * `value` is non-null only when `error == VJPackageLoadError::NONE`.
 * The pointed-to package and error message are owned by the supplied arena
 * or by static storage, respectively.
 */
struct VJPackageLoadResult {
    VJPackage* value;
    VJPackageLoadError error;
    const char* message;
};

/**
 * @brief Failure classification for saving a package manifest.
 */
enum class VJPackageSaveError : int {
    NONE,
    INVALID_ARGUMENT,
    OPEN_FAILED,
    WRITE_FAILED,
    CONSTRAINT_FORMAT_FAILED,
};

/**
 * @brief Structured result for package manifest saving.
 */
struct VJPackageSaveResult {
    VJPackageSaveError error;
    const char* message;
};

/**
 * @brief Failure classification for loading a lock file.
 */
enum class VJLockfileLoadError : int {
    NONE,
    INVALID_ARGUMENT,
    NOT_FOUND,
    OPEN_FAILED,
    INVALID_LOCKFILE,
    OUT_OF_MEMORY,
};

/**
 * @brief Structured result for lock file loading.
 */
struct VJLockfileLoadResult {
    VJLockFile* value;
    VJLockfileLoadError error;
    const char* message;
};

/**
 * @brief Failure classification for saving a lock file.
 */
enum class VJLockfileSaveError : int {
    NONE,
    INVALID_ARGUMENT,
    OPEN_FAILED,
    WRITE_FAILED,
};

/**
 * @brief Structured result for lock file saving.
 */
struct VJLockfileSaveResult {
    VJLockfileSaveError error;
    const char* message;
};

/**
 * @brief Failure classification for initializing a package project.
 */
enum class VJPackageInitError : int {
    NONE,
    INVALID_ARGUMENT,
    ALLOCATION_FAILED,
    SAVE_FAILED,
};

/**
 * @brief Structured result for package project initialization.
 *
 * `value` is non-null only when `error == VJPackageInitError::NONE`.
 */
struct VJPackageInitResult {
    VJPackage* value;
    VJPackageInitError error;
    const char* message;
};

/**
 * @brief Failure classification for installing package dependencies.
 */
enum class VJPackageInstallError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    LOCKFILE_LOAD_FAILED,
    FROZEN_LOCKFILE_MISSING,
    FROZEN_MANIFEST_MISMATCH,
    PREINSTALL_FAILED,
    DEPENDENCY_INSTALL_FAILED,
    LOCKFILE_CREATE_FAILED,
    LOCKFILE_GRAPH_FAILED,
    LOCKFILE_SAVE_FAILED,
    POSTINSTALL_FAILED,
};

/**
 * @brief Structured result for package dependency installation.
 *
 * `value` is true only when `error == VJPackageInstallError::NONE`.
 */
struct VJPackageInstallResult {
    bool value;
    VJPackageInstallError error;
    const char* message;
};

/**
 * @brief Failure classification for adding a package dependency.
 */
enum class VJPackageAddError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    NAME_ALLOCATION_FAILED,
    CONSTRAINT_PARSE_FAILED,
    CONSTRAINT_ALLOCATION_FAILED,
    DEPENDENCY_ALLOCATION_FAILED,
    MANIFEST_SAVE_FAILED,
    INSTALL_FAILED,
};

/**
 * @brief Structured result for adding and installing a package dependency.
 *
 * `value` is true only when `error == VJPackageAddError::NONE`.
 */
struct VJPackageAddResult {
    bool value;
    VJPackageAddError error;
    const char* message;
};

/**
 * @brief Failure classification for removing a package dependency.
 */
enum class VJPackageRemoveError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    NOT_FOUND,
    MANIFEST_SAVE_FAILED,
};

/**
 * @brief Structured result for removing a package dependency.
 *
 * `value` is true only when `error == VJPackageRemoveError::NONE`.
 */
struct VJPackageRemoveResult {
    bool value;
    VJPackageRemoveError error;
    const char* message;
};

/**
 * @brief Failure classification for updating package dependencies.
 */
enum class VJPackageUpdateError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    PACKAGE_NOT_FOUND,
    DEPENDENCY_UPDATE_FAILED,
    LOCKFILE_CREATE_FAILED,
    LOCKFILE_GRAPH_FAILED,
    LOCKFILE_SAVE_FAILED,
};

/**
 * @brief Structured result for updating package dependencies.
 *
 * `value` is true only when `error == VJPackageUpdateError::NONE`.
 */
struct VJPackageUpdateResult {
    bool value;
    VJPackageUpdateError error;
    const char* message;
};

/**
 * @brief Failure classification for publishing a package.
 */
enum class VJPackagePublishError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    REGISTRY_UNCONFIGURED,
    PUBLISH_FAILED,
};

/**
 * @brief Structured result for publishing a package.
 *
 * `value` is true only when `error == VJPackagePublishError::NONE`.
 */
struct VJPackagePublishResult {
    bool value;
    VJPackagePublishError error;
    const char* message;
};

/**
 * @brief Failure classification for publishing a package to a registry.
 */
enum class VJRegistryPublishError : int {
    NONE,
    INVALID_ARGUMENT,
    UNSUPPORTED_REGISTRY,
    REGISTRY_DIRECTORY_FAILED,
    EXISTING_PACKAGE_REMOVE_FAILED,
    PACKAGE_DIRECTORY_FAILED,
    SOURCE_COPY_FAILED,
    MANIFEST_SAVE_FAILED,
    MAIN_FILE_MISSING,
};

/**
 * @brief Structured result for a low-level registry publish.
 *
 * `value` is true only when `error == VJRegistryPublishError::NONE`.
 */
struct VJRegistryPublishResult {
    bool value;
    VJRegistryPublishError error;
    const char* message;
};

/**
 * @brief Failure classification for running a package script.
 */
enum class VJPackageRunError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    NO_SCRIPTS,
    SCRIPT_NOT_FOUND,
    EXECUTION_FAILED,
};

/**
 * @brief Structured result for running a package script.
 *
 * `value` is true only when the script exits with code zero.
 */
struct VJPackageRunResult {
    bool value;
    int exit_code;
    VJPackageRunError error;
    const char* message;
};

/**
 * @brief Failure classification for listing installed packages.
 */
enum class VJPackageListError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
    PACKAGE_SCAN_FAILED,
    INSTALLED_MANIFEST_LOAD_FAILED,
};

/**
 * @brief Structured result for listing installed packages.
 */
struct VJPackageListResult {
    bool value;
    size_t packages_listed;
    VJPackageListError error;
    const char* message;
};

/**
 * @brief Failure classification for checking outdated packages.
 */
enum class VJPackageOutdatedError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
};

/**
 * @brief Structured result for an outdated-package check.
 */
struct VJPackageOutdatedResult {
    bool value;
    size_t outdated_count;
    VJPackageOutdatedError error;
    const char* message;
};

/**
 * @brief Failure classification for auditing package dependencies.
 */
enum class VJPackageAuditError : int {
    NONE,
    INVALID_ARGUMENT,
    MANIFEST_LOAD_FAILED,
};

/**
 * @brief Structured result for a package vulnerability audit.
 */
struct VJPackageAuditResult {
    bool value;
    int vulnerability_count;
    int packages_scanned;
    VJPackageAuditError error;
    const char* message;
};

/**
 * @brief Failure classification for cleaning the package cache.
 */
enum class VJPackageCacheCleanError : int {
    NONE,
    INVALID_ARGUMENT,
    CACHE_SCAN_FAILED,
    CACHE_REMOVE_FAILED,
    CACHE_RECREATE_FAILED,
};

/**
 * @brief Structured result for cleaning the package cache.
 */
struct VJPackageCacheCleanResult {
    bool value;
    size_t removed_entries;
    VJPackageCacheCleanError error;
    const char* message;
};

// ============================================================================
// Semantic Version
// ============================================================================

/**
 * @brief Semantic version (major.minor.patch[-prerelease][+build])
 */
struct VJVersion {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
    const char* prerelease;     // NULL if no prerelease
    size_t prerelease_length;
    const char* build;          // NULL if no build metadata
    size_t build_length;
};

/**
 * @brief Version constraint operator
 */
enum class VJVersionOp : int {
    VERSION_OP_EQ,          // = (exact version)
    VERSION_OP_GT,          // >
    VERSION_OP_GE,          // >=
    VERSION_OP_LT,          // <
    VERSION_OP_LE,          // <=
    VERSION_OP_CARET,       // ^ (compatible with major)
    VERSION_OP_TILDE,       // ~ (compatible with minor)
    VERSION_OP_STAR,        // * (any version)
};

/**
 * @brief Single version constraint
 */
struct VJVersionConstraint {
    VJVersionOp op;
    VJVersion version;
    VJVersionConstraint* next;  // For compound constraints (AND)
};

/**
 * @brief Failure classification for parsing a version constraint.
 */
enum class VJVersionConstraintParseError : int {
    NONE,
    INVALID_ARGUMENT,
    INVALID_FORMAT,
    ALLOCATION_FAILED,
};

/**
 * @brief Structured result for parsing a version constraint.
 *
 * `value` is non-null only when `error == VJVersionConstraintParseError::NONE`.
 */
struct VJVersionConstraintParseResult {
    VJVersionConstraint* value;
    VJVersionConstraintParseError error;
    const char* message;
};

// ============================================================================
// Package Dependency
// ============================================================================

/**
 * @brief Dependency type
 */
enum class VJDependencyType : int {
    DEP_RUNTIME,            // Normal runtime dependency
    DEP_DEV,                // Development-only dependency
    DEP_PEER,               // Peer dependency
    DEP_OPTIONAL,           // Optional dependency
};

/**
 * @brief Package dependency
 */
struct VJDependency {
    const char* name;
    size_t name_length;
    VJVersionConstraint* constraint;
    VJDependencyType type;
    bool is_resolved;
    VJPackage* resolved_package;    // After resolution
};

// ============================================================================
// Package Structure
// ============================================================================

/**
 * @brief Package manifest
 */
struct VJPackage {
    // Package identification
    const char* name;
    size_t name_length;
    VJVersion version;
    
    // Package metadata
    const char* description;
    size_t description_length;
    const char* main;               // Entry point file
    size_t main_length;
    const char* author;
    size_t author_length;
    const char* license;
    size_t license_length;
    const char* repository;
    size_t repository_length;
    const char* homepage;
    size_t homepage_length;
    
    // Keywords for search
    const char** keywords;
    size_t keyword_count;
    
    // Dependencies
    VJDependency* dependencies;
    size_t dependency_count;
    VJDependency* dev_dependencies;
    size_t dev_dependency_count;
    VJDependency* peer_dependencies;
    size_t peer_dependency_count;
    
    // Scripts
    HashTable* scripts;             // name -> command
    
    // Package location
    const char* path;               // Path to package directory
    size_t path_length;
    bool is_local;                  // true if local package
    
    // Memory management
    Arena* arena;
};

// ============================================================================
// Lock File Entry
// ============================================================================

/**
 * @brief Lock file entry for a resolved package
 */
struct VJLockEntry {
    const char* name;
    size_t name_length;
    VJVersion version;
    const char* resolved_url;       // URL or path to package
    size_t resolved_url_length;
    const char* integrity;          // Hash for verification
    size_t integrity_length;
    const char** dependencies;      // Names of direct dependencies
    size_t dependency_count;
};

/**
 * @brief Lock file (vj.lock)
 */
struct VJLockFile {
    VJLockEntry* entries;
    size_t entry_count;
    const char* lockfile_version;
    Arena* arena;
};

// ============================================================================
// Package Registry
// ============================================================================

/**
 * @brief Registry configuration
 */
struct VJRegistryConfig {
    const char* url;                // Registry URL
    const char* artifact_origin;    // Trusted HTTPS origin for signed artifact redirects
    const char* auth_token;         // Future auth token hook; Stage 9 vjpm CLI does not wire auth yet
    bool use_cache;                 // Use local cache
    const char* cache_dir;          // Cache directory
    int timeout_ms;                 // Request timeout
};

/**
 * @brief Package registry client
 */
struct VJPackageRegistry {
    VJRegistryConfig config;
    HashTable* cache;               // Package cache
    Arena* arena;
};

// ============================================================================
// Package Manager
// ============================================================================

/**
 * @brief Package manager configuration
 */
struct VJPackageManagerConfig {
    const char* project_root;       // Project root directory
    const char* packages_dir;       // Where to install packages (default: vj_packages)
    const char* global_dir;         // Global packages directory
    VJRegistryConfig* registries;   // Array of registries
    size_t registry_count;
    bool save_exact;                // Save exact versions in manifest
    bool production;                // Install production deps only
    bool frozen_lockfile;           // Don't modify lock file
};

/**
 * @brief Package manager
 */
struct VJPackageManager {
    VJPackageManagerConfig config;
    VJPackage* project;             // Current project manifest
    VJLockFile* lockfile;           // Current lock file
    HashTable* installed;           // Installed packages cache
    VJPackageRegistry** registries;
    size_t registry_count;
    Arena* arena;
    
    // Error handling
    const char* last_error;
};

/**
 * @brief Failure classification for creating a package manager.
 */
enum class VJPackageManagerCreateError : int {
    NONE,
    INVALID_ARGUMENT,
    ALLOCATION_FAILED,
    REGISTRY_CONFIGURATION_FAILED,
    INSTALLED_CACHE_ALLOCATION_FAILED,
};

/**
 * @brief Structured result for package-manager creation.
 */
struct VJPackageManagerCreateResult {
    VJPackageManager* value;
    VJPackageManagerCreateError error;
    const char* message;
};

// ============================================================================
// Version API
// ============================================================================

/**
 * @brief Failure classification for parsing a version string.
 */
enum class VJVersionParseError : int {
    NONE,
    INVALID_ARGUMENT,
    INVALID_FORMAT,
};

/**
 * @brief Structured result for parsing a version string.
 *
 * `error == VJVersionParseError::NONE` means that `value` contains the parsed
 * version. Error messages are static storage and are null on success.
 */
struct VJVersionParseResult {
    VJVersion value;
    VJVersionParseError error;
    const char* message;
};

/**
 * @brief Failure classification for formatting a version string.
 */
enum class VJVersionToStringError : int {
    NONE,
    INVALID_ARGUMENT,
    INVALID_FORMAT,
    ALLOCATION_FAILED,
};

/**
 * @brief Structured result for formatting a version string.
 *
 * `value` is non-null only when `error == VJVersionToStringError::NONE`.
 */
struct VJVersionToStringResult {
    const char* value;
    VJVersionToStringError error;
    const char* message;
};

/**
 * @brief Parse a version string
 * @param str Version string (e.g., "1.2.3", "1.0.0-beta.1")
 * @param len Length of string
 * @return Structured parse result
 */
VJVersionParseResult version_parse(const char* str, size_t len);

/**
 * @brief Compare two versions
 * @return -1 if a < b, 0 if equal, 1 if a > b
 */
int version_compare(const VJVersion* a, const VJVersion* b);

/**
 * @brief Check if version matches constraint
 */
bool version_satisfies(const VJVersion* version, const VJVersionConstraint* constraint);

/**
 * @brief Parse a version constraint string
 * @param str Constraint string (e.g., "^1.0.0", ">=1.0.0 <2.0.0")
 * @param len Length of string
 * @param arena Memory arena
 * @return Structured constraint parse result
 */
VJVersionConstraintParseResult version_constraint_parse(const char* str, size_t len,
                                                        Arena* arena);

/**
 * @brief Convert version to string
 * @return Structured formatting result
 */
VJVersionToStringResult version_to_string(const VJVersion* version, Arena* arena);

/**
 * @brief Convert constraint to string
 * @return Structured formatting result
 */
enum class VJVersionConstraintToStringError : int {
    NONE,
    INVALID_ARGUMENT,
    INVALID_FORMAT,
    ALLOCATION_FAILED,
};

struct VJVersionConstraintToStringResult {
    const char* value;
    VJVersionConstraintToStringError error;
    const char* message;
};

VJVersionConstraintToStringResult version_constraint_to_string(
    const VJVersionConstraint* constraint, Arena* arena);

// ============================================================================
// Package API
// ============================================================================

/**
 * @brief Failure classification for creating an empty package.
 */
enum class VJPackageCreateError : int {
    NONE,
    INVALID_ARGUMENT,
    PACKAGE_ALLOCATION_FAILED,
    NAME_ALLOCATION_FAILED,
    SCRIPT_TABLE_ALLOCATION_FAILED,
};

/**
 * @brief Structured result for creating an empty package.
 *
 * `value` is non-null only when `error == VJPackageCreateError::NONE`.
 */
struct VJPackageCreateResult {
    VJPackage* value;
    VJPackageCreateError error;
    const char* message;
};

VJPackageCreateResult package_create(Arena* arena, const char* name, size_t name_len);

/**
 * @brief Free a package
 */
void package_free(VJPackage* package);

/**
 * @brief Load package from manifest file (vj.json)
 */
VJPackageLoadResult package_load_manifest(Arena* arena, const char* path);

/**
 * @brief Save package manifest to file
 */
VJPackageSaveResult package_save_manifest(const VJPackage* package, const char* path);

/**
 * @brief Add a dependency to a package
 * @return Structured dependency-add result
 */
enum class VJPackageDependencyAddError : int {
    NONE,
    INVALID_ARGUMENT,
    ALLOCATION_FAILED,
};

struct VJPackageDependencyAddResult {
    bool value;
    VJPackageDependencyAddError error;
    const char* message;
};

VJPackageDependencyAddResult package_add_dependency(VJPackage* package, VJDependency* dep,
                                                    Arena* arena);

/**
 * @brief Failure classification for dependency lookup.
 */
enum class VJPackageDependencyLookupError : int {
    NONE,
    INVALID_ARGUMENT,
    NOT_FOUND,
};

/**
 * @brief Structured result for dependency lookup.
 */
struct VJPackageDependencyLookupResult {
    VJDependency* value;
    VJPackageDependencyLookupError error;
    const char* message;
};

/**
 * @brief Get a dependency by name
 * @return Structured dependency lookup result
 */
VJPackageDependencyLookupResult package_get_dependency(VJPackage* package, const char* name,
                                                       size_t len);

// ============================================================================
// Lock File API
// ============================================================================

/**
 * @brief Failure classification for creating a new lock file.
 */
enum class VJLockfileCreateError : int {
    NONE,
    INVALID_ARGUMENT,
    ALLOCATION_FAILED,
};

/**
 * @brief Structured result for creating a new lock file.
 *
 * `value` is non-null only when `error == VJLockfileCreateError::NONE`.
 */
struct VJLockfileCreateResult {
    VJLockFile* value;
    VJLockfileCreateError error;
    const char* message;
};

VJLockfileCreateResult lockfile_create(Arena* arena);

/**
 * @brief Load lock file from disk
 */
VJLockfileLoadResult lockfile_load(Arena* arena, const char* path);

/**
 * @brief Save lock file to disk
 */
VJLockfileSaveResult lockfile_save(const VJLockFile* lockfile, const char* path);

/**
 * @brief Failure classification for adding an entry to a lock file.
 */
enum class VJLockfileEntryAddError : int {
    NONE,
    INVALID_ARGUMENT,
    ALLOCATION_FAILED,
};

/**
 * @brief Structured result for adding an entry to a lock file.
 *
 * `value` is true only when `error == VJLockfileEntryAddError::NONE`.
 */
struct VJLockfileEntryAddResult {
    bool value;
    VJLockfileEntryAddError error;
    const char* message;
};

VJLockfileEntryAddResult lockfile_add_entry(VJLockFile* lockfile,
                                            const VJLockEntry* entry,
                                            Arena* arena);

/**
 * @brief Failure classification for looking up a lockfile entry.
 */
enum class VJLockfileEntryLookupError : int {
    NONE,
    INVALID_ARGUMENT,
    NOT_FOUND,
};

/**
 * @brief Structured result for looking up a lockfile entry.
 *
 * `value` is non-null only when `error == VJLockfileEntryLookupError::NONE`.
 */
struct VJLockfileEntryLookupResult {
    VJLockEntry* value;
    VJLockfileEntryLookupError error;
    const char* message;
};

VJLockfileEntryLookupResult lockfile_get_entry(VJLockFile* lockfile,
                                               const char* name,
                                               size_t len);

// ============================================================================
// Registry API
// ============================================================================

/**
 * @brief Stage 9 ownership note for registry-facing APIs
 *
 * These declarations are low-level implementation/future surfaces, not proof that the
 * Stage 9 `vjpm` CLI ships publish/search/login/config/private-package workflows today.
 * Until the real CLI dispatch in `src/package/vjpm.cpp` and the owner docs promote them,
 * treat registry publish/search/auth flows as not shipped Stage 9 user-facing ecosystem support.
 * This includes private/authenticated registry expectations: auth_token exists here only as a
 * low-level future hook, not as a shipped credential/login contract for the current CLI.
 */

/**
 * @brief Create a registry client
 */
VJPackageRegistry* registry_create(Arena* arena, const VJRegistryConfig* config);

/**
 * @brief Free a registry client
 */
void registry_free(VJPackageRegistry* registry);

/**
 * @brief Fetch package metadata from registry
 */
VJPackage* registry_fetch_package(VJPackageRegistry* registry, const char* name,
                                   const VJVersionConstraint* constraint);

/**
 * @brief Fetch all versions of a package
 */
VJVersion* registry_fetch_versions(VJPackageRegistry* registry, const char* name,
                                   size_t* count);

/**
 * @brief Download package tarball
 */
bool registry_download_package(VJPackageRegistry* registry, const char* name,
                               const VJVersion* version, const char* dest_path);

/**
 * @brief Publish a package to registry
 *
 * Stage 9 note: the shipped `vjpm` CLI dispatches `publish` only for the focused
 * `VJPM_REGISTRY=file://...` validation lane; shipped public-registry publish remains open.
 */
VJRegistryPublishResult registry_publish_package(VJPackageRegistry* registry,
                                                 const VJPackage* package,
                                                 const char* package_root_path);

/**
 * @brief Search packages by keyword
 *
 * Stage 9 note: the shipped `vjpm` CLI does not dispatch a public `search` command yet.
 */
VJPackage** registry_search(VJPackageRegistry* registry, const char* query,
                            size_t* result_count);

// ============================================================================
// Package Manager API
// ============================================================================

/**
 * @brief Create a package manager
 * @return Structured package-manager creation result
 */
VJPackageManagerCreateResult pm_create(Arena* arena, const VJPackageManagerConfig* config);

/**
 * @brief Free a package manager
 */
void pm_free(VJPackageManager* pm);

/**
 * @brief Initialize a new project (create vj.json)
 * @param pm Package manager
 * @param interactive If true, prompt for input
 * @return Structured initialization result
 */
VJPackageInitResult pm_init(VJPackageManager* pm, bool interactive);

/**
 * @brief Install all dependencies from manifest
 * @return Structured installation result
 */
VJPackageInstallResult pm_install(VJPackageManager* pm);

/**
 * @brief Add a dependency and install it
 * @param name Package name
 * @param constraint Version constraint (or NULL for latest)
 * @param is_dev If true, add as dev dependency
 * @return Structured add/install result
 */
VJPackageAddResult pm_add(VJPackageManager* pm, const char* name, const char* constraint,
                          bool is_dev);

/**
 * @brief Remove a dependency
 * @param name Package name
 * @return Structured remove result
 */
VJPackageRemoveResult pm_remove(VJPackageManager* pm, const char* name);

/**
 * @brief Update dependencies
 * @param package_name Specific package to update (NULL for all)
 * @return Structured update result
 */
VJPackageUpdateResult pm_update(VJPackageManager* pm, const char* package_name);

/**
 * @brief List installed packages
 * @return Structured package-list result
 */
VJPackageListResult pm_list(VJPackageManager* pm);

/**
 * @brief Run a package script
 * @param script_name Name of script to run
 * @return Structured script execution result
 */
VJPackageRunResult pm_run(VJPackageManager* pm, const char* script_name);

/**
 * @brief Publish the current project
 *
 * Stage 9 note: this low-level hook exists ahead of a shipped `vjpm publish` CLI surface and
 * should not be treated as current user-facing ecosystem support by itself.
 * @return Structured publish result
 */
VJPackagePublishResult pm_publish(VJPackageManager* pm);

/**
 * @brief Check for outdated packages
 */
VJPackageOutdatedResult pm_outdated(VJPackageManager* pm);

/**
 * @brief Audit packages for vulnerabilities
 * @return Structured audit result
 */
VJPackageAuditResult pm_audit(VJPackageManager* pm);

/**
 * @brief Clean package cache
 * @return Structured cache-clean result
 */
VJPackageCacheCleanResult pm_cache_clean(VJPackageManager* pm);

/**
 * @brief Get the last error message
 */
const char* pm_get_error(VJPackageManager* pm);

// ============================================================================
// Dependency Resolution
// ============================================================================

/**
 * @brief Dependency resolution result
 */
struct VJResolutionResult {
    VJPackage** packages;           // Resolved packages in install order
    size_t package_count;
    bool has_conflicts;
    const char* conflict_message;
};

/**
 * @brief Resolve all dependencies for a package
 * @param pm Package manager
 * @param root Root package to resolve
 * @return Resolution result
 */
VJResolutionResult* pm_resolve_dependencies(VJPackageManager* pm, VJPackage* root);

/**
 * @brief Free resolution result
 */
void resolution_result_free(VJResolutionResult* result);

// ============================================================================
// Debug/Printing
// ============================================================================

/**
 * @brief Print package information
 */
void package_print(const VJPackage* package);

/**
 * @brief Print version
 */
void version_print(const VJVersion* version);

/**
 * @brief Print dependency tree
 */
void pm_print_tree(VJPackageManager* pm);

#endif // VJ_PACKAGE_H
