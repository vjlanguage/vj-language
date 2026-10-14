#pragma once
/**
 * @file semantic/semantic.hpp
 * @brief C++20 coordinator facade for semantic analysis passes
 */

#include "vj/ast.hpp"
#include "vj/semantic_analyzer.hpp"

namespace vj::semantic {

class SemanticCoordinator {
   public:
    explicit SemanticCoordinator(::SemanticAnalyzer* analyzer) : analyzer_(analyzer) {}

    bool valid() const {
        return analyzer_ != nullptr;
    }

    bool analyze(::ASTProgram* program);

    bool run_declaration_collection(::ASTProgram* program);
    bool run_type_resolution(::ASTProgram* program);
    bool run_validation(::ASTProgram* program);

    bool has_errors() const;
    const ::AnalysisStats* stats() const;
    ::SemanticAnalyzer* raw() const {
        return analyzer_;
    }

   private:
    ::SemanticAnalyzer* analyzer_;
};

}  // namespace vj::semantic
