#include "vj/semantic/semantic.hpp"
#include "vj/ast.hpp"
#include "vj/semantic_analyzer.hpp"
namespace vj::semantic {

bool SemanticCoordinator::analyze(::ASTProgram* program) {
    if (!analyzer_) {
        return false;
    }
    return semantic_analyze(analyzer_, program);
}

bool SemanticCoordinator::run_declaration_collection(::ASTProgram* program) {
    if (!analyzer_) {
        return false;
    }
    return semantic_run_pass(analyzer_, program, SEMANTIC_PASS_DECL_COLLECTION);
}

bool SemanticCoordinator::run_type_resolution(::ASTProgram* program) {
    if (!analyzer_) {
        return false;
    }
    return semantic_run_pass(analyzer_, program, SEMANTIC_PASS_TYPE_RESOLUTION);
}

bool SemanticCoordinator::run_validation(::ASTProgram* program) {
    if (!analyzer_) {
        return false;
    }
    return semantic_run_pass(analyzer_, program, SEMANTIC_PASS_VALIDATION);
}

bool SemanticCoordinator::has_errors() const {
    if (!analyzer_) {
        return true;
    }
    return semantic_has_errors(analyzer_);
}

const ::AnalysisStats* SemanticCoordinator::stats() const {
    if (!analyzer_) {
        return nullptr;
    }
    return semantic_get_stats(analyzer_);
}

}  // namespace vj::semantic
