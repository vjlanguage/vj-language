#pragma once

#include "package_manifest.hpp"
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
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
    void record_resolution(const char* project_root, const char* importer,
                           const char* specifier, const char* target);
    VjResolutionInputs snapshot_inputs();
private:
    std::mutex mutex_;
    std::string standalone_root_;
    std::set<std::tuple<std::string, std::string, std::string, std::string>> edges_;
    std::unordered_map<std::string, std::string> admitted_roots_;
    std::unordered_map<std::string, std::shared_ptr<const VjPackageManifest>> manifests_;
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
