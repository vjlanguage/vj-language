# C++ Startup Clock Ownership

Status: five products and 100 ordinary-source gates qualified; 50 diagnostic launches and 500,000 responses acquired. Uninstrumented comparison acquisition is complete: 2,000,000 responses across both profiles.

## Problem and decision

Historical compiler phase durations and benchmark readiness durations have different origins. Subtracting them does not establish loader time. Nested startup owners also previously reused the output stream with different steady-clock origins, making a combined timeline ambiguous.

Retain one steady-clock origin while nested traces share a stream. When a nonempty `VJ_STARTUP_TRACE_FILE` enables tracing, observe compiler-main entry in Unix microseconds. Add process identity, wall observation and entry anchor to the existing `vj.startup.v1` records. Unset and empty paths perform no new wall-clock observation. Preserve ordinary source compilation and complete static checking. This is measurement work, with no performance improvement claim.

## Ownership and lifecycle

The startup trace mutex protects the process anchor and active trace state. The first entry observation wins. Nested states borrow their parent's stream and origin; only the owning state closes the stream. Existing fallback process events retain the same anchor. Separately linked runtime images may have a zero anchor, which means unavailable evidence. The marker API independently checks trace configuration before reading the wall clock.

## Cross-process correlation

A passive benchmark preload observes parent timestamps immediately before and after `child_process.spawn`, on its spawn notification, and on close. It forwards the same arguments and child object. Records are written after close. Each wall observation is bracketed by parent monotonic observations. Node's millisecond wall timestamps impose at least 1 ms quantization uncertainty. Parent monotonic and native steady epochs must not be assumed interchangeable.

Pair the exact application command with its process ID. Validate wall/monotonic drift throughout the captured process interval; reject detected steps instead of reporting a false phase attribution. Cross-process subtraction includes observation uncertainty. Before-spawn to compiler-main is a composite of product selection, process creation, loading and scheduling, not exclusive dyld cost. Spawn notification is a parent event and may follow child-main entry.

This follows the clock-domain separation and explicit synchronization principle documented by [Perfetto](https://perfetto.dev/docs/concepts/clock-sync). VJ does not implement Perfetto's clock graph or claim its synchronization guarantees.

## Acceptance

- Enabled, unset and empty environment modes pass isolated unit checks.
- Nested states use exactly the parent origin and output owner.
- Repeated entry marking preserves the first anchor.
- Five C++ products build and pass ordinary source semantic gates.
- Acquisition authenticates frozen source, binary and installed-resource identities before and after each run.
- Diagnostic response correctness and process shutdown are checked.
- Instrumented observations are kept separate from uninstrumented Node.js performance comparisons.

## Remaining work

Capture repeated ordinary-source launches, including any long tail, with the shared wall anchors. Investigate the largest measured interval before selecting the next compiler or startup architecture change. This diagnostic change does not establish that historical startup tails have been solved.

## Qualified diagnostic observations

The frozen generation contains 7,357 source/build/test/workload inputs, 15 binaries and 109 installed resources. All identities matched before and after acquisition. All 50 launches returned 10,000 validated responses and exited gracefully. Recorded clock samples passed wall/monotonic divergence checks; undetected steps between samples remain possible. Cross-process measurements carry a conservative 2 ms correlation uncertainty. No historical 213/251 ms readiness tail occurred in this batch. This does not resolve those earlier failed rounds.

| Strategy | Health ready median [min, max], ms | Before spawn to main median, ms | Main to listener median, ms | Semantic median, ms | Checked lowering median, ms | Typed setup median, ms |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 51.933 [46.125, 54.439] | 15.284 | 31.574 | 17.475 | 6.085 | 3.914 |
| cpp-typed-slot-interpreter | 51.283 [48.147, 52.428] | 15.293 | 31.352 | 17.453 | 6.159 | 3.825 |
| cpp-tiered-jit | 50.986 [48.671, 52.416] | 15.009 | 31.773 | 17.578 | 6.242 | 3.907 |
| cpp-trace-jit | 51.327 [48.957, 52.129] | 15.182 | 31.980 | 17.613 | 6.162 | 3.927 |
| cpp-whole-program-aot | 51.368 [48.264, 52.349] | 15.392 | 32.029 | 17.677 | 6.199 | 3.982 |

The largest measured in-process stage is complete semantic checking; it includes dependency loading and parsing, so it is not an exclusive type-checker cost. Checked lowering and typed-program setup contribute another approximately 10 ms. Before-main time remains a composite interval. The old generic-IR bottleneck is historical: the current ordinary C++ entry lowers the checked source program directly.

## Next design boundary

Investigate the checked-program owner from module loading through semantic passes and CFG publication. Count duplicate source reads, checks, type construction, symbol resolution and representation conversion before proposing deletion or replacement. Existing evidence shows 53 parses and 159 passes for 53 dependency modules, not repeated rebuilding of every module within one launch. Do not infer a duplicate-check root cause from module count alone.

[Go unified IR documentation](https://go.dev/src/cmd/compile/internal/noder/README) provides a candidate model for checked information ownership. [V8 lazy parsing](https://v8.dev/blog/preparser) demonstrates startup deferral, but its dynamic language contract does not satisfy VJ complete static checking by itself. These are research candidates, not implemented VJ mechanisms or demonstrated savings.

### Candidate: deferred executable bodies after complete checking

The current `CheckedSourceProgram::lower_impl` eagerly lowers every selected canonical function, lambda and global initializer. A V8-inspired candidate is to retain fully checked bodies and lower executable bodies on demand. This preserves complete source checking only if the checked owner retains canonical symbols, types, source locations and AST lifetime until each callable is lowered. It must also preserve startup rejection of unsupported executable constructs: moving those errors after user effects would violate the admission contract.

Before implementation, separate signature/type/layout admission from body emission, prove ownership across closures and async suspension, define single-owner compilation state and failures, and measure both first useful requests and later execution. The observed 6.0–6.3 ms lowering medians are an upper cost bound for this stage, not a predicted saving. A second lazy representation beside the current eager owner would duplicate architecture; any selected design must replace the existing body owner and keep one production path. Complete semantic checking itself remains eager.

### Candidate: one C++ product entry image

Source inspection confirms `src/launcher_main.cpp` forwards C++ products immediately to `vj-compiler` with `execv`; `build/runtime.zig` installs a separately linked launcher and compiler. Ordinary source startup therefore passes through two executable images. This is an observed structural duplication inside the approximately 15 ms before-main interval, not a measured exclusive cost.

Compare a single maintained C++ command entry against the current two-image product. Before changing packaging, move the public compiler-identity command to the owning CLI, preserve no-argument behavior, product identity, resource/provider lookup, signals and command admission, and establish platform behavior. Do not introduce a direct benchmark-only invocation. The ordinary installed `vj` must be the replacement entry. Keep full static checking and compare first useful response and sustained execution as well as startup. The launcher remains historical evidence for other product tracks, not a required C++ layer.
