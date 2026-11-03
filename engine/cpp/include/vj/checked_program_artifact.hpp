#include "vj/checked_artifact_format.hpp"
#ifndef VJ_CPP_CHECKED_PROGRAM_ARTIFACT_HPP
#define VJ_CPP_CHECKED_PROGRAM_ARTIFACT_HPP

#include "vj/checked_program_tables_codec.hpp"
#include "vj/checked_storage_unit_capture.hpp"
#include "vj/checked_storage_unit_catalog_codec.hpp"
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
        Digest storage_generation{};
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

    static Digest storage_generation_digest(std::span<const std::uint8_t> catalog) {
        crypto_hash_sha256_state state{}; crypto_hash_sha256_init(&state);
        constexpr char domain[] = "VJ complete construction catalog v1";
        crypto_hash_sha256_update(&state, reinterpret_cast<const unsigned char*>(domain), sizeof(domain));
        crypto_hash_sha256_update(&state, catalog.data(), catalog.size());
        Digest digest{}; crypto_hash_sha256_final(&state, digest.data()); return digest;
    }
    static bool same_linked_layout(const CheckedLinkedProgramMetadata& actual,
        const CheckedLinkedProgramMetadata& expected) {
        if (actual.packages() != expected.packages() || actual.body_order() != expected.body_order() ||
            actual.primary_package() != expected.primary_package() ||
            actual.primary_function_count() != expected.primary_function_count() ||
            actual.exports().size() != expected.exports().size() ||
            actual.module_owners().size()!=expected.module_owners().size() ||
            actual.relocations().size() != expected.relocations().size()) return false;
        if (bool(actual.module_initialization())!=bool(expected.module_initialization())) return false;
        if (const auto& binding=actual.module_initialization()) {
            const auto& other=*expected.module_initialization();
            if (binding->entry()!=other.entry() || binding->root()!=other.root() ||
                binding->graph().modules()!=other.graph().modules()) return false;
        }
        for (const auto& owner:actual.module_owners()) {
            const auto* other=expected.module_owner(owner.identity);
            if (!other || *other!=owner) return false;
        }
        for (const auto& item : actual.exports())
            if (expected.find_export(item.module_context, item.link_name, item.overload) != item.target) return false;
        std::unordered_map<CheckedRelocationKey, const CheckedFunctionRelocation*, CheckedRelocationKeyHash> rows;
        for (const auto& row : expected.relocations()) rows.emplace(CheckedRelocationKey{row.caller, row.caller_instruction}, &row);
        for (const auto& row : actual.relocations()) {
            const auto found = rows.find({row.caller, row.caller_instruction});
            if (found == rows.end()) return false;
            const auto& other = *found->second;
            if (row.target != other.target || row.signature_word != other.signature_word ||
                row.argument_count != other.argument_count || row.asynchronous != other.asynchronous || row.kind != other.kind)
                return false;
        }
        return true;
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
        append(bytes, 0x32495845, 4); // EXI2
        append(bytes, image->operations.size(), 4);
        append(bytes, image->call_sites.size(), 4);
        for (const auto& site : image->call_sites) {
            append(bytes, site.kind, 1); append(bytes, site.continuation_fusion_candidate ? 1 : 0, 1);
            append(bytes, 0, 2); // Native capability is generation-owned, not serialized.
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
        std::string& error) {
        error.clear();
        if (bytes.size() < 8 || bytes.size() > limits.bytes || read(bytes, 0, 4) != 0x32495845) {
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
            const auto reserved = read(bytes, offset, 2); offset += 2;
            if (site.kind > 2 || continuation > 1 || reserved != 0) { error = "checked execution image call-site flags are invalid"; return std::nullopt; }
            site.continuation_fusion_candidate = continuation != 0;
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
            {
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
                if (!instruction.valid_tags()) {
                    error = "execution image native instruction kind is invalid";
                    return std::nullopt;
                }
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
        auto units = CheckedStorageUnitCapture::capture(component, limits.tables, error);
        if (!units) return {};
        const auto primary = component.primary_package_unit()
            ? std::optional{component.primary_package_unit()->identity()} : std::nullopt;
        std::optional<CheckedSourceProgram::ExecutionOrder> execution_order;
        if (const auto& closure=component.linked_program()) {
            const auto entry=closure->function_identity(program.entry_function());
            if (!entry) {error="artifact construction lacks its logical execution entry";return {};}
            execution_order=CheckedSourceProgram::ExecutionOrder{*entry,{}};
            for (const auto row:program.initializers_snapshot()) {
                const auto id=closure->function_identity(row);
                if (!id) {error="artifact construction lacks its logical initializer owner";return {};}
                execution_order->initializers.push_back(*id);
            }
        }
        auto canonical = CheckedStorageUnit::link(*units, error, primary,
            execution_order ? &*execution_order : nullptr,
            program.module_initialization()?&program.module_initialization()->graph():nullptr,
            program.module_initialization()?&program.module_initialization()->root():nullptr);
        if (!canonical) return {};
        auto canonical_wire = CheckedProgramTablesCodec::encode(canonical->owned_tables(), limits.tables, error);
        auto execution_wire = CheckedProgramTablesCodec::encode(program.owned_tables(), limits.tables, error);
        if (!canonical_wire || !execution_wire) return {};
        bool optimized_generation = false;
        auto derived_layout = canonical->linked_metadata();
        if (*canonical_wire != *execution_wire) {
            if (!program.storage_unit_catalog()) {
                if (native_image) {
                    error = "native image publication requires the canonical checked layout"; return {};
                }
                auto normalized = CheckedComponentProgram::freeze(canonical, 16 * 1024 * 1024, error);
                if (!normalized) return {};
                return encode(*normalized, entry_source_path, producer, limits, error, aot_package, nullptr);
            }
            auto optimized = canonical->republish_optimized(error);
            if (!optimized) return {};
            auto optimized_wire = CheckedProgramTablesCodec::encode(optimized->owned_tables(), limits.tables, error);
            if (!optimized_wire) return {};
            if (*optimized_wire != *execution_wire) {
                error = "checked artifact execution tables differ from their complete-unit derivation"; return {};
            }
            optimized_generation = true;
            derived_layout = optimized->linked_metadata();
        }
        // Materialize the authenticated execution image before taking the
        // canonical tables and type facts. Lazy source publication
        // may still hold provisional declarations; encoding certificates
        // first would snapshot those dimensions and then disagree with the
        // body-owned frame/CFG published by image construction.
        // Explicit artifact publication is canonical, independent of which
        // function plans prior execution or native emission happened to demand.
        // Ordinary source startup retains its lazy plan construction boundary.
        auto execution_payload = encode_execution_image(component, limits.tables, error, true);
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
        auto projection = CheckedLinkedProgramCodec::decode(*linked_payload, error,{},canonical->module_initialization());
        if (!projection || !derived_layout || !same_linked_layout(**projection, *derived_layout)) {
            error = "checked artifact metadata differs from its complete-unit derivation"; return {};
        }
        auto storage_sources_payload = CheckedStorageUnitCatalogCodec::encode(
            *units, optimized_generation, limits.tables, error, derived_layout->primary_package(),
            execution_order ? &*execution_order : nullptr,program.module_initialization().get());
        if (!storage_sources_payload) return std::nullopt;
        std::optional<std::vector<std::uint8_t>> native_payload;
        if (native_image) {
            native_payload = encode_native_image(*native_image, limits.tables, error);
            if (!native_payload) return std::nullopt;
        }
        std::vector<std::uint8_t> payload;
        payload.reserve(72 + tables_payload->size() + transfer_payload->size() +
            layout_payload->size() + execution_payload->size() + linked_payload->size() +
            storage_sources_payload->size() +
            (native_payload ? native_payload->size() : 0));
        append(payload, tables_payload->size(), 8);
        append(payload, transfer_payload->size(), 8);
        append(payload, 0, 8); // Reserved: functions come from canonical checked CFG.
        append(payload, layout_payload->size(), 8);
        append(payload, 0, 8); // Frame ranges are part of the execution image.
        append(payload, execution_payload->size(), 8);
        append(payload, native_payload ? native_payload->size() : 0, 8); // Native image section for AOT packages.
        append(payload, linked_payload->size(), 8);
        append(payload, storage_sources_payload->size(), 8);
        payload.insert(payload.end(), tables_payload->begin(), tables_payload->end());
        payload.insert(payload.end(), transfer_payload->begin(), transfer_payload->end());
        payload.insert(payload.end(), layout_payload->begin(), layout_payload->end());
        payload.insert(payload.end(), execution_payload->begin(), execution_payload->end());
        if (native_payload) payload.insert(payload.end(), native_payload->begin(), native_payload->end());
        payload.insert(payload.end(), linked_payload->begin(), linked_payload->end());
        payload.insert(payload.end(), storage_sources_payload->begin(), storage_sources_payload->end());
        if (entry_source_path.size() > SIZE_MAX - header_bytes ||
            payload.size() > SIZE_MAX - header_bytes - entry_source_path.size()) {
            error = "checked execution image exceeds addressable size"; return std::nullopt;
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(header_bytes + entry_source_path.size() + payload.size());
        append(bytes, vj::checked_artifact_format::magic, 4);
        append(bytes, vj::checked_artifact_format::version, 4);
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
    [[nodiscard]] static std::optional<Loaded> decode(
        std::span<const std::uint8_t> bytes, const Digest& expected_producer,
        const Limits& limits, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        const Digest* precomputed_digest = nullptr) {
        error.clear();
        const auto reject = [&](const char* reason) -> std::optional<Loaded> {
            error = reason; return std::nullopt;
        };
        if (bytes.size() < header_bytes || read(bytes, 0, 4) != vj::checked_artifact_format::magic ||
            read(bytes, 4, 4) != vj::checked_artifact_format::version || (read(bytes, 8, 4) & ~std::uint64_t{1}) != 0)
            return reject("invalid checked artifact header or version");
        const auto path_size = read(bytes, 12, 4);
        const auto payload_size = read(bytes, 16, 8);
        const bool aot_package = (read(bytes, 8, 4) & 1U) != 0;
        const auto body_size = bytes.size() - header_bytes;
        if (!path_size || path_size > limits.source_path_bytes || path_size > body_size ||
            payload_size != body_size - path_size)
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
        const auto payload = bytes.subspan(header_bytes + path_size);
        constexpr std::size_t section_header = 72;
        if (payload.size() < section_header)
            return reject("checked execution image section table is truncated");
        std::array<std::span<const std::uint8_t>, 9> sections;
        std::size_t offset = section_header;
        for (std::size_t index = 0; index < sections.size(); ++index) {
            const auto size = read(payload, index * 8, 8);
            if (size > limits.tables.bytes || size > payload.size() - offset)
                return reject("checked execution image section table is invalid");
            sections[index] = payload.subspan(offset, static_cast<std::size_t>(size));
            offset += static_cast<std::size_t>(size);
        }
        if (offset != payload.size() || !sections[2].empty() || !sections[4].empty() ||
            sections[7].empty())
            return reject("checked execution image section table is invalid");
        if (sections[8].empty())
            return reject("checked artifact has no complete construction catalog");
        TraceTimer transfer_timer(trace, trace_context, "artifact.transfer-decode");
        auto transfer = decode_transfer(sections[1], limits.tables, error);
        if (!transfer) return std::nullopt;
        transfer_timer.finish();
        TraceTimer layouts_timer(trace, trace_context, "artifact.layouts-decode");
        auto layouts = decode_layouts(sections[3], limits.tables, error);
        if (!layouts) return std::nullopt;
        layouts_timer.finish();
        TraceTimer execution_timer(trace, trace_context, "artifact.execution-image-decode");
        auto execution = decode_execution_image(sections[5], limits.tables, error);
        if (!execution) return std::nullopt;
        execution_timer.finish();
        std::shared_ptr<const ComponentNativeImage> native_image;
        if (!sections[6].empty()) {
            TraceTimer native_timer(trace, trace_context, "artifact.native-image-decode");
            auto native = decode_native_image(sections[6], limits.tables, error);
            if (!native) return std::nullopt;
            native_timer.finish();
            native_image = std::make_shared<const ComponentNativeImage>(std::move(*native));
        }
        TraceTimer storage_timer(trace, trace_context, "artifact.complete-unit-decode");
        TraceTimer catalog_decode_timer(trace, trace_context, "artifact.complete-unit.catalog-decode");
        auto catalog = CheckedStorageUnitCatalogCodec::decode(sections[8], limits.tables, error);
        if (!catalog) return {};
        catalog_decode_timer.finish();
        if (!catalog->order) return reject("checked artifact lacks its explicit execution order");
        TraceTimer storage_link_timer(trace, trace_context, "artifact.complete-unit.storage-link");
        auto canonical = CheckedStorageUnit::link(catalog->units, error,
            catalog->primary,catalog->order ? &*catalog->order : nullptr,
            catalog->initialization?&catalog->initialization->graph:nullptr,
            catalog->initialization?&catalog->initialization->root:nullptr,
            trace, trace_context);
        if (!canonical) return {};
        storage_link_timer.finish();
        CheckedSourceProgram::LoweringProfile profile{trace, trace_context};
        TraceTimer optimized_publish_timer(trace, trace_context, "artifact.complete-unit.optimized-publish");
        auto derived = catalog->optimized ? canonical->republish_optimized(error, &profile) : canonical;
        if (!derived) return {};
        optimized_publish_timer.finish();
        TraceTimer linked_timer(trace, trace_context, "artifact.linked-metadata-decode");
        auto linked = CheckedLinkedProgramCodec::decode(sections[7], error,{},canonical->module_initialization());
        if (!linked) return std::nullopt;
        linked_timer.finish();
        auto linked_metadata = std::move(*linked);
        TraceTimer tables_reencode_timer(trace, trace_context, "artifact.complete-unit.tables-reencode");
        TraceTimer tables_encode_timer(trace, trace_context, "artifact.complete-unit.tables-encode");
        auto derived_wire = CheckedProgramTablesCodec::encode_admitted(
            derived->owned_tables(), limits.tables, error, sections[0].size());
        if (!derived_wire) return {};
        tables_encode_timer.finish();
        TraceTimer tables_compare_timer(trace, trace_context, "artifact.complete-unit.tables-compare");
        if (derived_wire->size() != sections[0].size() ||
            !std::equal(derived_wire->begin(), derived_wire->end(), sections[0].begin()) ||
            !derived->linked_metadata() || !same_linked_layout(*linked_metadata, *derived->linked_metadata()))
            return reject("checked artifact execution layout differs from its complete-unit derivation");
        tables_compare_timer.finish();
        tables_reencode_timer.finish();
        const auto storage_generation = storage_generation_digest(sections[8]);
        storage_timer.finish();
        // The complete-unit derivation has already been authenticated against
        // the persisted tables byte-for-byte above. Reuse its owned tables
        // instead of decoding the same table wire a second time. This keeps
        // one checked representation while preserving the exact producer,
        // content, format, and generation checks at the admission boundary.
        auto tables = derived->owned_tables();
        // Source and artifact construct bodies from the same checked CFG.
        // Persisted type facts avoid repeating graph inference, not structural
        // or program-body verification. AOT changes tier policy only.
        auto program = CheckedSourceProgram::publish_tables(std::move(tables), error,
            trace ? &profile : nullptr, CheckedSourceProgram::PublicationTier::Baseline,
            &*transfer,
            std::make_shared<const std::vector<ValueLayout>>(std::move(*layouts)), {},
            std::make_shared<const CheckedSourceProgram::ExecutionImage>(std::move(*execution)),
            linked_metadata);
        if (!program) return std::nullopt;
        // This new generation is still private; retain construction units
        // before any restored component or runtime can observe it.
        program->storage_unit_catalog_ = canonical->storage_unit_catalog();
        if (!program->product_entry_admitted())
            return reject("checked artifact entry requires closure state or parameters");
        auto component = CheckedComponentProgram::restore(program, 16 * 1024 * 1024, error,
            trace ? &profile : nullptr, linked_metadata);
        if (!component) return std::nullopt;
        program->release_precomputed_execution_image();
        return Loaded{std::move(program), std::move(component), std::string(path),
            std::move(linked_metadata), std::move(native_image), aot_package,storage_generation};
    }
};
} // namespace vj::engine::cpp
#endif
