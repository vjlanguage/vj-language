#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <charconv>
#include <filesystem>
#include <limits.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "vj/bytecode.hpp"
#include "vj/crypto.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/startup_image.hpp"
#include "vj/version.hpp"

namespace vj::cli {

// The selector validates and loads an adjacent artifact so the application
// runner does not have to deserialize the same immutable payload a second
// time. Ownership is transferred to the runner when this structure is
// populated; callers that do not request a handoff retain the historical
// destroy-after-validation behavior.
struct VjSelectedRunArtifact {
    BCModule* module = nullptr;
    uint8_t* prepared_state = nullptr;
    size_t prepared_state_size = 0;
    bool has_prepared_state = false;
};

namespace detail {

inline bool run_prepared_source_fingerprint(const char* path, char output[65]) {
    if (!path || path[0] == '\0' || !output) return false;
    FILE* input = std::fopen(path, "rb");
    if (!input) return false;
    VjSHA256Context context{};
    vj_sha256_init(&context);
    unsigned char buffer[65536];
    while (!std::feof(input) && !std::ferror(input)) {
        const size_t count = std::fread(buffer, 1, sizeof(buffer), input);
        if (count == 0) break;
        vj_sha256_update(&context, buffer, count);
    }
    const bool clean = !std::ferror(input);
    std::fclose(input);
    if (!clean) return false;
    unsigned char digest[VJ_SHA256_DIGEST_SIZE];
    vj_sha256_final(&context, digest);
    for (size_t index = 0; index < VJ_SHA256_DIGEST_SIZE; ++index) {
        std::snprintf(output + index * 2, 3, "%02x", digest[index]);
    }
    output[64] = '\0';
    return true;
}

inline bool run_prepared_source_stat(const char* path, std::uintmax_t* size,
                                     std::intmax_t* mtime_ticks) {
    if (!path || path[0] == '\0' || !size || !mtime_ticks) return false;
    std::error_code size_error;
    const auto file_size = std::filesystem::file_size(path, size_error);
    if (size_error) return false;
    std::error_code time_error;
    const auto modified = std::filesystem::last_write_time(path, time_error);
    if (time_error) return false;
    *size = file_size;
    *mtime_ticks = modified.time_since_epoch().count();
    return true;
}

inline bool run_prepared_image_matches(const std::string& image,
                                       const std::string& recorded_size,
                                       const std::string& recorded_mtime) {
    if (recorded_size.empty() || recorded_mtime.empty()) return false;
    std::uintmax_t expected_size = 0;
    std::intmax_t expected_mtime = 0;
    const auto size_result = std::from_chars(
        recorded_size.data(), recorded_size.data() + recorded_size.size(), expected_size);
    const auto mtime_result = std::from_chars(
        recorded_mtime.data(), recorded_mtime.data() + recorded_mtime.size(), expected_mtime);
    if (size_result.ec != std::errc{} ||
        size_result.ptr != recorded_size.data() + recorded_size.size() ||
        mtime_result.ec != std::errc{} ||
        mtime_result.ptr != recorded_mtime.data() + recorded_mtime.size()) {
        return false;
    }
    std::uintmax_t current_size = 0;
    std::intmax_t current_mtime = 0;
    return run_prepared_source_stat(image.c_str(), &current_size, &current_mtime) &&
           current_size == expected_size && current_mtime == expected_mtime;
}

inline bool run_prepared_is_sha256(const std::string& value) {
    if (value.size() != 64) return false;
    for (const char character : value) {
        const bool digit = character >= '0' && character <= '9';
        const bool lower = character >= 'a' && character <= 'f';
        const bool upper = character >= 'A' && character <= 'F';
        if (!digit && !lower && !upper) return false;
    }
    return true;
}

inline bool run_prepared_canonical_path(const char* path, std::string* output);

inline bool run_prepared_graph_fingerprint_from_records(
    const std::vector<std::pair<std::string, std::string>>& records,
    std::string* output, const std::string* required_source = nullptr,
    const std::string* required_fingerprint = nullptr) {
    if (records.empty() || !output) return false;
    std::map<std::string, std::string> unique_records;
    bool required_source_seen = required_source == nullptr;
    for (const auto& record : records) {
        if (record.first.empty() || !run_prepared_is_sha256(record.second)) return false;
        std::string canonical_source;
        if (!run_prepared_canonical_path(record.first.c_str(), &canonical_source) ||
            canonical_source != record.first ||
            !unique_records.emplace(canonical_source, record.second).second) {
            return false;
        }
        char current_fingerprint[65] = {};
        if (!run_prepared_source_fingerprint(canonical_source.c_str(), current_fingerprint) ||
            record.second != current_fingerprint) {
            return false;
        }
        if (required_source && canonical_source == *required_source) {
            if (!required_fingerprint || record.second != *required_fingerprint) return false;
            required_source_seen = true;
        }
    }
    if (!required_source_seen) return false;

    VjSHA256Context context{};
    vj_sha256_init(&context);
    for (const auto& record : unique_records) {
        vj_sha256_update(&context, reinterpret_cast<const unsigned char*>(record.first.data()),
                         record.first.size());
        static constexpr unsigned char separator = 0;
        vj_sha256_update(&context, &separator, 1);
        vj_sha256_update(&context, reinterpret_cast<const unsigned char*>(record.second.data()),
                         record.second.size());
        vj_sha256_update(&context, &separator, 1);
    }
    unsigned char digest[VJ_SHA256_DIGEST_SIZE];
    vj_sha256_final(&context, digest);
    output->clear();
    output->reserve(64);
    for (const unsigned char byte : digest) {
        char encoded[3] = {};
        std::snprintf(encoded, sizeof(encoded), "%02x", byte);
        output->append(encoded);
    }
    return true;
}

inline bool run_prepared_graph_fingerprint(const std::string& source,
                                           std::string* output) {
    if (source.empty() || !output) return false;
    const char* configured_cache = std::getenv("VJ_RUN_CACHE_DIR");
    if (!configured_cache || configured_cache[0] == '\0') return false;
    std::error_code error;
    const std::filesystem::path cache_root(configured_cache);
    if (!std::filesystem::is_directory(cache_root, error) || error) return false;

    std::error_code iterator_error;
    for (std::filesystem::directory_iterator iterator(cache_root, iterator_error), end;
         iterator != end && !iterator_error; iterator.increment(iterator_error)) {
        if (!iterator->is_directory(error) || error) {
            error.clear();
            continue;
        }
        const std::filesystem::path manifest = iterator->path() / "entry.manifest";
        FILE* input = std::fopen(manifest.string().c_str(), "rb");
        if (!input) continue;

        std::map<std::string, std::string> recorded_sources;
        char buffer[PATH_MAX * 2];
        while (std::fgets(buffer, sizeof(buffer), input)) {
            size_t length = std::strlen(buffer);
            while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
                buffer[--length] = '\0';
            }
            const std::string line(buffer, length);
            const size_t first = line.find('\t');
            const size_t second = first == std::string::npos
                                      ? std::string::npos
                                      : line.find('\t', first + 1);
            if (first != std::string::npos && second != std::string::npos &&
                line.find('\t', second + 1) == std::string::npos &&
                line.substr(0, first) == "sfp" && first + 1 < second &&
                second + 1 < line.size()) {
                std::string canonical_source;
                if (run_prepared_canonical_path(line.substr(first + 1, second - first - 1).c_str(),
                                                &canonical_source)) {
                    recorded_sources[canonical_source] = line.substr(second + 1);
                }
            }
        }
        const bool readable = std::feof(input) && !std::ferror(input);
        std::fclose(input);
        if (!readable || recorded_sources.find(source) == recorded_sources.end() ||
            recorded_sources.empty()) {
            continue;
        }

        VjSHA256Context context{};
        vj_sha256_init(&context);
        for (const auto& recorded : recorded_sources) {
            char fingerprint[65] = {};
            if (!run_prepared_source_fingerprint(recorded.first.c_str(), fingerprint)) {
                return false;
            }
            vj_sha256_update(&context, reinterpret_cast<const unsigned char*>(recorded.first.data()),
                             recorded.first.size());
            static constexpr unsigned char separator = 0;
            vj_sha256_update(&context, &separator, 1);
            vj_sha256_update(&context, reinterpret_cast<const unsigned char*>(fingerprint),
                             std::strlen(fingerprint));
            vj_sha256_update(&context, &separator, 1);
        }
        unsigned char digest[VJ_SHA256_DIGEST_SIZE];
        vj_sha256_final(&context, digest);
        output->clear();
        output->reserve(64);
        for (const unsigned char byte : digest) {
            char encoded[3] = {};
            std::snprintf(encoded, sizeof(encoded), "%02x", byte);
            output->append(encoded);
        }
        return true;
    }
    return false;
}

inline bool run_prepared_graph_records_from_paths(
    const char* const* paths, size_t count,
    std::vector<std::pair<std::string, std::string>>* output) {
    if (!paths || count == 0 || !output) return false;
    output->clear();
    std::map<std::string, std::string> unique_records;
    for (size_t index = 0; index < count; ++index) {
        std::string canonical_source;
        char fingerprint[65] = {};
        if (!paths[index] || !run_prepared_canonical_path(paths[index], &canonical_source) ||
            !run_prepared_source_fingerprint(canonical_source.c_str(), fingerprint)) {
            return false;
        }
        unique_records[canonical_source] = fingerprint;
    }
    for (const auto& record : unique_records) output->push_back(record);
    return !output->empty();
}

inline bool run_prepared_graph_records_from_cache(
    const std::string& source,
    std::vector<std::pair<std::string, std::string>>* output) {
    if (source.empty() || !output) return false;
    const char* configured_cache = std::getenv("VJ_RUN_CACHE_DIR");
    if (!configured_cache || configured_cache[0] == '\0') return false;
    std::error_code error;
    const std::filesystem::path cache_root(configured_cache);
    if (!std::filesystem::is_directory(cache_root, error) || error) return false;
    std::error_code iterator_error;
    for (std::filesystem::directory_iterator iterator(cache_root, iterator_error), end;
         iterator != end && !iterator_error; iterator.increment(iterator_error)) {
        if (!iterator->is_directory(error) || error) { error.clear(); continue; }
        const std::filesystem::path manifest = iterator->path() / "entry.manifest";
        FILE* input = std::fopen(manifest.string().c_str(), "rb");
        if (!input) continue;
        std::map<std::string, std::string> records;
        char buffer[PATH_MAX * 2];
        while (std::fgets(buffer, sizeof(buffer), input)) {
            size_t length = std::strlen(buffer);
            while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
                buffer[--length] = '\0';
            }
            const std::string line(buffer, length);
            const size_t first = line.find('\t');
            const size_t second = first == std::string::npos ? std::string::npos : line.find('\t', first + 1);
            if (first != std::string::npos && second != std::string::npos &&
                line.find('\t', second + 1) == std::string::npos && line.substr(0, first) == "sfp" &&
                first + 1 < second && second + 1 < line.size()) {
                std::string canonical_source;
                if (run_prepared_canonical_path(line.substr(first + 1, second - first - 1).c_str(),
                                                &canonical_source)) {
                    records[canonical_source] = line.substr(second + 1);
                }
            }
        }
        const bool readable = std::feof(input) && !std::ferror(input);
        std::fclose(input);
        if (!readable || records.find(source) == records.end() || records.empty()) continue;
        output->clear();
        for (const auto& record : records) {
            char fingerprint[65] = {};
            if (!run_prepared_source_fingerprint(record.first.c_str(), fingerprint)) return false;
            output->emplace_back(record.first, fingerprint);
        }
        return !output->empty();
    }
    return false;
}

inline bool run_prepared_canonical_path(const char* path, std::string* output) {
    if (!path || path[0] == '\0' || !output) return false;
    std::error_code error;
    const std::filesystem::path canonical =
        std::filesystem::weakly_canonical(std::filesystem::path(path), error);
    if (error || canonical.empty()) return false;
    *output = canonical.string();
    return true;
}

inline bool run_prepared_manifest_value(const std::string& line, const char* key,
                                        std::string* value) {
    if (!key || !value) return false;
    const std::string prefix = std::string(key) + "=";
    if (line.rfind(prefix, 0) != 0 || line.size() == prefix.size()) return false;
    *value = line.substr(prefix.size());
    return true;
}

inline bool run_prepared_read_manifest(const std::string& manifest_path,
                                       std::string* format, std::string* source,
                                       std::string* source_fingerprint, std::string* runtime,
                                       std::string* image,
                                       std::string* graph_fingerprint = nullptr,
                                       std::vector<std::pair<std::string, std::string>>* graph_sources = nullptr,
                                       std::string* compiler_fingerprint = nullptr,
                                       std::string* source_size = nullptr,
                                       std::string* source_mtime = nullptr,
                                       std::map<std::string, std::pair<std::string, std::string>>* graph_stamps = nullptr,
                                       std::string* image_size = nullptr,
                                       std::string* image_mtime = nullptr) {
    FILE* input = std::fopen(manifest_path.c_str(), "rb");
    if (!input) return false;
    bool seen_format = false;
    bool seen_source = false;
    bool seen_source_fingerprint = false;
    bool seen_runtime = false;
    bool seen_image = false;
    bool seen_source_size = false;
    bool seen_source_mtime = false;
    bool seen_service_identity = false;
    bool seen_compiler_fingerprint = false;
    bool seen_graph_fingerprint = false;
    bool seen_image_size = false;
    bool seen_image_mtime = false;
    std::string ignored_service_identity;
    std::string ignored_compiler_fingerprint;
    std::string ignored_graph_fingerprint;
    std::string ignored_image_size;
    std::string ignored_image_mtime;
    char buffer[PATH_MAX * 2];
    while (std::fgets(buffer, sizeof(buffer), input)) {
        size_t length = std::strlen(buffer);
        while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
            buffer[--length] = '\0';
        }
        const std::string line(buffer, length);
        if (line.rfind("graph_source\t", 0) == 0) {
            if (!graph_sources) {
                std::fclose(input);
                return false;
            }
            const size_t first = line.find('\t');
            const size_t second = line.find('\t', first + 1);
            if (second == std::string::npos || line.find('\t', second + 1) != std::string::npos ||
                first + 1 == second || second + 1 >= line.size()) {
                std::fclose(input);
                return false;
            }
            graph_sources->emplace_back(line.substr(first + 1, second - first - 1),
                                         line.substr(second + 1));
            continue;
        }
        if (line.rfind("graph_stat\t", 0) == 0) {
            if (!graph_stamps) {
                std::fclose(input);
                return false;
            }
            const size_t first = line.find('\t');
            const size_t second = line.find('\t', first + 1);
            const size_t third = second == std::string::npos
                                     ? std::string::npos
                                     : line.find('\t', second + 1);
            if (third == std::string::npos ||
                line.find('\t', third + 1) != std::string::npos ||
                first + 1 == second || second + 1 == third || third + 1 >= line.size()) {
                std::fclose(input);
                return false;
            }
            graph_stamps->emplace(
                line.substr(first + 1, second - first - 1),
                std::make_pair(line.substr(second + 1, third - second - 1),
                               line.substr(third + 1)));
            continue;
        }
        const size_t separator = line.find('=');
        if (separator == std::string::npos || separator == 0 ||
            line.find('=', separator + 1) != std::string::npos) {
            std::fclose(input);
            return false;
        }
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        std::string* destination = nullptr;
        bool* seen = nullptr;
        if (key == "format") {
            destination = format;
            seen = &seen_format;
        } else if (key == "source") {
            destination = source;
            seen = &seen_source;
        } else if (key == "source_sha256") {
            destination = source_fingerprint;
            seen = &seen_source_fingerprint;
        } else if (key == "source_size") {
            destination = source_size;
            seen = &seen_source_size;
        } else if (key == "source_mtime") {
            destination = source_mtime;
            seen = &seen_source_mtime;
        } else if (key == "runtime") {
            destination = runtime;
            seen = &seen_runtime;
        } else if (key == "image") {
            destination = image;
            seen = &seen_image;
        } else if (key == "image_size") {
            destination = image_size ? image_size : &ignored_image_size;
            seen = &seen_image_size;
        } else if (key == "image_mtime") {
            destination = image_mtime ? image_mtime : &ignored_image_mtime;
            seen = &seen_image_mtime;
        } else if (key == "service_identity") {
            // Development compiler-service manifests carry the identity that
            // guards image regeneration.  The standalone `vj run` selector
            // validates the source, runtime, image container, and image
            // contents here; service ownership is enforced by the producer
            // before this process sees the manifest.
            destination = &ignored_service_identity;
            seen = &seen_service_identity;
        } else if (key == "compiler") {
            destination = compiler_fingerprint ? compiler_fingerprint : &ignored_compiler_fingerprint;
            seen = &seen_compiler_fingerprint;
        } else if (key == "graph_sha256") {
            destination = graph_fingerprint ? graph_fingerprint : &ignored_graph_fingerprint;
            seen = &seen_graph_fingerprint;
        }
        if (!destination || !seen || value.empty() || *seen) {
            std::fclose(input);
            return false;
        }
        *destination = value;
        *seen = true;
    }
    const bool complete = std::feof(input) && !std::ferror(input) && seen_format && seen_source &&
                          seen_source_fingerprint && seen_runtime && seen_image &&
                          (graph_sources == nullptr || graph_sources->empty() ||
                           (graph_fingerprint != nullptr && !graph_fingerprint->empty()));
    std::fclose(input);
    return complete;
}

inline bool run_prepared_image_path(const char* source, std::string* output) {
    if (!source || !output) return false;
    std::filesystem::path image(source);
    if (image.extension() != ".vj") return false;
    image.replace_extension(".vjimg");
    const std::string image_text = image.string();
    return run_prepared_canonical_path(image_text.c_str(), output);
}

inline bool run_linked_image_path(const char* source, const char* compiler_fingerprint,
                                  std::string* output) {
    if (!source || !output) return false;
    std::filesystem::path image(source);
    if (image.extension() != ".vj") return false;
    if (compiler_fingerprint && compiler_fingerprint[0] != '\0') {
        image.replace_extension(std::string(".linked.") + compiler_fingerprint + ".vjimg");
    } else {
        image.replace_extension(".linked.vjimg");
    }
    const std::string image_text = image.string();
    return run_prepared_canonical_path(image_text.c_str(), output);
}

inline bool run_startup_execution_index_is_valid(const BCModule* module) {
    if (!module || module->func_table.count > UINT32_MAX) {
        return false;
    }
    // Prepared images carry a fixed-width index inside the authenticated
    // bytecode artifact.  Validate it directly so selector admission does not
    // allocate or scan the diagnostic text manifest.  A malformed binary
    // index fails closed; textual parsing is only for older artifacts that do
    // not contain the extension.
    if (module->startup_execution_index) {
        constexpr uint32_t kStartupExecutionIndexVersion = 1;
        constexpr size_t kStartupExecutionIndexRecordSize = 16;
        const uint8_t* data = module->startup_execution_index;
        const size_t size = module->startup_execution_index_size;
        if (size < 8) return false;
        const auto read_u32 = [](const uint8_t* value) -> uint32_t {
            return static_cast<uint32_t>(value[0]) |
                   (static_cast<uint32_t>(value[1]) << 8U) |
                   (static_cast<uint32_t>(value[2]) << 16U) |
                   (static_cast<uint32_t>(value[3]) << 24U);
        };
        const uint32_t version = read_u32(data);
        const uint32_t function_count = read_u32(data + 4);
        if (version != kStartupExecutionIndexVersion ||
            function_count != module->func_table.count ||
            function_count > (size - 8U) / kStartupExecutionIndexRecordSize ||
            size != 8U + static_cast<size_t>(function_count) *
                            kStartupExecutionIndexRecordSize) {
            return false;
        }
        for (uint32_t index = 0; index < function_count; ++index) {
            const uint8_t* record = data + 8U +
                static_cast<size_t>(index) * kStartupExecutionIndexRecordSize;
            const uint32_t offset = read_u32(record);
            const uint32_t code_size = read_u32(record + 4);
            const uint32_t eager = read_u32(record + 8);
            const uint32_t reserved = read_u32(record + 12);
            const BCFuncDef& function = module->func_table.functions[index];
            if (reserved != 0 || eager > 1 || offset != function.code_offset ||
                code_size != function.code_size || offset > module->code_size ||
                code_size > module->code_size - offset ||
                (code_size == 0 && (function.flags & BC_FUNC_FLAG_NATIVE) == 0 &&
                 eager != 0)) {
                return false;
            }
        }
        return true;
    }
    if (!module->artifact_manifest || module->artifact_manifest_size == 0) {
        return false;
    }
    const std::string manifest(
        reinterpret_cast<const char*>(module->artifact_manifest),
        module->artifact_manifest_size);
    const std::string version_line = "startup-index\t1\n";
    const std::string count_prefix = "startup-function-count\t";
    const size_t version_offset = manifest.find(version_line);
    const size_t count_offset = manifest.find(count_prefix);
    if (version_offset == std::string::npos || count_offset == std::string::npos) return false;
    const size_t count_end = manifest.find('\n', count_offset);
    if (count_end == std::string::npos) return false;
    uint32_t function_count = 0;
    const std::string count_text = manifest.substr(
        count_offset + count_prefix.size(), count_end - count_offset - count_prefix.size());
    const auto count_result = std::from_chars(
        count_text.data(), count_text.data() + count_text.size(), function_count);
    if (count_result.ec != std::errc() || count_result.ptr != count_text.data() + count_text.size() ||
        function_count != module->func_table.count) {
        return false;
    }
    std::vector<uint8_t> seen(function_count, 0);
    size_t cursor = count_end + 1;
    size_t records = 0;
    while (cursor < manifest.size()) {
        const size_t line_end = manifest.find('\n', cursor);
        const size_t end = line_end == std::string::npos ? manifest.size() : line_end;
        const std::string line = manifest.substr(cursor, end - cursor);
        if (line.rfind("startup-function\t", 0) == 0) {
            std::vector<std::string> fields;
            size_t field_start = std::strlen("startup-function\t");
            while (field_start <= line.size()) {
                const size_t separator = line.find('\t', field_start);
                fields.push_back(line.substr(field_start, separator == std::string::npos
                                                       ? std::string::npos
                                                       : separator - field_start));
                if (separator == std::string::npos) break;
                field_start = separator + 1;
            }
            if (fields.size() != 4) return false;
            uint32_t index = 0;
            uint32_t offset = 0;
            uint32_t size = 0;
            uint32_t eager = 0;
            const auto parse = [](const std::string& text, uint32_t* value) {
                const auto result = std::from_chars(text.data(), text.data() + text.size(), *value);
                return result.ec == std::errc() && result.ptr == text.data() + text.size();
            };
            if (!parse(fields[0], &index) || !parse(fields[1], &offset) ||
                !parse(fields[2], &size) || !parse(fields[3], &eager) ||
                index >= function_count || seen[index] != 0 || eager > 1) {
                return false;
            }
            const BCFuncDef& function = module->func_table.functions[index];
            if (offset != function.code_offset || size != function.code_size ||
                (size > 0 && (static_cast<size_t>(offset) + size > module->code_size)) ||
                (size == 0 && (function.flags & BC_FUNC_FLAG_NATIVE) == 0)) {
                return false;
            }
            seen[index] = 1;
            ++records;
        }
        cursor = line_end == std::string::npos ? manifest.size() : line_end + 1;
    }
    return records == function_count &&
           std::all_of(seen.begin(), seen.end(), [](uint8_t value) { return value != 0; });
}

inline bool run_linked_module_has_lazy_bodies(const BCModule* module) {
    if (!module) return true;
    for (size_t index = 0; index < module->func_table.count; ++index) {
        const BCFuncDef* function = bc_func_get(module, static_cast<uint32_t>(index));
        if (function && function->reserved == BC_FUNC_BODY_LAZY) return true;
    }
    return false;
}

inline bool run_linked_metadata_closure_is_complete(const BCModule* module) {
    // Startup/prepared images intentionally carry compact contract records for
    // dependency graphs.  The canonical entry metadata is the only public
    // reflection surface restored by the application runner; dependency graph
    // records are execution contracts and must not force the full reflection
    // payload back into the image-selection path.
    // A linked image may legitimately have no local call-type graph when all
    // calls use the canonical entry metadata contract. The image reader has
    // already validated the serialized module; admission only requires that
    // the canonical metadata payload exists and passes its own validation.
    if (!module || module->metadata_size == 0 ||
        !bc_metadata_validate(module->metadata, module->metadata_size)) {
        return false;
    }
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (!graph.data || graph.size == 0 || !bc_metadata_validate(graph.data, graph.size)) {
            return false;
        }
        const BCMetadataProfile profile = bc_metadata_profile(graph.data, graph.size);
        if (profile != BC_METADATA_PROFILE_CONTRACT && profile != BC_METADATA_PROFILE_STANDARD) {
            return false;
        }
    }
    return true;
}

}  // namespace detail

inline bool vj_write_prepared_run_manifest(const char* source_path, const char* image_path,
                                           const char* compiler_fingerprint = nullptr,
                                           const std::vector<std::pair<std::string, std::string>>* graph_sources = nullptr) {
    std::string source;
    std::string image;
    char fingerprint[65] = {};
    if (!detail::run_prepared_canonical_path(source_path, &source) ||
        !detail::run_prepared_canonical_path(image_path, &image) ||
        !detail::run_prepared_source_fingerprint(source.c_str(), fingerprint)) {
        return false;
    }
    std::uintmax_t source_size = 0;
    std::intmax_t source_mtime = 0;
    if (!detail::run_prepared_source_stat(source.c_str(), &source_size, &source_mtime)) {
        return false;
    }
    std::uintmax_t image_size = 0;
    std::intmax_t image_mtime = 0;
    if (!detail::run_prepared_source_stat(image.c_str(), &image_size, &image_mtime)) {
        return false;
    }
    const std::string manifest = image + ".manifest";
    const std::string temporary_manifest = manifest + ".tmp." +
        std::to_string(static_cast<unsigned long long>(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::vector<std::pair<std::string, std::string>> discovered_graph;
    if (!graph_sources) {
        if (!detail::run_prepared_graph_records_from_cache(source, &discovered_graph)) return false;
        graph_sources = &discovered_graph;
    }
    std::string graph_fingerprint;
    if (!detail::run_prepared_graph_fingerprint_from_records(*graph_sources, &graph_fingerprint)) return false;
    FILE* output = std::fopen(temporary_manifest.c_str(), "wb");
    if (!output) return false;
    const int written = std::fprintf(output,
                                     "format=vj-prepared-run-1\nsource=%s\nsource_sha256=%s\n"
                                     "source_size=%ju\nsource_mtime=%jd\n"
                                     "runtime=%s\nimage=%s\nimage_size=%ju\nimage_mtime=%jd\n",
                                     source.c_str(), fingerprint, source_size, source_mtime,
                                     VJ_VERSION_STRING, image.c_str(), image_size, image_mtime);
    const int compiler_written = compiler_fingerprint && compiler_fingerprint[0] != '\0'
                                     ? std::fprintf(output, "compiler=%s\n", compiler_fingerprint)
                                     : 0;
    std::fprintf(output, "graph_sha256=%s\n", graph_fingerprint.c_str());
    for (const auto& record : *graph_sources) {
        std::fprintf(output, "graph_source\t%s\t%s\n", record.first.c_str(), record.second.c_str());
        std::uintmax_t size = 0;
        std::intmax_t mtime = 0;
        if (!detail::run_prepared_source_stat(record.first.c_str(), &size, &mtime) ||
            std::fprintf(output, "graph_stat\t%s\t%ju\t%jd\n",
                         record.first.c_str(), size, mtime) < 0) {
            std::fclose(output);
            std::remove(temporary_manifest.c_str());
            return false;
        }
    }
    const bool ok = written >= 0 && compiler_written >= 0 && std::fclose(output) == 0;
    if (!ok) {
        std::remove(temporary_manifest.c_str());
        return false;
    }
#ifdef _WIN32
    std::remove(manifest.c_str());
#endif
    if (std::rename(temporary_manifest.c_str(), manifest.c_str()) != 0) {
        std::remove(temporary_manifest.c_str());
        return false;
    }
    return true;
}

inline bool vj_write_linked_run_image_manifest(const char* source_path,
                                               const char* image_path,
                                               const char* compiler_fingerprint = nullptr,
                                               const std::vector<std::pair<std::string, std::string>>* graph_sources = nullptr) {
    std::string source;
    std::string image;
    char fingerprint[65] = {};
    if (!detail::run_prepared_canonical_path(source_path, &source) ||
        !detail::run_prepared_canonical_path(image_path, &image) ||
        !detail::run_prepared_source_fingerprint(source.c_str(), fingerprint)) {
        return false;
    }
    std::uintmax_t source_size = 0;
    std::intmax_t source_mtime = 0;
    if (!detail::run_prepared_source_stat(source.c_str(), &source_size, &source_mtime)) {
        return false;
    }
    std::uintmax_t image_size = 0;
    std::intmax_t image_mtime = 0;
    if (!detail::run_prepared_source_stat(image.c_str(), &image_size, &image_mtime)) {
        return false;
    }
    const std::string manifest = image + ".manifest";
    const std::string temporary_manifest = manifest + ".tmp." +
        std::to_string(static_cast<unsigned long long>(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::vector<std::pair<std::string, std::string>> discovered_graph;
    if (!graph_sources) {
        if (!detail::run_prepared_graph_records_from_cache(source, &discovered_graph)) return false;
        graph_sources = &discovered_graph;
    }
    std::string graph_fingerprint;
    if (!detail::run_prepared_graph_fingerprint_from_records(*graph_sources, &graph_fingerprint)) return false;
    FILE* output = std::fopen(temporary_manifest.c_str(), "wb");
    if (!output) return false;
    const int written = std::fprintf(output,
                                     "format=vj-linked-run-image-1\nsource=%s\nsource_sha256=%s\n"
                                     "source_size=%ju\nsource_mtime=%jd\n"
                                     "runtime=%s\nimage=%s\nimage_size=%ju\nimage_mtime=%jd\n",
                                     source.c_str(), fingerprint, source_size, source_mtime,
                                     VJ_VERSION_STRING, image.c_str(), image_size, image_mtime);
    const int compiler_written = compiler_fingerprint && compiler_fingerprint[0] != '\0'
                                     ? std::fprintf(output, "compiler=%s\n", compiler_fingerprint)
                                     : 0;
    std::fprintf(output, "graph_sha256=%s\n", graph_fingerprint.c_str());
    for (const auto& record : *graph_sources) {
        std::fprintf(output, "graph_source\t%s\t%s\n", record.first.c_str(), record.second.c_str());
        std::uintmax_t size = 0;
        std::intmax_t mtime = 0;
        if (!detail::run_prepared_source_stat(record.first.c_str(), &size, &mtime) ||
            std::fprintf(output, "graph_stat\t%s\t%ju\t%jd\n",
                         record.first.c_str(), size, mtime) < 0) {
            std::fclose(output);
            std::remove(temporary_manifest.c_str());
            return false;
        }
    }
    const bool ok = written >= 0 && compiler_written >= 0 && std::fclose(output) == 0;
    if (!ok) {
        std::remove(temporary_manifest.c_str());
        return false;
    }
#ifdef _WIN32
    std::remove(manifest.c_str());
#endif
    if (std::rename(temporary_manifest.c_str(), manifest.c_str()) != 0) {
        std::remove(temporary_manifest.c_str());
        return false;
    }
    return true;
}

inline bool vj_find_valid_prepared_run_image(const char* source_path,
                                             char image_path[PATH_MAX],
                                             const char* expected_compiler_fingerprint = nullptr,
                                             VjSelectedRunArtifact* selected_artifact = nullptr,
                                             const char* explicit_image_path = nullptr,
                                             bool trusted_local_artifact = false,
                                             bool local_admission_only = false) {
    if (!image_path) return false;
    image_path[0] = '\0';
    if (selected_artifact) *selected_artifact = VjSelectedRunArtifact{};
    std::string source;
    std::string image;
    if (!detail::run_prepared_canonical_path(source_path, &source) ||
        (explicit_image_path
             ? !detail::run_prepared_canonical_path(explicit_image_path, &image)
             : !detail::run_prepared_image_path(source.c_str(), &image))) {
        return false;
    }
    // Preserve the resolved candidate for diagnostics even when admission
    // later fails on a manifest, graph, compiler, or image-content check.
    // Callers use an empty path to mean that path resolution failed; losing
    // the candidate made stale-image investigation indistinguishable from
    // a missing artifact.
    if (image.size() >= PATH_MAX) return false;
    std::strcpy(image_path, image.c_str());
    const std::string manifest = image + ".manifest";
    std::string format;
    std::string recorded_source;
    std::string recorded_source_fingerprint;
    std::string runtime;
    std::string recorded_image;
    std::string recorded_graph_fingerprint;
    std::string recorded_compiler;
    std::string recorded_source_size;
    std::string recorded_source_mtime;
    std::string recorded_image_size;
    std::string recorded_image_mtime;
    std::vector<std::pair<std::string, std::string>> recorded_graph_sources;
    std::map<std::string, std::pair<std::string, std::string>> recorded_graph_stamps;
    if (!detail::run_prepared_read_manifest(manifest, &format, &recorded_source,
                                            &recorded_source_fingerprint, &runtime,
                                            &recorded_image, &recorded_graph_fingerprint,
                                            &recorded_graph_sources, &recorded_compiler,
                                            &recorded_source_size, &recorded_source_mtime,
                                            &recorded_graph_stamps, &recorded_image_size,
                                            &recorded_image_mtime) ||
        format != "vj-prepared-run-1" || runtime != VJ_VERSION_STRING ||
        recorded_source != source || recorded_image != image ||
        recorded_source_fingerprint.size() != 64) {
        return false;
    }
    if (expected_compiler_fingerprint &&
        (expected_compiler_fingerprint[0] == '\0' ||
         recorded_compiler != expected_compiler_fingerprint)) {
        return false;
    }
    // A prepared image may contain imported executable state.  An entry-only
    // fingerprint is therefore insufficient: accepting a manifest without a
    // complete graph identity can execute stale dependency code after an
    // imported source changes.  V8 snapshot validity is fail-closed at this
    // boundary, so legacy/incomplete manifests must be rebuilt.
    if (recorded_graph_fingerprint.empty() || recorded_graph_sources.empty() ||
        !detail::run_prepared_is_sha256(recorded_graph_fingerprint)) {
        return false;
    }
    std::string current_graph_fingerprint;
    if (!detail::run_prepared_graph_fingerprint_from_records(
            recorded_graph_sources, &current_graph_fingerprint, &source,
            &recorded_source_fingerprint) ||
        current_graph_fingerprint != recorded_graph_fingerprint) {
        return false;
    }
    if ((trusted_local_artifact || local_admission_only) &&
        !detail::run_prepared_image_matches(image, recorded_image_size,
                                            recorded_image_mtime)) {
        return false;
    }
    // A launcher may authenticate manifest/source/compiler/image identity,
    // then exec the runtime to deserialize once. Do not materialize and throw
    // away a module merely to choose the same local artifact in a child.
    if (local_admission_only) return true;
    uint8_t* state = nullptr;
    size_t state_size = 0;
    VjStartupImageStatus status = VJ_STARTUP_IMAGE_OK;
    BCModule* module = trusted_local_artifact
        ? vj_startup_image_read_prepared_trusted(
              image.c_str(), &state, &state_size, &status)
        : vj_startup_image_read_prepared(
              image.c_str(), &state, &state_size, &status);
    if (!module || status != VJ_STARTUP_IMAGE_OK) {
        vj_startup_image_free_state(state);
        return false;
    }
    if (image.size() >= PATH_MAX) {
        bc_module_destroy(module);
        vj_startup_image_free_state(state);
        return false;
    }
    if (!detail::run_startup_execution_index_is_valid(module)) {
        bc_module_destroy(module);
        vj_startup_image_free_state(state);
        return false;
    }
    if (selected_artifact) {
        selected_artifact->module = module;
        selected_artifact->prepared_state = state;
        selected_artifact->prepared_state_size = state_size;
        selected_artifact->has_prepared_state = true;
    } else {
        bc_module_destroy(module);
        vj_startup_image_free_state(state);
    }
    std::strcpy(image_path, image.c_str());
    return true;
}

inline bool vj_find_valid_linked_run_image(const char* source_path,
                                           char image_path[PATH_MAX],
                                           const char* expected_compiler_fingerprint = nullptr,
                                           VjSelectedRunArtifact* selected_artifact = nullptr,
                                           const char* explicit_image_path = nullptr,
                                           bool local_admission_only = false) {
    if (!image_path) return false;
    image_path[0] = '\0';
    if (selected_artifact) *selected_artifact = VjSelectedRunArtifact{};
    std::string source;
    std::string image;
    const auto reject = [&](const char* reason) {
        if (std::getenv("VJ_STARTUP_IMAGE_DEBUG")) {
            std::fprintf(stderr, "[vj startup-image] linked admission reject reason=%s image=%s\n",
                         reason ? reason : "unknown", image.c_str());
        }
        return false;
    };
    if (!detail::run_prepared_canonical_path(source_path, &source) ||
        (explicit_image_path
             ? !detail::run_prepared_canonical_path(explicit_image_path, &image)
             : !detail::run_linked_image_path(source.c_str(), expected_compiler_fingerprint, &image))) {
        return false;
    }
    if (image.size() >= PATH_MAX) return false;
    std::strcpy(image_path, image.c_str());
    const std::string manifest = image + ".manifest";
    std::string format;
    std::string recorded_source;
    std::string recorded_source_fingerprint;
    std::string runtime;
    std::string recorded_image;
    std::string recorded_compiler;
    std::string recorded_graph_fingerprint;
    std::vector<std::pair<std::string, std::string>> recorded_graph_sources;
    std::string recorded_source_size;
    std::string recorded_source_mtime;
    std::map<std::string, std::pair<std::string, std::string>> recorded_graph_stamps;
    std::string recorded_image_size;
    std::string recorded_image_mtime;
    if (!detail::run_prepared_read_manifest(manifest, &format, &recorded_source,
                                            &recorded_source_fingerprint, &runtime,
                                            &recorded_image, &recorded_graph_fingerprint,
                                            &recorded_graph_sources, &recorded_compiler,
                                            &recorded_source_size,
                                            &recorded_source_mtime,
                                            &recorded_graph_stamps,
                                            &recorded_image_size,
                                            &recorded_image_mtime) ||
        format != "vj-linked-run-image-1" || runtime != VJ_VERSION_STRING ||
        recorded_source != source || recorded_image != image ||
        recorded_source_fingerprint.size() != 64) {
        return false;
    }
    if (expected_compiler_fingerprint &&
        (expected_compiler_fingerprint[0] == '\0' ||
         recorded_compiler != expected_compiler_fingerprint)) {
        return false;
    }
    // Linked startup images have the same imported-code invalidation risk as
    // prepared images.  Do not execute an entry-only legacy manifest.
    if (recorded_graph_fingerprint.empty() || recorded_graph_sources.empty() ||
        !detail::run_prepared_is_sha256(recorded_graph_fingerprint)) {
        return false;
    }
    std::string current_graph_fingerprint;
    if (!detail::run_prepared_graph_fingerprint_from_records(
            recorded_graph_sources, &current_graph_fingerprint, &source,
            &recorded_source_fingerprint) ||
        current_graph_fingerprint != recorded_graph_fingerprint) {
        return false;
    }
    if (!detail::run_prepared_image_matches(image, recorded_image_size,
                                            recorded_image_mtime)) {
        return reject("image-stat-mismatch");
    }
    // The launcher-owned source graph and image stat checks are sufficient
    // for candidate selection. The runtime still validates the container
    // structure and deserializes it exactly once after exec.
    if (local_admission_only) return true;
    VjStartupImageStatus status = VJ_STARTUP_IMAGE_OK;
    BCModule* module = vj_startup_image_read_module_trusted(image.c_str(), &status);
    if (!module || status != VJ_STARTUP_IMAGE_OK) {
        if (module) bc_module_destroy(module);
        return reject("image-deserialize");
    }
    // vj_startup_image_read_module has already authenticated the serialized
    // image and its module manifest. A linked image may omit optional
    // reflection/call-graph sections while still being a complete executable
    // artifact; admission only needs to reject deferred bodies that would
    // re-enter the source compiler.
    const bool has_unmaterializable_lazy_bodies =
        detail::run_linked_module_has_lazy_bodies(module) &&
        !bc_module_has_mapped_lazy_bodies(module);
    // The outer image checksum proves that the bytes were not truncated, but
    // it does not prove that the executable metadata and every call-type
    // graph are usable by the VM. Reject an incomplete linked image before
    // the source-free fast path enters application code; a producer must then
    // rebuild the executable closure instead of allowing a late undefined
    // qualified binding during initialization.
    const bool incomplete_metadata_closure =
        !detail::run_linked_metadata_closure_is_complete(module);
    if (has_unmaterializable_lazy_bodies || incomplete_metadata_closure ||
        image.size() >= PATH_MAX) {
        bc_module_destroy(module);
        return reject("lazy-body-or-metadata-closure");
    }
    if (selected_artifact) {
        selected_artifact->module = module;
    } else {
        bc_module_destroy(module);
    }
    std::strcpy(image_path, image.c_str());
    return true;
}

// Explicit image execution must use the same authenticated source-graph and
// compiler-identity contract as adjacent-image selection.  The standalone
// artifact path is intentionally allowed to omit a sidecar manifest for
// images produced by the low-level public API; callers that do have a
// manifest must not bypass it by invoking the application runner directly.
inline bool vj_find_valid_explicit_run_image(
    const char* explicit_image_path, const char* expected_compiler_fingerprint,
    char image_path[PATH_MAX], VjSelectedRunArtifact* selected_artifact = nullptr,
    bool local_admission_only = false) {
    if (!explicit_image_path || !image_path) return false;
    image_path[0] = '\0';
    if (selected_artifact) *selected_artifact = VjSelectedRunArtifact{};

    std::string image;
    if (!detail::run_prepared_canonical_path(explicit_image_path, &image)) return false;
    const std::string manifest = image + ".manifest";
    std::string format;
    std::string source;
    std::string source_fingerprint;
    std::string runtime;
    std::string recorded_image;
    std::string graph_fingerprint;
    std::string compiler_fingerprint;
    std::string source_size;
    std::string source_mtime;
    std::vector<std::pair<std::string, std::string>> graph_sources;
    std::map<std::string, std::pair<std::string, std::string>> graph_stamps;
    if (!detail::run_prepared_read_manifest(
            manifest, &format, &source, &source_fingerprint, &runtime, &recorded_image,
            &graph_fingerprint, &graph_sources, &compiler_fingerprint, &source_size,
            &source_mtime, &graph_stamps)) {
        return false;
    }
    std::string canonical_source;
    if (!detail::run_prepared_canonical_path(source.c_str(), &canonical_source) ||
        recorded_image != image || source != canonical_source ||
        runtime != VJ_VERSION_STRING ||
        (expected_compiler_fingerprint &&
         (expected_compiler_fingerprint[0] == '\0' ||
          compiler_fingerprint != expected_compiler_fingerprint))) {
        return false;
    }

    if (format == "vj-prepared-run-1") {
        return vj_find_valid_prepared_run_image(
            canonical_source.c_str(), image_path, expected_compiler_fingerprint,
            selected_artifact, image.c_str(), false, local_admission_only);
    }
    if (format == "vj-linked-run-image-1") {
        return vj_find_valid_linked_run_image(
            canonical_source.c_str(), image_path, expected_compiler_fingerprint,
            selected_artifact, image.c_str(), local_admission_only);
    }
    return false;
}

inline bool vj_find_valid_linked_run_artifact(const char* source_path,
                                              char artifact_path[PATH_MAX],
                                              const char* expected_compiler_fingerprint = nullptr,
                                              VjSelectedRunArtifact* selected_artifact = nullptr) {
    if (!artifact_path) return false;
    artifact_path[0] = '\0';
    if (selected_artifact) *selected_artifact = VjSelectedRunArtifact{};
    std::string source;
    if (!detail::run_prepared_canonical_path(source_path, &source)) return false;
    std::filesystem::path artifact(source);
    if (artifact.extension() != ".vj") return false;
    artifact.replace_extension(".vjbc");
    const std::string artifact_text = artifact.string();
    BCModule* module = bc_read_file(artifact_text.c_str());
    if (!module || !module->artifact_manifest || module->artifact_manifest_size == 0) {
        if (module) bc_module_destroy(module);
        return false;
    }

    const std::string manifest(
        reinterpret_cast<const char*>(module->artifact_manifest),
        module->artifact_manifest_size);
    const std::string entry_line = "entry\t" + source + "\n";
    bool valid = manifest.find("schema\tvj.application-artifact.v3\n") !=
                     std::string::npos &&
                 manifest.find(entry_line) != std::string::npos;
    struct LinkedModuleRecord {
        std::string path;
        std::string fingerprint;
        std::uintmax_t size = 0;
        std::intmax_t mtime_ticks = 0;
    };
    std::map<size_t, LinkedModuleRecord> recorded_modules;
    size_t module_count = 0;
    bool compiler_matches = expected_compiler_fingerprint == nullptr;
    bool compiler_seen = false;
    size_t cursor = 0;
    while (valid && cursor < manifest.size()) {
        const size_t line_end = manifest.find('\n', cursor);
        const size_t end = line_end == std::string::npos ? manifest.size() : line_end;
        const std::string line = manifest.substr(cursor, end - cursor);
        if (line.rfind("module-count\t", 0) == 0) {
            const char* count_text = line.c_str() + std::strlen("module-count\t");
            char* parse_end = nullptr;
            const unsigned long parsed = std::strtoul(count_text, &parse_end, 10);
            if (parse_end == count_text || *parse_end != '\0') valid = false;
            else module_count = static_cast<size_t>(parsed);
        } else if (line.rfind("module\t", 0) == 0) {
            std::vector<std::string> fields;
            size_t field_start = 0;
            while (field_start <= line.size()) {
                const size_t field_end = line.find('\t', field_start);
                fields.emplace_back(line.substr(field_start,
                                                field_end == std::string::npos
                                                    ? std::string::npos
                                                    : field_end - field_start));
                if (field_end == std::string::npos) break;
                field_start = field_end + 1;
            }
            if (fields.size() != 6 || fields[0] != "module" || fields[1].empty() ||
                fields[2].empty() || !detail::run_prepared_is_sha256(fields[3]) ||
                fields[4].empty() ||
                fields[5].empty()) {
                valid = false;
            } else {
                size_t module_index = 0;
                const auto index_result = std::from_chars(
                    fields[1].data(), fields[1].data() + fields[1].size(), module_index);
                std::uintmax_t source_size = 0;
                const auto size_result = std::from_chars(
                    fields[4].data(), fields[4].data() + fields[4].size(), source_size);
                std::intmax_t source_mtime = 0;
                const auto mtime_result = std::from_chars(
                    fields[5].data(), fields[5].data() + fields[5].size(), source_mtime);
                if (index_result.ec != std::errc{} ||
                    index_result.ptr != fields[1].data() + fields[1].size() ||
                    size_result.ec != std::errc{} ||
                    size_result.ptr != fields[4].data() + fields[4].size() ||
                    mtime_result.ec != std::errc{} ||
                    mtime_result.ptr != fields[5].data() + fields[5].size() ||
                    !recorded_modules.emplace(module_index,
                                              LinkedModuleRecord{fields[2], fields[3],
                                                                 source_size, source_mtime})
                         .second) {
                    valid = false;
                }
            }
        } else if (line.rfind("compiler\t", 0) == 0) {
            const std::string recorded = line.substr(std::strlen("compiler\t"));
            compiler_seen = true;
            compiler_matches = expected_compiler_fingerprint &&
                               expected_compiler_fingerprint[0] != '\0' &&
                               recorded == expected_compiler_fingerprint;
        }
        cursor = line_end == std::string::npos ? manifest.size() : line_end + 1;
    }
    if (valid && module_count > 0 && recorded_modules.size() == module_count) {
        for (size_t index = 0; index < module_count; ++index) {
            const auto record = recorded_modules.find(index);
            if (record == recorded_modules.end()) {
                valid = false;
                break;
            }
            std::uintmax_t current_size = 0;
            std::intmax_t current_mtime = 0;
            if (!detail::run_prepared_source_stat(record->second.path.c_str(), &current_size,
                                                  &current_mtime) ||
                current_size != record->second.size ||
                current_mtime != record->second.mtime_ticks) {
                valid = false;
                break;
            }
            char current_fingerprint[65] = {};
            if (!detail::run_prepared_source_fingerprint(record->second.path.c_str(),
                                                         current_fingerprint) ||
                record->second.fingerprint != current_fingerprint) {
                valid = false;
                break;
            }
        }
    } else {
                    valid = false;
    }
    valid = valid &&
            (!expected_compiler_fingerprint || (compiler_seen && compiler_matches)) &&
            detail::run_linked_metadata_closure_is_complete(module);
    if (!valid || artifact_text.size() >= PATH_MAX) {
        bc_module_destroy(module);
        return false;
    }
    if (selected_artifact) {
        selected_artifact->module = module;
    } else {
        bc_module_destroy(module);
    }
    std::strcpy(artifact_path, artifact_text.c_str());
    return true;
}

}  // namespace vj::cli
