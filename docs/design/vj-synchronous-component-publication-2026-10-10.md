# Synchronous Component Publication

Status: implemented and verified for the fixed ordinary telemetry workload; overall goal remains open.

## Observed problem

The ordinary telemetry baseline spends 0.641 ms of process CPU per valid response,
approximately 22.38 times the observed Node cost. The function diagnostic in
`../plan/evidence/component-cpu-function-diagnostic-1791580108883686000` identifies
`decodeEvent`, `aggregate`, and `durationNumber` as frequent execution owners.
Instrumented CPU shares are not uninstrumented cost attribution: 37,275,760 clock
reads perturb this acquisition. Instruction counts and the owning source paths
provide structural evidence; product gains require a separate acquisition.

Aggregate completion previously allocated a `ValueConstruction`, allocated its
storage and traversal bitmap, attached a construction root, allocated argument
and output vectors, validated the output on write, validated it again on commit,
copied it into the frame, and detached the construction root. This protocol was
also used for record projections and discriminator tests. Those instructions
cannot suspend, collect, reenter source code, or expose an external effect.

## Mechanism and boundaries

[Lua's interpreter](https://www.lua.org/source/5.4/lvm.c.html) publishes primitive
instruction results into VM registers. [V8's Ignition register file](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/docs/interpreter/interpreter-ignition.md)
likewise belongs to the active frame. The transferable mechanism is ownership of
synchronous results by that frame, rather than an independent transaction per
instruction. VJ retains its canonical multiword shapes and reference validation.

The serialized aggregate executor owns reusable argument and output scratch.
Capacity is reserved from immutable admitted program bounds before effects.
Only instructions handled by the aggregate owner contribute to those bounds;
unrelated call arities and unused shapes do not enlarge scratch capacity.
Every instruction clears logical scratch length. Each borrow is valid only during its synchronous completion and cannot be
consumed afterward, collect, or invoke source callbacks. New heap values are
published before the next collection boundary; heap allocation itself does not
collect. Record and tagged operations use only existing scratch and frame storage.
Array creation/update and string creation still perform necessary value allocation.

Only the aggregate executor can invoke the private synchronous completion method.
It requires the pending aggregate/literal/intrinsic boundary and registered frame.
`ComponentFrame::publish` stages the result, validates shape, discriminator and
references, then atomically marks the destination initialized. Failed validation
leaves the cursor pending and destination unchanged. Successful publication
advances the cursor. Foreign program/root/reference owners remain rejected.
The heap must be bound to the exact reference authority object: matching numeric
arenas, context and validator in a copied authority object is insufficient.

Effectful, suspending, recursive JSON and external Host construction retain their
separate lifecycle protocols. The replaced aggregate construction protocol is
removed; there is no runtime selector or benchmark-specific path.

## Validation and disposition

Tests must cover no C++ allocation for record operations and successful tagged
intrinsics, inactive payload zeroing when scratch is reused, collection immediately
after publication, negative indices, absent optional/payload errors, foreign roots,
and multiword return preservation. Product checks must cover ordinary source and
artifact execution, full pre-effect semantic rejection, HTTP contracts and shutdown.
Uninstrumented real telemetry CPU, throughput, p95, readiness and RSS must be
compared with the pinned previous generation and Node. No predicted speedup is
claimed from the diagnostic percentages.

This core execution change benefits backend and automation workloads by removing
per-instruction temporary ownership. Agents have one publication rule to inspect
and allocation assertions to verify it. It introduces no language feature or
standard-library API. Complexity cost is one private completion capability and
bounded scratch storage; it removes duplicated result construction and validation.

## Verified result

Six normal regression targets and the same six ASan/UBSan targets pass. The
ordinary source/build/artifact and pre-effect semantic checks pass. Three paired
15-second real telemetry rounds were independently replayed and sealed. Ordinary
source CPU is 0.498036 ms per valid response (0.491569–0.499080), throughput is
1,998.309 responses/s (1,993.874–2,027.270), and p95 is 8.606 ms (8.340–8.827).
The previous generation's corresponding medians were 0.641085 ms, 1,546.145
responses/s, and 11.597 ms. This verifies a real improvement from replacing the
synchronous ownership protocol; it does not explain the remaining 17.61× Node
CPU difference or establish the overall performance goal.

See [the current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)
for artifact, Node, startup, RSS, ranges, exact acquisitions and evidence limits.
The intermediate acquisition preceded exact heap-authority review; the final
scores use the generation with that review finding fixed. Mandatory C++ review
approved the final owner gate, scratch bounds and failure publication contract.
