#pragma once

#include "vj/ast.hpp"
#include "vj/symbol_table.hpp"
#include <unordered_map>
#include <vector>

struct GenericContext;

namespace vj::semantic {

// All pointers are borrowed from one admitted source and its symbol table.
class SemanticDeclarationCatalogue {
public:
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
    std::vector<Entry> entries_;
    std::unordered_map<const ASTTypeParam*, Type*> parameters_;
    std::unordered_map<const ASTDecl*, size_t> indices_;
    std::unordered_map<const ASTFuncDecl*, const ASTDecl*> functions_;
};

} // namespace vj::semantic
