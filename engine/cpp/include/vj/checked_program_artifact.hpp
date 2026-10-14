#ifndef VJ_CPP_CHECKED_PROGRAM_ARTIFACT_HPP
#define VJ_CPP_CHECKED_PROGRAM_ARTIFACT_HPP

#include "vj/checked_program_tables_codec.hpp"
#include "vj/checked_function_certificate.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_linked_program_codec.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/checked_value_layout.hpp"
#include "vj/component_native_image.hpp"
#include <array>
#include <chrono>
#include <cstring>
#include <unordered_set>
#include <sodium.h>
#include "vj/startup_trace_event.h"
#if defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#endif

namespace vj::engine::cpp {

// Explicit program files, not authenticated automatic source-cache entries.
// Compatibility uses the producer build identity; integrity is not provenance.
// On an immutable Mach-O release image, the producer identity is derived from
// LC_UUID so startup need not hash the executable body.
class CheckedProgramArtifact final {
public:
    using Digest = std::array<std::uint8_t, 32>;
    struct Loaded {
        std::shared_ptr<const CheckedSourceProgram> program;
        std::shared_ptr<const CheckedComponentProgram> component;
        std::string entry_source_path;
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata;
        std::shared_ptr<const ComponentNativeImage> native_image;
        bool aot_package = false;
    };
    struct Limits {
        CheckedProgramTablesCodec::Limits tables;
        std::uint32_t source_path_bytes = 16384;
    };
private:
    class TraceTimer final {
    public:
        TraceTimer(VjCppStartupTraceEventFn callback, void* context, const char* phase) noexcept
            : callback_(callback), context_(context), phase_(phase),
              started_(callback ? Clock::now() : Clock::time_point{}) {}
        ~TraceTimer() { finish(); }
        void finish() noexcept {
            if (!callback_) return;
            callback_(context_, phase_, std::chrono::duration<double, std::milli>(
                Clock::now() - started_).count());
            callback_ = nullptr;
        }
    private:
        using Clock = std::chrono::steady_clock;
        VjCppStartupTraceEventFn callback_;
        void* context_;
        const char* phase_;
        Clock::time_point started_;
    };
    static constexpr std::size_t header_bytes = 88;
    static Digest content_digest(std::span<const std::uint8_t> bytes) {
        Digest digest{};
#if defined(__APPLE__)
        // The vendored libsodium SHA-256 implementation is portable but is
        // materially slower than the macOS system implementation on the
        // release target. Artifact verification is on the ordinary startup
        // path, so use the platform implementation where it is available;
        // other platforms retain the portable fallback below.
        CC_SHA256_CTX context;
        CC_SHA256_Init(&context);
        CC_SHA256_Update(&context, bytes.data(), 56);
        CC_SHA256_Update(&context, bytes.data() + header_bytes, bytes.size() - header_bytes);
        CC_SHA256_Final(digest.data(), &context);
#else
        crypto_hash_sha256_state context{};
        crypto_hash_sha256_init(&context);
        crypto_hash_sha256_update(&context, bytes.data(), 56);
        crypto_hash_sha256_update(&context, bytes.data() + header_bytes, bytes.size() - header_bytes);
        crypto_hash_sha256_final(&context, digest.data());
#endif
        return digest;
    }
    static bool valid_path(std::string_view path, const Limits& limits) {
        return !path.empty() && path.size() <= limits.source_path_bytes &&
            path.find('\0') == std::string_view::npos;
    }
    static void append(std::vector<std::uint8_t>& out, std::uint64_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes, std::size_t offset, unsigned width) {
        std::uint64_t value = 0;
        if constexpr (std::endian::native == std::endian::little) {
            if (width == 4 || width == 8) {
            std::memcpy(&value, bytes.data() + offset, width);
                return value;
            }
        }
        for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(bytes[offset + i]) << (i * 8);
        return value;
    }
    static Digest package_generation_digest(std::span<const std::uint8_t> bytes) {
        Digest digest{};
        crypto_hash_sha256_state state{};
        crypto_hash_sha256_init(&state);
        crypto_hash_sha256_update(&state, bytes.data(), bytes.size());
        crypto_hash_sha256_final(&state, digest.data());
        return digest;
    }
    static std::optional<std::vector<std::uint8_t>> encode_native_image(
        const ComponentNativeImage& image, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        if (image.emitter_version == 0 || image.functions.empty() ||
            image.functions.size() > limits.functions) {
            error = "native image has an invalid function catalog"; return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x31494e56, 4); // VNI1
        append(bytes, ComponentNativeImage::format_version, 4);
        append(bytes, image.emitter_version, 4);
        append(bytes, image.functions.size(), 4);
        for (const auto& function : image.functions) {
            if (function.code.empty() || function.code.size() > limits.bytes ||
                function.cfi.size() > limits.rows || function.relocations.size() > limits.rows) {
                error = "native image function exceeds artifact limits"; return std::nullopt;
            }
            append(bytes, function.code.size(), 4);
            append(bytes, function.cfi.size(), 4);
            append(bytes, function.relocations.size(), 4);
            append(bytes, 0, 4);
            bytes.insert(bytes.end(), function.code.begin(), function.code.end());
            for (const auto& step : function.cfi) {
                append(bytes, step.code_offset, 4); append(bytes, step.kind, 1);
                append(bytes, 0, 3); append(bytes, step.dwarf_register, 4);
                append(bytes, static_cast<std::uint32_t>(step.offset), 4);
            }
            for (const auto& relocation : function.relocations) {
                if (relocation.code_offset % 4 || relocation.code_offset > function.code.size() ||
                    16 > function.code.size() - relocation.code_offset || relocation.function >= image.functions.size() ||
                    relocation.kind < ComponentNativeImageRelocationKind::Operation ||
                    relocation.kind > ComponentNativeImageRelocationKind::Transfer) {
                    error = "native image contains an invalid relocation"; return std::nullopt;
                }
                append(bytes, relocation.code_offset, 4); append(bytes, static_cast<std::uint8_t>(relocation.kind), 1);
                append(bytes, 0, 3); append(bytes, relocation.function, 4);
                append(bytes, relocation.index, 4); append(bytes, relocation.auxiliary, 4);
            }
            if (bytes.size() > limits.bytes) { error = "native image exceeds artifact byte limit"; return std::nullopt; }
        }
        return bytes;
    }
    static std::optional<ComponentNativeImage> decode_native_image(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        if (bytes.size() < 16 || bytes.size() > limits.bytes || read(bytes, 0, 4) != 0x31494e56 ||
            read(bytes, 4, 4) != ComponentNativeImage::format_version) {
            error = "native image header is invalid"; return std::nullopt;
        }
        const auto emitter_version = static_cast<std::uint32_t>(read(bytes, 8, 4));
        const auto count = read(bytes, 12, 4);
        if (!emitter_version || count == 0 || count > limits.functions) {
            error = "native image function count is invalid"; return std::nullopt;
        }
        ComponentNativeImage image; image.emitter_version = emitter_version;
        image.functions.reserve(static_cast<std::size_t>(count));
        std::size_t offset = 16;
        for (std::uint64_t index = 0; index < count; ++index) {
            if (bytes.size() - offset < 16) { error = "native image function header is truncated"; return std::nullopt; }
            const auto code_size = read(bytes, offset, 4); offset += 4;
            const auto cfi_count = read(bytes, offset, 4); offset += 4;
            const auto relocation_count = read(bytes, offset, 4); offset += 4;
            offset += 4;
            if (!code_size || code_size > limits.bytes || cfi_count > limits.rows || relocation_count > limits.rows ||
                code_size > bytes.size() - offset) { error = "native image function body is invalid"; return std::nullopt; }
            ComponentNativeImageFunction function;
            function.code.insert(function.code.end(), bytes.begin() + offset, bytes.begin() + offset + code_size);
            offset += static_cast<std::size_t>(code_size);
            if (cfi_count > (bytes.size() - offset) / 16) { error = "native image CFI table is truncated"; return std::nullopt; }
            for (std::uint64_t cfi = 0; cfi < cfi_count; ++cfi) {
                ComponentNativeImageCfiStep step;
                step.code_offset = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                step.kind = static_cast<std::uint8_t>(read(bytes, offset, 1)); offset += 4;
                step.dwarf_register = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                step.offset = static_cast<std::int32_t>(read(bytes, offset, 4)); offset += 4;
                if (step.code_offset >= function.code.size() || step.code_offset % 4 || step.dwarf_register > 31) {
                    error = "native image CFI step is invalid"; return std::nullopt;
                }
                function.cfi.push_back(step);
            }
            if (relocation_count > (bytes.size() - offset) / 20) { error = "native image relocation table is truncated"; return std::nullopt; }
            for (std::uint64_t relocation = 0; relocation < relocation_count; ++relocation) {
                ComponentNativeImageRelocation item;
                item.code_offset = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                item.kind = static_cast<ComponentNativeImageRelocationKind>(read(bytes, offset, 1)); offset += 4;
                item.function = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                item.index = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                item.auxiliary = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                if (item.code_offset % 4 || item.code_offset > function.code.size() ||
                    16 > function.code.size() - item.code_offset || item.function >= count ||
                    item.kind < ComponentNativeImageRelocationKind::Operation ||
                    item.kind > ComponentNativeImageRelocationKind::Transfer) {
                    error = "native image relocation is invalid"; return std::nullopt;
                }
                function.relocations.push_back(item);
            }
            image.functions.push_back(std::move(function));
        }
        if (offset != bytes.size()) { error = "native image has trailing bytes"; return std::nullopt; }
        return image;
    }
    static std::optional<std::vector<std::uint8_t>> encode_transfer(
        const CheckedTypeTransferResult& transfer,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        if (transfer.values.size() != transfer.locals.size() ||
            transfer.values.size() > limits.functions) {
            error = "checked execution image type facts have invalid function count";
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x31544656, 4); // VFT1
        append(bytes, transfer.values.size(), 4);
        std::size_t rows = 0;
        const auto append_words = [&](const std::vector<std::uint32_t>& words) {
            if (words.size() > limits.values || rows > limits.rows ||
                words.size() > limits.rows - rows) return false;
            rows += words.size();
            append(bytes, words.size(), 4);
            for (const auto word : words) append(bytes, word, 4);
            return true;
        };
        for (std::size_t index = 0; index < transfer.values.size(); ++index) {
            if (!append_words(transfer.values[index])) {
                error = "checked execution image value facts exceed limits"; return std::nullopt;
            }
            if (transfer.locals[index].size() > limits.locals || rows > limits.rows ||
                transfer.locals[index].size() > limits.rows - rows) {
                error = "checked execution image local facts exceed limits"; return std::nullopt;
            }
            rows += transfer.locals[index].size();
            append(bytes, transfer.locals[index].size(), 4);
            for (const auto word : transfer.locals[index]) append(bytes, word, 4);
        }
        append(bytes, transfer.unresolved, 8);
        if (bytes.size() > limits.bytes) {
            error = "checked execution image type facts exceed byte limit"; return std::nullopt;
        }
        return bytes;
    }

    static std::optional<std::vector<std::uint8_t>> encode_package_sources(
        const CheckedSourceProgram& program, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        const auto sources = program.package_sources();
        std::vector<std::uint8_t> bytes;
        // VPO2 stores each package owner as an independently decodable table,
        // transfer-fact, and function-certificate record. The old VPO3 compact
        // index was sufficient for restoring one flattened image, but it made
        // a multi-package artifact impossible to relink into a new closure.
        // Persist the owner records at the artifact boundary instead.
        append(bytes, 0x32504f56, 4); // VPO2: complete owner records
        append(bytes, sources.empty() ? 1 : sources.size(), 4);
        const auto append_owner = [&](const CheckedPackageId& identity,
                                      const CheckedSourceProgram& owner) -> bool {
            if (!owner.body_owner_complete()) {
                error = "artifact package owner is not body-complete";
                return false;
            }
            if (owner.lowering_context() && !owner.materialize_all_bodies_for_artifact(error)) return false;
            bytes.insert(bytes.end(), identity.digest.begin(), identity.digest.end());
            const auto tables = CheckedProgramTablesCodec::encode(
                owner.owned_tables(), limits, error);
            if (!tables) return false;
            CheckedTypeTransferResult owner_transfer;
            std::vector<Function> certified_functions;
            if (owner.lowering_context()) {
                CheckedAggregateLayoutPlan owner_layouts;
                const auto certified = admit_program_functions(owner.owned_tables(), error,
                    &owner_transfer, &owner_layouts);
                if (!certified) return false;
                certified_functions = *certified;
            } else {
                owner_transfer = owner.admitted_types();
                const auto admitted = owner.admitted_functions();
                certified_functions.assign(admitted.begin(), admitted.end());
                if (certified_functions.empty()) {
                    const auto certified = admit_program_functions(owner.owned_tables(), error,
                        &owner_transfer);
                    if (!certified) return false;
                    certified_functions = *certified;
                }
            }
            const auto transfer = encode_transfer(owner_transfer, limits, error);
            if (!transfer) return false;
            const auto functions = CheckedFunctionCertificateCodec::encode(
                certified_functions, limits, error);
            if (!functions) return false;
            const auto record_begin = bytes.size();
            append(bytes, tables->size(), 8);
            append(bytes, transfer->size(), 8);
            append(bytes, functions->size(), 8);
            bytes.insert(bytes.end(), tables->begin(), tables->end());
            bytes.insert(bytes.end(), transfer->begin(), transfer->end());
            bytes.insert(bytes.end(), functions->begin(), functions->end());
            const auto generation = package_generation_digest(std::span<const std::uint8_t>(
                bytes.data() + record_begin, bytes.size() - record_begin));
            bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(record_begin),
                generation.begin(), generation.end());
            if (bytes.size() > limits.bytes) {
                error = "artifact package owner section exceeds its byte limit";
                return false;
            }
            return true;
        };
        if (sources.empty()) {
            auto identity = program.linked_metadata() && program.linked_metadata()->single_package()
                ? *program.linked_metadata()->single_package() : CheckedPackageId{};
            if (identity == CheckedPackageId{}) {
                const auto tables = CheckedProgramTablesCodec::encode(program.owned_tables(), limits, error);
                if (!tables) return std::nullopt;
                identity = CheckedLinkedProgramCodec::package_id(*tables);
            }
            if (!append_owner(identity, program)) return std::nullopt;
        } else {
            for (const auto& source : sources)
                if (!source.program || !append_owner(source.identity, *source.program)) return std::nullopt;
        }
        return bytes;
    }

    static std::optional<std::vector<CheckedSourceProgram::PackageSource>> decode_package_sources(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        if (bytes.size() < 8 || (read(bytes, 0, 4) != 0x31504f56 &&
            read(bytes, 0, 4) != 0x32504f56)) {
            error = "artifact package owner section header is invalid";
            return std::nullopt;
        }
        const auto count = read(bytes, 4, 4);
        if (!count || count > 1024) {
            error = "artifact package owner count is invalid";
            return std::nullopt;
        }
        const bool has_generation_digest = read(bytes, 0, 4) == 0x32504f56;
        std::vector<CheckedSourceProgram::PackageSource> result;
        result.reserve(static_cast<std::size_t>(count));
        std::size_t offset = 8;
        for (std::uint64_t index = 0; index < count; ++index) {
            const std::size_t owner_header_bytes = 32 + (has_generation_digest ? 32 : 0) + 24;
            if (bytes.size() - offset < owner_header_bytes) {
                error = "artifact package owner header is truncated";
                return std::nullopt;
            }
            CheckedPackageId identity;
            std::copy_n(bytes.begin() + offset, identity.digest.size(), identity.digest.begin());
            offset += identity.digest.size();
            std::array<std::uint8_t, 32> generation_digest{};
            if (has_generation_digest) {
                std::copy_n(bytes.begin() + offset, generation_digest.size(), generation_digest.begin());
                offset += generation_digest.size();
            }
            const auto record_begin = offset;
            const auto tables_size = read(bytes, offset, 8); offset += 8;
            const auto transfer_size = read(bytes, offset, 8); offset += 8;
            const auto functions_size = read(bytes, offset, 8); offset += 8;
            if (tables_size > limits.bytes || transfer_size > limits.bytes || functions_size > limits.bytes ||
                tables_size > bytes.size() - offset ||
                transfer_size > bytes.size() - offset - tables_size ||
                functions_size > bytes.size() - offset - tables_size - transfer_size) {
                error = "artifact package owner section is truncated or oversized";
                return std::nullopt;
            }
            auto tables = CheckedProgramTablesCodec::decode(
                bytes.subspan(offset, static_cast<std::size_t>(tables_size)), limits, error);
            if (!tables) return std::nullopt;
            offset += static_cast<std::size_t>(tables_size);
            auto transfer = decode_transfer(
                bytes.subspan(offset, static_cast<std::size_t>(transfer_size)), limits, error);
            if (!transfer) return std::nullopt;
            offset += static_cast<std::size_t>(transfer_size);
            auto functions = CheckedFunctionCertificateCodec::decode(
                bytes.subspan(offset, static_cast<std::size_t>(functions_size)), limits, error);
            if (!functions) return std::nullopt;
            offset += static_cast<std::size_t>(functions_size);
            if (has_generation_digest) {
                const auto actual = package_generation_digest(bytes.subspan(record_begin,
                    offset - record_begin));
                if (actual != generation_digest) {
                    error = "artifact package owner generation digest differs from its record";
                    return std::nullopt;
                }
            }
            auto owner = CheckedSourceProgram::publish_tables(std::move(*tables), error,
                nullptr, CheckedSourceProgram::PublicationTier::Baseline,
                &*transfer, &*functions);
            if (!owner) return std::nullopt;
            result.push_back({identity, generation_digest, std::move(owner)});
        }
        if (offset != bytes.size()) {
            error = "artifact package owner section has trailing bytes";
            return std::nullopt;
        }
        return result;
    }

    // VPO2 and VPO3 owners are authenticated by the artifact digest and by
    // the linked program's single final certificate pass. Restore only
    // identities here; the component later creates package views over the
    // flattened linked body table. VPO1 continues through the compatibility
    // decoder above because it has no generation digest boundary.
    static std::optional<std::vector<CheckedPackageId>> decode_package_source_identities(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error, bool verify_generation_digest = true) {
        error.clear();
        if (bytes.size() < 8 || (read(bytes, 0, 4) != 0x32504f56 &&
            read(bytes, 0, 4) != 0x33504f56)) return std::nullopt;
        const auto count = read(bytes, 4, 4);
        if (!count || count > 1024) {
            error = "artifact package owner count is invalid";
            return std::nullopt;
        }
        if (read(bytes, 0, 4) == 0x33504f56) {
            constexpr std::size_t compact_record_bytes = 36;
            if (bytes.size() - 8 != static_cast<std::size_t>(count) * compact_record_bytes) {
                error = "artifact compact package owner index has invalid size";
                return std::nullopt;
            }
            std::vector<CheckedPackageId> result;
            result.reserve(static_cast<std::size_t>(count));
            std::size_t offset = 8;
            for (std::uint64_t index = 0; index < count; ++index) {
                CheckedPackageId identity;
                std::copy_n(bytes.begin() + offset, identity.digest.size(), identity.digest.begin());
                offset += identity.digest.size();
                if (read(bytes, offset, 4) > limits.functions) {
                    error = "artifact compact package owner function count is invalid";
                    return std::nullopt;
                }
                offset += 4;
                result.push_back(identity);
            }
            return result;
        }
        std::vector<CheckedPackageId> result;
        result.reserve(static_cast<std::size_t>(count));
        std::size_t offset = 8;
        for (std::uint64_t index = 0; index < count; ++index) {
            if (bytes.size() - offset < 32 + 32 + 24) {
                error = "artifact package owner header is truncated";
                return std::nullopt;
            }
            CheckedPackageId identity;
            std::copy_n(bytes.begin() + offset, identity.digest.size(), identity.digest.begin());
            offset += identity.digest.size();
            std::array<std::uint8_t, 32> generation_digest{};
            std::copy_n(bytes.begin() + offset, generation_digest.size(), generation_digest.begin());
            offset += generation_digest.size();
            const auto record_begin = offset;
            const auto tables_size = read(bytes, offset, 8); offset += 8;
            const auto transfer_size = read(bytes, offset, 8); offset += 8;
            const auto functions_size = read(bytes, offset, 8); offset += 8;
            if (tables_size > limits.bytes || transfer_size > limits.bytes || functions_size > limits.bytes ||
                tables_size > bytes.size() - offset ||
                transfer_size > bytes.size() - offset - tables_size ||
                functions_size > bytes.size() - offset - tables_size - transfer_size) {
                error = "artifact package owner section is truncated or oversized";
                return std::nullopt;
            }
            if (verify_generation_digest) {
                const auto record_size = static_cast<std::size_t>(24 + tables_size + transfer_size + functions_size);
                const auto actual = package_generation_digest(bytes.subspan(record_begin, record_size));
                if (actual != generation_digest) {
                    error = "artifact package owner generation digest differs from its record";
                    return std::nullopt;
                }
            }
            offset += static_cast<std::size_t>(tables_size + transfer_size + functions_size);
            result.push_back(identity);
        }
        if (offset != bytes.size()) {
            error = "artifact package owner section has trailing bytes";
            return std::nullopt;
        }
        return result;
    }
    static std::optional<CheckedTypeTransferResult> decode_transfer(
        std::span<const std::uint8_t> bytes,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        if (bytes.size() > limits.bytes || bytes.size() < 16 || read(bytes, 0, 4) != 0x31544656) {
            error = "checked execution image type facts header is invalid";
            return std::nullopt;
        }
        const auto functions = read(bytes, 4, 4);
        if (functions > limits.functions) {
            error = "checked execution image type facts exceed function limit";
            return std::nullopt;
        }
        std::size_t offset = 8, rows = 0;
        const auto read_words = [&](std::vector<std::uint32_t>& output, std::uint32_t max_count) {
            if (offset > bytes.size() || bytes.size() - offset < 4) return false;
            const auto count = read(bytes, offset, 4); offset += 4;
            if (count > max_count || count > (bytes.size() - offset) / 4 ||
                rows > limits.rows || count > limits.rows - rows) return false;
            rows += count; output.resize(count);
            for (auto& word : output) { word = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4; }
            return true;
        };
        CheckedTypeTransferResult result;
        result.values.resize(functions); result.locals.resize(functions);
        for (std::uint32_t index = 0; index < functions; ++index) {
            if (!read_words(result.values[index], limits.values) ||
                !read_words(result.locals[index], limits.locals)) return std::nullopt;
        }
        if (offset > bytes.size() || bytes.size() - offset != 8) {
            error = "checked execution image type facts payload is truncated";
            return std::nullopt;
        }
        result.unresolved = static_cast<std::size_t>(read(bytes, offset, 8));
        return result;
    }
    static std::optional<std::vector<std::uint8_t>> encode_layouts(
        const CheckedSourceProgram& program, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        std::vector<ValueResourceShape> resources;
        for (const auto& [identity, node] : program.owned_tables().host_nominals_) {
            const auto type = static_cast<VJCompilerHostType>(identity);
            const auto* contract = vj_compiler_host_type_node(type);
            if (contract && contract->native_resource) resources.push_back({node, type});
        }
        auto layouts = CheckedValueLayouts::build(program.checked_types(), 16 * 1024 * 1024, error, resources);
        if (!layouts) return std::nullopt;
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x31594c56, 4); // VLY1
        append(bytes, layouts->layouts().size(), 4);
        for (const auto& layout : layouts->layouts()) {
            append(bytes, static_cast<std::uint8_t>(layout.kind), 1);
            append(bytes, layout.contains_references ? 1 : 0, 1);
            append(bytes, 0, 2);
            append(bytes, layout.words, 4);
            append(bytes, layout.traversal_depth, 4);
            append(bytes, layout.resource_kind, 4);
            append(bytes, layout.child_offsets.size(), 4);
            for (const auto offset : layout.child_offsets) append(bytes, offset, 4);
        }
        if (bytes.size() > limits.bytes) {
            error = "checked execution image value layouts exceed byte limit";
            return std::nullopt;
        }
        return bytes;
    }
    static std::optional<std::vector<ValueLayout>> decode_layouts(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        if (bytes.size() < 8 || bytes.size() > limits.bytes || read(bytes, 0, 4) != 0x31594c56) {
            error = "checked execution image value layouts header is invalid";
            return std::nullopt;
        }
        const auto count = read(bytes, 4, 4);
        if (count > limits.types.nodes) {
            error = "checked execution image value layouts exceed type limit";
            return std::nullopt;
        }
        std::size_t offset = 8;
        std::vector<ValueLayout> result;
        result.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t index = 0; index < count; ++index) {
            if (offset > bytes.size() || bytes.size() - offset < 20) {
                error = "checked execution image value layouts are truncated";
                return std::nullopt;
            }
            const auto kind = read(bytes, offset, 1); offset += 1;
            const auto references = read(bytes, offset, 1); offset += 1;
            offset += 2;
            ValueLayout layout;
            if (kind > static_cast<std::uint8_t>(ValueLayoutKind::Variant) || references > 1) {
                error = "checked execution image value layout kind is invalid";
                return std::nullopt;
            }
            layout.kind = static_cast<ValueLayoutKind>(kind);
            layout.contains_references = references != 0;
            layout.words = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            layout.traversal_depth = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            layout.resource_kind = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const auto children = read(bytes, offset, 4); offset += 4;
            if (children > limits.rows || children > (bytes.size() - offset) / 4) {
                error = "checked execution image value layout children exceed limits";
                return std::nullopt;
            }
            layout.child_offsets.reserve(static_cast<std::size_t>(children));
            for (std::uint64_t child = 0; child < children; ++child) {
                layout.child_offsets.push_back(static_cast<std::uint32_t>(read(bytes, offset, 4)));
                offset += 4;
            }
            result.push_back(std::move(layout));
        }
        if (offset != bytes.size()) {
            error = "checked execution image value layouts contain trailing bytes";
            return std::nullopt;
        }
        return result;
    }
    static std::optional<std::vector<std::uint8_t>> encode_frames(
        const CheckedSourceProgram& program, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        const auto baseline = program.build_frame_baseline();
        if (!baseline || baseline->type_words.size() != baseline->shared_locals.size() ||
            baseline->type_words.size() > limits.functions) {
            error = "checked execution image frame baseline has invalid function count";
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x314d5246, 4); // FRM1
        append(bytes, baseline->type_words.size(), 4);
        for (std::size_t index = 0; index < baseline->type_words.size(); ++index) {
            const auto& words = baseline->type_words[index];
            const auto& shared = baseline->shared_locals[index];
            if (words.size() > limits.rows || shared.size() > limits.locals) {
                error = "checked execution image frame baseline exceeds limits";
                return std::nullopt;
            }
            append(bytes, words.size(), 4);
            for (const auto word : words) append(bytes, word, 4);
            append(bytes, shared.size(), 4);
            bytes.insert(bytes.end(), shared.begin(), shared.end());
        }
        if (bytes.size() > limits.bytes) {
            error = "checked execution image frame baseline exceeds byte limit";
            return std::nullopt;
        }
        return bytes;
    }
    static std::optional<CheckedSourceProgram::FrameBaseline> decode_frames(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        if (bytes.size() < 8 || bytes.size() > limits.bytes || read(bytes, 0, 4) != 0x314d5246) {
            error = "checked execution image frame baseline header is invalid";
            return std::nullopt;
        }
        const auto functions = read(bytes, 4, 4);
        if (functions > limits.functions) {
            error = "checked execution image frame baseline exceeds function limit";
            return std::nullopt;
        }
        CheckedSourceProgram::FrameBaseline result;
        result.type_words.resize(functions);
        result.shared_locals.resize(functions);
        std::size_t offset = 8;
        for (std::uint64_t index = 0; index < functions; ++index) {
            if (offset > bytes.size() || bytes.size() - offset < 4) {
                error = "checked execution image frame baseline is truncated";
                return std::nullopt;
            }
            const auto words = read(bytes, offset, 4); offset += 4;
            if (words > limits.rows || words > (bytes.size() - offset) / 4) {
                error = "checked execution image frame baseline words exceed limits";
                return std::nullopt;
            }
            result.type_words[index].resize(words);
            for (auto& word : result.type_words[index]) {
                word = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            }
            if (offset > bytes.size() || bytes.size() - offset < 4) {
                error = "checked execution image frame baseline flags are truncated";
                return std::nullopt;
            }
            const auto shared = read(bytes, offset, 4); offset += 4;
            if (shared > limits.locals || shared > bytes.size() - offset) {
                error = "checked execution image frame baseline flags exceed limits";
                return std::nullopt;
            }
            result.shared_locals[index].assign(bytes.begin() + offset, bytes.begin() + offset + shared);
            if (std::any_of(result.shared_locals[index].begin(), result.shared_locals[index].end(),
                    [](std::uint8_t value) { return value > 1; })) {
                error = "checked execution image frame baseline contains an invalid shared-local flag";
                return std::nullopt;
            }
            offset += shared;
        }
        if (offset != bytes.size()) {
            error = "checked execution image frame baseline contains trailing bytes";
            return std::nullopt;
        }
        return result;
    }
    static std::optional<std::vector<std::uint8_t>> encode_execution_image(
        const CheckedComponentProgram& component, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error, bool materialize_all = false) {
        const auto image = component.build_execution_image(materialize_all);
        if (!image) {
            error = component.last_materialization_error().empty()
                ? "checked execution image materialization failed"
                : component.last_materialization_error();
            return std::nullopt;
        }
        if (image->frames.size() != component.functions().size() ||
            image->blocks.size() != component.functions().size() ||
            image->operations.size() != component.functions().size() ||
            image->native_instructions.size() != component.functions().size()) {
            error = "checked execution image metadata has an invalid function count";
            return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x31495845, 4); // EXI1
        append(bytes, image->operations.size(), 4);
        append(bytes, image->call_sites.size(), 4);
        for (const auto& site : image->call_sites) {
            append(bytes, site.kind, 1); append(bytes, site.continuation_fusion_candidate ? 1 : 0, 1);
            append(bytes, site.native_activation_candidate ? 1 : 0, 1); append(bytes, 0, 1);
            append(bytes, site.caller, 4); append(bytes, site.instruction, 4);
            append(bytes, site.target, 4); append(bytes, site.function_value, 4);
            append(bytes, site.signature, 4); append(bytes, site.receiver, 4);
            append(bytes, site.arguments.size(), 4);
            for (const auto argument : site.arguments) append(bytes, argument, 4);
            append(bytes, site.captures.size(), 4);
            for (const auto& capture : site.captures) {
                append(bytes, capture.source_local, 4); append(bytes, capture.target_local, 4);
                append(bytes, capture.type_word, 4); append(bytes, capture.shared ? 1 : 0, 1);
                append(bytes, 0, 3); append(bytes, capture.offset, 4); append(bytes, capture.words, 4);
            }
        }
        for (std::size_t index = 0; index < image->operations.size(); ++index) {
            const auto& blocks = image->blocks[index];
            const auto& frame = image->frames[index];
            const auto& operations = image->operations[index];
            const auto& native = image->native_instructions[index];
            const auto& plan = component.functions()[index].executable;
            if ((plan && frame.ranges.size() != plan->frame->ranges().values.size()) ||
                frame.binding_indices.size() != frame.ranges.size() ||
                (plan && blocks.size() != plan->blocks.size()) ||
                (plan && operations.size() != plan->operations.size()) ||
                (plan && native.size() != plan->native_instructions.size()) ||
                operations.size() > limits.rows || native.size() > limits.rows) {
                error = "checked execution image metadata does not match its function";
                return std::nullopt;
            }
            append(bytes, frame.words, 4);
            append(bytes, frame.ranges.size(), 4);
            for (const auto range : frame.ranges) {
                append(bytes, range.shape, 4);
                append(bytes, range.offset, 4);
            }
            append(bytes, frame.binding_indices.size(), 4);
            for (const auto binding : frame.binding_indices) append(bytes, binding, 4);
            append(bytes, blocks.size(), 4);
            for (const auto& block : blocks) {
                append(bytes, block.first_non_phi, 4);
                append(bytes, block.incoming.size(), 4);
                for (const auto& [predecessor, transfers] : block.incoming) {
                    append(bytes, predecessor, 4); append(bytes, transfers.size(), 4);
                    for (const auto& [destination, source] : transfers) {
                        append(bytes, destination, 4); append(bytes, source, 4);
                    }
                }
            }
            append(bytes, operations.size(), 4);
            for (const auto& operation : operations) {
                append(bytes, operation.kind, 1); append(bytes, 0, 3);
                append(bytes, operation.function, 4); append(bytes, operation.instruction, 4);
                append(bytes, operation.module, 4);
                append(bytes, operation.result, 4); append(bytes, operation.result_shape, 4);
                append(bytes, operation.aggregate_shape, 4);
                append(bytes, static_cast<std::uint64_t>(operation.literal), 8);
                append(bytes, static_cast<std::uint32_t>(operation.string), 4); append(bytes, operation.operands.size(), 4);
                if (operation.operands.size() > limits.rows) {
                    error = "checked execution image operation operands exceed limits";
                    return std::nullopt;
                }
                for (const auto operand : operation.operands) append(bytes, operand.value, 4);
            }
            append(bytes, native.size(), 4);
            for (const auto& instruction : native) {
                append(bytes, static_cast<std::uint8_t>(instruction.kind), 1);
                append(bytes, static_cast<std::uint8_t>(instruction.binary), 1); append(bytes, 0, 2);
                append(bytes, instruction.result, 4); append(bytes, instruction.left, 4);
                append(bytes, instruction.right, 4); append(bytes, instruction.target, 4);
                append(bytes, instruction.result_binding, 4); append(bytes, instruction.left_binding, 4);
                append(bytes, instruction.right_binding, 4);
                const auto append_slot = [&](const auto& slot) {
                    append(bytes, slot.value, 4); append(bytes, slot.shape, 4);
                    append(bytes, slot.offset, 8); append(bytes, slot.words, 8);
                    append(bytes, slot.binding, 4); append(bytes, slot.scalar ? 1 : 0, 1);
                    append(bytes, slot.boolean ? 1 : 0, 1); append(bytes, 0, 2);
                };
                append_slot(instruction.result_slot);
                append_slot(instruction.left_slot);
                append_slot(instruction.right_slot);
            }
        }
        if (bytes.size() > limits.bytes) {
            error = "checked execution image metadata exceeds byte limit";
            return std::nullopt;
        }
        return bytes;
    }
    static std::optional<CheckedSourceProgram::ExecutionImage> decode_execution_image(
        std::span<const std::uint8_t> bytes, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error, bool has_blocks = false) {
        error.clear();
        if (bytes.size() < 8 || bytes.size() > limits.bytes || read(bytes, 0, 4) != 0x31495845) {
            error = "checked execution image metadata header is invalid";
            return std::nullopt;
        }
        const auto functions = read(bytes, 4, 4);
        if (functions > limits.functions) {
            error = "checked execution image metadata exceeds function limit";
            return std::nullopt;
        }
        CheckedSourceProgram::ExecutionImage result;
        result.operations.resize(functions);
        result.native_instructions.resize(functions);
        std::size_t offset = 8;
        const auto require = [&](std::size_t count) { return offset <= bytes.size() && count <= bytes.size() - offset; };
        const auto read_slot = [&](auto& slot) {
            if (!require(32)) return false;
            slot.value = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            slot.shape = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            slot.offset = static_cast<std::size_t>(read(bytes, offset, 8)); offset += 8;
            slot.words = static_cast<std::size_t>(read(bytes, offset, 8)); offset += 8;
            slot.binding = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const auto scalar = read(bytes, offset, 1); offset += 1;
            const auto boolean = read(bytes, offset, 1); offset += 1; offset += 2;
            if (scalar > 1 || boolean > 1) return false;
            slot.scalar = scalar != 0; slot.boolean = boolean != 0; return true;
        };
        result.blocks.resize(functions);
        if (!require(4)) { error = "checked execution image call-site count is truncated"; return std::nullopt; }
        const auto call_site_count = read(bytes, offset, 4); offset += 4;
        if (call_site_count > limits.rows) { error = "checked execution image call-site count exceeds limits"; return std::nullopt; }
        result.call_sites.reserve(call_site_count);
        for (std::uint64_t i = 0; i < call_site_count; ++i) {
            if (!require(28)) { error = "checked execution image call-site is truncated"; return std::nullopt; }
            CheckedSourceProgram::ExecutionImage::CallSite site;
            site.kind = static_cast<std::uint8_t>(read(bytes, offset, 1)); offset += 1;
            const auto continuation = read(bytes, offset, 1); offset += 1;
            const auto native = read(bytes, offset, 1); offset += 1; offset += 1;
            if (site.kind > 2 || continuation > 1 || native > 1) { error = "checked execution image call-site flags are invalid"; return std::nullopt; }
            site.continuation_fusion_candidate = continuation != 0; site.native_activation_candidate = native != 0;
            site.caller = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            site.instruction = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            site.target = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            site.function_value = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            site.signature = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            site.receiver = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const auto arguments = read(bytes, offset, 4); offset += 4;
            if (arguments > limits.rows || !require(static_cast<std::size_t>(arguments) * 4)) { error = "checked execution image call-site arguments are invalid"; return std::nullopt; }
            site.arguments.resize(arguments);
            for (auto& argument : site.arguments) { argument = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4; }
            if (!require(4)) { error = "checked execution image capture count is truncated"; return std::nullopt; }
            const auto captures = read(bytes, offset, 4); offset += 4;
            if (captures > limits.rows) { error = "checked execution image capture count exceeds limits"; return std::nullopt; }
            site.captures.reserve(captures);
            for (std::uint64_t c = 0; c < captures; ++c) {
                if (!require(28)) { error = "checked execution image capture is truncated"; return std::nullopt; }
                CheckedSourceProgram::ExecutionImage::CallSite::Capture capture;
                capture.source_local = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                capture.target_local = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                capture.type_word = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                const auto shared = read(bytes, offset, 1); offset += 1; offset += 3;
                capture.offset = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                capture.words = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                if (shared > 1) { error = "checked execution image capture flag is invalid"; return std::nullopt; }
                capture.shared = shared != 0; site.captures.push_back(capture);
            }
            result.call_sites.push_back(std::move(site));
        }
        for (std::uint64_t index = 0; index < functions; ++index) {
            if (!require(8)) { error = "checked execution image frame is truncated"; return std::nullopt; }
            CheckedSourceProgram::ExecutionImage::Frame frame;
            frame.words = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const auto ranges = read(bytes, offset, 4); offset += 4;
            if (ranges > limits.rows || !require(static_cast<std::size_t>(ranges) * 8)) {
                error = "checked execution image frame ranges exceed limits"; return std::nullopt;
            }
            frame.ranges.reserve(ranges);
            for (std::uint64_t r = 0; r < ranges; ++r) {
                ValueRange range;
                range.shape = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                range.offset = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                frame.ranges.push_back(range);
            }
            if (!require(4)) { error = "checked execution image frame bindings are truncated"; return std::nullopt; }
            const auto bindings = read(bytes, offset, 4); offset += 4;
            if (bindings > limits.rows || !require(static_cast<std::size_t>(bindings) * 4)) {
                error = "checked execution image frame bindings exceed limits"; return std::nullopt;
            }
            frame.binding_indices.resize(bindings);
            for (auto& binding : frame.binding_indices) {
                binding = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            }
            result.frames.push_back(std::move(frame));
            if (has_blocks) {
                if (!require(4)) { error = "checked execution image block count is truncated"; return std::nullopt; }
                const auto block_count = read(bytes, offset, 4); offset += 4;
                if (block_count > limits.rows) { error = "checked execution image block count exceeds limits"; return std::nullopt; }
                result.blocks[index].reserve(block_count);
                for (std::uint64_t b = 0; b < block_count; ++b) {
                    if (!require(8)) { error = "checked execution image block is truncated"; return std::nullopt; }
                    CheckedSourceProgram::ExecutionImage::Block block;
                    block.first_non_phi = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                    const auto incoming_count = read(bytes, offset, 4); offset += 4;
                    if (incoming_count > limits.rows) { error = "checked execution image incoming map exceeds limits"; return std::nullopt; }
                    block.incoming.reserve(incoming_count);
                    for (std::uint64_t i = 0; i < incoming_count; ++i) {
                        if (!require(8)) { error = "checked execution image incoming entry is truncated"; return std::nullopt; }
                        const auto predecessor = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                        const auto transfer_count = read(bytes, offset, 4); offset += 4;
                        if (transfer_count > limits.rows || !require(static_cast<std::size_t>(transfer_count) * 8)) { error = "checked execution image transfers are invalid"; return std::nullopt; }
                        std::vector<std::pair<std::uint32_t, std::uint32_t>> transfers;
                        transfers.reserve(transfer_count);
                        for (std::uint64_t t = 0; t < transfer_count; ++t) {
                            const auto destination = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                            const auto source = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                            transfers.emplace_back(destination, source);
                        }
                        block.incoming.emplace_back(predecessor, std::move(transfers));
                    }
                    result.blocks[index].push_back(std::move(block));
                }
            }
            if (!require(4)) { error = "checked execution image operation count is truncated"; return std::nullopt; }
            const auto operation_count = read(bytes, offset, 4); offset += 4;
            if (operation_count > limits.rows) { error = "checked execution image operation count exceeds limits"; return std::nullopt; }
            auto& operations = result.operations[index]; operations.reserve(operation_count);
            for (std::uint64_t operation_index = 0; operation_index < operation_count; ++operation_index) {
                if (!require(44)) { error = "checked execution image operation is truncated"; return std::nullopt; }
                CheckedSourceProgram::ExecutionImage::Operation operation;
                operation.kind = static_cast<std::uint8_t>(read(bytes, offset, 1)); offset += 1; offset += 3;
                operation.function = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.instruction = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.module = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.result = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.result_shape = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.aggregate_shape = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                operation.literal = static_cast<std::int64_t>(read(bytes, offset, 8)); offset += 8;
                operation.string = static_cast<VJCompilerHostIdentity>(read(bytes, offset, 4)); offset += 4;
                const auto operands = read(bytes, offset, 4); offset += 4;
                if (operands > limits.rows || !require(static_cast<std::size_t>(operands) * 4)) {
                    error = "checked execution image operation operands are invalid"; return std::nullopt;
                }
                operation.operands.resize(operands);
                for (auto& operand : operation.operands) {
                    operand.value = static_cast<std::uint32_t>(read(bytes, offset, 4));
                    offset += 4;
                }
                operations.push_back(std::move(operation));
            }
            if (!require(4)) { error = "checked execution image native count is truncated"; return std::nullopt; }
            const auto native_count = read(bytes, offset, 4); offset += 4;
            if (native_count > limits.rows) { error = "checked execution image native count exceeds limits"; return std::nullopt; }
            auto& native = result.native_instructions[index]; native.reserve(native_count);
            for (std::uint64_t native_index = 0; native_index < native_count; ++native_index) {
                if (!require(32)) { error = "checked execution image native instruction is truncated"; return std::nullopt; }
                CheckedSourceProgram::ExecutionImage::NativeInstruction instruction;
                instruction.kind = static_cast<CheckedSourceProgram::ExecutionImage::NativeInstruction::Kind>(read(bytes, offset, 1)); offset += 1;
                instruction.binary = static_cast<CheckedSourceProgram::ExecutionImage::NativeInstruction::Binary>(read(bytes, offset, 1)); offset += 1; offset += 2;
                instruction.result = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.left = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.right = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.target = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.result_binding = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.left_binding = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                instruction.right_binding = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
                if (!read_slot(instruction.result_slot) || !read_slot(instruction.left_slot) || !read_slot(instruction.right_slot)) {
                    error = "checked execution image native slot is invalid"; return std::nullopt;
                }
                native.push_back(std::move(instruction));
            }
        }
        if (offset != bytes.size()) { error = "checked execution image metadata contains trailing bytes"; return std::nullopt; }
        return result;
    }
public:
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> encode(
        const CheckedComponentProgram& component, std::string_view entry_source_path,
        const Digest& producer, const Limits& limits, std::string& error,
        bool aot_package = false, const ComponentNativeImage* native_image = nullptr) {
        error.clear();
        const auto& program = *component.source();
        if (!program.execution_admitted() || !program.product_entry_admitted() ||
            !valid_path(entry_source_path, limits)) {
            error = "checked execution image requires an admitted product and valid source path";
            return std::nullopt;
        }
        if (!component.materialize_all_bodies_for_artifact(error)) return std::nullopt;
        // Materialize the authenticated execution image before taking the
        // table, transfer, and function certificates. Lazy source publication
        // may still hold provisional declarations; encoding certificates
        // first would snapshot those dimensions and then disagree with the
        // body-owned frame/CFG published by image construction.
        auto execution_payload = encode_execution_image(component, limits.tables, error, aot_package);
        if (!execution_payload) return std::nullopt;
        auto tables_payload = CheckedProgramTablesCodec::encode(program.owned_tables(), limits.tables, error);
        if (!tables_payload) return std::nullopt;
        // Re-admit the now-complete tables for the artifact certificate. The
        // source owner may have started with lazy declarations, so its
        // publication-time certificate is intentionally incomplete until the
        // execution image demand boundary above has materialized every body.
        CheckedTypeTransferResult artifact_transfer;
        CheckedAggregateLayoutPlan artifact_layouts;
        auto certified_functions = admit_program_functions(program.owned_tables(), error,
            &artifact_transfer, &artifact_layouts);
        if (!certified_functions) return std::nullopt;
        auto transfer_payload = encode_transfer(artifact_transfer, limits.tables, error);
        if (!transfer_payload) return std::nullopt;
        auto function_payload = CheckedFunctionCertificateCodec::encode(
            *certified_functions, limits.tables, error);
        if (!function_payload) return std::nullopt;
        auto layout_payload = encode_layouts(program, limits.tables, error);
        if (!layout_payload) return std::nullopt;
        // The package identity is a published semantic identity, not a
        // serialization hash. Source publication and artifact publication
        // must carry the same stable owner or dependency linking cannot
        // authenticate cross-package relocations. Keep the table hash only as
        // the fallback for legacy callers that did not publish metadata.
        auto package = CheckedLinkedProgramCodec::package_id(*tables_payload);
        if (const auto& linked = component.linked_program(); linked && linked->single_package())
            package = *linked->single_package();
        auto linked_payload = CheckedLinkedProgramCodec::encode_local(component, package, error);
        if (!linked_payload) return std::nullopt;
        auto package_sources_payload = encode_package_sources(program, limits.tables, error);
        if (!package_sources_payload) return std::nullopt;
        std::optional<std::vector<std::uint8_t>> native_payload;
        if (native_image) {
            native_payload = encode_native_image(*native_image, limits.tables, error);
            if (!native_payload) return std::nullopt;
        }
        std::vector<std::uint8_t> payload;
        payload.reserve(72 + tables_payload->size() + transfer_payload->size() + function_payload->size() +
            layout_payload->size() + execution_payload->size() + linked_payload->size() +
            package_sources_payload->size() +
            (native_payload ? native_payload->size() : 0));
        append(payload, tables_payload->size(), 8);
        append(payload, transfer_payload->size(), 8);
        append(payload, function_payload->size(), 8);
        append(payload, layout_payload->size(), 8);
        append(payload, 0, 8); // Frame ranges are part of the execution image.
        append(payload, execution_payload->size(), 8);
        append(payload, native_payload ? native_payload->size() : 0, 8); // Native image section for AOT packages.
        append(payload, linked_payload->size(), 8);
        append(payload, package_sources_payload->size(), 8);
        payload.insert(payload.end(), tables_payload->begin(), tables_payload->end());
        payload.insert(payload.end(), transfer_payload->begin(), transfer_payload->end());
        payload.insert(payload.end(), function_payload->begin(), function_payload->end());
        payload.insert(payload.end(), layout_payload->begin(), layout_payload->end());
        payload.insert(payload.end(), execution_payload->begin(), execution_payload->end());
        if (native_payload) payload.insert(payload.end(), native_payload->begin(), native_payload->end());
        payload.insert(payload.end(), linked_payload->begin(), linked_payload->end());
        payload.insert(payload.end(), package_sources_payload->begin(), package_sources_payload->end());
        if (entry_source_path.size() > SIZE_MAX - header_bytes ||
            payload.size() > SIZE_MAX - header_bytes - entry_source_path.size()) {
            error = "checked execution image exceeds addressable size"; return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(header_bytes + entry_source_path.size() + payload.size());
        append(bytes, 0x50434a56, 4);
        append(bytes, 13, 4);
        append(bytes, aot_package ? 1 : 0, 4);
        append(bytes, entry_source_path.size(), 4);
        append(bytes, payload.size(), 8);
        bytes.insert(bytes.end(), producer.begin(), producer.end());
        bytes.resize(header_bytes, 0);
        bytes.insert(bytes.end(), entry_source_path.begin(), entry_source_path.end());
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        const auto digest = content_digest(bytes);
        std::copy(digest.begin(), digest.end(), bytes.begin() + 56);
        return bytes;
    }
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> encode(
        const CheckedSourceProgram& program, std::string_view entry_source_path,
        const Digest& producer, const Limits& limits, std::string& error,
        bool aot_package = false) {
        error.clear();
        if (!program.execution_admitted() || !program.product_entry_admitted() ||
            !valid_path(entry_source_path, limits)) {
            error = "checked artifact requires an admitted product and valid source path";
            return std::nullopt;
        }
        auto tables_payload = CheckedProgramTablesCodec::encode(program.owned_tables(), limits.tables, error);
        if (!tables_payload) return std::nullopt;
        auto transfer_payload = encode_transfer(program.admitted_types(), limits.tables, error);
        if (!transfer_payload) return std::nullopt;
        auto function_payload = CheckedFunctionCertificateCodec::encode(
            program.admitted_functions(), limits.tables, error);
        if (!function_payload) return std::nullopt;
        auto layout_payload = encode_layouts(program, limits.tables, error);
        if (!layout_payload) return std::nullopt;
        auto frame_payload = encode_frames(program, limits.tables, error);
        if (!frame_payload) return std::nullopt;
        std::vector<std::uint8_t> payload;
        payload.reserve(40 + tables_payload->size() + transfer_payload->size() + function_payload->size() + layout_payload->size() + frame_payload->size());
        append(payload, tables_payload->size(), 8);
        append(payload, transfer_payload->size(), 8);
        append(payload, function_payload->size(), 8);
        append(payload, layout_payload->size(), 8);
        append(payload, frame_payload->size(), 8);
        payload.insert(payload.end(), tables_payload->begin(), tables_payload->end());
        payload.insert(payload.end(), transfer_payload->begin(), transfer_payload->end());
        payload.insert(payload.end(), function_payload->begin(), function_payload->end());
        payload.insert(payload.end(), layout_payload->begin(), layout_payload->end());
        payload.insert(payload.end(), frame_payload->begin(), frame_payload->end());
        if (entry_source_path.size() > SIZE_MAX - header_bytes ||
            payload.size() > SIZE_MAX - header_bytes - entry_source_path.size()) {
            error = "checked artifact exceeds addressable size"; return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(header_bytes + entry_source_path.size() + payload.size());
        append(bytes, 0x50434a56, 4); // VJCP
        append(bytes, aot_package ? 11 : 5, 4);
        append(bytes, aot_package ? 1 : 0, 4); // Authenticated package mode.
        append(bytes, entry_source_path.size(), 4);
        append(bytes, payload.size(), 8);
        bytes.insert(bytes.end(), producer.begin(), producer.end());
        bytes.resize(header_bytes, 0);
        bytes.insert(bytes.end(), entry_source_path.begin(), entry_source_path.end());
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        const auto digest = content_digest(bytes);
        std::copy(digest.begin(), digest.end(), bytes.begin() + 56);
        return bytes;
    }
    [[nodiscard]] static std::optional<Loaded> decode(
        std::span<const std::uint8_t> bytes, const Digest& expected_producer,
        const Limits& limits, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        const Digest* precomputed_digest = nullptr,
        bool restore_package_owners = false) {
        error.clear();
        const auto reject = [&](const char* reason) -> std::optional<Loaded> {
            error = reason; return std::nullopt;
        };
        if (bytes.size() < header_bytes || read(bytes, 0, 4) != 0x50434a56 ||
            (read(bytes, 4, 4) != 1 && read(bytes, 4, 4) != 2 && read(bytes, 4, 4) != 3 && read(bytes, 4, 4) != 4 && read(bytes, 4, 4) != 5 && read(bytes, 4, 4) != 6 && read(bytes, 4, 4) != 7 && read(bytes, 4, 4) != 8 && read(bytes, 4, 4) != 9 && read(bytes, 4, 4) != 10 && read(bytes, 4, 4) != 11 && read(bytes, 4, 4) != 12 && read(bytes, 4, 4) != 13) || (read(bytes, 8, 4) & ~std::uint64_t{1}) != 0)
            return reject("invalid checked artifact header or version");
        const auto path_size = read(bytes, 12, 4);
        const auto payload_size = read(bytes, 16, 8);
        const auto version = read(bytes, 4, 4);
        const bool aot_package = (read(bytes, 8, 4) & 1U) != 0;
        // Version 12 native images are valid for both ordinary checked
        // packages and AOT packages.  AOT changes tier publication policy;
        // it does not change whether the package may carry reusable native
        // code.  Keeping the image in the ordinary package removes the
        // startup-time baseline recompilation that otherwise defeats the
        // published package boundary.
        const auto body_size = bytes.size() - header_bytes;
        if (!path_size || path_size > limits.source_path_bytes || path_size > body_size ||
            payload_size != body_size - path_size ||
            (version == 1 && payload_size > limits.tables.bytes))
            return reject("invalid or oversized checked artifact sections");
        if (!std::equal(expected_producer.begin(), expected_producer.end(), bytes.begin() + 24))
            return reject("checked artifact producer is incompatible with this executable");
        TraceTimer integrity_timer(trace, trace_context, "artifact.integrity");
        const auto digest = precomputed_digest ? *precomputed_digest : content_digest(bytes);
        if (!std::equal(digest.begin(), digest.end(), bytes.begin() + 56))
            return reject("checked artifact integrity check failed");
        integrity_timer.finish();
        const std::string_view path(reinterpret_cast<const char*>(bytes.data() + header_bytes), path_size);
        if (!valid_path(path, limits)) return reject("invalid checked artifact source path");
        auto payload = bytes.subspan(header_bytes + path_size);
        std::optional<CheckedTypeTransferResult> precomputed_types;
        std::optional<std::vector<Function>> precomputed_functions;
        std::shared_ptr<const std::vector<ValueLayout>> precomputed_layouts;
        std::shared_ptr<const CheckedSourceProgram::FrameBaseline> precomputed_frames;
        std::shared_ptr<const CheckedSourceProgram::ExecutionImage> precomputed_execution_image;
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata;
        std::shared_ptr<const std::vector<CheckedSourceProgram::PackageSource>> package_sources;
        std::optional<std::vector<CheckedPackageId>> package_owner_ids;
        std::shared_ptr<const ComponentNativeImage> native_image;
        if (version == 2) {
            if (payload.size() < 8) return reject("checked execution image has no table section");
            const auto tables_size = read(payload, 0, 8);
            if (tables_size > limits.tables.bytes || tables_size > payload.size() - 8)
                return reject("checked execution image table section is invalid");
            const auto table_bytes = payload.subspan(8, static_cast<std::size_t>(tables_size));
            TraceTimer transfer_timer(trace, trace_context, "artifact.transfer-decode");
            auto transfer = decode_transfer(payload.subspan(8 + static_cast<std::size_t>(tables_size)), limits.tables, error);
            if (!transfer) return std::nullopt;
            transfer_timer.finish();
            precomputed_types = std::move(*transfer);
            payload = table_bytes;
        } else if (version == 3 || version == 4 || version == 5 || version == 6 || version == 7 || version == 8 || version == 9 || version == 10 || version == 11 || version == 12 || version == 13) {
            const std::size_t section_header = version >= 13 ? 72 : (version >= 10 ? 64 : (version >= 7 ? 56 : (version >= 6 ? 48 : (version >= 5 ? 40 : (version == 4 ? 32 : 24)))));
            if (payload.size() < section_header) return reject("checked execution image section table is truncated");
            const auto tables_size = read(payload, 0, 8);
            const auto transfer_size = read(payload, 8, 8);
            const auto functions_size = read(payload, 16, 8);
            const auto layouts_size = version >= 4 ? read(payload, 24, 8) : 0;
            const auto frames_size = version >= 5 ? read(payload, 32, 8) : 0;
            const auto execution_size = version >= 6 ? read(payload, 40, 8) : 0;
            const auto reserved_size = version >= 7 ? read(payload, 48, 8) : 0;
            const auto linked_size = version >= 10 ? read(payload, 56, 8) : 0;
            const auto native_size = version >= 12 ? read(payload, 48, 8) : 0;
            const auto package_sources_size = version >= 13 ? read(payload, 64, 8) : 0;
            const auto section_bytes = payload.size() - section_header;
            if (tables_size > limits.tables.bytes || transfer_size > limits.tables.bytes ||
                functions_size > limits.tables.bytes || layouts_size > limits.tables.bytes || frames_size > limits.tables.bytes || execution_size > limits.tables.bytes || tables_size > section_bytes ||
                transfer_size > section_bytes - tables_size ||
                functions_size > section_bytes - tables_size - transfer_size ||
                layouts_size > section_bytes - tables_size - transfer_size - functions_size ||
                frames_size > section_bytes - tables_size - transfer_size - functions_size - layouts_size ||
                (version < 12 && reserved_size != 0) || (version >= 10 && linked_size == 0) ||
                native_size > section_bytes - tables_size - transfer_size - functions_size - layouts_size - frames_size - execution_size ||
                linked_size > section_bytes - tables_size - transfer_size - functions_size - layouts_size - frames_size - execution_size - native_size ||
                package_sources_size > limits.tables.bytes ||
                package_sources_size > section_bytes - tables_size - transfer_size - functions_size - layouts_size - frames_size - execution_size - native_size - linked_size ||
                execution_size + native_size + linked_size + package_sources_size != section_bytes - tables_size - transfer_size - functions_size - layouts_size - frames_size)
                return reject("checked execution image section table is invalid");
            const auto table_bytes = payload.subspan(section_header, static_cast<std::size_t>(tables_size));
            const auto transfer_bytes = payload.subspan(section_header + static_cast<std::size_t>(tables_size), static_cast<std::size_t>(transfer_size));
            const auto function_bytes = payload.subspan(section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size), static_cast<std::size_t>(functions_size));
            TraceTimer transfer_timer(trace, trace_context, "artifact.transfer-decode");
            auto transfer = decode_transfer(transfer_bytes, limits.tables, error);
            if (!transfer) return std::nullopt;
            transfer_timer.finish();
            TraceTimer functions_timer(trace, trace_context, "artifact.function-certificates-decode");
            auto functions = CheckedFunctionCertificateCodec::decode(function_bytes, limits.tables, error);
            if (!functions) return std::nullopt;
            functions_timer.finish();
            precomputed_types = std::move(*transfer);
            precomputed_functions = std::move(*functions);
            if (version >= 4) {
                const auto layout_bytes = payload.subspan(section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size) + static_cast<std::size_t>(functions_size), static_cast<std::size_t>(layouts_size));
                TraceTimer layouts_timer(trace, trace_context, "artifact.layouts-decode");
                auto layouts = decode_layouts(layout_bytes, limits.tables, error);
                if (!layouts) return std::nullopt;
                layouts_timer.finish();
                precomputed_layouts = std::make_shared<const std::vector<ValueLayout>>(std::move(*layouts));
            }
            if (version >= 5 && frames_size != 0) {
                const auto frame_bytes = payload.subspan(section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size) + static_cast<std::size_t>(functions_size) + static_cast<std::size_t>(layouts_size), static_cast<std::size_t>(frames_size));
                TraceTimer frames_timer(trace, trace_context, "artifact.frames-decode");
                auto frames = decode_frames(frame_bytes, limits.tables, error);
                if (!frames) return std::nullopt;
                frames_timer.finish();
                precomputed_frames = std::make_shared<const CheckedSourceProgram::FrameBaseline>(std::move(*frames));
            }
            if (version >= 6) {
                const auto execution_bytes = payload.subspan(section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size) + static_cast<std::size_t>(functions_size) + static_cast<std::size_t>(layouts_size) + static_cast<std::size_t>(frames_size), static_cast<std::size_t>(execution_size));
                TraceTimer execution_timer(trace, trace_context, "artifact.execution-image-decode");
                auto execution = decode_execution_image(execution_bytes, limits.tables, error, version >= 7);
                if (!execution) return std::nullopt;
                execution_timer.finish();
                precomputed_execution_image = std::make_shared<const CheckedSourceProgram::ExecutionImage>(std::move(*execution));
            }
            if (version >= 12 && native_size != 0) {
                const auto native_offset = section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size) +
                    static_cast<std::size_t>(functions_size) + static_cast<std::size_t>(layouts_size) + static_cast<std::size_t>(frames_size) + static_cast<std::size_t>(execution_size);
                TraceTimer native_timer(trace, trace_context, "artifact.native-image-decode");
                auto native = decode_native_image(payload.subspan(native_offset, static_cast<std::size_t>(native_size)), limits.tables, error);
                if (!native) return std::nullopt;
                native_timer.finish();
                native_image = std::make_shared<const ComponentNativeImage>(std::move(*native));
            }
            if (version >= 10) {
                const auto linked_offset = section_header + static_cast<std::size_t>(tables_size) + static_cast<std::size_t>(transfer_size) +
                    static_cast<std::size_t>(functions_size) + static_cast<std::size_t>(layouts_size) + static_cast<std::size_t>(frames_size) + static_cast<std::size_t>(execution_size) + static_cast<std::size_t>(native_size);
                // The linked section carries the stable package identity. It
                // is authenticated by the artifact digest and its relocation
                // records; do not replace it with a table serialization hash.
                TraceTimer linked_timer(trace, trace_context, "artifact.linked-metadata-decode");
                auto linked = CheckedLinkedProgramCodec::decode(payload.subspan(linked_offset, static_cast<std::size_t>(linked_size)), error);
                if (!linked) return std::nullopt;
                linked_timer.finish();
                linked_metadata = std::move(*linked);
            }
            if (version >= 13 && package_sources_size != 0) {
                const auto package_sources_offset = section_header + static_cast<std::size_t>(tables_size) +
                    static_cast<std::size_t>(transfer_size) + static_cast<std::size_t>(functions_size) +
                    static_cast<std::size_t>(layouts_size) + static_cast<std::size_t>(frames_size) +
                    static_cast<std::size_t>(execution_size) + static_cast<std::size_t>(native_size) +
                    static_cast<std::size_t>(linked_size);
                TraceTimer owners_timer(trace, trace_context, "artifact.package-owners-decode");
                const auto owners_bytes = payload.subspan(package_sources_offset,
                    static_cast<std::size_t>(package_sources_size));
                if (read(owners_bytes, 0, 4) == 0x33504f56 || !restore_package_owners) {
                    auto identities = decode_package_source_identities(
                        owners_bytes, limits.tables, error, restore_package_owners);
                    if (!identities) return std::nullopt;
                    package_owner_ids = std::move(*identities);
                } else {
                    auto owners = decode_package_sources(owners_bytes, limits.tables, error);
                    if (!owners) return std::nullopt;
                    package_sources = std::make_shared<const std::vector<CheckedSourceProgram::PackageSource>>(
                        std::move(*owners));
                }
                owners_timer.finish();
                if (package_owner_ids) {
                    if (!linked_metadata || package_owner_ids->size() != linked_metadata->packages().size())
                        return reject("artifact package owner identities differ from linked metadata");
                    std::unordered_set<CheckedPackageId, CheckedPackageIdHash> seen;
                    for (const auto& identity : *package_owner_ids)
                        if (!linked_metadata->contains_package(identity) || !seen.insert(identity).second)
                            return reject("artifact package owner identity is missing or duplicated");
                }
            }
            payload = table_bytes;
        }
        TraceTimer tables_timer(trace, trace_context, "artifact.tables-decode");
        auto tables = CheckedProgramTablesCodec::decode(payload, limits.tables, error,
            trace, trace_context);
        if (!tables) return std::nullopt;
        tables_timer.finish();
        CheckedSourceProgram::LoweringProfile profile{trace, trace_context};
        // A normal checked artifact is the published baseline image. Do not
        // rerun forwarding, leaf, and region rewrites while loading it: those
        // are optional hot/AOT tiers and would recreate compiler work on every
        // process start. The same immutable checked tables and certificates
        // remain available for later feedback-driven promotion.
        const bool artifact_functions_validated = version >= 6 &&
            precomputed_functions.has_value() && precomputed_execution_image != nullptr;
        auto program = CheckedSourceProgram::publish_tables(std::move(*tables), error,
            trace ? &profile : nullptr, CheckedSourceProgram::PublicationTier::Baseline,
            precomputed_types ? &*precomputed_types : nullptr,
            precomputed_functions ? &*precomputed_functions : nullptr,
            std::move(precomputed_layouts), std::move(precomputed_frames),
            std::move(precomputed_execution_image), linked_metadata, std::move(package_sources),
            artifact_functions_validated);
        if (!program) return std::nullopt;
        if (!program->product_entry_admitted()) {
            error = "checked artifact entry requires closure state or parameters";
            return std::nullopt;
        }
        // Keep the authenticated metadata alive in both the returned artifact
        // and the component owner. The two owners share one immutable record;
        // moving it into the component would leave Loaded unable to hand the
        // linked package identity to a later publication/link step.
        std::shared_ptr<const std::vector<CheckedPackageId>> package_order;
        if (package_owner_ids)
            package_order = std::make_shared<const std::vector<CheckedPackageId>>(std::move(*package_owner_ids));
        else if (package_sources) {
            std::vector<CheckedPackageId> identities;
            identities.reserve(package_sources->size());
            for (const auto& source : *package_sources) identities.push_back(source.identity);
            package_order = std::make_shared<const std::vector<CheckedPackageId>>(std::move(identities));
        }
        auto component = CheckedComponentProgram::restore(program, 16 * 1024 * 1024, error,
            trace ? &profile : nullptr, linked_metadata, std::move(package_order));
        if (!component) return std::nullopt;
        program->release_precomputed_execution_image();
        return Loaded{std::move(program), std::move(component), std::string(path), std::move(linked_metadata), std::move(native_image), aot_package};
    }
};
} // namespace vj::engine::cpp
#endif
