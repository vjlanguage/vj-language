# VJ Stage Two Coverage and Explicitly Deferred Capabilities

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-021.4`  
**Status:** Matrix published for Stage Two (`VJLANG-LT-011`–`020`) after
`021.1`–`021.3`. Independently reviewable change record remains
`VJLANG-LT-021.5`.

## Scope

Publish one honest matrix of what Stage Two **covers** versus what remains
**explicitly deferred**. Deferred items are not hidden acceptance assumptions
and must not be taught as shipped.

## Covered (promoted Stage Two surface)

| Owner | Covered product surface | Primary evidence |
|---|---|---|
| 011 | Lexical `std.path`; whole-file `std.fs` read/write/dir/temp/checked errors | path/fs contracts; `testFsProductFixtures.vj` |
| 012 | Opaque `std.process` argv spawn/run/wait/close; shell-string rejection | process contracts; process VM/native matrix |
| 013 | Opaque `std.socket` TCP/UDP listen/connect/close; HTTP kept as library layer | network contracts; socket loopback/failure |
| 014 | `std.db` SQLite connect/query/exec/close/`resultFree`; abandoned cleanup | db contracts; server + gap-fill DB users |
| 015 | JSON/`JsonValue`/env/fs composed config; no `std.config` | serialization contracts; product config fixtures |
| 016 | Logging **contracts** (levels/fields/sinks/redaction) + product examples | logging contracts; product logging examples |
| 017 | Wall `std.time` format/parse; crypto `uuid`/`nanoid`; PRNG vs CSPRNG boundary | time/random/id contracts; platform fixtures |
| 018 | Typed map/set lookup/`*Free`/semantics; product workloads | collections contracts; product parity gate |
| 019 | Cross-type resource inventory, defer, GC/abandoned, diagnostics | resource contracts; resource types aggregate |
| 020 | CLI **contracts** (argv/help/overlay/exit/completion) + tool fixture | CLI contracts; `testCliCompilerToolFixture.vj` |
| 021.1–021.3 | Contract lane, three product users, naming/editor/fmt/docs/parity | Stage Two aggregate scripts |

Aggregate proof lanes:

- `python3 scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py` (43 checkers)
- `./scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh`
- `./scripts/checks/stages/check_vj_stage_two_tooling_parity.sh`

## Explicitly deferred (not Stage Two acceptance)

Post–Stage Two ownership for these rows is governed by the stdlib layering
triage (L0–L4), not by reopening `VJLANG-LT-011`…`021`:

- Owner plan: [`vj-language-stdlib-layering-deferred-triage-2026-07-30.md`](vj-language-stdlib-layering-deferred-triage-2026-07-30.md)
- `VJLANG-STDLIB-LAYER-003` complete (003.1–003.4): Driver SPI, public
  `DbPool`/`DbStatement`, SQLite-only L3 + fictional SPI fixture, and docs
  that classify PostgreSQL/MySQL as ecosystem / L4 behind the SPI
- `003.1` evidence: `docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md`, `scripts/checks/language/check_vj_database_driver_spi_contract.py`
- `002.6` evidence: `scripts/checks/language/stdlib/check_vj_std_math_prng.sh`, `scripts/checks/language/stdlib/check_vj_std_crypto_random_bytes.sh`
- `002.5` evidence: `scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh`
- `002.1` evidence: `scripts/checks/language/stdlib/check_vj_std_args_exit.sh`
- `002.2` evidence: `scripts/checks/language/stdlib/check_vj_std_log.sh`
- `002.3` evidence: `scripts/checks/language/stdlib/check_vj_std_fs_handles.sh`
- `002.4` evidence: `scripts/checks/language/stdlib/check_vj_std_bytes.sh`
- Database policy: language owns Driver SPI + shapes; SQLite stays the only
  in-tree reference backend; PostgreSQL/MySQL drivers are **ecosystem / L4**,
  not stdlib implementation debt.

| Item | Why deferred | Layer / future owner |
|---|---|---|
| Public `std.fs` open file/dir handles | **Shipped** — opaque file/dir handles, incremental I/O/enumeration, idempotent close | **L1 done** — `VJLANG-STDLIB-LAYER-002.3` |
| Filesystem-aware `resolveWithin` / symlink resolve API | **Shipped** — `std.path.resolveWithin` / `resolveSymlinks` | **L1 done** — `VJLANG-STDLIB-LAYER-002.5` |
| Public `std.log` implementation | **Shipped** — `stdlib/std/log.vj` over logging contracts | **L1 done** — `VJLANG-STDLIB-LAYER-002.2` |
| Public `std.args` / `std.process.exit` | **Shipped** — `args()` + `process.exit` + declarative parse/help/nested CLI | **L1 done** — `VJLANG-STDLIB-LAYER-002.1` + `VJLANG-CWAVE-001` |
| Nested CLI command trees deeper than one level | **Shipped** under `std.args` parse/addCommand | **CWAVE-001 complete** — `vj-language-c-class-followup-2026-07-31.md` |
| Fish/PowerShell shell completion | First wave is bash/zsh data/emitters only | **L4** tooling — out of language queue |
| Combined short option clusters (`-abc`) | **Shipped** under `std.args` parse | **CWAVE-001 complete** |
| PostgreSQL/MySQL `std.db` drivers | **Not language TODOs** — URL prefixes reserved; in-tree registers SQLite only; out-of-tree SPI proven by fictional fixture | **L4 ecosystem** behind shipped **L2 Driver SPI** — `VJLANG-STDLIB-LAYER-003` complete; implement only as packages/FFI |
| Public `DbPool` / public prepared `DbStatement` | Shipped via `std.db` pool/statement APIs (003.2) | **L2 closed** — `VJLANG-STDLIB-LAYER-003.2` |
| TOML/YAML/INI / `std.config` module | Rejected as Stage Two identity | **D non-goal** / L4 packages only |
| First-class `Bytes` / binary module | Shipped via `std.bytes` (002.4) | **L1 closed** — `VJLANG-STDLIB-LAYER-002.4` |
| IANA timezone database | Local/UTC C library zone only | **C** optional data package |
| Public seeded PRNG in `std.math`/`rand` | Shipped: `std.math.seed`/`random`/`randomInt` + `std.crypto.randomBytes` | **L1 closed** — `VJLANG-STDLIB-LAYER-002.6` |
| Typed collection `for-in` syntax sugar / typedVec | Library iteration **proven** (`typedMapEntries` / `typedSetValues` + `for-in`); syntax/typedVec still rejected | **CWAVE-003 complete** (library); syntax remains **`042` proposal-gated** |
| Unified `Resource` type / global `resource.close` | Rejected in 019 | **D non-goal** |
| Opt-in `closeOnCancel` for task-captured handles | **Shipped** — `std.task.spawnOpts`; default retain-not-close unchanged | **CWAVE-002 complete** |
| HTTP as language identity / interchangeable with `std.socket` | Explicitly rejected | **D non-goal**; HTTP stays L4 |
| `async`/`await`, channels, actors, `Task<T>` syntax | Stage One deferred; still deferred | **D** — `042` proposal after library-first failure |

## Acceptance claim (honest)

1. Stage Two productization is accepted for the **covered** rows above.
2. Deferred rows must remain documented as deferred; they are not partial
   claims of shipping.
3. Server, game, and tool products can use the covered public `std.*` modules
   with no private duplicate libraries for those capabilities.

## Verification

`scripts/checks/stages/check_vj_stage_two_coverage_deferred_matrix_contract.py` verifies this
matrix document against the Stage Two aggregate gates and key deferred phrases.
