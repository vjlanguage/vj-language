#include "vj/semantic_declaration_catalogue.hpp"
#include "doctest/doctest.h"

TEST_CASE("declaration catalogue semantics") {
    ASTDecl first{}, second{};
    first.type = ASTDeclType::DECL_FUNCTION;
    second.type = ASTDeclType::DECL_FUNCTION;
    Scope lexical{}, foreign{}, firstBody{}, secondBody{};
    Symbol a{}, b{};
    a.declaration = &first; b.declaration = &second;
    vj::semantic::SemanticDeclarationCatalogue catalogue;
    REQUIRE(!catalogue.collect_function(&first, nullptr, &a));
    REQUIRE(!catalogue.collect_function(&first, &lexical, &b));
    REQUIRE(catalogue.collect_function(&first, &lexical, &a));
    REQUIRE(catalogue.collect_function(&first, &lexical, &a));
    REQUIRE(!catalogue.collect_function(&first, &foreign, &a));
    REQUIRE(catalogue.collect_function(&second, &lexical, &b));
    REQUIRE(!catalogue.complete());
    catalogue.find(&first)->signature_resolved = true;
    catalogue.find(&first)->body_checked = true;
    catalogue.function(&first.as.func)->body_scope = &firstBody;
    catalogue.function(&second.as.func)->body_scope = &secondBody;
    REQUIRE(catalogue.function(&first.as.func)->body_scope != catalogue.function(&second.as.func)->body_scope);
    REQUIRE(!catalogue.complete());
    catalogue.find(&second)->signature_resolved = true;
    catalogue.find(&second)->body_checked = true;
    REQUIRE(catalogue.complete());
    catalogue.find(&second)->body_checked = false;
    REQUIRE(!catalogue.complete());
    catalogue.clear();
    REQUIRE(!catalogue.find(&first));
    REQUIRE(!catalogue.function(&first.as.func));
    REQUIRE(catalogue.entries().empty());
}
