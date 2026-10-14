# Warm-Start Compiler Identity Cost Redesign

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Parallel digest experiment implemented and measured; per-file attribution and the end-to-end performance gate remain open.

## Problem and Evidence

The ordinary `vj run app.vj` selector validates the compiler and runtime
identity by reading both executable files and computing SHA-256 digests. The
full-content check is a deliberate correctness boundary: artifact identity
changes when compiler or runtime bytes change. The first successful identity
is reused by later selectors in the same launcher invocation, but a new
process must calculate it again.

A five-pair ordinary-default warm benchmark used the same VJBlog source and
runtime root, 20,000 requests per process, concurrency four, keep-alive, full
status/body/header validation, and graceful shutdown. All five VJ processes
selected `linked-image` through the default `vj run` path. The Node control
used its eight-worker database implementation and the same three exercised
routes. VJ measured 97.6 ms median to first health response, 16,472 validated
responses per second, 0.109 ms process CPU per response, and 0.444 ms p95.
Node measured 71.7 ms, 30,396 responses per second, 0.0735 ms CPU per
response, and 0.215 ms p95. The route contract was validated on every
response. Node keeps placeholder implementations for routes outside this
three-route workload, so these measurements support only the exercised
workload, not whole-application equivalence.

An isolated warm startup trace from the same default selector recorded:

| Event | Duration or elapsed time |
|---|---:|
| Launcher compiler/runtime identity | 34.99 ms |
| Launcher image admission | 3.65 ms |
| Launcher pre-exec | 39.03 ms cumulative |
| Linked image mapping | 0.018 ms |
| VM creation | 0.165 ms |
| VM bytecode load | 1.995 ms |
| Runtime listener ready | 24.87 ms after runtime trace start |
| First health response | 45.66 ms after runtime trace start |
| End-to-end first health response | 99.87 ms |

The launcher identity duration is not an estimate: it is the ordinary
selector's measured phase. The trace was collected separately from the
untouched benchmark, in an isolated run root containing the already-produced
ordinary cache artifact. It is diagnostic evidence, not timing evidence.
Earlier trace data that reused one trace path across processes was excluded
from this attribution because it mixed events from two process IDs.

The cold source trace provides a separate boundary. Parsing took 0.45 ms,
application semantic-pack admission took 22.73 ms for 27 installed modules,
source-interface preparation took 89.67 ms for 50 project modules, semantic
analysis took 117.74 ms, IR generation 0.78 ms, and bytecode generation 0.89
ms. An opt-in breakdown measured 28.10 ms in the interface graph/load phase,
17.31 ms scanning 112 dependency edges, and 64.84 ms promoting 50 shallow
interfaces. These values identify work to redesign; they do not establish
that interface preparation is redundant. Promotion builds the semantic
owners required by the entry analyzer, and correctness tests must prove any
new ownership boundary before this work can be removed.

## Design Constraints

1. Preserve SHA-256 over the actual compiler and runtime bytes as the
   compatibility identity unless a replacement proves equivalent invalidation
   behavior. A cache ABI bump or version string alone does not satisfy this
   requirement.
2. Keep cold source, warm default image, and any prepared-image build as
   separate products and benchmarks. Never make a special selector the
   default solely to improve a score.
3. Keep source, compiler, runtime ABI, dependency, native-tier, and complete
   manifest validation unchanged. A faster compiler/runtime identity must not
   authorize an incomplete or stale executable image.
4. Keep all application startup and first-request work in the measurement.
   Do not move compilation, route construction, or body materialization to a
   hidden first-request phase.
5. Report the actual source graph used by both runtimes. The current control's
   placeholder routes limit conclusions to the exercised health, posts, and
   metadata paths.

## Parallel Digest Experiment

The two executable digests are independent inputs to one ordered identity.
`include/vj/run_compiler_identity.hpp` now hashes them concurrently on POSIX,
then combines the resulting digests in the same role-labeled order. Windows
and POSIX thread-creation failure retain the prior sequential computation.
The digest algorithm, domain separator, version/ABI fields, output format,
and fail-closed handling of missing or unreadable files are unchanged.

The resulting identity was independently reconstructed from the previous
contract fields and executable byte digests in Python. It exactly matched the
VJ CLI identity (`b6b97f383a44d03873461f5831ed6152a79e4f8b5888b6cd85e3a43ddc0aa1aa`),
confirming that parallel execution did not change the identity byte stream.

The artifact-selection regression passed after the change. It changes a byte
in copied compiler and runtime executables independently, checks that each
mutation changes the identity, and checks that a missing runtime is rejected.
The ReleaseFast binary then completed five ordinary-default warm pairs with
all five VJ processes selecting `linked-image`, validating every response,
and exiting gracefully.

The isolated warm trace measured launcher identity calculation at 21.24 ms,
down from 34.99 ms in the previous build. The launcher pre-exec phase fell
from 39.03 to 25.69 ms. In the five-pair benchmark, median VJ first-health
readiness fell from 97.58 to 84.24 ms while Node measured 77.13 ms in the
current batch. This is a 13.34 ms improvement on the targeted ordinary warm
path; it does not improve the cold-source frontend, and no steady-state
request improvement is demonstrated.

The current batch measured 16,801 req/s for VJ versus 30,943 for Node,
0.1085 versus 0.0730 ms CPU per response, p95 0.473 versus 0.214 ms, and RSS
59.0 versus 182.6 MiB. Warm startup, throughput, CPU, and RSS meet the initial
2x threshold. p95 is 2.21x and fails it. Whole-application equivalence remains
unproven because Node routes outside the measured request set still use
placeholders. Per-file bytes and the separate read-versus-digest CPU cost are
not yet attributed; that measurement is required before selecting another
identity algorithm change.

The complete raw records are linked from the
[current performance evidence](../research/evidence/vjblog-current-performance-2026-09-27/README.md) (retained section unavailable: `parallel-compiler-runtime-digest-experiment-2026-09-27`).

## Remaining Decision Gate

Before any further identity change, measure each executable's size, read time,
and digest time separately on the actual launcher. Keep the exact content
identity contract unless an alternative passes the copied-binary mutation
tests and complete artifact-selection suite. Benchmark the ordinary default
path after each change; do not claim performance from a hash-only microbench.

If parallel hashing does not reduce the 35 ms identity phase enough to close
the warm-start gap, inspect platform-supported executable-integrity records
and their validation guarantees. A build identifier is not automatically a
content digest: GNU `ld` documents that its build ID is not a checksum of the
file. Any alternate identity must still detect the byte-mutation cases covered
by the existing artifact contract, or remain ineligible for ordinary
artifact admission.

The cold-source path remains a different design problem. Its largest measured
front-end term is the 50-module source-interface promotion closure, followed
by entry semantic analysis. First determine why the authenticated
application-level interface pack is not available for this source path, and
whether its current format can carry fully validated export signatures and
dependency API fingerprints without recreating semantic owners from source.
Any proposal must define interface ownership, cross-module nominal type
identity, invalidation, cycles, errors, and publication before changing the
loader. The current format and validation path must be read in full before
selecting a migration.

## Mature-System Mechanisms Reviewed

- Node's module compile cache stores V8 code cache for later module loads. Its
  documentation explicitly separates first-load generation from subsequent
  reuse and limits compatibility to a Node version. It is a useful cache
  lifecycle reference, not proof that an unchecked build tag can replace VJ's
  byte identity.
- V8 startup snapshots serialize runtime-independent state and restore it
  through explicit deserialization callbacks. This supports VJ's existing
  separation of immutable startup state from process resources.
- Rust's compiler query system records a dependency DAG and reuses only query
  results whose inputs remain unchanged. This is relevant to the cold
  interface graph, where module and exported-API dependencies must be explicit
  rather than inferred from a flat source-file list.
- Java CDS maps archived runtime metadata to reduce loading work. The
  application archive targets only the classes actually used, supporting a
  measured startup closure rather than serializing every available library.
- Go specifies dependency-first, once-only package initialization. VJ must
  preserve its own initializer ordering when changing module interface or
  startup-image ownership.

References:

- [Node module compile cache](https://nodejs.org/api/module.html#module-compile-cache)
- [Node V8 startup snapshot API](https://nodejs.org/api/v8.html#startup-snapshot-api)
- [Rust compiler incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html)
- [Java class data sharing](https://docs.oracle.com/en/java/javase/25/vm/class-data-sharing.html)
- [Go package initialization](https://go.dev/ref/spec#Program_initialization)
- [GNU linker build ID](https://sourceware.org/binutils/docs/ld.html)

## Acceptance Evidence

- A changed byte in either compiler or runtime changes the ordinary selector
  identity and rejects the previous image.
- An absent or unreadable compiler/runtime file fails closed.
- An unchanged ordinary invocation selects the complete validated linked
  image before source parsing.
- Cold and warm default runs are measured separately against the same
  exercised Node workload with all responses validated.
- Warm first-health readiness, throughput, per-response CPU, p95, and RSS are
  all within the project performance gate; publish the paired raw records and
  executable/runner identities.
- The source-interface design has focused semantic and invalidation tests
  before implementation status changes.
