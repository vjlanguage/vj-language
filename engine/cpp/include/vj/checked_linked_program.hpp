#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <memory_resource>
#include <charconv>
#include <iterator>
#include <limits>
#include <span>
#include <initializer_list>
#include <optional>
#include <memory>
#include "vj/component_candidate_allocator.hpp"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <type_traits>
#include <map>
#include <algorithm>

namespace vj::engine::cpp {

class CheckedModuleInitializationBinding;
class CheckedStorageUnit;
class CheckedSourceProgram;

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

// Physical module identity is separate from its namespace and content generation.
// All construction units for one module must agree on this immutable witness.
struct CheckedModuleOwner final {
    CheckedPackageId package;
    std::array<std::uint8_t, 32> identity{};
    std::array<std::uint8_t, 32> generation{};
    bool valid() const noexcept {
        const auto nonzero=[](const auto& bytes) {
            return std::any_of(bytes.begin(),bytes.end(),[](auto byte) { return byte!=0; });
        };
        return nonzero(package.digest) && nonzero(identity) && nonzero(generation);
    }
    friend bool operator==(const CheckedModuleOwner&, const CheckedModuleOwner&) = default;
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

enum class CheckedFunctionReferenceKind : std::uint8_t { DirectCall, FunctionValue };

struct CheckedFunctionRelocation final {
    CheckedFunctionId caller;
    CheckedFunctionId target;
    std::uint32_t caller_instruction = 0;
    std::uint32_t signature_word = 0;
    std::uint32_t argument_count = 0;
    bool asynchronous = false;
    CheckedFunctionReferenceKind kind = CheckedFunctionReferenceKind::DirectCall;
};

struct CheckedFunctionExport final {
    std::pmr::string module_context;
    std::pmr::string link_name;
    std::uint32_t overload = 0;
    CheckedFunctionId target;

    CheckedFunctionExport() = default;
    CheckedFunctionExport(std::string_view module, std::string_view name,
        std::uint32_t overload_index, CheckedFunctionId function,
        std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : module_context(module, std::pmr::polymorphic_allocator<char>{resource}),
          link_name(name, std::pmr::polymorphic_allocator<char>{resource}),
          overload(overload_index), target(function) {}
};

// Publication-time identity metadata. This is deliberately independent of
// CheckedComponentProgram: it can be authenticated and validated before any
// runtime frame or source owner is constructed.
class CheckedLinkedProgramMetadata final {
    friend class CheckedStorageUnit;
    friend class CheckedSourceProgram;
    friend class CheckedLinkedProgramCodec;
    // Keep the resource owner before PMR containers so those containers are
    // destroyed first. Candidate metadata may outlive the derivation call.
    std::shared_ptr<ComponentCandidateMemory> memory_owner_;
    std::pmr::memory_resource* resource_ = std::pmr::get_default_resource();
    std::shared_ptr<const CheckedModuleInitializationBinding> module_initialization_;
    std::pmr::unordered_set<CheckedPackageId, CheckedPackageIdHash> packages_;
    std::pmr::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> bodies_;
    std::pmr::vector<CheckedFunctionId> body_order_;
    std::pmr::unordered_map<CheckedRelocationKey, std::pair<CheckedFunctionId, CheckedFunctionReferenceKind>, CheckedRelocationKeyHash> relocation_targets_;
    std::pmr::vector<CheckedFunctionRelocation> relocations_;
    std::optional<CheckedPackageId> primary_package_;
    std::uint32_t primary_function_count_ = 0;
    std::pmr::vector<CheckedFunctionExport> exports_;
    std::pmr::unordered_map<std::pmr::string, CheckedFunctionId> export_targets_;
    std::pmr::vector<CheckedModuleOwner> module_owners_;
    std::pmr::map<std::array<std::uint8_t,32>,std::size_t> module_indices_;
    static void append_decimal(std::pmr::string& output, std::size_t value) {
        char digits[std::numeric_limits<std::size_t>::digits10 + 2];
        const auto converted = std::to_chars(std::begin(digits), std::end(digits), value);
        output.append(digits, converted.ptr);
    }
    static std::pmr::string export_key(std::string_view module, std::string_view name,
        std::uint32_t overload, std::pmr::memory_resource* resource) {
        std::pmr::string result{resource};
        result.reserve(module.size() + name.size() + 32);
        append_decimal(result, module.size()); result.push_back(':'); result.append(module);
        append_decimal(result, name.size()); result.push_back(':'); result.append(name);
        result.push_back(':'); append_decimal(result, overload);
        return result;
    }
    bool validate_export(const CheckedFunctionExport& item, std::string& error) const {
        if (item.module_context.size() != 64 || item.link_name.empty() || item.link_name.size() > 65536 ||
            !bodies_.contains(item.target)) {
            error = "dependency export has an invalid module, declaration or body owner"; return false;
        }
        for (const auto byte : item.module_context)
            if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f'))) {
                error = "dependency export source identity is malformed"; return false;
            }
        return true;
    }
public:
    CheckedLinkedProgramMetadata() : CheckedLinkedProgramMetadata(std::shared_ptr<ComponentCandidateMemory>{}) {}
    explicit CheckedLinkedProgramMetadata(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_owner_(std::move(memory)),
          resource_(memory_owner_ ? static_cast<std::pmr::memory_resource*>(memory_owner_.get())
                                  : std::pmr::get_default_resource()),
          packages_(resource_), bodies_(resource_), body_order_(resource_),
          relocation_targets_(resource_), relocations_(resource_), exports_(resource_),
          export_targets_(resource_), module_owners_(resource_), module_indices_(resource_) {}
    CheckedLinkedProgramMetadata(const CheckedLinkedProgramMetadata& other)
        : CheckedLinkedProgramMetadata(other.memory_owner_) {
        module_initialization_ = other.module_initialization_;
        packages_.insert(other.packages_.begin(), other.packages_.end());
        bodies_.insert(other.bodies_.begin(), other.bodies_.end());
        body_order_.insert(body_order_.end(), other.body_order_.begin(), other.body_order_.end());
        relocation_targets_.insert(other.relocation_targets_.begin(), other.relocation_targets_.end());
        relocations_.insert(relocations_.end(), other.relocations_.begin(), other.relocations_.end());
        primary_package_ = other.primary_package_;
        primary_function_count_ = other.primary_function_count_;
        exports_.reserve(other.exports_.size());
        for (const auto& item : other.exports_)
            exports_.emplace_back(item.module_context, item.link_name, item.overload, item.target, resource_);
        for (const auto& [key, target] : other.export_targets_)
            export_targets_.emplace(std::pmr::string{key, resource_}, target);
        module_owners_.insert(module_owners_.end(), other.module_owners_.begin(), other.module_owners_.end());
        module_indices_.insert(other.module_indices_.begin(), other.module_indices_.end());
    }
    [[nodiscard]] const std::shared_ptr<ComponentCandidateMemory>& candidate_memory_owner() const noexcept {
        return memory_owner_;
    }
    const auto& module_initialization() const noexcept { return module_initialization_; }
    bool add_module_owner(const CheckedModuleOwner& owner, std::string& error) {
        error.clear();
        if (!owner.valid() || !packages_.contains(owner.package)) {
            error="linked module generation has no valid package owner";return false;
        }
        const auto found=module_indices_.find(owner.identity);
        if (found!=module_indices_.end()) {
            if (module_owners_[found->second]==owner) return true;
            error="linked closure has conflicting module generations";return false;
        }
        if (module_owners_.size()>=1024) {
            error="linked module generation catalog exceeds limits";return false;
        }
        if (module_owners_.size()==module_owners_.capacity())
            module_owners_.reserve(module_owners_.capacity()?module_owners_.capacity()*2:1);
        static_assert(std::is_nothrow_copy_constructible_v<CheckedModuleOwner>);
        module_indices_.emplace(owner.identity,module_owners_.size());
        module_owners_.push_back(owner);
        return true;
    }
    const auto& module_owners() const noexcept { return module_owners_; }
    const CheckedModuleOwner* module_owner(const std::array<std::uint8_t,32>& identity) const noexcept {
        const auto found=module_indices_.find(identity);
        return found==module_indices_.end()?nullptr:&module_owners_[found->second];
    }
    bool add_export(const CheckedFunctionExport& item, std::string& error) {
        if (!validate_export(item, error)) return false;
        const auto key = export_key(item.module_context, item.link_name, item.overload, resource_);
        if (export_targets_.contains(key)) { error = "dependency export identity is duplicated"; return false; }
        // All allocations precede the visible map/vector pair publication.
        if (exports_.size() == exports_.capacity()) {
            const auto capacity = exports_.capacity();
            if (capacity == exports_.max_size()) { error = "dependency export catalog exceeds limits"; return false; }
            exports_.reserve(capacity ? (capacity > exports_.max_size()/2 ? exports_.max_size() : capacity*2) : 1);
        }
        CheckedFunctionExport row{item.module_context, item.link_name, item.overload, item.target, resource_};
        export_targets_.emplace(key, item.target);
        exports_.push_back(std::move(row));
        error.clear(); return true;
    }
    // Merge an already admitted closure projection. Repeated paths may expose
    // the same export while composing overlapping dependency owners; only an
    // identical target is idempotent. Serialized or unit-local declarations
    // still use add_export(), which rejects every duplicate entry.
    bool merge_export(const CheckedFunctionExport& item, std::string& error) {
        if (!validate_export(item, error)) return false;
        const auto key = export_key(item.module_context, item.link_name, item.overload, resource_);
        const auto found = export_targets_.find(key);
        if (found == export_targets_.end()) return add_export(item, error);
        if (found->second != item.target) {
            error = "dependency export identity has conflicting targets";
            return false;
        }
        error.clear();
        return true;
    }
    const auto& exports() const noexcept { return exports_; }
    std::optional<CheckedFunctionId> find_export(std::string_view module, std::string_view name,
                                               std::uint32_t overload) const {
        // Runtime lookup scratch is not candidate-owned retained state. Keep it
        // off the generation budget so an exhausted build budget cannot make
        // an already published generation fail normal export lookup.
        const auto found = export_targets_.find(export_key(
            module, name, overload, std::pmr::get_default_resource()));
        return found == export_targets_.end() ? std::nullopt : std::optional{found->second};
    }
    bool add_package(const CheckedPackageId& id, std::string& error) {
        error.clear();
        if (!packages_.insert(id).second) {
            error = "linked package identity is duplicated";
            return false;
        }
        return true;
    }

    bool add_body(const CheckedFunctionId& id, std::string& error,
        std::string_view duplicate_error = "linked function body identity is duplicated") {
        error.clear();
        if (!packages_.contains(id.package)) {
            error = "linked function body has no authenticated package owner";
            return false;
        }
        const auto inserted = bodies_.insert(id);
        if (!inserted.second) {
            error = duplicate_error;
            return false;
        }
        try { body_order_.push_back(id); }
        catch (...) { bodies_.erase(inserted.first); throw; }
        return true;
    }

    // A table linker may place bodies differently from its input catalog.
    // Publish the exact resulting slot order atomically, with no new IDs.
    bool replace_body_order_view(std::span<const CheckedFunctionId> order, std::string& error) {
        error.clear();
        if (order.size() != bodies_.size()) {
            error = "linked binding rows do not cover the body set"; return false;
        }
        std::pmr::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> seen{resource_};
        seen.reserve(order.size());
        for (const auto& id : order)
            if (!bodies_.contains(id) || !seen.insert(id).second) {
                error = "linked binding row is unauthenticated or duplicated"; return false;
            }
        body_order_.assign(order.begin(), order.end());
        return true;
    }
    bool replace_body_order(std::vector<CheckedFunctionId> order, std::string& error) {
        return replace_body_order_view(std::span<const CheckedFunctionId>{order}, error);
    }
    template<class Allocator>
        requires (!std::is_same_v<Allocator, std::allocator<CheckedFunctionId>>)
    bool replace_body_order(const std::vector<CheckedFunctionId, Allocator>& order, std::string& error) {
        return replace_body_order_view(std::span<const CheckedFunctionId>{order}, error);
    }
    bool replace_body_order(std::initializer_list<CheckedFunctionId> order, std::string& error) {
        return replace_body_order_view(std::span<const CheckedFunctionId>{order.begin(), order.size()}, error);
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
            relocation.argument_count > (1u << 20) ||
            relocation.kind > CheckedFunctionReferenceKind::FunctionValue ||
            (relocation.kind == CheckedFunctionReferenceKind::FunctionValue && relocation.argument_count)) {
            error = "call relocation shape is invalid";
            return false;
        }
        const CheckedRelocationKey key{relocation.caller, relocation.caller_instruction};
        if (relocation_targets_.contains(key)) {
            error = "call relocation identity is duplicated";
            return false;
        }
        if (relocations_.size() == relocations_.capacity()) {
            const auto maximum = relocations_.max_size();
            const auto capacity = relocations_.capacity();
            if (capacity == maximum) {
                error = "call relocation catalog exceeds its container limit"; return false;
            }
            const auto grown = capacity ? (capacity > maximum - capacity ? maximum : capacity * 2) : 1;
            relocations_.reserve(grown);
        }
        // The map's strong insertion precedes the nonallocating ordered row.
        // Failed preparation changes at most capacity, never visible identities.
        static_assert(std::is_nothrow_copy_constructible_v<CheckedFunctionRelocation>);
        relocation_targets_.emplace(key, std::pair{relocation.target,relocation.kind});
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
    const auto& body_order() const noexcept { return body_order_; }
    const auto& relocations() const noexcept { return relocations_; }
    const CheckedFunctionId* relocation_target(const CheckedFunctionId& caller,
        std::uint32_t instruction) const noexcept {
        const auto found = relocation_targets_.find(CheckedRelocationKey{caller, instruction});
        return found == relocation_targets_.end() ? nullptr : &found->second.first;
    }
    std::optional<CheckedFunctionReferenceKind> reference_kind(const CheckedFunctionId& caller,std::uint32_t instruction) const noexcept {
        const auto found=relocation_targets_.find({caller,instruction});
        return found==relocation_targets_.end() ? std::nullopt : std::optional{found->second.second};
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
    // Candidate generations retain these immutable identity indexes for the
    // full generation lifetime. Keep both node storage and this owner itself
    // inside the same budget as the metadata and executable tables.
    std::shared_ptr<ComponentCandidateMemory> memory_owner_;
    std::pmr::memory_resource* resource_ = std::pmr::get_default_resource();
    std::pmr::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> function_indices_;
    std::pmr::unordered_map<std::uint32_t, CheckedFunctionId> index_identities_;
    bool frozen_ = false;
public:
    explicit CheckedLinkedProgram(std::shared_ptr<const CheckedLinkedProgramMetadata> metadata,
        std::shared_ptr<ComponentCandidateMemory> memory)
        : metadata_owner_(std::move(metadata)), memory_owner_(std::move(memory)),
          resource_(memory_owner_ ? static_cast<std::pmr::memory_resource*>(memory_owner_.get())
                                  : std::pmr::get_default_resource()),
          function_indices_(resource_), index_identities_(resource_) {}
public:
    CheckedLinkedProgram(const CheckedLinkedProgram&) = delete;
    CheckedLinkedProgram& operator=(const CheckedLinkedProgram&) = delete;
    // Source checking and artifact decoding publish one immutable metadata
    // object. The runtime view owns only the generation's identity-to-slot map.
    static std::shared_ptr<CheckedLinkedProgram> from_metadata(
        std::shared_ptr<const CheckedLinkedProgramMetadata> metadata, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        if (!metadata || metadata->packages().empty() || metadata->bodies().empty() ||
            metadata->body_order().size() != metadata->bodies().size()) {
            error = "linked package metadata is empty"; return {};
        }
        if (!memory) memory = metadata->candidate_memory_owner();
        if (memory)
            return component_candidate_make_shared<CheckedLinkedProgram>(memory,
                std::move(metadata), memory);
        return std::shared_ptr<CheckedLinkedProgram>(
            new CheckedLinkedProgram(std::move(metadata), {}));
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
        const auto inserted = function_indices_.emplace(id, index).first;
        try { index_identities_.emplace(index, id); }
        catch (...) {
            // Scalar keys/values and iterator erase cannot allocate or throw.
            function_indices_.erase(inserted);
            throw;
        }
        return true;
    }
    bool freeze(std::string& error) {
        error.clear();
        const auto package_count = metadata_owner_->packages().size();
        const auto body_count = metadata_owner_->bodies().size();
        if (package_count == 0 || body_count == 0) {
            error = "linked package closure has no executable body owner";
            return false;
        }
        if (function_indices_.size() != body_count || index_identities_.size() != body_count) {
            error = "linked package closure has unbound executable body indices";
            return false;
        }
        for (std::uint32_t index = 0; index < metadata_owner_->body_order().size(); ++index) {
            const auto found = index_identities_.find(index);
            if (found == index_identities_.end() || found->second != metadata_owner_->body_order()[index]) {
                error = "linked function indices differ from the authenticated binding layout"; return false;
            }
        }
        frozen_ = true;
        return true;
    }
    bool frozen() const noexcept { return frozen_; }
    const auto& exports() const noexcept { return metadata_owner_->exports(); }
    const auto& module_owners() const noexcept { return metadata_owner_->module_owners(); }
    bool contains(const CheckedFunctionId& id) const noexcept {
        return metadata_owner_->contains_body(id);
    }
    std::optional<CheckedPackageId> single_package() const noexcept {
        return metadata_owner_->single_package();
    }
    std::optional<std::uint32_t> function_index(const CheckedFunctionId& id) const noexcept {
        const auto found = function_indices_.find(id);
        return found == function_indices_.end() ? std::nullopt : std::optional<std::uint32_t>(found->second);
    }
    std::optional<CheckedFunctionId> function_identity(std::uint32_t index) const noexcept {
        const auto found = index_identities_.find(index);
        return found == index_identities_.end() ? std::nullopt : std::optional<CheckedFunctionId>(found->second);
    }
    const CheckedFunctionId* relocation_target(const CheckedFunctionId& caller,
        std::uint32_t instruction) const noexcept {
        return metadata_owner_->relocation_target(caller, instruction);
    }
    // Validate a published call-site relocation against the immutable closure
    // contract. Local calls may have no relocation record; imported calls must
    // have exactly one record with the same caller, instruction, and target.
    bool validate_call(const CheckedFunctionId& caller, std::uint32_t instruction,
        const CheckedFunctionId& target, std::string& error) const {
        error.clear();
        if (!contains(caller) || !contains(target)) {
            error = "linked call has no authenticated body owner"; return false;
        }
        if (const auto* expected = metadata_owner_->relocation_target(caller, instruction)) {
            if (metadata_owner_->reference_kind(caller,instruction)!=CheckedFunctionReferenceKind::DirectCall) {
                error="linked call relocation has a non-call reference kind";return false;
            }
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
    const auto& packages() const noexcept {
        return metadata_owner_->packages();
    }
    const auto& bodies() const noexcept {
        return metadata_owner_->bodies();
    }
    const auto& relocations() const noexcept {
        return metadata_owner_->relocations();
    }
};

} // namespace vj::engine::cpp
