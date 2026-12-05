# Architecture and specification source audit

## Current inventory

The Markdown inventory contains 27,460 files totaling 276,025,449 bytes. The claim index covers 936 maintained architecture/spec/reference documents and 25,875 units. Its heuristic triage is 2,857 enforceable and 23,018 judgment candidates; labels do not establish claim disposition. The source ledger records 828 claim dispositions across 569 documents. It covers 531 candidate documents; 405 candidate documents have no reviewed claim. In the design-document subset, 517 of 916 have a reviewed claim and 399 do not.

The per-file inventory and classification are in [`current-inventory.tsv`](current-inventory.tsv). Candidate units and their triage are in [`current-candidates.tsv`](current-candidates.tsv). Source evidence and dispositions are in [`reviewed.tsv`](reviewed.tsv); edit decisions are in [`decisions.tsv`](decisions.tsv).

The instruction inventory contains 177 files: 3 active repository entrypoints, 150 captured evidence copies, 21 vendored files, and 3 generated-output copies. Active entrypoints total 1,370 bytes: root `AGENTS.md` (1,275 bytes), `.github/agents/vj.agent.md` (61), and `.github/copilot-instructions.md` (34). No active repository `SKILL.md` or Cursor rule was found. Full paths and sizes are listed in [`agent-instruction-inventory.tsv`](agent-instruction-inventory.tsv).

## Automated checks and source-backed pruning

`make check-docs-architecture-source-refs` runs six unit cases and checks explicit source-path references in maintained architecture/specification docs; the current corpus passes. `make check-docs-historical-scope` runs the historical-scope regression and local-link checks. The latest run passed with 7,204 local links checked and 2,595 unavailable references labeled. `git diff --check` also passes. The English documentation lint and naming checks cover their declared scopes; root guidance states where those scopes are partial.

The JSON value-representation study now records the checked yyjson-to-VJ codec, its registered fixtures, and the unverified status of the old telemetry census; the codec and duplicate-key targets passed. The route-index owner note now points to the registered matcher and checked-resource targets; both passed on ARM64 macOS Debug/LLVM. The October benchmark archive is absent and does not isolate the index change. The bound-definition report now describes current cache-key owner resolution and drops unavailable 2026 measurement tables. The database dispatch study now points to current source/tests and removes its unavailable timing tables. The former partial EBNF transcription was reduced to a source and gate map; the parser contract passes but does not prove every production body. The registered aggregate-layout publication doctest passes on ARM64 macOS Debug/LLVM; combined scheduler/product publication remains unqualified. The startup clock owner map now links the current trace state, CLI setup, compile events and clock fixture. The lint caught and the audit removed its obsolete launcher pointer. Explicit historical/retired records may retain absent paths. Recent source-backed reductions replaced duplicate implementation prose with current owners and limits. The C++ async continuation and Task registry documents now describe `component-runtime` scheduler and collection owners. The HTTP abort record now reflects cancellation and request removal on transport abort. The nominal recursion record is scoped to Rust/Cargo and explicitly makes no C++ parity claim. Root instructions retain target/workload qualification, acquisition provenance, ownership judgment, and the naming policy outside linted scopes.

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

This is not a complete claim-level audit. 405 candidate documents remain without a reviewed claim, including 399 of 916 architecture/spec design documents. The source-reference lint covers path-shaped code links, not every prose claim. The repository-wide inventories are complete as generated snapshots, but their claim dispositions still require source review. This pass corrected the ordinary `std.bytes` owner, mapped Boolean equality to current CFG admission/transfer/execution, corrected callable-root signature validation against the scheduler source, and reduced the proposed callable ABI pages to current owners. Unavailable October benchmark cohorts are marked historical; checked array iteration and declaration-catalogue ownership now point to current implementation and maintained tests. Direct CFG conversion consumption is implemented, contrary to the old conversion-owner page; unresolved import owners still reject before generic IR emission, while old importer acceptance blockers are stale. Checked function admission and identifier ownership records now distinguish current source contracts from unavailable prototype cohorts. The checked type graph is implemented; component clock sleep now publishes timer-backed Tasks, superseding the old explicit-failure status. The combined program-revision API from an October design is absent under its recorded name, so its old component results are not treated as current qualification. The checked-variant record was source-reviewed and reduced from 149 lines to a current IR/CFG/value owner map. Its focused runtime target failed before test execution because a shared product prerequisite had `std::span` alias mismatches in `component_job_frames.hpp`. The native-image and module-initialization isolated product runs built prerequisites but their wrapper sessions ended without final test output; neither is recorded as passed. The initializer terminal and product prelude records were reduced to source-backed behavior and registered test maps; historical acceptance counts were removed from their active guidance. The allocating-kernel note now follows current bounded admission and scheduler fallback, with unavailable Blog timing claims removed. The duplicate standard-library overview was deleted and its live link redirected to the API source map. Debugger and profiler pages were checked against `std.reflect` declarations, the C++ metadata owners and profile-specific fixtures; stale frame-identity and profiler attribution claims were corrected. Ablation evidence does not generalize beyond the tested Task-settlement change.
