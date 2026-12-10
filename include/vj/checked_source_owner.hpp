#pragma once

#include "vj/checked_compilation_graph.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/type.hpp"
#include <memory>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vj::semantic {

// A complete source generation. References pin this owner, not a borrowed
// analyzer whose arena can disappear independently.
class CheckedSourceOwner final {
    std::string source_;
    std::string path_;
    std::shared_ptr<const ReadOnlyDeclarations> accepted_;
    Arena* arena_ = nullptr;
    TypeContext types_{};
    TypeContext* owned_types_ = &types_;
    char* adopted_source_ = nullptr;
    void (*release_source_)(char*) noexcept = nullptr;
    bool types_initialized_ = false;
    SemanticAnalyzer* analyzer_ = nullptr;
    std::optional<CheckedCompilationGraph> graph_;
    std::vector<const Symbol*> globals_;

    CheckedSourceOwner(std::string source, std::string path)
        : source_(std::move(source)), path_(std::move(path)) {}

public:
    CheckedSourceOwner(const CheckedSourceOwner&) = delete;
    CheckedSourceOwner& operator=(const CheckedSourceOwner&) = delete;
    ~CheckedSourceOwner() {
        // The graph borrows analyzers; imported arenas belong to the loader.
        graph_.reset();
        if (analyzer_) semantic_analyzer_destroy(analyzer_);
        if (types_initialized_) type_context_destroy(owned_types_);
        if (arena_) arena_destroy(arena_);
        if (adopted_source_) release_source_(adopted_source_);
    }

    // Takes one already checked generation without reparsing or copying AST spans.
    // Source must be NUL-terminated and owned by the supplied allocation deleter.
    // Failure leaves all three caller-owned handles unchanged.
    [[nodiscard]] static std::shared_ptr<const CheckedSourceOwner> adopt_checked(
        SemanticAnalyzer*& analyzer, Arena*& arena, char*& source,
        void (*release_source)(char*) noexcept, std::string& error) {
        error.clear();
        if (!analyzer || !arena || !source || !release_source || !analyzer->source_path ||
            !*analyzer->source_path || !analyzer->owns_module_loader || analyzer->arena != arena || !analyzer->type_ctx ||
            analyzer->type_ctx->arena != arena || !analyzer->symbol_table ||
            analyzer->symbol_table->accepted_declarations) {
            error = "checked generation transfer requires one complete standalone owner"; return {};
        }
        // The transferred type context must retire before its own arena storage.
        bool types_owned = false;
        const auto address = reinterpret_cast<std::uintptr_t>(analyzer->type_ctx);
        for (auto* block = arena->current; block; block = block->next) {
            const auto begin = reinterpret_cast<std::uintptr_t>(block->memory);
            if (address >= begin && address - begin <= block->used &&
                sizeof(TypeContext) <= block->used - (address - begin)) { types_owned = true; break; }
        }
        if (!types_owned) { error = "transferred type context must belong to the transferred arena"; return {}; }
        auto graph = CheckedCompilationGraph::admit(*analyzer, error);
        if (!graph) return {};
        auto owner = std::shared_ptr<CheckedSourceOwner>(new CheckedSourceOwner({}, analyzer->source_path));
        hashtable_foreach(analyzer->symbol_table->global_scope->symbols,
            [](const char*, void* value, void* context) {
                const auto* symbol = static_cast<const Symbol*>(value);
                if (symbol && !(symbol->flags & SYMBOL_FLAG_BUILTIN))
                    static_cast<CheckedSourceOwner*>(context)->globals_.push_back(symbol);
            }, owner.get());
        owner->graph_ = std::move(graph);
        owner->analyzer_ = analyzer;
        owner->arena_ = arena;
        owner->owned_types_ = analyzer->type_ctx;
        owner->types_initialized_ = true;
        owner->adopted_source_ = source;
        owner->release_source_ = release_source;
        analyzer->source_path = owner->path_.c_str();
        analyzer = nullptr; arena = nullptr; source = nullptr;
        return owner;
    }

    [[nodiscard]] static std::shared_ptr<const CheckedSourceOwner> check(
        std::string source, std::string path, std::string& error,
        std::shared_ptr<const ReadOnlyDeclarations> accepted = {},
        std::string project_root = {}) {
        error.clear();
        if (path.empty() || source.find('\0') != std::string::npos ||
            path.find('\0') != std::string::npos) {
            error = "checked source requires an identity and complete text without embedded NUL";
            return {};
        }
        auto owner = std::shared_ptr<CheckedSourceOwner>(
            new CheckedSourceOwner(std::move(source), std::move(path)));
        owner->accepted_ = std::move(accepted);
        owner->arena_ = arena_create(16 * 1024);
        if (!owner->arena_ || !type_context_init(&owner->types_, owner->arena_)) {
            error = "checked source type ownership initialization failed";
            return {};
        }
        owner->types_initialized_ = true;
        auto parser = parser::ParserSessionGuard::create(owner->source_.c_str(), owner->arena_);
        if (!parser) {
            error = "checked source parser initialization failed";
            return {};
        }
        parser->set_suppress_diagnostics(true);
        ASTProgram* program = parser->parse_program();
        if (!program || parser->has_errors()) {
            error = parser->error_message() ? parser->error_message() : "source parsing failed";
            return {};
        }
        parser.reset();
        SemanticConfig config = semantic_config_default();
        config.defer_function_bodies = false;
        owner->analyzer_ = semantic_analyzer_create(&config, &owner->types_, owner->arena_);
        if (!owner->analyzer_) {
            error = "checked source analyzer initialization failed";
            return {};
        }
        owner->analyzer_->source_path = owner->path_.c_str();
        owner->analyzer_->symbol_table->accepted_declarations = owner->accepted_.get();
        if (!project_root.empty()) {
            auto* loader = static_cast<VJModuleLoader*>(owner->analyzer_->module_loader);
            auto* root = static_cast<char*>(arena_alloc(owner->arena_, project_root.size() + 1));
            if (!loader || !root) {
                error = "checked source project root initialization failed";
                return {};
            }
            std::memcpy(root, project_root.c_str(), project_root.size() + 1);
            loader->config.project_root = root;
        }
        if (owner->accepted_) {
            auto* loader = static_cast<VJModuleLoader*>(owner->analyzer_->module_loader);
            for (const auto* module : owner->accepted_->checked_modules()) {
                if (!loader || !module_cache_borrow_checked(loader->cache, module)) {
                    error = "accepted module snapshot has an incomplete or conflicting canonical owner";
                    return {};
                }
            }
        }
        if (!semantic_register_builtins(owner->analyzer_)) {
            error = "source builtin environment initialization failed"; return {};
        }
        // Standalone checked text can have a virtual path without a workspace.
        // semantic_analyze initializes source context and diagnoses imports.
        if (!semantic_analyze(owner->analyzer_, program)) {
            const auto* diagnostic = semantic_first_error(owner->analyzer_);
            error = diagnostic && diagnostic->message ? diagnostic->message : "source checking failed";
            if (!project_root.empty()) {
                if (diagnostic && diagnostic->file_path) {
                error += " at ";
                error += diagnostic->file_path;
                error += ":";
                error += std::to_string(diagnostic->line);
                error += ":";
                error += std::to_string(diagnostic->column);
                }
                auto* loader = static_cast<VJModuleLoader*>(owner->analyzer_->module_loader);
                const auto append_unresolved_import = [&](const ASTProgram* imported_program,
                    const char* importer_path) {
                    if (!imported_program || !importer_path) return false;
                    for (std::size_t index = 0; index < imported_program->import_count; ++index) {
                        const auto* import = imported_program->imports[index];
                        if (!import || !import->module_path) continue;
                        char resolved[1024]{};
                        if (module_loader_resolve_canonical_path(loader, import->module_path,
                                importer_path, resolved, sizeof(resolved))) continue;
                        error += "; unresolved import \"";
                        error += import->module_path;
                        error += "\" from ";
                        error += importer_path;
                        return true;
                    }
                    return false;
                };
                bool unresolved = append_unresolved_import(program, owner->path_.c_str());
                if (!unresolved && loader && loader->cache) {
                    for (std::size_t index = 0; index < loader->cache->module_count; ++index) {
                        const auto* module = loader->cache->module_list[index];
                        if (module && append_unresolved_import(module->ast,
                                module->resolved_path)) {
                            unresolved = true;
                            break;
                        }
                    }
                }
                error += " (project root ";
                error += project_root;
                error += unresolved ? ")" : "; no cached import failed direct resolution)";
            }
            return {};
        }
        owner->graph_ = CheckedCompilationGraph::admit(*owner->analyzer_, error, owner->accepted_.get());
        if (!owner->graph_) return {};
        const auto* scope = owner->analyzer_->symbol_table->global_scope;
        hashtable_foreach(scope->symbols, [](const char*, void* value, void* context) {
            const auto* symbol = static_cast<const Symbol*>(value);
            if (symbol && !(symbol->flags & SYMBOL_FLAG_BUILTIN))
                static_cast<CheckedSourceOwner*>(context)->globals_.push_back(symbol);
        }, owner.get());
        return owner;
    }

    [[nodiscard]] const DeclarationSessionIdentity* accepted_session_identity() const noexcept {
        return accepted_ ? accepted_->session_identity() : nullptr;
    }
    [[nodiscard]] std::span<const Symbol* const> globals() const noexcept { return globals_; }
    [[nodiscard]] std::string_view source() const noexcept { return adopted_source_ ? std::string_view(adopted_source_) : std::string_view(source_); }
    [[nodiscard]] std::string_view path() const noexcept { return path_; }
    [[nodiscard]] const CheckedCompilationGraph& graph() const noexcept { return *graph_; }
};

} // namespace vj::semantic
