#include "package_resolver.hpp"

#include <cstring>
#include <filesystem>

namespace {
namespace fs = std::filesystem;

bool exact_case(const fs::path& path, VjPackageResolutionSession& session) {
    auto location = path.root_path();
    for (const auto& component : path.relative_path()) {
        if (component == ".") continue;
        if (component == "..") { location = location.parent_path(); continue; }
        if (!session.directory_contains_exact(location, component)) return false;
        location /= component;
    }
    return true;
}

bool canonical_path(const fs::path& spelling, fs::path& output, bool directory,
                    VjPackageResolutionSession& session) {
    std::error_code error;
    const auto absolute = fs::absolute(spelling, error);
    if (error || !exact_case(absolute, session)) return false;
    const auto candidate = fs::canonical(absolute, error);
    if (error) return false;
    const bool expected_kind = directory ? fs::is_directory(candidate, error)
                                         : fs::is_regular_file(candidate, error);
    if (error || !expected_kind) return false;
    output = candidate;
    return true;
}

bool contains(const fs::path& root, const fs::path& path) {
    auto current = path.begin();
    for (auto part = root.begin(); part != root.end(); ++part, ++current) {
        if (current == path.end() || *part != *current) return false;
    }
    return true;
}

bool copy_path(const fs::path& path, char* output, std::size_t capacity) {
    const auto bytes = path.string();
    if (bytes.size() >= capacity) return false;
    std::memcpy(output, bytes.c_str(), bytes.size() + 1);
    return true;
}

bool manifest_presence(const fs::path& path, bool& present) {
    std::error_code error;
    const auto status = fs::symlink_status(path, error);
    if (error && error != std::errc::no_such_file_or_directory) return false;
    present = status.type() != fs::file_type::not_found;
    return true;
}

// A malformed nearest manifest is a hard failure, never permission to continue
// into an ancestor package. Workspace-only manifests are also boundaries.
int owning_manifest(VjPackageResolutionSession& session, fs::path directory,
                      fs::path& root, std::shared_ptr<const VjPackageManifest>& manifest,
                      std::vector<std::string>* visited = nullptr) {
    for (;;) {
        if (visited) visited->push_back(directory.string());
        bool present = false;
        if (!manifest_presence(directory / "vj.json", present)) return -1;
        if (present) {
            manifest = session.admit_manifest(directory.string());
            if (!manifest) return -1;
            root = directory;
            return 1;
        }
        const auto parent = directory.parent_path();
        if (parent == directory || parent.empty()) return 0;
        directory = parent;
    }
}

bool same_package(VjPackageResolutionSession& session, const fs::path& root,
                   const fs::path& target) {
    if (!contains(root, target)) return false;
    std::string target_root;
    std::shared_ptr<const VjPackageManifest> target_manifest;
    return session.nearest_manifest(target.string().c_str(), target_root, target_manifest) == 1 &&
           target_root == root.string();
}

bool source_target(VjPackageResolutionSession& session, const fs::path& root,
                    const std::string& relative, fs::path& output) {
    return canonical_path(root / relative, output, false, session) &&
           same_package(session, root, output);
}

bool checked_logical_target(VjPackageResolutionSession& session, const fs::path& root,
                            const std::string& relative, const VjPackageManifest& manifest,
                            fs::path& output) {
    if (manifest.checked_interface.empty() || manifest.checked_program.empty()) return false;
    std::string interface_path, program_path;
    if (!vj_package_checked_paths(root.string(), manifest, interface_path, program_path)) return false;
    std::error_code error;
    if (!fs::is_regular_file(interface_path, error) || error ||
        !fs::is_regular_file(program_path, error) || error) return false;
    const auto candidate = root / relative;
    const auto status = fs::symlink_status(candidate, error);
    if (status.type() != fs::file_type::not_found ||
        (error && error != std::errc::no_such_file_or_directory)) return false;
    const auto resolved = fs::weakly_canonical(candidate, error);
    if (error || !contains(root, resolved) || !same_package(session, root, resolved)) return false;
    output = resolved;
    return true;
}
} // namespace

bool VjPackageResolutionSession::directory_contains_exact(
    const std::filesystem::path& directory,
    const std::filesystem::path& component) {
    const auto key = directory.lexically_normal();
    {
        const std::lock_guard<std::mutex> lock(directory_entries_mutex_);
        const auto cached = directory_entries_.find(key);
        if (cached != directory_entries_.end() && cached->second.contains(component))
            return true;
    }

    // Refresh on misses. This preserves retry behavior when a file or
    // directory appears during a failed admission, and never caches an
    // incomplete directory read.
    constexpr std::size_t max_directories = 256;
    constexpr std::size_t max_entries = 32768;
    std::unordered_set<std::filesystem::path> entries;
    bool retain_snapshot = true;
    bool found = false;
    std::error_code error;
    std::filesystem::directory_iterator current(directory, error), end;
    if (error) return false;
    while (current != end) {
        const auto name = current->path().filename();
        found = found || name == component;
        if (retain_snapshot) {
            if (entries.size() < max_entries) {
                entries.insert(name);
            } else {
                // Keep the temporary working set bounded for unusually large
                // directories; continue as a streaming exact-case lookup.
                std::unordered_set<std::filesystem::path>().swap(entries);
                retain_snapshot = false;
            }
        }
        current.increment(error);
        if (error) return false;
    }
    if (!found) return false;
    if (!retain_snapshot) return true;

    // Bound per-generation metadata. If a source tree exceeds either limit,
    // exact-case checks continue uncached and retain the same validation path.
    const auto entry_count = entries.size();
    std::lock_guard<std::mutex> lock(directory_entries_mutex_);
    const auto cached = directory_entries_.find(key);
    const auto old_count = cached == directory_entries_.end() ? 0 : cached->second.size();
    const auto total_after_replace = directory_entry_count_ - old_count + entry_count;
    if ((cached != directory_entries_.end() || directory_entries_.size() < max_directories) &&
        total_after_replace <= max_entries) {
        if (cached == directory_entries_.end()) {
            directory_entries_.emplace(key, std::move(entries));
        } else {
            cached->second = std::move(entries);
        }
        directory_entry_count_ = total_after_replace;
    }
    return true;
}

int VjPackageResolutionSession::nearest_manifest(const char* canonical_source, std::string& root,
    std::shared_ptr<const VjPackageManifest>& manifest) {
    root.clear();
    manifest.reset();
    if (!canonical_source || !*canonical_source) return -1;
    const fs::path source(canonical_source);
    if (!source.is_absolute() || source != source.lexically_normal()) return -1;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto cached = nearest_manifests_.find(canonical_source);
        if (cached != nearest_manifests_.end()) {
            root = cached->second.root;
            manifest = cached->second.manifest;
            return cached->second.status;
        }
        const auto directory_cached = nearest_directories_.find(source.parent_path().string());
        if (directory_cached != nearest_directories_.end()) {
            root = directory_cached->second.root;
            manifest = directory_cached->second.manifest;
            nearest_manifests_.emplace(canonical_source, directory_cached->second);
            return directory_cached->second.status;
        }
    }
    fs::path owner;
    std::vector<std::string> visited;
    const auto result = owning_manifest(*this, source.parent_path(), owner, manifest, &visited);
    if (result == 1) root = owner.string();
    // Cache only an admitted manifest owner. A missing manifest is not a
    // stable authorization fact: a manifest may appear later in the same
    // session, and that nearest boundary must be observed immediately.
    if (result == 1) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const NearestManifestResult cached{result, root, manifest};
        nearest_manifests_.emplace(canonical_source, cached);
        for (const auto& directory : visited)
            nearest_directories_.emplace(directory, cached);
    }
    return result;
}

bool VjPackageResolutionSession::admit_root(const char* spelling, std::string& canonical_root) {
    if (!spelling || !*spelling) return false;
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto known = admitted_roots_.find(spelling);
    if (known != admitted_roots_.end()) { canonical_root = known->second; return true; }
    fs::path root;
    if (!canonical_path(spelling, root, true, *this)) return false;
    canonical_root = root.string();
    admitted_roots_.emplace(spelling, canonical_root);
    return true;
}

bool VjPackageResolutionSession::standalone_root(const char* entry, const char* project_root,
                                                std::string& root) {
    const std::lock_guard<std::mutex> lock(mutex_);
    fs::path source;
    if (!entry || !canonical_path(entry, source, false, *this)) return false;
    if (standalone_root_.empty()) {
        auto candidate = source.parent_path();
        fs::path project;
        if (project_root && canonical_path(project_root, project, true, *this) &&
            contains(project, source))
            candidate = project;
        standalone_root_ = candidate.string();
    }
    if (!contains(fs::path(standalone_root_), source)) return false;
    root = standalone_root_;
    return true;
}

std::shared_ptr<const VjPackageManifest>
VjPackageResolutionSession::admit_manifest(const std::string& root) {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto known = manifests_.find(root);
    if (known != manifests_.end()) return known->second;
    fs::path path;
    if (!canonical_path(fs::path(root) / "vj.json", path, false, *this) ||
        path.parent_path() != fs::path(root)) return {};
    VjPackageManifest candidate;
    std::string error;
    if (!vj_package_manifest_read(path.string(), candidate, error)) return {};
    auto value = std::make_shared<const VjPackageManifest>(std::move(candidate));
    manifests_.emplace(root, value);
    return value;
}

void VjPackageResolutionSession::record_resolution(const char* project_root, const char* importer,
                                                   const char* specifier, const char* target) {
    const std::lock_guard<std::mutex> lock(mutex_);
    edges_.emplace(project_root ? project_root : "", importer ? importer : "", specifier, target);
}

VjResolutionInputs VjPackageResolutionSession::snapshot_inputs() {
    const std::lock_guard<std::mutex> lock(mutex_);
    VjResolutionInputs result;
    for (const auto& [root, manifest] : manifests_) result.manifests.emplace(root, manifest);
    for (const auto& [project, importer, specifier, target] : edges_)
        result.edges.push_back({project, importer, specifier, target});
    return result;
}

static bool resolve_package_input(const VjPackageResolverConfig* config,
                        const char* specifier, const char* from_path,
                        char* out_path, size_t out_path_size) {
    if (!config || !specifier || !*specifier || !out_path || !out_path_size) return false;
    const std::string request(specifier);
    if (request.find('\\') != std::string::npos || request.find(':') != std::string::npos) return false;
    auto& session = *config->session;
    fs::path target;
    if (!from_path) {
        // Only the source entry may be passed as an absolute path.
        if (!canonical_path(request, target, false, session)) return false;
        std::string entry_root;
        std::shared_ptr<const VjPackageManifest> entry_manifest;
        const auto status = session.nearest_manifest(target.string().c_str(), entry_root, entry_manifest);
        if (status < 0) return false;
        std::string standalone;
        if (status == 0 && !session.standalone_root(target.c_str(), config->project_root, standalone)) return false;
        return copy_path(target, out_path, out_path_size);
    }
    fs::path from;
    if (fs::path(request).is_absolute()) return false;
    if (!canonical_path(from_path, from, false, session)) {
        std::error_code error;
        const fs::path spelling(from_path);
        if (!spelling.is_absolute()) return false;
        const auto logical = fs::weakly_canonical(spelling, error);
        if (error) return false;
        std::string logical_root;
        std::shared_ptr<const VjPackageManifest> logical_manifest;
        if (session.nearest_manifest(logical.string().c_str(), logical_root, logical_manifest) != 1 ||
            !logical_manifest || !contains(logical_root, logical)) return false;
        if (!checked_logical_target(session, logical_root,
                                    logical.lexically_relative(logical_root).string(),
                                    *logical_manifest, from)) return false;
    }
    std::string owner_root;
    std::shared_ptr<const VjPackageManifest> owner;
    const int owner_status = session.nearest_manifest(from.string().c_str(), owner_root, owner);
    if (owner_status < 0) return false;
    const bool has_owner = owner_status == 1;
    if (request.starts_with("./") || request.starts_with("../")) {
        auto relative = request;
        if (!relative.ends_with(".vj")) relative += ".vj";
        const auto candidate = from.parent_path() / relative;
        if (!canonical_path(candidate, target, false, session) &&
            (!has_owner || !checked_logical_target(
                session, owner_root, candidate.lexically_normal().lexically_relative(owner_root).string(),
                *owner, target))) return false;
        if (has_owner) {
            if (!same_package(session, fs::path(owner_root), target)) return false;
        } else {
            // Standalone private imports have an explicit project root, or the
            // entry directory when no containing project root was supplied.
            std::string admitted_root;
            if (!session.standalone_root(from.c_str(), config->project_root, admitted_root)) return false;
            const fs::path root(admitted_root);
            std::string unexpected;
            std::shared_ptr<const VjPackageManifest> nested;
            if (!contains(root, target) ||
                session.nearest_manifest(target.string().c_str(), unexpected, nested) != 0) return false;
        }
        return copy_path(target, out_path, out_path_size);
    }
    if (!has_owner || owner->name.empty()) return false;
    const auto scope_slash = request.front() == '@' ? request.find('/') : 0;
    if (request.front() == '@' && scope_slash == std::string::npos) return false;
    const auto slash = request.find('/', request.front() == '@' ? scope_slash + 1 : 0);
    const auto alias = request.substr(0, slash);
    const auto public_name = slash == std::string::npos ? "." : "./" + request.substr(slash + 1);
    if (public_name.ends_with('/') || alias == "std" || alias == "intrinsic") return false;
    auto dependency = owner;
    auto dependency_root = fs::path(owner_root);
    if (alias != owner->name) {
        const auto binding = owner->dependencies.find(alias);
        if (binding == owner->dependencies.end()) return false;
        std::string root;
        if (!session.admit_root((fs::path(owner_root) / binding->second).c_str(), root)) return false;
        dependency_root = fs::path(root);
        dependency = session.admit_manifest(root);
        if (!dependency || dependency->name != alias) return false;
        const auto pinned = owner->installed_versions.find(alias);
        if (pinned != owner->installed_versions.end() && dependency->version != pinned->second) return false;
        // A containing workspace bounds local dependency authority. Workspace
        // membership itself never supplies an undeclared dependency binding.
        auto parent = fs::path(owner_root).parent_path();
        while (!parent.empty()) {
            bool present = false;
            if (!manifest_presence(parent / "vj.json", present)) return false;
            if (present) {
                auto ancestor = session.admit_manifest(parent.string());
                if (!ancestor) return false;
                if (ancestor->workspace) {
                    if (!contains(parent, dependency_root)) return false;
                    break;
                }
            }
            const auto next = parent.parent_path();
            if (next == parent) break;
            parent = next;
        }
    }
    const auto exported = dependency->exports.find(public_name);
    return exported != dependency->exports.end() &&
           (source_target(session, dependency_root, exported->second, target) ||
            checked_logical_target(session, dependency_root, exported->second,
                                   *dependency, target)) &&
           copy_path(target, out_path, out_path_size);
}

bool vj_package_resolve(const VjPackageResolverConfig* config,
                        const char* specifier, const char* from_path,
                        char* out_path, size_t out_path_size) {
    if (!config) return false;
    VjPackageResolutionSession local;
    auto selected = *config;
    if (!selected.session) selected.session = &local;
    if (!resolve_package_input(&selected, specifier, from_path, out_path, out_path_size)) return false;
    selected.session->record_resolution(selected.project_root, from_path, specifier, out_path);
    return true;
}
