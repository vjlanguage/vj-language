/**
 * cpp_interop.h — Future unified C/C++ opaque-handle API (VJ Language)
 *
 * Stage 9 ownership warning: this header is a non-canonical future sketch, not
 * the supported production C API. Check the VJ Language C++ source-layer root cause and
 * the current public ABI under include/vj/*.h first; only edit this file when
 * the future opaque-handle design itself is the intentional surface being changed.
 * Edit-frozen for Stage 9: do not land routine production fixes here.
 *
 * Declares vjcpp_* entry points for a pipeline-wide handle layer. **Not used by
 * the production build** — live migration uses per-module *_interop.cpp files
 * that implement the existing C APIs (arena_create, lexer_init, …).
 *
 * See src/interop/README.md for the active interop file list.
 */

#pragma once

#include <cstddef>
#include <cstdint>

/* -----------------------------------------------------------------------
 * Opaque handle types
 * Each handle is a forward-declared pointer to a C++ implementation class.
 * C code treats them as opaque void* equivalents.
 * ----------------------------------------------------------------------- */

typedef void* VJLexerHandle;
typedef void* VJParserHandle;
typedef void* VJSemanticHandle;
typedef void* VJIRBuilderHandle;
typedef void* VJCodegenHandle;
typedef void* VJVMHandle;

/* -----------------------------------------------------------------------
 * Lexer interop API (implemented in src/interop/lexer_interop.cpp)
 * Prefix: vjcpp_ to distinguish from legacy C API (vj_lexer_*)
 * ----------------------------------------------------------------------- */

VJLexerHandle vjcpp_lexer_create(const char* source, size_t source_len);
void          vjcpp_lexer_destroy(VJLexerHandle handle);
int           vjcpp_lexer_next_token(VJLexerHandle handle);

/* -----------------------------------------------------------------------
 * Parser interop API (implemented in src/interop/parser_interop.cpp)
 * ----------------------------------------------------------------------- */

VJParserHandle vjcpp_parser_create(VJLexerHandle lexer);
void           vjcpp_parser_destroy(VJParserHandle handle);
int            vjcpp_parser_parse(VJParserHandle handle);

/* -----------------------------------------------------------------------
 * Semantic analyzer interop API
 * ----------------------------------------------------------------------- */

VJSemanticHandle vjcpp_semantic_create(void);
void             vjcpp_semantic_destroy(VJSemanticHandle handle);
int              vjcpp_semantic_analyze(VJSemanticHandle handle, VJParserHandle parser);

/* -----------------------------------------------------------------------
 * IR builder interop API
 * ----------------------------------------------------------------------- */

VJIRBuilderHandle vjcpp_ir_builder_create(const char* module_name);
void              vjcpp_ir_builder_destroy(VJIRBuilderHandle handle);
int               vjcpp_ir_builder_build(VJIRBuilderHandle handle, VJSemanticHandle semantic);

/* -----------------------------------------------------------------------
 * Codegen interop API
 * ----------------------------------------------------------------------- */

VJCodegenHandle vjcpp_codegen_create(void);
void            vjcpp_codegen_destroy(VJCodegenHandle handle);
int             vjcpp_codegen_emit(VJCodegenHandle handle, VJIRBuilderHandle ir);

/* -----------------------------------------------------------------------
 * VM interop API
 * ----------------------------------------------------------------------- */

VJVMHandle vjcpp_vm_create(void);
void       vjcpp_vm_destroy(VJVMHandle handle);
int        vjcpp_vm_execute(VJVMHandle handle, VJCodegenHandle codegen);
