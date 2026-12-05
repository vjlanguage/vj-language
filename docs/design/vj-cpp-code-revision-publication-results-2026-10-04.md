# C++ code revision publication results

Status: implemented and component-qualified across all five C++ build flags and
Typed ASan/UBSan. Full product integration and application performance acceptance
remain incomplete.

## Implemented boundary

Typed functions retain their admission layout. Body validation, deferred baseline
completion and continuation source binding use the function's own layout. Strategy
functions retain their admission layout; compiled subsets and asynchronous
completions retain their actual compilation layout. Backend entry selects that
compiled owner's layout, and promotion preserves the installed layout.

`prepare_program_revision` authenticates the exact current program instance and
arena identities, then stages globals, typed functions and selected strategy code
under one owning lease. Rejection withdraws both preparations. Commit publishes
reserved global storage followed by code metadata without execution. New globals
start uninitialized. Metadata tables use geometric capacity growth. Committed
strategy preparations release their guard without clearing a successor's guard
when later destroyed.

[Design and mature-mechanism comparison](vj-cpp-code-revision-publication-2026-10-04.md).

## Validation scope

The new fixture exercises a rejected invalid global operation, wrong arenas,
foreign and skipped layout revisions, abandonment and retry, pending old execution
rejection with untouched outputs, two successive global/code publications, old
activation execution, new-to-old calls and non-replayed initializer effects.
It checks scalar unaligned `new` on the publishing thread during both commits;
array and aligned allocation are not intercepted. Worker allocations are outside
that check.

Tiered and Trace additionally compile a supported scalar new-to-old subset and
execute its old callee across another publication. Their global-access functions
remain on ordinary checked execution under the current eligibility contract.
Native uses its actual shared continuation owner, not `StrategyCallExecutor`,
which is intentionally absent from that execution library. AOT uses its normal
continuation catalogue for this fixture. The fixture is hand-built checked CFG;
it does not qualify source admission, REPL, debug or ordinary product cutover.

## Completed validation

The final acquisition executed 48 guarded commands: six fresh CMake configurations,
six builds and 36 test executions. Every command succeeded, every guarded child was
reaped, every child process group exited, and the pinned project source remained
unchanged during acquisition.

| Build flag / configuration | Test executions | Result |
|---|---:|---|
| `cpp-typed-slot-interpreter` | 6 | Pass |
| `cpp-native-baseline` | 7 | Pass, including full Native baseline fixture |
| `cpp-tiered-jit` | 7 | Pass, including actual scalar subset compilation |
| `cpp-trace-jit` | 7 | Pass, including actual scalar subset compilation |
| `cpp-whole-program-aot` | 6 | Pass |
| Typed ASan/UBSan | 3 | Pass: instance allocation failure, accepted layouts, code revisions |

All ordinary configurations use Release mode and Apple Clang on macOS ARM64.
Native, Tiered and AOT use the installed LLVM 22.1.8 CMake package. Commands,
minimal environments, per-command stdout/stderr, process receipts, source copies,
CMake caches and executed-binary hashes are archived. Compiler-emitted repository
dependencies are recorded separately; unpinned bytes were observed after acquisition.
SDK, toolchain, vendor and dynamically loaded library completeness remain unqualified.
This component capture is not a sealed release or application performance experiment.
Vendored compiler warnings are retained; successful commands do not mean warning-free
builds.

[Acquisition summary](../plan/evidence/cpp-code-revision-publication-final-2026-10-04/summary.json) (unavailable).
The 44 pinned Rust/Cargo files under `engine/` remained unchanged; verification
is recorded separately and does not inventory new unlisted files. No Rust implementation was changed for this work.

## Acquisitions

- [Final source-bound acquisition](../plan/evidence/cpp-code-revision-publication-final-2026-10-04/commands.json) (unavailable): completed successfully; the summary, command receipts and per-binary manifests are the authoritative component evidence.
- [Initial rejected capture](../plan/evidence/cpp-code-revision-publication-2026-10-04/rejection.json) (unavailable): Native fixture referenced the absent strategy executor and failed to link. Review also identified exact-size global metadata growth and an ineligible Tiered/Trace compilation assertion. Production growth and fixture boundaries were corrected.
- [Second rejected capture](../plan/evidence/cpp-code-revision-publication-reviewed-2026-10-04/rejection.json) (unavailable): new Typed fixture attempted to create an async child for a synchronous reader. The interface correctly rejected it. A checked async wrapper now calls the synchronous reader; production behavior was not weakened.

Failed captures, commands, source copies, logs and process receipts remain retained.
Their successful narrow gates do not rehabilitate the rejected acquisition.

## Remaining work and performance

Complete frontend declaration ownership and authenticated nominal identity, then
join aggregate descriptors, literals, host bindings and scheduler admission with
this publication owner. Retain the product session and migrate public interactive
and debug routes. Repeat equivalent ordinary-product application measurements
before assigning current startup, throughput, p95, CPU or memory ratios.

All current application performance ratios for this source generation are unknown.
Previous application results retain their own source and binary identities and
must not be transferred to these changed implementations. Full product cutover and
the mainstream-language performance goal remain incomplete. Rust and standard
library redesign are outside this change.
