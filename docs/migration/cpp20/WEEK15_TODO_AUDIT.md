# Week 15 — TODO / FIXME Audit (Migration Scope)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Scan date: 2026-06-10. Scope: `src/` excluding `src/vendor/`.

## Summary

| Category | Count | Action |
|----------|-------|--------|
| Migration-blocking TODO/FIXME in `src/` | **0** | None required for Week 15 integration |
| Lint rule references | 2 | `VJ_RULE_TODO_COMMENT` in `linter.c` / `linter.cpp` (intentional) |
| Docgen tag enum | 1 | `VJ_DOC_TAG_TODO` string literal (not a code TODO) |
| Stale integration harness | 1 | `tests/integration/integration.c` — `TODO: Capture actual VM output` |

## `src/` matches (non-vendor)

```
src/docgen/docgen.c — VJ_DOC_TAG_TODO tag name "todo"
src/semantic/linter.c — linter rule for TODO/FIXME in user source
src/semantic/linter.cpp — same (C++ migration duplicate)
```

No `TODO` or `FIXME` in migrated C++20 modules under `src/{lexer,parser,semantic,ir,codegen,vm,repl,debug,format,package,docgen}/*.cpp` beyond the above.

## `tests/integration/integration.c`

- Line ~225: `TODO: Capture actual VM output` — harness incomplete; not used in `build.zig`.
- Recommendation (Week 15+): refresh APIs (`semantic_analyzer_create`, etc.) or remove in favor of `test_w15_*` + `vj run` sweeps.

## Vendor / third-party

Hundreds of TODO/FIXME in `src/vendor/` (mbedtls, sqlite, mimalloc, cJSON, etc.). **Out of scope** for C++20 migration.

## Deferred class refactors (documented, not TODO comments)

Tracked in `cpp-migration-steps.md` per week:

- TestRunner, DebugServer, REPL class, Formatter `std::string`, PackageManager + nlohmann::json

## Conclusion

Week 1–14 migration left **no open TODO/FIXME markers** in project-owned compiler/runtime code that block integration testing. Week 15 work is validation and batch coverage, not TODO cleanup.
