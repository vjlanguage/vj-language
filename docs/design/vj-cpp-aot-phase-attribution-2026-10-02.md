# AOT Compilation Phase Attribution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: diagnostic evidence; not a performance acceptance score.

Six ordinary source application runs (three at 10,000 requests and three at 120,000, concurrency 16) validated 390,000 response bodies and headers and exited normally. Five C++ backend/executor component pairs passed, and the instrumented AOT product used the guarded ReleaseFast product build. Only native_program.cpp was instrumented; Rust/Cargo remained unchanged. The optional phase timer did not alter target policy, admission or generated code.

| Phase | Median compiler CPU ms | Observed range ms | Median share of whole-job CPU |
| --- | ---: | --- | ---: |
| cfg_view_copy | 0.266 | 0.260–0.271 | 0.03% |
| checked_validation | 0.638 | 0.607–0.649 | 0.08% |
| llvm_ir_and_wrappers | 12.403 | 11.981–12.737 | 1.50% |
| machine_codegen | 743.290 | 731.950–767.555 | 90.94% |
| materialization_and_publication | 5.529 | 5.186–5.925 | 0.68% |
| module_verification | 4.600 | 4.496–4.823 | 0.56% |
| object_emission_setup | 18.380 | 18.064–19.577 | 2.26% |
| object_flush | 1.225 | 1.076–1.331 | 0.15% |
| object_read_and_admission | 2.828 | 2.602–3.130 | 0.35% |
| publication_setup | 6.135 | 5.782–6.840 | 0.75% |
| safepoint_analysis | 1.361 | 1.347–1.378 | 0.17% |
| target_setup | 2.116 | 1.995–2.262 | 0.26% |
| temporary_object_creation | 4.206 | 4.084–4.328 | 0.51% |

Machine code generation accounts for approximately 91% of compiler-thread CPU in these runs. Target setup, CFG copying/validation and object materialization are individually small. This identifies the largest compiler cost, not the complete request-path root cause. Timed load CPU and compiler job CPU use different intervals and must not be subtracted. Machine code generation includes target instruction selection, register allocation, machine optimization and object emission; these subpasses are not yet separated.

The source AOT worker declares a FAST symbol session, but compile_impl creates an object target machine without selecting that session policy. The IR compiler honors FAST while the object path uses the target builder default. A candidate will make object emission respect its declared session policy; standalone optimizing object emission remains distinct. Potentially worse generated code must be evaluated with equivalent short and longer workloads before retention.

The [LLVM code generator](https://llvm.org/docs/CodeGenerator.html) describes target selection, register allocation and machine emission costs. [V8 Sparkplug](https://v8.dev/blog/sparkplug) illustrates a fast initial compiler followed by optimizing tiers; its direct architecture-specific emitter trades compilation speed for optimization opportunities and maintenance effort. VJ will first evaluate its existing explicit FAST policy rather than claim that LLVM None reproduces Sparkplug or that diagnostics prove end-to-end gains.

All phases are disjoint; per-job profile includes additional copy/setup/teardown and instrumentation overhead. Missing clocks remain null. Phase timers write on the compiler worker, so I/O perturbation and scheduling variation remain possible. Review found no blocking owner/TLS/unwind issues. Source snapshots and hashes retain the instrumented revision; production instrumentation is removed after terminal measurement and checked against the accepted shared-symbol source identities.
