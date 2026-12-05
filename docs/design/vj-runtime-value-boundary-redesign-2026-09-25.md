# Runtime Value Boundary Redesign

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical VM embedding redesign. The checked local and
> persistent handle API described here was not implemented.

The public VM API continues to pass raw `VjValue` words. Call results that hold
managed values receive returned-root storage and can be released explicitly;
this is not a scoped or persistent checked-handle API. VM-managed and native
runtime values also remain separate representations and ownership domains.

Current source owners:

- [Public VM API](../../include/vj/vm.hpp)
- [VM value representation and predicates](../../include/vj/value.hpp)
- [Native runtime](../../src/runtime/vj_native_runtime.cpp)
- [C++ component product route](../../engine/cpp/src/cpp_product_runner.cpp)

The September 2026 proposal, profile observations, and migration designs are
historical. Verify any proposed invariant against its owning source before
treating it as a current contract. Source-backed review decisions are recorded
in the local `architecture-source-audit-2026-12-04/reviewed.tsv` evidence ledger.
