# Architecture and specification source audit

## Current inventory

The Markdown inventory contains 27,468 files totaling 275,791,544 bytes. The architecture/spec candidate index contains 937 maintained documents and 23,486 extracted claim units. Its categories are heuristic only. The strict claim ledger [`verified-claims.tsv`](verified-claims.tsv) contains 37 exact claim records, each tied to current source or test evidence, across three design documents. **23,449 candidate units remain unverified (0.158% verified).** In the design subset, 3 of 917 documents have been audited claim by claim; the other 914 total 2,481,009 bytes.

[`current-inventory.tsv`](current-inventory.tsv) lists file sizes and scope. [`current-candidates.tsv`](current-candidates.tsv) lists candidate units. [`verified-claims.tsv`](verified-claims.tsv) is the strict claim-level audit. [`reviewed.tsv`](reviewed.tsv) contains earlier document-level disposition summaries; its 879 rows across 560 candidate documents are not counted as claim-level verification. [`decisions.tsv`](decisions.tsv) records edits and pruning decisions.

The instruction inventory contains 177 files: 3 active repository entrypoints, 150 captured evidence copies, 21 vendored files, and 3 generated-output copies. Active entrypoints total 1,370 bytes: root `AGENTS.md` (1,275 bytes), `.github/agents/vj.agent.md` (61), and `.github/copilot-instructions.md` (34). No active repository `SKILL.md` or Cursor rule was found. Full paths and sizes are listed in [`agent-instruction-inventory.tsv`](agent-instruction-inventory.tsv).

## Automated checks and source-backed pruning

This continuation withdrew 16 generic “document inspected” entries from the strict count and audited every extracted claim in three rewritten documents against current source and tests. The current documents are the checked global-access owner map, aggregate ownership-transfer map, and owned type-graph map. Their duplicated prose was reduced. The historical performance acquisition for aggregate transfer is absent, so no present-day allocation or performance benefit is claimed.

`check_architecture_source_refs.py`, `check_historical_doc_scope.py`, and `git diff --check` pass on the current worktree. These checks validate explicit source references, historical labeling/local links, and whitespace respectively; none substitutes for the remaining prose claim review.

## Blinded Task-settlement ablation

The corrected second ablation tested one real Rust Task-settlement change in
three fresh replicates per condition. A received one 5,345-byte formal
verification skill in its initial prompt and had four domain docs available;
B had only the docs available; C had neither. All checkouts omitted the skill
file, and transcripts confirm it was never opened. The root instruction (19,935
bytes), task, code baseline and executable model were otherwise held constant.

| Condition | Replicate scores | Median / 10 | Median reported input tokens |
| --- | --- | ---: | ---: |
| A: skill plus domain docs | 8, 8, 8 | 8 | 650,261 |
| B: domain docs | 8, 8, 8 | 8 | 413,562 |
| C: root only | 8, 8, 8 | 8 | 373,634 |

The preregistered keep threshold was at least +2 median points. Both additions
scored +0, so the four domain docs remain pruned and the Task formal-verification
skill is absent from the checkout. The corpus was 106,287 bytes. Only
`vj-current-state-2026-10-02.md` was directly opened (A3); the agent-first
 direction doc was searched by A3, and the task-execution decision doc by B3.
The async-cleanup-regions doc was never opened or searched. The skill text was
injected only in A and no skill file was opened. Median input-token totals are
usage measurements, not a clean marginal estimate of context cost.

All nine patches compiled and passed TLC invariants, late/duplicate graph
witnesses and the detachment mutation. All nine failed the same isolated Rust
replay because the regression compared complete `RuntimeError` metadata instead
of checking the stable `Cancelled` kind; this limits Rust-quality conclusions,
but did not vary by condition. The judge scored each patch 3/4. The first
attempt is retained but excluded because B/C still had access to the tracked
skill file. The corrected transcript audit, blinded diffs, artifact probes,
scorecard and preregistration are in the [strict report](../task-settlement-context-second-2026-12-05/isolated/strict/report.md).

## Remaining audit work

This is not a complete claim-level audit. Strict verification covers 37 of 23,486 extracted candidate units (0.158%); 23,449 remain. Only 3 of 917 architecture/spec design documents have been reviewed claim by claim. The remaining 914 design documents contain 2,481,009 bytes. Earlier document-level summaries remain useful navigation notes but do not establish these claims against source. The source-reference lint covers path-shaped links only, not general prose claims. Continue by opening each candidate document, matching every factual or normative unit to its owning implementation, type, or test, then recording its evidence and disposition in `verified-claims.tsv` before editing or deleting it.
