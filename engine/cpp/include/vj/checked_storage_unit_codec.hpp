#pragma once

#include "vj/checked_storage_unit.hpp"
#include <algorithm>
#include <memory_resource>
#include <type_traits>

namespace vj::engine::cpp {

// VSU5 carries construction identity and an optional immutable module witness.
// VSU6 additionally carries the canonical global-owner authority selected by
// checked construction. VSU5 remains readable and is emitted for units that
// use the legacy derived-definition authority; explicit authority must use
// VSU6 so it cannot be lost across artifact transport.
// Integrity/provenance belong to the artifact; units permit no execution alone.
class CheckedStorageUnitCodec final {
    friend class CheckedStorageUnitCapture;
    template<class Bytes>
    static void append(Bytes& bytes, std::uint64_t value, unsigned width) {
        for (unsigned i=0; i<width; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (8*i)));
    }
    static std::uint64_t read(std::span<const std::uint8_t> bytes, std::size_t offset, unsigned width) {
        std::uint64_t value=0;
        for (unsigned i=0; i<width; ++i) value |= std::uint64_t(bytes[offset+i]) << (8*i);
        return value;
    }
public:
    static std::optional<std::vector<std::uint8_t>> encode(const CheckedStorageUnit& unit,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
        return encode_impl(unit, limits, error, scratch);
    }
private:
    static std::optional<std::pmr::vector<std::uint8_t>> encode_scratch(const CheckedStorageUnit& unit,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch) {
        return encode_impl<std::pmr::vector<std::uint8_t>>(unit, limits, error, scratch);
    }
    static std::optional<std::size_t> encoded_size(const CheckedStorageUnit& unit,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
        error.clear();
        auto budget = CheckedStorageUnit::table_budget(unit.exports(), limits, error);
        if (!budget) return {};
        if (unit.validated_within_default_table_bounds_ && unit.table_wire_built_from_checked_tables_ &&
            limits_allow_only_a_narrower_wire_budget(limits))
            return envelope_size(unit, unit.wire().size(), limits, error);
        const auto matches = CheckedProgramTablesCodec::matches_unit(
            unit.tables(), *budget, error, unit.wire(), scratch);
        if (!matches) return {};
        if (!*matches) {
            error = "canonical storage unit table wire differs from its checked tables";
            return {};
        }
        return envelope_size(unit, unit.wire().size(), limits, error);
    }
    static std::optional<std::size_t> envelope_size(const CheckedStorageUnit& unit,
        std::size_t table_size, const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        std::size_t size = 64;
        const auto add = [&](std::size_t count, std::size_t width) {
            if (size > limits.bytes || count > (limits.bytes - size) / width) return false;
            size += count * width;
            return true;
        };
        const bool explicit_authority = unit.has_explicit_global_authority_;
        if (unit.identities().size() > limits.functions || unit.references().size() > limits.rows ||
            unit.exports().size() > 65536 || unit.exports().size() > limits.rows - unit.references().size() ||
            !add(table_size, 1) || !add(unit.identities().size(), 40) || !add(unit.references().size(), 56) ||
            (unit.module_owner() && !add(1, 96)) ||
            (explicit_authority && (!add(8, 1) || !add(unit.canonical_global_owners().size(), 40)))) {
            error = "complete storage unit wire exceeds limits";
            return {};
        }
        for (const auto& item : unit.exports())
            if (!add(16, 1) || !add(item.module_context.size(), 1) || !add(item.link_name.size(), 1)) {
                error = "complete storage unit exports exceed byte limits";
                return {};
            }
        return size;
    }
    static bool limits_allow_only_a_narrower_wire_budget(
        const CheckedProgramTablesCodec::Limits& limits) noexcept {
        const CheckedProgramTablesCodec::Limits defaults{};
        return limits.bytes <= defaults.bytes &&
            limits.string_bytes == defaults.string_bytes &&
            limits.functions == defaults.functions && limits.rows == defaults.rows &&
            limits.values == defaults.values && limits.locals == defaults.locals &&
            limits.types.bytes == std::min(defaults.types.bytes, limits.bytes) &&
            limits.types.nodes == defaults.types.nodes && limits.types.roots == defaults.types.roots &&
            limits.types.edges == defaults.types.edges && limits.types.names == defaults.types.names &&
            limits.types.string_bytes == defaults.types.string_bytes;
    }
    template<class ByteVector = std::vector<std::uint8_t>>
    static std::optional<ByteVector> encode_impl(const CheckedStorageUnit& unit,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch) {
        error.clear();
        auto budget=CheckedStorageUnit::table_budget(unit.exports(),limits,error); if (!budget) return {};
        auto table_wire=CheckedProgramTablesCodec::encode_unit_scratch(unit.tables(),*budget,error,scratch);
        if (!table_wire) return {};
        const auto size = envelope_size(unit, table_wire->size(), limits, error);
        if (!size) return {};
        const bool explicit_authority = unit.has_explicit_global_authority_;
        const unsigned version = explicit_authority ? 6u : 5u;
        ByteVector bytes = [&] {
            if constexpr (std::is_same_v<ByteVector, std::pmr::vector<std::uint8_t>>) return ByteVector{scratch};
            else return ByteVector{};
        }();
        bytes.reserve(*size);
        append(bytes,0x35555356,4);append(bytes,version,4);
        append(bytes,table_wire->size(),8);append(bytes,unit.identities().size(),4);append(bytes,unit.references().size(),4);
        append(bytes,unit.exports().size(),4);append(bytes,(unit.module_owner()?1u:0u)|(explicit_authority?2u:0u),4);
        const auto identity=unit.identity();
        bytes.insert(bytes.end(),identity.digest.begin(),identity.digest.end());
        bytes.insert(bytes.end(),table_wire->begin(),table_wire->end());
        std::pmr::unordered_map<CheckedFunctionId,std::uint32_t,CheckedFunctionIdHash> slots{scratch};
        for (std::uint32_t i=0; i<unit.identities().size(); ++i) {
            const auto& id=unit.identities()[i];slots.emplace(id,i);
            bytes.insert(bytes.end(),id.package.digest.begin(),id.package.digest.end());append(bytes,id.symbol,8);
        }
        for (const auto& reference : unit.references()) {
            append(bytes,slots.at(reference.caller),4);
            bytes.insert(bytes.end(),reference.target.package.digest.begin(),reference.target.package.digest.end());
            append(bytes,reference.target.symbol,8);append(bytes,reference.caller_instruction,4);
            append(bytes,reference.argument_count,4);append(bytes,reference.asynchronous?1:0,1);
            append(bytes,static_cast<std::uint8_t>(reference.kind),1);append(bytes,0,2);
        }
        for (const auto& item:unit.exports()) {
            append(bytes,item.module_context.size(),4);bytes.insert(bytes.end(),item.module_context.begin(),item.module_context.end());
            append(bytes,item.link_name.size(),4);bytes.insert(bytes.end(),item.link_name.begin(),item.link_name.end());
            append(bytes,item.overload,4);append(bytes,slots.at(item.target),4);
        }
        if (explicit_authority) {
            append(bytes,unit.canonical_global_owners().size(),4); append(bytes,0,4);
            for (const auto& id:unit.canonical_global_owners()) {
                bytes.insert(bytes.end(),id.package.digest.begin(),id.package.digest.end());
                append(bytes,id.symbol,8);
            }
        }
        if (const auto& owner=unit.module_owner()) {
            for (const auto* value:{&owner->package.digest,&owner->identity,&owner->generation})
                bytes.insert(bytes.end(),value->begin(),value->end());
        }
        return bytes;
    }
public:
    static CheckedStorageUnit::Owner decode(std::span<const std::uint8_t> bytes,
        const CheckedProgramTablesCodec::Limits& limits, std::string& error) {
        error.clear();
        const auto reject = [&]() -> CheckedStorageUnit::Owner {
            error="complete storage unit wire is invalid or oversized";return {};
        };
        if (bytes.size()<64 || bytes.size()>limits.bytes || read(bytes,0,4)!=0x35555356 ||
            (read(bytes,4,4)!=5 && read(bytes,4,4)!=6)) return reject();
        const auto version=read(bytes,4,4);
        const auto flags=read(bytes,28,4);
        if (flags>3) return reject();
        const auto owned_module=(flags&1)!=0, explicit_authority=(flags&2)!=0;
        if (version==5 && explicit_authority) return reject();
        const std::size_t header_size=64;
        if (bytes.size()<header_size || (owned_module && bytes.size()<header_size+96)) return reject();
        std::vector<CheckedGlobalId> canonical_global_owners;
        const auto payload_end=bytes.size()-(owned_module?96:0);
        CheckedStorageUnitId identity;std::copy_n(bytes.begin()+32,32,identity.digest.begin());
        if (!identity.valid()) return reject();
        const auto table_size=read(bytes,8,8), bodies=read(bytes,16,4), references=read(bytes,20,4), exported=read(bytes,24,4);
        if (table_size>payload_end-64 || !bodies || bodies>limits.functions || references>limits.rows ||
            exported>65536 || exported>limits.rows-references) return reject();
        std::size_t cursor=header_size+static_cast<std::size_t>(table_size);
        if (bodies>(payload_end-cursor)/40) return reject();
        const auto references_start=cursor+static_cast<std::size_t>(bodies)*40;
        if (references>(payload_end-references_start)/56) return reject();
        const auto exports_start=references_start+static_cast<std::size_t>(references)*56;
        if (exported>(payload_end-exports_start)/16) return reject();
        std::vector<CheckedFunctionId> identities;identities.reserve(static_cast<std::size_t>(bodies));
        for (std::uint64_t i=0; i<bodies; ++i) {
            CheckedFunctionId id;std::copy_n(bytes.begin()+cursor,32,id.package.digest.begin());cursor+=32;
            id.symbol=read(bytes,cursor,8);cursor+=8;identities.push_back(id);
        }
        std::vector<CheckedFunctionRelocation> rows;rows.reserve(static_cast<std::size_t>(references));
        for (std::uint64_t i=0; i<references; ++i) {
            const auto caller=read(bytes,cursor,4);cursor+=4;
            CheckedFunctionRelocation row;
            std::copy_n(bytes.begin()+cursor,32,row.target.package.digest.begin());cursor+=32;
            row.target.symbol=read(bytes,cursor,8);cursor+=8;
            row.caller_instruction=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            row.argument_count=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto asynchronous=read(bytes,cursor,1),kind=read(bytes,cursor+1,1),reserved=read(bytes,cursor+2,2);cursor+=4;
            if (caller>=identities.size() || asynchronous>1 || kind>1 || reserved) return reject();
            row.caller=identities[caller];row.asynchronous=asynchronous!=0;
            row.kind=static_cast<CheckedFunctionReferenceKind>(kind);rows.push_back(row);
        }
        std::vector<CheckedFunctionExport> exports;exports.reserve(static_cast<std::size_t>(exported));
        std::size_t string_bytes=0;
        const auto string = [&](auto& result, bool context) {
            if (payload_end-cursor<4) return false;
            const auto size=read(bytes,cursor,4);cursor+=4;
            if ((context ? size!=64 : (!size || size>65536)) || size>payload_end-cursor ||
                string_bytes>limits.string_bytes || size>limits.string_bytes-string_bytes) return false;
            result.assign(reinterpret_cast<const char*>(bytes.data()+cursor),static_cast<std::size_t>(size));
            cursor+=static_cast<std::size_t>(size);string_bytes+=static_cast<std::size_t>(size);return true;
        };
        for (std::uint64_t i=0;i<exported;++i) {
            CheckedFunctionExport item;
            if (!string(item.module_context,true) || !string(item.link_name,false) || payload_end-cursor<8) return reject();
            item.overload=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto target=read(bytes,cursor,4);cursor+=4;
            if (target>=identities.size()) return reject();
            item.target=identities[target];exports.push_back(std::move(item));
        }
        if (explicit_authority) {
            if (version!=6 || payload_end-cursor<8) return reject();
            const auto count=read(bytes,cursor,4), reserved=read(bytes,cursor+4,4); cursor+=8;
            if (reserved || count>limits.rows || count>(payload_end-cursor)/40) return reject();
            canonical_global_owners.reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i=0;i<count;++i) {
                CheckedGlobalId id; std::copy_n(bytes.begin()+cursor,32,id.package.digest.begin()); cursor+=32;
                id.symbol=read(bytes,cursor,8); cursor+=8; canonical_global_owners.push_back(id);
            }
        }
        if (cursor!=payload_end) return reject();
        std::optional<CheckedModuleOwner> module_owner;
        if (owned_module) {
            module_owner.emplace();
            for (auto* value:{&module_owner->package.digest,&module_owner->identity,&module_owner->generation}) {
                std::copy_n(bytes.begin()+cursor,32,value->begin());cursor+=32;
            }
        }
        auto budget=CheckedStorageUnit::table_budget(exports,limits,error);if (!budget) return {};
        const std::size_t table_offset=header_size;
        auto tables=CheckedProgramTablesCodec::decode(bytes.subspan(table_offset,static_cast<std::size_t>(table_size)),*budget,error);
        if (!tables) return {};
        if (tables->functions_.size()!=bodies) return reject();
        // CheckedStorageUnit::wire_ is the canonical program-table wire used
        // by create() and same_generation(). The VSU5 envelope is transport
        // framing and must not become part of the unit's construction identity.
        std::pmr::vector<std::uint8_t> wire(bytes.begin()+table_offset,
            bytes.begin()+table_offset+static_cast<std::size_t>(table_size), std::pmr::new_delete_resource());
        return CheckedStorageUnit::create_decoded(identity,std::move(*tables),std::move(wire),
            std::move(identities),std::move(rows),limits,error,std::move(exports),module_owner,
            explicit_authority ? std::optional<std::vector<CheckedGlobalId>>(std::move(canonical_global_owners)) : std::nullopt);
    }
};

} // namespace vj::engine::cpp
