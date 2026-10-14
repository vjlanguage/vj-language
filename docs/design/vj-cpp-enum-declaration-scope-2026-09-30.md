# C++ enum payload declaration scope

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Enum payload type expressions belong to their canonical declaration module.
Resolving them in caller symbols can erase private or sibling recursive type
names into Any and permanently poison the shared IR type cache. Resolution now
borrows the hydrated declaration symbol table during payload conversion; an RAII
scope restores the caller table on all exits. The canonical semantic owner and
existing recursive type cache retain identity. No compatibility type or new
lookup path is introduced. A missing hydrated owner is rejected unless the current table contains the
non-imported declaration with the exact enum AST and canonical semantic identity.
Imported same-name declarations cannot establish this defining scope. Failed
payload resolution now propagates before match binding can dereference a null type.

Type graph diagnostics retain first-discovery parent IDs, which always refer to
earlier nodes, to explain nested Any rejection without accepting erased types.
The product/frontend build and ordinary JSON/local variant and nullable global
checks pass. VJBlog now rejects an erased array in createPage rather than the JSON
host declaration. This does not qualify JSON runtime execution or app performance.

[Source evidence](../plan/evidence/cpp-enum-declaration-scope-2026-09-30.json).
No Rust/Cargo code was modified or built.
