#pragma once

#include "package_manifest.hpp"
#include <cstddef>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <tuple>
#include <set>

struct VjResolutionEdge {
    std::string project_root;
    std::string importer;
    std::string specifier;
    std::string target;
};

struct VjResolutionInputs {
    std::vector<VjResolutionEdge> edges;
    std::map<std::string, std::shared_ptr<const VjPackageManifest>> manifests;
};

// Successful manifest snapshots are immutable and retained by one compiler
// generation. Failed admissions are never cached. Inputs remain stable for the
// lifetime of that generation; a fresh compilation gets a fresh session.
class VjPackageResolutionSession {
public:
    bool admit_root(const char* spelling, std::string& canonical_root);
    // Same nearest-owner rule used by source import resolution. Returns -1
    // for invalid ownership, 0 for no manifest, and 1 for an admitted owner.
    int nearest_manifest(const char* canonical_source, std::string& root,
                         std::shared_ptr<const VjPackageManifest>& manifest);
    std::shared_ptr<const VjPackageManifest> admit_manifest(const std::string& root);
    bool standalone_root(const char* entry, const char* project_root, std::string& root);
    bool directory_contains_exact(const std::filesystem::path& directory,
                                  const std::filesystem::path& component);
    void record_resolution(const char* project_root, const char* importer,
                           const char* specifier, const char* target);
    VjResolutionInputs snapshot_inputs();
private:
    struct NearestManifestResult {
        int status = 0;
        std::string root;
        std::shared_ptr<const VjPackageManifest> manifest;
    };
    std::mutex mutex_;
    std::string standalone_root_;
    std::set<std::tuple<std::string, std::string, std::string, std::string>> edges_;
    std::unordered_map<std::string, std::string> admitted_roots_;
    std::unordered_map<std::string, std::shared_ptr<const VjPackageManifest>> manifests_;
    // A compilation session has immutable filesystem inputs. Reusing the
    // nearest-owner result avoids repeating the parent-directory stat walk for
    // every imported body while retaining fail-closed admission semantics.
    std::unordered_map<std::string, NearestManifestResult> nearest_manifests_;
    // Cache the same result at the directory boundary. A source-path cache
    // still repeats the walk when many modules share one directory; this
    // session-local cache removes that duplicate filesystem work without
    // retaining source contents or weakening manifest admission.
    std::unordered_map<std::string, NearestManifestResult> nearest_directories_;
    // Successful source resolution repeatedly checks the exact spelling of
    // common path components. Keep bounded, generation-local directory
    // snapshots so shared ancestors are enumerated once. Misses are refreshed
    // and filesystem canonicalization still validates every complete path.
    std::mutex directory_entries_mutex_;
    std::unordered_map<std::filesystem::path,
        std::unordered_set<std::filesystem::path>> directory_entries_;
    std::size_t directory_entry_count_ = 0;
};

struct VjPackageResolverConfig {
    const char* project_root;
    const char* const* search_paths;
    size_t search_path_count;
    VjPackageResolutionSession* session = nullptr;
};

// One resolution owner for declared public imports and private relative imports.
// Search-path fields are retired authority: they never grant package access.
// A null importing source is an entry admission, not an absolute-import bypass.
bool vj_package_resolve(const VjPackageResolverConfig* config,
                        const char* specifier, const char* from_path,
                        char* out_path, size_t out_path_size);
