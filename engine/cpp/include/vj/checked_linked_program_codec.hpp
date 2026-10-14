#pragma once

#include "vj/checked_linked_program.hpp"
#include "vj/checked_component_program.hpp"
#include <bit>
#include <cstring>
#include <span>

namespace vj::engine::cpp {

// Compact publication metadata for the first linked-artifact lane. It records
// one package's stable function identities and direct-call relocations. A later
// linker can concatenate these sections after resolving package identities.
class CheckedLinkedProgramCodec final {
    static void append(std::vector<std::uint8_t>& out, std::uint64_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes, std::size_t offset, unsigned width) {
        std::uint64_t value = 0;
        if constexpr (std::endian::native == std::endian::little) {
            if (width == 4 || width == 8) {
            std::memcpy(&value, bytes.data() + offset, width);
                return value;
            }
        }
        for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(bytes[offset + i]) << (8 * i);
        return value;
    }
public:
    static CheckedPackageId package_id(std::span<const std::uint8_t> stable_payload) {
        CheckedPackageId id;
        std::uint64_t state = 1469598103934665603ull;
        for (std::size_t i = 0; i < stable_payload.size(); ++i) {
            state ^= stable_payload[i];
            state *= 1099511628211ull;
            id.digest[i % id.digest.size()] ^= static_cast<std::uint8_t>(state >> ((i % 8) * 8));
        }
        return id;
    }

    static std::optional<std::vector<std::uint8_t>> encode_local(
        const CheckedComponentProgram& component, const CheckedPackageId& package,
        std::string& error) {
        error.clear();
        const auto functions = component.functions();
        if (functions.empty() || functions.size() > UINT32_MAX) {
            error = "linked artifact has no bounded function owner table";
            return std::nullopt;
        }
        const auto& linked = component.linked_program();
        if (linked && linked->packages().size() > 1) {
            std::vector<CheckedPackageId> packages;
            std::unordered_map<CheckedPackageId, std::uint32_t, CheckedPackageIdHash> package_indices;
            for (std::uint32_t index = 0; index < functions.size(); ++index) {
                const auto identity = linked->function_identity(index);
                if (!identity) { error = "linked artifact lacks a function identity"; return std::nullopt; }
                if (!package_indices.contains(identity->package)) {
                    package_indices.emplace(identity->package, static_cast<std::uint32_t>(packages.size()));
                    packages.push_back(identity->package);
                }
            }
            for (const auto& identity : linked->packages())
                if (!package_indices.contains(identity)) {
                    package_indices.emplace(identity, static_cast<std::uint32_t>(packages.size()));
                    packages.push_back(identity);
                }
            std::vector<std::uint8_t> bytes;
            append(bytes, 0x4b4c4a56, 4); append(bytes, 3, 4);
            bytes.insert(bytes.end(), packages.front().digest.begin(), packages.front().digest.end());
            append(bytes, packages.size(), 4); append(bytes, 0, 4);
            std::uint32_t primary_count = 0;
            for (const auto& identity : packages) {
                bytes.insert(bytes.end(), identity.digest.begin(), identity.digest.end());
                if (identity == packages.front()) ++primary_count;
            }
            // The linked function table is ordered by package concatenation;
            // record the first package's contiguous body count explicitly.
            primary_count = 0;
            while (primary_count < functions.size()) {
                const auto identity = linked->function_identity(primary_count);
                if (!identity || !(identity->package == packages.front())) break;
                ++primary_count;
            }
            append(bytes, primary_count, 4);
            append(bytes, linked->bodies().size(), 4);
            for (const auto& body : linked->bodies()) {
                append(bytes, package_indices.at(body.package), 4); append(bytes, body.symbol, 8);
            }
            append(bytes, linked->relocations().size(), 4);
            for (const auto& relocation : linked->relocations()) {
                append(bytes, package_indices.at(relocation.caller.package), 4); append(bytes, relocation.caller.symbol, 8);
                append(bytes, package_indices.at(relocation.target.package), 4); append(bytes, relocation.target.symbol, 8);
                append(bytes, relocation.caller_instruction, 4); append(bytes, relocation.signature_word, 4);
                append(bytes, relocation.argument_count, 4); append(bytes, relocation.asynchronous ? 1 : 0, 1); append(bytes, 0, 3);
            }
            return bytes;
        }
        std::vector<std::uint8_t> bytes;
        append(bytes, 0x4b4c4a56, 4); // VJLK
        append(bytes, 2, 4);
        bytes.insert(bytes.end(), package.digest.begin(), package.digest.end());
        append(bytes, functions.size(), 4);
        for (std::size_t symbol = 0; symbol < functions.size(); ++symbol) append(bytes, symbol, 8);
        // Linked metadata needs only stable body identities and direct-call
        // relocation facts. Do not force every function plan or call-site
        // object into existence merely to serialize those facts. This keeps
        // package publication independent from frame/operation hydration;
        // runtime call-site objects remain demand-driven at the execution
        // boundary.
        const auto source = component.source();
        if (!source) {
            error = "linked artifact has no authenticated checked source";
            return std::nullopt;
        }
        const auto signatures = source->function_signature_indices();
        if (signatures.size() != functions.size()) {
            error = "linked artifact function signatures differ from its body table";
            return std::nullopt;
        }
        std::size_t direct_count = 0;
        for (std::uint32_t caller = 0; caller < source->functions().size(); ++caller)
            for (const auto& instruction : source->functions()[caller].instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT) ++direct_count;
        if (direct_count > UINT32_MAX) {
            error = "linked artifact direct relocation table exceeds ABI limits";
            return std::nullopt;
        }
        append(bytes, direct_count, 4);
        for (std::uint32_t caller = 0; caller < source->functions().size(); ++caller) {
            const auto& body = source->functions()[caller];
            for (std::uint32_t instruction_index = 0;
                 instruction_index < body.instructions.size(); ++instruction_index) {
                const auto& instruction = body.instructions[instruction_index];
                if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                if (instruction.target_function >= functions.size() ||
                    instruction.target_function >= source->functions().size() ||
                    !signatures[instruction.target_function]) {
                    error = "linked artifact direct relocation points outside its body owner table";
                    return std::nullopt;
                }
                const auto target_body = component.executable_body(instruction.target_function);
                if (!target_body) {
                    error = "linked artifact direct relocation has no authenticated target body";
                    return std::nullopt;
                }
                append(bytes, caller, 8);
                append(bytes, instruction.target_function, 8);
                append(bytes, instruction_index, 4);
                append(bytes, signatures[instruction.target_function], 4);
                append(bytes, instruction.call_argument_count, 4);
                append(bytes, target_body->descriptor.asynchronous ? 1 : 0, 1);
                append(bytes, 0, 3);
            }
        }
        return bytes;
    }

    static std::optional<std::shared_ptr<const CheckedLinkedProgramMetadata>> decode(
        std::span<const std::uint8_t> bytes, std::string& error,
        std::optional<CheckedPackageId> expected_package = std::nullopt) {
        error.clear();
        if (bytes.size() < 48 || read(bytes, 0, 4) != 0x4b4c4a56 ||
            (read(bytes, 4, 4) != 1 && read(bytes, 4, 4) != 2 && read(bytes, 4, 4) != 3)) {
            error = "linked artifact metadata header is invalid";
            return std::nullopt;
        }
        CheckedPackageId package;
        std::copy_n(bytes.begin() + 8, package.digest.size(), package.digest.begin());
        if (expected_package && !(*expected_package == package)) {
            error = "linked artifact package identity differs from its stable sections";
            return std::nullopt;
        }
        std::size_t offset = 40;
        const auto require = [&](std::size_t count) { return count <= bytes.size() - offset; };
        if (!require(4)) { error = "linked artifact function count is truncated"; return std::nullopt; }
        const auto version = read(bytes, 4, 4);
        if (version == 3) {
            std::size_t cursor = 40;
            if (bytes.size() < cursor + 8) { error = "linked multi-package metadata is truncated"; return std::nullopt; }
            const auto package_count = read(bytes, cursor, 4); cursor += 4;
            cursor += 4;
            if (!package_count || package_count > 1024 || bytes.size() < cursor + package_count * 32 + 8) {
                error = "linked multi-package owner table is invalid"; return std::nullopt;
            }
            std::vector<CheckedPackageId> packages(package_count);
            for (auto& id : packages) { std::copy_n(bytes.begin() + cursor, id.digest.size(), id.digest.begin()); cursor += 32; }
            if (!(packages.front() == package)) {
                error = "linked multi-package primary identity differs from its stable header";
                return std::nullopt;
            }
            const auto primary_count = static_cast<std::uint32_t>(read(bytes, cursor, 4)); cursor += 4;
            const auto body_count = read(bytes, cursor, 4); cursor += 4;
            if (body_count > 65536 || bytes.size() < cursor + body_count * 12 + 4) { error = "linked multi-package body table is invalid"; return std::nullopt; }
            auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
            for (const auto& id : packages) if (!metadata->add_package(id, error)) return std::nullopt;
            for (std::uint64_t i = 0; i < body_count; ++i) {
                const auto package_index = read(bytes, cursor, 4); cursor += 4;
                const auto symbol = read(bytes, cursor, 8); cursor += 8;
                if (package_index >= packages.size() || !metadata->add_body({packages[package_index], symbol}, error)) return std::nullopt;
            }
            const auto relocation_count = read(bytes, cursor, 4); cursor += 4;
            constexpr std::size_t relocation_width = 40;
            if (relocation_count > 4 * 1024 * 1024 || relocation_count > (bytes.size() - cursor) / relocation_width) { error = "linked multi-package relocation table is invalid"; return std::nullopt; }
            for (std::uint64_t i = 0; i < relocation_count; ++i) {
                const auto caller_package = read(bytes, cursor, 4); cursor += 4; const auto caller_symbol = read(bytes, cursor, 8); cursor += 8;
                const auto target_package = read(bytes, cursor, 4); cursor += 4; const auto target_symbol = read(bytes, cursor, 8); cursor += 8;
                const auto instruction = static_cast<std::uint32_t>(read(bytes, cursor, 4)); cursor += 4;
                const auto signature = static_cast<std::uint32_t>(read(bytes, cursor, 4)); cursor += 4;
                const auto arguments = static_cast<std::uint32_t>(read(bytes, cursor, 4)); cursor += 4;
                const bool asynchronous = read(bytes, cursor, 1) != 0; cursor += 4;
                if (caller_package >= packages.size() || target_package >= packages.size() ||
                    !metadata->add_relocation({{packages[caller_package], caller_symbol}, {packages[target_package], target_symbol}, instruction, signature, arguments, asynchronous}, error)) return std::nullopt;
            }
            if (cursor != bytes.size()) { error = "linked multi-package metadata has trailing bytes"; return std::nullopt; }
            metadata->set_primary_package(packages.front(), primary_count);
            return metadata;
        }
        const auto functions = read(bytes, offset, 4); offset += 4;
        if (!functions || functions > 65536 || !require(functions * 8 + 4)) {
            error = "linked artifact function owner table is invalid"; return std::nullopt;
        }
        auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
        if (!metadata->add_package(package, error)) return std::nullopt;
        for (std::uint64_t i = 0; i < functions; ++i) {
            const auto symbol = read(bytes, offset, 8); offset += 8;
            if (!metadata->add_body(CheckedFunctionId{package, symbol}, error)) return std::nullopt;
        }
        const auto relocations = read(bytes, offset, 4); offset += 4;
        const std::size_t relocation_width = version >= 2 ? 32 : 28;
        if (relocations > 4 * 1024 * 1024 || relocations > (bytes.size() - offset) / relocation_width) {
            error = "linked artifact relocation table is invalid"; return std::nullopt;
        }
        for (std::uint64_t i = 0; i < relocations; ++i) {
            const auto caller = read(bytes, offset, 8); offset += 8;
            const auto target = read(bytes, offset, 8); offset += 8;
            const auto instruction = version >= 2 ? static_cast<std::uint32_t>(read(bytes, offset, 4)) : 0;
            if (version >= 2) offset += 4;
            const auto signature = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const auto arguments = static_cast<std::uint32_t>(read(bytes, offset, 4)); offset += 4;
            const bool asynchronous = read(bytes, offset, 1) != 0; offset += 4;
            if (!metadata->add_relocation({{package, caller}, {package, target}, instruction, signature, arguments, asynchronous}, error))
                return std::nullopt;
        }
        if (offset != bytes.size()) { error = "linked artifact metadata has trailing bytes"; return std::nullopt; }
        return metadata;
    }
};

} // namespace vj::engine::cpp
