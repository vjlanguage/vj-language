#include "package_resolver.hpp"

#include "package_manifest.hpp"

#include "vj/platform.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

bool is_file(const char* path) {
    return path && vj_path_is_file(path);
}

bool is_directory(const char* path) {
    if (!path || path[0] == '\0') return false;
    std::error_code error;
    return std::filesystem::is_directory(std::filesystem::path(path), error) && !error;
}

bool is_absolute(const char* path) {
    return path && (path[0] == '/' || path[0] == '\\' ||
                    (path[0] != '\0' && path[1] == ':'));
}

bool has_exact_case_from(std::filesystem::path location, const std::filesystem::path& path) {
    for (const auto& component : path) {
        if (component == ".") continue;
        std::error_code error;
        std::filesystem::directory_iterator entries(location, error);
        if (error) return false;

        bool exact_match = false;
        for (const auto& entry : entries) {
            if (entry.path().filename() == component) {
                exact_match = true;
                break;
            }
        }
        if (!exact_match) return false;
        location /= component;
    }
    return true;
}

bool has_parent_segment(const char* path) {
    if (!path) return true;
    const char* cursor = path;
    while (*cursor) {
        while (*cursor == '/') cursor++;
        const char* end = strchr(cursor, '/');
        const size_t length = end ? static_cast<size_t>(end - cursor) : strlen(cursor);
        if (length == 2 && strncmp(cursor, "..", 2) == 0) return true;
        if (!end) break;
        cursor = end + 1;
    }
    return false;
}

bool copy_path(const char* path, char* output, size_t output_size) {
    if (!path || !output || output_size == 0) return false;
    const size_t length = strlen(path);
    if (length >= output_size) return false;
    snprintf(output, output_size, "%s", path);
    return true;
}

bool append_vj_extension(char* path, size_t path_size) {
    if (!path || path_size == 0) return false;
    const size_t length = strlen(path);
    if (length >= 3 && strcmp(path + length - 3, ".vj") == 0) return true;
    if (length + 3 >= path_size) return false;
    memcpy(path + length, ".vj", 4);
    return true;
}

bool try_source(VjPackageResolutionSession& session, const char* package_root, const char* relative_entry,
                char* out_path, size_t out_path_size) {
    if (!package_root || !relative_entry || relative_entry[0] == '\0' ||
        is_absolute(relative_entry) || has_parent_segment(relative_entry)) {
        return false;
    }

    char candidate[2048];
    const int length = snprintf(candidate, sizeof(candidate), "%s/%s", package_root, relative_entry);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(candidate)) return false;
    if (!append_vj_extension(candidate, sizeof(candidate))) return false;
    std::string canonical_root;
    if (!session.admit_root(package_root, canonical_root)) return false;
    const std::filesystem::path suffix(candidate + std::strlen(package_root) + 1);
    if (!has_exact_case_from(canonical_root, suffix) || !is_file(candidate)) return false;
    return copy_path(candidate, out_path, out_path_size);
}

bool try_package_root(VjPackageResolutionSession& session, const char* package_root, const char* subpath,
                      char* out_path, size_t out_path_size) {
    if (!package_root || !out_path || out_path_size == 0) {
        return false;
    }

    if (subpath && subpath[0] != '\0') {
        return try_source(session, package_root, subpath, out_path, out_path_size);
    }

    const char* manifests[] = {"vj.json", "package.json"};
    for (const char* manifest_name : manifests) {
        char manifest_path[2048];
        if (snprintf(manifest_path, sizeof(manifest_path), "%s/%s", package_root,
                     manifest_name) <= 0) {
            continue;
        }

        char entry[1024];
        if (vj_package_manifest_read_entry(manifest_path, entry, sizeof(entry)) &&
            try_source(session, package_root, entry, out_path, out_path_size)) {
            return true;
        }
    }

    // `vjpm init` has historically generated src/main.vj. Keep that as the
    // only implicit VJ package entry; npm-style packages should declare main
    // explicitly when they use another layout.
    return try_source(session, package_root, "src/main.vj", out_path, out_path_size);
}

bool split_specifier(const char* specifier, char* package_name, size_t package_name_size,
                     const char** subpath) {
    if (!specifier || !package_name || package_name_size == 0 || specifier[0] == '\0' ||
        is_absolute(specifier) || has_parent_segment(specifier)) {
        return false;
    }

    const char* first_slash = strchr(specifier, '/');
    const char* package_end = first_slash;
    if (specifier[0] == '@') {
        if (!first_slash || first_slash == specifier + 1) return false;
        package_end = strchr(first_slash + 1, '/');
        if (!package_end) package_end = specifier + strlen(specifier);
        if (package_end == first_slash + 1) return false;
    }
    if (!package_end) package_end = specifier + strlen(specifier);

    const size_t package_length = static_cast<size_t>(package_end - specifier);
    if (package_length == 0 || package_length >= package_name_size) return false;
    memcpy(package_name, specifier, package_length);
    package_name[package_length] = '\0';
    if (subpath) {
        *subpath = *package_end == '/' ? package_end + 1 : nullptr;
    }
    return true;
}

bool try_package_root_name(VjPackageResolutionSession& session, const char* search_root, const char* package_name,
                           const char* subpath, char* out_path, size_t out_path_size) {
    if (!search_root || !package_name) return false;
    char package_root[2048];
    const int length = snprintf(package_root, sizeof(package_root), "%s/%s", search_root, package_name);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(package_root)) return false;
    return try_package_root(session, package_root, subpath, out_path, out_path_size);
}

bool package_root_exists(VjPackageResolutionSession& session, const char* search_root, const char* package_name) {
    if (!search_root || !package_name) return false;
    char package_root[2048];
    const int length = snprintf(package_root, sizeof(package_root), "%s/%s", search_root, package_name);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(package_root)) return false;
    std::string canonical_root;
    return session.admit_root(package_root, canonical_root);
}

bool try_manifest_named_package(VjPackageResolutionSession& session, const char* search_root, const char* package_name,
                                const char* subpath, char* out_path, size_t out_path_size) {
    if (!search_root || !package_name) return false;

    std::error_code error;
    std::filesystem::directory_iterator entries(std::filesystem::path(search_root), error);
    if (error) return false;

    for (const auto& entry : entries) {
        std::error_code entry_error;
        if (!entry.is_directory(entry_error) || entry_error) continue;

        const std::string package_root = entry.path().string();
        const char* manifests[] = {"vj.json", "package.json"};
        for (const char* manifest_name : manifests) {
            const std::string manifest_path = package_root + "/" + manifest_name;
            char declared_name[512];
            if (vj_package_manifest_read_string(manifest_path.c_str(), "name", declared_name,
                                                sizeof(declared_name)) &&
                strcmp(declared_name, package_name) == 0 &&
                try_package_root(session, package_root.c_str(), subpath, out_path, out_path_size)) {
                return true;
            }
        }
    }
    return false;
}

bool try_self_package(VjPackageResolutionSession& session, const char* from_path, const char* package_name, const char* subpath,
                      char* out_path, size_t out_path_size) {
    if (!from_path || !is_absolute(from_path) || !package_name) return false;

    char directory[2048];
    if (!copy_path(from_path, directory, sizeof(directory))) return false;
    char* slash = strrchr(directory, '/');
    if (!slash) return false;
    *slash = '\0';

    while (directory[0] != '\0') {
        const char* manifests[] = {"vj.json", "package.json"};
        for (const char* manifest_name : manifests) {
            char manifest_path[2048];
            if (snprintf(manifest_path, sizeof(manifest_path), "%s/%s", directory,
                         manifest_name) <= 0) {
                continue;
            }
            char declared_name[512];
            if (vj_package_manifest_read_string(manifest_path, "name", declared_name,
                                                sizeof(declared_name)) &&
                strcmp(declared_name, package_name) == 0 &&
                try_package_root(session, directory, subpath, out_path, out_path_size)) {
                return true;
            }
        }

        slash = strrchr(directory, '/');
        if (!slash) break;
        if (slash == directory) {
            break;
        }
        *slash = '\0';
    }
    return false;
}

enum class PackageLookup { Absent, Resolved, InvalidEntry };

PackageLookup try_ancestor_node_modules(VjPackageResolutionSession& session,
                                        const char* from_path, const char* package_name,
                                        const char* subpath, char* out_path, size_t out_path_size) {
    if (!from_path || !is_absolute(from_path)) return PackageLookup::Absent;

    char directory[2048];
    if (!copy_path(from_path, directory, sizeof(directory))) return PackageLookup::Absent;
    char* slash = strrchr(directory, '/');
    if (!slash) return PackageLookup::Absent;
    *slash = '\0';

    while (directory[0] != '\0') {
        char node_modules[2048];
        const int length = snprintf(node_modules, sizeof(node_modules), "%s/node_modules", directory);
        if (length > 0 && static_cast<size_t>(length) < sizeof(node_modules) &&
            package_root_exists(session, node_modules, package_name)) {
            // Selecting a package binds its identity before resolving an entry.
            // An invalid entry cannot select a different ancestor's package.
            return try_package_root_name(session, node_modules, package_name, subpath,
                                         out_path, out_path_size)
                ? PackageLookup::Resolved : PackageLookup::InvalidEntry;
        }

        slash = strrchr(directory, '/');
        if (!slash || slash == directory) break;
        *slash = '\0';
    }
    return PackageLookup::Absent;
}

} // namespace

bool VjPackageResolutionSession::admit_root(const char* spelling, std::string& canonical_root) {
    if (!spelling || spelling[0] == '\0') return false;
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto known = admitted_roots_.find(spelling);
    if (known != admitted_roots_.end()) {
        canonical_root = known->second;
        return true;
    }
    const std::filesystem::path path(spelling);
    if (!has_exact_case_from(path.root_path(), path.relative_path()) || !is_directory(spelling))
        return false;
    std::error_code error;
    const auto canonical = std::filesystem::canonical(path, error);
    if (error) return false;
    canonical_root = canonical.string();
    admitted_roots_.emplace(spelling, canonical_root);
    return true;
}

bool vj_package_resolve(const VjPackageResolverConfig* config,
                        const char* specifier,
                        const char* from_path,
                        char* out_path,
                        size_t out_path_size) {
    if (!config || !specifier || !out_path || out_path_size == 0) return false;

    VjPackageResolutionSession local_session;
    auto& session = config->session ? *config->session : local_session;

    char package_name[512];
    const char* subpath = nullptr;
    if (!split_specifier(specifier, package_name, sizeof(package_name), &subpath)) {
        return false;
    }
    if (subpath && subpath[0] == '\0') return false;

    if (try_self_package(session, from_path, package_name, subpath, out_path, out_path_size)) {
        return true;
    }

    const auto ancestor = try_ancestor_node_modules(session, from_path, package_name,
                                                    subpath, out_path, out_path_size);
    if (ancestor != PackageLookup::Absent) {
        return ancestor == PackageLookup::Resolved;
    }

    if (config->project_root) {
        char root_node_modules[2048];
        if (snprintf(root_node_modules, sizeof(root_node_modules), "%s/node_modules",
                     config->project_root) > 0 &&
            try_package_root_name(session, root_node_modules, package_name, subpath, out_path,
                                  out_path_size)) {
            return true;
        }
        if (package_root_exists(session, root_node_modules, package_name)) {
            return false;
        }
    }

    for (size_t i = 0; i < config->search_path_count; i++) {
        const char* configured = config->search_paths ? config->search_paths[i] : nullptr;
        if (!configured || configured[0] == '\0') continue;

        char search_root[2048];
        if (config->project_root && !is_absolute(configured)) {
            if (snprintf(search_root, sizeof(search_root), "%s/%s", config->project_root,
                         configured) <= 0) {
                continue;
            }
        } else if (!copy_path(configured, search_root, sizeof(search_root))) {
            continue;
        }
        if (try_package_root_name(session, search_root, package_name, subpath, out_path,
                                  out_path_size)) {
            return true;
        }
        if (try_manifest_named_package(session, search_root, package_name, subpath, out_path,
                                       out_path_size)) {
            return true;
        }
    }
    return false;
}
