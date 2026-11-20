#pragma once

#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_declaration_identity.hpp"
#include "vj/semantic_body_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/type_view.hpp"
#include <map>
#include <unordered_set>

namespace vj::engine::cpp {

// Canonical compiler bindings borrow the checked loader generation. Wire rows
// may select these bindings only after their complete declaration proof agrees.
class CheckedPackageReferenceScope final {
    using Identity=vj::semantic::body_image::Identity;
    struct Entry {
        const Symbol* binding;
        std::string module;
        Identity generation;
    };
    std::map<Identity,Entry> entries_;
    using HostBinding=vj::semantic::SemanticDeclarationCatalogue::CompilerHostBinding;
    std::map<std::uint32_t,HostBinding> hosts_;
    std::map<const VJModule*,std::string> private_host_owners_;
    static bool signature_matches(Type* packed, const Type* admitted) {
        if (type_equal(packed, admitted)) return true;
        if (!packed || !admitted || packed->kind != TypeKind::TYPE_FUNCTION ||
            admitted->kind != TypeKind::TYPE_FUNCTION) return false;
        const auto& wire = packed->as.function;
        const auto& source = admitted->as.function;
        if (!wire.type_param_count || wire.type_param_count != source.type_param_count ||
            !vj::semantic::function_parameter_variables_valid(wire) ||
            !vj::semantic::function_parameter_variables_valid(source)) return false;

        // The declaration proof fixes binder order across the two type arenas.
        std::unique_ptr<Arena, decltype(&arena_destroy)> arena(arena_create(4096), &arena_destroy);
        TypeContext context{};
        if (!arena || !type_context_init(&context, arena.get())) return false;
        vj::TypeContextGuard guard(&context);
        const auto* substitution = vj::semantic::type_substitution_for_variables(
            &context, wire.type_param_variables, source.type_param_variables, wire.type_param_count);
        if (!substitution) return false;
        const auto* rebound = type_substitute(&context, packed, substitution);
        if (!rebound || !type_equal(rebound, admitted)) return false;
        for (std::size_t i = 0; i < source.type_param_count; ++i) {
            const auto& parameter = rebound->as.function.type_params[i];
            const auto& canonical = source.type_params[i];
            if (!type_equal(parameter.constraint, canonical.constraint) ||
                !type_equal(parameter.default_type, canonical.default_type)) return false;
        }
        return true;
    }
    static const char* host_error(const HostBinding& entry) {
        const auto* binding=entry.symbol;
        const auto* contract=vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(entry.identity));
        if (!binding || !contract) return "missing compiler binding";
        if (contract->publication==VJCompilerHostPublication::CompilerPrivate) return "compiler-private publication";
        if (binding->declaration || binding->kind!=SYMBOL_FUNCTION) return "declaration or kind";
        if (!binding->name || std::string_view(binding->name)!=contract->name) return "canonical name";
        if (binding->compiler_host_identity!=entry.identity) return "host identity";
        if (binding->type!=entry.signature || !entry.signature || entry.signature->kind!=TypeKind::TYPE_FUNCTION)
            return "signature pointer";
        if (binding->function_effects!=entry.effects) return "effects";
        if (binding->flags!=entry.flags || !(entry.flags & SYMBOL_FLAG_BUILTIN)) return "flags";
        if (binding->module_path!=entry.source_owner) return "source owner pointer";
        if (binding->definition_owner!=entry.definition_owner) return "definition owner";
        if (binding->module!=entry.module) return "module owner";
        if (!entry.scope || binding->declaring_scope!=entry.scope) return "declaring scope";
        if (static_cast<std::uint32_t>(binding->visibility)!=entry.visibility) return "visibility";
        if (binding->overload_index!=entry.overload_index) return "overload index";
        if (binding->link_name || binding->enum_discriminant) return "linkage or enum";
        auto* member=symbol_table_lookup_in_scope(entry.scope,binding->name);
        std::unordered_set<const Symbol*> visited;
        while (member && member!=binding && visited.insert(member).second)
            member=const_cast<Symbol*>(symbol_table_overload_next(member));
        if (member!=binding) return "declaring scope membership";
        const auto* owner=vj_compiler_host_source_owner(contract->module);
        if (owner ? !entry.source_owner || std::string_view(entry.source_owner)!=owner : entry.source_owner!=nullptr)
            return "canonical source owner";
        return nullptr;
    }
    CheckedPackageReferenceScope()=default;
    static bool generation(std::string_view text,Identity& result) {
        if (text.size()!=64) return false;
        const auto hex=[](char c) {return c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:-1;};
        for (std::size_t i=0;i<32;++i) {
            const auto high=hex(text[2*i]),low=hex(text[2*i+1]);
            if (high<0 || low<0) return false;
            result[i]=static_cast<std::uint8_t>((high<<4)|low);
        }
        return true;
    }
public:
    ~CheckedPackageReferenceScope()=default;
    CheckedPackageReferenceScope(const CheckedPackageReferenceScope&)=delete;
    CheckedPackageReferenceScope& operator=(const CheckedPackageReferenceScope&)=delete;
    CheckedPackageReferenceScope(CheckedPackageReferenceScope&&)=delete;
    CheckedPackageReferenceScope& operator=(CheckedPackageReferenceScope&&)=delete;

    static std::shared_ptr<const CheckedPackageReferenceScope> admit(
        const vj::semantic::CheckedCompilationGraph& graph,std::string& error) {
        error.clear();
        auto scope=std::shared_ptr<CheckedPackageReferenceScope>(new CheckedPackageReferenceScope);
        const auto add=[&](const Identity& id,const Symbol* binding,std::string module,const Identity& context) {
            const auto [at,inserted]=scope->entries_.emplace(id,Entry{binding,std::move(module),context});
            if (!inserted && at->second.binding!=binding) {
                error="package reference scope repeats a canonical declaration identity";return false;
            }
            return true;
        };
        for (const auto& node:graph.nodes()) {
            if (node.analyzer) for (const auto& [identity,entry]:node.analyzer->declarations.compiler_hosts()) {
                auto* candidate=node.analyzer->symbol_table && node.analyzer->symbol_table->global_scope && entry.symbol && entry.symbol->name
                    ? symbol_table_lookup_in_scope(node.analyzer->symbol_table->global_scope,entry.symbol->name):nullptr;
                std::unordered_set<const Symbol*> visited;
                while (candidate && candidate!=entry.symbol && visited.insert(candidate).second)
                    candidate=const_cast<Symbol*>(symbol_table_overload_next(candidate));
                if (candidate!=entry.symbol || identity!=entry.identity || host_error(entry)) {
                    error="package reference scope changes a compiler-published host binding: ";
                    const auto* contract=vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(identity));
                    error+=contract?contract->name:std::to_string(identity);
                    error+=" (";
                    error+=candidate!=entry.symbol?"symbol membership":host_error(entry)?host_error(entry):"publication identity";
                    error+=") in ";
                    error+=node.analyzer->source_path?node.analyzer->source_path:"<root>";
                    if (entry.symbol && entry.symbol->module_path!=entry.source_owner) {
                        error+=" [current owner=";
                        error+=entry.symbol->module_path?entry.symbol->module_path:"<null>";
                        error+=", published owner=";error+=entry.source_owner?entry.source_owner:"<null>";error+="]";
                    }
                    return {};
                }
                const auto [previous,inserted]=scope->hosts_.emplace(identity,entry);
                if (!inserted && (!type_equal(previous->second.signature,entry.signature) ||
                    previous->second.effects!=entry.effects || previous->second.flags!=entry.flags ||
                    previous->second.visibility!=entry.visibility || previous->second.overload_index!=entry.overload_index)) {
                    error="package reference scope has conflicting compiler host publications";return {};
                }
            }
            const auto* module=node.definition_owner;
            if (!module || !module->resolved_path) continue;
            if (const auto* owner=module_compiler_intrinsic_owner(module))
                scope->private_host_owners_.emplace(module,owner);
            std::string context;
            const auto* loader=graph.nodes().empty() || !graph.nodes().front().analyzer?nullptr:
                static_cast<const VJModuleLoader*>(graph.nodes().front().analyzer->module_loader);
            if (!module_loader_checked_context_identity(loader,module,context,error)) return {};
            Identity context_id{};
            if (!generation(context,context_id)) {error="package reference scope has an invalid module generation";return {};}
            if (node.external_executable_owner) {
                const auto* store=module->checked_body_store;
                if (!store) continue;
                if (!module_is_authenticated_executable_owner(module) || !store->bindings) {
                    error="package reference scope lacks an admitted package owner";return {};
                }
                for (const auto& [binding,symbol_ref]:store->symbols) {
                    if (!binding || symbol_ref.empty() || symbol_ref.value>store->catalogue.symbols.size()) {
                        error="package reference scope has invalid symbol membership";return {};
                    }
                    if (binding->kind!=SYMBOL_FUNCTION && binding->kind!=SYMBOL_VARIABLE && binding->kind!=SYMBOL_CONSTANT) continue;
                    const auto& symbol=store->catalogue.symbols[symbol_ref.value-1];
                    if (symbol.declaration.empty() || !binding->declaration) continue;
                    const auto member=store->declarations.find(binding->declaration);
                    if (member==store->declarations.end() || member->second!=symbol.declaration ||
                        member->second.value>store->catalogue.declarations.size()) {
                        error="package reference scope has invalid declaration membership";return {};
                    }
                    const auto& row=store->catalogue.declarations[member->second.value-1];
                    const auto path=store->bindings->module_paths.find(row.module);
                    if (path==store->bindings->module_paths.end()) {error="package reference scope lacks a module path";return {};}
                    if (path->second!=module->resolved_path) continue;
                    if (row.generation!=context_id || symbol.type!=row.signature || row.signature.empty() ||
                        row.signature.value>store->bindings->types.size() ||
                        store->bindings->types[row.signature.value-1]!=binding->type ||
                        binding->definition_owner!=module || binding->compiler_host_identity || symbol.host_identity ||
                        row.kind!=static_cast<std::uint32_t>(binding->declaration->type) ||
                        symbol.kind!=static_cast<std::uint32_t>(binding->kind)) {
                        error="package reference scope changes its canonical declaration";return {};
                    }
                    if (!add(row.identity,binding,module->resolved_path,context_id)) return {};
                }
            } else if (node.analyzer) {
                for (const auto& record:node.analyzer->declarations.entries()) {
                    const auto* binding=record.symbol;
                    if (!binding || (binding->kind!=SYMBOL_FUNCTION && binding->kind!=SYMBOL_VARIABLE && binding->kind!=SYMBOL_CONSTANT) ||
                        binding->compiler_host_identity) continue;
                    if (binding->declaration!=record.declaration ||
                        graph.declaration_owner(record.declaration)!=node.analyzer || !record.signature_resolved || !record.body_checked) {
                        error="package reference scope lacks a completed source declaration";return {};
                    }
                    const auto id=vj::checked_declaration_identity(module->resolved_path,context,
                        static_cast<std::uint32_t>(record.declaration->type),record.declaration->location.offset);
                    if (!add(id,binding,module->resolved_path,context_id)) return {};
                }
            }
        }
        return scope;
    }

    const Symbol* resolve_host(const vj::semantic::SemanticBodyStore& store,
        const vj::semantic::body_image::SymbolRow& row,std::string& error,const Symbol* caller=nullptr) const {
        error.clear();
        const auto found=hosts_.find(row.host_identity);
        if (found==hosts_.end()) return nullptr;
        const auto& entry=found->second;
        const auto reject=[&]() -> const Symbol* {
            error="package host reference changes its compiler-published binding";return nullptr;
        };
        const auto* contract=vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(entry.identity));
        if (contract && contract->publication==VJCompilerHostPublication::SourceIntrinsic) {
            const auto* module=caller?caller->definition_owner:nullptr;
            const auto owner=private_host_owners_.find(module);
            if (!module || owner==private_host_owners_.end() || owner->second!=entry.source_owner ||
                module->checked_body_store!=&store || !caller->declaration ||
                !store.declarations.contains(caller->declaration) || !store.symbols.contains(caller)) return reject();
            const auto reference=store.symbols.at(caller);
            const auto declaration=store.declarations.at(caller->declaration);
            if (reference.empty() || reference.value>store.catalogue.symbols.size() ||
                declaration.empty() || declaration.value>store.catalogue.declarations.size()) return reject();
            const auto& calling_row=store.catalogue.symbols[reference.value-1];
            if (calling_row.host_identity || calling_row.declaration!=declaration ||
                resolve(store,calling_row,error)!=caller) return reject();
        }
        if (host_error(entry) || !store.bindings || !row.declaration.empty() || !row.lexical_owner.empty() ||
            row.kind!=SYMBOL_FUNCTION || row.name!=entry.symbol->name || !row.link_name.empty() ||
            row.flags!=entry.flags || row.effects!=entry.effects || row.visibility!=entry.visibility ||
            row.overload_index!=entry.overload_index || row.enum_discriminant || row.source_offset ||
            row.type.empty() || row.type.value>store.bindings->types.size() ||
            !type_equal(store.bindings->types[row.type.value-1],entry.signature)) return reject();
        return entry.symbol;
    }

    const Symbol* resolve(const vj::semantic::SemanticBodyStore& store,
        const vj::semantic::body_image::SymbolRow& row,std::string& error) const {
        error.clear();
        if (row.host_identity) return resolve_host(store,row,error);
        if (!store.bindings || row.declaration.empty() || row.declaration.value>store.catalogue.declarations.size())
            return nullptr;
        const auto& declaration=store.catalogue.declarations[row.declaration.value-1];
        const auto found=entries_.find(declaration.identity);
        if (found==entries_.end()) return nullptr;
        const auto& entry=found->second;
        const auto* binding=entry.binding;
        const auto path=store.bindings->module_paths.find(declaration.module);
        const std::string_view canonical_link=binding->link_name && *binding->link_name?
            binding->link_name:binding->name?binding->name:"";
        const std::string_view reference_link=row.link_name.empty()?row.name:row.link_name;
        const auto reject=[&](const char* detail) -> const Symbol* {
            error="package nonlocal reference changes its canonical declaration binding: ";error+=detail;return nullptr;
        };
        if (path==store.bindings->module_paths.end() || path->second!=entry.module) return reject("module path");
        if (declaration.generation!=entry.generation) return reject("module generation");
        if (declaration.kind!=static_cast<std::uint32_t>(binding->declaration->type) ||
            row.kind!=static_cast<std::uint32_t>(binding->kind)) return reject("declaration kind");
        if (row.host_identity || binding->compiler_host_identity) return reject("host capability");
        if (row.type!=declaration.signature || row.type.empty() ||
            row.type.value>store.bindings->types.size()) return reject("signature reference");
        if (!signature_matches(store.bindings->types[row.type.value-1], binding->type)) {
            char package_signature[512]{};
            char canonical_signature[512]{};
            type_to_string(store.bindings->types[row.type.value-1], package_signature, sizeof(package_signature));
            type_to_string(binding->type, canonical_signature, sizeof(canonical_signature));
            error="package nonlocal reference changes its canonical declaration binding: signature (package ";
            error+=package_signature;
            error+=", canonical ";
            error+=canonical_signature;
            error+=")";
            return nullptr;
        }
        if (row.overload_index!=binding->overload_index) return reject("overload index");
        if (row.effects!=binding->function_effects) return reject("function effects");
        if (canonical_link!=reference_link) return reject("definition linkage");
        return binding;
    }
};
} // namespace vj::engine::cpp
