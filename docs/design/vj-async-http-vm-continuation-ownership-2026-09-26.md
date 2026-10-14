# VM-owned HTTP values across async suspension

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Evidence and boundary

The cold source VJBlog HTTP check sends `X-Request-ID: live-health-001` to
`/health`, but the planned async route responds with generated ID `req-4-0`.
The integrated listener and its async frame both read the supplied header.
The loss occurs after that frame enters the VM async handler.

`vj_vm_invoke_async_http_frame_entry_impl` currently discards its value
arguments and constructs direct Request and Response capabilities. Those
capabilities refer to the current owner turn. A handler can retain them in
its parked activation and resume after the turn. The parked activation is a
VM GC root, but that does not extend the borrowed frame's lifetime.

A trial passed native lazy Request and Response objects into the VM handler.
The resumed handler reported `Cannot get field from non-object`, and the
process terminated with a bus error. Retaining the native Request through
the native response lifetime did not help. The native object's compatible
header prefix is insufficient: the VM expects its own full object layout,
lazy-field callbacks, and GC ownership. The trial was removed.

## Mechanism learned from mature runtimes

V8 allocates a heap async-function object with a register array and promise;
the registers remain reachable through that async object while execution is
suspended. Its await continuation resumes the same object. The useful rule
for VJ is that values retained by suspension must be represented and traced
in the execution runtime's own heap, not merely held by a foreign allocator.
See the [V8 async function implementation](https://github.com/v8/v8/blob/main/src/builtins/builtins-async-function-gen.cc).

Go's GC treats goroutine stacks as roots, including blocked goroutines. The
relevant lesson is that parking execution must preserve the exact live value
set until resumption. VJ already copies parked VM values and marks them; the
HTTP boundary must put valid VM values in that set. See
[Go's GC root preparation](https://go.dev/src/runtime/mgcmark.go).

Node associates request-scoped state with asynchronous resources and Promise
chains rather than assuming a callback's synchronous scope persists. VJ's
transport owner must likewise remain associated with the task that resumes
the handler. See [Node asynchronous context tracking](https://nodejs.org/api/async_context.html).

These mechanisms justify ownership and tracing rules. They are not evidence
that any VJ implementation has passed its HTTP contract or a benchmark.

## Chosen value and transport contract

1. The VM async entry creates a VM-owned Request before invoking the handler.
   It copies the borrowed frame's method, URI, query, body, headers, route
   metadata, and transport identity into owned storage. The Request is a VM
   object with the canonical Express declaration identity.
2. The VM creates a VM-owned Response whose `req` field traces that Request.
   It contains status and per-request header state. Application defaults
   remain in the native response owner and are merged at commit exactly once.
   The Response stores server and connection identity, not a raw pointer to
   a stack-scoped frame or a native object.
3. The native response lifetime owns the sink and remains pinned by the async
   task until settlement. Every resumed owner turn restores its response
   scope. A VM terminal must validate the current sink's server, connection,
   and ready state, then commit through that sink on the owner loop. It must
   never submit a second reply through the legacy connection table.
4. The VM parked activation must retain the Request and Response as precise
   GC roots. An active direct HTTP capability must never enter parked values.
   A forced GC between suspension and resumption must leave both objects and
   their owned header bytes intact.
5. Allocation, type resolution, or owner validation failure occurs before
   handler invocation. The native owner then follows one explicit error or
   cancellation path. Rejection, cancellation, shutdown, and HEAD must reach
   exactly one terminal sink state and release the lifetime once.

The ordinary synchronous route may continue using a borrowed frame because
it cannot suspend. The async route pays for ownership promotion only when it
crosses the suspension boundary. This is a design expectation, not a measured
performance claim.

## Implementation order

First, add one VM constructor that takes the validated native request frame
and returns a VM-owned Request. It should reuse the VM's existing lazy
Request source and object layout while making a deep copy of transport bytes.
Second, construct a VM-owned Response with the same transport identity,
status, request root, and owned per-request headers. Do not call the native
lazy-object factory for a VM-owned Request. Third, pass those values to the
async handler and reject direct capabilities at the park boundary. Fourth,
route VM response terminal commits through the current native sink with
identity and state checks. Remove the old direct-capability async handoff
only after the new path passes the contract.

## Acceptance

Run a focused async handler that reads a supplied request header before and
after `await`, mutates status and headers, forces VM GC while suspended, and
returns a body. Include rejection, cancellation, HEAD, and a synchronous
control. Verify status, body, headers, single commit, and lifetime release.
Then run `vjblog/tests/integration/test_public_api_http.sh` on cold source and
validated warm artifact paths. Measure the unchanged ordinary product path
only after both pass. The expected immediate outcome is correctness and
benchmark eligibility; no startup or throughput improvement is claimed.

## Implementation and verification status

The VM async entry now builds VM-owned Request and Response objects from the
borrowed frame. It copies request bytes and route metadata before invoking
the handler, and response terminals validate the active native sink before
committing. The ReleaseFast build completed. With `VJ_RUN_CACHE=0` and
`VJ_RUN_USE_ADJACENT_ARTIFACT=0`, the real VJBlog HTTP integration passed all
reported assertions, including the supplied request ID, response headers,
status codes, error paths, and CORS. The English documentation check passed
for 1,687 files.

The same integration also passed with the ordinary default invocation. Its
successful script run did not retain the selector trace, so this result does
not yet prove that a validated warm artifact was selected.

This is a source-path correctness result. The forced-GC check is now covered
as described below; cancellation and warm-artifact checks remain open. An
earlier async route dispatch run failed to materialize a lazy VM function
under the forced missing-pack configuration. After the compiler and bundle
rebuild, the complete VM/native dispatch check passed five consecutive runs
without HTTP profiling. These runs do not establish the specific cause of the
earlier failure. No performance comparison is accepted yet.

### Parked HTTP continuation under allocation pressure

The focused VM/native HTTP route script now starts a parameterized request
that reads `X-Request-ID` and sets a response header before `await`. While it
is suspended, a second HTTP request constructs and retains 20,000 nested
arrays, keeping the allocation graph observable in both VM and native code.
The VM pressure response reports the GC-cycle delta; the acceptance check
requires a positive delta. The latest ReleaseFast run observed 2 VM GC cycles.
After resumption, the original request returned status 201, body `route-42`,
and the expected parameter header plus matching before/after request-ID
headers. Rejection still returned the expected HTTP 500.

The native lane also passed the same allocation-pressure and continuation
response checks. Its GC-cycle metric remained zero, so this run does not claim
that native execution forced a collector cycle. The test proves VM parked-root
safety during actual collection and VM/native response correctness under
concurrent allocation pressure. Cancellation, HEAD, validated warm-artifact
selection, and the cold-source VJBlog integration remain open. This is a
correctness result, not a performance result.

## Native parity investigation

The native build initially failed while producing introspection metadata.
Closure lowering introduced a native `gep` instruction, but metadata
generation tried to translate the entire lowered IR into VM bytecode. The
native compiler now requests reflection metadata and invocation contracts
without executable VM bodies. The focused async route executable builds with
both native optimization levels 0 and 2.

An earlier build exited with status 139 before listener readiness. LLDB
located the fault in TLS initialization while
the generated `getAsyncRoute` function was executing a route-record loop.
The loop index had reached 522,605. LLDB inspected the Router object and
confirmed that its `count` field is present at slot 1 with the tagged integer
zero. The loop condition nevertheless continues, and out-of-range route-record
reads return null. Generated argument-scope allocation also subtracts stack
space inside this loop, so the invalid loop eventually reaches the stack
guard.

The native LLVM unbox predicates incorrectly included the sign bit in their
quiet-NaN mask. This rejected positive tagged integers during comparison.
The mask now recognizes the positive tagged prefix. A freshly generated
standard-library object at optimization level 3 produced an executable that
served `/async` with HTTP 200 and `ASYNC_OK`, and `/reject` with the expected
HTTP 500. The installed standard-library object still produced the old crash
until the build step stopped consulting VJ's incremental native-object cache.
The ordinary ReleaseFast build now regenerates that object; a regular native
executable served the same responses. The VM/native dispatch check passed
five consecutive runs. Loop-local native argument-scope allocation still
needs a separate bounded-stack design review; the valid route loop no longer
reaches the guard in this fixture.

The fixture now also checks an async parameterized route after an `await`.
The native integrated route plan initially omitted the tail parameter name
for async handlers; the plan now records it for all handler kinds. Both VM
and native execution return status 201 and body `route-42` for this route.
The VM response also includes `X-Async-Param: route-42`. The native response
initially omitted it: the managed Response token stored the new header, but
the source-level `sendText` terminal committed through `std.net.serverReply`
without including that token's header state. The public `setHeader` transition
now updates transport-owned responses through the owner boundary, and the
integrated reply commit includes the active managed token's headers. The
expanded VM/native route check passes, including the status, body, response
header, and rejection assertions.

The expanded fixture exposed a separate VM failure: the lazy bytecode
provider logged successful materialization of
`dispatchMatchedTypedRouteCore`, followed by a false compilation error.
Materialization may append nested closures and reallocate the function table;
the VM had retained a pointer into the old table across the provider call.
It now reacquires the function definition before checking the body state.
The expanded run progressed through VM success and rejection checks after
this correction. This focused pass does not establish forced-GC safety,
cancellation behavior, validated warm-artifact selection, or equivalent
startup and throughput performance.
