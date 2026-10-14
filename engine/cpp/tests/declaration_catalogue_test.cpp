#include "vj/semantic_declaration_catalogue.hpp"
#include <cassert>

int main() {
    ASTDecl first{}, second{};
    first.type = ASTDeclType::DECL_FUNCTION;
    second.type = ASTDeclType::DECL_FUNCTION;
    Scope lexical{}, foreign{}, firstBody{}, secondBody{};
    Symbol a{}, b{};
    a.declaration = &first; b.declaration = &second;
    vj::semantic::SemanticDeclarationCatalogue catalogue;
    assert(!catalogue.collect_function(&first, nullptr, &a));
    assert(!catalogue.collect_function(&first, &lexical, &b));
    assert(catalogue.collect_function(&first, &lexical, &a));
    assert(catalogue.collect_function(&first, &lexical, &a));
    assert(!catalogue.collect_function(&first, &foreign, &a));
    assert(catalogue.collect_function(&second, &lexical, &b));
    assert(!catalogue.complete());
    catalogue.find(&first)->signature_resolved = true;
    catalogue.find(&first)->body_checked = true;
    catalogue.function(&first.as.func)->body_scope = &firstBody;
    catalogue.function(&second.as.func)->body_scope = &secondBody;
    assert(catalogue.function(&first.as.func)->body_scope != catalogue.function(&second.as.func)->body_scope);
    assert(!catalogue.complete());
    catalogue.find(&second)->signature_resolved = true;
    catalogue.find(&second)->body_checked = true;
    assert(catalogue.complete());
    catalogue.find(&second)->body_checked = false;
    assert(!catalogue.complete());
    catalogue.clear();
    assert(!catalogue.find(&first));
    assert(!catalogue.function(&first.as.func));
    assert(catalogue.entries().empty());
}
