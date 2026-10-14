#pragma once

#include "vj/crypto.hpp"
#include "vj/run_cache_contract.hpp"
#include "vj/version.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#if defined(__APPLE__)
#include <algorithm>
#include <array>
#include <vector>
#include <sys/types.h>
#endif
#ifndef _WIN32
#include <pthread.h>
#endif

namespace vj::cli {

#if defined(__APPLE__)
struct RunIdentityIgnoredRange {
    uint64_t begin;
    uint64_t end;
};

inline uint32_t run_identity_read_u32_le(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

// Mach-O's N_OSO stab entries are linker/debugger records. Zig's content
// addressed object directories and archive member timestamps can change
// between identical links, even when executable sections and archive bytes
// are unchanged. Normalize only those debug fields, LC_UUID, and the derived
// ad-hoc signature; all executable and dynamic-linker data remains hashed.
inline bool run_identity_hash_macho(FILE* input, uint64_t file_size,
                                    uint8_t output[VJ_SHA256_DIGEST_SIZE],
                                    bool* recognized) {
    if (!input || !output || !recognized) return false;
    *recognized = false;
    std::array<uint8_t, 32> header{};
    if (file_size < header.size() || ::fseeko(input, 0, SEEK_SET) != 0 ||
        std::fread(header.data(), 1, header.size(), input) != header.size()) {
        return false;
    }
    // MH_MAGIC_64 in the little-endian form emitted for supported macOS builds.
    if (header[0] != 0xcf || header[1] != 0xfa ||
        header[2] != 0xed || header[3] != 0xfe) {
        return true;
    }
    *recognized = true;

    const uint32_t command_count = run_identity_read_u32_le(header.data() + 16);
    const uint32_t command_bytes = run_identity_read_u32_le(header.data() + 20);
    if (command_count > 100000 || command_bytes > 16 * 1024 * 1024 ||
        command_bytes > file_size - header.size()) return false;
    std::vector<uint8_t> commands(command_bytes);
    if (::fseeko(input, static_cast<off_t>(header.size()), SEEK_SET) != 0 ||
        std::fread(commands.data(), 1, commands.size(), input) != commands.size()) {
        return false;
    }

    std::vector<RunIdentityIgnoredRange> ignored;
    uint32_t symbol_offset = 0;
    uint32_t symbol_count = 0;
    uint32_t string_offset = 0;
    uint32_t string_size = 0;
    bool has_symbol_table = false;
    size_t command_position = 0;
    for (uint32_t index = 0; index < command_count; ++index) {
        if (command_position > commands.size() ||
            commands.size() - command_position < 8) return false;
        const uint8_t* const command = commands.data() + command_position;
        const uint32_t kind = run_identity_read_u32_le(command);
        const uint32_t size = run_identity_read_u32_le(command + 4);
        if (size < 8 || size > commands.size() - command_position) return false;
        if (kind == 0x1b) { // LC_UUID
            if (size < 24) return false;
            ignored.push_back({header.size() + command_position + 8,
                               header.size() + command_position + 24});
        } else if (kind == 0x1d) { // LC_CODE_SIGNATURE
            if (size < 16) return false;
            const uint64_t start = run_identity_read_u32_le(command + 8);
            const uint64_t length = run_identity_read_u32_le(command + 12);
            if (start > file_size || length > file_size - start) return false;
            if (length != 0) ignored.push_back({start, start + length});
        } else if (kind == 0x2) { // LC_SYMTAB
            if (size < 24 || has_symbol_table) return false;
            has_symbol_table = true;
            symbol_offset = run_identity_read_u32_le(command + 8);
            symbol_count = run_identity_read_u32_le(command + 12);
            string_offset = run_identity_read_u32_le(command + 16);
            string_size = run_identity_read_u32_le(command + 20);
        }
        command_position += size;
    }
    if (command_position != commands.size()) return false;

    constexpr uint64_t kNList64Size = 16;
    if (has_symbol_table) {
        const uint64_t symbols_size = static_cast<uint64_t>(symbol_count) * kNList64Size;
        if (symbols_size / kNList64Size != symbol_count ||
            symbol_offset > file_size || symbols_size > file_size - symbol_offset ||
            string_offset > file_size || string_size > file_size - string_offset ||
            symbol_count > 2000000) return false;
        std::vector<uint8_t> symbols(static_cast<size_t>(symbols_size));
        if (::fseeko(input, static_cast<off_t>(symbol_offset), SEEK_SET) != 0 ||
            std::fread(symbols.data(), 1, symbols.size(), input) != symbols.size()) {
            return false;
        }
        std::vector<uint32_t> string_indexes;
        string_indexes.reserve(symbol_count);
        std::vector<RunIdentityIgnoredRange> oso_strings;
        std::array<uint8_t, 4096> name_buffer{};
        for (uint32_t index = 0; index < symbol_count; ++index) {
            const size_t entry_offset = static_cast<size_t>(index) * kNList64Size;
            const uint32_t name_index = run_identity_read_u32_le(
                symbols.data() + entry_offset);
            const uint8_t symbol_kind = symbols[entry_offset + 4];
            if (name_index >= string_size) return false;
            if (symbol_kind != 0x66) {
                string_indexes.push_back(name_index);
                continue;
            } // N_STAB | N_OSO

            ignored.push_back({static_cast<uint64_t>(symbol_offset) + entry_offset + 8,
                               static_cast<uint64_t>(symbol_offset) + entry_offset + 16});
            const uint64_t name_start = static_cast<uint64_t>(string_offset) + name_index;
            const uint64_t remaining = static_cast<uint64_t>(string_size) - name_index;
            const size_t read_size = static_cast<size_t>(
                remaining < name_buffer.size() ? remaining : name_buffer.size());
            if (read_size == 0 ||
                ::fseeko(input, static_cast<off_t>(name_start), SEEK_SET) != 0 ||
                std::fread(name_buffer.data(), 1, read_size, input) != read_size) {
                return false;
            }
            size_t name_length = 0;
            while (name_length < read_size && name_buffer[name_length] != 0) ++name_length;
            if (name_length == read_size) return false;
            oso_strings.push_back({name_index, name_index + name_length});
        }

        std::sort(oso_strings.begin(), oso_strings.end(),
                  [](const auto& left, const auto& right) {
                      return left.begin < right.begin;
                  });
        std::sort(string_indexes.begin(), string_indexes.end());
        for (const auto& name : oso_strings) {
            const auto shared_name = std::lower_bound(
                string_indexes.begin(), string_indexes.end(),
                static_cast<uint32_t>(name.begin));
            if (shared_name != string_indexes.end() && *shared_name < name.end) {
                // Do not normalize bytes that also name a non-debug symbol.
                return false;
            }
            ignored.push_back({static_cast<uint64_t>(string_offset) + name.begin,
                               static_cast<uint64_t>(string_offset) + name.end});
        }
    }

    std::sort(ignored.begin(), ignored.end(), [](const auto& left, const auto& right) {
        return left.begin < right.begin;
    });
    VjSHA256Context context{};
    vj_sha256_init(&context);
    std::array<uint8_t, 65536> buffer{};
    uint64_t offset = 0;
    size_t range_index = 0;
    while (offset < file_size) {
        const size_t length = static_cast<size_t>(
            file_size - offset < buffer.size() ? file_size - offset : buffer.size());
        if (::fseeko(input, static_cast<off_t>(offset), SEEK_SET) != 0 ||
            std::fread(buffer.data(), 1, length, input) != length) return false;
        while (range_index < ignored.size() && ignored[range_index].end <= offset) {
            ++range_index;
        }
        size_t current_range = range_index;
        while (current_range < ignored.size() && ignored[current_range].begin < offset + length) {
            const uint64_t begin = ignored[current_range].begin > offset
                ? ignored[current_range].begin : offset;
            const uint64_t end = ignored[current_range].end < offset + length
                ? ignored[current_range].end : offset + length;
            if (begin < end) {
                std::memset(buffer.data() + (begin - offset), 0,
                            static_cast<size_t>(end - begin));
            }
            ++current_range;
        }
        vj_sha256_update(&context, buffer.data(), length);
        offset += length;
    }
    vj_sha256_final(&context, output);
    return true;
}
#endif

inline bool run_identity_hash_file(const char* path, uint8_t output[VJ_SHA256_DIGEST_SIZE]) {
    if (!path || path[0] == '\0' || !output) return false;
    FILE* input = std::fopen(path, "rb");
    if (!input) return false;
#if defined(__APPLE__)
    if (::fseeko(input, 0, SEEK_END) != 0) {
        std::fclose(input);
        return false;
    }
    const off_t file_size_value = ::ftello(input);
    if (file_size_value < 0 || ::fseeko(input, 0, SEEK_SET) != 0) {
        std::fclose(input);
        return false;
    }
    bool recognized_macho = false;
    const bool normalized = run_identity_hash_macho(
        input, static_cast<uint64_t>(file_size_value), output, &recognized_macho);
    if (recognized_macho || !normalized) {
        std::fclose(input);
        return normalized;
    }
    if (::fseeko(input, 0, SEEK_SET) != 0) {
        std::fclose(input);
        return false;
    }
#endif
    VjSHA256Context file_context{};
    vj_sha256_init(&file_context);
    uint8_t buffer[65536];
    while (!std::feof(input) && !std::ferror(input)) {
        const std::size_t count = std::fread(buffer, 1, sizeof(buffer), input);
        if (count == 0) break;
        vj_sha256_update(&file_context, buffer, count);
    }
    const bool complete = !std::ferror(input);
    std::fclose(input);
    if (!complete) return false;
    vj_sha256_final(&file_context, output);
    return true;
}

struct RunIdentityFileDigestJob {
    const char* path = nullptr;
    uint8_t digest[VJ_SHA256_DIGEST_SIZE] = {};
    bool succeeded = false;
};

#ifndef _WIN32
inline void* run_identity_hash_file_worker(void* opaque) {
    auto* const job = static_cast<RunIdentityFileDigestJob*>(opaque);
    if (job) {
        job->succeeded = run_identity_hash_file(job->path, job->digest);
    }
    return nullptr;
}
#endif

inline void run_identity_append_file_digest(VjSHA256Context* context,
                                            const char* role,
                                            const uint8_t digest[VJ_SHA256_DIGEST_SIZE]) {
    if (!context || !role || !digest) return;
    const std::size_t role_size = std::strlen(role);
    vj_sha256_update(context, reinterpret_cast<const uint8_t*>(role), role_size);
    const uint8_t separator = 0;
    vj_sha256_update(context, &separator, 1);
    vj_sha256_update(context, digest, VJ_SHA256_DIGEST_SIZE);
}

inline bool run_compiler_identity(const char* compiler_path, const char* runtime_path,
                                  char output[65]) {
    if (!output) return false;
    output[0] = '\0';
    VjSHA256Context context{};
    vj_sha256_init(&context);
    constexpr char domain[] = "vj-run-compiler-and-runtime-v1";
    vj_sha256_update(&context, reinterpret_cast<const uint8_t*>(domain),
                     sizeof(domain));
    vj_sha256_update(&context, reinterpret_cast<const uint8_t*>(VJ_VERSION_STRING),
                     std::strlen(VJ_VERSION_STRING));
    vj_sha256_update(&context,
                     reinterpret_cast<const uint8_t*>(&VJ_RUN_CACHE_ABI_VERSION),
                     sizeof(VJ_RUN_CACHE_ABI_VERSION));
    vj_sha256_update(&context,
                     reinterpret_cast<const uint8_t*>(VJ_RUN_COMPILER_IDENTITY_CONTRACT),
                     sizeof(VJ_RUN_COMPILER_IDENTITY_CONTRACT));
    vj_sha256_update(&context,
                     reinterpret_cast<const uint8_t*>(VJ_RUN_ARTIFACT_FORMAT_VERSIONS),
                     sizeof(VJ_RUN_ARTIFACT_FORMAT_VERSIONS));
    RunIdentityFileDigestJob compiler_job{compiler_path};
    RunIdentityFileDigestJob runtime_job{runtime_path};
#ifndef _WIN32
    pthread_t compiler_thread{};
    pthread_t runtime_thread{};
    const int compiler_create_status = pthread_create(
        &compiler_thread, nullptr, run_identity_hash_file_worker, &compiler_job);
    if (compiler_create_status == 0) {
        const int runtime_create_status = pthread_create(
            &runtime_thread, nullptr, run_identity_hash_file_worker, &runtime_job);
        const int compiler_join_status = pthread_join(compiler_thread, nullptr);
        if (compiler_join_status != 0) return false;
        if (runtime_create_status == 0) {
            if (pthread_join(runtime_thread, nullptr) != 0) return false;
        } else if (!run_identity_hash_file(runtime_path, runtime_job.digest)) {
            return false;
        } else {
            runtime_job.succeeded = true;
        }
    } else if (!run_identity_hash_file(compiler_path, compiler_job.digest) ||
               !run_identity_hash_file(runtime_path, runtime_job.digest)) {
        return false;
    } else {
        compiler_job.succeeded = true;
        runtime_job.succeeded = true;
    }
#else
    compiler_job.succeeded = run_identity_hash_file(compiler_path, compiler_job.digest);
    runtime_job.succeeded = run_identity_hash_file(runtime_path, runtime_job.digest);
#endif
    if (!compiler_job.succeeded || !runtime_job.succeeded) return false;
    run_identity_append_file_digest(&context, "compiler", compiler_job.digest);
    run_identity_append_file_digest(&context, "runtime", runtime_job.digest);
    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    vj_sha256_final(&context, digest);
    for (std::size_t index = 0; index < VJ_SHA256_DIGEST_SIZE; ++index) {
        std::snprintf(output + index * 2, 3, "%02x", digest[index]);
    }
    output[64] = '\0';
    return true;
}

}  // namespace vj::cli
