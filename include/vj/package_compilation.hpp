#pragma once

#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"
#include "vj/read_only_declarations.hpp"
#include "vj/type.hpp"

#include <cstddef>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct VjPackageManifest;

namespace vj {

namespace semantic { class CheckedCompilationGraph; }

using PackageStartupTraceEventFn = void (*)(void* context, const char* phase,
                                            double duration_ms);

/**
 * Immutable checked closure with explicit source-package membership.
 *
 * The package session is the only mutable builder.  Once sealed, consumers
 * receive owner records through const access and cannot reopen module AST
 * semantics or publish a second semantic owner.
 */
class PackageTypedProduct final {
public:
    struct ModuleProduct final {
        std::string canonical_path;
        const VJModule* owner = nullptr;
        const SemanticAnalyzer* analyzer = nullptr;
        bool external = false;
        std::size_t package_index = std::numeric_limits<std::size_t>::max();
        // Own source, admitted manifest and transitive outgoing checked edges.
        // Independent of the incoming application closure and its entry point.
        std::string checked_context_identity{};
    };

    struct DeclarationProduct final {
        const ASTDecl* declaration = nullptr;
        const ASTDecl* enclosing = nullptr;
        std::size_t module_index = 0;
        std::size_t package_index = 0;
        std::array<std::uint8_t, 32> identity{};
        const Symbol* canonical_binding = nullptr;
    };

    struct PackageProduct final {
        std::string canonical_location;
        std::string name;
        std::string version;
        std::shared_ptr<const VjPackageManifest> manifest;
        std::vector<std::size_t> modules;
        std::vector<std::size_t> declarations;
        // Canonical inventory, not executable dependency initialization order.
        std::vector<std::size_t> global_declarations;
        // Stable physical package namespace. Module contexts carry contents.
        std::array<std::uint8_t, 32> identity{};
        std::string identity_hex;
    };

    PackageTypedProduct() = default;
    PackageTypedProduct(const PackageTypedProduct&) = delete;
    PackageTypedProduct& operator=(const PackageTypedProduct&) = delete;

    void reset() noexcept {
        modules_.clear();
        packages_.clear();
        declarations_.clear();
        declaration_index_.clear();
        index_.clear();
        identity_.fill(0);
        identity_hex_.clear();
        sealed_ = false;
        error_.clear();
    }

    [[nodiscard]] bool publish_module(std::string_view canonical_path,
                                      VJModule* owner) {
        if (sealed_) {
            error_ = "typed package product is already sealed";
            return false;
        }
        if (canonical_path.empty() || !owner ||
            !module_is_body_complete_owner(owner) || !owner->semantic_analyzer) {
            error_ = "typed package product requires a body-complete semantic owner";
            return false;
        }
        const std::string key(canonical_path);
        const auto found = index_.find(key);
        if (found != index_.end()) {
            if (modules_[found->second].owner == owner) return true;
            error_ = "typed package product has duplicate module identity";
            return false;
        }
        index_.emplace(key, modules_.size());
        modules_.push_back(ModuleProduct{key, owner, owner->semantic_analyzer, false});
        return true;
    }

    [[nodiscard]] bool publish_external_module(std::string_view canonical_path,
                                               VJModule* owner) {
        if (sealed_) {
            error_ = "typed package product is already sealed";
            return false;
        }
        if (canonical_path.empty() || !module_is_authenticated_executable_owner(owner)) {
            error_ = "typed package product requires an authenticated external owner";
            return false;
        }
        const std::string key(canonical_path);
        const auto found = index_.find(key);
        if (found != index_.end()) {
            if (modules_[found->second].owner == owner) return true;
            error_ = "typed package product has duplicate module identity";
            return false;
        }
        index_.emplace(key, modules_.size());
        modules_.push_back(ModuleProduct{key, owner, nullptr, true});
        return true;
    }

    [[nodiscard]] bool seal(VJModuleLoader* loader, std::string_view entry_path) {
        if (sealed_) return true;
        if (modules_.empty()) {
            error_ = "typed package product has no modules";
            return false;
        }
        for (const auto& module : modules_) {
            if (!module.owner || (module.external
                    ? !module_is_authenticated_executable_owner(module.owner)
                    : (!module.analyzer ||
                       !module_is_body_complete_owner(module.owner) ||
                       module.owner->semantic_analyzer != module.analyzer))) {
                error_ = "typed package product contains an incomplete owner";
                return false;
            }
            if (!module.external && (!module.owner->source ||
                module.owner->source[module.owner->source_length] != '\0' ||
                std::memchr(module.owner->source,'\0',module.owner->source_length) ||
                (!module.owner->source_length && (module.owner->ast->decl_count || module.owner->ast->stmt_count)))) {
                error_ = "typed package declaration construction requires a complete retained source snapshot";
                return false;
            }
            if (!module.external && !validate_body_summaries(module.analyzer)) return false;
        }
        if (!compute_identity(loader, entry_path)) return false;
        sealed_ = true;
        return true;
    }

    [[nodiscard]] bool sealed() const noexcept { return sealed_; }
    [[nodiscard]] std::span<const ModuleProduct> modules() const noexcept { return modules_; }
    [[nodiscard]] std::span<const PackageProduct> packages() const noexcept { return packages_; }
    [[nodiscard]] std::span<const DeclarationProduct> declarations() const noexcept { return declarations_; }
    [[nodiscard]] const DeclarationProduct* declaration(const ASTDecl* source) const noexcept {
        if (!sealed_) return nullptr;
        const auto found = declaration_index_.find(source);
        return found == declaration_index_.end() ? nullptr : &declarations_[found->second];
    }
    [[nodiscard]] const std::array<std::uint8_t, 32>& identity() const noexcept {
        return identity_;
    }
    [[nodiscard]] std::string_view identity_hex() const noexcept { return identity_hex_; }
    [[nodiscard]] const char* error() const noexcept {
        return error_.empty() ? nullptr : error_.c_str();
    }

private:
    [[nodiscard]] bool validate_body_summaries(const SemanticAnalyzer* analyzer);
    [[nodiscard]] bool compute_identity(VJModuleLoader* loader, std::string_view entry_path);

    std::vector<ModuleProduct> modules_;
    std::vector<PackageProduct> packages_;
    std::vector<DeclarationProduct> declarations_;
    std::unordered_map<const ASTDecl*, std::size_t> declaration_index_;
    std::unordered_map<std::string, std::size_t> index_;
    std::array<std::uint8_t, 32> identity_{};
    std::string identity_hex_;
    std::string error_;
    bool sealed_ = false;
};

/**
 * The semantic identity and published interface of one source package.
 * ASTs and module cache entries remain loader-owned; this object owns the
 * package-wide TypeContext and published semantic products.
 */
class PackageSemanticOwner final {
public:
    explicit PackageSemanticOwner(TypeContext* type_context) noexcept;
    ~PackageSemanticOwner();

    PackageSemanticOwner(const PackageSemanticOwner&) = delete;
    PackageSemanticOwner& operator=(const PackageSemanticOwner&) = delete;

    void attach_root(const SemanticAnalyzer* owner) noexcept;
    void register_dependency(const SemanticAnalyzer* owner) noexcept;
    void reset_products() noexcept;
    [[nodiscard]] bool compiler_hosts_published() const noexcept {
        return compiler_hosts_published_;
    }
    void mark_compiler_hosts_published() noexcept { compiler_hosts_published_ = true; }
    [[nodiscard]] TypeContext* type_context() const noexcept { return type_context_; }
    [[nodiscard]] const semantic::ReadOnlyDeclarations* prelude() const noexcept {
        return prelude_.get();
    }
    [[nodiscard]] Type* cached_imported_function_type(
        const ASTFuncDecl* declaration) const noexcept;
    void cache_imported_function_type(const ASTFuncDecl* declaration, Type* type) noexcept;

private:
    TypeContext* type_context_ = nullptr;
    std::unique_ptr<semantic::ReadOnlyDeclarations> prelude_;
    std::unordered_map<const ASTFuncDecl*, Type*> imported_function_types_;
    bool compiler_hosts_published_ = false;
};

/**
 * Source-package graph discovered before semantic checking.
 *
 * The session owns only graph/index metadata. AST and module storage remain
 * owned by the compilation loader until the checked package replaces them.
 * No semantic result may be inferred from this index.
 */
class PackageCompilationSession final {
public:
    struct Module {
        std::string canonical_path;
        ASTProgram* program = nullptr;
        VJModule* loader_module = nullptr;
        std::size_t import_begin = 0;
        std::size_t import_count = 0;
        std::size_t declaration_begin = 0;
        std::size_t declaration_count = 0;
    };

    struct ImportEdge {
        std::size_t importer = 0;
        std::size_t imported = 0;
        std::string spelling;
    };

    struct Declaration {
        // Stable within one package session. Re-export records retain the
        // origin declaration id instead of creating a second semantic owner.
        std::size_t id = 0;
        std::size_t module = 0;
        std::size_t origin_module = 0;
        ASTDecl* declaration = nullptr;
        std::string name;
        std::string signature_key;
        ASTDeclType kind = ASTDeclType::DECL_VARIABLE;
        std::size_t source_offset = 0;
        bool exported = false;
    };

    explicit PackageCompilationSession(VJModuleLoader* loader,
                                       TypeContext* type_context = nullptr) noexcept;
    ~PackageCompilationSession();

    PackageCompilationSession(const PackageCompilationSession&) = delete;
    PackageCompilationSession& operator=(const PackageCompilationSession&) = delete;

    /** Attach the product startup trace for phase attribution during diagnostics. */
    void set_startup_trace(PackageStartupTraceEventFn callback, void* context) noexcept {
        startup_trace_event_ = callback;
        startup_trace_context_ = context;
    }
    void set_checked_provider_fingerprint(std::string_view fingerprint) {
        checked_provider_fingerprint_.assign(fingerprint);
    }

    /** Emit one package-owned startup phase from the loader's semantic owner. */
    void trace_phase(const char* phase, double duration_ms) const noexcept {
        if (startup_trace_event_ && phase)
            startup_trace_event_(startup_trace_context_, phase, duration_ms);
    }

    /** Discover and index the complete reachable source graph exactly once. */
    bool discover(const char* entry_path, ASTProgram* entry_program);

    /**
     * Attach the root analyzer's immutable prelude to this package. Dependency
     * analyzers read builtin names through this view instead of rebuilding the
     * complete builtin catalogue for every module.
     */
    void attach_prelude(const SemanticAnalyzer* owner) noexcept;
    /** Register a dependency analyzer whose immutable host contracts are now published. */
    void register_prelude_owner(const SemanticAnalyzer* owner) noexcept;
    [[nodiscard]] const semantic::ReadOnlyDeclarations* prelude_view() const noexcept {
        return semantic_owner_ ? semantic_owner_->prelude() : nullptr;
    }
    [[nodiscard]] TypeContext* semantic_type_context() const noexcept {
        return semantic_owner_ ? semantic_owner_->type_context() : nullptr;
    }
    [[nodiscard]] PackageSemanticOwner* semantic_owner() const noexcept {
        return semantic_owner_.get();
    }
    /** Return the sealed typed product owned by this package, if published. */
    [[nodiscard]] const PackageTypedProduct* typed_product() const noexcept {
        return typed_product_.get();
    }
    [[nodiscard]] const std::shared_ptr<const semantic::CheckedCompilationGraph>&
    sealed_compilation_graph() const noexcept { return sealed_compilation_graph_; }

    /** Admit all retained application dependencies with complete bodies. */
    bool admit_dependencies();
    /** Publish the checked entry owner into the package typed product. */
    bool publish_typed_entry(std::string_view canonical_path, VJModule* owner) {
        if (typed_product_ && typed_product_->publish_module(canonical_path, owner)) return true;
        error_ = typed_product_->error() ? typed_product_->error()
                                         : "typed package entry publication failed";
        return false;
    }
    /** Seal the package typed product after the entry owner is published. */
    bool seal_typed_product();

    [[nodiscard]] const std::vector<Module>& modules() const noexcept { return modules_; }
    [[nodiscard]] const std::vector<ImportEdge>& imports() const noexcept { return imports_; }
    [[nodiscard]] const std::vector<Declaration>& declarations() const noexcept {
        return declarations_;
    }
    /** Return the already-discovered owner for an import edge, or nullptr. */
    [[nodiscard]] VJModule* lookup_module(const char* spelling, const char* from_path) const;
    /** Return the loader-owned parsed module for a canonical package path. */
    [[nodiscard]] VJModule* lookup_loader_module(std::string_view canonical_path) const noexcept;
    /** Admit and cache one discovered application module owner. */
    [[nodiscard]] VJModule* admit_module(std::string_view canonical_path);
    /** Return the authenticated definition owner published by this package. */
    [[nodiscard]] VJModule* definition_owner(std::string_view canonical_path) const noexcept;
    /** Identify the root source analyzer for package-wide owner admission. */
    [[nodiscard]] bool is_entry_path(const char* path) const noexcept;
    [[nodiscard]] bool owns_completed_discovery(const VJModuleLoader* loader,
                                                const ASTProgram* entry) const noexcept {
        return discovery_complete_ && loader_ == loader && entry &&
            !modules_.empty() && modules_.front().program == entry;
    }
    /** Rebind semantic edges and imported symbols after interface hydration. */
    void rebind_definition_owners(SemanticAnalyzer* root) noexcept;
    /** Return the canonical package path for a discovered module. */
    [[nodiscard]] const char* lookup_module_path(const char* spelling,
                                                 const char* from_path) const noexcept;
    /** Return an indexed exported declaration without touching semantic owners. */
    [[nodiscard]] const Declaration* lookup_export(const char* spelling,
                                                    const char* from_path,
                                                    const char* name,
                                                    std::size_t name_length) const;
    /** Look up an export after the caller has already resolved its canonical module path. */
    [[nodiscard]] const Declaration* lookup_export_canonical(
        std::string_view canonical_path, const char* name, std::size_t name_length) const;
    /** Return all indexed records for an exported name in declaration order. */
    [[nodiscard]] const std::vector<std::size_t>* lookup_export_records(
        const char* spelling, const char* from_path, const char* name,
        std::size_t name_length) const;
    [[nodiscard]] const char* origin_path(const Declaration* declaration) const noexcept;
    /** Return a stable package identity for a declaration interface record. */
    [[nodiscard]] std::string declaration_identity(const Declaration& declaration) const;
    /**
     * Resolve a closed structural type shape in the caller's TypeContext.
     * Named identities return nullptr until the package declaration resolver
     * authenticates their module/declaration target.
     */
    [[nodiscard]] Type* resolve_type_shape(TypeContext* context,
                                           const ASTTypeExpr* expression,
                                           bool* complete) const;
    /** Return a concrete imported function signature already built in this package type space. */
    [[nodiscard]] Type* cached_imported_function_type(const ASTFuncDecl* declaration) const noexcept;
    /** Publish one concrete imported function signature for all package analyzers. */
    void cache_imported_function_type(const ASTFuncDecl* declaration, Type* type) noexcept;
    [[nodiscard]] const char* error() const noexcept { return error_.empty() ? nullptr : error_.c_str(); }

private:
    VJModuleLoader* loader_;
    Arena* discovery_arena_ = nullptr;
    VJModuleLoader* discovery_loader_ = nullptr;
    std::string entry_path_;
    // The entry manifest is stable for the lifetime of one discovery
    // transaction. Its owner lookup is served by the loader's shared
    // resolution session; this package owner keeps only the admitted entry
    // witness needed for dependency checks.
    std::string entry_manifest_root_;
    std::shared_ptr<const VjPackageManifest> entry_manifest_;
    int entry_manifest_status_ = -2;
    std::string checked_provider_fingerprint_;
    std::unordered_map<std::string, bool> checked_provider_roots_;
    std::vector<Module> modules_;
    std::unordered_map<std::string, std::size_t> module_index_;
    std::unordered_map<std::string, std::string> import_path_index_;
    std::unordered_map<std::string, VJModule*> admitted_module_index_;
    struct CanonicalPathHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view path) const noexcept {
            return std::hash<std::string_view>{}(path);
        }
    };
    std::unordered_map<std::string,VJModule*,CanonicalPathHash,std::equal_to<>> definition_owner_index_;
    std::vector<ImportEdge> imports_;
    std::vector<Declaration> declarations_;
    // Values are declaration-vector positions, not Declaration::id. A
    // re-export has the source declaration identity but remains a distinct
    // public binding record, so both positions must be retained.
    std::unordered_map<std::string, std::vector<std::size_t>> export_index_;
    std::unique_ptr<PackageSemanticOwner> semantic_owner_;
    std::unique_ptr<PackageTypedProduct> typed_product_;
    std::shared_ptr<const semantic::CheckedCompilationGraph> sealed_compilation_graph_;
    PackageStartupTraceEventFn startup_trace_event_ = nullptr;
    void* startup_trace_context_ = nullptr;
    std::vector<std::string> pending_paths_;
    std::string error_;
    // Direct module-local export table used by semantic import binding. The
    // legacy composite-key index remains available for ordered diagnostics;
    // this table avoids rebuilding a binary module/name key for every lookup.
    std::vector<std::unordered_map<std::string, std::vector<std::size_t>>>
        export_records_by_module_;
    bool discovery_complete_ = false;
    bool admission_active_ = false;
    bool admission_sealed_ = false;
    // A failed semantic admission may have mutated loader-owned AST and
    // analyzer state. The session cannot safely retry that ownership universe;
    // callers must create a fresh package session instead.
    bool admission_failed_ = false;

    struct ImportDiscoveryTraceSummary final {
        double path_lookup_ms = 0.0;
        double canonical_resolve_ms = 0.0;
        double module_index_ms = 0.0;
        double provider_admission_ms = 0.0;
        double module_load_publish_ms = 0.0;
        double edge_publish_ms = 0.0;
    };

    bool add_module(const char* path, ASTProgram* program, VJModule* loader_module);
    bool visit_imports(std::size_t module_index, ImportDiscoveryTraceSummary& trace_summary);
    bool admit_checked_provider(const char* canonical_path);
    void index_declarations(std::size_t module_index);
    void index_export_record(std::size_t record_index);
    bool index_reexports();
};

} // namespace vj
