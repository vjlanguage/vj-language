# Mainstream-Language Goal Audit

## Verdict

The current goal is directionally correct and has a usable performance
acceptance rule. It correctly requires a clean-sheet redesign, semantic
equivalence, ordinary product paths, reproducible Node comparisons, and
root-cause work before optimization claims.

One architectural correction is mandatory:

> The five historical strategies are execution mechanisms that must be
> reimplemented as coordinated tiers over one package and runtime contract.
> They are not five mutually exclusive product backends.

This matches mature runtime design. V8 starts from a low-cost execution tier
and promotes hot code through progressively more expensive compilers. VJ must
make the same separation between semantic ownership and execution tier.

## Requirements that remain valid

| Requirement | Verdict | Clarification |
| --- | --- | --- |
| Greenfield architecture | Valid | Retire old owners and selectors; preserve useful mechanisms only through new contracts. |
| Correct, general, maintainable language | Valid | Semantic behavior and lifecycle contracts precede speed claims. |
| Ordinary `vj run app.vj` | Valid | This is the source-cold entry contract, with runtime tier promotion inside it. |
| Node-class startup and runtime | Valid | Measure source-cold, checked-artifact startup, and steady state separately. |
| Two-times initial threshold | Valid | Apply independently to startup, p95, CPU, and memory; throughput remains a separate 0.5x floor. |
| Reproducible evidence | Valid | Pin source, package, build identity, target, workload, and response validation. |
| No benchmark before correctness | Valid | The complete package/runtime gate must pass first. |

## Missing requirements to add

### 1. Package and tier contract

The package must define one canonical semantic identity and may contain:

- authenticated semantic interfaces;
- the checked program and executable closure;
- a compact baseline representation;
- baseline-native code;
- optimized or trace-specialized code;
- an optional whole-program AOT image.

Every optional tier is keyed by semantic, compiler, runtime, target, and ABI
fingerprints. A stale tier falls back to the baseline; it cannot change
language semantics.

### 2. Shared runtime ownership

All tiers must share the same value representation, scheduler, GC roots,
host-capability registry, cancellation model, and shutdown protocol. A tier
must not create a second VM, collector, scheduler, or semantic type graph.

### 3. Promotion and deoptimization

The runtime must specify when code is promoted, which feedback is trusted, how
compiled code is invalidated, and how suspended tasks resume in the baseline
representation. Promotion failure must be observable as a safe fallback, not
as a semantic difference.

### 4. Package-mode acceptance

The final gate must cover at least:

1. source-cold `vj run app.vj`;
2. normal checked-program artifact startup;
3. baseline execution;
4. promoted native/optimized execution;
5. optional AOT startup;
6. invalid or stale artifact fallback;
7. cancellation, errors, host effects, and clean shutdown in every mode.

### 5. Goal language that must be avoided

The goal must not say that all five strategies are separately selected
production backends. That wording would preserve the architecture that the
redesign is meant to replace and would make Node comparisons measure selector
choice rather than one coherent runtime.

## Corrected goal statement

Bring VJ to mainstream-language level by replacing the legacy architecture with
a unified compiler, package, and runtime system inspired by mature tiered
runtimes. The system must preserve one checked semantic program and one runtime
ownership model while supporting fast baseline execution, native/optimized
promotion, trace specialization, and optional AOT packaging. In equivalent,
reproducible workloads, ordinary `vj run app.vj` and normal checked artifacts
must meet the separately reported Node.js startup and steady-state thresholds:
latency, CPU time, and memory no more than 2x Node.js, and throughput no less
than 0.5x Node.js. No metric may compensate for another, and no result is valid
until package, tier, fallback, lifecycle, and response semantics are verified.

## Current evidence status

The component runtime owns the current representative product path, and the
CLI has a fail-closed semantic-interface loading boundary. The producer-side
semantic package, shared baseline artifact, tier promotion, deoptimization, and
package-mode gates are not complete. Performance fields for the replacement
generation therefore remain unknown.

## References

- [V8: Ignition and TurboFan](https://v8.dev/blog/launching-ignition-and-turbofan)
- [V8: Sparkplug](https://v8.dev/blog/sparkplug)
- [V8: Maglev](https://v8.dev/blog/maglev)
- [Tiered package and runtime design](vj-tiered-package-runtime-2026-10-11.md)
