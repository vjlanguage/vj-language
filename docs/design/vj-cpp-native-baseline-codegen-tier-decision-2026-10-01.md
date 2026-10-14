# C++ native baseline code generation tier

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and scoped acceptance passed; measured short/long runtime tradeoff remains. See the final result.

## Current evidence

The preceding fixed public-read ten-pair comparison places native CPU per valid
response at approximately 3.16 times Node, versus approximately 1.69 for typed.
Separate ordinary-source 200,000-response sampling diagnostics record native
0.1308 ms/response and typed 0.1267 ms/response. They are attribution runs with
sampling overhead, not an interchangeable long-load performance score. Native
sampling includes active LLVM compilation on the async compiler thread while
requests execute. Longer sessions amortize a fixed preparation/compilation cost;
this does not prove that every remaining CPU difference belongs to compilation.

LLVM 18 JITTargetMachineBuilder defaults to CodeGenOptLevel::Default. The native
baseline session currently accepts this default. Tiered compilation also uses
LLVM through standalone CompiledProgram compilation; AOT emits objects with its
own target-machine owner.

## Design decision

The native baseline's explicit program-scoped JIT session selects
CodeGenOptLevel::None. This removes optimizing machine-code passes from this
baseline owner. The existing checked CFG, LLVM verifier, calling convention,
heap/root publication, failure propagation, and callable identity stay required.
No benchmark selector or optional alternate path is added. Tiered and AOT
retain their existing target-machine policies; this is a role-specific change
within the existing five build flags.

The mature mechanism is the separation of fast baseline compilation and later
optimization described by [V8 Sparkplug](https://v8.dev/blog/sparkplug). Sparkplug
uses direct architecture-specific emission without LLVM IR. This experiment
keeps LLVM for portable code generation and measures whether selecting a fast
machine-code tier closes the confirmed CPU gap before committing to a new
architecture-specific emitter. LLVM's explicit
[JIT target machine policy](https://llvm.org/doxygen/classllvm_1_1orc_1_1JITTargetMachineBuilder.html)
is verified against the locally installed LLVM 18 header.

## Ownership and failure model

One native baseline session owns one LLJIT. Host-target detection failure returns
an existing compile diagnostic; no session is published. All modules in that
session receive the same machine-code policy. Source function identities and
compiled ownership maps retain their prior lifetimes. No mixed policy is
installed inside a session. Standalone optimized compilation is not redirected
to the baseline session.

## Acceptance

Review and assertion-enabled native session tests; all five guarded product
builds; ordinary callable/import fixtures; controlled native before/after
comparisons at the unchanged 10,000-response workload and at a separately
recorded longer load. Both runtimes must do equivalent work at each load. New
five-flag final scores must disclose startup, throughput, p95, CPU, memory,
absolute values and variation. Reject this choice if runtime regression outweighs
compilation savings; report inconclusive observations without claiming success.

[Verified result and remaining acceptance gaps](vj-cpp-native-baseline-codegen-tier-result-2026-10-01.md).
