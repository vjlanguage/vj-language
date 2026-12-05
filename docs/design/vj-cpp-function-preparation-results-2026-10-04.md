# C++ function preparation boundary

Status: implemented serialized staging boundary with fresh selected-build
component acceptance for all five C++ strategies. This is not full product integration or a
performance result.

## Owning defect

The function append entry point previously performed validation, code preparation
and immediate publication in one call. A future product submission cannot safely
call this followed by another fallible type, literal, global or host publication:
a later failure would leave the already appended functions visible.

`prepare_program_functions` now returns an owning `PreparedProgramFunctions`
lease. It copies checked bodies, names and signatures, validates targets and
captures, prepares the selected strategy and AOT code, and reserves publication
storage. The candidate CFG tail occupies stable deque storage while a serialized
admission guard prevents execution and catalogue mutation. This is provisional
storage, not an independently usable program revision. The program and borrowed
strategy owner must outlive an active lease. Concurrent use is unsupported.

Destroying an active lease releases private strategy and AOT code before removing
its provisional functions. Accepted metadata and code remain unchanged. Reserved
capacity may grow. Commit publishes pre-reserved metadata and code, releases the
strategy preparation, then releases the program guard. It is idempotent. An old
committed lease cannot block or unlock a later preparation. The existing C append
entry point invokes this same preparation and commit implementation; there is no
second append algorithm or selected runtime.

The commit allocation claim is supported by source review of reserved primitive
appends, noexcept owner/string moves and the strategy commit contract. This turn
has not injected every allocator failure or intercepted allocations during commit.

## Review and acceptance

C++ and generic reviews found no remaining actionable findings after correcting
a retained committed strategy lease. The regression fixture retains a committed
lease across a successor preparation and checks that destroying the old object
cannot release the successor's lock. Reviewers did not execute tests themselves.

The fresh acquisition completed 22 commands: five Release configurations, five
selected builds and twelve test executions. Every command exited successfully,
and every ownership receipt confirms child reaping and process-group retirement.
The copied project inputs were unchanged after acquisition.

| Strategy | Executed component tests | Result |
|---|---|---|
| Typed | Function append, scheduler submission | Passed |
| Native | Function append, scheduler submission | Passed |
| Tiered | Function append, scheduler submission, coordinated strategy catalogue | Passed |
| Trace | Function append, scheduler submission, coordinated strategy catalogue | Passed |
| AOT | Function append, scheduler submission | Passed |

The function fixture covers pending execution/preparation rejection, abandonment,
retry, idempotent commit, retained committed objects, caller-buffer copying,
invalid IDs, reentrant host-call rejection and 512 additions with an old activation.
Tiered and Trace also execute an appended synchronous function through their
selected dispatch and test the coordinated lease lifecycle. These are component
fixtures, not equivalent application benchmarks. Build diagnostics contain
warnings; a successful command is not a warning-free release claim.

3,399 pinned Rust/Cargo inputs match the prior baseline. That check does not
inventory newly created unlisted files.

Fresh selected builds and execution records are retained in
[`cpp-function-preparation-2026-10-04`](../plan/evidence/cpp-function-preparation-2026-10-04/) (unavailable).
The acquisition script, copied project inputs, hashes, command environments,
stdout/stderr, process-group ownership receipts and executed binary hashes are
retained. The capture does not pin all SDK, LLVM or vendored dependency inputs;
it is unsealed and is not a full release qualification.

## Remaining product work

The common submission owner must prepare all remaining catalogues and the
scheduler entry before committing any of them. Authenticated retained frontend
declarations, nominal instantiation issuance, shared aggregate/literal ownership,
host publication and revision authority remain incomplete. Interactive and debug
product routes are not qualified by these component tests. This change does not
establish a new startup or throughput ratio against Node.js. Old benchmark results
belong to their original binary generation.

Backend and automation value: a rejected submission can withdraw checked code
before user effects. Agent value: preparation, publication and execution have
separate observable contracts. Placement: C++ runtime/product infrastructure.
Complexity cost: one serialized owning lease and explicit outlives requirements.
Rust and standard-library redesign remain outside this work.
