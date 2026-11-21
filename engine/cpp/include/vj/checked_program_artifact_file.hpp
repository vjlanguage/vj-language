#ifndef VJ_CPP_CHECKED_PROGRAM_ARTIFACT_FILE_HPP
#define VJ_CPP_CHECKED_PROGRAM_ARTIFACT_FILE_HPP

#include "vj/checked_program_artifact.hpp"
#include "vj/startup_trace_event.h"
#include <cstdio>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string_view>
#include <vector>
#if defined(VJ_PRODUCER_FAST_SHA256)
#define MBEDTLS_CONFIG_FILE "vj/producer_sha256_config.h"
#include <mbedtls/sha256.h>
#undef MBEDTLS_CONFIG_FILE
#endif
#if defined(__APPLE__)
#include <mach-o/loader.h>
#endif
#ifndef _WIN32
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__ELF__)
#include <elf.h>
#endif
#endif

namespace vj::engine::cpp {

#if defined(VJ_PRODUCER_FAST_SHA256)
[[nodiscard]] inline bool producer_image_sha256_runtime_ready() noexcept {
    // Mbed TLS caches its ARM feature probe in non-atomic statics. Perform
    // the first compression under C++'s thread-safe static initialization
    // before any other producer digest can enter that implementation.
    static const bool ready = []() noexcept {
        mbedtls_sha256_context state{};
        mbedtls_sha256_init(&state);
        std::array<unsigned char, 64> block{};
        std::array<unsigned char, 32> digest{};
        const bool ok = mbedtls_sha256_starts(&state, 0) == 0 &&
            mbedtls_sha256_update(&state, block.data(), block.size()) == 0 &&
            mbedtls_sha256_finish(&state, digest.data()) == 0;
        mbedtls_sha256_free(&state);
        return ok;
    }();
    return ready;
}
#endif

class ProducerImageSha256 final {
public:
    ProducerImageSha256() noexcept {
#if defined(VJ_PRODUCER_FAST_SHA256)
        mbedtls_sha256_init(&state_);
        valid_ = producer_image_sha256_runtime_ready() && mbedtls_sha256_starts(&state_, 0) == 0;
#else
        valid_ = crypto_hash_sha256_init(&state_) == 0;
#endif
    }
    ~ProducerImageSha256() noexcept {
#if defined(VJ_PRODUCER_FAST_SHA256)
        mbedtls_sha256_free(&state_);
#endif
    }
    ProducerImageSha256(const ProducerImageSha256&) = delete;
    ProducerImageSha256& operator=(const ProducerImageSha256&) = delete;
    bool update(const void* data, std::size_t size) noexcept {
        if (!valid_) return false;
#if defined(VJ_PRODUCER_FAST_SHA256)
        valid_ = mbedtls_sha256_update(&state_, static_cast<const unsigned char*>(data), size) == 0;
#else
        valid_ = crypto_hash_sha256_update(&state_, static_cast<const unsigned char*>(data), size) == 0;
#endif
        return valid_;
    }
    bool finish(CheckedProgramArtifact::Digest& digest) noexcept {
        if (!valid_) return false;
#if defined(VJ_PRODUCER_FAST_SHA256)
        valid_ = mbedtls_sha256_finish(&state_, digest.data()) == 0;
#else
        valid_ = crypto_hash_sha256_final(&state_, digest.data()) == 0;
#endif
        return valid_;
    }
private:
#if defined(VJ_PRODUCER_FAST_SHA256)
    mbedtls_sha256_context state_{};
#else
    crypto_hash_sha256_state state_{};
#endif
    bool valid_ = false;
};

[[nodiscard]] inline bool hash_checked_artifact_producer_file(
    const char* executable, CheckedProgramArtifact::Digest& digest, std::string& error) {
    auto* input = std::fopen(executable, "rb");
    if (!input) { error = "cannot read checked artifact producer executable"; return false; }
    crypto_hash_sha256_state context{};
    crypto_hash_sha256_init(&context);
    std::array<std::uint8_t, 65536> buffer{};
    while (const auto count = std::fread(buffer.data(), 1, buffer.size(), input))
        crypto_hash_sha256_update(&context, buffer.data(), count);
    const bool failed = std::ferror(input) != 0;
    const int closed = std::fclose(input);
    if (failed || closed) { error = "cannot hash checked artifact producer executable"; return false; }
    crypto_hash_sha256_final(&context, digest.data());
    return true;
}

[[nodiscard]] inline bool checked_artifact_producer_identity(
    const char* executable, CheckedProgramArtifact::Digest& digest, std::string& error) {
    error.clear();
    if (!executable || !*executable) { error = "invalid checked artifact producer path"; return false; }
#if defined(__APPLE__)
    // Mach-O's LC_UUID is the link-image build ID. The release package treats
    // the linked executable as immutable; reading its load-command region
    // avoids scanning the executable body during every startup.
    auto* input = std::fopen(executable, "rb");
    if (!input) { error = "cannot read checked artifact producer executable"; return false; }
    mach_header_64 header{};
    const bool header_read = std::fread(&header, 1, sizeof(header), input) == sizeof(header);
    constexpr std::uint32_t max_load_commands = 4U * 1024U * 1024U;
    if (header_read && header.magic == MH_MAGIC_64 && header.sizeofcmds <= max_load_commands) {
        std::vector<std::uint8_t> commands(header.sizeofcmds);
        const bool commands_read = std::fread(commands.data(), 1, commands.size(), input) == commands.size();
        std::fclose(input);
        if (commands_read) {
            std::size_t offset = 0;
            for (std::uint32_t command_index = 0; command_index < header.ncmds; ++command_index) {
                if (offset > commands.size() || commands.size() - offset < sizeof(load_command))
                    break;
                std::uint32_t command = 0;
                std::uint32_t command_size = 0;
                std::memcpy(&command, commands.data() + offset, sizeof(command));
                std::memcpy(&command_size, commands.data() + offset + sizeof(command), sizeof(command_size));
                if (command_size < sizeof(load_command) || (command_size & 3U) != 0 ||
                    command_size > commands.size() - offset) {
                    break;
                }
                if (command == LC_UUID && command_size >= sizeof(uuid_command)) {
                    std::array<unsigned char, 16> uuid{};
                    std::memcpy(uuid.data(), commands.data() + offset + offsetof(uuid_command, uuid), uuid.size());
                    crypto_hash_sha256_state context{};
                    crypto_hash_sha256_init(&context);
                    static constexpr char prefix[] = "vj-macho-uuid/v1";
                    crypto_hash_sha256_update(&context,
                        reinterpret_cast<const unsigned char*>(prefix), sizeof(prefix) - 1);
                    crypto_hash_sha256_update(&context, uuid.data(), uuid.size());
                    crypto_hash_sha256_final(&context, digest.data());
                    return true;
                }
                offset += command_size;
            }
        }
    } else {
        std::fclose(input);
    }
#endif
#if defined(__ELF__) && (defined(__aarch64__) || defined(__x86_64__))
    // Release executables may contain large non-loaded sections (for example
    // static-link metadata).  The producer contract is determined by the ELF
    // load image, so hash the program header table and PT_LOAD file bytes.
    // This keeps startup identity validation proportional to the runtime image
    // while still invalidating an artifact when executable or loaded data
    // changes.  Any malformed or unsupported image takes the complete-file
    // hash path below.
    {
        const int fd = ::open(executable, O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            Elf64_Ehdr header{};
            const bool header_read = ::pread(fd, &header, sizeof(header), 0) == static_cast<ssize_t>(sizeof(header));
            const bool valid_header = header_read &&
                std::memcmp(header.e_ident, ELFMAG, SELFMAG) == 0 &&
                header.e_ident[EI_CLASS] == ELFCLASS64 &&
                header.e_ident[EI_DATA] == ELFDATA2LSB &&
                header.e_phentsize == sizeof(Elf64_Phdr) &&
                header.e_phnum > 0 && header.e_phnum <= 4096;
            if (valid_header) {
                std::vector<Elf64_Phdr> program_headers(header.e_phnum);
                const auto table_bytes = static_cast<std::size_t>(header.e_phnum) * sizeof(Elf64_Phdr);
                const bool table_read = ::pread(fd, program_headers.data(), table_bytes,
                    static_cast<off_t>(header.e_phoff)) == static_cast<ssize_t>(table_bytes);
                if (table_read) {
                    ProducerImageSha256 context;
                    static constexpr char prefix[] = "vj-elf-load-image/v1";
                    if (!context.update(prefix, sizeof(prefix) - 1) ||
                        !context.update(&header, sizeof(header)) ||
                        !context.update(program_headers.data(), table_bytes)) {
                        ::close(fd); error = "cannot hash checked artifact producer executable"; return false;
                    }
                    std::array<std::uint8_t, 65536> buffer{};
                    bool valid_segments = false;
                    for (const auto& segment : program_headers) {
                        if (segment.p_type != PT_LOAD) continue;
                        if (segment.p_filesz > std::numeric_limits<off_t>::max() ||
                            segment.p_offset > std::numeric_limits<off_t>::max() - segment.p_filesz) {
                            valid_segments = false;
                            break;
                        }
                        valid_segments = true;
                        std::uint64_t remaining = segment.p_filesz;
                        off_t offset = static_cast<off_t>(segment.p_offset);
                        while (remaining != 0) {
                            const auto request = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, buffer.size()));
                            const auto count = ::pread(fd, buffer.data(), request, offset);
                            if (count != static_cast<ssize_t>(request)) {
                                valid_segments = false;
                                break;
                            }
                            if (!context.update(buffer.data(), request)) {
                                ::close(fd); error = "cannot hash checked artifact producer executable"; return false;
                            }
                            remaining -= request;
                            offset += static_cast<off_t>(request);
                        }
                        if (!valid_segments) break;
                    }
                    if (valid_segments) {
                        if (!context.finish(digest)) {
                            ::close(fd); error = "cannot hash checked artifact producer executable"; return false;
                        }
                        ::close(fd);
                        return true;
                    }
                }
            }
            ::close(fd);
        }
    }
#endif
    return hash_checked_artifact_producer_file(executable, digest, error);
}

[[nodiscard]] inline bool write_checked_artifact_file(
    const char* filename, std::span<const std::uint8_t> bytes, std::string& error,
    bool executable = false, bool (*finalize)(const char*, const char*, std::string&) = nullptr) {
    error.clear();
    if (!filename || !*filename) { error = "invalid checked artifact output path"; return false; }
#ifdef _WIN32
    (void)filename; (void)bytes; (void)executable; (void)finalize;
    error = "atomic checked artifact publication is not implemented on Windows";
    return false;
#else
    std::string temporary = std::string(filename) + ".tmp.XXXXXX";
    const int fd = ::mkstemp(temporary.data());
    if (fd < 0) { error = "cannot stage checked artifact"; return false; }
    struct StagedFile {
        int fd;
        const std::string& path;
        ~StagedFile() { if (fd >= 0) ::close(fd); ::unlink(path.c_str()); }
    } staged{fd, temporary};
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = ::write(fd, bytes.data() + offset, bytes.size() - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { error = "cannot write checked artifact"; return false; }
        offset += static_cast<std::size_t>(count);
    }
    if (executable && ::fchmod(fd, 0755) != 0) { error = "cannot set standalone executable mode"; return false; }
    if (::fsync(fd) != 0) { error = "cannot synchronize staged checked artifact"; return false; }
    const int closed = ::close(fd); staged.fd = -1;
    if (closed != 0) { error = "cannot close staged checked artifact"; return false; }
    if (finalize && !finalize(temporary.c_str(), filename, error)) return false;
    if (::rename(temporary.c_str(), filename) != 0) { error = "cannot publish checked artifact"; return false; }
    return true;
#endif
}

[[nodiscard]] inline std::optional<CheckedProgramArtifact::Loaded> read_checked_artifact_file(
    const char* filename, const CheckedProgramArtifact::Digest& producer,
    const CheckedProgramArtifact::Limits& limits, std::string& error,
    VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
    const CheckedProgramArtifact::Digest* trusted_content_digest = nullptr,
    const vj::checked_artifact_format::FileFingerprint* admitted_file = nullptr) {
    error.clear();
    if (!filename || !*filename) { error = "invalid checked artifact input path"; return std::nullopt; }
    // Enforce the combined bound before growing the input owner. Decode checks
    // each section separately and never interprets a trailing byte as source.
    const std::size_t path_bytes = limits.source_path_bytes;
    if (path_bytes > SIZE_MAX - 88 ||
        limits.tables.bytes > SIZE_MAX - 88 - path_bytes) {
        error = "invalid checked artifact file limits"; return std::nullopt;
    }
    const auto maximum = limits.tables.bytes + 88 + limits.source_path_bytes;
    const auto read_started = std::chrono::steady_clock::now();
#ifndef _WIN32
    // Published artifacts are immutable until the atomic rename completes.
    // Map that immutable input directly, as mature runtimes do for package
    // images, instead of allocating a second buffer and copying the file
    // through stdio before decoding it.  The mapping remains alive through
    // decode; decoded tables own their data after this function returns.
    struct MappedInput final {
        int fd = -1;
        const std::uint8_t* data = nullptr;
        std::size_t size = 0;
        ~MappedInput() {
            if (data) ::munmap(const_cast<std::uint8_t*>(data), size);
            if (fd >= 0) ::close(fd);
        }
    } mapped;
    std::unique_ptr<std::uint8_t[]> storage;
    std::span<const std::uint8_t> bytes;
    if (trusted_content_digest || admitted_file) {
        // These inputs are bound to immutable published inodes: package-owned
        // content is selected by its trusted digest, while semantic providers
        // are selected by their admitted exact-file fingerprint. VJ writers
        // publish through a complete temporary inode and atomic rename, so a
        // reader can map the opened generation without copying it. Inputs
        // lacking either identity keep the copy path, which remains safe under
        // in-place truncation.
        const int mapped_fd = ::open(filename, O_RDONLY | O_CLOEXEC);
        if (mapped_fd < 0) { error = "cannot open checked artifact"; return std::nullopt; }
        mapped.fd = mapped_fd;
        struct stat file_status{};
        if (::fstat(mapped.fd, &file_status) != 0) {
            error = "cannot stat checked artifact"; return std::nullopt;
        }
        if (file_status.st_size < 0 || static_cast<std::uintmax_t>(file_status.st_size) > maximum ||
            static_cast<std::uintmax_t>(file_status.st_size) > std::numeric_limits<std::size_t>::max()) {
            error = "checked artifact file exceeds size limit"; return std::nullopt;
        }
        mapped.size = static_cast<std::size_t>(file_status.st_size);
        if (mapped.size == 0) { error = "checked artifact file is empty"; return std::nullopt; }
        void* mapped_data = ::mmap(nullptr, mapped.size, PROT_READ, MAP_PRIVATE, mapped.fd, 0);
        if (mapped_data == MAP_FAILED) { error = "cannot map checked artifact"; return std::nullopt; }
        mapped.data = static_cast<const std::uint8_t*>(mapped_data);
        bytes = std::span<const std::uint8_t>(mapped.data, mapped.size);
    } else {
        // An untrusted caller may still mutate the file after open. Keep the
        // copy-based path for that case so truncation is reported as an error
        // instead of becoming a SIGBUS from a stale mapping.
        std::unique_ptr<FILE, decltype(&std::fclose)> owner(std::fopen(filename, "rb"), &std::fclose);
        auto* input = owner.get();
        if (!input) { error = "cannot open checked artifact"; return std::nullopt; }
        if (std::fseek(input, 0, SEEK_END) != 0) {
            error = "cannot seek checked artifact"; return std::nullopt;
        }
        const auto end = std::ftell(input);
        if (end < 0 || static_cast<std::uintmax_t>(end) > maximum) {
            error = "checked artifact file exceeds size limit"; return std::nullopt;
        }
        if (std::fseek(input, 0, SEEK_SET) != 0) {
            error = "cannot seek checked artifact"; return std::nullopt;
        }
        const auto byte_count = static_cast<std::size_t>(end);
        storage = std::make_unique<std::uint8_t[]>(byte_count);
        bytes = std::span<const std::uint8_t>(storage.get(), byte_count);
        // The fallback read is completed below through a separate mutable
        // view while `owner` remains alive through decode.
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            const auto count = std::fread(storage.get() + offset, 1, bytes.size() - offset, input);
            if (!count) {
                error = std::ferror(input) ? "cannot read checked artifact" : "checked artifact file is truncated";
                return std::nullopt;
            }
            offset += count;
        }
        if (std::ferror(input)) { error = "cannot read checked artifact"; return std::nullopt; }
    }
#else
    auto* input = std::fopen(filename, "rb");
    if (!input) { error = "cannot open checked artifact"; return std::nullopt; }
    struct Input { FILE* file; ~Input() { std::fclose(file); } } owner{input};
    if (std::fseek(input, 0, SEEK_END) != 0) {
        error = "cannot seek checked artifact"; return std::nullopt;
    }
    const auto end = std::ftell(input);
    if (end < 0 || static_cast<std::uintmax_t>(end) > maximum) {
        error = "checked artifact file exceeds size limit"; return std::nullopt;
    }
    if (std::fseek(input, 0, SEEK_SET) != 0) {
        error = "cannot seek checked artifact"; return std::nullopt;
    }
    const auto byte_count = static_cast<std::size_t>(end);
    // Artifact bytes are immediately overwritten by fread and are not
    // retained after decode. Avoid value-initializing a multi-megabyte vector
    // before the read; mature loaders map or allocate this immutable input
    // without a redundant zero-fill pass.
    auto storage = std::unique_ptr<std::uint8_t[]>(new std::uint8_t[byte_count]);
    std::span<std::uint8_t> bytes(storage.get(), byte_count);
#endif
    constexpr std::size_t artifact_header_bytes = 88;
    const bool verify_admitted_file = admitted_file != nullptr;
    std::uint64_t admitted_file_hash = 1469598103934665603ULL;
    const auto update_admitted_fingerprint = [&](const std::uint8_t* data, std::size_t length) {
        for (std::size_t index = 0; index < length; ++index) {
            admitted_file_hash ^= data[index];
            admitted_file_hash *= 1099511628211ULL;
        }
    };
#if defined(__APPLE__)
    CC_SHA256_CTX digest_context;
    CC_SHA256_Init(&digest_context);
#elif defined(VJ_PRODUCER_FAST_SHA256)
    ProducerImageSha256 digest_context;
#else
    crypto_hash_sha256_state digest_context{};
    crypto_hash_sha256_init(&digest_context);
#endif
#ifdef _WIN32
    const auto update_digest = [&](std::size_t begin, std::size_t length) {
        if (!length) return;
#if defined(__APPLE__)
        CC_SHA256_Update(&digest_context, bytes.data() + begin, static_cast<CC_LONG>(length));
#elif defined(VJ_PRODUCER_FAST_SHA256)
        (void)digest_context.update(bytes.data() + begin, length);
#else
        crypto_hash_sha256_update(&digest_context, bytes.data() + begin, length);
#endif
    };
#endif
    double io_millis = 0.0;
    double digest_millis = 0.0;
#ifdef _WIN32
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto io_started = trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        const auto count = std::fread(bytes.data() + offset, 1, bytes.size() - offset, input);
        if (trace) io_millis += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - io_started).count();
        if (!count) {
            if (std::ferror(input)) error = "cannot read checked artifact";
            else error = "checked artifact file is truncated";
            return std::nullopt;
        }
        const auto chunk_end = offset + count;
        if (verify_admitted_file)
            update_admitted_fingerprint(bytes.data() + offset, count);
        const auto digest_started = trace
            ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        if (offset < 56) {
            const auto end = std::min<std::size_t>(chunk_end, 56);
            update_digest(offset, end - offset);
        }
        if (chunk_end > artifact_header_bytes) {
            const auto begin = std::max<std::size_t>(offset, artifact_header_bytes);
            update_digest(begin, chunk_end - begin);
        }
        if (trace) digest_millis += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - digest_started).count();
        offset += count;
    }
#else
    // mmap has no copy loop; retain a separately traced I/O phase so the
    // startup trace remains comparable with the fallback implementation.
    if (trace) io_millis = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - read_started).count();
    const auto digest_started = trace
        ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    if (verify_admitted_file)
        update_admitted_fingerprint(bytes.data(), bytes.size());
    if (bytes.size() >= 56) {
#if defined(__APPLE__)
        CC_SHA256_Update(&digest_context, bytes.data(), 56);
#elif defined(VJ_PRODUCER_FAST_SHA256)
        if (!digest_context.update(bytes.data(), 56)) {
            error = "cannot hash checked artifact"; return std::nullopt;
        }
#else
        crypto_hash_sha256_update(&digest_context, bytes.data(), 56);
#endif
    }
    if (bytes.size() > artifact_header_bytes) {
#if defined(__APPLE__)
        CC_SHA256_Update(&digest_context, bytes.data() + artifact_header_bytes,
            static_cast<CC_LONG>(bytes.size() - artifact_header_bytes));
#elif defined(VJ_PRODUCER_FAST_SHA256)
        if (!digest_context.update(bytes.data() + artifact_header_bytes,
            bytes.size() - artifact_header_bytes)) {
            error = "cannot hash checked artifact"; return std::nullopt;
        }
#else
        crypto_hash_sha256_update(&digest_context, bytes.data() + artifact_header_bytes,
            bytes.size() - artifact_header_bytes);
#endif
    }
    if (trace) digest_millis = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - digest_started).count();
#endif
    if (admitted_file && vj::checked_artifact_format::FileFingerprint{
        admitted_file_hash, static_cast<std::uint64_t>(bytes.size())} != *admitted_file) {
        error = "checked executable provider differs from its admitted semantic interface";
        return std::nullopt;
    }
    CheckedProgramArtifact::Digest precomputed_digest{};
#if defined(__APPLE__)
    CC_SHA256_Final(precomputed_digest.data(), &digest_context);
#elif defined(VJ_PRODUCER_FAST_SHA256)
    if (!digest_context.finish(precomputed_digest)) {
        error = "cannot hash checked artifact"; return std::nullopt;
    }
#else
    crypto_hash_sha256_final(&digest_context, precomputed_digest.data());
#endif
    if (trusted_content_digest && precomputed_digest != *trusted_content_digest) {
        error = "checked artifact content digest differs from its trusted manifest";
        return std::nullopt;
    }
    if (trace) trace(trace_context, "artifact.file-read", std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - read_started).count());
    if (trace) {
        trace(trace_context, "artifact.file-read.io", io_millis);
        trace(trace_context, "artifact.file-read.digest", digest_millis);
    }
    return CheckedProgramArtifact::decode(bytes, producer, limits, error, trace, trace_context,
        &precomputed_digest);
}
} // namespace vj::engine::cpp
#endif
