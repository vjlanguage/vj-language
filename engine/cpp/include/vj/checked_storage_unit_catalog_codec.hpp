#pragma once

#include "vj/checked_storage_unit_codec.hpp"
#include "vj/checked_module_initialization_codec.hpp"
#include <unordered_map>
#include <unordered_set>

namespace vj::engine::cpp {

// Canonical construction ownership. This is not an executable certificate;
// artifact admission must also verify its derived execution layout.
class CheckedStorageUnitCatalogCodec final {
    struct DigestHash final {
        std::size_t operator()(const std::array<std::uint8_t, 32>& digest) const noexcept {
            std::size_t value = 1469598103934665603ULL;
            for (const auto byte : digest) {
                value ^= byte;
                value *= 1099511628211ULL;
            }
            return value;
        }
    };
    static void append(std::vector<std::uint8_t>& bytes, std::uint64_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes, std::size_t at, unsigned width) {
        std::uint64_t value = 0;
        for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(bytes[at + i]) << (8 * i);
        return value;
    }
    static bool count_unit(const CheckedStorageUnit& unit, std::size_t& bodies, std::size_t& references,
        std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash>& identities,
        std::unordered_map<std::array<std::uint8_t,32>,CheckedModuleOwner,DigestHash>& modules,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        if (const auto& owner=unit.module_owner()) {
            auto [at,inserted]=modules.emplace(owner->identity,*owner);
            if (!inserted && at->second!=*owner) {
                error="persisted complete unit catalog has conflicting module generations";return false;
            }
        }
        if (bodies > limits.functions || unit.identities().size() > limits.functions - bodies ||
            references > limits.rows || unit.references().size() > limits.rows - references ||
            unit.exports().size() > limits.rows - references - unit.references().size()) {
            error = "complete unit catalog exceeds aggregate limits"; return false;
        }
        bodies += unit.identities().size(); references += unit.references().size() + unit.exports().size();
        for (const auto& id : unit.identities()) if (!identities.insert(id).second) {
            error = "persisted complete unit catalog overlaps or repeats an owner"; return false;
        }
        return true;
    }
    static constexpr std::size_t header_bytes=112;
    static constexpr std::size_t relocation_header_bytes=140;
    static constexpr std::size_t max_relocations=65536;
    static constexpr std::size_t max_relocation_path_bytes=4096;
    using ExecutionOrder = CheckedSourceProgram::ExecutionOrder;
    static void append_id(std::vector<std::uint8_t>& bytes, const CheckedFunctionId& id) {
        bytes.insert(bytes.end(),id.package.digest.begin(),id.package.digest.end());append(bytes,id.symbol,8);
    }
    static CheckedFunctionId read_id(std::span<const std::uint8_t> bytes,std::size_t at) {
        CheckedFunctionId id;std::copy_n(bytes.begin()+at,32,id.package.digest.begin());
        id.symbol=read(bytes,at+32,8);return id;
    }
    static bool validate_order(std::span<const CheckedStorageUnit::Owner> units,
        const CheckedPackageId& primary,const ExecutionOrder& order,std::string& error,
        const CheckedModuleInitializationGraph* graph=nullptr,const CheckedModuleOwner* root=nullptr) {
        std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> bodies,initializers;
        // Reserve from the authenticated unit cardinalities, not merely the
        // number of units. Catalogs commonly contain many bodies per unit;
        // sizing from units leaves the validation boundary rehashing while it
        // inserts identities. The limits and duplicate checks below remain the
        // authority; this only changes allocation timing.
        std::size_t body_count = 0;
        std::size_t initializer_count = 0;
        for (const auto& unit:units) {
            if (!unit || unit->identities().size() > SIZE_MAX - body_count ||
                unit->tables().initializers_.size() > SIZE_MAX - initializer_count) {
                error = "complete unit catalog order cardinality overflows";
                return false;
            }
            body_count += unit->identities().size();
            initializer_count += unit->tables().initializers_.size();
        }
        bodies.reserve(body_count);
        initializers.reserve(initializer_count);
        for (const auto& unit:units) {
            for (const auto& id:unit->identities()) bodies.insert(id);
            for (const auto row:unit->tables().initializers_)
                if (row>=unit->identities().size() || !initializers.insert(unit->identities()[row]).second) {
                    error="complete unit catalog repeats an initializer owner";return false;
                }
        }
        if (order.entry.package!=primary || !bodies.contains(order.entry)) {
            error="complete unit catalog has an unowned execution entry or wrong primary";return false;
        }
        if (graph && root) {
            const auto schedule=graph->schedule(*root,error);
            if (!schedule || !order.matches_initializers(std::span<const CheckedFunctionId>{*schedule})) {
                if (error.empty()) error="complete unit catalog schedule differs from its graph";
                return false;
            }
            for (const auto& unit:units)
                if (std::find(unit->identities().begin(),unit->identities().end(),order.entry)!=unit->identities().end())
                    return unit->module_owner() && graph->reaches(*root,*unit->module_owner(),error);
            error="complete unit catalog graph has no reachable entry owner";return false;
        }
        for (const auto& id:order.initializers) if (id==order.entry || initializers.erase(id)!=1) {
            error="complete unit catalog schedule changes its initializer owners";return false;
        }
        if (!initializers.empty()) {error="complete unit catalog schedule omits an initializer owner";return false;}
        return true;
    }
public:
    struct Decoded final {
        std::vector<CheckedStorageUnit::Owner> units;
        CheckedSourceProgram::StorageTypePathRelocations type_path_relocations;
        bool optimized = false;
        CheckedPackageId primary;
        std::optional<ExecutionOrder> order;
        std::optional<CheckedModuleInitializationCodec::Decoded> initialization;
    };
    static std::optional<std::vector<std::uint8_t>> encode(
        std::span<const CheckedStorageUnit::Owner> units, bool optimized,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::optional<CheckedPackageId> primary_owner = {}, const ExecutionOrder* execution_order = nullptr,
        const CheckedModuleInitializationBinding* initialization=nullptr,
        const CheckedSourceProgram::StorageTypePathRelocations* type_path_relocations=nullptr) {
        error.clear();
        if (units.empty() || units.size() > 1024 || !units.front() || limits.bytes < header_bytes) {
            error = "complete unit catalog has an invalid count or byte limit"; return {};
        }
        if (!primary_owner && units.front()->tables().entry_ >= units.front()->identities().size()) {
            error = "complete unit catalog requires an explicit primary package"; return {};
        }
        const auto primary = primary_owner ? *primary_owner
            : units.front()->identities()[units.front()->tables().entry_].package;
        std::size_t bodies = 0, references = 0;
        std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> identities;
        std::unordered_set<std::array<std::uint8_t,32>,DigestHash> unit_ids;
        unit_ids.reserve(units.size());
        std::unordered_map<std::array<std::uint8_t,32>,CheckedModuleOwner,DigestHash> modules;
        modules.reserve(units.size());
        std::size_t estimated_identities = 0;
        for (const auto& unit : units) {
            if (!unit || unit->identities().size() > limits.functions - estimated_identities) {
                estimated_identities = 0;
                break;
            }
            estimated_identities += unit->identities().size();
        }
        identities.reserve(estimated_identities);
        for (const auto& unit:units) {
            if (!unit) {error="complete unit catalog has a null owner";return {};}
            if (!unit_ids.insert(unit->identity().digest).second) {error="persisted complete unit catalog repeats a construction identity";return {};}
            if (!count_unit(*unit,bodies,references,identities,modules,limits,error)) return {};
        }
        if (std::none_of(identities.begin(),identities.end(),[&](const auto& id) {return id.package==primary;})) {
            error="complete construction catalog has an unowned primary package";return {};
        }
        std::optional<ExecutionOrder> order;
        if (execution_order) order=*execution_order;
        else if (units.front()->tables().entry_<units.front()->identities().size()) {
            order=ExecutionOrder{units.front()->identities()[units.front()->tables().entry_],{}};
            for (const auto& unit:units) for (const auto row:unit->tables().initializers_) {
                if (row>=unit->identities().size()) {error="complete unit catalog initializer exceeds its owner";return {};}
                order->initializers.push_back(unit->identities()[row]);
            }
        }
        using Relocation = CheckedSourceProgram::StorageTypePathRelocation;
        std::vector<std::pair<std::size_t,const Relocation*>> relocation_rows;
        std::size_t relocation_bytes = 0;
        if (type_path_relocations && !type_path_relocations->empty()) {
            auto checked = CheckedStorageUnit::type_path_maps(units, *type_path_relocations,
                initialization ? &initialization->graph() : nullptr, error);
            if (!checked || type_path_relocations->size() > max_relocations) return {};
            relocation_rows.reserve(type_path_relocations->size());
            for (const auto& row : *type_path_relocations) {
                const auto unit = std::find_if(units.begin(), units.end(), [&](const auto& candidate) {
                    return candidate->identity() == row.unit;
                });
                if (unit == units.end() || row.source_path.size() > max_relocation_path_bytes ||
                    row.installed_path.size() > max_relocation_path_bytes ||
                    row.source_path.find('\0') != std::string::npos ||
                    row.installed_path.find('\0') != std::string::npos ||
                    relocation_bytes > limits.bytes ||
                    relocation_header_bytes > limits.bytes - relocation_bytes ||
                    row.source_path.size() + row.installed_path.size() >
                        limits.bytes - relocation_bytes - relocation_header_bytes) {
                    error = "complete unit path relocation exceeds catalog limits";
                    return {};
                }
                relocation_bytes += relocation_header_bytes + row.source_path.size() + row.installed_path.size();
                relocation_rows.emplace_back(static_cast<std::size_t>(unit - units.begin()), &row);
            }
            std::sort(relocation_rows.begin(), relocation_rows.end(), [](const auto& left, const auto& right) {
                if (left.first != right.first) return left.first < right.first;
                return left.second->source_path < right.second->source_path;
            });
            for (std::size_t index = 1; index < relocation_rows.size(); ++index)
                if (relocation_rows[index - 1].first == relocation_rows[index].first &&
                    relocation_rows[index - 1].second->source_path == relocation_rows[index].second->source_path) {
                    error = "complete unit path relocation repeats a storage source";
                    return {};
                }
        }
        std::vector<std::uint8_t> graph_wire;
        if (initialization) {
            if (!order || order->entry!=initialization->entry()) {
                error="complete unit catalog lacks its graph-bound entry";return {};
            }
            auto canonical=CheckedStorageUnit::link(units,error,primary,&*order,
                &initialization->graph(),&initialization->root(),nullptr,nullptr,{},
                type_path_relocations);
            if (!canonical) return {};
            auto encoded=CheckedModuleInitializationCodec::encode(initialization->graph(),initialization->root(),error,limits.bytes);
            if (!encoded) return {};
            graph_wire=std::move(*encoded);
        }
        const auto initializer_count=order?order->initializers.size():0;
        if (initializer_count>limits.functions || initializer_count>(limits.bytes-header_bytes)/40 ||
            (order && !validate_order(units,primary,*order,error,
                initialization?&initialization->graph():nullptr,initialization?&initialization->root():nullptr))) {
            if (error.empty()) error="complete unit catalog schedule exceeds limits";return {};
        }
        std::vector<std::uint8_t> bytes;
        append(bytes,0x35554356,4);append(bytes,(optimized?1:0)|(order?2:0)|(initialization?4:0),4); // VCU5.
        append(bytes,units.size(),4);append(bytes,initializer_count,4);
        bytes.insert(bytes.end(),primary.digest.begin(),primary.digest.end());
        append_id(bytes,order?order->entry:CheckedFunctionId{});append(bytes,graph_wire.size(),8);
        append(bytes,initialization?initialization->graph().modules().size():0,4);
        append(bytes,relocation_rows.size(),4);append(bytes,relocation_bytes,8);
        if (order) for (const auto& id:order->initializers) append_id(bytes,id);
        if (initialization) for (const auto& row:initialization->graph().modules()) {
            if (bytes.size()>limits.bytes || limits.bytes-bytes.size()<96) {
                error="complete unit module projection exceeds byte limits";return {};
            }
            for (const auto* value:{&row.owner.package.digest,&row.owner.identity,&row.owner.generation})
                bytes.insert(bytes.end(),value->begin(),value->end());
        }
        if (bytes.size()>limits.bytes || graph_wire.size()>limits.bytes-bytes.size() ||
            relocation_bytes>limits.bytes-bytes.size()-graph_wire.size()) {
            error="complete unit graph section exceeds byte limits";return {};
        }
        bytes.insert(bytes.end(),graph_wire.begin(),graph_wire.end());
        for (const auto& [index, row] : relocation_rows) {
            append(bytes,index,4);
            bytes.insert(bytes.end(),row->unit.digest.begin(),row->unit.digest.end());
            for (const auto* value:{&row->target_owner.package.digest,
                                    &row->target_owner.identity,&row->target_owner.generation})
                bytes.insert(bytes.end(),value->begin(),value->end());
            append(bytes,row->source_path.size(),4);append(bytes,row->installed_path.size(),4);
            bytes.insert(bytes.end(),row->source_path.begin(),row->source_path.end());
            bytes.insert(bytes.end(),row->installed_path.begin(),row->installed_path.end());
        }
        for (const auto& unit:units) {
            auto wire=CheckedStorageUnitCodec::encode(*unit,limits,error);if (!wire) return {};
            if (bytes.size()>limits.bytes || limits.bytes-bytes.size()<8 || wire->size()>limits.bytes-bytes.size()-8) {
                error="complete unit catalog exceeds byte limits";return {};
            }
            append(bytes,wire->size(),8);bytes.insert(bytes.end(),wire->begin(),wire->end());
        }
        return bytes;
    }
    static std::optional<Decoded> decode(std::span<const std::uint8_t> bytes,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        const auto reject=[&]() -> std::optional<Decoded> {
            error="complete unit catalog framing is invalid or oversized";return {};
        };
        if (bytes.size()<header_bytes || bytes.size()>limits.bytes || read(bytes,0,4)!=0x35554356 ||
            read(bytes,4,4)>7) return reject();
        const auto count=read(bytes,8,4),initializers=read(bytes,12,4);
        const auto flags=read(bytes,4,4);
        const auto relocation_count=read(bytes,100,4),relocation_size=read(bytes,104,8);
        if (!count || count>1024 || initializers>limits.functions || initializers>(bytes.size()-header_bytes)/40) return reject();
        if (relocation_count>max_relocations ||
            (relocation_count==0)!=(relocation_size==0) ||
            relocation_count>relocation_size/relocation_header_bytes ||
            (relocation_count && !(flags&4))) return reject();
        if (!(flags&2) && (initializers || read_id(bytes,48)!=CheckedFunctionId{})) return reject();
        const auto graph_size=read(bytes,88,8),module_count=read(bytes,96,4);
        if ((flags&4) ? (!(flags&2) || !graph_size || !module_count || module_count>1024)
                      : (graph_size || module_count)) return reject();
        std::size_t at=header_bytes+static_cast<std::size_t>(initializers)*40;
        if (module_count>(bytes.size()-at)/96) return reject();
        std::vector<CheckedModuleOwner> projection;projection.reserve(static_cast<std::size_t>(module_count));
        for (std::uint64_t i=0;i<module_count;++i) {
            CheckedModuleOwner owner;
            for (auto* value:{&owner.package.digest,&owner.identity,&owner.generation}) {
                std::copy_n(bytes.begin()+at,32,value->begin());at+=32;
            }
            if (!owner.valid() || (!projection.empty() && !(projection.back().identity<owner.identity))) return reject();
            projection.push_back(owner);
        }
        if (graph_size>bytes.size()-at) return reject();
        const auto graph_wire=bytes.subspan(at,static_cast<std::size_t>(graph_size));at+=static_cast<std::size_t>(graph_size);
        if (relocation_size>bytes.size()-at) return reject();
        const auto relocation_wire=bytes.subspan(at,static_cast<std::size_t>(relocation_size));
        at+=static_cast<std::size_t>(relocation_size);
        using Relocation=CheckedSourceProgram::StorageTypePathRelocation;
        std::vector<std::pair<std::uint32_t,Relocation>> wire_relocations;
        wire_relocations.reserve(static_cast<std::size_t>(relocation_count));
        std::size_t relocation_at=0;
        for (std::uint64_t index=0;index<relocation_count;++index) {
            if (relocation_wire.size()-relocation_at<relocation_header_bytes) return reject();
            const auto unit_index=static_cast<std::uint32_t>(read(relocation_wire,relocation_at,4));
            Relocation row;
            std::copy_n(relocation_wire.begin()+relocation_at+4,32,row.unit.digest.begin());
            std::size_t field_at=relocation_at+36;
            for (auto* value:{&row.target_owner.package.digest,&row.target_owner.identity,
                              &row.target_owner.generation}) {
                std::copy_n(relocation_wire.begin()+field_at,32,value->begin());field_at+=32;
            }
            const auto source_size=read(relocation_wire,field_at,4);
            const auto target_size=read(relocation_wire,field_at+4,4);
            field_at+=8;
            if (!source_size || !target_size || source_size>max_relocation_path_bytes ||
                target_size>max_relocation_path_bytes ||
                source_size+target_size>relocation_wire.size()-field_at) return reject();
            row.source_path.assign(reinterpret_cast<const char*>(relocation_wire.data()+field_at),
                static_cast<std::size_t>(source_size));field_at+=static_cast<std::size_t>(source_size);
            row.installed_path.assign(reinterpret_cast<const char*>(relocation_wire.data()+field_at),
                static_cast<std::size_t>(target_size));field_at+=static_cast<std::size_t>(target_size);
            if (unit_index>=count || row.source_path.find('\0')!=std::string::npos ||
                row.installed_path.find('\0')!=std::string::npos ||
                (!wire_relocations.empty() &&
                 (wire_relocations.back().first>unit_index ||
                  (wire_relocations.back().first==unit_index &&
                   wire_relocations.back().second.source_path>=row.source_path)))) return reject();
            wire_relocations.emplace_back(unit_index,std::move(row));
            relocation_at=field_at;
        }
        if (relocation_at!=relocation_wire.size()) return reject();
        if (count>(bytes.size()-at)/8) return reject();
        std::vector<std::span<const std::uint8_t>> records;records.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i=0;i<count;++i) {
            if (bytes.size()-at<8) return reject();
            const auto size=read(bytes,at,8);at+=8;
            if (!size || size>bytes.size()-at) return reject();
            records.push_back(bytes.subspan(at,static_cast<std::size_t>(size)));at+=static_cast<std::size_t>(size);
        }
        if (at!=bytes.size()) return reject();
        Decoded result;result.optimized=(flags&1)!=0;
        std::copy_n(bytes.begin()+16,32,result.primary.digest.begin());
        if (flags&2) {
            result.order=ExecutionOrder{read_id(bytes,48),{}};
            result.order->initializers.reserve(static_cast<std::size_t>(initializers));
            for (std::uint64_t i=0;i<initializers;++i) result.order->initializers.push_back(read_id(bytes,header_bytes+i*40));
        }
        result.units.reserve(static_cast<std::size_t>(count));
        std::size_t bodies=0,references=0;
        std::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> identities;
        std::unordered_set<std::array<std::uint8_t,32>,DigestHash> unit_ids;
        unit_ids.reserve(static_cast<std::size_t>(count));
        std::unordered_map<std::array<std::uint8_t,32>,CheckedModuleOwner,DigestHash> modules;
        modules.reserve(static_cast<std::size_t>(count));
        // Record framing exposes each unit's bounded body count before the
        // full decode. Use that count as a capacity hint so large catalogs do
        // not repeatedly rehash the identity set. A malformed header leaves
        // the hint empty; the authoritative decoder still owns rejection.
        std::size_t estimated_identities = 0;
        for (const auto record : records) {
            if (record.size() < 24 || read(record, 0, 4) != 0x35555356 ||
                (read(record, 4, 4) != 5 && read(record, 4, 4) != 6)) continue;
            const auto body_count = read(record, 16, 4);
            if (body_count > limits.functions || body_count > limits.functions - estimated_identities) {
                estimated_identities = 0;
                break;
            }
            estimated_identities += static_cast<std::size_t>(body_count);
        }
        identities.reserve(estimated_identities);
        for (const auto record:records) {
            auto unit=CheckedStorageUnitCodec::decode(record,limits,error);
            if (!unit || !count_unit(*unit,bodies,references,identities,modules,limits,error)) return {};
            if (!unit_ids.insert(unit->identity().digest).second) {error="persisted complete unit catalog repeats a construction identity";return {};}
            result.units.push_back(std::move(unit));
        }
        if (std::none_of(identities.begin(),identities.end(),[&](const auto& id) {return id.package==result.primary;})) {
            error="complete construction catalog has an unowned primary package";return {};
        }
        if (flags&4) {
            CheckedLinkedProgramMetadata metadata;
            for (const auto& owner:projection) {
                if (!metadata.contains_package(owner.package) && !metadata.add_package(owner.package,error)) return {};
                if (!metadata.add_module_owner(owner,error)) return {};
            }
            std::vector<CheckedInitializerOwner> authority;
            for (const auto& unit:result.units) {
                const auto& owner=unit->module_owner();
                if (!owner || !metadata.module_owner(owner->identity) || *metadata.module_owner(owner->identity)!=*owner) return reject();
                for (const auto& id:unit->identities())
                    if (!metadata.contains_package(id.package) || !metadata.add_body(id,error)) return {};
                for (const auto row:unit->tables().initializers_) {
                    if (row>=unit->identities().size()) return reject();
                    authority.push_back({unit->identities()[row],*owner});
                }
            }
            result.initialization=CheckedModuleInitializationCodec::decode(graph_wire,authority,metadata,error,limits.bytes);
            if (!result.initialization) return {};
        }
        result.type_path_relocations.reserve(wire_relocations.size());
        for (auto& [index,row] : wire_relocations) {
            if (index>=result.units.size() || result.units[index]->identity()!=row.unit) return reject();
            result.type_path_relocations.push_back(std::move(row));
        }
        if (!CheckedStorageUnit::type_path_maps(result.units,result.type_path_relocations,
                result.initialization?&result.initialization->graph:nullptr,error)) return {};
        if (result.order && !validate_order(result.units,result.primary,*result.order,error,
            result.initialization?&result.initialization->graph:nullptr,
            result.initialization?&result.initialization->root:nullptr)) return {};
        return result;
    }
};

} // namespace vj::engine::cpp
