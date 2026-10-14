# VJ TS/Go/Swift Design-Gap Closure Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Status:** Complete (`TSGO-001`..`TSGO-006`)  
**Authority:** Finite closure of residual design gaps vs TypeScript / Go /
Swift identified in the 2026-07-29 peer audit, **including** `vscode-vj`
honesty. Does **not** reopen soft `any → T`, D08 ownership, or claim Rust
parity.

**Stop rule:** Dynamic loop stops only when every `TSGO-*` task is checked
with evidence.

## Scope split

| Slice | In this plan |
| --- | --- |
| Doc / website / vscode honesty | Yes — must complete |
| Callable soft-recovery policy | Yes — nail with fixtures |
| Exhaustive `match` product gate | Yes — finite union slice |
| Map/Set / Result / async language | **Honesty lock only** this wave (no fake syntax); full language owners deferred |

## Ordered tasks

- [x] **TSGO-001** `docs/design/types.md` honesty  
  Remove or quarantine executable-looking examples for inactive map `{K:V}`,
  leading `null | …` JSON aliases, and unmarked `Result<T,E>` futures.  
  **Verify:** no appendix row that looks runnable for map; JSON alias uses
  `JsonValue` / `T?` story.  
  **Evidence (2026-07-29):** §12.2/12.3 + Appendix A/B + deferred honesty
  lock table; `{string:V}` / unmarked `Result` / leading `null|` removed.

- [x] **TSGO-002** Website / i18n honesty  
  Examples and marketing must not claim product `async`/`await`/`Result` /
  `Promise.all` as current language. Mark aspirational or replace with real
  APIs.  
  **Verify:** `rg 'async func|await |Result<' website/src` only in clearly
  labeled future/aspirational blocks (or gone).  
  **Evidence (2026-07-29):** Homepage/examples replaced with `object` /
  `JsonValue` / throw-catch; i18n `asyncAwait` card retitled to typed open
  bags. Remaining `Result<` hits are explicit “not language Result” comments.

- [x] **TSGO-003** `vscode-vj` plugin alignment  
  Keywords, snippets, README/KNOWN_LIMITATIONS, and any grammar hints must
  match current contracts: `object`, `JsonValue`, hard-any, no product async
  Result.  
  **Verify:** plugin docs state limitations; snippets do not teach fake async
  Result as current; JsonValue/`object` present where appropriate.  
  **Evidence (2026-07-29):** removed `async`/`await` keywords + await parse;
  dropped Result/Ok/Err/Option builtins; README + KNOWN_LIMITATIONS honesty
  section; hover surfaces `object`/`JsonValue`.

- [x] **TSGO-004** Callable recovery policy (G07)  
  **Locked outcome:** open-object field reads assigning to concrete
  `func(...)` require `as` / are forbidden soft — same honesty as scalar
  unknown→T.  
  **Verify:** Invalid fixture exit 1; Valid `as func(...)` exit 0; scalar
  unknown→int still exit 1.  
  **Evidence (2026-07-29):** removed object-literal callable soft recovery in
  `type_check_member`; unknown callees remain dynamically callable.
  - `testObjectFieldCallableSoftForbidden.vj` → exit 1
  - `testObjectFieldCallableAsNarrow.vj` → exit 0
  - `testObjectFieldImplicitAssignForbidden.vj` → exit 1

- [x] **TSGO-005** Exhaustive `match` gate for closed unions (G06)  
  Incomplete `match` on a finite union/enum must be a semantic error (not
  silent).  
  **Verify:** incomplete-arm fixture exit 1; complete-arm exit 0.  
  **Evidence (2026-07-29):** resolved-enum missing arms upgraded
  WARNING→ERROR in `semantic_analyzer.cpp`.
  - `testMatchExhaustivenessIncompleteInvalid.vj` → exit 1
    (`Non-exhaustive match: missing arm(s) for: Phase::End`)
  - `testMatchExhaustivenessContract.vj` → exit 0

- [x] **TSGO-006** Map/Set / Result / async — deferred honesty lock  
  Record as explicit non-goals for this wave in types.md + vscode limitations;
  Invalid fixtures where parse already rejects `{string: int}` map annotations.  
  **Verify:** limitations listed; no product claim remains in fixed surfaces.  
  **Evidence (2026-07-29):** types.md deferred table; vscode KNOWN_LIMITATIONS
  honesty section; `testMapAnnotationDeferredInvalid.vj` → exit 1 (parse).

## Status snapshot

| Task | State |
| --- | --- |
| TSGO-001 | Complete |
| TSGO-002 | Complete |
| TSGO-003 | Complete |
| TSGO-004 | Complete |
| TSGO-005 | Complete |
| TSGO-006 | Complete |

**Next exact task:** none — plan closed. Full Map/Set/Result/async language
owners remain deferred outside this honesty wave.
