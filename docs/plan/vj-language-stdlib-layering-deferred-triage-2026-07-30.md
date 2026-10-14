# VJ Standard-Library Layering and Deferred Triage

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Status:** Complete — `VJLANG-STDLIB-LAYER-001`…`003` closed; promoted
C-class follow-ups closed under `vj-language-c-class-followup-2026-07-31.md`  
**Scope:** Post–Stage Two / post–`VJLANG-LT-045` language-stdlib work only  
**Authority:** Does not reopen completed `VJLANG-LT-011`…`021` acceptance.
It triaged deferred rows and froze language versus ecosystem ownership.  
**Process:** New syntax still requires
`vj-language-change-proposal-process-2026-07-30.md` and the foundation change
gate. Further library/API work needs a new owner task or accepted `042`
proposal.

## 1. Product problem

Stage Two accepted a covered `std.*` surface and an honest deferred matrix.
That matrix still reads like a flat backlog, which invites two failure modes:

1. Treating every deferred row as “language must implement” (for example
   shipping PostgreSQL and MySQL inside `std.db`).
2. Leaving L1 foundation gaps (`std.log`, `std.args`/`exit`, file handles,
   `Bytes`) as soft debt while debating syntax and every database driver.

Mature languages do not put thousands of database drivers in the language
core. They freeze a thin connection/query/result contract (and often a driver
SPI), keep at most one reference backend for testing, and leave vendors to
the ecosystem.

## 2. Layering contract (L0–L4)

Compare Java / Go / Swift / TypeScript–Node:

| Layer | Role | Java | Go | Swift | TS/Node | VJ target |
|---|---|---|---|---|---|---|
| **L0** | Runtime: values, errors, GC, concurrency primitives | JVM | runtime | Swift runtime | engine | VM + native runtime (already owned) |
| **L1** | Stdlib foundation: files, path, process, time, bytes, random, log, argv/exit, base sockets | `java.*` core | `os`/`io`/`net`/`log`/`flag`/`time` | Foundation core | `fs`/`path`/`process`/`buffer` | Must be language-owned |
| **L2** | Thin SPI / shapes: one abstraction, registration rules, resource/error semantics | JDBC API | `database/sql` + `driver` | protocols / package shapes | mostly community | `std.db` shapes + Driver SPI |
| **L3** | At most one official reference implementation | rarely full DB suite | often none | SQLite often external | none | Keep SQLite as testable default only |
| **L4** | Ecosystem: drivers, ORM, HTTP frameworks, shell plugins, config formats | Maven | modules | SPM | npm | Packages / FFI — not language identity |

**Hard rule:** VJ does **not** implement every database in `std`. Language
work stops at L1 completeness and L2 SPI honesty. L3 remains SQLite-only
unless a later release-owner task promotes an optional package. L4 is never
a silent language debt.

## 3. Triage of Stage Two deferred rows

Source inventory:
`docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`.

### A — L1 language foundation (must do)

| Deferred item | Why language-owned | Mature analogue |
|---|---|---|
| Public `std.fs` open file/dir handles | Streaming IO, long-lived handles, tool pipelines | Go `os.File`; Node `FileHandle` |
| Filesystem-aware `resolveWithin` / symlink resolve | Jail/safety; lexical path ≠ filesystem | `realpath` / `EvalSymlinks` |
| Public `std.log` implementation | Contracts without a shipped module are a product lie | Go `log`/`slog`; Swift `Logger` |
| Public `std.args` / `std.process.exit` | Minimal CLI/tool closure | Go `os.Args`/`Exit`; Node `argv`/`exit` |
| First-class `Bytes` / binary | Shared currency for net/fs/crypto/DB blobs | Go `[]byte`; Node `Buffer` |
| Public seeded PRNG (CSPRNG boundary already recorded) | Reproducible tests, games/sim | Go `math/rand` vs `crypto/rand` |

**Ordered L1 queue (do not skip):**

1. `std.args` + `std.process.exit`
2. Public `std.log` implementation
3. `std.fs` file/dir handles
4. First-class `Bytes`
5. `resolveWithin` / symlink resolve
6. Seeded PRNG surface

### B — L2 thin SPI / shapes (language owns contract; not every backend)

| Deferred item | Language does | Language does **not** |
|---|---|---|
| PostgreSQL/MySQL `std.db` drivers | Freeze Driver SPI + connection/query/result/close/error/resource rules; keep SQLite as L3 reference | Implement PG/MySQL/Oracle/… in stdlib |
| Public `DbPool` / public prepared `DbStatement` | Publish lifecycle, cancel, abandoned cleanup, VM/native parity | Per-backend pool stacks inside the language |

**DB one-liner:**

```text
Language: connection / query / result / error / close / (optional) pool+statement shapes + Driver SPI
Official: SQLite reference backend only
Ecosystem: PG, MySQL, Redis, … via packages / FFI / optional host packages
```

### C — Optional L1 enhancement or L4 (product reproduction + owner task)

| Deferred item | Placement |
|---|---|
| Nested CLI trees deeper than one level; combined short clusters (`-abc`) | **Shipped** — `VJLANG-CWAVE-001` (`std.args` parse/addCommand) |
| Fish/PowerShell completion | L4 / tooling plugins; bash/zsh data model is enough for first wave |
| IANA timezone database | Optional data package; UTC/local+offset stays L1 |
| Typed collection `for-in` / typedVec | Library iteration **proven** (`VJLANG-CWAVE-003`); syntax/typedVec still `042`-gated |
| Opt-in `closeOnCancel` for task-captured handles | **Shipped** — `VJLANG-CWAVE-002` (`std.task.spawnOpts`) |

### D — Explicit non-goals (not language backlog)

| Item | Status |
|---|---|
| TOML/YAML/INI / `std.config` | Rejected as Stage Two identity; L4 only |
| Unified `Resource` / global `resource.close` | Rejected |
| HTTP as language identity / interchangeable with `std.socket` | Rejected; HTTP stays L4 |
| Implementing every database driver in `std.db` | Rejected |
| `async`/`await`, channels, actors, `Task<T>` **syntax** | Reserved; requires `042` proposal after library-first failure (`std.task`, libuv, `std.mailbox`/CAF already exist) |

## 4. Owner tasks

### VJLANG-STDLIB-LAYER-001 — Publish layering triage and reclassify deferred debt

**Status:** Complete for triage publication (this document + matrix sync).  
**Does not** implement L1 APIs; it freezes ownership so later work cannot
treat L4 drivers as language debt.

Ordered subtasks:

- [x] **001.1 Freeze L0–L4 layering** against Java/Go/Swift/TS–Node analogues.
- [x] **001.2 Reclassify every Stage Two deferred row** into A/B/C/D above.
- [x] **001.3 Lock the database policy:** SQLite L3 reference + Driver SPI;
      no in-tree PG/MySQL language commitment.
- [x] **001.4 Publish the ordered L1 foundation queue** (args/exit → log →
      fs handles → Bytes → resolveWithin → seeded PRNG).
- [x] **001.5 Record explicit non-goals** (config formats, unified Resource,
      HTTP-as-identity, syntax until library-first fails).
- [x] **001.6 Sync owning docs:** Stage Two deferred matrix, Stage Five
      next-scope note, and foundation long-term §10 execution pointer.
- [x] **001.7 Add a fail-closed contract checker** for this triage document.

Verification:

```text
python3 scripts/checks/language/stdlib/check_vj_stdlib_layering_deferred_triage_contract.py
python3 scripts/checks/stages/check_vj_stage_two_coverage_deferred_matrix_contract.py
```

Acceptance: deferred rows are owned by layer; PG/MySQL are ecosystem/SPI, not
stdlib implementation debt; L1 queue is ordered and selectable without
reopening Stage Two acceptance.

---

### VJLANG-STDLIB-LAYER-002 — Ship L1 foundation gaps in queue order

**Status:** Complete. All six subtasks shipped with VM/native evidence.
Further L1 gaps require a new owner task or accepted `042` proposal.

Ordered subtasks:

- [x] **002.1 Implement public `std.args` and `std.process.exit`.**
  Evidence: `stdlib/std/args.vj`, `std.process.exit`,
  `scripts/checks/language/stdlib/check_vj_std_args_exit.sh` (VM + native).
- [x] **002.2 Implement public `std.log` against the existing logging
      contracts.**
  Evidence: `stdlib/std/log.vj`, `scripts/checks/language/stdlib/check_vj_std_log.sh` (VM + native).
- [x] **002.3 Implement public `std.fs` file and directory handles.**
  Evidence: `stdlib/std/fs.vj`, `tests/misc/testStdFsHandles.vj`,
  `scripts/checks/language/stdlib/check_vj_std_fs_handles.sh` (VM + native).
- [x] **002.4 Introduce a first-class `Bytes` / binary surface** (or an
      accepted equivalent that retires string/base64-as-binary).
  Evidence: `stdlib/std/bytes.vj`, `tests/misc/testStdBytes.vj`,
  `scripts/checks/language/stdlib/check_vj_std_bytes.sh` (VM + native).
- [x] **002.5 Implement filesystem-aware `resolveWithin` / symlink resolve.**
  Evidence: `stdlib/std/path.vj` (`resolveWithin`, `resolveSymlinks`),
  `src/stdlib/path_resolve.cpp`, `tests/misc/testStdPathResolveWithin.vj`,
  `scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh` (VM + native).
- [x] **002.6 Ship the public seeded PRNG surface** with the recorded
      CSPRNG boundary preserved.
  Evidence: `stdlib/std/math.vj` (`seed`, `random`, `randomInt`),
  `stdlib/std/crypto.vj` (`randomBytes`),
  `tests/misc/testStdMathPrng.vj`, `tests/misc/testStdCryptoRandomBytes.vj`,
  `scripts/checks/language/stdlib/check_vj_std_math_prng.sh`,
  `scripts/checks/language/stdlib/check_vj_std_crypto_random_bytes.sh` (VM + native).

Acceptance: each subtask closes the matching Stage Two deferred row for that
capability without claiming L4 ecosystem work as done.

**VJLANG-STDLIB-LAYER-002 is complete.** All six L1 foundation gaps are
shipped with VM and native evidence.

---

### VJLANG-STDLIB-LAYER-003 — Publish `std.db` Driver SPI and pool/statement shapes

**Status:** Complete. Library/API only; no new SQL dialect syntax.

Ordered subtasks:

- [x] **003.1 Write the Driver SPI contract** (register, connect, bind,
      query/exec, result iteration, close, error codes, resource/GC rules).
  Evidence: `docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md`,
  `scripts/checks/language/check_vj_database_driver_spi_contract.py`.
- [x] **003.2 Publish public `DbPool` and prepared `DbStatement` shapes**
      consistent with existing SQLite ownership rules.
  Evidence: `stdlib/std/db.vj` (poolCreate/Acquire/Release/Destroy/isPool,
  prepare/stmtExec/stmtExecParams/stmtQuery/stmtQueryParams/stmtFree/isStatement),
  `tests/misc/testStdDbPoolStatement.vj`, `scripts/checks/language/stdlib/check_vj_std_db_pool_statement.sh`.
- [x] **003.3 Prove SQLite remains the only in-tree L3 backend** and that a
      fictional/out-of-tree driver can satisfy the SPI in a focused fixture
      without forking `std.db`.
  Evidence: `tests/stdlib/test_db_spi_fixture.cpp` (10 tests: SQLite-only
  init, fictional driver register/connect/prepare/exec/query/transactions/
  bind/error, SQLite coexistence, no stdlib/std/db.vj modification),
  `scripts/checks/language/check_vj_database_spi_fixture.sh`,
  SPI dispatch fix in `include/vj/db.hpp` (`VjDbConnection`/`VjDbStatement`/
  `VjDbResult` headers carry driver pointer), `include/vj/db_sqlite.hpp`
  (`VjDbSqliteConnection.driver` first field), `src/stdlib/db.cpp`
  (connection-header dispatch replaces hardcoded `VJ_DB_SQLITE` lookup).
- [x] **003.4 Update docs and the deferred matrix** so “PostgreSQL/MySQL
      drivers” read as ecosystem work behind the SPI, not language TODOs.
  Evidence: `include/vj/db.hpp` (SQLite in-tree; PG/MySQL prefixes
  ecosystem-reserved), inventory + deferred matrix + language-reference +
  `stdlib/std/db.vj` wording, `scripts/checks/language/check_vj_database_ecosystem_docs_contract.py`.

Acceptance: a third-party driver can be described against the SPI; no PG/MySQL
implementation is required inside the VJ repository for this task to complete.

**VJLANG-STDLIB-LAYER-003 is complete.** Driver SPI, public pool/statement
shapes, SQLite-only L3 proof, fictional SPI fixture, and ecosystem docs sync
are shipped.

---

### Explicitly out of this queue

- Fish/PowerShell completion emitters (tooling/L4)
- IANA tzdata packaging (optional data package owner)
- Typed `for-in` / typedVec **syntax** (library recipe proven in CWAVE-003)
- New `closeOnCancel` behavior beyond shipped `spawnOpts` without a new product reproduction
- HTTP frameworks, ORM, config-format packs
- `async`/`await` / channel / actor / `Task<T>` syntax

## 5. Current execution pointer

1. Treat `VJLANG-STDLIB-LAYER-001` as the published triage authority for
   deferred-row ownership.
2. `VJLANG-STDLIB-LAYER-001` through `VJLANG-STDLIB-LAYER-003` are complete
   (triage, L1 foundation gaps 002.1–002.6, and `std.db` SPI/shapes/fixture/
   ecosystem docs). There is no further unchecked `VJLANG-STDLIB-LAYER-*`
   item in this triage document.
3. Promoted C-class library follow-ups are owned by the unified wave
   `docs/plan/vj-language-c-class-followup-2026-07-31.md`
   (`VJLANG-CWAVE-001`…`003`). **All three are complete** (nested CLI,
   `closeOnCancel`, typed for-in library proof). There is no further unchecked
   `VJLANG-CWAVE-*` item. typedVec / Map-for-in syntax remain behind separate
   `042` proposals. Concurrency syntax is tracked by draft
   `vj-language-prop-2026-07-31-async-await.md` (not accepted yet).
4. Do not start PG/MySQL drivers as language work; they remain L4 ecosystem
   packages behind the shipped Driver SPI.
5. Keep WFC / release / Workflow product queues under their own owner plans.

## 6. Related documents

- Stage Two deferred matrix:
  `vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md`
- Foundation long-term queue (complete through `045`):
  `vj-language-foundation-long-term-tasklist-2026-07-29.md`
- Change proposal process:
  `vj-language-change-proposal-process-2026-07-30.md`
- Stage Five acceptance next-scope:
  `docs/completed/vj-language-stage-five-acceptance-2026-07-30.md`
