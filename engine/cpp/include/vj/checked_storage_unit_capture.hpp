#pragma once

#include "vj/checked_storage_unit_codec.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_linked_program_codec.hpp"
#include <map>
#include <sodium.h>
#include <tuple>

namespace vj::engine::cpp {

// Compiler/artifact capture, never runtime execution. Every lazy body first
// passes through the ordinary shared publisher and its single private job.
class CheckedStorageUnitCapture final {
    static CheckedProgramTables snapshot(const CheckedSourceProgram& source) {
        const auto publication = source.publication_view();
        return source.owned_tables();
    }
    static std::optional<CheckedProgramTables> canonical_tables(
        const CheckedSourceProgram& leaf, std::string& error) {
        auto tables = snapshot(leaf);
        const auto& base = leaf.source_unit_base();
        if (!base) {
            if (leaf.lowering_context()) {
                error = "source capture requires its original baseline or canonical catalog"; return {};
            }
            return tables;
        }
        if (base->deferred.size() != tables.functions_.size() ||
            base->literals > tables.literals_.strings().size() ||
            base->captures > tables.captures_.size() ||
            base->captures > tables.capture_types_.size()) {
            error = "canonical unit capture has an invalid original resource boundary"; return {};
        }
        CheckedProgramLiterals prefix;
        if (!prefix.append_from(tables.literals_.strings().first(base->literals), error)) return {};
        tables.literals_ = std::move(prefix);
        tables.captures_.resize(base->captures);
        tables.capture_types_.resize(base->captures);
        for (std::uint32_t i=0; i<tables.functions_.size(); ++i) {
            if (!base->deferred[i]) continue;
            const auto private_body = leaf.published_private_body_result(i);
            if (!private_body || !private_body->succeeded() || !private_body->resources.coherent()) {
                error="canonical unit capture lacks the completed private body job";return {};
            }
            const auto& resources=private_body->resources;
            const CheckedProgramLiterals empty_literals;
            const auto captures = resources.captures
                ? std::span<const VjCppScalarCfgCapture>(*resources.captures) : std::span<const VjCppScalarCfgCapture>{};
            const auto capture_types = resources.capture_types
                ? std::span<const std::uint32_t>(*resources.capture_types) : std::span<const std::uint32_t>{};
            if (tables.captures_.size()>UINT32_MAX) {
                error="canonical unit capture exceeds capture placement limits";return {};
            }
            CheckedProgramTablesLinker::FunctionRelocationBases bases;
            bases.literal=tables.literals_.strings().size();bases.capture=static_cast<std::uint32_t>(tables.captures_.size());
            auto body=CheckedProgramTablesLinker::relocate_deferred_body(*private_body->body,
                resources.literals ? *resources.literals : empty_literals,captures,capture_types,bases,error);
            if (!body || !tables.literals_.append_from(body->literals.strings(),error)) return {};
            tables.captures_.insert(tables.captures_.end(),body->captures.begin(),body->captures.end());
            tables.capture_types_.insert(tables.capture_types_.end(),body->capture_types.begin(),body->capture_types.end());
            tables.functions_[i]=std::move(body->body);
        }
        return tables;
    }
    static bool append_catalog(const CheckedSourceProgram::StorageUnitCatalog& catalog,
        std::vector<CheckedStorageUnit::Owner>& units,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        if (catalog.empty() || catalog.size() > 1024 || units.size() > 1024 - catalog.size()) {
            error = "canonical unit capture exceeds catalog limits"; return false;
        }
        for (const auto& unit : catalog) {
            if (!unit) { error = "canonical unit capture has a null retained unit"; return false; }
            if (!CheckedStorageUnitCodec::encode(*unit, limits, error)) return false;
        }
        units.insert(units.end(), catalog.begin(), catalog.end());
        return true;
    }
    static bool validate_export_projection(const std::vector<CheckedStorageUnit::Owner>& units,
        const CheckedComponentProgram& component, std::string& error) {
        std::map<std::array<std::uint8_t,32>,CheckedModuleOwner> modules;
        for (const auto& unit:units) if (const auto& owner=unit->module_owner()) {
            auto [at,inserted]=modules.emplace(owner->identity,*owner);
            if (!inserted && at->second!=*owner) {
                error="canonical module definitions conflict";return false;
            }
        }
        std::map<std::tuple<std::string, std::string, std::uint32_t>, CheckedFunctionId> definitions;
        for (const auto& unit : units) for (const auto& item : unit->exports()) {
            auto [at, inserted] = definitions.emplace(std::tuple{item.module_context, item.link_name, item.overload}, item.target);
            if (!inserted && at->second != item.target) { error = "canonical export definitions conflict"; return false; }
        }
        const auto& closure = component.linked_program();
        const auto& initialization=component.source()->module_initialization();
        if (initialization) {
            if (!component.source()->linked_metadata() ||
                !initialization->matches_metadata(*component.source()->linked_metadata(),error)) return false;
            for (const auto& row:initialization->graph().modules()) {
                auto [at,inserted]=modules.emplace(row.owner.identity,row.owner);
                if (!inserted && at->second!=row.owner) {
                    error="canonical module graph conflicts with its stored generation";return false;
                }
            }
        }
        if (modules.size()!=(closure?closure->module_owners().size():0)) {
            error="canonical module generations differ from the checked source projection";return false;
        }
        if (closure) for (const auto& owner:closure->module_owners()) {
            const auto found=modules.find(owner.identity);
            if (found==modules.end() || found->second!=owner) {
                error="canonical module generation differs from its checked source definition";return false;
            }
        }
        if (definitions.size() != (closure ? closure->exports().size() : 0)) {
            error = "canonical exports differ from the checked source projection"; return false;
        }
        if (closure) for (const auto& item : closure->exports()) {
            const auto found = definitions.find({item.module_context, item.link_name, item.overload});
            if (found == definitions.end() || found->second != item.target) {
                error = "canonical export target differs from its checked source definition"; return false;
            }
        }
        return true;
    }
    static std::optional<CheckedStorageUnitId> anonymous_identity(
        const CheckedProgramTables& tables, std::span<const CheckedFunctionId> ids,
        std::span<const CheckedFunctionRelocation> references,
        std::vector<CheckedFunctionExport> exports,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        auto wire=CheckedProgramTablesCodec::encode_unit(tables,limits,error);
        if (!wire) return {};
        crypto_hash_sha256_state state{};crypto_hash_sha256_init(&state);
        const auto bytes=[&](const auto& value) {crypto_hash_sha256_update(&state,value.data(),value.size());};
        const auto integer=[&](std::uint64_t value) {
            std::array<unsigned char,8> encoded{};
            for (unsigned i=0;i<8;++i) encoded[i]=static_cast<unsigned char>(value>>(i*8));
            bytes(encoded);
        };
        constexpr std::string_view domain="vj-anonymous-complete-unit/v1";
        crypto_hash_sha256_update(&state,reinterpret_cast<const unsigned char*>(domain.data()),domain.size());
        integer(wire->size());bytes(*wire);
        const auto function=[&](const CheckedFunctionId& id) {bytes(id.package.digest);integer(id.symbol);};
        integer(ids.size());for (const auto& id:ids) function(id);
        integer(references.size());for (const auto& row:references) {
            function(row.caller);function(row.target);integer(row.caller_instruction);
            integer(row.argument_count);integer(row.asynchronous);integer(static_cast<unsigned>(row.kind));
        }
        std::sort(exports.begin(),exports.end(),[](const auto& a,const auto& b) {
            return std::tie(a.module_context,a.link_name,a.overload)<std::tie(b.module_context,b.link_name,b.overload);
        });
        const auto string=[&](const std::string& value) {
            integer(value.size());crypto_hash_sha256_update(&state,
                reinterpret_cast<const unsigned char*>(value.data()),value.size());
        };
        integer(exports.size());for (const auto& item:exports) {
            string(item.module_context);string(item.link_name);integer(item.overload);function(item.target);
        }
        CheckedStorageUnitId identity;crypto_hash_sha256_final(&state,identity.digest.data());return identity;
    }
public:
    static std::optional<std::vector<CheckedStorageUnit::Owner>> capture(
        const CheckedComponentProgram& component, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error) {
        error.clear();
        const auto& source = component.source();
        if (!source) { error = "canonical unit capture has no checked source"; return {}; }
        if (const auto& catalog = source->storage_unit_catalog()) {
            std::vector<CheckedStorageUnit::Owner> units;
            if (!append_catalog(*catalog, units, limits, error) || !validate_export_projection(units, component, error)) return {};
            return units;
        }
        if (source->module_initialization() && source->storage_sources().empty()) {
            error="source graph capture requires its complete canonical unit catalog";return {};
        }
        if (!component.materialize_all_bodies_for_artifact(error)) return {};
        auto canonical_root = source->storage_sources().empty()
            ? canonical_tables(*source, error) : std::optional{snapshot(*source)};
        if (!canonical_root) return {};
        const auto& root = *canonical_root;
        std::vector<CheckedFunctionId> root_ids;
        const auto& closure = component.linked_program();
        CheckedPackageId fallback{};
        if (!closure) {
            auto wire = CheckedProgramTablesCodec::encode_unit(root, limits, error);
            if (!wire) return {};
            fallback = CheckedLinkedProgramCodec::package_id(*wire);
        }
        std::unordered_map<CheckedFunctionId, bool, CheckedFunctionIdHash> target_async;
        for (std::uint32_t i=0; i<root.functions_.size(); ++i) {
            const auto id = closure ? closure->function_identity(i) : std::optional<CheckedFunctionId>{{fallback,i}};
            if (!id || !target_async.emplace(*id,root.functions_[i].descriptor.asynchronous!=0).second) {
                error = "canonical unit capture has an incomplete root binding layout"; return {};
            }
            root_ids.push_back(*id);
        }
        std::vector<CheckedStorageUnit::Owner> units;
        const auto append = [&](const CheckedSourceProgram& leaf, std::vector<CheckedFunctionId> ids) {
            if (const auto& catalog = leaf.storage_unit_catalog()) {
                return append_catalog(*catalog, units, limits, error);
            }
            auto canonical = canonical_tables(leaf, error);
            if (!canonical) return false;
            auto tables = std::move(*canonical);
            if (ids.size()!=tables.functions_.size()) {
                error="canonical unit capture has mismatched leaf binding rows";return false;
            }
            if (tables.global_bindings_.empty() && !tables.globals_.empty()) {
                if (!leaf.semantic_function_identities().empty()) {
                    error = "named source unit lacks sealed global declaration identities"; return false;
                }
                // Anonymous embedding authors have no source declaration
                // catalog. Keep their data in that explicit fixture namespace.
                for (std::uint32_t local = 0; local < tables.globals_.size(); ++local)
                    tables.global_bindings_.push_back({{ids.front().package, local}, CheckedGlobalRole::Definition});
            }
            std::vector<CheckedFunctionRelocation> references;
            for (std::uint32_t caller=0; caller<tables.functions_.size(); ++caller) {
                auto& body=tables.functions_[caller];
                for (std::uint32_t i=0; i<body.instructions.size(); ++i) {
                    auto& op=body.instructions[i];
                    if (op.opcode!=VJ_CPP_OPCODE_CALL_DIRECT && op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID) continue;
                    const auto target=op.target_function<ids.size() ? std::optional{ids[op.target_function]}
                        : leaf.external_function_identity(op.target_function);
                    const auto shape=target ? target_async.find(*target) : target_async.end();
                    if (!target || shape==target_async.end()) {
                        error="canonical unit capture has no exact reference owner";return false;
                    }
                    references.push_back({ids[caller],*target,i,0,op.call_argument_count,shape->second,
                        op.opcode==VJ_CPP_OPCODE_FUNCTION_ID ? CheckedFunctionReferenceKind::FunctionValue
                            : CheckedFunctionReferenceKind::DirectCall});
                    if (op.target_function>=CheckedExecutionInstances::external_function_base) {
                        // Canonical symbolic transport does not encode an
                        // unrelated importer's physical function placement.
                        op.target_function=CheckedExecutionInstances::external_function_base;
                        if (op.opcode==VJ_CPP_OPCODE_FUNCTION_ID) op.immediate=op.target_function;
                    }
                }
            }
            std::vector<CheckedFunctionExport> exports;
            if (closure) {
                const std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> owned(ids.begin(), ids.end());
                for (const auto& item : closure->exports()) if (owned.contains(item.target)) exports.push_back(item);
            }
            auto identity=leaf.construction_identity();
            if (!identity) {
                if (!leaf.semantic_function_identities().empty()) {
                    error="named source unit has no sealed construction identity";return false;
                }
                identity=anonymous_identity(tables,ids,references,exports,limits,error);
                if (!identity) return false;
            }
            auto unit=CheckedStorageUnit::create(*identity,tables,std::move(ids),std::move(references),limits,error,
                std::move(exports),leaf.module_owner());
            if (!unit) return false;
            units.push_back(std::move(unit));return true;
        };
        if (source->storage_sources().empty()) {
            if (!append(*source,std::move(root_ids))) return {};
        } else {
            for (const auto& retained : source->storage_sources()) {
                if (!retained.program || !retained.layout) {
                    error = "canonical unit capture has an incomplete retained owner"; return {};
                }
                if (!append(*retained.program,retained.layout->body_order())) return {};
            }
        }
        if (units.empty() || units.size()>1024) {
            error="canonical unit capture exceeds catalog limits";return {};
        }
        if (!validate_export_projection(units, component, error)) return {};
        return units;
    }
};

} // namespace vj::engine::cpp
