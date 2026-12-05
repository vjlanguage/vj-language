# Initializer authority qualification — 2026-10-19

**Scoped delivery passed; complete replacement gate false; goal active.**

[Current board](../plan/metrics/CURRENT.md) · [Observation](../plan/metrics/vj-progress-observation-2026-10-19-initializer-authority.json) · [Raw verification](../plan/evidence/initializer-authority-20261019T042829Z/verification-scoped.json) (unavailable) · [Byte seal](../plan/evidence/initializer-authority-20261019T042829Z/seal-scoped.json) (unavailable).

The freshly reproduced whole-component baseline reports five leaked nodes /320 bytes. All originate in copying the temporary initializer-authority unordered set during allocation failure. The local libc++ implementation lacks partial-construction cleanup, matching the LLVM upstream repair recorded in the design. The linker needs equality, not a second ownership structure: admitted graph uniqueness, independent membership checks and equal cardinality establish the same contract with one set. A substituted existing body with equal cardinality still rejects.

Current Fast and Safe full-component runs report zero leaked blocks /zero bytes after completing all allocation-failure and semantic tests. Both real Blog migration configurations retain zero leaks, direct zero exits and validated schema/seeds/relationships. This is diagnostic correctness evidence, not application-memory or Node performance acceptance.

All122 maintained jobs pass with current products:43 package cases /86 configurations /1,082 commands;132 composition references;76 manifest-diamond,92 resolution-identity,30 numeric-conversion,60 initializer and170 re-export commands;480 maintained service responses /24 clean exits;12 promotion targets;18 cancellation/drain observations /84 responses. Product/database4/4 and140 named parser cases per build pass. These are overlapping populations.

44,291 payloads retain exact source/product/workload/command identities, raw reports, SQL databases and terminal receipts. Scoped review findings were resolved before sealing. G remains3/8 accepted, two known major blocker families remain open, and all six performance values/Node ratios remain unknown. No Node comparison ran. Next is the complete B1/B2 contract audit.
