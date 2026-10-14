# VJ Call Boundary and Activation ABI

## Decision

`CALL_DIRECT` must not re-prove the static call graph, rebuild a generic
transfer protocol, and enter the scheduler for an ordinary synchronous call.
Those costs belong to publication or tier promotion. The hot path must use a
published call certificate and a reusable activation layout.

The execution model has three explicit tiers:

1. **Checked tier** validates semantics and preserves the complete fallback
   behavior.
2. **Baseline native tier** executes ordinary synchronous calls through a
   certificate-backed activation ABI. It performs fixed slot moves, enters the
   callee body, and returns through a fixed result slot.
3. **Promoted tier** fuses eligible pure call chains or emits direct machine
   calls when profiling proves that promotion cost is justified.

Only calls that can suspend, allocate through an unresolved boundary, cross a
dynamic host interface, or violate the certificate enter the managed scheduler.

## Certificate

At publication, each direct call site receives an immutable certificate with:

- caller and target function identities;
- formal-to-actual slot mapping and exact value-shape identities;
- result slot and return convention;
- activation storage size and reusable frame offsets;
- synchronous, allocating, suspending, and dynamic-effect flags;
- the checked fallback edge.

The certificate is valid only while the published program and host bindings
remain immutable. A program mutation or binding change creates a new
publication generation and invalidates all certificates from the old
generation.

## Activation ABI

The baseline native call owns an activation segment reserved by the enclosing
job. A call does not construct a generic `ComponentTransfer` array, repeat the
static call-graph proof, or grow the frame stack on the normal path. Arguments
are copied directly between certificate-declared slots. The callee receives a
precomputed body entry and returns through the certificate-declared result
slot.

The activation segment is reusable after return. Nested synchronous calls use
contiguous segments with a bounded depth guard. When a call needs a scheduler
edge, the current activation is published once and control transfers to the
managed boundary; resumption continues from the saved certificate cursor.

## Why this follows mature runtimes

Go amortizes stack-growth cost and reuses user-stack storage; V8 separates a
cheap baseline tier from later optimization; JVMs make inlining decisions at
call sites after type information is available. VJ applies the same principles
to its own semantics: prove once, reuse activation storage, and promote only
when measured evidence supports the cost.

## Migration

1. Keep the checked path as the semantic oracle and add certificate generation
   to publication.
2. Replace baseline direct-call dispatch with certificate lookup and reusable
   activation segments.
3. Move synchronous nonallocating body execution behind a stable body-entry
   ABI; retain one managed fallback edge for unsupported operations.
4. Add promoted call-chain fusion only after baseline correctness and
   representative source-cold and steady-state measurements pass.
5. Remove the generic direct-call path after the product entry points use the
   certificate ABI and the fallback coverage is proven.

## Acceptance

For the representative Express and Blog workloads, each migration stage must
preserve response status, body, headers, error behavior, and shutdown behavior.
Evidence must report source-cold startup, artifact startup, steady-state
throughput, p95 latency, CPU per valid response, and memory against the same
Node.js workload. A local dispatch improvement is not a product parity claim.
