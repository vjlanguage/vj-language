# Named Type Pattern Contract

<!-- VJ-DOC-SCOPE: current; reviewed 2026-12-05 -->

`Name(...)` is parsed as a type pattern; qualified enum constructors remain variant patterns, and `TypeName { ... }` remains a struct pattern. Semantic analysis resolves the named type, reports an unknown name, and binds any inner pattern against the matched subject type. IR lowering emits the runtime type test for a resolved type pattern.

Owners: [`llstar_parser.cpp`](../../src/parser/llstar_parser.cpp), [`ast_patterns.cpp`](../../src/parser/ast_patterns.cpp), [`type_checker.cpp`](../../src/semantic/type_checker.cpp), and [`ir_builder.cpp`](../../src/ir/ir_builder.cpp).

Focused VM and native fixtures cover primitive, alias, struct, union, nullable, cross-module, and selected generic-`any` cases. The native fixture registrations are in [`native_pipeline_test.cpp`](../../tests/doctest/codegen/native_pipeline_test.cpp); source fixtures are under [`tests/misc`](../../tests/misc). This coverage does not establish general exhaustiveness or aggregate/closure lifecycle behavior.
