#include "package_manifest.hpp"
#include "../vendor/yyjson/src/yyjson.h"

#include <cstdio>
#include <memory>
#include <set>
#include <filesystem>

namespace {
constexpr std::size_t maximum_manifest_bytes = 1024 * 1024;

bool text(yyjson_val* value, std::string& output) {
    if (!yyjson_is_str(value)) return false;
    output.assign(yyjson_get_str(value), yyjson_get_len(value));
    if (output.empty()) return false;
    for (unsigned char byte : output) if (byte < 32 || byte == 127) return false;
    return true;
}

bool name_part(std::string_view part) {
    if (part.empty() || part == "." || part == "..") return false;
    for (unsigned char ch : part) {
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')) return false;
    }
    return true;
}

bool package_name(std::string_view name) {
    if (name == "std" || name == "intrinsic") return false;
    if (!name.empty() && name.front() == '@') {
        const auto slash = name.find('/');
        return slash != std::string_view::npos && name_part(name.substr(1, slash - 1)) &&
               name_part(name.substr(slash + 1));
    }
    return name_part(name);
}

bool relative_path(std::string_view path, bool parents) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string_view::npos ||
        path.find(':') != std::string_view::npos) return false;
    std::size_t begin = 0;
    while (begin < path.size()) {
        const auto end = path.find('/', begin);
        const auto part = path.substr(begin, end == std::string_view::npos ? end : end - begin);
        if (part.empty() || (!parents && part == "..")) return false;
        if (end == std::string_view::npos) return true;
        begin = end + 1;
    }
    return false;
}

// Duplicate keys are ambiguous authority, including escaped spellings of a key.
// Apply a bounded walk to all objects, not just fields currently consumed.
bool unique_keys(yyjson_val* value, unsigned depth) {
    if (depth > 32) return false;
    if (yyjson_is_obj(value)) {
        std::set<std::string> names;
        auto iter = yyjson_obj_iter_with(value);
        while (auto* key = yyjson_obj_iter_next(&iter)) {
            std::string name;
            if (!text(key, name) || !names.insert(name).second ||
                !unique_keys(yyjson_obj_iter_get_val(key), depth + 1)) return false;
        }
    } else if (yyjson_is_arr(value)) {
        std::size_t index, count;
        yyjson_val* item;
        yyjson_arr_foreach(value, index, count, item) {
            if (!unique_keys(item, depth + 1)) return false;
        }
    }
    return true;
}

bool parse_schema(yyjson_val* root, VjPackageManifest& candidate) {
    if (!yyjson_is_obj(root) || !unique_keys(root, 0)) return false;
    auto* version = yyjson_obj_get(root, "manifestVersion");
    if (!yyjson_is_uint(version) || yyjson_get_uint(version) != 1) return false;
    auto iter = yyjson_obj_iter_with(root);
    while (auto* key = yyjson_obj_iter_next(&iter)) {
        const std::string_view name(yyjson_get_str(key), yyjson_get_len(key));
        if (name != "manifestVersion" && name != "name" && name != "version" &&
            name != "entry" && name != "exports" && name != "dependencies" &&
            name != "workspace" && name != "description" && name != "checked") return false;
    }
    if (auto* description = yyjson_obj_get(root, "description")) {
        if (!yyjson_is_str(description)) return false;
    }
    if (auto* workspace = yyjson_obj_get(root, "workspace")) {
        if (!yyjson_is_obj(workspace) || yyjson_obj_size(workspace) != 1) return false;
        auto* members = yyjson_obj_get(workspace, "members");
        if (!yyjson_is_arr(members)) return false;
        candidate.workspace = true;
        std::set<std::string> seen;
        std::size_t index, count;
        yyjson_val* item;
        yyjson_arr_foreach(members, index, count, item) {
            std::string member;
            if (!text(item, member) || !relative_path(member, false) ||
                !seen.insert(member).second) return false;
            candidate.workspace_members.push_back(std::move(member));
        }
    }
    auto* name = yyjson_obj_get(root, "name");
    if (!name) {
        return candidate.workspace && !yyjson_obj_get(root, "version") &&
               !yyjson_obj_get(root, "entry") && !yyjson_obj_get(root, "exports") &&
               !yyjson_obj_get(root, "dependencies") && !yyjson_obj_get(root, "checked");
    }
    if (!text(name, candidate.name) || !package_name(candidate.name) ||
        !text(yyjson_obj_get(root, "version"), candidate.version) ||
        !text(yyjson_obj_get(root, "entry"), candidate.entry) ||
        !relative_path(candidate.entry, false) ||
        !candidate.entry.ends_with(".vj")) return false;
    auto* exports = yyjson_obj_get(root, "exports");
    if (!yyjson_is_obj(exports)) return false;
    if (auto* checked = yyjson_obj_get(root, "checked")) {
        if (!yyjson_is_obj(checked) || yyjson_obj_size(checked) != 2 ||
            !text(yyjson_obj_get(checked, "interface"), candidate.checked_interface) ||
            !text(yyjson_obj_get(checked, "program"), candidate.checked_program) ||
            !relative_path(candidate.checked_interface, false) ||
            !relative_path(candidate.checked_program, false) ||
            !candidate.checked_interface.ends_with(".vjsi") ||
            !candidate.checked_program.ends_with(".vjp")) return false;
    }
    auto exports_iter = yyjson_obj_iter_with(exports);
    while (auto* key = yyjson_obj_iter_next(&exports_iter)) {
        std::string public_name, target;
        if (!text(key, public_name) ||
            (public_name != "." && (!public_name.starts_with("./") ||
                                   !relative_path(std::string_view(public_name).substr(2), false))) ||
            !text(yyjson_obj_iter_get_val(key), target) || !relative_path(target, false) ||
            !target.ends_with(".vj")) return false;
        candidate.exports.emplace(std::move(public_name), std::move(target));
    }
    if (auto* dependencies = yyjson_obj_get(root, "dependencies")) {
        if (!yyjson_is_obj(dependencies)) return false;
        auto deps_iter = yyjson_obj_iter_with(dependencies);
        while (auto* key = yyjson_obj_iter_next(&deps_iter)) {
            std::string alias, path;
            auto* dependency = yyjson_obj_iter_get_val(key);
            if (!text(key, alias) || !package_name(alias)) return false;
            if (yyjson_is_str(dependency)) {
                std::string pinned;
                if (!text(dependency, pinned)) return false;
                candidate.installed_versions.emplace(alias, std::move(pinned));
                candidate.dependencies.emplace(alias, "vj_packages/" + alias);
                continue;
            }
            if (!yyjson_is_obj(dependency) || yyjson_obj_size(dependency) != 1 ||
                !text(yyjson_obj_get(dependency, "path"), path) || !relative_path(path, true)) return false;
            candidate.dependencies.emplace(std::move(alias), std::move(path));
        }
    }
    return true;
}
} // namespace

bool vj_package_manifest_parse(std::string_view source, VjPackageManifest& output,
                               std::string& error) {
    error.clear();
    if (source.empty() || source.size() > maximum_manifest_bytes) {
        error = "Manifest input is empty or exceeds 1 MiB";
        return false;
    }
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
        yyjson_read(source.data(), source.size(), YYJSON_READ_NOFLAG), yyjson_doc_free);
    VjPackageManifest candidate;
    if (!document || !parse_schema(yyjson_doc_get_root(document.get()), candidate)) {
        error = "Invalid manifestVersion 1 JSON/schema or duplicate keys";
        return false;
    }
    candidate.source_bytes.assign(source);
    output = std::move(candidate);
    return true;
}

bool vj_package_manifest_read(const std::string& path, VjPackageManifest& output,
                              std::string& error) {
    error.clear();
    std::unique_ptr<FILE, decltype(&std::fclose)> file(std::fopen(path.c_str(), "rb"), std::fclose);
    if (!file) { error = "Cannot open package manifest: " + path; return false; }
    // Read at most the bound plus one byte, detecting oversized input without
    // trusting a seek or a file size that may change during acquisition.
    std::string bytes;
    char buffer[4096];
    for (;;) {
        const auto count = std::fread(buffer, 1, sizeof(buffer), file.get());
        bytes.append(buffer, count);
        if (bytes.size() > maximum_manifest_bytes || std::ferror(file.get())) {
            error = "Cannot read bounded package manifest: " + path;
            return false;
        }
        if (count != sizeof(buffer)) break;
    }
    VjPackageManifest candidate;
    if (!vj_package_manifest_parse(bytes, candidate, error)) return false;
    candidate.source_path = path;
    output = std::move(candidate);
    return true;
}

bool vj_package_checked_paths(const std::string& root, const VjPackageManifest& manifest,
                              std::string& interface_path, std::string& program_path) {
    if (manifest.checked_interface.empty() || manifest.checked_program.empty()) return false;
    std::error_code error;
    const auto base = std::filesystem::canonical(root, error);
    if (error) return false;
    const auto resolve = [&](const std::string& relative, std::string& result) {
        const auto path = std::filesystem::weakly_canonical(base / relative, error);
        if (error) return false;
        const auto within = path.lexically_relative(base);
        if (within.empty() || *within.begin() == ".." || within == ".") return false;
        result = path.string();
        return true;
    };
    std::string admitted_interface, admitted_program;
    if (!resolve(manifest.checked_interface, admitted_interface) ||
        !resolve(manifest.checked_program, admitted_program)) return false;
    interface_path = std::move(admitted_interface);
    program_path = std::move(admitted_program);
    return true;
}
