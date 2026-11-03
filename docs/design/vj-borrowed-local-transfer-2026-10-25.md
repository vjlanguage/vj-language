# One checked local-transfer contract for native activations

Status: implementation boundary recorded before runtime changes, 2026-10-25.

## Baseline and attribution

Producer `1c173ff55e3f36f079890a31eed26dbca630b4af39aed4cab1f088a839549580`
passes the current 13-role VJ prerequisite. The validated source diagnostic in
`docs/plan/evidence/current-vj-function-cpu-20261025T1/` covers 40 Express and
94 Blog responses. Blog records 10,169 native-call scopes, 101,743,412 diagnostic
CPU ns in that scope, and 9,156 borrowed machine exits at `LOAD_LOCAL`. Express
records 455 such exits. These are diagnostic counts and instrumented main-thread
CPU, not application CPU per response or measured speedup. Phase populations
overlap; neither subtraction nor instruction-share arithmetic is valid.

The x86 emitter already delegates managed local LOAD/STORE to the synchronous
callback. The rooted callback recognizes the exact checked Boundary operation
and invokes `ComponentValueAccess::parallel`. The borrowed callback instead asks
the aggregate operation executor, which rejects Boundary operations. The
eligibility proof admits these local operations, so almost every affected child
immediately leaves its machine activation and re-enters through a rooted frame.
This is a capability mismatch between two callbacks, not an absent emitter or
an unsafe whole-function eligibility decision. Its share of uninstrumented CPU
remains unknown.

## Mature implementation comparison and decision

[V8 Sparkplug](https://v8.dev/blog/sparkplug#defer-to-builtins) uses compatible
interpreter frames and shared builtins to avoid duplicating semantic operations.
[LLVM statepoint semantics](https://llvm.org/docs/Statepoints.html#safepoint-semantics-verification)
make managed-pointer validity across safepoints explicit. These motivate sharing
the existing checked copy with no collection inside the frame borrow; VJ does
not implement a new statepoint model in this change.

The official [baseline compiler implementation](https://github.com/v8/v8/blob/main/src/baseline/baseline-compiler.cc)
also makes this split concrete: `VisitLdar` and `VisitStar` use compatible frame
register operations, while object operations call the shared builtin interface.
VJ retains its stronger staged shape/reference transfer contract rather than
copying V8's tagged-word representation or architecture assembly.

Raw native word copying would create a second managed-publication proof surface.
Rejecting entire callees would retain avoidable dispatch and narrow ordinary
native coverage. Adding another opcode executor, ABI callback or selector would
preserve duplicated ownership. Instead extract the rooted local callback's
authentication and checked transfer into one private helper and use it from both
native activation contexts. The helper remains the sole local-copy contract.

## Invariants, lifetimes, concurrency and failure

- The exact operation pointer, pinned plan, frame owner, checked body and current
  instruction must agree. Only nonshared LOAD_LOCAL/STORE_LOCAL is supported.
  Other Boundary operations and shared locals retain Handoff.
- Derive source/destination from the checked instruction. The existing staged
  `parallel` transfer owns shape, initialization, references and publication.
  No managed payload is copied into a native temporary or independent frame.
- The callback runs on the current job owner thread within its lexical frame
  borrow. It cannot allocate managed storage, collect, suspend or perform host
  effects. Existing source and destination root visibility is retained.
- The emitter still owns budget reservation/refund, cursor advancement, trace
  admission and native exception propagation. Success commits once; Handoff
  retries the same uncommitted instruction; rejection/exception fails through
  the existing channel. No prefix replay or additional semantic entry sample.
- Plan/body/version publication, invalidation and retirement are unchanged.
  There is no new eligibility cache, runtime, scheduler, value model or artifact
  schema. Runtime and serialized code retain the same existing operation fixup.
- ARM and x86 toolchains, caches, artifacts and evidence stay isolated. An x86
  result never qualifies ARM behavior or physical x86 performance.

## Migration and acceptance

First extend the existing real string/record local-copy fixture with an ordinary
nested direct call. Preserve the previous rooted one-step GC/cancellation/peer
cases. The new large-quantum nested call must return the same payload and execute
the borrowed machine body without checked local instructions. Retain the failing
pre-fix test. Existing raw ABI tests continue to cover missing/declining helpers,
rejection, initialization and budget boundaries.

Then extract the shared helper and route both contexts through it. Run the
maintained guarded Linux x86 product, native cursor and code-memory checks, then
repeat the same validated source service diagnostic and source/program/AOT
service correctness. Record fresh producer and package hashes; previous producer
acceptance becomes historical for the modified runtime. Full replacement and
independent performance acceptance remain required.

Backend/automation benefit is native progress through ordinary string and record
parameters. Agent benefit is one copy contract to inspect and repair. Placement
is the core frame owner; complexity is reduced by removing duplicate callback
authentication. Expected numerical improvement, Node ratio and confidence
interval are unknown until equivalent measurements pass.
