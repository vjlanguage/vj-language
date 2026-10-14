# VJ startup restore order contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Prepared `.vjimg` startup is a linear ownership handoff. A fresh process must
observe these boundaries in order:

1. `startup.restore.runtime`: runtime and fresh VM owner exist;
2. `startup.restore.module`: linked module descriptors and published bindings
   are loaded;
3. `startup.restore.application`: selected relocatable application state is
   restored;
4. `startup.restore.external.begin` → `deserialize-main` →
   `startup.restore.external.end`: process-local event-loop, worker, database,
   socket, and other external resources are created by the application hook;
5. `startup.restore.listener`: listener setup may begin only after external
   resources have been rehydrated;
6. `startup.restore.service`: the request/service loop is allowed to drain.

The runtime never serializes or reuses the process-local handles from the
preparation process. A missing or failed deserialize hook aborts before the
listener/service boundaries. Ordinary source and native execution do not enter
the prepared restore sequence and continue through `main`.

The phase names are opt-in startup trace evidence, not a second execution
path. The maintained gate
`scripts/checks/stages/check_vj_startup_restore_order.py` checks the complete
prepared sequence, a missing-hook rejection, and a native source control.
