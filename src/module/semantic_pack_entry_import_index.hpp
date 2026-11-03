#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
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
