#pragma once

#include "vj/checked_source_function_origin.hpp"
#include "vj/checked_type_graph.hpp"
#include <sodium.h>
#include <array>
#include <bit>

namespace vj::engine::cpp {

// Checked package types may be loaded from either the build tree or an
// installed artifact root. Their nominal identity is the logical module
// suffix, not the physical installation path. Keep ordinary project paths
// exact; normalize only the relocatable roots already recognized by checked
// type linking.
inline std::string_view checked_function_type_module_identity(std::string_view path) noexcept {
    for (const auto marker : {std::string_view{"/stdlib/"}, std::string_view{"/vj_packages/"}}) {
        const auto at=path.rfind(marker);
        if (at!=std::string_view::npos && at+marker.size()<path.size()) return path.substr(at);
    }
    return path;
}

// Private compiler construction. Numeric type words select admitted roots;
// only deterministic rooted shape digests enter persistent function identity.
class CheckedFunctionConstruction final {
public:
    using Digest = std::array<std::uint8_t,32>;
private:
    const CheckedTypeGraph& types_;
    std::unordered_map<std::uint32_t,Digest> type_keys_;
    struct Hash final {
        crypto_hash_sha256_state state{};
        explicit Hash(std::string_view domain) {crypto_hash_sha256_init(&state);string(domain);}
        void number(std::uint64_t value) {
            unsigned char bytes[8];
            for(unsigned i=0;i<8;++i) bytes[i]=static_cast<unsigned char>(value>>(i*8));
            crypto_hash_sha256_update(&state,bytes,sizeof(bytes));
        }
        void string(std::string_view value) {
            number(value.size());
            crypto_hash_sha256_update(&state,reinterpret_cast<const unsigned char*>(value.data()),value.size());
        }
        void digest(const Digest& value) {crypto_hash_sha256_update(&state,value.data(),value.size());}
        Digest finish() {Digest result;crypto_hash_sha256_final(&state,result.data());return result;}
    };
public:
    explicit CheckedFunctionConstruction(const CheckedTypeGraph& types):types_(types) {}
    [[nodiscard]] std::optional<Digest> type_key(std::uint32_t word,std::string& error) {
        error.clear();
        const auto root=types_.canonical_node(word);
        if(!root) {error="function construction has an invalid canonical argument root";return {};}
        if(const auto found=type_keys_.find(word);found!=type_keys_.end()) return found->second;
        std::vector<std::uint32_t> order;
        std::unordered_map<std::uint32_t,std::uint32_t> local;
        const auto intern=[&](std::uint32_t node) {
            const auto canonical=types_.identity(node);
            if(!canonical) return false;
            const auto raw=*canonical-1;
            if(local.emplace(raw,static_cast<std::uint32_t>(order.size())).second) order.push_back(raw);
            return true;
        };
        if(!intern(*root)) return {};
        // Ordered breadth-first traversal handles recursion without using the
        // native stack and excludes unrelated graph roots and node ordinals.
        for(std::size_t cursor=0;cursor<order.size();++cursor) {
            const auto& node=types_.nodes()[order[cursor]];
            if(node.kind==IR_TYPE_STRUCT && !node.nominal_declaration_id) {
                error="function construction argument has no source nominal owner";return {};
            }
            for(const auto child:node.children) if(!intern(child)) return {};
            for(const auto child:node.nominal_arguments) if(!intern(child)) return {};
        }
        Hash hash("vj-concrete-type/v1");hash.number(order.size());
        for(const auto raw:order) {
            const auto& node=types_.nodes()[raw];
            hash.number(node.kind);hash.number(node.metadata_kind);hash.number(node.visibility);
            hash.number(node.array_fixed_length);hash.number(node.array_fixed_length?node.array_length:0);
            hash.number(node.variadic);hash.number(node.is_variant);
            if(node.kind==IR_TYPE_STRUCT) {
                hash.string(node.name);
                hash.string(checked_function_type_module_identity(node.defining_module));
                hash.number(node.has_declaration_offset);hash.number(node.declaration_offset);
                hash.number(node.nominal_alternative);
                hash.number(node.field_names.size());for(const auto& name:node.field_names) hash.string(name);
                hash.number(node.variant_tags.size());for(const auto tag:node.variant_tags) hash.number(std::bit_cast<std::uint64_t>(tag));
            }
            const auto edges=[&](const auto& children) {
                hash.number(children.size());
                for(const auto child:children) hash.number(local.at(*types_.identity(child)-1));
            };
            edges(node.children);edges(node.nominal_arguments);
        }
        const auto key=hash.finish();type_keys_.emplace(word,key);return key;
    }
    [[nodiscard]] std::optional<Digest> function_key(
        const CheckedSourceFunctionOrigin& origin,const Digest& declaration,
        const Digest* parent,std::string& error) {
        error.clear();
        using Kind=CheckedSourceFunctionOrigin::Kind;
        if(origin.kind>Kind::Initializer ||
            (origin.kind==Kind::Instance && origin.parameterized!=!origin.argument_types.empty()) ||
            (origin.kind!=Kind::Instance && !origin.argument_types.empty()) ||
            (origin.kind!=Kind::Lambda && parent) ||
            (origin.kind==Kind::Lambda && origin.source_offset==SIZE_MAX)) {
            error="function construction has an inconsistent source origin";return {};
        }
        Hash hash("vj-checked-function-construction/v1");hash.digest(declaration);hash.number(static_cast<unsigned>(origin.kind));
        hash.number(origin.argument_types.size());
        for(const auto root:origin.argument_types) {
            const auto key=type_key(root,error);if(!key) return {};hash.digest(*key);
        }
        if(origin.kind==Kind::Lambda) {
            hash.number(origin.source_offset);hash.number(parent!=nullptr);if(parent) hash.digest(*parent);
        }
        return hash.finish();
    }
};
} // namespace vj::engine::cpp
