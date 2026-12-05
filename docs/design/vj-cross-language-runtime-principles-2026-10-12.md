# Cross-language runtime design record

<!-- VJ-DOC-SCOPE: historical-design-summary; reviewed 2026-12-06 -->

This design summary is superseded by the source-backed
[current architecture](vj-current-architecture-2026-11-09.md) and
[execution tier map](vj-tiered-package-runtime-2026-10-11.md). Its proposals
for a single checked-program owner, immutable package identity, explicit
execution lifetimes, and shared semantics across tiers are represented by
those current owners.

The remaining product-level judgment is maintained in the
[agent-first product direction](vj-agent-first-direction-2026-10-02.md). This
record does not define a separate implementation order or acceptance gate.
