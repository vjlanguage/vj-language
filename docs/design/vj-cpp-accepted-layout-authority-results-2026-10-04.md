# Accepted layout authority: C++ qualification

Status: implemented and component-qualified for all five selected C++ strategies,
with actual Typed ASan/UBSan execution. No complete product cutover or performance
conclusion follows.

## Implemented boundary

Each `ProgramInstance` retains the exact layout objects actually committed to it.
`matches` remains exact current-state identity. Execution uses the explicit
`accepts_code_layout` boundary: matching arenas, no pending global lease, and a
current or recorded accepted layout. Current layout lookup takes a pointer fast
path; retained older layouts use an ordered identity map. Its shared owners prevent
address reuse. Equal slot types, siblings, foreign layouts, abandoned candidates
and initial construction from an expanded layout do not inherit ancestor authority.

Global preparation allocates a private registry node before setting the guard and
reserves slots. Commit merges that node, appends reserved uninitialized slots and
publishes the layout without allocation. The current path has three scalar-new
preparation positions. Failed preparation preserves accepted logical state; an
older committed lease cannot unlock a successor.

Typed execution creation and stepping, scheduler drive preflight, native compiled
program entry, selected strategy dispatch and native context helpers now use
code-layout authority. Pending rejections precede effects, output writes and
scheduler collection/dequeue. They remain retryable after abandonment or commit.
Native global access is restricted to the code's pinned layout slot count. Mixed
accepted-version root frames must share the same instance and arenas, and every
frame is authenticated. All current managed globals are rooted once.

Idle C++ execution and scheduler borrows expose their existing state owner for
future product submission staging. Owners must outlive resulting active leases;
borrowed state must not be mutated while code or the scheduler is driving.
This precondition applies to cached borrows as well.

## Review and failed acquisitions

C++ and generic reviews found no remaining actionable issues after adding typed
step and scheduler drive preflights. Reviewers did not execute the tests.

Three earlier acquisitions are retained and remain rejected as whole captures:

1. Initial qualification was intentionally interrupted after review required the
   typed-step and scheduler preflights. Its build guard exited 143, reaped the
   child and confirmed process-group retirement.
2. The repaired fixture omitted the existing mandatory exact result identity
   table before scheduler creation. The product correctly rejected it. Fixture
   metadata was corrected without weakening runtime admission.
3. Added native execution changed a shared counter used by a later independent
   policy assertion. The added expansion assertion itself passed; the fixture now
   restores the later policy test's original baseline after that assertion.

The final fresh acquisition completed 42 commands and 30 test executions, all
successful. All receipts confirm child reaping and process-group retirement, and
all copied project inputs remained unchanged after acquisition.

| Selected configuration | Executed tests | Result |
|---|---|---|
| Native Release | Instance, allocation failure, layout execution, function append, scheduler submission, full native backend | Six passed |
| Typed Release | Instance, allocation failure, layout execution, function append, scheduler submission | Five passed |
| Tiered Release | Five shared fixtures plus coordinated selected strategy catalogue | Six passed |
| Trace Release | Five shared fixtures plus coordinated selected strategy catalogue | Six passed |
| AOT Release | Five shared fixtures including retained old activation and compiled catalogue gates | Five passed |
| Typed ASan/UBSan | Allocation failure and full layout execution/step/scheduler fixture | Two passed |

Native verifies an already compiled program after global expansion. Tiered and
Trace verify selected dispatch of the retained appended function after expansion.
All five execute the authority and retry fixtures through their selected runtime
build. These are component programs, not equivalent Node applications. Build
warnings remain; success is not a warning-free release claim. Three scalar-new
preparation positions were injected, with unchanged accepted state, retries and
intercepted scalar-new-free idempotent commits. Array and aligned allocation are
outside that interceptor's scope.

3,399 pinned Rust/Cargo files match the prior baseline. The check does not
inventory newly created unlisted files.

[Final acquisition](../plan/evidence/cpp-accepted-layout-authority-final-2026-10-04/) (unavailable)
retains fresh commands, source copies/hashes, environments, logs, ownership receipts
and executed binary identities. Complete SDK, LLVM and vendor inputs are not
qualified; the acquisition is unsealed. Earlier standalone ordinary/sanitizer
instance gates may be cited only in their own scope: a retained comparison shows
the subsequent source change was exclusively the native test fixture, absent from
those compilation inputs. That does not rehabilitate an incomplete capture.

## Cost and remaining product work

Authority retains one map entry per accepted revision and shared immutable radix
paths until instance destruction. It does not copy all preceding global types,
but obsolete revision reclamation needs a separate pinned-code/task lifetime
contract. This is an acknowledged metadata cost, not a measured performance win.

The common product transaction still needs candidate-layout validation for new
functions, per-code-version layout binding, authenticated retained frontend
objects and nominal identities, aggregate/literal and host preparations, scheduler
staging and common publication. Newly compiled bodies using new globals are not
qualified by executing old bodies on expanded storage. Interactive/debug routes
and ordinary equivalent Node applications remain required.

Rust remains outside this work. Current startup, throughput, latency, CPU and
memory ratios for the changed products are unknown. Earlier performance results
remain tied to their original binaries.

[Design and mature implementation comparison](vj-cpp-accepted-layout-authority-2026-10-04.md).
