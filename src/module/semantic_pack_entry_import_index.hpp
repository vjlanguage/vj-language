#pragma once

#include <filesystem>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

template <class AddDirectPath>
void semantic_pack_add_identity_import_aliases(std::string_view identity,
                                               const std::string& resolved_path,
                                               std::string_view project_namespace,
                                               AddDirectPath&& add_direct_path) {
    if (identity.size() >= 3 && identity.compare(identity.size() - 3, 3, ".vj") == 0)
        identity.remove_suffix(3);
    if (identity.starts_with("std/")) {
        const std::string_view suffix = identity.substr(4);
        add_direct_path("std/" + std::string(suffix), resolved_path);
        std::string dotted = "std." + std::string(suffix);
        for (char& ch : dotted) if (ch == '/') ch = '.';
        add_direct_path(dotted, resolved_path);
    } else if (identity.starts_with("package/express/")) {
        const std::string suffix(identity.substr(std::string_view("package/express/").size()));
        add_direct_path("vj-express/" + suffix, resolved_path);
        add_direct_path("express/" + suffix, resolved_path);
    } else if (identity.starts_with("project/")) {
        const std::string suffix(identity.substr(std::string_view("project/").size()));
        add_direct_path(suffix, resolved_path);
        if (!project_namespace.empty())
            add_direct_path(std::string(project_namespace) + "/" + suffix, resolved_path);
    }
}

template <class ModuleRange, class ModulePath>
std::unordered_map<std::string, std::string> semantic_pack_entry_import_index(
    std::string_view entry_path, const ModuleRange& modules,
    const std::vector<std::string>& entry_imports, ModulePath module_path) {
    namespace fs = std::filesystem;
    const fs::path entry_parent = fs::path(entry_path).parent_path();
    std::unordered_set<std::string> requested_siblings;
    requested_siblings.reserve(entry_imports.size());
    for (const std::string& import_path : entry_imports) {
        if (import_path.size() <= 2 || import_path.compare(0, 2, "./") != 0 ||
            import_path.find('/', 2) != std::string::npos ||
            (import_path.size() >= 3 &&
             import_path.compare(import_path.size() - 3, 3, ".vj") == 0))
            continue;
        requested_siblings.emplace(import_path.substr(2));
    }

    if (requested_siblings.empty()) return {};

    std::unordered_map<std::string, std::string> sibling_paths;
    sibling_paths.reserve(requested_siblings.size());
    for (const auto& module : modules) {
        const std::string& resolved_path = module_path(module);
        const fs::path path(resolved_path);
        if (path.parent_path() != entry_parent) continue;
        std::string name = path.filename().string();
        if (name.size() >= 3 && name.compare(name.size() - 3, 3, ".vj") == 0)
            name.resize(name.size() - 3);
        if (name.empty() || !requested_siblings.contains(name)) continue;
        const auto [found, inserted] = sibling_paths.emplace(std::move(name), resolved_path);
        if (!inserted && found->second != resolved_path) found->second.clear();
    }

    std::unordered_map<std::string, std::string> direct_paths;
    direct_paths.reserve(requested_siblings.size());
    for (const std::string& import_path : entry_imports) {
        if (import_path.size() <= 2 || import_path.compare(0, 2, "./") != 0 ||
            import_path.find('/', 2) != std::string::npos ||
            (import_path.size() >= 3 &&
             import_path.compare(import_path.size() - 3, 3, ".vj") == 0))
            continue;
        const auto sibling = sibling_paths.find(import_path.substr(2));
        if (sibling == sibling_paths.end()) continue;
        direct_paths.emplace("rel:" + std::string(entry_path) + "|" + import_path,
                             sibling->second);
    }
    return direct_paths;
}

struct SemanticPackEntrySelectionIndexes {
    std::unordered_map<std::string, std::string> identity_paths;
    std::unordered_map<std::string, std::size_t> modules_by_path;
    std::unordered_map<std::string, std::string> direct_paths;
    bool valid = true;
};

inline bool semantic_pack_defer_unindexed_entry_package_import(
    std::string_view import_path, std::string_view package_namespace,
    bool direct_path_indexed) {
    if (direct_path_indexed || package_namespace.empty() ||
        import_path.size() <= package_namespace.size() ||
        import_path.compare(0, package_namespace.size(), package_namespace) != 0) {
        return false;
    }
    return import_path[package_namespace.size()] == '/';
}

template <class ModuleRange, class ModulePath, class ModuleIdentity,
          class AddIdentityAliases>
SemanticPackEntrySelectionIndexes semantic_pack_build_entry_selection_indexes(
    std::string_view entry_path, const ModuleRange& modules,
    const std::vector<std::string>& entry_imports, ModulePath module_path,
    ModuleIdentity module_identity, AddIdentityAliases&& add_identity_aliases,
    std::string_view package_namespace, bool authenticate_modules) {
    SemanticPackEntrySelectionIndexes indexes;
    if (entry_imports.empty() && !authenticate_modules) return indexes;

    std::unordered_set<std::string> requested_siblings;
    requested_siblings.reserve(entry_imports.size());
    for (const std::string& import_path : entry_imports) {
        if (import_path.size() <= 2 || import_path.compare(0, 2, "./") != 0 ||
            import_path.find('/', 2) != std::string::npos ||
            (import_path.size() >= 3 &&
             import_path.compare(import_path.size() - 3, 3, ".vj") == 0))
            continue;
        requested_siblings.emplace(import_path.substr(2));
    }

    const bool build_selection_indexes = !entry_imports.empty();
    if (build_selection_indexes) indexes.modules_by_path.reserve(modules.size());
    if (authenticate_modules) indexes.identity_paths.reserve(modules.size());
    std::unordered_set<std::string> authenticated_paths;
    if (authenticate_modules && !build_selection_indexes)
        authenticated_paths.reserve(modules.size());
    std::size_t module_index = 0;
    const std::filesystem::path entry_parent = std::filesystem::path(entry_path).parent_path();
    const std::string project_namespace = package_namespace.empty()
        ? entry_parent.filename().string() : std::string(package_namespace);
    indexes.direct_paths.reserve(modules.size() * 2);
    auto insert_direct_path = [&](const std::string& key, const std::string& path) {
        if (key.empty() || path.empty()) return;
        const auto found = indexes.direct_paths.find(key);
        if (found == indexes.direct_paths.end()) {
            indexes.direct_paths.emplace(key, path);
        } else if (found->second != path) {
            found->second.clear();
        }
    };
    auto add_requested_identity_alias = insert_direct_path;

    std::unordered_map<std::string, std::string> sibling_paths;
    sibling_paths.reserve(requested_siblings.size());
    for (const auto& module : modules) {
        const std::string& resolved_path = module_path(module);
        if (build_selection_indexes) {
            const bool path_inserted = indexes.modules_by_path.emplace(
                resolved_path, module_index).second;
            if (authenticate_modules && !path_inserted) {
                indexes.valid = false;
                return indexes;
            }
        } else if (authenticate_modules &&
                   !authenticated_paths.emplace(resolved_path).second) {
            indexes.valid = false;
            return indexes;
        }
        if (authenticate_modules &&
            !indexes.identity_paths.emplace(module_identity(module), resolved_path).second) {
            indexes.valid = false;
            return indexes;
        }
        ++module_index;
        if (entry_imports.empty()) continue;
        add_identity_aliases(module, project_namespace, add_requested_identity_alias);
        if (requested_siblings.empty()) continue;
        const std::filesystem::path path(resolved_path);
        if (path.parent_path() != entry_parent) continue;
        std::string name = path.filename().string();
        if (name.size() >= 3 && name.compare(name.size() - 3, 3, ".vj") == 0)
            name.resize(name.size() - 3);
        if (name.empty() || !requested_siblings.contains(name)) continue;
        const auto [found, inserted] = sibling_paths.emplace(std::move(name), resolved_path);
        if (!inserted && found->second != resolved_path) found->second.clear();
    }

    for (const std::string& import_path : entry_imports) {
        if (import_path.size() <= 2 || import_path.compare(0, 2, "./") != 0 ||
            import_path.find('/', 2) != std::string::npos ||
            (import_path.size() >= 3 &&
             import_path.compare(import_path.size() - 3, 3, ".vj") == 0))
            continue;
        const auto sibling = sibling_paths.find(import_path.substr(2));
        if (sibling == sibling_paths.end()) continue;
        insert_direct_path("rel:" + std::string(entry_path) + "|" + import_path,
                           sibling->second);
    }
    return indexes;
}

template <class ModuleRange, class ModulePath, class AddIdentityAliases>
SemanticPackEntrySelectionIndexes semantic_pack_entry_selection_indexes(
    std::string_view entry_path, const ModuleRange& modules,
    const std::vector<std::string>& entry_imports, ModulePath module_path,
    AddIdentityAliases&& add_identity_aliases) {
    return semantic_pack_build_entry_selection_indexes(
        entry_path, modules, entry_imports, module_path,
        [](const auto&) -> std::string_view { return {}; },
        std::forward<AddIdentityAliases>(add_identity_aliases), {}, false);
}

template <class ModuleRange, class ModulePath, class ModuleIdentity,
          class AddIdentityAliases>
SemanticPackEntrySelectionIndexes semantic_pack_authenticated_entry_selection_indexes(
    std::string_view entry_path, const ModuleRange& modules,
    const std::vector<std::string>& entry_imports, ModulePath module_path,
    ModuleIdentity module_identity, AddIdentityAliases&& add_identity_aliases,
    std::string_view package_namespace = {}) {
    return semantic_pack_build_entry_selection_indexes(
        entry_path, modules, entry_imports, module_path, module_identity,
        std::forward<AddIdentityAliases>(add_identity_aliases), package_namespace, true);
}
