# VJBlog development and production runtime-mode contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

`VJ_ENV=production` is an artifact-only boundary. It may use
`VJBLOG_RUNTIME_MODE=native`, or `auto` when the API artifact, migration
artifact, and artifact manifest are all present and valid. It must fail before
artifact discovery or compiler startup when those inputs are missing.

`VJBLOG_RUNTIME_MODE=vm` is development-only and owns the persistent
compiler-service/linked-bytecode path. `run_local.sh` is also development-only
and rejects production mode; the combined `run_local_full.sh` coordinator is
the production entrypoint because it owns native API/migration selection and
the API/frontend lifecycle.

The mode boundary is fail-closed: production never falls through from missing
native artifacts to VM source compilation, and an explicit production VM mode
is rejected. The focused
`scripts/checks/product/vjblog/check_vjblog_runtime_mode_policy.py` gate checks
the development-only launcher, explicit VM rejection, and missing-native
rejection without artifact/compiler discovery. The existing fast VM and native
artifact startup gates provide the corresponding positive runtime evidence.
