#pragma once

#include "vj/checked_program_tables_codec.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/startup_trace_event.h"
#include <chrono>
#include <tuple>
#include <map>
#include <memory_resource>
#include <variant>
#include <unordered_set>

namespace vj::engine::cpp {

class CheckedStorageUnitCatalogCodec;
class CheckedStorageUnitCapture;

// Immutable construction data for one indivisible storage owner. Only the
// existing linker and complete checked publication can authorize execution.
class CheckedStorageUnit final {
    template<class T> using RetainedRows = std::variant<std::vector<T>, std::pmr::vector<T>>;
    using RetainedExports = std::variant<std::vector<CheckedFunctionExport>, std::pmr::vector<CheckedFunctionExport>>;
    class LinkTraceTimer final {
        VjCppStartupTraceEventFn callback_ = nullptr;
        void* context_ = nullptr;
        const char* phase_ = nullptr;
        std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
    public:
        LinkTraceTimer(VjCppStartupTraceEventFn callback, void* context, const char* phase) noexcept
            : callback_(callback), context_(context), phase_(phase) {}
        ~LinkTraceTimer() { finish(); }
        void finish() noexcept {
            if (!callback_ || !phase_) return;
            const auto elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started_).count();
            callback_(context_, phase_, elapsed);
            callback_ = nullptr;
        }
    };
    // The resource must outlive wire_, including when old frames retain units.
    std::shared_ptr<ComponentCandidateMemory> memory_;
    CheckedStorageUnitId identity_;
    CheckedProgramTables tables_;
    std::pmr::vector<std::uint8_t> wire_;
    RetainedRows<CheckedFunctionId> identities_;
    RetainedRows<CheckedFunctionRelocation> references_;
    RetainedExports exports_;
    std::optional<CheckedModuleOwner> module_owner_;
    RetainedRows<CheckedGlobalId> canonical_global_owners_;
    bool has_explicit_global_authority_ = false;
    friend class CheckedStorageUnitCodec;
    friend class CheckedStorageUnitCatalogCodec;
    friend class CheckedStorageUnitCapture;
    CheckedStorageUnit(const CheckedStorageUnit&) = delete;
    CheckedStorageUnit& operator=(const CheckedStorageUnit&) = delete;
    CheckedStorageUnit(CheckedStorageUnit&&) = delete;
    CheckedStorageUnit& operator=(CheckedStorageUnit&&) = delete;
    static std::optional<CheckedProgramTablesCodec::Limits> table_budget(
        std::span<const CheckedFunctionExport> exports, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        auto budget = limits;
        for (const auto& item : exports) for (auto size : {item.module_context.size(), item.link_name.size()}) {
            if (size > budget.string_bytes) { error = "complete unit export strings exceed limits"; return {}; }
            budget.string_bytes -= size;
        }
        return budget;
    }

    template<class T>
    static RetainedRows<T> retain_rows(std::vector<T> rows,
        const std::shared_ptr<ComponentCandidateMemory>& memory) {
        // Normal storage owners keep the move-only std::vector path. Only a
        // budgeted candidate pays the copy needed to change allocators.
        if (!memory) return RetainedRows<T>{std::in_place_index<0>, std::move(rows)};
        return RetainedRows<T>{std::in_place_index<1>, rows.begin(), rows.end(), memory.get()};
    }
    template<class T>
    static std::span<const T> row_view(const RetainedRows<T>& rows) noexcept {
        return std::visit([](const auto& values) { return std::span<const T>{values}; }, rows);
    }
    template<class T>
    static bool rows_use_resource(const RetainedRows<T>& rows,
        const std::pmr::memory_resource* resource) noexcept {
        const auto* values = std::get_if<std::pmr::vector<T>>(&rows);
        return values && values->get_allocator().resource() == resource;
    }
    static RetainedExports retain_exports(std::vector<CheckedFunctionExport> rows,
        const std::shared_ptr<ComponentCandidateMemory>& memory) {
        if (!memory) return RetainedExports{std::in_place_index<0>, std::move(rows)};
        std::pmr::vector<CheckedFunctionExport> retained{memory.get()};
        retained.reserve(rows.size());
        for (const auto& row : rows)
            retained.emplace_back(row.module_context, row.link_name, row.overload, row.target, memory.get());
        return RetainedExports{std::in_place_index<1>, std::move(retained)};
    }
    static std::span<const CheckedFunctionExport> exports_view(const RetainedExports& rows) noexcept {
        return std::visit([](const auto& values) { return std::span<const CheckedFunctionExport>{values}; }, rows);
    }
    static bool exports_use_resource(const RetainedExports& rows,
        const std::pmr::memory_resource* resource) noexcept {
        const auto* values = std::get_if<std::pmr::vector<CheckedFunctionExport>>(&rows);
        if (!values || values->get_allocator().resource() != resource) return false;
        return std::all_of(values->begin(), values->end(), [resource](const auto& row) {
            return row.module_context.get_allocator().resource() == resource &&
                row.link_name.get_allocator().resource() == resource;
        });
    }

    CheckedStorageUnit(std::shared_ptr<ComponentCandidateMemory> memory,
        CheckedStorageUnitId identity, CheckedProgramTables tables, std::pmr::vector<std::uint8_t> wire,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references, std::vector<CheckedFunctionExport> exports,
        std::optional<CheckedModuleOwner> module_owner, std::vector<CheckedGlobalId> canonical_global_owners, bool has_explicit_global_authority)
        : memory_(std::move(memory)), identity_(identity), tables_(std::move(tables)), wire_(std::move(wire)),
          identities_(retain_rows(std::move(identities), memory_)),
          references_(retain_rows(std::move(references), memory_)),
          exports_(retain_exports(std::move(exports), memory_)), module_owner_(module_owner),
          canonical_global_owners_(retain_rows(std::move(canonical_global_owners), memory_)),
          has_explicit_global_authority_(has_explicit_global_authority) {}

    static bool same_reference(const CheckedFunctionRelocation& a,
        const CheckedFunctionRelocation& b) noexcept {
        // Signature words belong to target-local type domains and are derived
        // at linking. Numeric signature words cannot identify a reference.
        return a.caller == b.caller && a.target == b.target &&
            a.caller_instruction == b.caller_instruction &&
            a.argument_count == b.argument_count && a.asynchronous == b.asynchronous && a.kind == b.kind;
    }
public:
    using Owner = std::shared_ptr<const CheckedStorageUnit>;

private:
    static Owner create_validated(CheckedStorageUnitId identity, CheckedProgramTables tables,
        std::pmr::vector<std::uint8_t> wire, std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {},
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        if (wire.empty() || wire.size() > limits.bytes) {
            error = "complete storage unit wire exceeds limits"; return {};
        }
        if (!identity.valid()) { error = "complete storage unit has no construction identity"; return {}; }
        if (module_owner && (!module_owner->valid() ||
            std::any_of(identities.begin(),identities.end(),[&](const auto& id) {return id.package!=module_owner->package;}) ||
            std::any_of(tables.global_bindings_.begin(),tables.global_bindings_.end(),[&](const auto& binding) {
                return binding.role==CheckedGlobalRole::Definition && binding.id.package!=module_owner->package;
            }))) {
            error="complete storage unit definitions differ from their module package owner";return {};
        }
        if (identities.empty() || identities.size() != tables.functions_.size() ||
            identities.size() > limits.functions || references.size() > limits.rows ||
            exports.size() > 65536 || exports.size() > limits.rows - references.size() ||
            (tables.entry_ != UINT32_MAX && tables.entry_ >= identities.size())) {
            error = "complete storage unit has an invalid body catalog"; return {};
        }
        for (const auto& body : tables.functions_) {
            if (body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
                error = "complete storage unit contains a lazy body"; return {};
            }
            if (body.value_type_roots.size() != body.descriptor.value_count ||
                body.local_type_roots.size() != body.descriptor.local_count) {
                error = "complete storage unit requires dense canonical type roots"; return {};
            }
        }
        if (tables.global_bindings_.size() != tables.globals_.size()) {
            error = "complete storage unit requires exact global binding rows"; return {};
        }
        auto* candidate_scratch = memory
            ? static_cast<std::pmr::memory_resource*>(memory.get())
            : std::pmr::new_delete_resource();
        std::pmr::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> slots{candidate_scratch};
        slots.reserve(identities.size());
        for (std::uint32_t i = 0; i < identities.size(); ++i)
            if (!slots.emplace(identities[i], i).second) {
                error = "complete storage unit repeats a body identity"; return {};
            }
        std::vector<CheckedGlobalId> canonical_globals;
        if (canonical_global_owners) {
            std::pmr::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> seen{candidate_scratch};
            for (const auto& id : *canonical_global_owners) {
                if (!seen.insert(id).second) { error = "complete storage global owner is duplicated"; return {}; }
                const auto found = std::find_if(tables.global_bindings_.begin(), tables.global_bindings_.end(),
                    [&](const auto& binding) { return binding.role == CheckedGlobalRole::Definition && binding.id == id; });
                if (found == tables.global_bindings_.end()) {
                    error = "complete storage global owner is not a definition"; return {};
                }
                canonical_globals.push_back(id);
            }
        } else {
            for (const auto& binding : tables.global_bindings_)
                if (binding.role == CheckedGlobalRole::Definition) canonical_globals.push_back(binding.id);
        }
        std::sort(canonical_globals.begin(), canonical_globals.end(), [](const auto& a, const auto& b) {
            return a.package.digest != b.package.digest ? a.package.digest < b.package.digest : a.symbol < b.symbol;
        });
        std::pmr::unordered_set<CheckedPackageId, CheckedPackageIdHash> definition_packages{candidate_scratch};
        std::pmr::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> definition_bodies{candidate_scratch};
        using ExportIdentity = std::tuple<std::pmr::string, std::pmr::string, std::uint32_t>;
        std::pmr::map<ExportIdentity, CheckedFunctionId> export_definitions{candidate_scratch};
        // Unit decode validates the complete owner before it can enter the
        // catalog. Reserve the authenticated cardinalities up front so this
        // per-unit admission pass does not rehash while rebuilding the same
        // body/export indexes; validation and duplicate checks remain the
        // authority.
        definition_packages.reserve(identities.size());
        definition_bodies.reserve(identities.size());
        for (const auto& id : identities) {
            definition_packages.insert(id.package);
            if (!definition_bodies.insert(id).second) {
                error = "linked function body identity is duplicated";
                return {};
            }
        }
        for (const auto& binding : tables.global_bindings_) {
            if (binding.role == CheckedGlobalRole::Definition &&
                !definition_packages.contains(binding.id.package)) {
                error = "complete storage global definition has no admitted package owner"; return {};
            }
        }
        std::sort(exports.begin(), exports.end(), [](const auto& a, const auto& b) {
            return std::tie(a.module_context, a.link_name, a.overload) < std::tie(b.module_context, b.link_name, b.overload);
        });
        for (const auto& item : exports) {
            if (item.module_context.size() != 64 || item.link_name.empty() ||
                item.link_name.size() > 65536 || !definition_bodies.contains(item.target)) {
                error = "dependency export has an invalid module, declaration or body owner";
                return {};
            }
            for (const auto byte : item.module_context)
                if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f'))) {
                    error = "dependency export source identity is malformed";
                    return {};
                }
            const auto allocator = std::pmr::polymorphic_allocator<char>{candidate_scratch};
            ExportIdentity identity{
                std::pmr::string{item.module_context.data(), item.module_context.size(), allocator},
                std::pmr::string{item.link_name.data(), item.link_name.size(), allocator},
                item.overload};
            if (!export_definitions.emplace(std::move(identity), item.target).second) {
                error = "dependency export identity is duplicated";
                return {};
            }
        }
        const auto less_id = [](const auto& a, const auto& b) {
            return a.package.digest != b.package.digest ? a.package.digest < b.package.digest : a.symbol < b.symbol;
        };
        std::sort(references.begin(), references.end(), [&](const auto& a, const auto& b) {
            return a.caller != b.caller ? less_id(a.caller, b.caller) : a.caller_instruction < b.caller_instruction;
        });
        std::pmr::unordered_map<CheckedRelocationKey, const CheckedFunctionRelocation*, CheckedRelocationKeyHash> rows{candidate_scratch};
        rows.reserve(references.size());
        for (auto& reference : references) {
            reference.signature_word = 0;
            const auto caller = slots.find(reference.caller);
            if (caller == slots.end() || reference.kind > CheckedFunctionReferenceKind::FunctionValue ||
                !rows.emplace(CheckedRelocationKey{reference.caller, reference.caller_instruction}, &reference).second) {
                error = "complete storage reference has an unknown or repeated caller"; return {};
            }
        }
        std::size_t observed = 0;
        for (std::uint32_t caller = 0; caller < tables.functions_.size(); ++caller) {
            const auto& body = tables.functions_[caller];
            for (std::uint32_t i = 0; i < body.instructions.size(); ++i) {
                const auto& op = body.instructions[i];
                if (op.opcode != VJ_CPP_OPCODE_CALL_DIRECT && op.opcode != VJ_CPP_OPCODE_FUNCTION_ID) continue;
                const auto found = rows.find({identities[caller], i});
                if (found == rows.end()) { error = "complete storage reference catalog is incomplete"; return {}; }
                const auto& reference = *found->second;
                const auto kind = op.opcode == VJ_CPP_OPCODE_CALL_DIRECT
                    ? CheckedFunctionReferenceKind::DirectCall : CheckedFunctionReferenceKind::FunctionValue;
                if (reference.kind != kind || reference.argument_count != op.call_argument_count ||
                    (kind == CheckedFunctionReferenceKind::FunctionValue &&
                        (reference.argument_count || op.immediate != op.target_function)) ||
                    (op.target_function < identities.size() && reference.target != identities[op.target_function]) ||
                    (op.target_function >= identities.size() &&
                        op.target_function < CheckedExecutionInstances::external_function_base)) {
                    error = "complete storage reference differs from instruction"; return {};
                }
                ++observed;
            }
        }
        if (observed != references.size()) {
            error = "complete storage reference catalog has unused rows"; return {};
        }
        return Owner(new CheckedStorageUnit(std::move(memory), identity, std::move(tables), std::move(wire),
            std::move(identities), std::move(references), std::move(exports), module_owner, std::move(canonical_globals), canonical_global_owners.has_value()));
    }

    static Owner create_impl(CheckedStorageUnitId identity, const CheckedProgramTables& tables,
        CheckedProgramTables* disposable_tables,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports, std::optional<CheckedModuleOwner> module_owner,
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        if (std::any_of(tables.functions_.begin(), tables.functions_.end(), [](const auto& body) {
            return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
        })) {
            error = "complete storage unit contains a lazy body";
            return {};
        }
        auto budget = table_budget(exports, limits, error); if (!budget) return {};
        auto wire = CheckedProgramTablesCodec::encode_unit_scratch(tables, *budget, error,
            memory ? memory.get() : std::pmr::new_delete_resource());
        if (!wire) return {};
        // Only the private capture owner can request this release. The wire
        // has no borrowed references, and canonical decoding still follows.
        if (disposable_tables) *disposable_tables = CheckedProgramTables{};
        auto owned = CheckedProgramTablesCodec::decode(*wire, *budget, error, nullptr, nullptr, memory);
        if (!owned) return {};
        return create_validated(identity, std::move(*owned), std::move(*wire), std::move(identities),
            std::move(references), limits, error, std::move(exports), module_owner, std::move(canonical_global_owners), std::move(memory));
    }

    static Owner create_owned(CheckedStorageUnitId identity, CheckedProgramTables tables,
        std::vector<CheckedFunctionId> identities, std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports, std::optional<CheckedModuleOwner> module_owner,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        return create_impl(identity, tables, &tables, std::move(identities), std::move(references),
            limits, error, std::move(exports), module_owner, {}, std::move(memory));
    }

public:
    static Owner create(CheckedStorageUnitId identity, const CheckedProgramTables& tables,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
        return create_impl(identity, tables, nullptr, std::move(identities), std::move(references),
            limits, error, std::move(exports), module_owner, std::move(canonical_global_owners));
    }

    static Owner create(CheckedStorageUnitId identity, const CheckedProgramTables& tables,
        std::span<const CheckedFunctionId> identities,
        std::span<const CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
        return create_impl(identity, tables,
            nullptr,
            std::vector<CheckedFunctionId>{identities.begin(), identities.end()},
            std::vector<CheckedFunctionRelocation>{references.begin(), references.end()},
            limits, error, std::move(exports), module_owner, std::move(canonical_global_owners));
    }

    static Owner create_candidate(CheckedStorageUnitId identity, const CheckedProgramTables& tables,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> memory,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
        if (!memory) {
            error = "candidate storage unit requires its accounting resource";
            return {};
        }
        return create_impl(identity, tables, nullptr, std::move(identities), std::move(references),
            limits, error, std::move(exports), module_owner, std::move(canonical_global_owners), std::move(memory));
    }

private:
    static Owner create_decoded(CheckedStorageUnitId identity, CheckedProgramTables tables,
        std::pmr::vector<std::uint8_t> wire, std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
        return create_validated(identity, std::move(tables), std::move(wire), std::move(identities),
            std::move(references), limits, error, std::move(exports), module_owner, std::move(canonical_global_owners));
    }

public:
    [[nodiscard]] CheckedStorageUnitId identity() const noexcept { return identity_; }
    [[nodiscard]] const CheckedProgramTables& tables() const noexcept { return tables_; }
    [[nodiscard]] std::span<const std::uint8_t> wire() const noexcept { return wire_; }
    [[nodiscard]] std::span<const CheckedFunctionId> identities() const noexcept { return row_view(identities_); }
    [[nodiscard]] std::span<const CheckedFunctionRelocation> references() const noexcept { return row_view(references_); }
    [[nodiscard]] std::span<const CheckedFunctionExport> exports() const noexcept { return exports_view(exports_); }
    [[nodiscard]] const auto& module_owner() const noexcept { return module_owner_; }
    [[nodiscard]] std::span<const CheckedGlobalId> canonical_global_owners() const noexcept { return row_view(canonical_global_owners_); }
    [[nodiscard]] bool candidate_metadata_uses_resource(
        const std::pmr::memory_resource* resource) const noexcept {
        return resource && memory_.get() == resource && rows_use_resource(identities_, resource) &&
            rows_use_resource(references_, resource) && rows_use_resource(canonical_global_owners_, resource) &&
            exports_use_resource(exports_, resource);
    }
    [[nodiscard]] bool has_explicit_global_authority() const noexcept { return has_explicit_global_authority_; }
    [[nodiscard]] bool same_generation(const CheckedStorageUnit& other) const noexcept {
        const auto own_global_owners = canonical_global_owners();
        const auto other_global_owners = other.canonical_global_owners();
        const auto own_identities = identities();
        const auto other_identities = other.identities();
        const auto own_references = references();
        const auto other_references = other.references();
        const auto own_exports = exports();
        const auto other_exports = other.exports();
        return identity_ == other.identity_ && module_owner_==other.module_owner_ &&
            std::ranges::equal(own_global_owners, other_global_owners) && has_explicit_global_authority_ == other.has_explicit_global_authority_ &&
            std::ranges::equal(own_identities, other_identities) && wire_ == other.wire_ &&
            own_references.size() == other_references.size() && own_exports.size() == other_exports.size() &&
            std::equal(own_references.begin(), own_references.end(), other_references.begin(), same_reference) &&
            std::equal(own_exports.begin(), own_exports.end(), other_exports.begin(), [](const auto& a, const auto& b) {
                return a.module_context == b.module_context && a.link_name == b.link_name &&
                    a.overload == b.overload && a.target == b.target;
            });
    }

    // Complete equal units are selected once, including all data/initializer
    // tables. No function is removed independently from its storage owner.
    static std::shared_ptr<const CheckedSourceProgram> link(
        std::span<const Owner> candidates, std::string& error, std::optional<CheckedPackageId> primary_owner = {},
        const CheckedSourceProgram::ExecutionOrder* execution_order = nullptr,
        const CheckedModuleInitializationGraph* initialization_graph = nullptr,
        const CheckedModuleOwner* initialization_root = nullptr,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        if (bool(initialization_graph)!=bool(initialization_root)) {
            error="complete storage initialization requires both graph and launch root";return {};
        }
        if (candidates.empty() || candidates.size() > 1024) {
            error = "complete storage closure exceeds its catalog limits"; return {};
        }
        auto* candidate_resource = memory
            ? static_cast<std::pmr::memory_resource*>(memory.get())
            : std::pmr::new_delete_resource();
        LinkTraceTimer owner_selection_timer(trace, trace_context,
            "artifact.complete-unit.storage-link.owner-selection");
        std::vector<Owner> units;
        units.reserve(candidates.size());
        std::pmr::map<std::array<std::uint8_t, 32>, std::size_t> construction_owners{candidate_resource};
        std::pmr::unordered_map<CheckedFunctionId, std::size_t, CheckedFunctionIdHash> owners{candidate_resource};
        std::pmr::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> signatures{candidate_resource};
        auto metadata = std::make_shared<CheckedLinkedProgramMetadata>(memory);
        // Select and deduplicate immutable storage owners first. Their exact
        // body cardinality is then available to reserve the ownership maps
        // before publishing any package/body identities. This keeps catalog
        // size-driven rehashing out of the source-cold link path while leaving
        // overlap and generation validation authoritative below.
        std::size_t body_count = 0;
        for (const auto& candidate : candidates) {
            if (!candidate) { error = "complete storage closure has a missing owner"; return {}; }
            const auto found = construction_owners.find(candidate->identity_.digest);
            if (found != construction_owners.end()) {
                if (units[found->second]->same_generation(*candidate)) continue;
                error = "complete storage closure has conflicting owner generations"; return {};
            }
            if (candidate->identities().size() > 65536 - body_count) {
                error = "complete storage closure exceeds its body limit"; return {};
            }
            body_count += candidate->identities().size();
            construction_owners.emplace(candidate->identity_.digest, units.size());
            units.push_back(candidate);
        }
        owner_selection_timer.finish();
        LinkTraceTimer metadata_timer(trace, trace_context,
            "artifact.complete-unit.storage-link.metadata");
        owners.reserve(body_count);
        signatures.reserve(body_count);
        metadata->packages_.reserve(units.size());
        metadata->bodies_.reserve(body_count);
        metadata->body_order_.reserve(body_count);
        metadata->module_owners_.reserve(units.size());
        for (std::size_t unit_index = 0; unit_index < units.size(); ++unit_index) {
            const auto& candidate = units[unit_index];
            for (std::uint32_t i = 0; i < candidate->identities().size(); ++i) {
                const auto& id = candidate->identities()[i];
                if (!owners.emplace(id, unit_index).second) {
                    error = "complete storage closure partially overlaps another owner"; return {};
                }
                if (!metadata->contains_package(id.package) && !metadata->add_package(id.package, error)) return {};
                if (!metadata->add_body(id, error)) return {};
                signatures.emplace(id, candidate->tables_.function_signatures_[i]);
            }
            if (candidate->module_owner_ && !metadata->add_module_owner(*candidate->module_owner_,error)) return {};
        }
        if (!primary_owner && units.front()->tables_.entry_ >= units.front()->identities().size()) {
            error = "complete storage closure requires an explicit primary package"; return {};
        }
        const auto primary = primary_owner ? *primary_owner
            : units.front()->identities()[units.front()->tables_.entry_].package;
        if (!metadata->contains_package(primary)) {
            error = "complete storage closure has an unknown primary package"; return {};
        }
        const auto count = std::count_if(metadata->body_order().begin(), metadata->body_order().end(),
            [&](const auto& id) { return id.package == primary; });
        metadata->set_primary_package(primary, static_cast<std::uint32_t>(count));
        metadata_timer.finish();
        std::shared_ptr<const CheckedModuleInitializationBinding> initialization;
        std::optional<CheckedSourceProgram::ExecutionOrder> selected_order;
        LinkTraceTimer initialization_timer(trace, trace_context,
            "artifact.complete-unit.storage-link.initialization");
        if (initialization_graph) {
            // Storage is the authority for initializer membership, not the
            // incoming graph's own claims or the provider factory's schedule.
            std::pmr::vector<CheckedInitializerOwner> authority{candidate_resource};
            for (const auto& unit:units) {
                if (!unit->module_owner_) {
                    error="module initialization requires witnessed complete storage units";return {};
                }
                for (const auto row:unit->tables_.initializers_) {
                    if (row>=unit->identities().size()) {
                        error="storage initializer exceeds its defining unit";return {};
                    }
                    authority.push_back({unit->identities()[row],*unit->module_owner_});
                }
            }
            for (const auto& row:initialization_graph->modules()) {
                if (!metadata->contains_package(row.owner.package) && !metadata->add_package(row.owner.package,error)) return {};
                if (!metadata->add_module_owner(row.owner,error)) return {};
            }
            auto verified=CheckedModuleInitializationGraph::admit(initialization_graph->modules(),authority,*metadata,error);
            if (!verified) return {};
            auto schedule=verified->schedule(*initialization_root,error);
            if (!schedule) return {};
            if (!execution_order && units.front()->tables_.entry_>=units.front()->identities().size()) {
                error="storage module initialization requires an explicit execution entry";return {};
            }
            const auto entry=execution_order ? execution_order->entry
                : units.front()->identities()[units.front()->tables_.entry_];
            const auto entry_owner=owners.find(entry);
            if (entry_owner==owners.end() ||
                !verified->reaches(*initialization_root,*units[entry_owner->second]->module_owner_,error)) {
                if (error.empty()) error="linked entry is outside its initialization root closure";
                return {};
            }
            if (execution_order && execution_order->initializers!=*schedule) {
                error="storage execution order differs from its module initialization graph";return {};
            }
            selected_order=CheckedSourceProgram::ExecutionOrder{entry,std::move(*schedule)};
            initialization=std::shared_ptr<const CheckedModuleInitializationBinding>(
                new CheckedModuleInitializationBinding(std::move(*verified),*initialization_root,entry,
                    std::span<const CheckedFunctionId>{metadata->body_order()},memory));
            metadata->module_initialization_=initialization;
        }
        initialization_timer.finish();
        for (const auto& unit : units) for (const auto& item : unit->exports()) {
            if (metadata->exports().size() >= 65536) { error = "complete storage closure exceeds export limits"; return {}; }
            if (!metadata->add_export(item, error)) return {};
        }
        LinkTraceTimer relocation_timer(trace, trace_context,
            "artifact.complete-unit.storage-link.relocations");
        std::pmr::vector<CheckedProgramTablesLinker::StorageInput> inputs{candidate_resource};
        inputs.reserve(units.size());
        for (const auto& unit : units) {
            for (auto reference : unit->references()) {
                const auto target = signatures.find(reference.target);
                if (target == signatures.end()) {
                    error = "complete storage closure has an unowned reference target"; return {};
                }
                reference.signature_word = target->second;
                if (!metadata->add_relocation(reference, error)) return {};
            }
            inputs.push_back({&unit->tables_, unit->identities()});
        }
        // Prepare retention before publication; the final pointer assignment
        // cannot allocate. There is no back-reference from a unit to a program.
        auto catalog = std::make_shared<const CheckedSourceProgram::StorageUnitCatalog>(std::move(units));
        relocation_timer.finish();
        // Raw units carry no executable certificates. Publication performs full
        // closure linking and admission; only immutable unit snapshots survive.
        LinkTraceTimer publication_timer(trace, trace_context,
            "artifact.complete-unit.storage-link.publication");
        auto program = CheckedSourceProgram::publish_linked_storage(inputs, *metadata, error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,{},
            selected_order?&*selected_order:execution_order,std::move(initialization),std::move(memory));
        if (program) program->storage_unit_catalog_ = std::move(catalog);
        return program;
    }
};

} // namespace vj::engine::cpp
