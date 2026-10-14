#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>

// Admission state belongs to one compiler session. No module source or failed
// lookup is retained here. Inputs must remain stable during that session.
class VjPackageResolutionSession {
public:
    bool admit_root(const char* spelling, std::string& canonical_root);
private:
    std::mutex mutex_;
    std::unordered_map<std::string, std::string> admitted_roots_;
};

struct VjPackageResolverConfig {
    const char* project_root;
    const char* const* search_paths;
    size_t search_path_count;
    VjPackageResolutionSession* session = nullptr;
};

// Resolve a package specifier to a VJ source entry. The resolver owns package
// name/subpath parsing, nearest-node_modules lookup, manifest entry selection,
// and package-root path safety. It does not own module cache or language
// semantics.
bool vj_package_resolve(const VjPackageResolverConfig* config,
                        const char* specifier,
                        const char* from_path,
                        char* out_path,
                        size_t out_path_size);
