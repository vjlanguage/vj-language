# Allocating execution turn design

## Problem

The component runtime currently returns from `ComponentJobFrames::advance` at
each allocating host operation. `ComponentJobPump` then completes that effect
through the scheduler and re-enters the same frame. A current Blog diagnostic
records 20,023 lower-case operations, 18,368 String concatenations, and 10,050
String splits in 5,000 validated health responses. The repeated scheduler and
typed publication boundary is therefore a product-path cost, not a benchmark
artifact.

## Goal

Execute consecutive admitted operations in one scheduler turn while retaining
the existing ownership, cancellation, and collection semantics. The turn must
stop at an operation that can suspend, escape, invoke an indirect callable, or
require collection after its retry budget is exhausted.

## Chosen boundary

`ComponentJobFrames` remains the sole owner of the active lexical frame. A new
turn executor will receive:

1. the authenticated job handle and current cursor;
2. a scheduler-owned collection callback;
3. the existing host/effect completion callback; and
4. a publication result that distinguishes `Completed`, `NeedsCollection`,
   `Suspended`, and `Failed`.

The scheduler owns the turn guard and remains the only owner allowed to move a
slot between Ready, Running, Waiting, and Retired. The pump supplies effect
implementations but does not obtain frame pointers or publish values directly.

## Invariants

- Every intermediate heap value is rooted by the active frame before the next
  allocation or collection attempt.
- Collection can run only at a declared allocation checkpoint, with the job,
  module, task, environment, and supplemental product roots frozen.
- A collection retry repeats the exact pending operation once; it never repeats
  an already published operation.
- An async host operation, HTTP serve, indirect call, shared-local transition,
  or await ends the turn before ownership can move to another slot.
- Errors settle the producer through the scheduler exactly once and preserve the
  original job identity for the product terminal owner.
- The ordinary source and checked-program `vj run` paths use the same turn
  executor. No benchmark-only entry point is permitted.

## Migration sequence

1. Add the result enum and scheduler-owned turn callback while retaining the
   existing one-boundary path for callers that do not provide a callback. This
   is now implemented by `advance_with_effect`.
2. Move allocating String operations behind the callback and add allocation
   checkpoint tests for success, one collection retry, and terminal failure.
   The product callback now returns to the pump for collection when an
   allocation checkpoint requests a retry, rather than converting that case
   into an execution failure.
3. Move other allocating pure hosts only after their ownership and retry tests
   pass; keep database and HTTP effects explicit until their asynchronous
   contracts are integrated.
4. Remove the old per-effect re-entry from the maintained product path after
   source/program correctness gates pass.
5. Acquire a fresh ordinary source/program Node comparison. Earlier reports are
   not reused because the execution boundary and binary identity changed.

## Acceptance

Correctness gates must cover response equivalence, status and headers, clean
shutdown, allocation failure, collection retry, cancellation, and producer
settlement. Only after those gates pass may a multi-round Node comparison be
used to score startup, throughput, p95 latency, CPU per response, and RSS.

## Follow-up scheduling correction

After the allocating turn removed generic effect re-entry, boundary attribution
showed that the remaining `Yield` events were caused by the product pump's
fixed 256-instruction quantum. The product runtime now uses a 4,096-instruction
quantum while retaining explicit caller-supplied quanta for scheduler tests.
This removes artificial quantum boundaries from the ordinary Blog path without
changing Await ownership, cancellation, collection, or producer settlement.
The semantic Await and Return boundaries remain visible and are the next
architectural target.
