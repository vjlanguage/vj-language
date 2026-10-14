# Callable Root Signature Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; focused tests, all-five ReleaseFast application comparisons and controlled retained typed-slot validation completed. Full goal acceptance remains incomplete.

## Current evidence

The retained signal-owner typed-slot binary and Node reference each completed 100,000 qualified responses on the same 19 public-read paths at concurrency 16 during sequential native samples. Sampled timings are diagnostic only. The VJ flat stack table contains execution-loop and host-root publication samples; the native disassembly maps sampled host-root offsets to callable validation. Samples are not CPU percentages and do not establish the complete throughput-gap cause.

`set_scheduler_host_roots` currently scans every program callable signature for each reachable function value, repeatedly invoking `validate_scheduler_callable`. That validator already resolves the value owner, closure generation or program-function tag, function index and its unique signature. The search therefore repeats a known indexed relationship.

## Selected design

One internal resolver owns callable identity validation and returns the owned function signature, or zero for invalid identities. Signature-constrained call validation compares this result with the required nonzero signature. Host-root admission only needs to establish that the resolved signature is nonzero; it does not search all possible signatures. This preserves stale/foreign closure rejection and the existing full reachable-root validation. It changes callable root validation from linear work over the program signature table to indexed resolution.

Ownership, closure generations, scheduler identity, publication transactionality, GC traversal, roots retained until retirement and failures remain unchanged. No benchmark-specific route or alternate execution path is introduced. The same scheduler component is shared by all five C++ strategies.

Acceptance: existing scheduler/host-root tests plus explicit foreign/malformed function root rejection; ordinary full application correctness; new ReleaseFast build identities and equivalent paired measurements before any performance claim. Cold startup construction and runtime CPU/p95/throughput must all be reported.

## Mature implementation comparison

[V8 GlobalHandles](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/src/handles/global-handles.cc) maintains owned handle nodes and separately visits strong roots. [cppgc persistent regions](https://chromium.googlesource.com/v8/v8.git/+/HEAD/include/cppgc/internal/persistent-node.h) expose allocated persistent nodes and root iteration. These mechanisms motivate keeping root registration tied to authoritative identity ownership. They do not imply that VJ can remove its current graph validation: value construction and mutation ownership would need separate evidence before that larger change.

[Matched current diagnostic](../plan/evidence/cpp-signal-owner-request-profile-pair-2026-10-02.json). [Native callable-root disassembly](../plan/evidence/cpp-signal-owner-host-roots-disassembly-2026-10-02.txt).

## Validation result

Focused typed-slot tests and read-only C++ review passed. The five-strategy ordinary application sweep qualified 1,000,000 responses. A ten-pair alternating retained typed-slot comparison qualified 200,000 additional responses and measured roughly 4.96% more throughput, 4.95% lower p95 and 4.65% less CPU per response. [Full data and limitations](vj-cpp-callable-root-five-result-2026-10-02.md). This validates a partial cost reduction, not the complete runtime root cause or overall goal completion.
