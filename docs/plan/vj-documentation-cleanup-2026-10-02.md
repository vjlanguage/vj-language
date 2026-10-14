# Documentation Reconciliation Plan

Date: 2026-10-02
Status: Completed documentation cleanup and audit; see the final report.
Owner: Maintainer of each affected subsystem; cross-cutting product policy follows
[the accepted direction](../design/vj-agent-first-direction-2026-10-02.md).

## Objective and scope

Give readers and agents an unambiguous current entry point while retaining useful
historical evidence. Update incorrect current guidance, label historical records,
and reconcile competing contracts. This plan is documentation work, not authority
to implement new semantics, migrate languages, resume retired queues, or publish.

## Initial findings

| Priority | Files or surface | Finding and required treatment |
| --- | --- | --- |
| P0 | Root README, docs/README.md, docs/design/README.md | Old current-priority labels routed readers to retired release/workflow work. Entry points corrected; linked bodies classified in the complete lifecycle inventory. |
| P0 | AGENTS.md | Add accepted direction and mandatory three-question review. Date-bound summaries replaced by owner-scoped source inspection; historical decisions retained. |
| P1 | docs/design/vj-replacement-implementation-language-decision-2026-09-27.md; docs/design/vj-runtime-architecture-2026-09-28.md; recent vj-cpp-* records | Rust/Cargo selection and implementation snapshots coexist with recent C++ product work. Owners and source routing are reconciled in the current source-state reference; historical results remain scoped. No strategy change inferred. |
| P1 | docs/design/architecture-overview.md; architecture.md; parser/type/IR references | Older architecture is historical; current navigation routes through accepted policy and source-state scopes. |
| P1 | docs/project/RELEASE.md; docs/stages/README.md; docs/plan/vj-product-direction-2026-07-18.md and linked replacement queues | Historical release and roadmap authority removed through explicit applicability notices and corrected entry routes; results and unfinished historical checkboxes retained. |
| P2 | docs/guides/first-time-setup.md; docs/guides/TESTING.md; docs/CONTRIBUTING.md; docs/reference/; docs/features/package-manager.md | Current guides rewritten against owners; old references and examples classified as unqualified historical material. No new execution acceptance claimed. |
| P2 | Component READMEs, website/, examples/, editor documentation | Component snapshots classified; website homepage/roadmap and global historical routing updated and locally verified. No publication. |
| P3 | Remaining project-authored docs and indexes | Navigation consolidated and links reconciled; meaningful historical bodies retained in place without moves or deletions. |

The [complete per-file inventory](../completed/vj-documentation-reconciliation-inventory-2026-10-02.md) and
[final audit](../completed/vj-documentation-reconciliation-audit-2026-10-02.md) record all dispositions.
Vendor and third-party documents are excluded. Evidence archives were preserved.

## Execution batches

### Batch 0: Entry points (completed in this change)

- [x] Record accepted product direction, review criteria, and foundation-first scope.
- [x] Wire the review policy into AGENTS.md.
- [x] Replace misleading root README positioning and correct documentation indexes.
- [x] Expose unresolved architecture authority and implementation-snapshot conflicts.

### Batch 1: Authority and architecture (completed)

- [x] Inventory each P1 document with path, status, scope, owner, conflict, evidence,
      replacement link, and proposed disposition.
- [x] Separate accepted policy, implementation snapshot, proposal, measured result,
      historical record, and unknown state.
- [x] Reconcile Rust/C++ and launcher/build descriptions with direct user decisions,
      current source, and reproducible evidence. Escalate only genuine unresolved
      strategy choices; do not choose an implementation language during cleanup.
- [x] Establish current semantic/architecture references, preserving historical
      meaning with explicit supersession notices and scope.

### Batch 2: Operational guidance (completed)

- [x] Verify build/test/setup commands through their owning scripts and scoped checks.
- [x] Audit example applicability against the available version/path evidence;
      unqualified examples remain historical/scoped, never claimed working code.
- [x] Audit language, package, runtime, platform, and release assertions separately.
- [x] Update component and public-facing documentation without publishing.

### Batch 3: Consolidation and maintenance (completed)

- [x] Check inbound links before moves/removals; preserve redirects or update links.
- [x] Retain meaningful history and evidence; Git history retains previous README text.
- [x] Establish version-bound API/example validation and lightweight link/status checks.
- [x] Record remaining unknowns and the evidence required to close them.

## Acceptance and reporting

For each batch, report files reviewed and changed, remaining conflicts, checks run,
and evidence limitations. Current entry points must not advertise retired queues
as active. Every current capability claim needs an applicable source or reproducible
result; proposals and old successes must not become current acceptance by wording.
Check local links and Markdown whitespace; inspect anchors when modified. Run
product tests only when validating product behavior or examples, using repository
resource guards. Documentation-only checks do not establish runtime correctness.
Do not declare repository-wide cleanup complete until all inventory rows and
public entry points have been reconciled. The user subsequently authorized complete execution. This documentation plan is
closed; language implementation work requires its own task scope.

## Completion evidence

The final audit links the source-state reference, current guides, website checks,
and full lifecycle/link inventory. The embedded maintenance check passes across
all 1,113 project Markdown files at the recorded snapshot. All 904 retained VJ
examples remain unqualified historical/scoped examples; none was promoted to current
verified execution. Source inspection validates the listed operational commands,
not a clean-machine build. Missing historical evidence is documented explicitly.
The cleanup does not select new semantics, a host language, or a deployment model.
