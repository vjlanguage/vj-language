#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

struct VJVersion;

struct VjRegistryPackage {
    std::filesystem::path directory;
    std::string artifact_url;
    std::shared_ptr<void> lifetime;
};

bool vj_registry_https_origin(std::string_view value);
bool vj_registry_fetch_exact(std::string_view registry, std::string_view artifact_origin,
                             std::string_view name, const VJVersion& version,
                             VjRegistryPackage& output, std::string& error);
