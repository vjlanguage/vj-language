#pragma once

#include "vj/checked_program_tables_codec.hpp"
#include "vj/checked_source_program.hpp"
#include <tuple>
#include <map>

namespace vj::engine::cpp {

class CheckedStorageUnitCatalogCodec;

// Immutable construction data for one indivisible storage owner. Only the
// existing linker and complete checked publication can authorize execution.
class CheckedStorageUnit final {
    CheckedStorageUnitId identity_;
    CheckedProgramTables tables_;
    std::vector<std::uint8_t> wire_;
    std::vector<CheckedFunctionId> identities_;
    std::vector<CheckedFunctionRelocation> references_;
    std::vector<CheckedFunctionExport> exports_;
    std::optional<CheckedModuleOwner> module_owner_;
    std::vector<CheckedGlobalId> canonical_global_owners_;
    bool has_explicit_global_authority_ = false;
    friend class CheckedStorageUnitCodec;
    friend class CheckedStorageUnitCatalogCodec;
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

    CheckedStorageUnit(CheckedStorageUnitId identity, CheckedProgramTables tables, std::vector<std::uint8_t> wire,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references, std::vector<CheckedFunctionExport> exports,
        std::optional<CheckedModuleOwner> module_owner, std::vector<CheckedGlobalId> canonical_global_owners, bool has_explicit_global_authority)
        : identity_(identity), tables_(std::move(tables)), wire_(std::move(wire)),
          identities_(std::move(identities)), references_(std::move(references)), exports_(std::move(exports)),
          module_owner_(module_owner), canonical_global_owners_(std::move(canonical_global_owners)), has_explicit_global_authority_(has_explicit_global_authority) {}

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
        std::vector<std::uint8_t> wire, std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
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
        std::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> slots;
        slots.reserve(identities.size());
        for (std::uint32_t i = 0; i < identities.size(); ++i)
            if (!slots.emplace(identities[i], i).second) {
                error = "complete storage unit repeats a body identity"; return {};
            }
        std::vector<CheckedGlobalId> canonical_globals;
        if (canonical_global_owners) {
            std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> seen;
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
        CheckedLinkedProgramMetadata export_definitions;
        for (const auto& id : identities) {
            if (!export_definitions.contains_package(id.package) && !export_definitions.add_package(id.package, error)) return {};
            if (!export_definitions.add_body(id, error)) return {};
        }
        for (const auto& binding : tables.global_bindings_) {
            if (binding.role == CheckedGlobalRole::Definition &&
                !export_definitions.contains_package(binding.id.package)) {
                error = "complete storage global definition has no admitted package owner"; return {};
            }
        }
        std::sort(exports.begin(), exports.end(), [](const auto& a, const auto& b) {
            return std::tie(a.module_context, a.link_name, a.overload) < std::tie(b.module_context, b.link_name, b.overload);
        });
        for (const auto& item : exports) if (!export_definitions.add_export(item, error)) return {};
        const auto less_id = [](const auto& a, const auto& b) {
            return a.package.digest != b.package.digest ? a.package.digest < b.package.digest : a.symbol < b.symbol;
        };
        std::sort(references.begin(), references.end(), [&](const auto& a, const auto& b) {
            return a.caller != b.caller ? less_id(a.caller, b.caller) : a.caller_instruction < b.caller_instruction;
        });
        std::unordered_map<CheckedRelocationKey, const CheckedFunctionRelocation*, CheckedRelocationKeyHash> rows;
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
        return Owner(new CheckedStorageUnit(identity, std::move(tables), std::move(wire),
            std::move(identities), std::move(references), std::move(exports), module_owner, std::move(canonical_globals), canonical_global_owners.has_value()));
    }

public:
    static Owner create(CheckedStorageUnitId identity, const CheckedProgramTables& tables,
        std::vector<CheckedFunctionId> identities,
        std::vector<CheckedFunctionRelocation> references,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::vector<CheckedFunctionExport> exports = {}, std::optional<CheckedModuleOwner> module_owner = {},
        std::optional<std::vector<CheckedGlobalId>> canonical_global_owners = {}) {
        if (std::any_of(tables.functions_.begin(), tables.functions_.end(), [](const auto& body) {
            return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
        })) {
            error = "complete storage unit contains a lazy body";
            return {};
        }
        auto budget = table_budget(exports, limits, error); if (!budget) return {};
        auto wire = CheckedProgramTablesCodec::encode_unit(tables, *budget, error);
        if (!wire) return {};
        auto owned = CheckedProgramTablesCodec::decode(*wire, *budget, error);
        if (!owned) return {};
        return create_validated(identity, std::move(*owned), std::move(*wire), std::move(identities),
            std::move(references), limits, error, std::move(exports), module_owner, std::move(canonical_global_owners));
    }

private:
    static Owner create_decoded(CheckedStorageUnitId identity, CheckedProgramTables tables,
        std::vector<std::uint8_t> wire, std::vector<CheckedFunctionId> identities,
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
    [[nodiscard]] const auto& identities() const noexcept { return identities_; }
    [[nodiscard]] const auto& references() const noexcept { return references_; }
    [[nodiscard]] const auto& exports() const noexcept { return exports_; }
    [[nodiscard]] const auto& module_owner() const noexcept { return module_owner_; }
    [[nodiscard]] std::span<const CheckedGlobalId> canonical_global_owners() const noexcept { return canonical_global_owners_; }
    [[nodiscard]] bool has_explicit_global_authority() const noexcept { return has_explicit_global_authority_; }
    [[nodiscard]] bool same_generation(const CheckedStorageUnit& other) const noexcept {
        return identity_ == other.identity_ && module_owner_==other.module_owner_ && canonical_global_owners_ == other.canonical_global_owners_ && has_explicit_global_authority_ == other.has_explicit_global_authority_ &&
            identities_ == other.identities_ && wire_ == other.wire_ &&
            references_.size() == other.references_.size() && exports_.size() == other.exports_.size() &&
            std::equal(references_.begin(), references_.end(), other.references_.begin(), same_reference) &&
            std::equal(exports_.begin(), exports_.end(), other.exports_.begin(), [](const auto& a, const auto& b) {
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
        const CheckedModuleOwner* initialization_root = nullptr) {
        error.clear();
        if (bool(initialization_graph)!=bool(initialization_root)) {
            error="complete storage initialization requires both graph and launch root";return {};
        }
        if (candidates.empty() || candidates.size() > 1024) {
            error = "complete storage closure exceeds its catalog limits"; return {};
        }
        std::vector<Owner> units;
        std::map<std::array<std::uint8_t, 32>, std::size_t> construction_owners;
        std::unordered_map<CheckedFunctionId, std::size_t, CheckedFunctionIdHash> owners;
        std::unordered_map<CheckedFunctionId, std::uint32_t, CheckedFunctionIdHash> signatures;
        auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
        for (const auto& candidate : candidates) {
            if (!candidate) { error = "complete storage closure has a missing owner"; return {}; }
            const auto found = construction_owners.find(candidate->identity_.digest);
            if (found != construction_owners.end()) {
                if (units[found->second]->same_generation(*candidate)) continue;
                error = "complete storage closure has conflicting owner generations"; return {};
            }
            if (candidate->identities_.size() > 65536 - owners.size()) {
                error = "complete storage closure exceeds its body limit"; return {};
            }
            for (std::uint32_t i = 0; i < candidate->identities_.size(); ++i) {
                const auto& id = candidate->identities_[i];
                if (!owners.emplace(id, units.size()).second) {
                    error = "complete storage closure partially overlaps another owner"; return {};
                }
                if (!metadata->contains_package(id.package) && !metadata->add_package(id.package, error)) return {};
                if (!metadata->add_body(id, error)) return {};
                signatures.emplace(id, candidate->tables_.function_signatures_[i]);
            }
            if (candidate->module_owner_ && !metadata->add_module_owner(*candidate->module_owner_,error)) return {};
            construction_owners.emplace(candidate->identity_.digest, units.size());
            units.push_back(candidate);
        }
        if (!primary_owner && units.front()->tables_.entry_ >= units.front()->identities_.size()) {
            error = "complete storage closure requires an explicit primary package"; return {};
        }
        const auto primary = primary_owner ? *primary_owner
            : units.front()->identities_[units.front()->tables_.entry_].package;
        if (!metadata->contains_package(primary)) {
            error = "complete storage closure has an unknown primary package"; return {};
        }
        const auto count = std::count_if(metadata->body_order().begin(), metadata->body_order().end(),
            [&](const auto& id) { return id.package == primary; });
        metadata->set_primary_package(primary, static_cast<std::uint32_t>(count));
        std::shared_ptr<const CheckedModuleInitializationBinding> initialization;
        std::optional<CheckedSourceProgram::ExecutionOrder> selected_order;
        if (initialization_graph) {
            // Storage is the authority for initializer membership, not the
            // incoming graph's own claims or the provider factory's schedule.
            std::vector<CheckedInitializerOwner> authority;
            for (const auto& unit:units) {
                if (!unit->module_owner_) {
                    error="module initialization requires witnessed complete storage units";return {};
                }
                for (const auto row:unit->tables_.initializers_) {
                    if (row>=unit->identities_.size()) {
                        error="storage initializer exceeds its defining unit";return {};
                    }
                    authority.push_back({unit->identities_[row],*unit->module_owner_});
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
            if (!execution_order && units.front()->tables_.entry_>=units.front()->identities_.size()) {
                error="storage module initialization requires an explicit execution entry";return {};
            }
            const auto entry=execution_order ? execution_order->entry
                : units.front()->identities_[units.front()->tables_.entry_];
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
                new CheckedModuleInitializationBinding(std::move(*verified),*initialization_root,entry,metadata->body_order()));
            metadata->module_initialization_=initialization;
        }
        for (const auto& unit : units) for (const auto& item : unit->exports_) {
            if (metadata->exports().size() >= 65536) { error = "complete storage closure exceeds export limits"; return {}; }
            if (!metadata->add_export(item, error)) return {};
        }
        std::vector<CheckedProgramTablesLinker::StorageInput> inputs;
        inputs.reserve(units.size());
        for (const auto& unit : units) {
            for (auto reference : unit->references_) {
                const auto target = signatures.find(reference.target);
                if (target == signatures.end()) {
                    error = "complete storage closure has an unowned reference target"; return {};
                }
                reference.signature_word = target->second;
                if (!metadata->add_relocation(reference, error)) return {};
            }
            inputs.push_back({&unit->tables_, unit->identities_});
        }
        // Prepare retention before publication; the final pointer assignment
        // cannot allocate. There is no back-reference from a unit to a program.
        auto catalog = std::make_shared<const CheckedSourceProgram::StorageUnitCatalog>(std::move(units));
        // Raw units carry no executable certificates. Publication performs full
        // closure linking and admission; only immutable unit snapshots survive.
        auto program = CheckedSourceProgram::publish_linked_storage(inputs, *metadata, error,nullptr,
            CheckedSourceProgram::PublicationTier::Baseline,{},
            selected_order?&*selected_order:execution_order,std::move(initialization));
        if (program) program->storage_unit_catalog_ = std::move(catalog);
        return program;
    }
};

} // namespace vj::engine::cpp
