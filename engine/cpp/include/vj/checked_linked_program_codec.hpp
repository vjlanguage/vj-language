#pragma once

#include "vj/checked_linked_program.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_module_initialization_codec.hpp"
#include <bit>
#include <cstring>
#include <span>

namespace vj::engine::cpp {

// One strict VJLK10 layout records module generations, package/symbol identities and typed direct-
// call or function-value references for the complete checked closure.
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
        const CheckedComponentProgram& component, const CheckedPackageId& package, std::string& error) {
        error.clear();
        const auto source=component.source(); const auto functions=component.functions();
        if (!source || functions.empty() || functions.size()>65536) {
            error="linked artifact has no bounded canonical body owner"; return {};
        }
        const auto& linked=component.linked_program();
        std::vector<CheckedPackageId> packages;
        std::unordered_map<CheckedPackageId,std::uint32_t,CheckedPackageIdHash> package_indices;
        const auto primary = component.primary_package_unit() ? component.primary_package_unit()->identity() : package;
        packages.push_back(primary); package_indices.emplace(primary, 0);
        for (const auto& unit : component.package_catalog()) {
            if (!unit || std::none_of(unit->identity().digest.begin(), unit->identity().digest.end(),
                    [](std::uint8_t byte) { return byte != 0; })) {
                error = "linked artifact package registry contains an invalid capability";
                return {};
            }
            if (!package_indices.contains(unit->identity())) {
                package_indices.emplace(unit->identity(), static_cast<std::uint32_t>(packages.size()));
                packages.push_back(unit->identity());
            }
        }
        std::vector<CheckedFunctionId> identities;
        for (std::uint32_t index=0;index<functions.size();++index) {
            auto id=linked ? linked->function_identity(index) : std::optional<CheckedFunctionId>{{package,index}};
            if (!id) { error="linked artifact lacks a canonical function identity"; return {}; }
            identities.push_back(*id);
            if (!package_indices.contains(id->package)) {
                package_indices.emplace(id->package,static_cast<std::uint32_t>(packages.size()));packages.push_back(id->package);
            }
        }
        if (source->module_initialization() && linked) {
            auto modules=linked->module_owners();
            std::sort(modules.begin(),modules.end(),[](const auto& a,const auto& b) {return a.identity<b.identity;});
            for (const auto& owner:modules) if (!package_indices.contains(owner.package)) {
                package_indices.emplace(owner.package,static_cast<std::uint32_t>(packages.size()));packages.push_back(owner.package);
            }
        }
        if (packages.size()>1024) { error="linked artifact package catalog exceeds limits"; return {}; }
        std::uint32_t primary_count=0;
        for (const auto& id : identities) if (id.package == primary) ++primary_count;
        if (!primary_count) { error="linked artifact primary owner has no body"; return {}; }
        std::vector<CheckedFunctionRelocation> references;
        const auto signatures=source->function_signature_indices();
        for (std::uint32_t caller=0;caller<functions.size();++caller) {
            const auto body=component.executable_body(caller);
            if (!body) { error="linked artifact lacks a complete canonical body"; return {}; }
            for (std::uint32_t index=0;index<body->instructions.size();++index) {
                const auto& op=body->instructions[index];
                if (op.opcode!=VJ_CPP_OPCODE_CALL_DIRECT && op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID) continue;
                const auto target=op.target_function;
                if (target>=identities.size() || target>=signatures.size() || !signatures[target] ||
                    (op.opcode==VJ_CPP_OPCODE_FUNCTION_ID && op.immediate!=target)) {
                    error="linked artifact reference has no resolved canonical target"; return {};
                }
                const auto target_body=component.executable_body(target);
                if (!target_body) { error="linked artifact reference target is incomplete"; return {}; }
                const auto signature=signatures[target];
                references.push_back({identities[caller],identities[target],index,signature,op.call_argument_count,
                    target_body->descriptor.asynchronous!=0,op.opcode==VJ_CPP_OPCODE_FUNCTION_ID
                    ? CheckedFunctionReferenceKind::FunctionValue : CheckedFunctionReferenceKind::DirectCall});
            }
        }
        if (references.size()>4*1024*1024) { error="linked artifact reference catalog exceeds limits"; return {}; }
        std::vector<std::uint8_t> bytes;
        const auto module_count=linked?linked->module_owners().size():0;
        if (module_count>1024) {error="linked artifact module catalog exceeds limits";return {};}
        append(bytes,0x4b4c4a56,4);append(bytes,10,4);
        bytes.insert(bytes.end(),packages.front().digest.begin(),packages.front().digest.end());
        append(bytes,packages.size(),4);append(bytes,module_count,4);
        for (const auto& id:packages) bytes.insert(bytes.end(),id.digest.begin(),id.digest.end());
        append(bytes,primary_count,4);append(bytes,identities.size(),4);
        for (const auto& id:identities) { append(bytes,package_indices.at(id.package),4);append(bytes,id.symbol,8); }
        append(bytes,references.size(),4);
        for (const auto& ref:references) {
            append(bytes,package_indices.at(ref.caller.package),4);append(bytes,ref.caller.symbol,8);
            append(bytes,package_indices.at(ref.target.package),4);append(bytes,ref.target.symbol,8);
            append(bytes,ref.caller_instruction,4);append(bytes,ref.signature_word,4);append(bytes,ref.argument_count,4);
            append(bytes,ref.asynchronous?1:0,1);append(bytes,static_cast<std::uint8_t>(ref.kind),1);append(bytes,0,2);
        }
        const auto exports = linked ? linked->exports().size() : 0;
        if (exports > 65536) { error = "linked artifact export catalog exceeds limits"; return {}; }
        append(bytes,exports,4);
        if (linked) for (const auto& item : linked->exports()) {
            if (!package_indices.contains(item.target.package) || item.module_context.size()!=64 ||
                item.link_name.empty() || item.link_name.size()>65536) {
                error = "linked artifact export owner is invalid"; return {};
            }
            const auto string = [&](std::string_view value) {
                append(bytes,value.size(),4); bytes.insert(bytes.end(),value.begin(),value.end());
            };
            string(item.module_context); string(item.link_name);
            append(bytes,item.overload,4); append(bytes,package_indices.at(item.target.package),4);
            append(bytes,item.target.symbol,8);
        }
        if (linked) {
            auto modules=linked->module_owners();
            std::sort(modules.begin(),modules.end(),[](const auto& a,const auto& b) {return a.identity<b.identity;});
            for (const auto& owner:modules) {
                if (!owner.valid() || !package_indices.contains(owner.package)) {
                    error="linked artifact module has no valid package owner";return {};
                }
                for (const auto* value:{&owner.package.digest,&owner.identity,&owner.generation})
                    bytes.insert(bytes.end(),value->begin(),value->end());
            }
        }
        std::vector<std::uint8_t> graph_wire;
        if (const auto& binding=source->module_initialization()) {
            if (!source->linked_metadata() || !binding->matches_metadata(*source->linked_metadata(),error)) return {};
            auto wire=CheckedModuleInitializationCodec::encode(binding->graph(),binding->root(),error);
            if (!wire) return {};
            graph_wire=std::move(*wire);
        }
        bytes.insert(bytes.end(),graph_wire.begin(),graph_wire.end());append(bytes,graph_wire.size(),8);
        return bytes;
    }

    static std::optional<std::shared_ptr<const CheckedLinkedProgramMetadata>> decode(
        std::span<const std::uint8_t> bytes,std::string& error,
        std::optional<CheckedPackageId> expected_package=std::nullopt,
        std::shared_ptr<const CheckedModuleInitializationBinding> initialization={}) {
        error.clear();
        if (bytes.size()<56 || read(bytes,0,4)!=0x4b4c4a56 || read(bytes,4,4)!=10) {
            error="linked artifact metadata header is invalid";return {};
        }
        const auto graph_size=read(bytes,bytes.size()-8,8);
        if (graph_size>bytes.size()-56 || bool(graph_size)!=bool(initialization)) {
            error="linked artifact graph projection requires identical derived authority";return {};
        }
        const auto graph_at=bytes.size()-8-static_cast<std::size_t>(graph_size);
        if (initialization) {
            auto wire=CheckedModuleInitializationCodec::encode(initialization->graph(),initialization->root(),error);
            if (!wire || wire->size()!=graph_size || !std::equal(wire->begin(),wire->end(),bytes.begin()+graph_at)) {
                error="linked artifact graph projection differs from its complete-unit derivation";return {};
            }
        }
        CheckedPackageId primary;std::copy_n(bytes.begin()+8,32,primary.digest.begin());
        if (expected_package && *expected_package!=primary) { error="linked artifact package identity differs from its stable sections";return {}; }
        const auto package_count=read(bytes,40,4);
        const auto module_count=read(bytes,44,4);
        if (module_count>1024 || module_count>(graph_at-48)/96) {
            error="linked artifact module catalog is invalid";return {};
        }
        const auto payload_end=graph_at-static_cast<std::size_t>(module_count)*96;
        if (!package_count || package_count>1024 || package_count>(payload_end-48)/32) {
            error="linked artifact package catalog is invalid";return {};
        }
        std::size_t cursor=48;
        std::vector<CheckedPackageId> packages(static_cast<std::size_t>(package_count));
        auto metadata=std::make_shared<CheckedLinkedProgramMetadata>();
        for (auto& id:packages) {
            std::copy_n(bytes.begin()+cursor,32,id.digest.begin());cursor+=32;
            if (!metadata->add_package(id,error)) return {};
        }
        if (packages.front()!=primary || payload_end-cursor<8) { error="linked artifact primary owner is invalid";return {}; }
        const auto primary_count=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
        const auto body_count=read(bytes,cursor,4);cursor+=4;
        if (!body_count || body_count>65536 || !primary_count || primary_count>body_count || body_count>(payload_end-cursor)/12) {
            error="linked artifact body catalog is invalid";return {};
        }
        for (std::uint64_t n=0;n<body_count;++n) {
            const auto owner=read(bytes,cursor,4);cursor+=4;const auto symbol=read(bytes,cursor,8);cursor+=8;
            if (owner>=packages.size() || !metadata->add_body({packages[owner],symbol},error)) {
                if (error.empty()) error="linked artifact body owner is outside its bounded catalog"; return {};
            }
        }
        std::unordered_map<CheckedPackageId,std::uint32_t,CheckedPackageIdHash> body_counts;
        for (const auto& id:metadata->body_order()) ++body_counts[id.package];
        for (const auto& package:packages) {
            const auto count=body_counts[package];
            if (!count && !initialization) { error="linked artifact package has no body";return {}; }

        }
        std::uint32_t actual_primary_count=0;
        for (const auto& id:metadata->body_order()) if (id.package==primary) ++actual_primary_count;
        if (actual_primary_count!=primary_count) { error="linked artifact primary body count is invalid";return {}; }
        if (payload_end-cursor<4) { error="linked artifact reference count is truncated";return {}; }
        const auto count=read(bytes,cursor,4);cursor+=4;
        if (count>4*1024*1024 || count>(payload_end-cursor)/40) { error="linked artifact reference catalog is invalid";return {}; }
        for (std::uint64_t n=0;n<count;++n) {
            const auto caller=read(bytes,cursor,4);cursor+=4;const auto caller_symbol=read(bytes,cursor,8);cursor+=8;
            const auto target=read(bytes,cursor,4);cursor+=4;const auto target_symbol=read(bytes,cursor,8);cursor+=8;
            const auto instruction=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto signature=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto arguments=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto async=read(bytes,cursor,1),kind=read(bytes,cursor+1,1),reserved=read(bytes,cursor+2,2);cursor+=4;
            if (caller>=packages.size() || target>=packages.size() || async>1 || kind>1 || reserved ||
                !metadata->add_relocation({{packages[caller],caller_symbol},{packages[target],target_symbol},instruction,signature,arguments,
                    async!=0,static_cast<CheckedFunctionReferenceKind>(kind)},error)) {
                if (error.empty()) error="linked artifact reference shape is invalid";return {};
            }
        }
        if (payload_end-cursor<4) { error="linked artifact export count is truncated";return {}; }
        const auto exports=read(bytes,cursor,4); cursor+=4;
        if (exports>65536 || exports>(payload_end-cursor)/24) {
            error="linked artifact export catalog exceeds limits";return {};
        }
        std::size_t string_bytes=0;
        const auto string = [&](std::string& value) {
            if (payload_end-cursor<4) return false;
            const auto size=read(bytes,cursor,4);cursor+=4;
            if (size>65536 || size>payload_end-cursor || size>32*1024*1024-string_bytes) return false;
            string_bytes+=size;
            value.assign(reinterpret_cast<const char*>(bytes.data()+cursor),size);cursor+=size;return true;
        };
        for (std::uint64_t n=0;n<exports;++n) {
            CheckedFunctionExport item;
            if (!string(item.module_context) || !string(item.link_name) || payload_end-cursor<16) {
                error="linked artifact export row is truncated";return {};
            }
            item.overload=static_cast<std::uint32_t>(read(bytes,cursor,4));cursor+=4;
            const auto owner=read(bytes,cursor,4);cursor+=4;
            item.target.symbol=read(bytes,cursor,8);cursor+=8;
            if (owner>=packages.size()) { error="linked artifact export package is invalid";return {}; }
            item.target.package=packages[owner];
            if (!metadata->add_export(item,error)) return {};
        }
        if (cursor!=payload_end) { error="linked artifact metadata has trailing bytes";return {}; }
        std::optional<std::array<std::uint8_t,32>> previous_module;
        for (std::uint64_t n=0;n<module_count;++n) {
            CheckedModuleOwner owner;
            for (auto* value:{&owner.package.digest,&owner.identity,&owner.generation}) {
                std::copy_n(bytes.begin()+cursor,32,value->begin());cursor+=32;
            }
            if ((previous_module && *previous_module>=owner.identity) || !metadata->add_module_owner(owner,error)) {
                if (error.empty()) error="linked artifact module identities are repeated or unordered";
                return {};
            }
            previous_module=owner.identity;
        }
        metadata->set_primary_package(primary,primary_count);
        if (initialization) {
            if (!initialization->matches_metadata(*metadata,error)) return {};
            metadata->module_initialization_=std::move(initialization);
        }
        return metadata;
    }
};

} // namespace vj::engine::cpp
