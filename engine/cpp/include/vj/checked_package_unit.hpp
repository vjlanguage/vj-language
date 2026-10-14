#ifndef VJ_CHECKED_PACKAGE_UNIT_HPP
#define VJ_CHECKED_PACKAGE_UNIT_HPP

#include "vj/checked_source_program.hpp"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace vj::engine::cpp {

// An admitted package remains the owner of its type graph, layouts, globals,
// literals, and executable bodies.  A closure may reference this owner, but
// must never concatenate or mutate its tables.
class CheckedPackageUnit final {
    CheckedPackageId identity_{};
    std::shared_ptr<const CheckedSourceProgram> program_;
    std::uint32_t function_base_ = 0;
    std::uint32_t function_count_ = 0;
    bool linked_view_ = false;

    CheckedPackageUnit(CheckedPackageId identity,
        std::shared_ptr<const CheckedSourceProgram> program,
        std::uint32_t function_base, std::uint32_t function_count, bool linked_view)
        : identity_(identity), program_(std::move(program)),
          function_base_(function_base), function_count_(function_count), linked_view_(linked_view) {}

public:
    static std::shared_ptr<const CheckedPackageUnit> create(
        CheckedPackageId identity,
        std::shared_ptr<const CheckedSourceProgram> program,
        std::string& error) {
        error.clear();
        if (!program || !program->body_owner_complete()) {
            error = "package unit requires a complete immutable body owner";
            return {};
        }
        if (program->functions().empty() || program->functions().size() > UINT32_MAX) {
            error = "package unit requires a bounded function table";
            return {};
        }
        const auto function_count = static_cast<std::uint32_t>(program->functions().size());
        return std::shared_ptr<const CheckedPackageUnit>(
            new CheckedPackageUnit(identity, std::move(program), 0, function_count, false));
    }

    // A linked artifact already contains one authenticated flattened program.
    // Build a package view over its contiguous owner range instead of
    // deserializing and re-admitting a second copy of every package body.
    static std::shared_ptr<const CheckedPackageUnit> create_view(
        CheckedPackageId identity,
        std::shared_ptr<const CheckedSourceProgram> program,
        std::uint32_t function_base, std::uint32_t function_count,
        std::string& error) {
        error.clear();
        if (!program || !program->body_owner_complete() ||
            function_base > program->functions().size() ||
            function_count > program->functions().size() - function_base) {
            error = "package view requires a complete authenticated body owner";
            return {};
        }
        return std::shared_ptr<const CheckedPackageUnit>(
            new CheckedPackageUnit(identity, std::move(program), function_base, function_count, true));
    }

    [[nodiscard]] const CheckedPackageId& identity() const noexcept { return identity_; }
    [[nodiscard]] const std::shared_ptr<const CheckedSourceProgram>& program() const noexcept {
        return program_;
    }
    [[nodiscard]] std::size_t function_count() const noexcept {
        return function_count_;
    }
    [[nodiscard]] std::uint32_t function_base() const noexcept { return function_base_; }
    [[nodiscard]] bool linked_view() const noexcept { return linked_view_; }
    [[nodiscard]] bool contains_symbol(std::uint64_t symbol) const noexcept {
        return symbol < function_count_;
    }
    [[nodiscard]] std::optional<std::uint32_t> signature_word(std::uint64_t symbol) const noexcept {
        if (!contains_symbol(symbol)) return std::nullopt;
        const auto& signatures = program_->owned_tables().function_signatures_;
        const auto index = static_cast<std::size_t>(function_base_) + static_cast<std::size_t>(symbol);
        if (index >= signatures.size()) return std::nullopt;
        return signatures[index];
    }
    [[nodiscard]] std::optional<bool> asynchronous(std::uint64_t symbol) const noexcept {
        if (!contains_symbol(symbol)) return std::nullopt;
        return program_->functions()[static_cast<std::size_t>(function_base_) + static_cast<std::size_t>(symbol)]
            .descriptor.asynchronous != 0;
    }
};

struct CheckedResolvedFunction final {
    std::shared_ptr<const CheckedPackageUnit> unit;
    std::uint32_t local_symbol = 0;
};

struct CheckedResolvedCall final {
    CheckedResolvedFunction target;
    std::uint32_t argument_count = 0;
    std::uint32_t signature_word = 0;
    bool asynchronous = false;
};

// Authenticated closure resolver.  It is deliberately identity-based: no
// process-global function slot is created and no package table is copied.
class CheckedPackageClosure final {
    std::unordered_map<CheckedPackageId, std::shared_ptr<const CheckedPackageUnit>,
        CheckedPackageIdHash> units_;
    std::unordered_map<CheckedFunctionId, CheckedResolvedFunction, CheckedFunctionIdHash> functions_;
    std::unordered_map<CheckedRelocationKey, CheckedResolvedCall, CheckedRelocationKeyHash> calls_;
    CheckedFunctionId entry_{};

public:
    static std::shared_ptr<const CheckedPackageClosure> create(
        std::span<const std::shared_ptr<const CheckedPackageUnit>> units,
        const CheckedLinkedProgramMetadata& metadata,
        CheckedFunctionId entry,
        std::string& error) {
        error.clear();
        if (units.empty() || metadata.packages().size() != units.size()) {
            error = "package closure units and metadata have different sizes";
            return {};
        }
        auto result = std::shared_ptr<CheckedPackageClosure>(new CheckedPackageClosure());
        for (const auto& unit : units) {
            if (!unit || !metadata.contains_package(unit->identity()) ||
                !result->units_.emplace(unit->identity(), unit).second) {
                error = "package closure contains a missing or duplicate package unit";
                return {};
            }
            for (std::uint64_t symbol = 0; symbol < unit->function_count(); ++symbol) {
                const CheckedFunctionId id{unit->identity(), symbol};
                if (!metadata.contains_body(id) ||
                    !result->functions_.emplace(id, CheckedResolvedFunction{unit,
                        static_cast<std::uint32_t>(symbol)}).second) {
                    error = "package closure contains an unauthenticated or duplicate body";
                    return {};
                }
            }
        }
        if (!result->units_.contains(entry.package) || !result->functions_.contains(entry)) {
            error = "package closure entry has no authenticated body owner";
            return {};
        }
        for (const auto& relocation : metadata.relocations()) {
            const auto caller = result->functions_.find(relocation.caller);
            const auto target = result->functions_.find(relocation.target);
            if (caller == result->functions_.end() || target == result->functions_.end()) {
                error = "package closure relocation has no authenticated body owner";
                return {};
            }
            const auto signature = target->second.unit->signature_word(target->second.local_symbol);
            if (!signature || (!target->second.unit->linked_view() && *signature != relocation.signature_word)) {
                error = "package closure relocation signature differs from its target unit";
                return {};
            }
            const auto asynchronous = target->second.unit->asynchronous(target->second.local_symbol);
            if (!asynchronous || *asynchronous != relocation.asynchronous) {
                error = "package closure relocation differs from its target asynchronous contract";
                return {};
            }
            const CheckedRelocationKey key{relocation.caller, relocation.caller_instruction};
            if (!result->calls_.emplace(key, CheckedResolvedCall{target->second,
                    relocation.argument_count, relocation.signature_word,
                    relocation.asynchronous}).second) {
                error = "package closure contains a duplicate call relocation";
                return {};
            }
        }
        result->entry_ = entry;
        return std::shared_ptr<const CheckedPackageClosure>(std::move(result));
    }

    [[nodiscard]] const CheckedFunctionId& entry() const noexcept { return entry_; }
    [[nodiscard]] std::optional<CheckedResolvedFunction> resolve(
        const CheckedFunctionId& id) const {
        const auto found = functions_.find(id);
        return found == functions_.end() ? std::nullopt : std::optional(found->second);
    }
    [[nodiscard]] std::optional<CheckedResolvedCall> resolve_call(
        const CheckedFunctionId& caller, std::uint32_t instruction) const {
        const auto found = calls_.find(CheckedRelocationKey{caller, instruction});
        return found == calls_.end() ? std::nullopt : std::optional(found->second);
    }
    [[nodiscard]] const auto& units() const noexcept { return units_; }
};

} // namespace vj::engine::cpp

#endif
