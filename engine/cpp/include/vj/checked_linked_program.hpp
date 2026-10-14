#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <optional>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vj::engine::cpp {

// Stable identities cross the package boundary. Local function/type words from
// one artifact must never be used as identities in another artifact.
struct CheckedPackageId final {
    std::array<std::uint8_t, 32> digest{};
    friend bool operator==(const CheckedPackageId&, const CheckedPackageId&) = default;
};

struct CheckedPackageIdHash final {
    std::size_t operator()(const CheckedPackageId& id) const noexcept {
        std::size_t value = 1469598103934665603ull;
        for (const auto byte : id.digest) value = (value ^ byte) * 1099511628211ull;
        return value;
    }
};

struct CheckedFunctionId final {
    CheckedPackageId package;
    std::uint64_t symbol = 0;
    friend bool operator==(const CheckedFunctionId&, const CheckedFunctionId&) = default;
};

struct CheckedFunctionIdHash final {
    std::size_t operator()(const CheckedFunctionId& id) const noexcept {
        const auto package = CheckedPackageIdHash{}(id.package);
        return package ^ (static_cast<std::size_t>(id.symbol) +
            0x9e3779b97f4a7c15ull + (package << 6) + (package >> 2));
    }
};

struct CheckedRelocationKey final {
    CheckedFunctionId caller;
    std::uint32_t instruction = 0;
    friend bool operator==(const CheckedRelocationKey&, const CheckedRelocationKey&) = default;
};

struct CheckedRelocationKeyHash final {
    std::size_t operator()(const CheckedRelocationKey& key) const noexcept {
        const auto caller = CheckedFunctionIdHash{}(key.caller);
        return caller ^ (static_cast<std::size_t>(key.instruction) +
            0x9e3779b97f4a7c15ull + (caller << 6) + (caller >> 2));
    }
};

struct CheckedTypeId final {
    CheckedPackageId package;
    std::uint64_t local = 0;
    friend bool operator==(const CheckedTypeId&, const CheckedTypeId&) = default;
};

struct CheckedTypeIdHash final {
    std::size_t operator()(const CheckedTypeId& id) const noexcept {
        const auto package = CheckedPackageIdHash{}(id.package);
        return package ^ (static_cast<std::size_t>(id.local) +
            0x9e3779b97f4a7c15ull + (package << 6) + (package >> 2));
    }
};

struct CheckedFunctionRelocation final {
    CheckedFunctionId caller;
    CheckedFunctionId target;
    std::uint32_t caller_instruction = 0;
    std::uint32_t signature_word = 0;
    std::uint32_t argument_count = 0;
    bool asynchronous = false;
};

// Publication-time identity metadata. This is deliberately independent of
// CheckedComponentProgram: it can be authenticated and validated before any
// runtime frame or source owner is constructed.
class CheckedLinkedProgramMetadata final {
    std::unordered_set<CheckedPackageId, CheckedPackageIdHash> packages_;
    std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> bodies_;
    std::unordered_set<CheckedRelocationKey, CheckedRelocationKeyHash> relocation_keys_;
    std::unordered_map<CheckedRelocationKey, CheckedFunctionId, CheckedRelocationKeyHash> relocation_targets_;
    std::vector<CheckedFunctionRelocation> relocations_;
    std::optional<CheckedPackageId> primary_package_;
    std::uint32_t primary_function_count_ = 0;
public:
    bool add_package(const CheckedPackageId& id, std::string& error) {
        error.clear();
        if (!packages_.insert(id).second) {
            error = "linked package identity is duplicated";
            return false;
        }
        return true;
    }

    bool add_body(const CheckedFunctionId& id, std::string& error) {
        error.clear();
        if (!packages_.contains(id.package)) {
            error = "linked function body has no authenticated package owner";
            return false;
        }
        if (!bodies_.insert(id).second) {
            error = "linked function body identity is duplicated";
            return false;
        }
        return true;
    }

    bool add_relocation(const CheckedFunctionRelocation& relocation, std::string& error) {
        error.clear();
        if (!bodies_.contains(relocation.caller)) {
            error = "call relocation caller has no body owner";
            return false;
        }
        if (!bodies_.contains(relocation.target)) {
            error = "call relocation target has no body owner";
            return false;
        }
        if (relocation.signature_word == 0 ||
            relocation.argument_count > (1u << 20)) {
            error = "call relocation shape is invalid";
            return false;
        }
        const CheckedRelocationKey key{relocation.caller, relocation.caller_instruction};
        if (!relocation_keys_.emplace(key).second) {
            error = "call relocation identity is duplicated";
            return false;
        }
        relocation_targets_.emplace(key, relocation.target);
        relocations_.push_back(relocation);
        return true;
    }

    bool contains_package(const CheckedPackageId& id) const noexcept { return packages_.contains(id); }
    bool contains_body(const CheckedFunctionId& id) const noexcept { return bodies_.contains(id); }
    std::optional<CheckedPackageId> single_package() const noexcept {
        return packages_.size() == 1 ? std::optional<CheckedPackageId>(*packages_.begin()) : std::nullopt;
    }
    const auto& packages() const noexcept { return packages_; }
    const auto& bodies() const noexcept { return bodies_; }
    const auto& relocations() const noexcept { return relocations_; }
    const CheckedFunctionId* relocation_target(const CheckedFunctionId& caller,
        std::uint32_t instruction) const noexcept {
        const auto found = relocation_targets_.find(CheckedRelocationKey{caller, instruction});
        return found == relocation_targets_.end() ? nullptr : &found->second;
    }
    void set_primary_package(const CheckedPackageId& id, std::uint32_t function_count) noexcept {
        primary_package_ = id; primary_function_count_ = function_count;
    }
    std::optional<CheckedPackageId> primary_package() const noexcept { return primary_package_; }
    std::uint32_t primary_function_count() const noexcept { return primary_function_count_; }
};

// Authenticated closure owner for multiple package metadata sections. This
// layer deliberately owns identities only; execution bodies are attached by
// the later linked-table builder after type/function relocation succeeds.
class CheckedLinkedProgram final {
    std::shared_ptr<const CheckedLinkedProgramMetadata> metadata_owner_;
    std::unordered_set<CheckedPackageId, CheckedPackageIdHash> packages_;
    std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> bodies_;
    std::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> function_indices_;
    std::unordered_map<CheckedRelocationKey, CheckedFunctionId, CheckedRelocationKeyHash> relocation_targets_;
    std::vector<CheckedFunctionRelocation> relocations_;
    std::unordered_map<std::uint32_t, CheckedFunctionId> index_identities_;
    bool frozen_ = false;
public:
    // Artifact metadata has already been authenticated and structurally
    // validated by the decoder.  Keep that immutable publication object as
    // the runtime owner instead of copying all package/body/relocation sets
    // during every process start.
    static std::shared_ptr<CheckedLinkedProgram> from_authenticated_metadata(
        std::shared_ptr<const CheckedLinkedProgramMetadata> metadata, std::string& error) {
        error.clear();
        if (!metadata || metadata->packages().empty() || metadata->bodies().empty()) {
            error = "linked package metadata is empty";
            return {};
        }
        auto result = std::shared_ptr<CheckedLinkedProgram>(new CheckedLinkedProgram());
        result->metadata_owner_ = std::move(metadata);
        return result;
    }

    bool add_metadata(const CheckedLinkedProgramMetadata& metadata, std::string& error) {
        error.clear();
        if (frozen_ || metadata_owner_) { error = "linked package closure is already frozen"; return false; }
        auto packages = packages_;
        auto bodies = bodies_;
        auto function_indices = function_indices_;
        auto relocation_targets = relocation_targets_;
        auto relocations = relocations_;
        for (const auto& package : metadata.packages()) {
            if (!packages.insert(package).second) {
                error = "linked package closure contains a duplicate package identity";
                return false;
            }
        }
        for (const auto& body : metadata.bodies()) {
            if (!bodies.insert(body).second) {
                error = "linked package closure contains a duplicate function identity";
                return false;
            }
        }
        for (const auto& relocation : metadata.relocations()) {
            if (!bodies.contains(relocation.caller) || !bodies.contains(relocation.target)) {
                error = "linked package closure relocation has no body owner";
                return false;
            }
            for (const auto& existing : relocations)
                if (existing.caller == relocation.caller &&
                    existing.caller_instruction == relocation.caller_instruction) {
                    error = "linked package closure relocation identity is duplicated";
                    return false;
                }
            relocation_targets.emplace(CheckedRelocationKey{
                relocation.caller, relocation.caller_instruction}, relocation.target);
            relocations.push_back(relocation);
        }
        packages_.swap(packages);
        bodies_.swap(bodies);
        function_indices_.swap(function_indices);
        relocation_targets_.swap(relocation_targets);
        relocations_.swap(relocations);
        return true;
    }
    bool bind_function_index(const CheckedFunctionId& id, std::uint32_t index,
        std::string& error) {
        error.clear();
        if (frozen_) { error = "linked package closure is already frozen"; return false; }
        if (!contains(id)) { error = "linked function index has no body owner"; return false; }
        if (const auto found = function_indices_.find(id); found != function_indices_.end()) {
            error = found->second == index ? "linked function index is duplicated" :
                "linked function identity maps to conflicting indices";
            return false;
        }
        // Keep the reverse index as the authority for index uniqueness.  The
        // previous implementation scanned every bound function on each bind,
        // turning artifact hydration into quadratic work.  Mature runtimes
        // publish an immutable identity-to-slot table and validate both
        // directions with O(1) lookups.
        if (const auto existing = index_identities_.find(index);
            existing != index_identities_.end()) {
            error = "linked function index is assigned to multiple identities";
            return false;
        }
        function_indices_.emplace(id, index);
        index_identities_.emplace(index, id);
        return true;
    }
    bool freeze(std::string& error) {
        error.clear();
        const auto package_count = metadata_owner_ ? metadata_owner_->packages().size() : packages_.size();
        const auto body_count = metadata_owner_ ? metadata_owner_->bodies().size() : bodies_.size();
        if (package_count == 0 || body_count == 0) {
            error = "linked package closure has no executable body owner";
            return false;
        }
        if (function_indices_.size() != body_count) {
            error = "linked package closure has unbound executable body indices";
            return false;
        }
        frozen_ = true;
        return true;
    }
    bool frozen() const noexcept { return frozen_; }
    bool contains(const CheckedFunctionId& id) const noexcept {
        return metadata_owner_ ? metadata_owner_->contains_body(id) : bodies_.contains(id);
    }
    std::optional<CheckedPackageId> single_package() const noexcept {
        if (metadata_owner_) return metadata_owner_->single_package();
        return packages_.size() == 1 ? std::optional<CheckedPackageId>(*packages_.begin()) : std::nullopt;
    }
    std::optional<std::uint32_t> function_index(const CheckedFunctionId& id) const noexcept {
        const auto found = function_indices_.find(id);
        return found == function_indices_.end() ? std::nullopt : std::optional<std::uint32_t>(found->second);
    }
    std::optional<CheckedFunctionId> function_identity(std::uint32_t index) const noexcept {
        const auto found = index_identities_.find(index);
        return found == index_identities_.end() ? std::nullopt : std::optional<CheckedFunctionId>(found->second);
    }
    // Validate a published call-site relocation against the immutable closure
    // contract. Local calls may have no relocation record; imported calls must
    // have exactly one record with the same caller, instruction, and target.
    bool validate_call(const CheckedFunctionId& caller, std::uint32_t instruction,
        const CheckedFunctionId& target, std::string& error) const {
        error.clear();
        if (metadata_owner_) {
            if (const auto* expected = metadata_owner_->relocation_target(caller, instruction)) {
                if (*expected != target) {
                    error = "linked call relocation target differs from its authenticated closure target";
                    return false;
                }
                return true;
            }
            if (caller.package == target.package) return true;
            error = "cross-package call has no authenticated closure relocation";
            return false;
        }
        if (const auto found = relocation_targets_.find(
                CheckedRelocationKey{caller, instruction}); found != relocation_targets_.end()) {
            if (found->second != target) {
                error = "linked call relocation target differs from its authenticated closure target";
                return false;
            }
            return true;
        }
        if (caller.package == target.package) return true;
        error = "cross-package call has no authenticated closure relocation";
        return false;
    }
    const auto& packages() const noexcept {
        return metadata_owner_ ? metadata_owner_->packages() : packages_;
    }
    const auto& bodies() const noexcept {
        return metadata_owner_ ? metadata_owner_->bodies() : bodies_;
    }
    const auto& relocations() const noexcept {
        return metadata_owner_ ? metadata_owner_->relocations() : relocations_;
    }
};

} // namespace vj::engine::cpp
