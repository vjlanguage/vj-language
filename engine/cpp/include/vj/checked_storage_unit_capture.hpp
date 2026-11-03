#pragma once

#include "vj/checked_storage_unit_codec.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_linked_program_codec.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <algorithm>
#include <map>
#include <limits>
#include <memory_resource>
#include <stop_token>
#include <sodium.h>
#include <tuple>
#include <unordered_map>

namespace vj::engine::cpp {

// Compiler/artifact capture, never runtime execution. Artifact capture uses
// the shared publisher; private lowering retains its CFG pools in the capture.
class CheckedStorageUnitCapture final {
    using CapturedUnits = std::vector<CheckedStorageUnit::Owner,
        ComponentCandidateAllocator<CheckedStorageUnit::Owner>>;

    static CheckedProgramTables snapshot(const CheckedSourceProgram& source,
        const std::shared_ptr<ComponentCandidateMemory>& memory) {
        const auto publication = source.publication_view();
        return memory ? source.owned_tables().clone_function_rows_into(memory) : source.owned_tables();
    }
    static std::optional<CheckedProgramTables> canonical_tables(
        const CheckedSourceProgram& leaf, const CheckedComponentProgram& component,
        std::string& error, bool private_lowering = false, std::stop_token cancellation = {},
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
        auto tables = snapshot(leaf, memory);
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
        auto prefix = tables.literals_.prefix(base->literals);
        tables.literals_ = std::move(prefix);
        tables.captures_.resize(base->captures);
        tables.capture_types_.resize(base->captures);
        for (std::uint32_t i=0; i<tables.functions_.size(); ++i) {
            if (cancellation.stop_requested()) {
                error = "private capture cancelled"; return {};
            }
            if (!base->deferred[i]) continue;
            auto private_body = leaf.published_private_body_result(i);
            if (!private_body && private_lowering) {
                // Compiler workers have the stack required for CFG lowering.
                // Do not synchronously submit from a compiler worker: all
                // workers could otherwise wait for jobs in their own queue.
                CheckedExecutableBodyJobRegistry::Result lowered;
                if (CheckedComponentProgram::CompilerPool::on_compiler_worker()) {
                    lowered = leaf.lower_deferred_body_result(i, error);
                } else if (auto* pool = component.compiler_pool()) {
                    lowered = pool->submit([&leaf, i, &error, cancellation] {
                        if (cancellation.stop_requested()) {
                            error = "private capture cancelled";
                            return CheckedExecutableBodyJobRegistry::Result{nullptr, error, false, {}};
                        }
                        return leaf.lower_deferred_body_result(i, error);
                    });
                } else {
                    error = "private capture has no compiler worker with an admitted stack";
                    return {};
                }
                if (!lowered.succeeded()) return {};
                if (cancellation.stop_requested()) {
                    error = "private capture cancelled"; return {};
                }
                private_body = std::move(lowered);
            }
            if (!private_body || !private_body->succeeded() || !private_body->resources.coherent()) {
                error="canonical unit capture lacks the completed private body job";return {};
            }
            const auto& resources=private_body->resources;
            const CheckedProgramLiterals empty_literals;
            const auto captures = resources.captures
                ? std::span<const VjCppScalarCfgCapture>(*resources.captures) : std::span<const VjCppScalarCfgCapture>{};
            const auto capture_types = resources.capture_type_roots();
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
            tables.functions_[i]=memory ? body->body.clone_into(memory) : std::move(body->body);
        }
        return tables;
    }
    static bool append_catalog(const CheckedSourceProgram::StorageUnitCatalog& catalog,
        CapturedUnits& units,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::size_t& wire_bytes,std::size_t wire_limit,std::pmr::memory_resource* scratch) {
        if (catalog.empty() || catalog.size() > 1024 || units.size() > 1024 - catalog.size()) {
            error = "canonical unit capture exceeds catalog limits"; return false;
        }
        for (const auto& unit : catalog) {
            if (!unit) { error = "canonical unit capture has a null retained unit"; return false; }
            auto bounded=limits;
            if(wire_limit!=std::numeric_limits<std::size_t>::max()) {
                if(wire_bytes>wire_limit || wire_limit-wire_bytes<64){error="canonical unit capture exceeds aggregate wire budget";return false;}
                bounded.bytes=std::min(bounded.bytes,wire_limit-wire_bytes);
                bounded.types.bytes=std::min(bounded.types.bytes,bounded.bytes);
            }
            const auto wire=CheckedStorageUnitCodec::encode_scratch(*unit, bounded, error, scratch);
            if (!wire) return false;
            if(wire->size()>wire_limit-wire_bytes){error="canonical unit capture exceeds aggregate wire budget";return false;}
            wire_bytes+=wire->size();
        }
        units.insert(units.end(), catalog.begin(), catalog.end());
        return true;
    }
    static bool validate_export_projection(std::span<const CheckedStorageUnit::Owner> units,
        const CheckedComponentProgram& component, std::string& error,
        std::pmr::memory_resource* scratch) {
        std::pmr::map<std::array<std::uint8_t,32>,CheckedModuleOwner> modules{scratch};
        for (const auto& unit:units) if (const auto& owner=unit->module_owner()) {
            auto [at,inserted]=modules.emplace(owner->identity,*owner);
            if (!inserted && at->second!=*owner) {
                error="canonical module definitions conflict";return false;
            }
        }
        using ExportIdentity = std::tuple<std::string_view, std::string_view, std::uint32_t>;
        std::pmr::map<ExportIdentity, CheckedFunctionId> definitions{scratch};
        for (const auto& unit : units) for (const auto& item : unit->exports()) {
            const ExportIdentity identity{item.module_context, item.link_name, item.overload};
            auto [at, inserted] = definitions.emplace(identity, item.target);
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
            const auto found = definitions.find(ExportIdentity{item.module_context, item.link_name, item.overload});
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
        const auto string=[&](std::string_view value) {
            integer(value.size());crypto_hash_sha256_update(&state,
                reinterpret_cast<const unsigned char*>(value.data()),value.size());
        };
        integer(exports.size());for (const auto& item:exports) {
            string(item.module_context);string(item.link_name);integer(item.overload);function(item.target);
        }
        CheckedStorageUnitId identity;crypto_hash_sha256_final(&state,identity.digest.data());return identity;
    }
public:
    static std::optional<CapturedUnits> capture(
        const CheckedComponentProgram& component, const CheckedProgramTablesCodec::Limits& limits,
        std::string& error, bool private_lowering = false, std::stop_token cancellation = {},
        std::size_t wire_limit = std::numeric_limits<std::size_t>::max(),
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> retained_memory = {}) {
        error.clear();
        if (retained_memory && retained_memory.get()!=scratch) {
            error="candidate capture resource does not match retained owner";return {};
        }
        std::size_t wire_bytes=0;
        if (cancellation.stop_requested()) { error = "private capture cancelled"; return {}; }
        if(wire_limit!=std::numeric_limits<std::size_t>::max() && wire_limit<64){
            error="canonical unit capture exceeds aggregate wire budget";return {};
        }
        const auto& source = component.source();
        if (!source) { error = "canonical unit capture has no checked source"; return {}; }
        if (const auto& catalog = source->storage_unit_catalog()) {
            CapturedUnits units{ComponentCandidateAllocator<CheckedStorageUnit::Owner>{retained_memory}};
            if (!append_catalog(*catalog, units, limits, error,wire_bytes,wire_limit,scratch) ||
                !validate_export_projection({units.data(), units.size()}, component, error, scratch)) return {};
            if (cancellation.stop_requested()) { error = "private capture cancelled"; return {}; }
            return units;
        }
        if (source->module_initialization() && source->storage_sources().empty()) {
            error="source graph capture requires its complete canonical unit catalog";return {};
        }
        if (!private_lowering && !component.materialize_all_bodies_for_artifact(error)) return {};
        const bool single_owner=source->storage_sources().empty();
        const auto& closure = component.linked_program();
        std::optional<CheckedProgramTables> canonical_root;
        if(single_owner) {
            canonical_root=canonical_tables(*source, component, error, private_lowering, cancellation, retained_memory);
            if(!canonical_root)return {};
        } else if(!closure) {
            // Anonymous linked construction still needs the complete root wire
            // to derive its fallback package identity.
            canonical_root=snapshot(*source, retained_memory);
        }
        std::pmr::vector<std::uint8_t> root_async{scratch};
        if(!canonical_root) {
            // Only descriptor facts are needed here. Keep the publication
            // locks out of leaf capture and all subsequent construction.
            const auto publication=source->publication_view();
            const auto functions=source->functions();
            root_async.reserve(functions.size());
            for(const auto& function:functions)root_async.push_back(function.descriptor.asynchronous!=0);
        }
        std::vector<CheckedFunctionId> root_ids;
        CheckedPackageId fallback{};
        if (!closure) {
            auto bounded=limits;
            if(wire_limit!=std::numeric_limits<std::size_t>::max()){
                bounded.bytes=std::min(bounded.bytes,wire_limit);
                bounded.types.bytes=std::min(bounded.types.bytes,bounded.bytes);
            }
            auto wire = CheckedProgramTablesCodec::encode_unit(*canonical_root, bounded, error);
            if (!wire) return {};
            fallback = CheckedLinkedProgramCodec::package_id(*wire);
        }
        std::pmr::unordered_map<CheckedFunctionId, bool, CheckedFunctionIdHash> target_async{scratch};
        const auto root_count=canonical_root ? canonical_root->functions_.size() : root_async.size();
        for (std::uint32_t i=0; i<root_count; ++i) {
            const auto id = closure ? closure->function_identity(i) : std::optional<CheckedFunctionId>{{fallback,i}};
            const bool asynchronous=canonical_root ? canonical_root->functions_[i].descriptor.asynchronous!=0 : root_async[i]!=0;
            if (!id || !target_async.emplace(*id,asynchronous).second) {
                error = "canonical unit capture has an incomplete root binding layout"; return {};
            }
            if(single_owner)root_ids.push_back(*id);
        }
        CapturedUnits units{ComponentCandidateAllocator<CheckedStorageUnit::Owner>{retained_memory}};
        const auto append = [&](const CheckedSourceProgram& leaf, std::span<const CheckedFunctionId> ids) {
            if (cancellation.stop_requested()) { error = "private capture cancelled"; return false; }
            if (const auto& catalog = leaf.storage_unit_catalog()) {
                return append_catalog(*catalog, units, limits, error,wire_bytes,wire_limit,scratch);
            }
            // The single-source root is consumed exactly once, after the
            // root binding and target maps have finished reading it.
            auto canonical = &leaf == source.get() && single_owner
                ? std::move(canonical_root) : canonical_tables(leaf, component, error, private_lowering, cancellation, retained_memory);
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
            auto bounded=limits;
            if(wire_limit!=std::numeric_limits<std::size_t>::max()){
                if(wire_bytes>wire_limit || wire_limit-wire_bytes<64){error="canonical unit capture exceeds aggregate wire budget";return false;}
                bounded.bytes=std::min(bounded.bytes,wire_limit-wire_bytes);
                bounded.types.bytes=std::min(bounded.types.bytes,bounded.bytes);
            }
            auto identity=leaf.construction_identity();
            if (!identity) {
                if (!leaf.semantic_function_identities().empty()) {
                    error="named source unit has no sealed construction identity";return false;
                }
                identity=anonymous_identity(tables,ids,references,exports,bounded,error);
                if (!identity) return false;
            }
            std::vector<CheckedFunctionId> owned_ids(ids.begin(), ids.end());
            auto unit=CheckedStorageUnit::create_owned(*identity,std::move(tables),std::move(owned_ids),std::move(references),bounded,error,
                std::move(exports),leaf.module_owner(),retained_memory);
            if (!unit) return false;
            if(wire_limit!=std::numeric_limits<std::size_t>::max()){
                const auto wire=CheckedStorageUnitCodec::encode_scratch(*unit,bounded,error,scratch);
                if(!wire)return false;
                if(wire->size()>wire_limit-wire_bytes){error="canonical unit capture exceeds aggregate wire budget";return false;}
                wire_bytes+=wire->size();
            }
            units.push_back(std::move(unit));return true;
        };
        if (single_owner) {
            if (!append(*source,root_ids)) return {};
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
        if (!validate_export_projection({units.data(), units.size()}, component, error, scratch)) return {};
        if (cancellation.stop_requested()) { error = "private capture cancelled"; return {}; }
        return units;
    }
};

} // namespace vj::engine::cpp
