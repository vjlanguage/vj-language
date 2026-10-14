# VJ Language Foundation Stage Five Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Scope:** `VJLANG-LT-038` through `VJLANG-LT-045`  
**Acceptance owner:** VJ Language Foundation long-term task list  
**Owner task:** `VJLANG-LT-045.5`

## Result

Stage Five is accepted for release/ecosystem/language-evolution governance:

1. Public CLI inventory and smoke (`038`)
2. Host-local clean-environment installation evidence (`039`)
3. Minimum package ecosystem without public registry claims (`040`)
4. Product documentation + claim wall (`041`)
5. Language change proposal process tied to the foundation change gate (`042`)
6. Compatibility/migration policy + camelCase fixture (`043`)
7. Continuous quality gate bundle (`044`)

## Evidence commands (`045.1`–`045.4`)

```text
make check-vj-stage-five-quality-gates
```

That aggregate covers clean-install (`039`), Stage Four products (`037`/`045.2`),
CLI/docs/package/compatibility/proposal gates, foundation/syntax contracts,
observability, and the product perf gate.

Focused supplements:

```text
make check-vj-stage-five-cli-inventory
make check-vj-stage-five-clean-install
make check-vj-stage-five-package-ecosystem
make check-vj-stage-five-product-docs
make check-vj-stage-five-change-proposal-process
make check-vj-stage-five-compatibility-migration
make check-vj-stage-four-acceptance
```

## Next bounded language scope (`045.5`)

Stdlib deferred-row ownership after Stage Two/Five is published as the
stdlib layering triage in
`docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md`
(`VJLANG-STDLIB-LAYER-001`). That triage freezes L0–L4 boundaries: L1
foundation gaps are language work; `std.db` grows via Driver SPI + SQLite
reference only; PostgreSQL/MySQL drivers are ecosystem, not stdlib debt.

`VJLANG-STDLIB-LAYER-002` is complete (all six L1 foundation gaps shipped):
`002.1` (`std.args` / `std.process.exit`), `002.2` (`std.log`),
`002.3` (`std.fs` file/directory handles), `002.4` (first-class
`std.bytes` binary surface), `002.5` (filesystem-aware `resolveWithin` /
symlink resolve), and `002.6` (public seeded PRNG + `std.crypto.randomBytes`).
`VJLANG-STDLIB-LAYER-003.1` (Driver SPI contract) is complete
(`docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md`).
`VJLANG-STDLIB-LAYER-003.2` (public `DbPool` / `DbStatement` shapes) is
complete (`stdlib/std/db.vj`, `tests/misc/testStdDbPoolStatement.vj`,
`scripts/checks/language/stdlib/check_vj_std_db_pool_statement.sh`).
`VJLANG-STDLIB-LAYER-003.3` (prove SQLite L3 / out-of-tree SPI fixture) is
complete: SPI dispatch fix (`VjDbConnection.driver` header, polymorphic
dispatch in `db.cpp`), fictional driver fixture
`tests/stdlib/test_db_spi_fixture.cpp`, checker
`scripts/checks/language/check_vj_database_spi_fixture.sh`.
`VJLANG-STDLIB-LAYER-003.4` (ecosystem docs / deferred-matrix sync) is
complete (`scripts/checks/language/check_vj_database_ecosystem_docs_contract.py`).
**`VJLANG-STDLIB-LAYER-003` is complete** (Driver SPI, pool/statement shapes,
SQLite L3, fictional SPI fixture, ecosystem docs). Stdlib layering deferred
triage has no further unchecked `VJLANG-STDLIB-LAYER-*` items.

Promoted C-class library follow-ups under
`docs/plan/vj-language-c-class-followup-2026-07-31.md`
(`VJLANG-CWAVE-001`…`003`) are **complete**. The `042` proposal process is
locked (`make check-vj-stage-five-change-proposal-process`). The active
syntax proposal is
`docs/plan/vj-language-prop-2026-07-31-async-await.md` (**draft** — do not
implement until Status is `accepted`).

Larger additions still reserved behind the change-proposal process:

- `async` / `await` syntax (draft proposal `VJLANG-PROP-2026-07-31-async-await`)
- channels / actors
- advanced type-system features beyond the complexity budget
- public remote package registry / authentication
- graphics/audio/input host backends (`HOST-*`) beyond accepted Phase A evidence

Any such work must enter through
`docs/plan/vj-language-change-proposal-process-2026-07-30.md` and the foundation
change gate. Do not reopen completed Stage One–Four LT buckets without a new
product reproduction and owner task.

## Explicit Non-claims

- Multi-target portable candidate package completion from one host
- GA SemVer stability while `VERSION` is prerelease
- Public hosted registry
- Hard-real-time / FPS guarantees
- Express as language identity

## Stage exit goal check

> Another developer can install VJ, learn the language, build the three minimal
> products, and upgrade without undocumented semantic surprises.

Satisfied with host clean-install evidence, product docs/tutorials, three Stage
Four products under quality gates, package/local-file ecosystem, compatibility
policy, and the proposal/change-gate process.
