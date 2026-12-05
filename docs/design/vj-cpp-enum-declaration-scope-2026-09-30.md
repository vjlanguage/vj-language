# C++ enum payload declaration scope

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The C++ checker resolves enum payload type expressions using the enum
declaration’s owner context. The IR builder uses that declaration and applied
owner when constructing payload layouts. This prevents caller-local names from
being treated as the defining scope.

Owners: [type_checker.cpp](../../src/semantic/type_checker.cpp) and
[ir_builder.cpp](../../src/ir/ir_builder.cpp).
Cross-module examples: [testCrossModuleNestedGenericEnumJsonPayloadContract.vj](../../tests/misc/testCrossModuleNestedGenericEnumJsonPayloadContract.vj)
and [testCrossModuleGenericEnumPatternCompositionContract.vj](../../tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj).

This source map does not claim that the absent September acquisition is
reproduced, nor that JSON runtime behavior or whole-application acceptance is
qualified.
