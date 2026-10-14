#pragma once

#include "vj/module.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"

namespace vj::semantic {

// Borrowed from the defining module. Its arena must outlive every importer.
// Readiness belongs to checking state, not the return or parameter type kind.
inline const Symbol* checked_module_function(const VJModule* module,
                                             const ASTFuncDecl* function) noexcept {
    if (!module || !function || !module_is_body_complete_owner(module)) return nullptr;
    const auto& owner = *module->semantic_analyzer;
    if (!owner.analysis_complete || owner.has_errors || owner.config.defer_function_bodies ||
        !module->ast || owner.current_program != module->ast ||
        owner.checked_module_program != module->ast ||
        owner.checked_export_program != module->ast ||
        owner.symbol_table != module->semantic_symbol_table ||
        owner.pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status != PASS_STATUS_COMPLETED ||
        owner.pass_results[SEMANTIC_PASS_VALIDATION].status != PASS_STATUS_COMPLETED) return nullptr;
    const auto* record = owner.declarations.function(function);
    if (!record || !record->signature_resolved || !record->body_checked ||
        !record->declaration || record->declaration->type != ASTDeclType::DECL_FUNCTION ||
        &record->declaration->as.func != function || !record->symbol ||
        record->symbol->declaration != record->declaration ||
        record->symbol->kind != SYMBOL_FUNCTION || !record->symbol->type ||
        record->symbol->type->kind != TypeKind::TYPE_FUNCTION) return nullptr;
    return record->symbol;
}

} // namespace vj::semantic
