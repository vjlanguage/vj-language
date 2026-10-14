#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTTypeExprKind;
#include "../parser/llstar_test_helpers.h"

int main(void) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    type_context_init(type_ctx, arena);

    const char* source =
        "interface Collection<T> {\n"
        "    func add(item: T);\n"
        "}";


    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram* program = llstar_parse_program(parser);
    printf("Parsed OK, decl_count=%zu\n", program->decl_count);

    if (program->decl_count > 0) {
        ASTDecl const* decl = program->declarations[0];
        printf("Decl type=%d\n", decl->type);
        if (decl->type == DECL_INTERFACE) {
            ASTInterfaceDecl const* iface = &decl->as.interface_decl;
            printf("Interface: name=%.*s type_params=%zu methods=%zu\n",
                   (int)iface->name_length, iface->name,
                   iface->type_param_count, iface->method_count);

            if (iface->type_param_count > 0) {
                for (size_t i = 0; i < iface->type_param_count; i++) {
                    ASTTypeParam const* tp = &iface->type_params[i];
                    printf("  TypeParam[%zu]: %.*s\n", i, (int)tp->name_length, tp->name);
                }
            }

            for (size_t i = 0; i < iface->method_count; i++) {
                ASTInterfaceMethod const* m = &iface->methods[i];
                printf("  Method[%zu]: %.*s params=%zu\n", i, (int)m->name_length, m->name, m->param_count);
                for (size_t j = 0; j < m->param_count; j++) {
                    ASTParam const* p = &m->params[j];
                    printf("    Param[%zu]: %.*s", j, (int)p->name_length, p->name);
                    if (p->type_expr && p->type_expr->kind == AST_TYPE_NAMED) {
                        printf(" type=%.*s", (int)p->type_expr->as.named.length, p->type_expr->as.named.name);
                    }
                    printf("\n");
                }
            }
        }
    }

    printf("Creating semantic analyzer...\n");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_ctx, arena);

    printf("Running semantic_analyze...\n");
    semantic_analyze(analyzer, program);

    printf("Semantic analysis complete! Errors: %zu\n", semantic_analyzer_error_count(analyzer));

    arena_destroy(arena);
    return 0;
}
