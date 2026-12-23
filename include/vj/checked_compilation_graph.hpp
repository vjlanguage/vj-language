#ifndef VJ_CHECKED_COMPILATION_GRAPH_HPP
#define VJ_CHECKED_COMPILATION_GRAPH_HPP

#include "vj/semantic_analyzer.hpp"
#include "vj/module.hpp"
#include "vj/semantic_body_store.hpp"
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vj::semantic {

// Owns admitted graph tables. Source owners are borrowed until executable
// lowering completes; the CLI compilation owner must keep their arenas alive.
class CheckedCompilationGraph final {
public:
    using ModuleId = uint32_t;
    struct Edge {
        const ASTDecl* declaration;
        ModuleId target;
    };
    struct Declaration {
        const ASTDecl* declaration;
        ModuleId owner;
    };
    struct Node {
        const SemanticAnalyzer* analyzer;
        const VJModule* definition_owner;
        std::vector<Edge> imports;
        // Installed aggregates are authenticated executable owners. Their
        // source-facing interface is retained for binding, but no source
        // analyzer or body is hydrated into this graph.
        bool external_executable_owner = false;
    };

    CheckedCompilationGraph(CheckedCompilationGraph&&) noexcept = default;
    CheckedCompilationGraph& operator=(CheckedCompilationGraph&&) noexcept = default;
    CheckedCompilationGraph(const CheckedCompilationGraph&) = delete;
    CheckedCompilationGraph& operator=(const CheckedCompilationGraph&) = delete;

    [[nodiscard]] std::span<const Node> nodes() const noexcept { return nodes_; }
    [[nodiscard]] std::span<const SemanticAnalyzer* const> initialization_sessions() const noexcept {
        return initialization_sessions_;
    }

    [[nodiscard]] std::span<const Declaration> declarations() const noexcept { return declaration_order_; }

    [[nodiscard]] std::optional<uint64_t> referenced_declaration_identity(const ASTDecl* declaration) const {
        return accepted_ ? accepted_->declaration_identity(declaration) : std::nullopt;
    }

    // Canonical declaration membership belongs to this admitted source graph.
    [[nodiscard]] const SemanticAnalyzer* declaration_owner(const ASTDecl* declaration) const noexcept {
        const auto found = declarations_.find(declaration);
        return found == declarations_.end()
            ? (accepted_ ? accepted_->declaration_owner(declaration) : nullptr)
            : nodes_[found->second].analyzer;
    }

    // Packed semantic interfaces may have reconstructed declaration objects
    // whose addresses differ from the declarations in the promoted source
    // owner. Authenticate those references by the persisted nominal identity
    // (module path, declaration offset, and name) before executable lowering.
    [[nodiscard]] const SemanticAnalyzer* nominal_declaration_owner(
        std::string_view module_path, std::string_view name, std::size_t offset) const noexcept {
        for (const auto& record : declaration_order_) {
            const auto* declaration = record.declaration;
            if (!declaration || record.owner >= nodes_.size()) continue;
            const auto* owner = nodes_[record.owner].analyzer;
            if (!owner || !owner->source_path || module_path != owner->source_path ||
                declaration->location.offset != offset) continue;
            const char* declaration_name = nullptr;
            std::size_t declaration_length = 0;
            if (declaration->type == ASTDeclType::DECL_STRUCT) {
                declaration_name = declaration->as.struct_decl.name;
                declaration_length = declaration->as.struct_decl.name_length;
            } else if (declaration->type == ASTDeclType::DECL_ENUM) {
                declaration_name = declaration->as.enum_decl.name;
                declaration_length = declaration->as.enum_decl.name_length;
            } else if (declaration->type == ASTDeclType::DECL_INTERFACE) {
                declaration_name = declaration->as.interface_decl.name;
                declaration_length = declaration->as.interface_decl.name_length;
            }
            if (declaration_name && std::string_view(declaration_name, declaration_length) == name)
                return owner;
        }
        return nullptr;
    }

    // An installed aggregate has no source analyzer by design. Its semantic
    // interface still carries the authenticated declaration table, so nominal
    // types reconstructed from that interface can be checked without
    // hydrating the old source owner.
    [[nodiscard]] bool has_external_nominal_declaration(
        std::string_view module_path, std::string_view name, std::size_t offset) const noexcept {
        for (const auto& node : nodes_) {
            if (!node.external_executable_owner || !node.definition_owner ||
                !node.definition_owner->resolved_path ||
                module_path != node.definition_owner->resolved_path ||
                !node.definition_owner->semantic_symbol_table) continue;
            struct Match final { std::string_view name; std::size_t offset; bool found = false; } match{name, offset};
            auto* table = static_cast<SymbolTable*>(node.definition_owner->semantic_symbol_table);
            if (!table->global_scope) continue;
            struct Walker final {
                static void symbol(Symbol* value, void* opaque) {
                    auto* match = static_cast<Match*>(opaque);
                    if (match->found || !value || !value->declaration) return;
                    const auto* declaration = value->declaration;
                    const char* declaration_name = nullptr;
                    std::size_t declaration_length = 0;
                    if (declaration->type == ASTDeclType::DECL_STRUCT) {
                        declaration_name = declaration->as.struct_decl.name;
                        declaration_length = declaration->as.struct_decl.name_length;
                    } else if (declaration->type == ASTDeclType::DECL_ENUM) {
                        declaration_name = declaration->as.enum_decl.name;
                        declaration_length = declaration->as.enum_decl.name_length;
                    } else if (declaration->type == ASTDeclType::DECL_INTERFACE) {
                        declaration_name = declaration->as.interface_decl.name;
                        declaration_length = declaration->as.interface_decl.name_length;
                    }
                    if (declaration_name && std::string_view(declaration_name, declaration_length) == match->name &&
                        declaration->location.offset == match->offset) match->found = true;
                }
                static void child(Scope* value, void* opaque) {
                    auto* match = static_cast<Match*>(opaque);
                    if (match->found || !value) return;
                    scope_foreach(value, symbol, opaque);
                    scope_foreach_child(value, child, opaque);
                }
            };
            scope_foreach(table->global_scope, Walker::symbol, &match);
            scope_foreach_child(table->global_scope, Walker::child, &match);
            // Packed owners may reconstruct a type symbol without retaining
            // the original symbol's declaration pointer.  The authenticated
            // module AST is still the canonical nominal table; consult it by
            // source offset and name instead of treating that representation
            // detail as a missing owner.
            if (!match.found && node.definition_owner->ast) {
                for (std::size_t index = 0; index < node.definition_owner->ast->decl_count; ++index) {
                    const auto* declaration = node.definition_owner->ast->declarations[index];
                    if (declaration && declaration->type == ASTDeclType::DECL_EXPORT &&
                        declaration->as.export_decl && declaration->as.export_decl->kind == EXPORT_DECLARATION)
                        declaration = declaration->as.export_decl->as.decl.declaration;
                    if (!declaration || declaration->location.offset != match.offset) continue;
                    const char* declaration_name = nullptr;
                    std::size_t declaration_length = 0;
                    if (declaration->type == ASTDeclType::DECL_STRUCT) {
                        declaration_name = declaration->as.struct_decl.name;
                        declaration_length = declaration->as.struct_decl.name_length;
                    } else if (declaration->type == ASTDeclType::DECL_ENUM) {
                        declaration_name = declaration->as.enum_decl.name;
                        declaration_length = declaration->as.enum_decl.name_length;
                    } else if (declaration->type == ASTDeclType::DECL_INTERFACE) {
                        declaration_name = declaration->as.interface_decl.name;
                        declaration_length = declaration->as.interface_decl.name_length;
                    }
                    if (declaration_name && std::string_view(declaration_name, declaration_length) == match.name) {
                        match.found = true;
                        break;
                    }
                }
            }
            if (match.found) return true;
        }
        return false;
    }

    [[nodiscard]] bool has_external_enum_payload_declaration(
        std::string_view module_path, std::string_view name, std::size_t offset,
        std::uint32_t alternative, const ASTDecl* declaration,
        const ASTEnumDecl* enumeration) const noexcept {
        if (!declaration || !enumeration) return false;
        const auto separator = name.find("::");
        if (separator == std::string_view::npos || separator == 0 ||
            separator + 2 == name.size()) return false;
        const auto enum_name = name.substr(0, separator);
        const auto variant_name = name.substr(separator + 2);
        for (const auto& node : nodes_) {
            const auto* owner = node.external_executable_owner ? node.definition_owner : nullptr;
            if (!owner || !owner->resolved_path || module_path != owner->resolved_path ||
                !owner->ast) continue;
            for (std::size_t index = 0; index < owner->ast->decl_count; ++index) {
                const ASTDecl* candidate = owner->ast->declarations[index];
                if (candidate && candidate->type == ASTDeclType::DECL_EXPORT &&
                    candidate->as.export_decl &&
                    candidate->as.export_decl->kind == EXPORT_DECLARATION)
                    candidate = candidate->as.export_decl->as.decl.declaration;
                if (candidate != declaration || candidate->type != ASTDeclType::DECL_ENUM ||
                    enumeration != &candidate->as.enum_decl) continue;
                const auto& owner_enum = candidate->as.enum_decl;
                if (!owner_enum.name ||
                    std::string_view(owner_enum.name, owner_enum.name_length) != enum_name ||
                    alternative >= owner_enum.variant_count || !owner_enum.variants) continue;
                const auto& variant = owner_enum.variants[alternative];
                if (variant.name && variant.location.offset == offset && variant.has_data &&
                    std::string_view(variant.name, variant.name_length) == variant_name &&
                    (variant.is_struct_variant ? variant.field_count != 0
                                               : variant.tuple_type_count >= 2)) return true;
            }
        }
        return false;
    }

    [[nodiscard]] const Type* external_complete_nominal_type(
        std::string_view module_path, std::string_view name,
        std::size_t offset) const {
        if (!has_external_nominal_declaration(module_path, name, offset)) return nullptr;
        const std::string symbol_name(name);
        for (const auto& node : nodes_) {
            const auto* owner = node.external_executable_owner ? node.definition_owner : nullptr;
            if (!owner || !owner->resolved_path || module_path != owner->resolved_path ||
                !owner->semantic_symbol_table) continue;
            const auto* symbol = symbol_table_lookup(
                static_cast<const SymbolTable*>(owner->semantic_symbol_table),
                symbol_name.c_str());
            if (!symbol || (symbol->kind != SYMBOL_STRUCT && symbol->kind != SYMBOL_ENUM) ||
                !symbol->type || symbol->type->kind != TypeKind::TYPE_STRUCT) continue;
            const auto& type = symbol->type->as.structure;
            if (!type.name || !type.defining_module_path ||
                std::string_view(type.name, type.name_length) != name ||
                std::string_view(type.defining_module_path) != module_path ||
                !type.has_declaration_offset || type.declaration_offset != offset ||
                (!type.enum_declaration && !type.field_count && !type.method_count)) continue;
            return symbol->type;
        }
        return nullptr;
    }

    static std::optional<CheckedCompilationGraph> admit(
        const SemanticAnalyzer& root, std::string& error,
        const ReadOnlyDeclarations* accepted = nullptr) {
        error.clear();
        CheckedCompilationGraph graph;
        graph.accepted_ = accepted;
        std::unordered_map<const SemanticAnalyzer*, ModuleId> identities;
        std::unordered_map<const VJModule*, ModuleId> external_identities;
        identities.emplace(&root, 0);
        graph.nodes_.push_back({&root, nullptr, {}});
        std::size_t dependency_budget = 1u << 20;

        for (size_t cursor = 0; cursor < graph.nodes_.size(); ++cursor) {
            if (graph.nodes_[cursor].external_executable_owner) {
                const auto* surface=graph.nodes_[cursor].definition_owner;
                if (!surface || (surface->symbol_count && !surface->symbols)) {
                    error="external export surface has no admitted symbol storage";return {};
                }
                const auto* store=surface->checked_body_store;
                const auto* loader=static_cast<const VJModuleLoader*>(root.module_loader);
                if (!store || !store->bindings || store->dependencies.size() > dependency_budget) {
                    error="external owner has no bounded checked dependency table";return {};
                }
                dependency_budget -= store->dependencies.size();
                std::unordered_set<std::string_view> dependency_paths;
                std::vector<Edge> dependencies;
                dependencies.reserve(store->dependencies.size());
                for (const auto& dependency : store->dependencies) {
                    const auto path=store->bindings->module_paths.find(dependency.module);
                    const auto* owner=path==store->bindings->module_paths.end() || !loader || !loader->cache
                        ? nullptr : module_cache_get(loader->cache,path->second.c_str());
                    std::string generation, generation_error;
                    if (!owner || !owner->resolved_path || path->second!=owner->resolved_path ||
                        !dependency_paths.emplace(path->second).second ||
                        (!module_is_authenticated_executable_owner(owner) && !module_is_body_complete_owner(owner)) ||
                        !module_loader_checked_context_identity(loader,owner,generation,generation_error) ||
                        generation!=dependency.generation) {
                        error="external checked dependency lacks its canonical generation";return {};
                    }
                    if (owner==surface) { error="external checked dependency references its own owner";return {}; }
                    const bool external=module_is_authenticated_executable_owner(owner);
                    ModuleId id;
                    const auto external_found=external_identities.find(owner);
                    const auto source_found=owner->semantic_analyzer ? identities.find(owner->semantic_analyzer) : identities.end();
                    if (external && external_found!=external_identities.end()) id=external_found->second;
                    else if (!external && source_found!=identities.end()) id=source_found->second;
                    else {
                        if (graph.nodes_.size()>=std::numeric_limits<ModuleId>::max()) {
                            error="compilation graph module identity space is exhausted";return {};
                        }
                        id=static_cast<ModuleId>(graph.nodes_.size());
                        if (external) external_identities.emplace(owner,id);
                        else identities.emplace(owner->semantic_analyzer,id);
                        graph.nodes_.push_back({external?nullptr:owner->semantic_analyzer,owner,{},external});
                    }
                    dependencies.push_back({nullptr,id});
                }
                graph.nodes_[cursor].imports=std::move(dependencies);
                for (std::size_t i=0; surface && i<surface->symbol_count; ++i) {
                    const auto& exported=surface->symbols[i];
                    const auto* binding=exported.is_function?exported.checked_binding:nullptr;
                    const auto* owner=binding?binding->definition_owner:nullptr;
                    if (!owner || owner==surface || external_identities.contains(owner)) continue;
                    if (!module_is_authenticated_executable_owner(owner)) {
                        error="external export lacks an authenticated defining module";return {};
                    }
                    if (graph.nodes_.size()>=std::numeric_limits<ModuleId>::max()) {
                        error="compilation graph module identity space is exhausted";return {};
                    }
                    const auto id=static_cast<ModuleId>(graph.nodes_.size());
                    external_identities.emplace(owner,id);
                    graph.nodes_.push_back({nullptr,owner,{},true});
                }
                if (store && store->bindings && loader && loader->cache) {
                    for (const auto& declaration:store->catalogue.declarations) {
                        const auto path=store->bindings->module_paths.find(declaration.module);
                        if (path==store->bindings->module_paths.end()) {
                            error="package reference lacks its admitted module mapping";return {};
                        }
                        const auto* owner=module_cache_get(loader->cache,path->second.c_str());
                        if (!owner || owner==surface || external_identities.contains(owner) ||
                            (owner->semantic_analyzer && identities.contains(owner->semantic_analyzer))) continue;
                        const bool external=module_is_authenticated_executable_owner(owner);
                        if (!external && !module_is_body_complete_owner(owner)) continue;
                        if (!owner->resolved_path || path->second!=owner->resolved_path ||
                            graph.nodes_.size()>=std::numeric_limits<ModuleId>::max()) {
                            error="package reference has an invalid canonical module owner";return {};
                        }
                        const auto id=static_cast<ModuleId>(graph.nodes_.size());
                        if (external) external_identities.emplace(owner,id);
                        else identities.emplace(owner->semantic_analyzer,id);
                        graph.nodes_.push_back({external?nullptr:owner->semantic_analyzer,owner,{},external});
                    }
                }
                continue;
            }
            const auto* session = graph.nodes_[cursor].analyzer;
            // Package body materialization can publish an imported callable
            // before its static import edge is available to this graph. Pull
            // the authenticated definition owners from the checked symbol
            // table as a second closure source; otherwise a promoted stdlib
            // declaration is executable but absent from declaration ownership.
            if (session && session->symbol_table && session->symbol_table->global_scope) {
                std::vector<const VJModule*> owners;
                scope_foreach(session->symbol_table->global_scope,
                    [](Symbol* symbol, void* userdata) {
                        auto* output = static_cast<std::vector<const VJModule*>*>(userdata);
                        if (!symbol || !symbol->definition_owner || !symbol->definition_owner->resolved_path)
                            return;
                        for (const auto* existing : *output)
                            if (existing == symbol->definition_owner) return;
                        output->push_back(symbol->definition_owner);
                    }, &owners);
                for (const auto* owner_const : owners) {
                    auto* owner = const_cast<VJModule*>(owner_const);
                    const bool external_owner = module_is_authenticated_executable_owner(owner);
                    if (owner->semantic_interface_only && !external_owner) {
                        error = "compilation graph requires a body-complete package owner; declaration-only interface promotion is retired: " +
                            std::string(owner->resolved_path ? owner->resolved_path : "<unknown>");
                        return std::nullopt;
                    }
                    if (!external_owner && !module_is_body_complete_owner(owner)) {
                        error = "compilation graph requires a complete semantic body owner";
                        return std::nullopt;
                    }
                    const auto* owner_session = owner->semantic_analyzer;
                    if (external_owner && !external_identities.contains(owner)) {
                        const auto id = static_cast<ModuleId>(graph.nodes_.size());
                        external_identities.emplace(owner, id);
                        graph.nodes_.push_back({nullptr, owner, {}, true});
                    } else if (!external_owner && owner_session && identities.emplace(owner_session,
                            static_cast<ModuleId>(graph.nodes_.size())).second) {
                        graph.nodes_.push_back({owner_session, owner, {}, false});
                    }
                }
            }
            const auto* program = session->current_program;
            if (!session->symbol_table || !session->symbol_table->global_scope || !program ||
                !session->analysis_complete || session->has_errors ||
                session->config.defer_function_bodies || session->checked_module_program != program ||
                session->checked_export_program != program ||
                session->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status != PASS_STATUS_COMPLETED ||
                session->pass_results[SEMANTIC_PASS_VALIDATION].status != PASS_STATUS_COMPLETED) {
                error = "compilation graph requires a completely checked source owner";
                return std::nullopt;
            }
            if (program->stmt_count || (program->decl_count && !program->declarations)) {
                error = "compilation graph has unsupported top-level statements or missing declarations: " +
                    std::string(session->source_path ? session->source_path : "<unknown>") +
                    " (statements=" + std::to_string(program->stmt_count) +
                    ", declarations=" + std::to_string(program->decl_count) + ")";
                return std::nullopt;
            }
            std::vector<Edge> imports;
            imports.reserve(session->checked_module_edges.size());
            std::unordered_map<const ASTDecl*, const CheckedModuleEdge*> edges_by_declaration;
            edges_by_declaration.reserve(session->checked_module_edges.size());
            std::unordered_set<const ASTDecl*> consumed_edges;
            consumed_edges.reserve(session->checked_module_edges.size());
            for (const auto& checked_edge : session->checked_module_edges) {
                if (!checked_edge.declaration ||
                    !edges_by_declaration.emplace(checked_edge.declaration, &checked_edge).second) {
                    error = "compilation graph contains duplicate checked import declarations";
                    return std::nullopt;
                }
            }
            // Index canonical contained declarations without changing the
            // source-ordered import edges owned by this checked session.
            std::vector<const ASTDecl*> pending;
            for (size_t index = 0; index < program->decl_count; ++index)
                pending.push_back(program->declarations[index]);
            while (!pending.empty()) {
                const auto* declaration = pending.back();
                pending.pop_back();
                if (!declaration || !graph.declarations_.emplace(declaration,
                        static_cast<ModuleId>(cursor)).second) {
                    error = "compilation graph declaration has no unique canonical owner";
                    return std::nullopt;
                }
                graph.declaration_order_.push_back({declaration, static_cast<ModuleId>(cursor)});
                if (declaration->type == ASTDeclType::DECL_STRUCT ||
                    declaration->type == ASTDeclType::DECL_IMPL) {
                    const auto count = declaration->type == ASTDeclType::DECL_STRUCT
                        ? declaration->as.struct_decl.method_count : declaration->as.impl.method_count;
                    const auto methods = declaration->type == ASTDeclType::DECL_STRUCT
                        ? declaration->as.struct_decl.methods : declaration->as.impl.methods;
                    if (count && !methods) {
                        error = "compilation graph methods have no declaration storage";
                        return std::nullopt;
                    }
                    for (size_t index = 0; index < count; ++index) pending.push_back(methods[index]);
                }
                if (declaration->type == ASTDeclType::DECL_EXPORT) {
                    if (!declaration->as.export_decl) {
                        error = "compilation graph export has no descriptor";
                        return std::nullopt;
                    }
                    if (declaration->as.export_decl->kind == EXPORT_DECLARATION)
                        pending.push_back(declaration->as.export_decl->as.decl.declaration);
                } else if (declaration->type == ASTDeclType::DECL_MODULE) {
                    const auto& module = declaration->as.module;
                    if (module.decl_count && !module.declarations) {
                        error = "compilation graph nested module has no declarations";
                        return std::nullopt;
                    }
                    for (size_t index = 0; index < module.decl_count; ++index)
                        pending.push_back(module.declarations[index]);
                }
            }
            for (size_t index = 0; index < program->decl_count; ++index) {
                const auto* declaration = program->declarations[index];
                size_t spelling_length = 0;
                if (!declaration || !semantic_static_module_specifier(*declaration, spelling_length)) continue;
                if (!spelling_length) {
                    error = "compilation graph static module specifier is empty";
                    return std::nullopt;
                }
                const auto checked_edge = edges_by_declaration.find(declaration);
                if (checked_edge == edges_by_declaration.end()) {
                    error = "compilation graph import has no checked edge";
                    return std::nullopt;
                }
                consumed_edges.insert(declaration);
                const auto& edge = *checked_edge->second;
                auto* owner = const_cast<VJModule*>(edge.definition_owner);
                if (edge.declaration != declaration || !owner) {
                    error = "compilation graph import lacks a ready canonical checked owner";
                    return std::nullopt;
                }
                // Declaration-only interfaces cannot cross the executable
                // boundary. Re-parsing them here recreated the old source
                // fallback and rebuilt the dependency graph on every launch.
                // Only a body-complete package owner may be admitted.
                const bool external_owner = module_is_authenticated_executable_owner(owner);
                if (owner->semantic_interface_only && !external_owner) {
                    error = "compilation graph requires a body-complete package owner; declaration-only interface promotion is retired: " +
                        std::string(owner->resolved_path ? owner->resolved_path : "<unknown>");
                    return std::nullopt;
                }
                if (!external_owner && !module_is_body_complete_owner(owner)) {
                    error = "compilation graph import lacks a ready canonical checked owner";
                    return std::nullopt;
                }
                const auto* dependency = owner->semantic_analyzer;
                auto found = dependency ? identities.find(dependency) : identities.end();
                ModuleId target;
                if (external_owner) {
                    const auto external = external_identities.find(owner);
                    if (external == external_identities.end()) {
                        target = static_cast<ModuleId>(graph.nodes_.size());
                        external_identities.emplace(owner, target);
                        graph.nodes_.push_back({nullptr, owner, {}, true});
                    } else target = external->second;
                } else if (found == identities.end()) {
                    if (graph.nodes_.size() >= std::numeric_limits<ModuleId>::max()) {
                        error = "compilation graph module identity space is exhausted";
                        return std::nullopt;
                    }
                    target = static_cast<ModuleId>(graph.nodes_.size());
                    identities.emplace(dependency, target);
                    graph.nodes_.push_back({dependency, owner, {}, false});
                } else {
                    target = found->second;
                    // Importing the root is a cycle. Two different module
                    // owners must never claim one checked analyzer identity.
                    if (!target || graph.nodes_[target].definition_owner != owner) {
                        error = "compilation graph contains a cycle or conflicting canonical owner";
                        return std::nullopt;
                    }
                }
                imports.push_back({declaration, target});
            }
            if (consumed_edges.size() != edges_by_declaration.size()) {
                error = "compilation graph edge is outside its checked program";
                return std::nullopt;
            }
            graph.nodes_[cursor].imports = std::move(imports);
        }

        // Source-ordered dependency postorder, with one initialization per
        // canonical module. Explicit frames avoid source-depth recursion.
        struct Frame { ModuleId module; size_t edge; };
        std::vector<Frame> stack;
        std::vector<uint8_t> state(graph.nodes_.size(), 0);
        graph.initialization_sessions_.reserve(graph.nodes_.size());
        stack.push_back({0, 0});
        state[0] = 1;
        while (!stack.empty()) {
            auto& frame = stack.back();
            const auto& node = graph.nodes_[frame.module];
            if (frame.edge < node.imports.size()) {
                const ModuleId target = node.imports[frame.edge++].target;
                if (state[target] == 1) {
                    error = "compilation graph contains a cyclic initialization dependency";
                    return std::nullopt;
                }
                if (!state[target]) {
                    state[target] = 1;
                    stack.push_back({target, 0});
                }
            } else {
                state[frame.module] = 2;
                if (node.analyzer) graph.initialization_sessions_.push_back(node.analyzer);
                stack.pop_back();
            }
        }
        return graph;
    }

private:
    CheckedCompilationGraph() = default;
    std::vector<Node> nodes_;
    std::unordered_map<const ASTDecl*, ModuleId> declarations_;
    std::vector<const SemanticAnalyzer*> initialization_sessions_;
    const ReadOnlyDeclarations* accepted_ = nullptr;
    std::vector<Declaration> declaration_order_;
};

} // namespace vj::semantic
#endif
