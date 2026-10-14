# Tiered Package and Runtime Design

## Correction to the historical strategy model

The former five strategies were introduced as comparative execution
experiments. They must not be interpreted as five mutually exclusive product
backends. Mature runtimes use several execution tiers over one semantic
contract. V8, for example, starts from an interpreter or baseline code and
promotes hot code to progressively more expensive optimizers; the tier choice
is made by the runtime and compiler feedback, not by selecting a different
language implementation for the process.

The old VJ strategy implementations were retired because they had separate
owners and selectors. Their useful mechanisms remain requirements of the new
architecture and will be reimplemented behind one package and runtime
contract.

## VJ package contract

One package must contain or reference these layers:

1. **Semantic interface** — authenticated module declarations, type graph,
   exports, dependency identities, source fingerprints, and compiler input
   fingerprint. This is sufficient to bind imports without reparsing
   dependency bodies.
2. **Canonical checked program** — the application entry, global initializers,
   admitted function signatures, ownership metadata, and checked CFG. This is
   the semantic source of truth for every execution tier.
3. **Baseline representation** — a compact, directly executable form for fast
   startup. The initial implementation may be the checked CFG or a compact
   bytecode encoding, but it must preserve the canonical value and ownership
   model.
4. **Baseline native code** — optional code generated in one linear, low-cost
   pass for functions where native execution repays its compilation cost.
5. **Optimized code** — optional tiered and trace-specialized code keyed by
   validated function identity, type feedback, dependency fingerprints, and
   target ABI. Invalidated code is discarded and falls back to the canonical
   baseline.
6. **AOT image** — an optional fully compiled package mode. It is another
   packaging choice over the same checked program, not a separate language or
   runtime semantic owner.

The package has one manifest, one compiler identity, one value representation,
one scheduler, one garbage-collection contract, and one deoptimization/fallback
boundary. Tier artifacts cannot publish alternate function signatures or host
effects.

## Runtime policy

The ordinary `vj run app.vj` path uses the following policy:

```text
authenticated interfaces
        -> checked program admission
        -> baseline execution immediately
        -> background baseline-native promotion when worthwhile
        -> optimized promotion from stable feedback
        -> trace specialization for proven hot paths
```

An AOT image may skip baseline compilation only when its package identity,
target ABI, runtime ABI, and semantic fingerprints all match. Otherwise the
runtime starts from the canonical baseline. Every promotion is replaceable and
must be safe to abandon; a failed compiler, invalidated assumption, or missing
optional artifact returns to the baseline without changing observable behavior.

## Mapping of the five historical experiments

| Historical experiment | New architectural role | Long-term owner |
| --- | --- | --- |
| Typed-slot interpreter | Correctness fallback and cold-start baseline | Component runtime baseline executor |
| Native baseline | Fast low-cost promotion tier | Component native compiler |
| Tiered JIT | Feedback-driven mid-tier promotion | Unified tier manager |
| Trace JIT | Hot-path specialization with deoptimization | Unified trace compiler |
| Whole-program AOT | Optional checked-program package/image mode | Package builder and artifact loader |

The mapping is conceptual until each tier has one shared representation and
passes the same semantic and lifecycle gates. No old selector or compatibility
adapter is reintroduced.

## Boundaries and invariants

- Semantic admission is separate from executable lowering. All application
  bodies required by the static-checking rule are checked before user-visible
  effects; only the executable closure is lowered eagerly.
- A tier owns code for an immutable checked function identity. It never owns a
  second AST, type graph, scheduler, collector, or host capability registry.
- The scheduler and garbage collector see the same frames and roots regardless
  of the active tier.
- Promotion and deoptimization are safe points. A suspended task can resume
  in the baseline representation without reconstructing language state from
  machine registers.
- Package artifacts are content-addressed by semantic and target fingerprints.
  Stale artifacts are rejected, not silently reused.
- A missing optional tier is normal. A mismatched required semantic interface
  is a startup error or an explicit source fallback according to the package
  policy; it is never treated as valid cached state.

## Migration order

1. Finish the authenticated semantic-interface producer and install it with a
   build-derived compiler fingerprint.
2. Define and serialize the canonical checked-program baseline without
   embedding a legacy backend selector.
3. Route both Express-shaped HTTP and VJ Blog through baseline execution and
   prove identical lifecycle behavior.
4. Add baseline-native promotion using the same checked CFG and frame/root
   contract.
5. Add tiered and trace promotion only after promotion, invalidation,
   cancellation, and deoptimization gates pass.
6. Add AOT packaging as an optional artifact mode and verify ordinary source
   fallback remains equivalent.
7. Only after the complete package/runtime correctness gate closes, reacquire
   cold-source, artifact-start, and steady-state Node comparisons.

## Evidence status

This document is a design decision, not a performance result. The current
semantic pack loader has a fail-closed CLI entry point, but the producer and
installed package are not complete. No Node.js parity claim follows from this
design until each package mode is exercised through the ordinary product path.

## Research references

- [V8: Ignition and TurboFan](https://v8.dev/blog/launching-ignition-and-turbofan)
- [V8: Sparkplug baseline compiler](https://v8.dev/blog/sparkplug)
- [V8: Maglev mid-tier compiler](https://v8.dev/blog/maglev)
- [V8: WebAssembly compilation pipeline](https://v8.dev/docs/wasm-compilation-pipeline)

## Cross-language mechanism selection

The runtime must use the strongest mechanism for each boundary instead of
forcing every problem through the JavaScript execution model. The following
choices are architectural inputs for the replacement implementation.

| VJ boundary | Mature mechanism | VJ rule | Acceptance evidence |
| --- | --- | --- | --- |
| Package interfaces | Go export data and Rust crate fingerprints | Serialize exported types, effects, inline candidates, and dependency fingerprints; decode lazily by symbol | An unchanged dependency is never reparsed or semantically re-owned; a changed fingerprint invalidates the package |
| Cross-package linking | LLVM ThinLTO summaries | Link compact summaries first, then relocate only reachable bodies in parallel; never merge all source trees eagerly | Startup attribution separates summary linking from body lowering and remains stable as dependency count grows |
| Ownership and values | Rust ownership plus Swift `borrowing`/`consuming` | Every frame, host effect, and heap value has one owner or an explicit borrow; copies are visible in the checked representation | Borrow and cancellation tests prove no dangling frame references, hidden copies, or double release |
| Baseline execution | Go's compact package artifacts and JVM interpreter tier | Start from one compact checked baseline that uses the canonical value and root model | Source and artifact lanes execute identical observable behavior without a second runtime owner |
| Tier promotion | HotSpot tiering and LuaJIT trace side exits | Promote immutable function identities from feedback; every optimized path has a deoptimization target in the baseline | Promotion, invalidation, and side-exit tests preserve results, roots, cancellation, and shutdown |
| Allocation and reclamation | V8/JVM generational collection and Go concurrent collection | Separate short-lived task values from long-lived package/runtime values; publish explicit root maps at suspension points | GC stress verifies roots across await, native calls, tier changes, and process shutdown |
| Host effects | Rust `Result` and Go `context` | Host operations return typed success/failure and carry cancellation/deadline state without exception-shaped hidden control flow | Error, cancellation, timeout, and resource-release contracts pass on every execution tier |
| Async state | V8/Node state machines and .NET `IAsyncStateMachine` | Keep async state in a resumable frame owned by the task; synchronous completion remains an inline value path | Await, immediate completion, cancellation, and repeated suspension use the same task/frame contract |
| Toolchain and images | LLVM ThinLTO and Cargo/Go content fingerprints | Build products are keyed by compiler, target ABI, semantic inputs, and dependency identities; stale products fail closed | Rebuild and invalidation tests prove that changed inputs cannot execute an old image |

These references are design constraints, not invitations to copy an entire
runtime. Each mechanism must be implemented behind the single checked-package
and component-runtime owner, then verified with the corresponding acceptance
evidence. A mechanism that requires a second scheduler, value model, frame
layout, or package identity is rejected even if it is locally faster.

## Non-async design rules taken from mature runtimes

Async state is only one part of the runtime contract. The replacement must
also adopt the following cross-language rules for the rest of the system:

| Concern | Mature mechanism | VJ design rule |
| --- | --- | --- |
| Incremental compilation | Rust query keys, Go export data, and JVM class metadata | Cache authenticated semantic summaries and checked bodies independently; a body is rebuilt only when its semantic or dependency fingerprint changes |
| Symbol and type identity | Rust stable `DefId`-style ownership and Swift nominal declarations | Identity is derived from the defining package, declaration name, and source identity; arena addresses and link order never define language identity |
| Intermediate representation | LLVM SSA plus explicit control-flow and debug metadata | Keep one canonical checked CFG; lower it to baseline, native, trace, and AOT forms without creating semantic copies that can disagree |
| Native optimization | HotSpot profiling tiers, V8 Sparkplug/Maglev, and LLVM ThinLTO summaries | Promote by measured feedback and immutable assumptions; every optimized instruction has a baseline deoptimization target |
| Memory and values | Rust ownership, Swift borrowing, and V8 tagged values | Make ownership, borrowing, boxing, and representation changes explicit in the checked frame contract; hidden cross-tier copies are a correctness and performance defect |
| Reclamation | JVM/V8 generational collectors and Go's concurrent pacer | Publish precise root maps at calls, suspension points, and tier transitions; reclamation policy must not depend on which tier currently owns a frame |
| Failure propagation | Rust `Result`, Go error returns, and .NET structured exceptions | Host and language failures are typed terminal outcomes carried by the same frame/result path; no hidden exception-shaped scheduler escape is allowed |
| I/O and scheduling | Go netpoll, .NET work-stealing queues, and JVM safepoints | Separate admission, execution, parking, and completion; bounded queues and explicit backpressure are part of the package/runtime contract |
| Package loading | Cargo fingerprints, Go build IDs, and JVM class-loader verification | Verify producer, target ABI, semantic inputs, dependency identities, and code/data hashes before effects; stale optional code falls back to baseline |
| Observability | V8 tracing categories and JVM JFR event ownership | Every phase records one truthful clock domain and owner; diagnostics cannot write counters into duration fields or create a second execution path |

### Compilation-unit ownership

Feedback is recorded per function, but compiled-code ownership is per checked
program. A hot function may trigger lazy emission of its own entry, while the
catalog, executable-memory manager, invalidation identity, and compilation
lifetime remain shared by that program's tier owner. Creating one native/JIT
owner per function is rejected because it duplicates package-level state and
turns function feedback into repeated program admission. This is the same
ownership distinction used by mature compilation units and code caches.

These rules are implementation constraints for the non-async subsystems. They
are deliberately stronger than “add a cache” or “use native code”: each one
defines an owner, an invalidation boundary, and a measurable acceptance check.
The implementation order is semantic identity and summaries, canonical CFG and
value/frame layout, baseline execution, promotion/deoptimization, reclamation,
then package images and platform release work.

## Artifact boundary audit (2026-10-11)

The current `CheckedProgramArtifact` is a checked-source-table package, not a
whole-program AOT image. Its decoder authenticates the producer identity and
reconstructs `CheckedSourceProgram`; the ordinary product still freezes a
`CheckedComponentProgram` and compiles the native baseline after loading. It
therefore cannot be counted as AOT startup or as the fifth execution tier.

A real AOT tier must publish executable code plus its exact checked-program
identity, target ABI, frame/root maps, host-effect contracts, and invalidation
fingerprints. The loader must either attach that code to the existing
`ComponentExecutionTiers` owner or reject it and use the canonical baseline.
It must not create a second artifact runtime or treat a source-table package as
precompiled code.
