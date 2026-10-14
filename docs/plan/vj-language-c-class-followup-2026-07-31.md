# VJ Language C-Class Follow-up Wave

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-31  
**Status:** Complete — `VJLANG-CWAVE-001`…`003` closed after completed
`VJLANG-STDLIB-LAYER-001`…`003`  
**Authority:** Promotes triage **C-class** library follow-ups into an ordered
executable queue. Does not reopen completed `VJLANG-LT-*` or
`VJLANG-STDLIB-LAYER-*` checkboxes.  
**Process:** Library/API only in this wave. Channels, actors, and `Task<T>`
**syntax** remain behind
`docs/plan/vj-language-change-proposal-process-2026-07-30.md` (`042`) and are
**out of this queue**. Separately, `async`/`await` was later accepted and
mechanism-closed under `vj-language-prop-2026-07-31-async-await.md` /
`vj-language-async-await-contract-2026-07-31.md` (not part of CWAVE).

## 1. Why this wave exists

Stage Two / stdlib layering correctly deferred several L1 enhancements until a
product owner task existed. Those items are now promoted as **must-ship library
work**, not silent “optional forever” debt:

| Promoted item | Prior placement | This wave |
|---|---|---|
| Declarative `std.args` parse/help (020.1 surface still unshipped) | Contract-only; snapshot shipped in LAYER-002.1 | **001** prerequisite |
| Nested CLI trees deeper than one level; short clusters `-abc` | Triage C / 020.1–020.2 deferred | **001** |
| Opt-in `closeOnCancel` | Triage C | **002** |
| Typed `for-in` / typedVec | Triage C — library-first proof before any syntax | **003** |

## 2. Hard rules

1. No new concurrency/syntax keywords in this wave.
2. No in-tree PostgreSQL/MySQL drivers (L4 / SPI stands).
3. Each owner task needs: product-shaped fixture, VM + native evidence where
   runtime-facing, fail-closed checker, and docs sync.
4. Fix root causes in language/stdlib; no compatibility shims.
5. Prefer pure VJ library code in `stdlib/std/*.vj` when the surface does not
   require new runtime builtins.

## 3. Owner tasks

### VJLANG-CWAVE-001 — Ship nested CLI parse on `std.args`

**Status:** Complete.  
**Depends on:** `args()` snapshot (`VJLANG-STDLIB-LAYER-002.1`) and contracts
`VJLANG-LT-020.1` / `020.2`.

Ordered subtasks:

- [x] **001.1 Ship declarative parse + help** for flags, string/int options,
      positionals, `--` rest, unknown/missing fail-closed, help text on stdout
      path (returned text; caller prints/exits).
- [x] **001.2 Ship one-level and nested subcommands** (`prog a b …`) with
      per-command options and unknown-command fail-closed.
- [x] **001.3 Ship combined short clusters** (`-abc` → three flags when all are
      registered flags; value-bearing short options consume remainder/next token).
- [x] **001.4 Product fixture + VM/native gate** for a tool-shaped CLI
      (nested command + cluster + help/error paths).

Evidence: `stdlib/std/args.vj` (`parserCreate` / `addFlag` / `addOption` /
`addPositional` / `addCommand` / `parse` / `parseArgs` / `helpText`),
`tests/misc/testStdArgsParse.vj`, `scripts/checks/language/stdlib/check_vj_std_args_parse.sh`,
`scripts/checks/language/check_vj_cwave_followup_contract.py`.

**VJLANG-CWAVE-001 is complete.**

Acceptance: nested CLI and short clusters are language-owned library
capability; Fish/PowerShell completion remains L4 tooling.

---

### VJLANG-CWAVE-002 — Opt-in `closeOnCancel` for task-captured handles

**Status:** Complete.  
**Depends on:** resource/task contracts (`VJLANG-LT-013.3`, `019.x`); default
remains cancel-does-not-close.

Ordered subtasks:

- [x] **002.1 Public opt-in API** — `std.task.spawnOpts(work, closeOnCancel,
      closeFiles)`.
- [x] **002.2 Apply only to registered closable captures**; never invent close
      for untyped integers (only `VJ_OBJ_FILE` / `fs` file handles listed in
      `closeFiles`, plus VM-admitted FileObject captures when the flag is set).
- [x] **002.3 Matrix:** default cancel retain + opt-in close; VM/native parity
      (`tests/misc/testStdTaskCloseOnCancel.vj`,
      `scripts/checks/language/stdlib/check_vj_std_task_close_on_cancel.sh`).
- [x] **002.4 Docs sync** on CWAVE plan, deferred matrix, network/resource
      contract notes, and execution pointers.

**VJLANG-CWAVE-002 is complete.**

---

### VJLANG-CWAVE-003 — Typed `for-in` library-first proof

**Status:** Complete.  
**Hard rule:** no typedVec / Map-for-in **syntax** in this task.

Ordered subtasks:

- [x] **003.1 Product fixture** using existing entries / helpers / `for-in`.
- [x] **003.2 Gap write-up:** either close as library-sufficient, or produce a
      finite `042` proposal input with reproducing `.vj` (syntax still not
      implemented here).
- [x] **003.3 Sync** collections missing-ops / deferred matrix ownership.

Evidence:

- Product fixture: `tests/misc/testStdTypedForInLibraryProof.vj` (server route
  rollup, game unique-set walk, compiler-tool symbol walk).
- Checker: `scripts/checks/language/stdlib/check_vj_std_typed_for_in_library.sh` /
  `make check-vj-std-typed-for-in-library` (VM + native).
- Native root-cause fix required for the recipe: primitive `as int` (and other
  primitive `as T`) now emits `IR_CAST` unboxing after the type-check so
  inline arithmetic like `total + (pair[1] as int)` is correct on native
  (`src/ir/ir_builder.cpp`; regression
  `tests/misc/testNativeAnyAsIntBinop.vj`).

#### 003.2 Gap conclusion — library-sufficient

| Candidate | Verdict |
|---|---|
| Map/Set product iteration | **Closed** via `typedMapEntries` / `typedSetValues` + language `for-in` |
| Direct `for x in mapHandle` syntax | Remains **out of scope**; no product insufficiency after library recipe |
| `typedVec*` third vector type | Remains **rejected** — `[T]` + `std.array` is the sequence foundation |
| Iterator / `next()` protocol | Remains deferred until a new product reproduction |

No `042` syntax proposal is opened from this wave. Future Map/Set for-in sugar
or typedVec must enter through the change-proposal process with a new product
reproduction that the library recipe cannot serve.

**VJLANG-CWAVE-003 is complete.**

---

## 4. Explicitly out of this wave

- `async` / `await` / channel / actor / `Task<T>` syntax (`042` proposals)
- PG/MySQL drivers
- Fish/PowerShell completion emitters
- IANA tzdata packaging
- Reopening Stage Two acceptance claims

## 5. Current execution pointer

1. **`VJLANG-CWAVE-001`…`003` are complete.** There is no further unchecked
   `VJLANG-CWAVE-*` item in this owner plan.
2. TypedVec / Map-for-in syntax and concurrency keywords remain behind
   `docs/plan/vj-language-change-proposal-process-2026-07-30.md` (`042`).
3. Next language-stdlib work requires a new owner task or an accepted `042`
   proposal; do not reopen this wave without a new product reproduction.

## 6. Related documents

- Triage: `vj-language-stdlib-layering-deferred-triage-2026-07-30.md`
- Argv/help: `vj-language-cli-argument-help-contract-2026-07-30.md`
- Subcommands: `vj-language-cli-subcommand-env-config-contract-2026-07-30.md`
- Deferred matrix: `vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`
- Change proposals: `vj-language-change-proposal-process-2026-07-30.md`
