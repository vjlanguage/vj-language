#include "vj/package_compilation.hpp"
#include "vj/checked_declaration_identity.hpp"
#include "vj/semantic_body_store.hpp"
#include <charconv>
#include "vj/checked_compilation_graph.hpp"
#include "package_resolver.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/symbol_table_impl.hpp"
#include "vj/type_impl.hpp"
#include "module_internal.hpp"

#include <cstdio>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <functional>
#include <filesystem>
#include <map>
#include <set>
#include "../vendor/libsodium/src/libsodium/include/sodium/crypto_hash_sha256.h"
#include <unordered_map>
#include <unordered_set>

using enum ASTDeclType;
using enum ASTTypeExprKind;

namespace vj {
namespace {

struct PackageNameHash final {
    using is_transparent = void;
    std::size_t operator()(std::string_view value) const noexcept {
        return std::hash<std::string_view>{}(value);
    }
    std::size_t operator()(const std::string& value) const noexcept {
        return (*this)(std::string_view(value));
    }
};

struct PackageNameEqual final {
    using is_transparent = void;
    bool operator()(std::string_view left, std::string_view right) const noexcept {
        return left == right;
    }
    bool operator()(const std::string& left, std::string_view right) const noexcept {
        return std::string_view(left) == right;
    }
    bool operator()(std::string_view left, const std::string& right) const noexcept {
        return left == std::string_view(right);
    }
    bool operator()(const std::string& left, const std::string& right) const noexcept {
        return left == right;
    }
};

class PackageTraceTimer final {
public:
    PackageTraceTimer(PackageStartupTraceEventFn callback, void* context,
                      const char* phase) noexcept
        : callback_(callback), context_(context), phase_(phase), started_(std::chrono::steady_clock::now()) {}
    ~PackageTraceTimer() {
        if (callback_ && phase_)
            callback_(context_, phase_, std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started_).count());
    }
private:
    PackageStartupTraceEventFn callback_;
    void* context_;
    const char* phase_;
    std::chrono::steady_clock::time_point started_;
};

class PackagePreludeView final : public semantic::ReadOnlyDeclarations {
public:
    explicit PackagePreludeView(const SemanticAnalyzer* owner) noexcept
        : owner_(owner) {
        index_owner(owner_);
    }

    [[nodiscard]] const semantic::DeclarationSessionIdentity* session_identity() const noexcept override {
        return &identity_;
    }

    [[nodiscard]] const Symbol* lookup(std::string_view name) const override {
        if (name.empty()) return nullptr;
        const auto found = lookup_index_.find(name);
        return found == lookup_index_.end() ? nullptr : found->second;
    }

    [[nodiscard]] std::span<const VJModule* const> checked_modules() const noexcept override {
        return {};
    }

    [[nodiscard]] bool permits_private_global(const Symbol* symbol) const noexcept override {
        if (!symbol) return false;
        if (owner_ && owner_->symbol_table &&
            symbol->declaring_scope == owner_->symbol_table->global_scope) return true;
        for (const SemanticAnalyzer* owner : owners_) {
            if (owner && owner->symbol_table &&
                symbol->declaring_scope == owner->symbol_table->global_scope) return true;
        }
        return false;
    }

    [[nodiscard]] std::optional<uint64_t> declaration_identity(
        const ASTDecl*) const override {
        return std::nullopt;
    }

    [[nodiscard]] const SemanticAnalyzer* declaration_owner(
        const ASTDecl*) const noexcept override {
        return nullptr;
    }

    void add_owner(const SemanticAnalyzer* owner) noexcept {
        if (!owner || owner == owner_) return;
        if (std::find(owners_.begin(), owners_.end(), owner) == owners_.end())
            owners_.push_back(owner);
        index_owner(owner);
    }

    void reset_owners() noexcept {
        // The root scope is already indexed when no dependency owners exist.
        if (owners_.empty()) return;
        owners_.clear();
        lookup_index_.clear();
        index_owner(owner_);
    }

private:
    void index_owner(const SemanticAnalyzer* owner) noexcept {
        if (!owner || !owner->symbol_table || !owner->symbol_table->global_scope) return;
        // The old implementation searched every published analyzer in order
        // for each name lookup. That made package admission cost grow with
        // both module count and semantic lookups. Mature package systems
        // publish one immutable export/name table instead. Preserve the old
        // precedence by inserting only the first definition for a spelling.
        semantic::scope_foreach(owner->symbol_table->global_scope, [this](Symbol* symbol) {
            if (!symbol || !symbol->name || symbol->name[0] == '\0') return;
            lookup_index_.try_emplace(symbol->name, symbol);
        });
    }

    const SemanticAnalyzer* owner_;
    semantic::DeclarationSessionIdentity identity_;
    std::vector<const SemanticAnalyzer*> owners_;
    std::unordered_map<std::string, const Symbol*, PackageNameHash, PackageNameEqual> lookup_index_;
};

// A semantic-pack module is executable only when the pack authenticates the
// aggregate that owns its checked bodies.  Such a module deliberately has no
// source analyzer in this process; sending it through source admission would
// reopen the source graph and defeat the package artifact boundary.
std::string import_path_key(std::string_view importer, std::string_view spelling) {
    std::string key;
    key.reserve(importer.size() + spelling.size() + 1);
    key.append(importer);
    key.push_back('\0');
    key.append(spelling);
    return key;
}


const char* declaration_name(const ASTDecl* declaration, std::size_t* length) {
    if (length) *length = 0;
    if (!declaration) return nullptr;
    switch (declaration->type) {
        case DECL_FUNCTION:
            if (length) *length = declaration->as.func.name_length;
            return declaration->as.func.name;
        case DECL_STRUCT:
            if (length) *length = declaration->as.struct_decl.name_length;
            return declaration->as.struct_decl.name;
        case DECL_ENUM:
            if (length) *length = declaration->as.enum_decl.name_length;
            return declaration->as.enum_decl.name;
        case DECL_INTERFACE:
            if (length) *length = declaration->as.interface_decl.name_length;
            return declaration->as.interface_decl.name;
        case DECL_TYPE_ALIAS:
            if (length) *length = declaration->as.type_alias.name_length;
            return declaration->as.type_alias.name;
        case DECL_VARIABLE:
            if (length) *length = declaration->as.var.name_length;
            return declaration->as.var.name;
        default:
            return nullptr;
    }
}

const ASTDecl* unwrap_export(const ASTDecl* declaration, bool* exported) {
    if (exported) *exported = false;
    if (!declaration || declaration->type != DECL_EXPORT || !declaration->as.export_decl) {
        return declaration;
    }
    const VJExportDecl* export_decl = declaration->as.export_decl;
    if (exported) *exported = true;
    if (export_decl->kind == EXPORT_DECLARATION && export_decl->as.decl.declaration) {
        return export_decl->as.decl.declaration;
    }
    return nullptr;
}

void append_type_key(const ASTTypeExpr* type, std::string& out) {
    if (!type) {
        out += "?";
        return;
    }
    switch (type->kind) {
        case AST_TYPE_NAMED:
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_GENERIC_PARAM:
            out.append(type->as.named.name ? type->as.named.name : "",
                       type->as.named.length);
            return;
        case AST_TYPE_ARRAY:
            out += "[";
            append_type_key(type->as.array.element_type, out);
            out += "]";
            return;
        case AST_TYPE_NULLABLE:
            append_type_key(type->as.nullable.inner, out);
            out += "?";
            return;
        case AST_TYPE_POINTER:
            out += "*";
            append_type_key(type->as.pointer.pointee, out);
            return;
        case AST_TYPE_UNION:
            out += "(";
            for (std::size_t i = 0; i < type->as.union_type.member_count; ++i) {
                if (i) out += "|";
                append_type_key(type->as.union_type.members[i], out);
            }
            out += ")";
            return;
        case AST_TYPE_FUNCTION:
            out += "fn(";
            for (std::size_t i = 0; i < type->as.function.param_count; ++i) {
                if (i) out += ",";
                append_type_key(type->as.function.param_types[i], out);
            }
            out += ")->";
            append_type_key(type->as.function.return_type, out);
            return;
        case AST_TYPE_APPLIED:
            append_type_key(type->as.applied.base, out);
            out += "<";
            for (std::size_t i = 0; i < type->as.applied.arg_count; ++i) {
                if (i) out += ",";
                append_type_key(type->as.applied.type_args[i], out);
            }
            out += ">";
            return;
        case AST_TYPE_REFERENCE:
            out += "&";
            append_type_key(type->as.pointer.pointee, out);
            return;
        default:
            out += "?";
            return;
    }
}

std::string declaration_signature(const ASTDecl* declaration) {
    if (!declaration) return {};
    if (declaration->type == DECL_FUNCTION) {
        const ASTFuncDecl& function = declaration->as.func;
        std::string result = "fn(";
        for (std::size_t index = 0; index < function.param_count; ++index) {
            if (index) result += ",";
            const ASTParam& parameter = function.params[index];
            if (parameter.type_expr) append_type_key(parameter.type_expr, result);
            else if (parameter.type_name) result.append(parameter.type_name, parameter.type_name_length);
            else result += "?";
        }
        result += ")->";
        if (function.return_type_expr) append_type_key(function.return_type_expr, result);
        else if (function.return_type) result.append(function.return_type, function.return_type_length);
        else result += "void";
        if (function.is_variadic) result += ";variadic";
        return result;
    }
    if (declaration->type == DECL_VARIABLE && declaration->as.var.type_expr) {
        std::string result;
        append_type_key(declaration->as.var.type_expr, result);
        return result;
    }
    return {};
}

} // namespace

PackageSemanticOwner::PackageSemanticOwner(TypeContext* type_context) noexcept
    : type_context_(type_context) {}

PackageSemanticOwner::~PackageSemanticOwner() = default;

void PackageSemanticOwner::attach_root(const SemanticAnalyzer* owner) noexcept {
    prelude_.reset();
    if (owner) prelude_ = std::make_unique<PackagePreludeView>(owner);
}

void PackageSemanticOwner::register_dependency(const SemanticAnalyzer* owner) noexcept {
    if (!owner || !prelude_) return;
    static_cast<PackagePreludeView*>(prelude_.get())->add_owner(owner);
}

void PackageSemanticOwner::reset_products() noexcept {
    imported_function_types_.clear();
    compiler_hosts_published_ = false;
    if (prelude_) static_cast<PackagePreludeView*>(prelude_.get())->reset_owners();
}

Type* PackageSemanticOwner::cached_imported_function_type(
    const ASTFuncDecl* declaration) const noexcept {
    if (!declaration) return nullptr;
    const auto found = imported_function_types_.find(declaration);
    return found == imported_function_types_.end() ? nullptr : found->second;
}

void PackageSemanticOwner::cache_imported_function_type(
    const ASTFuncDecl* declaration, Type* type) noexcept {
    if (!declaration || !type) return;
    imported_function_types_.emplace(declaration, type);
}

PackageCompilationSession::PackageCompilationSession(
    VJModuleLoader* loader, TypeContext* type_context) noexcept
    : loader_(loader),
      semantic_owner_(std::make_unique<PackageSemanticOwner>(type_context)),
      typed_product_(std::make_unique<PackageTypedProduct>()) {}

PackageCompilationSession::~PackageCompilationSession() {
    if (discovery_loader_) {
        module_loader_free(discovery_loader_);
        discovery_loader_ = nullptr;
    }
    if (discovery_arena_) {
        arena_destroy(discovery_arena_);
        discovery_arena_ = nullptr;
    }
}

void PackageCompilationSession::attach_prelude(const SemanticAnalyzer* owner) noexcept {
    if (semantic_owner_) semantic_owner_->attach_root(owner);
}

void PackageCompilationSession::register_prelude_owner(const SemanticAnalyzer* owner) noexcept {
    if (semantic_owner_) semantic_owner_->register_dependency(owner);
}

Type* PackageCompilationSession::cached_imported_function_type(
    const ASTFuncDecl* declaration) const noexcept {
    return semantic_owner_ ? semantic_owner_->cached_imported_function_type(declaration) : nullptr;
}

void PackageCompilationSession::cache_imported_function_type(
    const ASTFuncDecl* declaration, Type* type) noexcept {
    if (semantic_owner_) semantic_owner_->cache_imported_function_type(declaration, type);
}

VJModule* PackageCompilationSession::lookup_module(const char* spelling,
                                                   const char* from_path) const {
    if (!spelling || !from_path) return nullptr;
    const auto found = import_path_index_.find(import_path_key(from_path, spelling));
    if (found == import_path_index_.end()) return nullptr;
    return lookup_loader_module(found->second);
}

const char* PackageCompilationSession::lookup_module_path(const char* spelling,
                                                          const char* from_path) const noexcept {
    if (!spelling || !from_path) return nullptr;
    const auto found = import_path_index_.find(import_path_key(from_path, spelling));
    return found == import_path_index_.end() ? nullptr : found->second.c_str();
}

VJModule* PackageCompilationSession::lookup_loader_module(
    std::string_view canonical_path) const noexcept {
    const auto indexed = module_index_.find(std::string(canonical_path));
    if (indexed == module_index_.end() || indexed->second >= modules_.size()) return nullptr;
    return modules_[indexed->second].loader_module;
}

VJModule* PackageCompilationSession::admit_module(std::string_view canonical_path) {
    const std::string key(canonical_path);
    const auto cached = admitted_module_index_.find(key);
    if (cached != admitted_module_index_.end()) return cached->second;
    VJModule* module = lookup_loader_module(canonical_path);
    if (!module) {
        error_ = "Package discovery has no retained canonical module owner: " + key;
        admitted_module_index_.emplace(key, nullptr);
        return nullptr;
    }
    if (module_is_authenticated_executable_owner(module)) {
        // This is the package's already-published executable owner.  It has
        // no local semantic analyzer by design; the checked image named by
        // semantic_pack_owner_path owns its bodies and lifecycle.
        admitted_module_index_.emplace(key, module);
        definition_owner_index_[key] = module;
        if (module->resolved_path && module->resolved_path[0] != '\0')
            definition_owner_index_[module->resolved_path] = module;
        if (!typed_product_ || !typed_product_->publish_external_module(key, module)) {
            error_ = typed_product_ && typed_product_->error()
                ? typed_product_->error()
                : "Package admission could not publish its external typed module product";
            admitted_module_index_[key] = nullptr;
            return nullptr;
        }
        return module;
    }
    module = module_loader_admit_parsed_module(loader_, module);
    if (!module && loader_ && loader_->last_error) {
        error_ = loader_->last_error;
    }
    // Discovery may have retained an authenticated interface-only view.  A
    // successful admission can replace that view with the canonical hydrated
    // source owner in the loader cache; update the package graph record before
    // sealing so the graph cannot continue to inspect the retired interface.
    const auto module_index = module_index_.find(key);
    if (module_index != module_index_.end() && module_index->second < modules_.size()) {
        modules_[module_index->second].loader_module = module;
    }
    admitted_module_index_.emplace(key, module);
    if (module && !module_is_body_complete_owner(module)) {
        error_ = "Package admission produced a non-body-complete source owner: " + key;
        admitted_module_index_[key] = nullptr;
        return nullptr;
    }
    // A complete body is not sufficient by itself.  The executable owner
    // must belong to this package transaction and use the package TypeContext
    // that authenticated its imports and declarations.  Without this check a
    // complete module from another loader/session could be mistaken for an
    // admitted dependency, leaving semantic facts and deferred lowering in
    // different ownership universes.
    if (module) {
        const auto* analyzer = module->semantic_analyzer;
        if (!analyzer || analyzer->package_session != this ||
            analyzer->type_ctx != semantic_type_context() ||
            analyzer->symbol_table != module->semantic_symbol_table ||
            analyzer->config.defer_function_bodies ||
            analyzer->current_program != module->ast ||
            analyzer->checked_module_program != module->ast ||
            analyzer->checked_export_program != module->ast) {
            error_ = "Package admission produced an owner outside the package semantic contract: " + key;
            admitted_module_index_[key] = nullptr;
            return nullptr;
        }
    }
    if (module) {
        // Admission above authenticates this module as the package's complete
        // executable owner.  Publish that owner directly; consulting the
        // loader's secondary definition map here would reintroduce a legacy
        // source-hydration authority into the checked package path.
        VJModule* owner = module;
        if (!module_is_body_complete_owner(owner)) {
            error_ = "Package admission resolved a non-body-complete definition owner: " + key;
            admitted_module_index_[key] = nullptr;
            return nullptr;
        }
        definition_owner_index_[key] = owner;
        if (owner->resolved_path && owner->resolved_path[0] != '\0')
            definition_owner_index_[owner->resolved_path] = owner;
        if (!typed_product_ || !typed_product_->publish_module(key, owner)) {
            error_ = typed_product_ && typed_product_->error()
                ? typed_product_->error()
                : "Package admission could not publish its typed module product";
            admitted_module_index_[key] = nullptr;
            return nullptr;
        }
    }
    return module;
}

bool PackageCompilationSession::seal_typed_product() {
    if (!typed_product_) { error_ = "typed package product is missing"; return false; }
    if (typed_product_->sealed()) return true;
    const auto modules = typed_product_->modules();
    const auto entry = std::find_if(modules.begin(), modules.end(), [&](const auto& module) {
        return !module.external && module.canonical_path == entry_path_;
    });
    if (entry == modules.end() || !entry->analyzer) {
        error_ = "typed package sealing requires its admitted entry module"; return false;
    }
    // Reserved modules enter through checked semantic edges rather than the
    // application resolver's discovery queue. Seal the actual executable
    // closure, including those owners, before assigning package membership.
    auto graph = [&] {
        PackageTraceTimer timer(startup_trace_event_, startup_trace_context_,
                                "cpp.checked-graph-admission");
        return semantic::CheckedCompilationGraph::admit(*entry->analyzer, error_);
    }();
    if (!graph) return false;
    for (const auto& node : graph->nodes()) {
        if (!node.definition_owner) continue; // The entry is already published.
        auto* owner = const_cast<VJModule*>(node.definition_owner);
        if (!owner->resolved_path || !owner->resolved_path[0]) {
            error_ = "checked package closure contains an owner without a canonical path"; return false;
        }
        const bool published = node.external_executable_owner
            ? typed_product_->publish_external_module(owner->resolved_path, owner)
            : typed_product_->publish_module(owner->resolved_path, owner);
        if (!published) {
            error_ = typed_product_->error() ? typed_product_->error() : "checked closure publication failed";
            return false;
        }
    }
    auto graph_owner = std::make_shared<semantic::CheckedCompilationGraph>(std::move(*graph));
    if (typed_product_->seal(loader_, entry_path_)) {
        sealed_compilation_graph_ = std::move(graph_owner);
        return true;
    }
    error_ = typed_product_->error() ? typed_product_->error() : "typed package product sealing failed";
    return false;
}

VJModule* PackageCompilationSession::definition_owner(
    std::string_view canonical_path) const noexcept {
    if (!admission_active_ && !admission_sealed_) return nullptr;
    const auto found = definition_owner_index_.find(canonical_path);
    return found == definition_owner_index_.end() ? nullptr : found->second;
}

bool PackageCompilationSession::is_entry_path(const char* path) const noexcept {
    if (!path || entry_path_.empty()) return false;
    return std::strcmp(path, entry_path_.c_str()) == 0 ||
           (loader_ && module_loader_paths_share_cache_key(loader_, path, entry_path_.c_str()));
}

bool PackageCompilationSession::admit_dependencies() {
    if (admission_sealed_) return true;
    if (admission_failed_) {
        if (error_.empty()) error_ = "Package admission transaction is terminated; create a fresh package session";
        return false;
    }
    // Admission must run through the loader that owns this package session.
    // Without this identity check a caller could analyze the retained ASTs
    // with a detached loader, creating semantic owners outside the package
    // transaction and making later import resolution observe a different
    // ownership universe.
    if (!loader_ || !loader_->package_compilation_active ||
        loader_->package_session != this) {
        error_ = "Package admission requires its attached package owner loader";
        return false;
    }
    PackageTraceTimer total_timer(startup_trace_event_, startup_trace_context_,
                                  "cpp.package-admission.total");
    error_.clear();
    // Discovery has already fixed the complete module population. Reserve
    // both admission indexes before publishing owners so the checked package
    // transaction does not repeatedly rehash while dependency bodies are
    // admitted. This is storage planning only: every insertion, identity
    // check, rollback, and owner publication remains unchanged.
    admitted_module_index_.reserve(modules_.size());
    definition_owner_index_.reserve(modules_.size() * 2);
    // Discovery already retained the complete source graph and indexed every
    // import edge. Admit modules in dependency order with bodies enabled so
    // each owner runs semantic analysis once. The former interface-first pass
    // followed by a second body-completion pass reran type resolution and
    // validation over the same ASTs before checked-program lowering.
    const bool previous_defer_bodies = loader_ && loader_->defer_function_bodies;
    if (loader_) loader_->defer_function_bodies = false;
    struct AdmissionTransaction final {
        PackageCompilationSession* session;
        VJModuleLoader* loader;
        bool previous_defer_bodies;
        bool committed = false;
        ~AdmissionTransaction() {
            if (loader) loader->defer_function_bodies = previous_defer_bodies;
            if (!committed) {
                // Admission indexes are transactional too.  A failed body
                // check may have inserted a null result or an owner for only
                // part of the import graph.  Retaining either entry would
                // make a later consumer trust an incomplete package instead
                // of requiring a fresh package owner transaction.
                session->admitted_module_index_.clear();
                session->definition_owner_index_.clear();
                if (session->typed_product_) session->typed_product_->reset();
                if (session->semantic_owner_) session->semantic_owner_->reset_products();
                session->admission_active_ = false;
                session->admission_sealed_ = false;
                session->admission_failed_ = true;
            }
        }
    } transaction{this, loader_, previous_defer_bodies};
    admission_active_ = true;
    std::vector<unsigned char> state(modules_.size(), 0);
    std::function<bool(std::size_t)> admit_postorder = [&](std::size_t index) {
        if (index >= modules_.size()) return true;
        if (state[index] == 2) return true;
        if (state[index] == 1) {
            error_ = "Package admission encountered an import cycle";
            return false;
        }
        state[index] = 1;
        const Module& module = modules_[index];
        for (std::size_t edge_index = module.import_begin;
             edge_index < module.import_begin + module.import_count; ++edge_index) {
            if (edge_index >= imports_.size()) break;
            if (!admit_postorder(imports_[edge_index].imported)) return false;
        }
        if (module.loader_module) {
            PackageTraceTimer module_timer(startup_trace_event_, startup_trace_context_,
                                           "cpp.package-admission.module");
            if (!admit_module(module.canonical_path)) return false;
        }
        state[index] = 2;
        return true;
    };
    const auto entry = module_index_.find(entry_path_);
    if (entry != module_index_.end() && !admit_postorder(entry->second)) return false;
    for (std::size_t index = 0; index < modules_.size(); ++index) {
        if (!admit_postorder(index)) return false;
    }
    // Seal only after every retained application module has published the
    // same complete-body owner contract.  A parsed, interface-only, or
    // deferred owner must never become an apparently successful package.
    for (const auto& module : modules_) {
        if (module.loader_module &&
            !module_is_authenticated_executable_owner(module.loader_module) &&
            !module_is_body_complete_owner(module.loader_module)) {
            const auto* owner = module.loader_module;
            const auto* analyzer = owner->semantic_analyzer;
            error_ = "Package admission cannot seal a non-body-complete module: " +
                module.canonical_path + " (status=" +
                std::to_string(static_cast<int>(owner->status)) + ", phase=" +
                std::to_string(static_cast<int>(owner->compile_phase)) +
                ", interface_only=" + (owner->semantic_interface_only ? "1" : "0") +
                ", deferred=" + (owner->function_bodies_deferred ? "1" : "0") +
                ", analyzer=" + (analyzer ? "1" : "0") +
                ", analysis_complete=" + (analyzer && analyzer->analysis_complete ? "1" : "0") +
                ", current_program=" + (analyzer && analyzer->current_program == owner->ast ? "1" : "0") +
                ", checked_module=" + (analyzer && analyzer->checked_module_program == owner->ast ? "1" : "0") +
                ", checked_export=" + (analyzer && analyzer->checked_export_program == owner->ast ? "1" : "0") + ")";
            return false;
        }
        if (module.loader_module &&
            !module_is_authenticated_executable_owner(module.loader_module)) {
            const auto* analyzer = module.loader_module->semantic_analyzer;
            if (!analyzer || analyzer->package_session != this ||
                analyzer->type_ctx != semantic_type_context() ||
                analyzer->symbol_table != module.loader_module->semantic_symbol_table ||
                analyzer->config.defer_function_bodies ||
                analyzer->current_program != module.loader_module->ast ||
                analyzer->checked_module_program != module.loader_module->ast ||
                analyzer->checked_export_program != module.loader_module->ast) {
                error_ = "Package admission cannot seal an owner outside the package semantic contract: " +
                    module.canonical_path;
                return false;
            }
        }
    }
    admission_active_ = false;
    admission_sealed_ = true;
    transaction.committed = true;
    return true;
}

void PackageCompilationSession::rebind_definition_owners(SemanticAnalyzer* root) noexcept {
    auto rebind = [&](SemanticAnalyzer* analyzer) {
        if (!analyzer) return;
        for (auto& edge : analyzer->checked_module_edges) {
            if (!edge.definition_owner || !edge.definition_owner->resolved_path) continue;
            if (auto* owner = definition_owner(edge.definition_owner->resolved_path)) {
                edge.definition_owner = owner;
            }
        }
        if (!analyzer->symbol_table || !analyzer->symbol_table->global_scope) return;
        struct RebindState final {
            PackageCompilationSession* session;
        } state{this};
        scope_foreach(analyzer->symbol_table->global_scope, [](Symbol* symbol, void* context) {
            auto* state = static_cast<RebindState*>(context);
            auto* session = state->session;
            if (!symbol || !symbol->definition_owner ||
                !symbol->definition_owner->resolved_path) return;
            if (auto* owner = session->definition_owner(symbol->definition_owner->resolved_path)) {
                symbol->definition_owner = owner;
            }
        }, &state);
    };

    rebind(root);
    for (const auto& module : modules_) {
        if (module.loader_module) rebind(module.loader_module->semantic_analyzer);
    }
}

namespace {

std::string export_index_key(std::size_t module_index, const char* name,
                             std::size_t name_length) {
    std::string key;
    key.reserve(sizeof(module_index) + 1 + name_length);
    key.append(reinterpret_cast<const char*>(&module_index), sizeof(module_index));
    key.push_back('\0');
    key.append(name, name_length);
    return key;
}

} // namespace

std::array<std::uint8_t, 32> checked_declaration_identity(
    std::string_view canonical_module, std::string_view checked_context,
    std::uint32_t kind, std::uint64_t source_offset) {
    crypto_hash_sha256_state state{};
    crypto_hash_sha256_init(&state);
    const auto feed = [&](std::string_view bytes) {
        std::array<unsigned char, 8> length{};
        for (unsigned i = 0; i < 8; ++i)
            length[i] = static_cast<unsigned char>(std::uint64_t(bytes.size()) >> (i * 8));
        crypto_hash_sha256_update(&state, length.data(), length.size());
        crypto_hash_sha256_update(&state, reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size());
    };
    const auto number = [&](std::uint64_t value) {
        std::array<char, 24> buffer{};
        const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
        feed(std::string_view(buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data())));
    };
    const bool canonical_context=checked_context.size()==64 &&
        std::all_of(checked_context.begin(),checked_context.end(),[](char value) {
            return (value>='0' && value<='9') || (value>='a' && value<='f');
        });
    if (canonical_context) {
        // The authenticated module context already binds the logical module
        // owner, source bytes, package manifest and outgoing checked edges.
        // Re-adding a checkout path here would make the same declaration
        // acquire a different identity after package relocation.
        feed("vj-checked-declaration/v3"); feed(checked_context);
    } else {
        feed("vj-checked-declaration/v2"); feed(canonical_module); feed(checked_context);
    }
    number(kind); number(source_offset);
    std::array<std::uint8_t, 32> identity{};
    crypto_hash_sha256_final(&state, identity.data());
    return identity;
}

bool PackageTypedProduct::validate_body_summaries(const SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->analysis_complete || analyzer->has_errors) {
        error_ = "typed package product contains an unanalyzed semantic owner";
        return false;
    }
    // A non-empty summary map alone is not a body-complete certificate: a
    // broken publisher could omit one function and still leave the remaining
    // summaries internally consistent.  Walk the checked declaration graph
    // and require one certified summary for every executable source body.
    // This keeps the semantic package/body owner boundary closed before IR
    // lowering is allowed to publish executable code.
    const ASTProgram* program = analyzer->checked_module_program;
    if (!program) {
        error_ = "typed package product has no checked module program";
        return false;
    }
    std::unordered_set<const ASTFuncDecl*> expected_functions;
    std::function<bool(const ASTDecl*)> visit_decl;
    std::function<bool(ASTDecl* const*, std::size_t)> visit_decls;
    visit_decls = [&](ASTDecl* const* declarations, std::size_t count) {
        if (count != 0 && !declarations) {
            error_ = "typed package product has a null declaration list";
            return false;
        }
        for (std::size_t index = 0; index < count; ++index) {
            if (!visit_decl(declarations[index])) return false;
        }
        return true;
    };
    visit_decl = [&](const ASTDecl* declaration) {
        if (!declaration) {
            error_ = "typed package product has a null declaration owner";
            return false;
        }
        switch (declaration->type) {
            case ASTDeclType::DECL_FUNCTION:
                if (declaration->as.func.body)
                    expected_functions.insert(&declaration->as.func);
                return true;
            case ASTDeclType::DECL_EXPORT:
                return declaration->as.export_decl &&
                    declaration->as.export_decl->kind == EXPORT_DECLARATION
                    ? visit_decl(declaration->as.export_decl->as.decl.declaration)
                    : true;
            case ASTDeclType::DECL_STRUCT:
                return visit_decls(declaration->as.struct_decl.methods,
                                   declaration->as.struct_decl.method_count);
            case ASTDeclType::DECL_IMPL:
                return visit_decls(declaration->as.impl.methods, declaration->as.impl.method_count);
            case ASTDeclType::DECL_MODULE:
                return visit_decls(declaration->as.module.declarations,
                                   declaration->as.module.decl_count);
            default:
                return true;
        }
    };
    if (!visit_decls(program->declarations, program->decl_count)) return false;
    for (const ASTFuncDecl* function : expected_functions) {
        const auto found = analyzer->checked_body_summaries.find(function);
        if (found == analyzer->checked_body_summaries.end() ||
            !found->second.execution_structure_validated) {
            error_ = "typed package product has an uncertified executable body";
            return false;
        }
    }
    for (const auto& [owner, summary] : analyzer->checked_body_summaries) {
        if (!owner || !owner->body || expected_functions.find(owner) == expected_functions.end()) {
            error_ = "typed package product contains a body summary outside the checked owner graph";
            return false;
        }
        if (!summary.execution_structure_validated ||
            summary.expression_order.size() != summary.expression_structures.size() ||
            summary.statement_structures.size() != summary.statements.size() ||
            summary.statement_ids.size() != summary.statements.size()) {
            error_ = "typed package product contains an incomplete checked body summary";
            return false;
        }
    }
    return true;
}

bool PackageTypedProduct::compute_identity(VJModuleLoader* loader, std::string_view entry_path) {
    VjResolutionInputs inputs;
    if (entry_path.empty() || !module_loader_resolution_inputs(loader, inputs)) {
        error_ = "typed closure identity requires admitted resolution inputs and an entry";
        return false;
    }
    std::vector<std::size_t> ordered;
    ordered.reserve(modules_.size());
    for (std::size_t index = 0; index < modules_.size(); ++index) ordered.push_back(index);
    std::sort(ordered.begin(), ordered.end(), [&](auto left, auto right) {
        return modules_[left].canonical_path < modules_[right].canonical_path;
    });
    std::vector<const VJModule*> context_owners;
    context_owners.reserve(modules_.size());
    for (const auto& module : modules_) {
        if (!module.owner->resolved_path || module.canonical_path != module.owner->resolved_path) {
            error_ = "typed module generation requires its exact canonical owner path";
            return false;
        }
        context_owners.push_back(module.owner);
    }
    std::vector<std::string> contexts;
    if (!module_loader_checked_context_identities(loader, context_owners, contexts, error_)) return false;
    // Length-delimited SHA256 input identities are compiler generation keys;
    // they are not signatures or remote artifact authentication.
    auto feed = [](crypto_hash_sha256_state& state, std::string_view bytes) {
        std::array<unsigned char, 8> length{};
        const auto count = static_cast<std::uint64_t>(bytes.size());
        for (std::size_t index = 0; index < length.size(); ++index)
            length[index] = static_cast<unsigned char>(count >> (index * 8));
        crypto_hash_sha256_update(&state, length.data(), length.size());
        crypto_hash_sha256_update(&state,
            reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size());
    };
    auto hex = [](const auto& digest) {
        constexpr char alphabet[] = "0123456789abcdef";
        std::string result;
        result.reserve(digest.size() * 2);
        for (const auto byte : digest) { result += alphabet[byte >> 4]; result += alphabet[byte & 15]; }
        return result;
    };
    auto contains = [](const std::filesystem::path& root, const std::filesystem::path& source) {
        auto current = source.begin();
        for (auto component = root.begin(); component != root.end(); ++component, ++current)
            if (current == source.end() || *component != *current) return false;
        return true;
    };
    auto canonical_path = [](const std::filesystem::path& path) {
        std::error_code error;
        auto result = std::filesystem::weakly_canonical(path, error);
        return error ? path.lexically_normal() : result;
    };
    crypto_hash_sha256_state closure_state{};
    crypto_hash_sha256_init(&closure_state);
    feed(closure_state, "vj-checked-input-closure/v2");
    feed(closure_state, entry_path);
    feed(closure_state, "manifests");
    feed(closure_state, std::to_string(inputs.manifests.size()));
    for (const auto& [root, manifest] : inputs.manifests) {
        feed(closure_state, "manifest");
        feed(closure_state, root);
        feed(closure_state, manifest->source_path);
        feed(closure_state, manifest->source_bytes);
    }
    feed(closure_state, "resolution-edges");
    feed(closure_state, std::to_string(inputs.edges.size()));
    for (const auto& edge : inputs.edges) {
        feed(closure_state, "edge");
        feed(closure_state, edge.project_root);
        feed(closure_state, edge.importer);
        feed(closure_state, edge.specifier);
        feed(closure_state, edge.target);
    }
    std::map<std::string, PackageProduct> staged_by_location;
    feed(closure_state, "modules");
    feed(closure_state, std::to_string(ordered.size()));
    for (const auto index : ordered) {
        feed(closure_state, "module");
        const auto& module = modules_[index];
        feed(closure_state, module.canonical_path);
        feed(closure_state, module.external ? "external" : "source");
        if (module.external) {
            feed(closure_state, module.owner->checked_context_identity ? module.owner->checked_context_identity : "");
            feed(closure_state, module.owner->interface_fingerprint ? module.owner->interface_fingerprint : "");
            feed(closure_state, module.owner->dependency_interface_fingerprint ? module.owner->dependency_interface_fingerprint : "");
        } else {
            feed(closure_state, std::string_view(module.owner->source ? module.owner->source : "",
                                                module.owner->source ? module.owner->source_length : 0));
        }
        std::string root;
        std::shared_ptr<const VjPackageManifest> nearest;
        if (module.external) {
            const auto* store = module.owner->checked_body_store;
            const auto* manifest_path = module.owner->checked_manifest_identity;
            const auto* manifest_digest = module.owner->checked_manifest_digest;
            if (!store || !manifest_path || !manifest_digest) {
                error_ = "external package namespace has no authenticated manifest witness"; return false;
            }
            nearest = store->manifest;
            if (nearest) {
                std::array<std::uint8_t, 32> digest{};
                crypto_hash_sha256(digest.data(), reinterpret_cast<const unsigned char*>(nearest->source_bytes.data()),
                                   nearest->source_bytes.size());
                root = std::filesystem::path(nearest->source_path).parent_path().string();
                if (nearest->source_path != manifest_path || hex(digest) != manifest_digest ||
                    root.empty() || !contains(root, module.canonical_path)) {
                    error_ = "external package namespace changes its authenticated manifest witness"; return false;
                }
            } else if (manifest_path[0] || manifest_digest[0]) {
                error_ = "external package namespace lost its authenticated manifest snapshot"; return false;
            }
        } else {
            for (const auto& [candidate, manifest] : inputs.manifests) {
                if (candidate.size() > root.size() && contains(candidate, module.canonical_path)) {
                    root = candidate;
                    nearest = manifest;
                }
            }
        }
        const bool named = nearest && !nearest->name.empty();
        bool reserved_standard = false;
        if (!named && loader->config.std_lib_path && loader->config.std_lib_path[0]) {
            const auto standard_root = canonical_path(loader->config.std_lib_path);
            const auto module_path = canonical_path(module.canonical_path);
            const auto relative = module_path.lexically_relative(standard_root);
            if (!relative.empty() && *relative.begin() != "..") {
                reserved_standard = true;
            }
        }
        // Reserved std templates keep the same namespace when instantiated
        // from an installed provider as when compiled from source.
        if (module.external && !named && !reserved_standard) continue;
        const auto location = named ? root : (reserved_standard ? std::string("std") : module.canonical_path);
        const auto key = std::string(named ? "manifest:" : (reserved_standard ? "reserved:" : "source:")) + location;
        auto [found, inserted] = staged_by_location.try_emplace(key);
        auto& package = found->second;
        if (inserted) {
            package.canonical_location = location;
            if (named) {
                package.name = nearest->name;
                package.version = nearest->version;
                package.manifest = nearest;
            } else if (reserved_standard) {
                package.name = "std";
            }
        }
        package.modules.push_back(index);
    }
    if (staged_by_location.empty()) {
        error_ = "typed closure has no local source package";
        return false;
    }
    std::array<std::uint8_t, 32> closure_identity{};
    crypto_hash_sha256_final(&closure_state, closure_identity.data());
    std::vector<PackageProduct> staged;
    std::vector<std::size_t> assignments(modules_.size(), std::numeric_limits<std::size_t>::max());
    staged.reserve(staged_by_location.size());
    for (auto& [key, package] : staged_by_location) {
        crypto_hash_sha256_state package_state{};
        crypto_hash_sha256_init(&package_state);
        // A package identity is an owner identity, not merely an install
        // location. Source packages bind their own source snapshots in a
        // canonical path order. Authenticated external packages retain their
        // manifest namespace so independently built providers can compose;
        // importer-specific checked context generations must not enter this
        // identity because they describe incoming context, not the owner.
        const bool manifest_namespace = package.manifest && !package.name.empty();
        const bool reserved_standard = key == "reserved:std";
        const bool authenticated_external = manifest_namespace || std::any_of(
            package.modules.begin(), package.modules.end(),
            [&](const auto index) { return modules_[index].external; });
        feed(package_state, "vj-checked-package-namespace/v3");
        // External providers (including the reserved std modules, which have
        // no vj.json) are portable namespaces. Their physical installation
        // root is only a loader location and must not alter linked identities.
        // A named manifest package is one namespace even when an importer
        // materializes only an exported module subset; checked module
        // generations remain freshness/authentication facts below. Reserved
        // providers without a manifest still derive their namespace from
        // authenticated module generations and interface fingerprints.
        if (reserved_standard) {
            // The standard library has a reserved owner namespace independent
            // of its checkout/install path. Each module's checked generation
            // authenticates its source and outgoing edges, so source bytes do
            // not belong in this package-level namespace identity.
            feed(package_state, "reserved-standard-library/v1");
            feed(package_state, "std");
        } else if (authenticated_external) {
            if (manifest_namespace) {
                // Do not hash package.modules here: an importer may retain
                // only a public export while the provider contains private or
                // entry-only modules. Manifest name/version/bytes below are
                // the stable namespace authority.
                feed(package_state, "manifest-namespace");
            } else {
                feed(package_state, "external-namespace");
                auto namespace_modules = package.modules;
                std::sort(namespace_modules.begin(), namespace_modules.end(), [&](const auto left, const auto right) {
                    return modules_[left].owner->checked_context_identity <
                        modules_[right].owner->checked_context_identity;
                });
                feed(package_state, std::to_string(namespace_modules.size()));
                for (const auto index : namespace_modules) {
                    const auto& module = modules_[index];
                    feed(package_state, module.owner->checked_context_identity
                        ? module.owner->checked_context_identity : "");
                    feed(package_state, module.owner->interface_fingerprint
                        ? module.owner->interface_fingerprint : "");
                    feed(package_state, module.owner->dependency_interface_fingerprint
                        ? module.owner->dependency_interface_fingerprint : "");
                }
            }
        } else {
            feed(package_state, key);
        }
        feed(package_state, package.name);
        feed(package_state, package.version);
        feed(package_state,package.manifest?package.manifest->source_bytes:std::string_view{});
        auto package_modules = package.modules;
        std::sort(package_modules.begin(), package_modules.end(), [&](const auto left, const auto right) {
            return modules_[left].canonical_path < modules_[right].canonical_path;
        });
        if (!authenticated_external && !reserved_standard) {
            feed(package_state, std::to_string(package_modules.size()));
            for (const auto index : package_modules) {
                const auto& module = modules_[index];
                feed(package_state, module.canonical_path);
                feed(package_state, "source");
                feed(package_state, std::string_view(module.owner->source ? module.owner->source : "",
                                                     module.owner->source ? module.owner->source_length : 0));
                assignments[index] = staged.size();
            }
            std::unordered_set<std::string> owned_paths;
            for (const auto index : package_modules) owned_paths.insert(modules_[index].canonical_path);
            std::vector<const VjResolutionEdge*> outgoing;
            for (const auto& edge : inputs.edges)
                if (owned_paths.contains(edge.importer)) outgoing.push_back(&edge);
            std::sort(outgoing.begin(), outgoing.end(), [](const auto* left, const auto* right) {
                return std::tie(left->importer,left->specifier,left->target) <
                    std::tie(right->importer,right->specifier,right->target);
            });
            feed(package_state, "outgoing-dependencies");
            feed(package_state, std::to_string(outgoing.size()));
            for (const auto* edge : outgoing) {
                feed(package_state, edge->importer);
                feed(package_state, edge->specifier);
                feed(package_state, edge->target);
                const auto dependency = std::find_if(modules_.begin(), modules_.end(),
                    [&](const auto& module) { return module.canonical_path == edge->target; });
                if (dependency == modules_.end()) {
                    error_ = "typed package identity has an unresolved outgoing dependency";
                    return false;
                }
                feed(package_state, dependency->external ? "external" : "source");
                if (dependency->external) {
                    feed(package_state, dependency->owner->checked_context_identity
                        ? dependency->owner->checked_context_identity : "");
                    feed(package_state, dependency->owner->interface_fingerprint
                        ? dependency->owner->interface_fingerprint : "");
                    feed(package_state, dependency->owner->dependency_interface_fingerprint
                        ? dependency->owner->dependency_interface_fingerprint : "");
                } else {
                    feed(package_state, std::string_view(dependency->owner->source ? dependency->owner->source : "",
                                                         dependency->owner->source ? dependency->owner->source_length : 0));
                }
            }
        } else {
            for (const auto index : package_modules) assignments[index] = staged.size();
        }
        crypto_hash_sha256_final(&package_state, package.identity.data());
        package.identity_hex = hex(package.identity);
        if (std::any_of(staged.begin(), staged.end(), [&](const auto& prior) {
                return prior.identity == package.identity;
            })) {
            error_ = "typed package identity collides across distinct package namespaces";
            return false;
        }
        staged.push_back(std::move(package));
    }
    std::vector<DeclarationProduct> declarations;
    std::unordered_map<const ASTDecl*, std::size_t> declaration_index;
    std::set<std::array<std::uint8_t, 32>> declaration_keys;
    for (const auto module_index : ordered) {
        const auto& module = modules_[module_index];
        if (module.external) {
            const auto* store = module.owner->checked_body_store;
            if (!store) continue; // Concrete installed owners need no template inventory.
            if (assignments[module_index] >= staged.size()) continue;
            if (!store->bindings) {
                error_ = "external declaration inventory has no admitted bindings"; return false;
            }
            std::vector<const ASTDecl*> pointers(store->catalogue.declarations.size());
            std::vector<const Symbol*> symbols(pointers.size());
            for (const auto& [pointer, ref] : store->declarations) {
                if (!pointer || ref.empty() || ref.value > pointers.size() || pointers[ref.value-1]) {
                    error_ = "external declaration inventory has ambiguous membership"; return false;
                }
                pointers[ref.value-1] = pointer;
            }
            for (const auto& [symbol, ref] : store->symbols) {
                if (!symbol || ref.empty() || ref.value > store->catalogue.symbols.size()) {
                    error_ = "external declaration inventory has invalid symbol membership"; return false;
                }
                const auto& s = store->catalogue.symbols[ref.value-1];
                if (s.declaration.empty() || !symbol->declaration) continue;
                const auto i = s.declaration.value-1;
                if (i >= pointers.size() || pointers[i] != symbol->declaration ||
                    symbol->definition_owner != module.owner || symbols[i]) {
                    error_ = "external declaration inventory changes its canonical binding"; return false;
                }
                symbols[i] = symbol;
            }
            for (std::size_t i=0; i<pointers.size(); ++i) {
                if (!pointers[i] || !symbols[i]) continue;
                const auto& row = store->catalogue.declarations[i];
                const auto path = store->bindings->module_paths.find(row.module);
                if (path == store->bindings->module_paths.end()) {
                    error_ = "external declaration inventory has no admitted module path"; return false;
                }
                if (path->second != module.canonical_path) continue;
                std::string generation;
                constexpr char digits[] = "0123456789abcdef";
                for (const auto byte : row.generation) {generation += digits[byte>>4]; generation += digits[byte&15];}
                if (generation != contexts[module_index] || row.kind != static_cast<std::uint32_t>(pointers[i]->type) ||
                    row.signature.empty() || row.signature.value > store->bindings->types.size() ||
                    store->bindings->types[row.signature.value-1] != symbols[i]->type ||
                    declaration_index.contains(pointers[i]) || !declaration_keys.insert(row.identity).second) {
                    error_ = "external declaration inventory changes its admitted generation or signature"; return false;
                }
                const auto parent = row.enclosing.empty() ? nullptr : pointers[row.enclosing.value-1];
                DeclarationProduct record{pointers[i],parent,module_index,assignments[module_index],row.identity,symbols[i]};
                const auto index=declarations.size();declaration_index.emplace(pointers[i],index);declarations.push_back(record);
                auto& package=staged[record.package_index];package.declarations.push_back(index);
                if (pointers[i]->type==ASTDeclType::DECL_VARIABLE) package.global_declarations.push_back(index);
            }
            continue;
        }
        const auto* program = module.analyzer->checked_module_program;
        if (!program || program != module.owner->ast ||
            assignments[module_index] >= staged.size() ||
            (program->decl_count && !program->declarations)) {
            error_ = "declaration construction requires its exact checked module program"; return false;
        }
        struct Pending { const ASTDecl* declaration; const ASTDecl* enclosing; };
        std::vector<Pending> pending;
        const auto append = [&](ASTDecl* const* children, std::size_t count, const ASTDecl* enclosing) {
            if (count && !children) return false;
            for (std::size_t i=count;i>0;--i) pending.push_back({children[i-1],enclosing});
            return true;
        };
        if (!append(program->declarations,program->decl_count,nullptr)) return false;
        while (!pending.empty()) {
            const auto item=pending.back();pending.pop_back();
            const auto* declaration=item.declaration;
            if (!declaration || declaration_index.contains(declaration)) {
                error_ = "declaration construction has a null or repeated canonical owner"; return false;
            }
            DeclarationProduct record{declaration,item.enclosing,module_index,assignments[module_index]};
            if (const auto* checked=module.analyzer->declarations.find(declaration)) record.canonical_binding=checked->symbol;
            record.identity = checked_declaration_identity(module.canonical_path, contexts[module_index],
                static_cast<std::uint32_t>(declaration->type), declaration->location.offset);
            if (!declaration_keys.insert(record.identity).second) {
                error_ = "declaration construction repeats a generation-bound identity"; return false;
            }
            const auto index=declarations.size();
            declaration_index.emplace(declaration,index);declarations.push_back(record);
            auto& package=staged[record.package_index];package.declarations.push_back(index);
            if (declaration->type==ASTDeclType::DECL_VARIABLE) package.global_declarations.push_back(index);
            bool valid=true;
            switch (declaration->type) {
                case ASTDeclType::DECL_STRUCT:
                    valid=append(declaration->as.struct_decl.methods,declaration->as.struct_decl.method_count,declaration);break;
                case ASTDeclType::DECL_IMPL:
                    valid=append(declaration->as.impl.methods,declaration->as.impl.method_count,declaration);break;
                case ASTDeclType::DECL_MODULE:
                    valid=append(declaration->as.module.declarations,declaration->as.module.decl_count,declaration);break;
                case ASTDeclType::DECL_EXPORT:
                    valid=declaration->as.export_decl!=nullptr;
                    if (valid && declaration->as.export_decl->kind==EXPORT_DECLARATION)
                        pending.push_back({declaration->as.export_decl->as.decl.declaration,item.enclosing});
                    break;
                default:break;
            }
            if (!valid) {
                error_ = "declaration construction has malformed nested declaration storage"; return false;
            }
        }
    }
    auto closure_hex = hex(closure_identity);
    // All allocations complete before publishing the catalog and back-links.
    declarations_=std::move(declarations);
    declaration_index_=std::move(declaration_index);
    packages_ = std::move(staged);
    for (std::size_t index = 0; index < modules_.size(); ++index) {
        modules_[index].package_index = assignments[index];
        modules_[index].checked_context_identity = std::move(contexts[index]);
    }
    identity_ = closure_identity;
    identity_hex_ = std::move(closure_hex);
    return true;
}


const std::vector<std::size_t>* PackageCompilationSession::lookup_export_records(
    const char* spelling, const char* from_path, const char* name,
    std::size_t name_length) const {
    VJModuleLoader* resolver = discovery_loader_ ? discovery_loader_ : loader_;
    if (!resolver || !spelling || !name || name_length == 0) return nullptr;
    char canonical[1024] = {};
    if (!module_loader_resolve_canonical_path(resolver, spelling, from_path, canonical,
                                              sizeof(canonical))) {
        return nullptr;
    }
    const auto module_entry = module_index_.find(canonical);
    if (module_entry == module_index_.end() || module_entry->second >= modules_.size()) {
        return nullptr;
    }
    const std::size_t module = module_entry->second;
    if (module >= export_records_by_module_.size()) return nullptr;
    const auto export_entry = export_records_by_module_[module].find(
        std::string(name, name_length));
    return export_entry == export_records_by_module_[module].end() || export_entry->second.empty()
        ? nullptr : &export_entry->second;
}

const PackageCompilationSession::Declaration* PackageCompilationSession::lookup_export(
    const char* spelling, const char* from_path, const char* name,
    std::size_t name_length) const {
    const auto* records = lookup_export_records(spelling, from_path, name, name_length);
    if (!records || records->empty() || records->front() >= declarations_.size()) {
        return nullptr;
    }
    return &declarations_[records->front()];
}

const PackageCompilationSession::Declaration* PackageCompilationSession::lookup_export_canonical(
    std::string_view canonical_path, const char* name, std::size_t name_length) const {
    if (canonical_path.empty() || !name || name_length == 0) return nullptr;
    const auto module_entry = module_index_.find(std::string(canonical_path));
    if (module_entry == module_index_.end() || module_entry->second >= modules_.size()) {
        return nullptr;
    }
    const std::size_t module = module_entry->second;
    if (module >= export_records_by_module_.size()) return nullptr;
    const auto export_entry = export_records_by_module_[module].find(
        std::string(name, name_length));
    const auto* records = export_entry == export_records_by_module_[module].end()
        ? nullptr : &export_entry->second;
    if (!records || records->empty() || records->front() >= declarations_.size()) {
        return nullptr;
    }
    return &declarations_[records->front()];
}

const char* PackageCompilationSession::origin_path(const Declaration* declaration) const noexcept {
    if (!declaration || declaration->origin_module >= modules_.size()) return nullptr;
    return modules_[declaration->origin_module].canonical_path.c_str();
}

std::string PackageCompilationSession::declaration_identity(
    const Declaration& declaration) const {
    if (declaration.origin_module >= modules_.size()) return {};
    const auto& origin = modules_[declaration.origin_module].canonical_path;
    // The ordinal is session-local by design. The canonical source identity
    // and declaration source offset make the interface key stable across
    // importer aliases and preserve distinct overloads with the same name.
    return origin + "#" + std::to_string(declaration.source_offset) + ":" +
           std::to_string(static_cast<unsigned>(declaration.kind));
}

Type* PackageCompilationSession::resolve_type_shape(TypeContext* context,
                                                    const ASTTypeExpr* expression,
                                                    bool* complete) const {
    if (complete) *complete = false;
    if (!context || !expression) return nullptr;
    const auto resolve = [&](const ASTTypeExpr* child, bool* child_complete) -> Type* {
        return resolve_type_shape(context, child, child_complete);
    };
    switch (expression->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM: {
            const char* name = expression->as.named.name;
            const std::size_t length = expression->as.named.length;
            if (!name) return nullptr;
            if (length == 3 && std::memcmp(name, "int", 3) == 0) {
                if (complete) *complete = true;
                return type_int(context);
            }
            if (length == 5 && std::memcmp(name, "float", 5) == 0) {
                if (complete) *complete = true;
                return type_float(context);
            }
            if (length == 4 && std::memcmp(name, "bool", 4) == 0) {
                if (complete) *complete = true;
                return type_bool(context);
            }
            if (length == 6 && std::memcmp(name, "string", 6) == 0) {
                if (complete) *complete = true;
                return type_string(context);
            }
            if (length == 4 && std::memcmp(name, "void", 4) == 0) {
                if (complete) *complete = true;
                return type_void(context);
            }
            if (length == 4 && std::memcmp(name, "null", 4) == 0) {
                if (complete) *complete = true;
                return type_null(context);
            }
            return nullptr;
        }
        case AST_TYPE_ARRAY: {
            bool child_complete = false;
            Type* element = resolve(expression->as.array.element_type, &child_complete);
            if (!element || !child_complete) return nullptr;
            if (complete) *complete = true;
            return type_array(context, element, expression->as.array.size);
        }
        case AST_TYPE_NULLABLE: {
            bool child_complete = false;
            Type* inner = resolve(expression->as.nullable.inner, &child_complete);
            if (!inner || !child_complete) return nullptr;
            if (complete) *complete = true;
            return type_nullable(context, inner);
        }
        case AST_TYPE_POINTER: {
            bool child_complete = false;
            Type* pointee = resolve(expression->as.pointer.pointee, &child_complete);
            if (!pointee || !child_complete) return nullptr;
            if (complete) *complete = true;
            return type_pointer(context, pointee, false);
        }
        case AST_TYPE_REFERENCE: {
            bool child_complete = false;
            Type* referenced = resolve(expression->as.pointer.pointee, &child_complete);
            if (!referenced || !child_complete) return nullptr;
            if (complete) *complete = true;
            return type_reference(context, referenced, false);
        }
        case AST_TYPE_UNION: {
            const std::size_t count = expression->as.union_type.member_count;
            std::vector<Type*> members;
            members.reserve(count);
            for (std::size_t index = 0; index < count; ++index) {
                bool child_complete = false;
                Type* member = resolve(expression->as.union_type.members[index], &child_complete);
                if (!member || !child_complete) return nullptr;
                members.push_back(member);
            }
            if (complete) *complete = true;
            return type_union(context, members.data(), members.size(), nullptr, 0);
        }
        case AST_TYPE_FUNCTION: {
            const std::size_t count = expression->as.function.param_count;
            std::vector<Type*> parameters;
            parameters.reserve(count);
            for (std::size_t index = 0; index < count; ++index) {
                bool child_complete = false;
                Type* parameter = resolve(expression->as.function.param_types[index], &child_complete);
                if (!parameter || !child_complete) return nullptr;
                parameters.push_back(parameter);
            }
            bool return_complete = false;
            Type* result = resolve(expression->as.function.return_type, &return_complete);
            if (!result || !return_complete) return nullptr;
            if (complete) *complete = true;
            return type_function(context, parameters.data(), parameters.size(), result,
                                 expression->as.function.is_variadic);
        }
        case AST_TYPE_APPLIED:
            return nullptr;
        default:
            return nullptr;
    }
}


bool PackageCompilationSession::add_module(const char* path, ASTProgram* program,
                                           VJModule* loader_module) {
    if (!path || !program) {
        error_ = "Package discovery received an invalid module";
        return false;
    }
    if (module_index_.find(path) != module_index_.end()) return true;
    Module module;
    module.canonical_path = path;
    module.program = program;
    module.loader_module = loader_module;
    module.import_begin = imports_.size();
    module.declaration_begin = declarations_.size();
    modules_.push_back(std::move(module));
    export_records_by_module_.emplace_back();
    module_index_.emplace(modules_.back().canonical_path, modules_.size() - 1);
    if (!modules_.back().program) {
        error_ = "Package discovery lost the parsed module program";
        return false;
    }
    pending_paths_.push_back(path);
    return true;
}

void PackageCompilationSession::index_declarations(std::size_t module_index) {
    Module& module = modules_[module_index];
    module.declaration_begin = declarations_.size();
    // Build the exported-declaration identity set once. The previous nested
    // declaration-by-export scan made package discovery quadratic for modules
    // with many declarations and explicit exports, even though export
    // ownership is a stable pointer fact already present in the AST.
    std::unordered_set<const ASTDecl*> explicitly_exported;
    if (module.program->exports) {
        explicitly_exported.reserve(module.program->export_count);
        for (std::size_t export_index = 0;
             export_index < module.program->export_count; ++export_index) {
            const VJExportDecl* export_decl = module.program->exports[export_index];
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration) {
                explicitly_exported.insert(export_decl->as.decl.declaration);
            }
        }
    }
    for (std::size_t index = 0; index < module.program->decl_count; ++index) {
        ASTDecl* raw = module.program->declarations[index];
        bool exported = false;
        const ASTDecl* declaration = unwrap_export(raw, &exported);
        if (!exported && declaration) exported = explicitly_exported.contains(declaration);
        std::size_t length = 0;
        const char* name = declaration_name(declaration, &length);
        if (!name || length == 0) continue;
        declarations_.push_back(Declaration{
            declarations_.size(), module_index, module_index,
            const_cast<ASTDecl*>(declaration), std::string(name, length),
            declaration_signature(declaration), declaration->type,
            declaration->location.offset, exported});
        index_export_record(declarations_.size() - 1);
    }
    module.declaration_count = declarations_.size() - module.declaration_begin;
}

void PackageCompilationSession::index_export_record(std::size_t record_index) {
    if (record_index >= declarations_.size()) return;
    const Declaration& record = declarations_[record_index];
    if (!record.exported || record.name.empty() || record.module >= modules_.size()) return;
    export_index_[export_index_key(record.module, record.name.data(), record.name.size())]
        .push_back(record_index);
    if (record.module < export_records_by_module_.size()) {
        export_records_by_module_[record.module][record.name].push_back(record_index);
    }
}

bool PackageCompilationSession::admit_checked_provider(const char* canonical_path) {
    std::string root, entry_root;
    std::shared_ptr<const VjPackageManifest> manifest;
    int owner_status = -2;
    if (canonical_path) {
        // The loader/session owns the authenticated nearest-owner cache. Do
        // not maintain a second per-discovery cache here: it duplicates the
        // lookup, lock and manifest lifetime while allowing malformed status
        // policy to diverge from ordinary module resolution.
        owner_status = module_loader_nearest_manifest(
            loader_, canonical_path, root, manifest);
    }
    if (entry_manifest_status_ == -2) {
        entry_manifest_status_ = module_loader_nearest_manifest(
            loader_, entry_path_.c_str(), entry_manifest_root_, entry_manifest_);
    }
    const auto entry_status = entry_manifest_status_;
    entry_root = entry_manifest_root_;
    if (owner_status < 0 || entry_status < 0) return false;
    if (owner_status == 0 || root == entry_root) return true;
    if (!manifest) return false;
    if (manifest->checked_interface.empty()) return true;
    const auto prior = checked_provider_roots_.find(root);
    if (prior != checked_provider_roots_.end()) {
        if (prior->second && module_is_authenticated_executable_owner(
                module_loader_get_cached(loader_, canonical_path))) return true;
        error_ = "Declared checked provider rejected before execution: " + root;
        admission_failed_ = true;
        return false;
    }
    checked_provider_roots_.emplace(root, false);
    std::string interface_path, program_path;
    if (checked_provider_fingerprint_.empty() ||
        !vj_package_checked_paths(root, *manifest, interface_path, program_path) ||
        !module_semantic_pack_load_for_entry(loader_, semantic_type_context(), interface_path.c_str(),
            checked_provider_fingerprint_.c_str(), canonical_path, nullptr,
            root.c_str(), program_path.c_str()) ||
        !module_is_authenticated_executable_owner(module_loader_get_cached(loader_, canonical_path))) {
        error_ = "Declared checked provider rejected before execution: " + root;
        admission_failed_ = true;
        return false;
    }
    checked_provider_roots_[root] = true;
    if (startup_trace_event_) {
        unsigned char digest[crypto_hash_sha256_BYTES];
        crypto_hash_sha256(digest, reinterpret_cast<const unsigned char*>(root.data()), root.size());
        constexpr char hex[] = "0123456789abcdef";
        std::string phase = "cpp.package.checked-provider.admitted.";
        for (const auto byte : digest) { phase += hex[byte >> 4]; phase += hex[byte & 15]; }
        startup_trace_event_(startup_trace_context_, phase.c_str(), 0.0);
    }
    return true;
}

bool PackageCompilationSession::visit_imports(
    std::size_t module_index, ImportDiscoveryTraceSummary& trace_summary) {
    if (module_index >= modules_.size() || !modules_[module_index].program) {
        error_ = "Package discovery encountered an invalid module index";
        return false;
    }
    const std::string importer_path = modules_[module_index].canonical_path;
    ASTProgram* program = modules_[module_index].program;
    VJModuleLoader* resolver = discovery_loader_ ? discovery_loader_ : loader_;
    const bool profile_imports = startup_trace_event_ != nullptr;
    modules_[module_index].import_begin = imports_.size();
    modules_[module_index].import_count = 0;

    auto ensure_module = [&](const char* spelling, std::size_t spelling_length,
                             std::size_t* imported_index) -> bool {
        if (!spelling || spelling_length == 0 || !imported_index) return false;
        const auto lookup_started = profile_imports ? std::chrono::steady_clock::now()
                                                    : std::chrono::steady_clock::time_point{};
        std::string path(spelling, spelling_length);
        const auto cached_path = import_path_index_.find(import_path_key(importer_path, path));
        if (profile_imports) {
            trace_summary.path_lookup_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - lookup_started).count();
        }
        if (cached_path != import_path_index_.end()) {
            const auto cached_index_started = profile_imports
                ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
            const auto indexed = module_index_.find(cached_path->second);
            if (profile_imports) {
                trace_summary.module_index_ms += std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - cached_index_started).count();
            }
            if (indexed != module_index_.end() && indexed->second < modules_.size()) {
                *imported_index = indexed->second;
                return true;
            }
            // A stale mapping cannot admit a module. Keep the existing error
            // boundary by falling through to canonical resolution, which will
            // either rebuild the mapping or report the original failure.
        }
        char canonical[1024] = {};
        const auto resolve_started = profile_imports ? std::chrono::steady_clock::now()
                                                     : std::chrono::steady_clock::time_point{};
        std::chrono::steady_clock::time_point resolve_finished;
        bool canonical_resolved = false;
        {
            PackageTraceTimer resolve_timer(startup_trace_event_, startup_trace_context_,
                                            "cpp.package-discovery.resolve");
            canonical_resolved = resolver && module_loader_resolve_canonical_path(
                resolver, path.c_str(), importer_path.c_str(), canonical,
                sizeof(canonical));
            if (profile_imports) resolve_finished = std::chrono::steady_clock::now();
        }
        if (profile_imports) {
            trace_summary.canonical_resolve_ms += std::chrono::duration<double, std::milli>(
                resolve_finished - resolve_started).count();
        }
        if (!canonical_resolved) {
            error_ = "Package discovery could not resolve import: " + path;
            return false;
        }
        const auto module_index_started = profile_imports ? std::chrono::steady_clock::now()
                                                          : std::chrono::steady_clock::time_point{};
        const auto indexed = module_index_.find(canonical);
        if (profile_imports) {
            trace_summary.module_index_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - module_index_started).count();
        }
        *imported_index = indexed == module_index_.end() ? modules_.size() : indexed->second;
        if (*imported_index == modules_.size()) {
            if (!resolver) {
                error_ = "Package discovery has no module loader";
                return false;
            }
            const auto owner_started = profile_imports ? std::chrono::steady_clock::now()
                                                       : std::chrono::steady_clock::time_point{};
            std::chrono::steady_clock::time_point owner_finished;
            bool provider_admitted = false;
            {
                PackageTraceTimer owner_timer(startup_trace_event_, startup_trace_context_,
                                              "cpp.package-discovery.owner-admission");
                provider_admitted = admit_checked_provider(canonical);
                if (profile_imports) owner_finished = std::chrono::steady_clock::now();
            }
            if (profile_imports) {
                trace_summary.provider_admission_ms += std::chrono::duration<double, std::milli>(
                    owner_finished - owner_started).count();
            }
            if (!provider_admitted) return false;
            const bool previous_parse_only = resolver->parse_only;
            resolver->parse_only = true;
            const auto load_started = profile_imports ? std::chrono::steady_clock::now()
                                                      : std::chrono::steady_clock::time_point{};
            PackageTraceTimer load_timer(startup_trace_event_, startup_trace_context_,
                                         "cpp.package-discovery.load");
            // The exact spelling/importer pair was resolved and authenticated
            // immediately above. Reuse that loader-lifetime resolution-cache
            // entry during load instead of resolving the canonical path under
            // a different cache key; package identity remains canonical below.
            VJModule* imported = module_loader_load_resolved(resolver, canonical);
            resolver->parse_only = previous_parse_only;
            if (!imported || !imported->ast) {
                error_ = "Package discovery could not parse import: " + path;
                return false;
            }
            if (!add_module(canonical, imported->ast, imported)) return false;
            if (profile_imports) {
                trace_summary.module_load_publish_ms += std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - load_started).count();
            }
            *imported_index = modules_.size() - 1;
        }
        const auto edge_publish_started = profile_imports ? std::chrono::steady_clock::now()
                                                          : std::chrono::steady_clock::time_point{};
        import_path_index_[import_path_key(importer_path, path)] = canonical;
        if (profile_imports) {
            trace_summary.edge_publish_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - edge_publish_started).count();
        }
        return true;
    };

    const auto append_static_edge = [&](const char* spelling, std::size_t length) -> bool {
        if (!spelling || !length) return true;
        // Reserved providers already have an authenticated semantic/host owner.
        // Every application static edge, including re-exports, belongs to the
        // same package discovery and declaration-index transaction.
        const std::string_view path(spelling, length);
        if (path.starts_with("std.") || path.starts_with("intrinsic.")) return true;
        std::size_t imported_index = modules_.size();
        if (!ensure_module(spelling, length, &imported_index)) return false;
        const auto edge_started = profile_imports ? std::chrono::steady_clock::now()
                                                  : std::chrono::steady_clock::time_point{};
        imports_.push_back(ImportEdge{module_index, imported_index, std::string(path)});
        ++modules_[module_index].import_count;
        if (profile_imports) {
            trace_summary.edge_publish_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - edge_started).count();
        }
        return true;
    };

    // ASTProgram owns a canonical import index. Use it directly instead of
    // rescanning every declaration and re-running static-specifier dispatch
    // for each module. Re-export declarations remain in the declaration walk
    // below because they are not represented in ASTProgram::imports.
    if (program->import_count && !program->imports) {
        error_ = "Package discovery encountered missing import index";
        return false;
    }
    for (std::size_t index = 0; index < program->import_count; ++index) {
        const VJImportDecl* import = program->imports[index];
        if (!import) {
            error_ = "Package discovery encountered a null import";
            return false;
        }
        if (!append_static_edge(import->module_path, import->module_path_length)) return false;
    }
    for (std::size_t index = 0; index < program->decl_count; ++index) {
        const auto* declaration = program->declarations[index];
        if (!declaration) {
            error_ = "Package discovery encountered a null declaration";
            return false;
        }
        if (declaration->type != ASTDeclType::DECL_EXPORT) continue;
        std::size_t length = 0;
        const char* spelling = semantic_static_module_specifier(*declaration, length);
        if (!append_static_edge(spelling, length)) return false;
    }

    return true;
}

bool PackageCompilationSession::discover(const char* entry_path, ASTProgram* entry_program) {
    discovery_complete_ = false;
    PackageTraceTimer total_timer(startup_trace_event_, startup_trace_context_,
                                  "cpp.package-discovery.total");
    if (admission_failed_) {
        error_ = "Package discovery is unavailable after a failed admission; create a fresh package session";
        return false;
    }
    modules_.clear();
    checked_provider_roots_.clear();
    module_index_.clear();
    import_path_index_.clear();
    admitted_module_index_.clear();
    definition_owner_index_.clear();
    admission_active_ = false;
    admission_sealed_ = false;
    admission_failed_ = false;
    imports_.clear();
    declarations_.clear();
    // Semantic products belong to this package owner and are invalidated as a
    // transaction when discovery starts a new package generation.
    sealed_compilation_graph_.reset();
    if (typed_product_) typed_product_->reset();
    if (semantic_owner_) semantic_owner_->reset_products();
    export_index_.clear();
    export_records_by_module_.clear();
    pending_paths_.clear();
    error_.clear();
    entry_path_.clear();
    entry_manifest_root_.clear();
    entry_manifest_.reset();
    entry_manifest_status_ = -2;
    if (!loader_ || !entry_path || !entry_program) {
        error_ = "Package discovery received invalid entry state";
        return false;
    }
    // The entry AST already provides a lower bound for the graph indexes.
    // Reserve those slots before walking imports and declarations so source
    // cold startup does not repeatedly grow/hash the same vectors while the
    // package owner is still being assembled. These are capacity hints only;
    // dependency admission and ownership remain fully checked and dynamic.
    const std::size_t entry_declarations = entry_program->decl_count;
    // The entry AST also gives a checked lower bound for the number of graph
    // nodes: every direct import becomes a module candidate before transitive
    // discovery.  Use it to avoid repeated vector/hash growth on ordinary
    // service packages while keeping a small floor for import-light programs.
    const std::size_t module_capacity = std::max<std::size_t>(
        16, entry_program->import_count + 1);
    modules_.reserve(module_capacity);
    module_index_.reserve(module_capacity);
    export_records_by_module_.reserve(module_capacity);
    imports_.reserve(entry_declarations);
    declarations_.reserve(entry_declarations);
    import_path_index_.reserve(entry_declarations);
    export_index_.reserve(entry_declarations);
    // Discovery must use the product loader and its cache. An isolated loader
    // reparses the same graph and creates a second ownership universe, which
    // defeats the package owner contract.
    const bool previous_parse_only = loader_->parse_only;
    const bool previous_defer_bodies = loader_->defer_function_bodies;
    loader_->parse_only = true;
    // Discovery retains the source graph, but dependency owners are admitted
    // body-complete in the following phase. Do not publish declaration-only
    // owners that must later be reopened and materialized by a second pass.
    loader_->defer_function_bodies = false;
    auto restore_loader_policy = [&]() {
        loader_->parse_only = previous_parse_only;
        loader_->defer_function_bodies = previous_defer_bodies;
    };
    char canonical[1024] = {};
    if (!module_loader_resolve_canonical_path(loader_, entry_path, nullptr, canonical,
                                              sizeof(canonical))) {
        error_ = "Package discovery rejected the source entry identity";
        restore_loader_policy();
        return false;
    }
    entry_path_ = canonical;
    {
        PackageTraceTimer manifest_timer(startup_trace_event_, startup_trace_context_,
                                         "cpp.package-discovery.entry-manifest");
        entry_manifest_status_ = module_loader_nearest_manifest(
            loader_, entry_path_.c_str(), entry_manifest_root_, entry_manifest_);
    }
    if (entry_manifest_status_ < 0) {
        error_ = "Package discovery could not inspect the entry manifest";
        restore_loader_policy();
        return false;
    }
    if (!add_module(canonical, entry_program, nullptr)) {
        restore_loader_policy();
        return false;
    }

    PackageTraceTimer module_walk_timer(startup_trace_event_, startup_trace_context_,
                                        "cpp.package-discovery.module-walk");
    double import_walk_ms = 0.0;
    double declaration_walk_ms = 0.0;
    ImportDiscoveryTraceSummary import_trace_summary;
    for (std::size_t index = 0; index < modules_.size(); ++index) {
        if (!modules_[index].program) {
            error_ = "Package discovery encountered a null module program";
            restore_loader_policy();
            return false;
        }
        {
            const auto started = std::chrono::steady_clock::now();
            PackageTraceTimer imports_timer(startup_trace_event_, startup_trace_context_,
                                            "cpp.package-discovery.imports");
            if (!visit_imports(index, import_trace_summary)) {
                restore_loader_policy();
                return false;
            }
            import_walk_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count();
        }
        {
            const auto started = std::chrono::steady_clock::now();
            PackageTraceTimer declarations_timer(startup_trace_event_, startup_trace_context_,
                                                 "cpp.package-discovery.declarations");
            index_declarations(index);
            declaration_walk_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count();
        }
    }
    if (startup_trace_event_) {
        startup_trace_event_(startup_trace_context_, "cpp.package-discovery.imports.total",
                             import_walk_ms);
        startup_trace_event_(startup_trace_context_, "cpp.package-discovery.declarations.total",
                             declaration_walk_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.path-lookup.total",
                             import_trace_summary.path_lookup_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.canonical-resolve.total",
                             import_trace_summary.canonical_resolve_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.module-index.total",
                             import_trace_summary.module_index_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.provider-admission.total",
                             import_trace_summary.provider_admission_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.module-load-publish.total",
                             import_trace_summary.module_load_publish_ms);
        startup_trace_event_(startup_trace_context_,
                             "cpp.package-discovery.imports.edge-publish.total",
                             import_trace_summary.edge_publish_ms);
    }
    {
        PackageTraceTimer reexports_timer(startup_trace_event_, startup_trace_context_,
                                          "cpp.package-discovery.reexports");
        if (!index_reexports()) {
            restore_loader_policy();
            return false;
        }
    }
    pending_paths_.clear();
    restore_loader_policy();
    discovery_complete_ = true;
    return true;
}

bool PackageCompilationSession::index_reexports() {
    // Re-export resolution is part of package-interface construction. Keep a
    // per-module export list and a per-module name set so each fixed point
    // iteration only visits declarations that can actually be re-exported.
    // Scanning declarations_ for every edge/name made this phase quadratic in
    // the number of modules and cubic for chains of export-all edges. Go's
    // export data and Rust's crate metadata use the same immutable name-table
    // boundary: once a declaration is published, lookups do not rescan the
    // complete source graph.
    std::vector<std::vector<std::size_t>> exported_records(modules_.size());
    std::vector<std::unordered_map<std::string, std::size_t>> exported_by_name(modules_.size());
    std::vector<std::unordered_set<std::string>> exported_names(modules_.size());
    for (std::size_t index = 0; index < declarations_.size(); ++index) {
        const Declaration& declaration = declarations_[index];
        if (!declaration.exported || declaration.module >= exported_records.size()) continue;
        exported_records[declaration.module].push_back(index);
        exported_names[declaration.module].insert(declaration.name);
        exported_by_name[declaration.module].emplace(declaration.name, index);
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t module_index = 0; module_index < modules_.size(); ++module_index) {
            const Module& module = modules_[module_index];
            if (!module.program) continue;
            if (!module.program->exports && module.program->export_count != 0) {
                error_ = "Package re-export table is missing";
                return false;
            }
            for (std::size_t export_index = 0; export_index < module.program->export_count;
                 ++export_index) {
                const VJExportDecl* export_decl = module.program->exports[export_index];
                if (!export_decl) continue;
                const char* source_path = nullptr;
                std::size_t source_length = 0;
                if (export_decl->kind == EXPORT_NAMED) {
                    source_path = export_decl->as.named.from_module;
                    source_length = export_decl->as.named.from_module_length;
                } else if (export_decl->kind == EXPORT_ALL) {
                    source_path = export_decl->as.reexport.from_module;
                    source_length = export_decl->as.reexport.from_module_length;
                } else {
                    continue;
                }
                if (!source_path || source_length == 0) continue;
                char canonical[1024] = {};
                VJModuleLoader* resolver = discovery_loader_ ? discovery_loader_ : loader_;
                if (!module_loader_resolve_canonical_path(
                        resolver, std::string(source_path, source_length).c_str(),
                        module.canonical_path.c_str(), canonical, sizeof(canonical))) {
                    error_ = "Package re-export could not resolve source module";
                    return false;
                }
                import_path_index_[import_path_key(
                    module.canonical_path,
                    std::string_view(source_path, source_length))] = canonical;
                const auto source_entry = module_index_.find(canonical);
                const std::size_t source_module =
                    source_entry == module_index_.end() ? modules_.size() : source_entry->second;
                if (source_module == modules_.size()) {
                    const std::string_view spelling(source_path,source_length);
                    if (spelling.starts_with("std.") || spelling.starts_with("intrinsic.")) continue;
                    error_="Package re-export source is outside its discovered static graph";
                    return false;
                }

                if (export_decl->kind == EXPORT_NAMED) {
                    for (std::size_t spec_index = 0;
                         spec_index < export_decl->as.named.specifier_count; ++spec_index) {
                        const VJExportSpecifier& spec = export_decl->as.named.specifiers[spec_index];
                        const char* public_name = spec.alias ? spec.alias : spec.name;
                        const std::size_t public_length = spec.alias ? spec.alias_length : spec.name_length;
                        const Declaration* source = nullptr;
                        if (source_module < exported_by_name.size() && spec.name) {
                            const auto found = exported_by_name[source_module].find(
                                std::string(spec.name, spec.name_length));
                            if (found != exported_by_name[source_module].end() &&
                                found->second < declarations_.size()) {
                                source = &declarations_[found->second];
                            }
                        }
                        if (!source || !public_name || public_length == 0) continue;
                        const std::string public_name_string(public_name, public_length);
                        if (exported_names[module_index].insert(public_name_string).second) {
                            declarations_.push_back(Declaration{
                                source->id, module_index, source->origin_module,
                                source->declaration, public_name_string,
                                source->signature_key, source->kind, source->source_offset, true});
                            exported_records[module_index].push_back(declarations_.size() - 1);
                            exported_by_name[module_index].emplace(
                                public_name_string, declarations_.size() - 1);
                            index_export_record(declarations_.size() - 1);
                            changed = true;
                        }
                    }
                } else {
                    if (source_module >= exported_records.size()) continue;
                    for (const std::size_t source_record : exported_records[source_module]) {
                        if (source_record >= declarations_.size()) continue;
                        const Declaration* source = &declarations_[source_record];
                        if (source->name == "default") continue;
                        const std::string source_name = source->name;
                        if (exported_names[module_index].insert(source_name).second) {
                            declarations_.push_back(Declaration{
                                source->id, module_index, source->origin_module,
                                source->declaration, source_name, source->signature_key,
                                source->kind, source->source_offset, true});
                            exported_records[module_index].push_back(declarations_.size() - 1);
                            exported_by_name[module_index].emplace(
                                source_name, declarations_.size() - 1);
                            index_export_record(declarations_.size() - 1);
                            changed = true;
                        }
                    }
                }
            }
        }
    }
    return true;
}

} // namespace vj
