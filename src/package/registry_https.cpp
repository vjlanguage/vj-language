#include "registry_https.hpp"

#include "../module/package_manifest.hpp"
#include "vj/native_https.hpp"
#include "vj/package.hpp"
#include "vj/version.hpp"
#include <yyjson.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

namespace {
constexpr std::size_t max_metadata = 1024 * 1024;
constexpr std::size_t max_archive = 32 * 1024 * 1024;
constexpr std::size_t max_inflated = 64 * 1024 * 1024;

struct TemporaryRoot {
    std::filesystem::path path;
    ~TemporaryRoot() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

bool read_file(const std::filesystem::path& path, std::size_t maximum, std::string& result) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    result.clear();
    std::array<char, 8192> buffer{};
    while (file) {
        file.read(buffer.data(), buffer.size());
        result.append(buffer.data(), static_cast<std::size_t>(file.gcount()));
        if (result.size() > maximum) return false;
    }
    return file.eof();
}

std::string field(yyjson_val* object, const char* key) {
    auto* value = yyjson_obj_get(object, key);
    return yyjson_is_str(value) ? std::string(yyjson_get_str(value), yyjson_get_len(value)) : "";
}

std::string version_text(const VJVersion& version) {
    std::string value = std::to_string(version.major) + "." +
        std::to_string(version.minor) + "." + std::to_string(version.patch);
    if (version.prerelease_length) value += "-" + std::string(version.prerelease, version.prerelease_length);
    if (version.build_length) value += "+" + std::string(version.build, version.build_length);
    return value;
}

std::string current_target() {
#ifdef VJPM_REGISTRY_TARGET
    return VJPM_REGISTRY_TARGET;
#else
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
    return "macos-aarch64";
#elif defined(__APPLE__) && defined(__x86_64__)
    return "macos-x86_64";
#elif defined(__linux__) && (defined(__aarch64__) || defined(__arm64__))
    return "linux-aarch64";
#elif defined(__linux__) && defined(__x86_64__)
    return "linux-x86_64";
#else
    return "";
#endif
#endif
}

bool package_name(std::string_view name) {
    if (name.empty() || name.size() > 120) return false;
    for (unsigned char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-') continue;
        return false;
    }
    return true;
}

std::shared_ptr<TemporaryRoot> temporary_root() {
#if defined(__APPLE__) || defined(__linux__)
    auto spelling = (std::filesystem::temp_directory_path() / "vjpm-registry-XXXXXX").string();
    if (auto* created = ::mkdtemp(spelling.data())) {
        return std::make_shared<TemporaryRoot>(std::filesystem::path(created));
    }
#endif
    return {};
}

bool touch(const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    return file.good();
}

bool transfer(const std::string& url, const std::filesystem::path& directory,
              std::size_t max_body, unsigned expected_status, std::string& body,
              std::string& location) {
    const auto metadata_path = directory / "response.json";
    const auto body_path = directory / "response.body";
    if (!touch(metadata_path) || !touch(body_path)) return false;
    std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> request(
        yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free);
    if (!request) return false;
    auto* root = yyjson_mut_obj(request.get());
    yyjson_mut_doc_set_root(request.get(), root);
    if (!yyjson_mut_obj_add_str(request.get(), root, "method", "GET") ||
        !yyjson_mut_obj_add_str(request.get(), root, "url", url.c_str()) ||
        !yyjson_mut_obj_add_str(request.get(), root, "requestBodyPath", "") ||
        !yyjson_mut_obj_add_str(request.get(), root, "responseBodyPath", body_path.c_str()) ||
        !yyjson_mut_obj_add_uint(request.get(), root, "maxBodyBytes", max_body) ||
        !yyjson_mut_obj_add_uint(request.get(), root, "deadlineUnixSeconds", 0) ||
        !yyjson_mut_obj_add_val(request.get(), root, "headers", yyjson_mut_arr(request.get()))) return false;
    std::unique_ptr<char, decltype(&std::free)> serialized(yyjson_mut_write(request.get(), 0, nullptr), std::free);
    if (!serialized) return false;
    const std::string_view options(serialized.get());
    const std::span<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(options.data()), options.size());
    if (!vj::engine::cpp::native_https_transfer(metadata_path.string(),
            bytes, [] { return false; })) return false;
    std::string metadata;
    if (!read_file(metadata_path, max_metadata, metadata)) return false;
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> response(
        yyjson_read(metadata.data(), metadata.size(), 0), yyjson_doc_free);
    auto* document = response ? yyjson_doc_get_root(response.get()) : nullptr;
    const auto status = field(document, "status");
    if (status != std::to_string(expected_status)) return false;
    location = field(yyjson_obj_get(document, "headers"), "location");
    if (max_body < max_archive) return read_file(body_path, max_body, body);
    body.clear();
    return std::filesystem::file_size(body_path) <= max_body;
}

bool inflate(const std::filesystem::path& path, std::vector<unsigned char>& data) {
    std::string compressed;
    if (!read_file(path, max_archive, compressed)) return false;
    z_stream stream{};
    if (inflateInit2(&stream, MAX_WBITS + 16) != Z_OK) return false;
    stream.next_in = reinterpret_cast<Bytef*>(compressed.data());
    stream.avail_in = static_cast<uInt>(compressed.size());
    std::array<unsigned char, 8192> buffer{};
    bool complete = false;
    for (;;) {
        stream.next_out = buffer.data();
        stream.avail_out = static_cast<uInt>(buffer.size());
        const int status = ::inflate(&stream, Z_NO_FLUSH);
        const auto produced = buffer.size() - stream.avail_out;
        if (data.size() + produced > max_inflated) break;
        data.insert(data.end(), buffer.begin(), buffer.begin() + produced);
        if (status == Z_STREAM_END) { complete = true; break; }
        if (status != Z_OK || (produced == 0 && stream.avail_in == 0)) break;
    }
    inflateEnd(&stream);
    return complete;
}

std::string tar_text(const std::vector<unsigned char>& data, std::size_t start, std::size_t size) {
    auto end = start;
    while (end < start + size && data[end]) ++end;
    return std::string(reinterpret_cast<const char*>(data.data() + start), end - start);
}

bool tar_size(const std::vector<unsigned char>& data, std::size_t start, std::size_t& size) {
    size = 0;
    bool found = false;
    for (std::size_t index = start; index < start + 12; ++index) {
        const auto digit = data[index];
        if (digit == 0 || digit == ' ') {
            if (found) break;
            continue;
        }
        if (digit < '0' || digit > '7') return false;
        found = true;
        size = size * 8 + digit - '0';
        if (size > max_inflated) return false;
    }
    return true;
}

bool relative_path(std::string_view path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != path.npos) return false;
    std::size_t begin = 0;
    while (begin < path.size()) {
        const auto end = path.find('/', begin);
        const auto part = path.substr(begin, end == path.npos ? end : end - begin);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == path.npos) return true;
        begin = end + 1;
    }
    return false;
}

bool extract(const std::filesystem::path& archive, const std::filesystem::path& destination,
             std::string_view name, std::string_view version) {
    std::vector<unsigned char> data;
    if (!inflate(archive, data)) return false;
    struct Member { std::string relative; std::size_t start; std::size_t size; };
    std::vector<Member> members;
    std::set<std::string> names;
    std::size_t position = 0;
    bool ended = false;
    while (position + 512 <= data.size()) {
        if (std::all_of(data.begin() + position, data.begin() + position + 512,
                        [](unsigned char byte) { return byte == 0; })) {
            ended = position + 1024 <= data.size() &&
                std::all_of(data.begin() + position, data.end(), [](unsigned char byte) { return byte == 0; });
            break;
        }
        std::size_t size = 0;
        if (!tar_size(data, position + 124, size) || position + 512 + size > data.size()) return false;
        const auto kind = data[position + 156];
        if (kind == 'x') {
            const auto pax = std::string_view(reinterpret_cast<const char*>(data.data() + position + 512), size);
            if (pax.find(" mtime=") == pax.npos || !pax.ends_with('\n')) return false;
        } else if (kind == 0 || kind == '0') {
            const auto path = tar_text(data, position, 100);
            const auto prefix = tar_text(data, position + 345, 155);
            if (!prefix.empty() || !path.starts_with(std::string(name) + "/")) return false;
            auto relative = path.substr(name.size() + 1);
            if (!relative_path(relative) || !names.insert(relative).second) return false;
            members.push_back({std::move(relative), position + 512, size});
            if (members.size() > 16) return false;
        } else return false;
        position += 512 + ((size + 511) / 512) * 512;
    }
    if (!ended || !names.contains("vj.json")) return false;
    const auto manifest_member = std::find_if(members.begin(), members.end(),
        [](const Member& member) { return member.relative == "vj.json"; });
    VjPackageManifest manifest;
    std::string parse_error;
    const std::string_view manifest_bytes(
        reinterpret_cast<const char*>(data.data() + manifest_member->start), manifest_member->size);
    if (!vj_package_manifest_parse(manifest_bytes, manifest, parse_error) ||
        manifest.name != name || manifest.version != version ||
        manifest.checked_interface.empty() || manifest.checked_program.empty() ||
        !names.contains(manifest.checked_interface) || !names.contains(manifest.checked_program)) return false;
    bool license = false;
    for (const auto& member : members) {
        const auto& path = member.relative;
        if (path == "vj.json" || path == manifest.checked_interface || path == manifest.checked_program) continue;
        if (path == "licenses/LICENSE" || path == "licenses/LICENSE.txt" ||
            path == "licenses/THIRD_PARTY_LICENSES.txt" || path == "licenses/MIME-LICENSE.txt") {
            license = true;
            continue;
        }
        return false;
    }
    if (!license) return false;
    std::error_code error;
    for (const auto& member : members) {
        const auto path = destination / member.relative;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) return false;
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(data.data() + member.start), member.size);
        if (!file.good()) return false;
    }
    return true;
}
} // namespace

bool vj_registry_https_origin(std::string_view value) {
    if (!value.starts_with("https://") || value.size() <= 8 || value.back() == '/') return false;
    const auto authority = value.substr(8);
    if (authority.find_first_of("/@?#\\ \t\r\n") != authority.npos) return false;
    return authority.front() != ':' && authority.back() != ':';
}

bool vj_registry_fetch_exact(std::string_view registry, std::string_view artifact_origin,
                             std::string_view name, const VJVersion& version,
                             VjRegistryPackage& output, std::string& error) {
    if (!vj_registry_https_origin(registry) || !vj_registry_https_origin(artifact_origin) ||
        !package_name(name) || current_target().empty()) {
        error = "HTTPS registry, trusted artifact origin, package name, or target is invalid";
        return false;
    }
    const auto temporary = temporary_root();
    if (!temporary) { error = "Cannot create registry download directory"; return false; }
    const auto selected = version_text(version);
    const auto prefix = std::string(registry) + "/api/v1/packages/" + std::string(name) +
        "/versions/" + selected;
    std::string body, location;
    if (!transfer(prefix, temporary->path, max_metadata, 200, body, location)) {
        error = "Cannot read exact registry package metadata";
        return false;
    }
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
        yyjson_read(body.data(), body.size(), 0), yyjson_doc_free);
    auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
    if (!yyjson_is_obj(root) || field(root, "name") != name ||
        field(root, "version") != selected || field(root, "requiredVj") != VJ_RELEASE_TAG) {
        error = "Registry metadata name, version, or required VJ release differs";
        return false;
    }
    bool target_found = false;
    auto* targets = yyjson_obj_get(root, "targets");
    if (!yyjson_is_arr(targets)) { error = "Registry target list is missing"; return false; }
    std::size_t index, count;
    yyjson_val* item;
    yyjson_arr_foreach(targets, index, count, item) {
        if (yyjson_is_str(item) && std::string_view(yyjson_get_str(item), yyjson_get_len(item)) == current_target())
            target_found = true;
    }
    if (!target_found) { error = "Registry package has no artifact for this target"; return false; }
    const auto artifact_url = prefix + "/artifacts/" + current_target();
    if (!transfer(artifact_url, temporary->path, max_metadata, 307, body, location) ||
        !location.starts_with(std::string(artifact_origin) + "/")) {
        error = "Registry artifact redirect is unavailable or outside the trusted origin";
        return false;
    }
    if (!transfer(location, temporary->path, max_archive, 200, body, location)) {
        error = "Cannot download the registry package archive";
        return false;
    }
    const auto archive = temporary->path / "response.body";
    const auto package = temporary->path / std::string(name);
    if (!extract(archive, package, name, selected)) {
        error = "Registry archive is not an admitted source-free checked package";
        return false;
    }
    output = {package, artifact_url, temporary};
    return true;
}
