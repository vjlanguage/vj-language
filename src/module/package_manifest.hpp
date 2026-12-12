#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

// Compiler-owned manifest values. No JSON document or runtime value escapes
// parsing. Failed admission leaves the caller's previously admitted value intact.
struct VjPackageManifest {
    std::string source_bytes;
    std::string source_path;
    std::string name;
    std::string version;
    std::string entry;
    std::map<std::string, std::string> exports;
    std::map<std::string, std::string> dependencies;
    std::map<std::string, std::string> installed_versions;
    std::vector<std::string> workspace_members;
    std::string checked_interface;
    std::string checked_program;
    bool workspace = false;
};

bool vj_package_manifest_parse(std::string_view source, VjPackageManifest& output,
                               std::string& error);
bool vj_package_manifest_read(const std::string& path, VjPackageManifest& output,
                              std::string& error);

// Resolve the declared pair without granting authority outside its package.
// Output publication permits a missing leaf; consumers authenticate actual files.
bool vj_package_checked_paths(const std::string& root, const VjPackageManifest& manifest,
                              std::string& interface_path, std::string& program_path);
