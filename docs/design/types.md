# Historical Type-System Design

**Status:** The 2026-07-28 design snapshot is retired as a current language contract. Its examples, capability matrix, implementation descriptions, and roadmap are not current acceptance evidence.

Current source syntax and grammar are described in the [language reference](../reference/language-reference.md) and [grammar contract](grammar.md). The compiler owns type representation and compatibility in [`Type`](../../include/vj/type.hpp), [`type_checker.cpp`](../../src/semantic/type_checker.cpp), and [`type_compat.cpp`](../../src/semantic/type_compat.cpp). The structured [type-composition contract](../plan/vj-language-type-composition-contract-2026-07-29.json) names supported and unsupported combinations and their positive, negative, cross-module, and native fixtures; `make check-vj-language-type-composition-contract` checks that contract's shape and evidence paths.

Use those current owners and maintained tests for behavior. This page retains only the dated status of the superseded design snapshot.
