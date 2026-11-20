#pragma once

// Internal ordinary semantic-pack publisher. Included after TypeGraph and the
// canonical module identity helpers; it does not define another type table.
namespace body_pack {
using namespace vj::semantic::body_image;
class Publisher final {
    struct Declaration {
        const VJModule* module;
        const ASTDecl* enclosing;
        const Type* signature = nullptr;
    };
    const VJModuleLoader* loader_;
    TypeGraph& types_;
    std::unordered_map<const ASTDecl*, Declaration> declarations_;
    std::unordered_map<const ASTFuncDecl*, const ASTDecl*> functions_;
    std::unordered_map<const Symbol*, const ASTDecl*> symbol_owners_;
    std::unordered_map<const Scope*, const ASTDecl*> scope_owners_;
    std::unordered_map<const VJModule*, std::vector<std::shared_ptr<const CheckedTypedBody>>> bodies_;
    std::unordered_map<const VJModule*, std::string> contexts_, names_;
    std::unordered_map<const ASTDecl*, DeclarationRef> declaration_refs_;
    std::map<Identity, DeclarationRef> keys_;
    std::unordered_map<const Symbol*, SymbolRef> symbol_refs_;
    Catalogue current_;
    std::string error_;
    bool fail(const char* message) { if (error_.empty()) error_ = message; return false; }
    bool register_declaration(const VJModule* module, const ASTDecl* d, const ASTDecl* parent) {
        if (!d) return fail("body catalogue has a null source declaration");
        if (d->type == ASTDeclType::DECL_EXPORT && d->as.export_decl && d->as.export_decl->kind == EXPORT_DECLARATION)
            return register_declaration(module, d->as.export_decl->as.decl.declaration, parent);
        const auto [it, added] = declarations_.try_emplace(d, Declaration{module, parent});
        if (!added) return (it->second.module == module && it->second.enclosing == parent) || fail("body catalogue has conflicting declaration owners");
        const auto* entry = module->semantic_analyzer->declarations.find(d);
        if (entry) {
            if (entry->enclosing_declaration && entry->enclosing_declaration != parent)
                return fail("body catalogue declaration disagrees with checked lexical owner");
            it->second.signature = entry->symbol ? entry->symbol->type : nullptr;
            if (entry->body_scope) scope_owners_.emplace(entry->body_scope, d);
        }
        if (d->type == ASTDeclType::DECL_FUNCTION) functions_.emplace(&d->as.func, d);
        ASTDecl* const* children = nullptr; std::size_t count = 0;
        if (d->type == ASTDeclType::DECL_STRUCT) { children = d->as.struct_decl.methods; count = d->as.struct_decl.method_count; }
        else if (d->type == ASTDeclType::DECL_IMPL) { children = d->as.impl.methods; count = d->as.impl.method_count; }
        else if (d->type == ASTDeclType::DECL_MODULE) { children = d->as.module.declarations; count = d->as.module.decl_count; }
        if (count && !children) return fail("body catalogue has a missing nested declaration table");
        for (std::size_t i = 0; i < count; ++i) if (!register_declaration(module, children[i], d)) return false;
        return true;
    }
    bool collect_body(const VJModule* module, const ASTDecl* d, std::shared_ptr<const CheckedTypedBody> body) {
        if (!body) return false;
        if (body->owner) declarations_.at(d).signature = body->function_entry.signature;
        const auto own = [&](const Symbol* symbol) { if (symbol) symbol_owners_.emplace(symbol, d); };
        for (const auto& f : body->function_entry.formals) { own(f.binding); own(f.alias); }
        for (const auto& s : body->statement_structures) {
            if (s.declaration && !register_declaration(module, s.declaration, d)) return false;
            if (s.declaration) declarations_.at(s.declaration).signature = s.declaration_type;
            own(s.declaration_binding); own(s.conditional_binding);
        }
        for (const auto& p : body->patterns) own(p.binding);
        for (const auto& e : body->expression_structures)
            for (const auto& f : e.lambda_formals) { own(f.binding); own(f.alias); }
        bodies_[module].push_back(std::move(body)); return true;
    }
    TypeRef type(const Type* value) { return {types_.add(value)}; }
    bool remap(DeclarationRow& row, const vj::semantic::SemanticBodyStore& store) {
        bool valid = true;
        detail::references(row, [&](auto& reference) {
            using R = std::remove_cvref_t<decltype(reference)>;
            if constexpr (R::reference_kind == ReferenceKind::Type) {
                if (!reference.empty()) {
                    if (!store.bindings || reference.value > store.bindings->types.size() || !store.bindings->types[reference.value-1]) valid = false;
                    else reference = type(store.bindings->types[reference.value-1]);
                }
            }
        });
        const auto found = store.bindings ? store.bindings->module_paths.find(row.module) : std::unordered_map<std::string,std::string>::const_iterator{};
        if (!store.bindings || found == store.bindings->module_paths.end() || !relative_identity(loader_, found->second.c_str(), &row.module)) valid = false;
        return valid || fail("body catalogue cannot remap an admitted dependency reference");
    }
    DeclarationRef external_declaration(const vj::semantic::SemanticBodyStore& store, DeclarationRef ref) {
        if (ref.empty()) return {};
        if (ref.value > store.catalogue.declarations.size()) { fail("body catalogue external declaration outside table"); return {}; }
        std::vector<DeclarationRef> pending;
        auto cursor = ref;
        while (!cursor.empty()) {
            if (cursor.value > store.catalogue.declarations.size()) { fail("body catalogue external parent outside table"); return {}; }
            const auto& row = store.catalogue.declarations[cursor.value-1];
            if (!row.enclosing.empty() && row.enclosing.value >= cursor.value) { fail("body catalogue external parent order"); return {}; }
            pending.push_back(cursor); cursor = row.enclosing;
        }
        while (!pending.empty()) {
            const auto& source = store.catalogue.declarations[pending.back().value-1]; pending.pop_back();
            DeclarationRow row = source; if (!remap(row, store)) return {};
            row.enclosing = source.enclosing.empty() ? DeclarationRef{} : keys_.at(store.catalogue.declarations[source.enclosing.value-1].identity);
            if (!merge_declaration_row(current_, row, keys_, error_)) return {};
        }
        return keys_.at(store.catalogue.declarations[ref.value-1].identity);
    }
    DeclarationRef declaration(const ASTDecl* source) {
        if (!source) return {};
        if (const auto found = declaration_refs_.find(source); found != declaration_refs_.end()) return found->second;
        auto found = declarations_.find(source);
        if (found == declarations_.end()) {
            for (std::size_t i = 0; i < loader_->cache->module_count; ++i) {
                const auto* store = loader_->cache->module_list[i]->checked_body_store;
                if (!store) continue;
                const auto external = store->declarations.find(source);
                if (external != store->declarations.end()) {
                    const auto result = external_declaration(*store, external->second);
                    declaration_refs_.emplace(source, result); return result;
                }
            }
            fail("body catalogue declaration has no checked generation owner"); return {};
        }
        // Source parents are compiler-owned and bounded by the parsed declaration
        // nesting limit. Decoded parent chains are validated before this call.
        const auto& info = found->second;
        const auto parent = declaration(info.enclosing);
        DeclarationRow row; row.enclosing = parent;
        // Registered host exports use host_symbol() rather than a declaration
        // row. Source-defined intrinsic wrappers still have a checked owner.
        if (const auto* intrinsic = info.module && info.module->resolved_path
                ? vj_intrinsic_module_by_virtual_path(info.module->resolved_path) : nullptr;
            intrinsic && intrinsic->function_count != 0) return {};
        // A declaration can be reached through a checked body imported from a
        // module that was not itself eligible for the initial discovery pass
        // (notably compiler-owned intrinsic providers). Resolve and retain its
        // checked context at the point of use instead of treating the discovery
        // map as a complete ownership proof.
        auto context = contexts_.find(info.module);
        if (context == contexts_.end()) {
            std::string resolved;
            std::string context_error;
            if (!module_loader_checked_context_identity(loader_, info.module, resolved, context_error)) {
                error_ = "body catalogue source generation unavailable for " +
                    std::string(info.module && info.module->resolved_path ? info.module->resolved_path : "<missing>") +
                    (context_error.empty() ? std::string{} : ": " + context_error);
                return {};
            }
            context = contexts_.emplace(info.module, std::move(resolved)).first;
        }
        if (!relative_identity(loader_, info.module->resolved_path, &row.module) ||
            !identity_from_hex(context->second, row.generation)) {
            error_ = "body catalogue source generation unavailable for " +
                std::string(info.module && info.module->resolved_path ? info.module->resolved_path : "<missing>");
            return {};
        }
        row.kind = static_cast<std::uint32_t>(source->type); row.source_offset = source->location.offset;
        row.identity = vj::checked_declaration_identity(info.module->resolved_path, context->second, row.kind, row.source_offset);
        row.signature = type(info.signature);
        if (!parent.empty()) row.parameters = current_.declarations[parent.value-1].parameters;
        const ASTTypeParam* parameters = nullptr; std::size_t count = 0;
        switch (source->type) {
            case ASTDeclType::DECL_FUNCTION: parameters = source->as.func.type_params; count = source->as.func.type_param_count; row.callable_offset = source->location.offset; break;
            case ASTDeclType::DECL_STRUCT: parameters = source->as.struct_decl.type_params; count = source->as.struct_decl.type_param_count; break;
            case ASTDeclType::DECL_ENUM: parameters = source->as.enum_decl.type_params; count = source->as.enum_decl.type_param_count; break;
            case ASTDeclType::DECL_IMPL: parameters = source->as.impl.type_params; count = source->as.impl.type_param_count; break;
            case ASTDeclType::DECL_INTERFACE: parameters = source->as.interface_decl.type_params; count = source->as.interface_decl.type_param_count; break;
            case ASTDeclType::DECL_TYPE_ALIAS: parameters = source->as.type_alias.type_params; count = source->as.type_alias.type_param_count; break;
            default: break;
        }
        if (count > max_items || (count && !parameters)) { fail("body catalogue source binder table missing"); return {}; }
        for (std::size_t i = 0; i < count; ++i) {
            const Type* variable = info.module->semantic_analyzer->declarations.parameter_variable(&parameters[i]);
            if (!variable || variable->kind != TypeKind::TYPE_VAR || variable->as.var.origin != variable) {
                fail("body catalogue source binder has no canonical declaration variable"); return {};
            }
            row.parameters.push_back(type(variable));
        }
        row.own_parameter_count = static_cast<std::uint32_t>(count);
        if (const auto same = keys_.find(row.identity); same != keys_.end()) {
            fail("body catalogue source declaration key conflicts with another owner"); return {};
        }
        const DeclarationRef result{static_cast<std::uint32_t>(current_.declarations.size()+1)};
        current_.declarations.push_back(std::move(row)); declaration_refs_.emplace(source, result);
        keys_.emplace(current_.declarations.back().identity, result); return result;
    }
    bool host_symbol(const Symbol* source) {
        const auto identity = static_cast<VJCompilerHostIdentity>(source->compiler_host_identity);
        const auto* contract = vj_compiler_host_contract(identity);
        if (!contract || source->kind != SYMBOL_FUNCTION || !source->type ||
            source->type->kind != TypeKind::TYPE_FUNCTION)
            return fail("body catalogue host identity has no function contract");
        if (!source->declaration) {
            const auto* owner = vj_compiler_host_source_owner(contract->module);
            if (!(source->flags & SYMBOL_FLAG_BUILTIN) || !source->name ||
                std::strcmp(source->name, contract->name) ||
                (owner ? !source->module_path || std::strcmp(owner, source->module_path) : source->module_path != nullptr))
                return fail("body catalogue builtin host provenance mismatch");
            // Flags and strings are not authority. Anchor declaration-free
            // references to a compiler-published binding in a checked analyzer.
            for (std::size_t i = 0; i < loader_->cache->module_count; ++i) {
                const auto* module = loader_->cache->module_list[i];
                if (!module || !module->semantic_analyzer || !module_is_ready_for_semantic_reuse(module)) continue;
                const auto* canonical = symbol_table_lookup_in_scope(module->semantic_analyzer->symbol_table->global_scope, contract->name);
                if (!canonical || canonical->declaration || !(canonical->flags & SYMBOL_FLAG_BUILTIN) ||
                    canonical->kind != SYMBOL_FUNCTION || canonical->compiler_host_identity != source->compiler_host_identity ||
                    canonical->function_effects != source->function_effects || !type_equal(canonical->type, source->type)) continue;
                if (owner ? canonical->module_path && !std::strcmp(owner, canonical->module_path)
                          : canonical->module_path == nullptr) return true;
            }
            return fail("body catalogue builtin host lacks a matching checked binding");
        }
        const auto* owner = source->definition_owner;
        bool cached = false;
        for (std::size_t i = 0; i < loader_->cache->module_count; ++i)
            if (loader_->cache->module_list[i] == owner) { cached = true; break; }
        const auto* intrinsic = cached && owner && owner->resolved_path
            ? vj_intrinsic_module_by_virtual_path(owner->resolved_path) : nullptr;
        const auto* d = source->declaration;
        if (!intrinsic || d->type != ASTDeclType::DECL_FUNCTION || !d->as.func.name ||
            !owner->semantic_symbol_table)
            return fail("body catalogue host declaration has no canonical intrinsic owner");
        const auto* exported = vj_intrinsic_function_by_name(intrinsic, d->as.func.name, d->as.func.name_length);
        const std::string name(d->as.func.name, d->as.func.name_length);
        const auto* canonical = symbol_table_lookup_in_scope(static_cast<SymbolTable*>(owner->semantic_symbol_table)->global_scope, name.c_str());
        if (!exported || exported->identity != identity)
            return fail("body catalogue intrinsic export identity mismatch");
        if (!canonical) return fail("body catalogue intrinsic canonical export missing");
        if (canonical->declaration != d) return fail("body catalogue intrinsic declaration pointer mismatch");
        if (canonical->compiler_host_identity != source->compiler_host_identity) {
            // Providers with nominal imports may retain a checked wrapper as
            // diagnostic syntax. Their registry owns the ABI, but a virtual
            // path alone cannot authenticate replacement source or a signature.
            const auto* host = symbol_table_lookup_in_scope(
                static_cast<SymbolTable*>(owner->semantic_symbol_table)->global_scope, contract->name);
            if (debug_enabled()) std::fprintf(stderr,
                "[semantic-pack-host] export=%s canonical=%u imported=%u source=%d checked=%d private=%d privateId=%u builtin=%d declaration=%d signature=%d effects=%d\n",
                name.c_str(), canonical->compiler_host_identity, source->compiler_host_identity,
                owner->source && owner->source_length == intrinsic->source_length &&
                    !std::memcmp(owner->source, intrinsic->source, intrinsic->source_length),
                d->as.func.semantic_body_checked, host != nullptr,
                host ? host->compiler_host_identity : 0, host && (host->flags & SYMBOL_FLAG_BUILTIN),
                host && host->declaration != nullptr, host && type_equal(host->type, canonical->type),
                host && host->function_effects == canonical->function_effects);
            if (canonical->compiler_host_identity != static_cast<std::uint32_t>(VJCompilerHostIdentity::None) ||
                !owner->source || owner->source_length != intrinsic->source_length ||
                std::memcmp(owner->source, intrinsic->source, intrinsic->source_length) ||
                !host || host->declaration ||
                !(host->flags & SYMBOL_FLAG_BUILTIN) || host->compiler_host_identity != source->compiler_host_identity ||
                !type_equal(host->type, canonical->type) || host->function_effects != canonical->function_effects)
                return fail("body catalogue intrinsic canonical host identity mismatch");
        }
        if (canonical->function_effects != source->function_effects)
            return fail("body catalogue intrinsic effect mismatch");
        if (!type_equal(canonical->type, source->type))
            return fail("body catalogue intrinsic signature mismatch");
        return true;
    }
    SymbolRef symbol(const Symbol* source) {
        if (!source) return {};
        if (const auto found = symbol_refs_.find(source); found != symbol_refs_.end()) return found->second;
        if (source->declaration) {
            const auto d = declarations_.find(source->declaration);
            if (d != declarations_.end() && !d->second.signature) d->second.signature = source->type;
        }
        SymbolRow row; row.name = source->name ? source->name : ""; row.link_name = source->link_name ? source->link_name : "";
        row.kind = static_cast<std::uint32_t>(source->kind); row.flags = source->flags; row.effects = source->function_effects;
        row.host_identity = source->compiler_host_identity; row.visibility = static_cast<std::uint32_t>(source->visibility);
        row.overload_index = source->overload_index; row.enum_discriminant = source->enum_discriminant;
        row.source_offset = source->location.offset; row.type = type(source->type);
        const bool compiler_host = source->compiler_host_identity != static_cast<std::uint32_t>(VJCompilerHostIdentity::None);
        if (compiler_host && !host_symbol(source)) return {};
        row.declaration = compiler_host ? DeclarationRef{} : declaration(source->declaration);
        // Compiler-host symbols have no VJ lexical declaration owner. Their
        // authenticated intrinsic contract is the owner; attempting to attach
        // the imported provider's virtual declaration forces source-generation
        // publication for `/__vj_intrinsic__/*` modules.
        if (!compiler_host) {
            if (const auto owned = symbol_owners_.find(source); owned != symbol_owners_.end()) row.lexical_owner = declaration(owned->second);
            else for (auto* scope = source->declaring_scope; scope; scope = scope->parent) {
                const auto owned = scope_owners_.find(scope);
                if (owned != scope_owners_.end()) { row.lexical_owner = declaration(owned->second); break; }
            }
        }
        if (!row.declaration.empty() && (source->kind == SYMBOL_FUNCTION || source->kind == SYMBOL_VARIABLE || source->kind == SYMBOL_CONSTANT))
            row.lexical_owner = current_.declarations[row.declaration.value-1].enclosing;
        if (!error_.empty()) return {};
        const SymbolRef result{static_cast<std::uint32_t>(current_.symbols.size()+1)};
        current_.symbols.push_back(std::move(row)); symbol_refs_.emplace(source, result); return result;
    }
public:
    Publisher(const VJModuleLoader* loader, TypeGraph& types) : loader_(loader), types_(types) {}
    const std::string& error() const { return error_; }
    bool discover() {
        for (std::size_t i = 0; i < loader_->cache->module_count; ++i) {
            const auto* module = loader_->cache->module_list[i];
            if (!module || !module->semantic_analyzer || !module_is_ready_for_semantic_reuse(module)) continue;
            if (!module_loader_checked_context_identity(loader_, module, contexts_[module], error_)) return false;
            const auto* program = module->semantic_analyzer->checked_module_program;
            if (!program || (program->decl_count && !program->declarations)) return fail("body catalogue missing checked module declarations");
            for (std::size_t j = 0; j < program->decl_count; ++j)
                if (!register_declaration(module, program->declarations[j], nullptr)) return false;
            for (const auto& [function, summary] : module->semantic_analyzer->checked_body_summaries) {
                const auto found = functions_.find(function);
                if (found == functions_.end()) return fail("body catalogue summary has no declaration owner");
                if (!collect_body(module, found->second, CheckedTypedBody::seal(function, summary, summary.facts(), error_))) return false;
            }
            for (const auto& [d, summary] : module->semantic_analyzer->checked_global_summaries) {
                const auto found = declarations_.find(d);
                if (found == declarations_.end() || d->type != ASTDeclType::DECL_VARIABLE) continue;
                auto* parent = found->second.enclosing; bool global = true;
                while (parent) {
                    const auto ancestor = declarations_.find(parent);
                    if (ancestor == declarations_.end() || parent->type != ASTDeclType::DECL_MODULE) { global = false; break; }
                    parent = ancestor->second.enclosing;
                }
                if (!global) continue;
                if (!collect_body(module, d, CheckedTypedBody::seal_initializer(d, summary, error_))) return false;
            }
        }
        for (auto& [module, bodies] : bodies_) {
            (void)module;
            const auto declaration_of = [&](const auto& body) { return body->owner ? functions_.at(body->owner) : body->initializer_owner; };
            std::sort(bodies.begin(), bodies.end(), [&](const auto& a, const auto& b) {
                const auto* x = declaration_of(a); const auto* y = declaration_of(b);
                return std::tuple{x->location.offset, x->type} < std::tuple{y->location.offset, y->type};
            });
        }
        return true;
    }
    bool publish(const VJModule* module, std::string identity, std::span<const SymbolRecord> globals,
                 Catalogue& result, std::vector<std::uint32_t>& global_refs) {
        current_ = {}; current_.module = identity; declaration_refs_.clear(); keys_.clear(); symbol_refs_.clear();
        if (!module->semantic_analyzer) {
            const auto* store = module->checked_body_store;
            if (!store || !store->bindings) return fail("body catalogue restored module lacks admitted body metadata");
            current_ = store->catalogue; current_.module = std::move(identity);
            bool good = true;
            detail::references(current_, [&](auto& ref) {
                using R = std::remove_cvref_t<decltype(ref)>;
                if constexpr (R::reference_kind == ReferenceKind::Type) if (!ref.empty()) {
                    if (ref.value > store->bindings->types.size() || !store->bindings->types[ref.value-1]) good = false;
                    else ref = type(store->bindings->types[ref.value-1]);
                }
            });
            for (auto& row : current_.declarations) {
                const auto path = store->bindings->module_paths.find(row.module);
                if (path == store->bindings->module_paths.end() || !relative_identity(loader_, path->second.c_str(), &row.module)) good = false;
            }
            for (const auto& global : globals) {
                const auto found = store->symbols.find(global.symbol);
                if (found == store->symbols.end()) good = false;
                else global_refs.push_back(found->second.value);
            }
            if (!good) return fail("body catalogue restored references cannot be remapped");
        } else {
            if (!identity_from_hex(contexts_.at(module), current_.universe.identity)) return fail("body catalogue invalid source context");
            for (const auto& global : globals) global_refs.push_back(symbol(global.symbol).value);
            ReferencePublisher publisher;
            publisher.type = [&](const Type* p) { return type(p); }; publisher.symbol = [&](const Symbol* p) { return symbol(p); };
            publisher.declaration = [&](const ASTDecl* p) { return declaration(p); };
            publisher.function = [&](const ASTFuncDecl* f) { const auto p = functions_.find(f); return p == functions_.end() ? DeclarationRef{} : declaration(p->second); };
            publisher.universe = [&] {
                auto u = current_.universe; u.types = static_cast<std::uint32_t>(types_.types.size());
                u.symbols = static_cast<std::uint32_t>(current_.symbols.size()); u.declarations = static_cast<std::uint32_t>(current_.declarations.size()); return u;
            };
            for (const auto& body : bodies_[module]) {
                const auto owner = body->owner ? publisher.function(body->owner) : declaration(body->initializer_owner);
                if (owner.empty() || !error_.empty()) return false;
                const auto row = current_.declarations[owner.value-1]; BindingEnvironment environment;
                environment.enclosing = row.enclosing; environment.own_parameter_count = row.own_parameter_count;
                for (auto ref : row.parameters) environment.parameters.push_back(types_.types[ref.value-1]);
                std::string capture_error;
                auto image = capture(*body, publisher, environment, capture_error);
                if (!image) { if (error_.empty()) error_ = std::move(capture_error); return false; }
                current_.bodies.push_back(std::move(*image));
            }
            if (!error_.empty()) return false;
        }
        current_.universe.types = static_cast<std::uint32_t>(types_.types.size());
        current_.universe.symbols = static_cast<std::uint32_t>(current_.symbols.size());
        current_.universe.declarations = static_cast<std::uint32_t>(current_.declarations.size());
        for (auto& image : current_.bodies) image.universe = current_.universe;
        if (!validate_catalogue(current_, schema, error_)) return false;
        result = std::move(current_); return true;
    }
};
} // namespace body_pack
