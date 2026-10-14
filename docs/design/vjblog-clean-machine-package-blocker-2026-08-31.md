# VJBlog clean-machine package contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P2-04-05`

The application release contract is a target-specific VJBlog npm package whose
`runtime/` directory contains the complete target-matched VJ release layout:
`bin/vj`, the compiler tools, `lib/`, `libexec/vj-linker/`, `stdlib/`, and the
target vendor archives under `vendor/<target>/`. The mutable database, media,
and generated `.vjbuild/` artifacts remain outside the package and are created
by its commands.

`scripts/build-api.mjs` selects explicit `VJ_BIN` or `VJ_ARTIFACT_ROOT` first;
when neither is supplied it selects only `runtime/bin/vj` beside the installed
VJBlog package. If neither exists, the build fails closed. The runtime is
therefore package-owned input rather than an implicit repository or host
fallback.

The focused gate
`scripts/checks/product/vjblog/check_vjblog_clean_machine_package_blocker.py`
stages a real VJBlog package with a target runtime and vendor closure, packs
it, installs both it and the real `vj-express` archive offline into a consumer
outside the repository, removes all external `VJ_*` inputs, and verifies:

- missing `runtime/` is rejected;
- the package-local runtime executes the API source through the VM;
- `npm run build:api` creates matching API and migration artifacts;
- `npm run migrate` creates a new SQLite runtime database;
- `npm start` serves `/health` with a ready schema and `/api/posts` with HTTP
  200, then shuts down cleanly.

Observed on 2026-08-31 with the rebuilt macOS arm64 ReleaseFast bundle and
target vendor archives:

```text
vjblog clean-machine package gate: PASS (bundled target runtime, VM/native build, migrate, start, /health, /api/posts)
vjblog clean-machine package negative: PASS (missing bundled runtime rejected)
```
