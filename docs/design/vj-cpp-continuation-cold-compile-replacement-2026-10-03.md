# C++ Continuation Cold Compilation Replacement

Status: implemented and qualified for native ARM64 macOS. The design below records the pre-implementation decision. See [verified controls and application results](vj-cpp-continuation-cold-compile-results-2026-10-03.md). Rust/Cargo is excluded; broader language acceptance remains incomplete.

## Measured owner and root mechanism

The [combined compilation timeline](../plan/evidence/cpp-continuation-compile-timeline-2026-10-03/README.md) observes ten synchronous runtime-thread continuation compilations per ordinary process: 27.222–29.939 ms total wall and 5.521–6.135 ms maximum individual call. Between 34 and 50 of the fifty slow requests overlap compilation. These observations establish actual serialized occupancy but do not quantify the benefit of a replacement or exclude background contention and other work.

The predecessor source owner was NativeContinuationCompiler::compile. It created an LLVMContext/Module, built continuation IR, verified it, added it to LLJIT and forced lowering/linking with lookup. Native/tiered first-demand compilation used this path. AOT used a different continuation emitter that directly consumed checked functions through LLVM MC. The repeated generic compiler pipeline was unnecessary for the existing baseline continuation ABI.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) is a reference for direct baseline emission from an already analyzed execution representation. VJ's existing direct emitter already handles the same checked continuation instructions and storage contract; the selected change unifies the production owner instead of creating a benchmark selector.

## Decision and invariants

Replace the single-function LLVM continuation emission method with the existing direct object-catalog emitter for one checked function. Delete the unused continuation LLVM IR builder after component parity. Preserve the hot64 admission point, the same ten requested functions, all static checking, census mode, callback ABI, cursor/phi/suspension semantics, values/root maps, failure sites and program instance identity. Do not move first-request work into later requests or precompile a special artifact.

The compiler accepts a borrowed checked function for synchronous emission only. Generated code retains no source pointers. The existing code owner retains every committed resource tracker through active frames; labels, target encoding, relocation, memory permissions, instruction-cache synchronization and unwind ownership continue through the established MC/object/LLJIT owner. A failed catalog returns no entry and rolls back provisional resources. Source-profile binding remains at the same runtime publication boundary.

The existing direct emitter supports ARM64/x86-64 Mach-O and ELF. Qualification in this work is macOS ARM64 only; other targets remain unqualified. Unsupported targets follow normal compilation failure semantics, not an undisclosed retained LLVM continuation branch.

## Acceptance

Rebuild all five flag-selected C++ policies from frozen inputs. Qualify native continuation actions, census, phi cycles, division/conversions, host boundaries, suspension/resume, malformed inputs, rollback and scalar/source interfaces. Repeat the 175 ordinary-source gates.

Acquire equivalent uninstrumented old/new application controls on retained products to measure causal startup and early-load p95/CPU/throughput effects; separately acquire fresh Node comparisons for every policy. Retain absolute values, observed ranges and paired ratios/intervals. A separate combined observer cohort must show the same requested compilation workload and reduced owner costs. Extended equivalent reads/writes and memory/lifecycle gates remain required for the overall goal. If the direct baseline fails or regresses, keep the evidence and investigate the owning design.
