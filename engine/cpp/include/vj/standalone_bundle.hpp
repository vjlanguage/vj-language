#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <stdlib.h>
#include <unistd.h>
#include <vector>

namespace vj::standalone {

struct BundleFile {
    std::string_view name;
    std::span<const std::uint8_t> bytes;
};

struct Bundle {
    inline static constexpr std::array<std::uint8_t, 8> magic{'V','J','B','N','D','L','\n',1};
    std::vector<BundleFile> programs;
    std::vector<BundleFile> resources;

    static bool matches(std::span<const std::uint8_t> bytes) {
        return bytes.size() >= magic.size() && std::equal(magic.begin(), magic.end(), bytes.begin());
    }

    static Bundle parse(std::span<const std::uint8_t> bytes) {
        auto remaining = bytes.subspan(magic.size());
        auto take = [&remaining](std::size_t count) {
            if (count > remaining.size()) throw std::runtime_error("truncated application bundle");
            auto data = remaining.first(count);
            remaining = remaining.subspan(count);
            return data;
        };
        auto number = [&take]() {
            const auto data = take(4);
            return std::uint32_t(data[0]) | std::uint32_t(data[1]) << 8 |
                   std::uint32_t(data[2]) << 16 | std::uint32_t(data[3]) << 24;
        };
        const auto program_count = number();
        const auto resource_count = number();
        if (program_count == 0 || program_count + std::uint64_t(resource_count) > remaining.size() / 8)
            throw std::runtime_error("invalid application bundle file count");
        Bundle bundle;
        auto read_files = [&](auto& files, std::uint32_t count) {
            for (std::uint32_t i = 0; i < count; ++i) {
                const auto name_size = number();
                const auto byte_size = number();
                const auto name = take(name_size);
                if (name.empty() || std::find(name.begin(), name.end(), 0) != name.end())
                    throw std::runtime_error("invalid application bundle filename");
                files.push_back({{reinterpret_cast<const char*>(name.data()), name.size()}, take(byte_size)});
            }
        };
        read_files(bundle.programs, program_count);
        read_files(bundle.resources, resource_count);
        if (!remaining.empty()) throw std::runtime_error("trailing application bundle data");
        return bundle;
    }
};

class BundleResources {
    std::filesystem::path directory_;
public:
    BundleResources() = default;
    BundleResources(const BundleResources&) = delete;
    BundleResources& operator=(const BundleResources&) = delete;

    ~BundleResources() {
        if (directory_.empty()) return;
        std::error_code ignored;
        std::filesystem::remove_all(directory_, ignored);
    }

    void mount(const std::vector<BundleFile>& resources) {
        if (resources.empty()) return;
        auto temporary = (std::filesystem::temp_directory_path() / "vj-resources.XXXXXX").string();
        if (!::mkdtemp(temporary.data())) throw std::runtime_error("cannot prepare bundled resources directory");
        directory_ = temporary;
        for (const auto& file : resources) {
            const std::filesystem::path relative(file.name);
            if (relative.is_absolute() || relative.filename().empty() ||
                std::any_of(relative.begin(), relative.end(), [](const auto& part) {
                    return part == "." || part == "..";
                })) throw std::runtime_error("invalid bundled resource path");
            const auto target = directory_ / relative;
            std::filesystem::create_directories(target.parent_path());
            std::ofstream output(target, std::ios::binary);
            output.write(reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size());
            output.close();
            if (!output) throw std::runtime_error("cannot write bundled resource");
        }
        if (::setenv("VJ_BUNDLE_RESOURCES", directory_.c_str(), 1) != 0)
            throw std::runtime_error("cannot publish bundled resources path");
    }
};

} // namespace vj::standalone
