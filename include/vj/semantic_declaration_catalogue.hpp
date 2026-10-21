#pragma once

#include "vj/ast.hpp"
#include "vj/symbol_table.hpp"
#include <unordered_map>
#include <vector>

struct GenericContext;

namespace vj::semantic {
class CompilerHostDeclarationPublisher;

// All pointers are borrowed from one admitted source and its symbol table.
class SemanticDeclarationCatalogue {
public:
    SemanticDeclarationCatalogue()=default;
    SemanticDeclarationCatalogue(const SemanticDeclarationCatalogue&)=delete;
    SemanticDeclarationCatalogue& operator=(const SemanticDeclarationCatalogue&)=delete;
    SemanticDeclarationCatalogue(SemanticDeclarationCatalogue&&)=delete;
    SemanticDeclarationCatalogue& operator=(SemanticDeclarationCatalogue&&)=delete;
    struct CompilerHostBinding {
        const Symbol* symbol;
        const Type* signature;
        const char* source_owner;
        const VJModule* definition_owner;
        const VJModule* module;
        const Scope* scope;
        std::uint32_t identity, effects, flags, visibility, overload_index;
    };
    const std::unordered_map<std::uint32_t, CompilerHostBinding>& compiler_hosts() const {
        return compiler_hosts_;
    }
    enum class BodyCheckState { Unchecked, Checking, Complete, Failed };
    struct Entry {
        const ASTDecl* declaration;
        Scope* lexical_scope;
        Symbol* symbol;
        Scope* body_scope = nullptr;
        bool signature_resolved = false;
        bool body_checked = false;
        BodyCheckState body_check_state = BodyCheckState::Unchecked;
        const ASTDecl* enclosing_declaration = nullptr;
        // Borrowed only while the enclosing struct/impl is being checked.
        Scope* active_method_scope = nullptr;
        Type* active_method_receiver = nullptr;
        ::GenericContext* active_method_generic = nullptr;
    };
    bool collect(const ASTDecl* declaration, Scope* scope, Symbol* symbol) {
        if (!declaration || !scope || (symbol && symbol->declaration != declaration)) return false;
        if (declaration->type == ASTDeclType::DECL_FUNCTION && !symbol) return false;
        const auto found = indices_.find(declaration);
        if (found != indices_.end()) {
            const auto& previous = entries_[found->second];
            return previous.lexical_scope == scope && previous.symbol == symbol;
        }
        indices_.emplace(declaration, entries_.size());
        entries_.push_back({declaration, scope, symbol});
        return true;
    }
    Entry* find(const ASTDecl* declaration) {
        const auto found = indices_.find(declaration);
        return found == indices_.end() ? nullptr : &entries_[found->second];
    }
    const Entry* find(const ASTDecl* declaration) const {
        const auto found = indices_.find(declaration);
        return found == indices_.end() ? nullptr : &entries_[found->second];
    }
    Entry* function(const ASTFuncDecl* function) {
        const auto found = functions_.find(function);
        return found == functions_.end() ? nullptr : find(found->second);
    }
    const Entry* function(const ASTFuncDecl* function) const {
        const auto found = functions_.find(function);
        return found == functions_.end() ? nullptr : find(found->second);
    }
    bool collect_function(const ASTDecl* declaration, Scope* scope, Symbol* symbol) {
        if (!collect(declaration, scope, symbol)) return false;
        functions_.emplace(&declaration->as.func, declaration);
        return true;
    }
    Type* parameter_variable(const ASTTypeParam* parameter) const {
        const auto found = parameters_.find(parameter);
        return found == parameters_.end() ? nullptr : found->second;
    }
    bool publish_parameter_variable(const ASTTypeParam* parameter, Type* variable) {
        if (!parameter || !variable) return false;
        const auto [entry, inserted] = parameters_.emplace(parameter, variable);
        return inserted || entry->second == variable;
    }
    bool complete() const {
        for (const auto& entry : entries_) {
            if (!entry.signature_resolved || !entry.body_checked) return false;
        }
        return true;
    }
    const std::vector<Entry>& entries() const { return entries_; }
    void clear() { entries_.clear(); indices_.clear(); functions_.clear(); parameters_.clear(); }
private:
    friend class CompilerHostDeclarationPublisher;
    bool publish_compiler_host(const Symbol* symbol) {
        if (!symbol || !symbol->compiler_host_identity || !symbol->type || symbol->declaration)
            return false;
        const CompilerHostBinding record{symbol, symbol->type, symbol->module_path,
            symbol->definition_owner, symbol->module,
            symbol->declaring_scope,
            symbol->compiler_host_identity, symbol->function_effects, symbol->flags,
            static_cast<std::uint32_t>(symbol->visibility), symbol->overload_index};
        const auto [entry, inserted] = compiler_hosts_.emplace(record.identity, record);
        const auto& previous = entry->second;
        return inserted || (previous.symbol == record.symbol && previous.signature == record.signature &&
            previous.definition_owner == record.definition_owner && previous.module == record.module &&
            previous.scope == record.scope &&
            previous.source_owner == record.source_owner && previous.effects == record.effects &&
            previous.flags == record.flags && previous.visibility == record.visibility &&
            previous.overload_index == record.overload_index);
    }
    // Builtins and their types survive declaration reset in this analyzer.
    std::unordered_map<std::uint32_t, CompilerHostBinding> compiler_hosts_;
    std::vector<Entry> entries_;
    std::unordered_map<const ASTTypeParam*, Type*> parameters_;
    std::unordered_map<const ASTDecl*, size_t> indices_;
    std::unordered_map<const ASTFuncDecl*, const ASTDecl*> functions_;
};

} // namespace vj::semantic
