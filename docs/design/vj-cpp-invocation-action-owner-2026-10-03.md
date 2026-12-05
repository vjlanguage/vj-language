# Shared C++ invocation action owner

Date: 2026-10-03

Status: implemented; all five Debug component suites passed with assertions active. Fixed-workload comparisons are complete; full application parity and causal refactoring gains remain unproven.

## Ownership boundary

`execute_invocation_site` now owns both direct and indirect language invocation. Interpreted checked sites and authenticated compiled invocation actions enter the same owner. The immutable checked instruction retains its target, argument-slot list and result facts; the program retains the function/signature owner. This extraction does not introduce another descriptor table or remove dynamic identity validation.

The owner preserves target resolution, lazy body admission, signature validation, argument conversion, root publication, native-strategy dispatch and fallback, hot async Task creation, closure installation and census scopes. Host-indirect calls retain the checked host result identity and common host service. Existing operation handlers outside invocation remain unchanged.

## Failure and publication ordering

The predecessor advanced the parent's pending result and instruction cursor before constructing and installing the child closure environment. A rejected environment could therefore leave a partially advanced parent. Delaying publication until after environment installation still leaves a possible activation-vector allocation failure before insertion.

The replacement prepares the child and installs captures privately, inserts the complete child, reacquires the parent by its saved index after possible vector relocation, and only then updates the pending result and cursor with nonthrowing operations. No borrowed parent reference is used after insertion. Census scopes retain stable program-owned counter pointers and may finish after relocation.

This ordering preserves parent state when preparation or insertion fails. It does not provide a new public out-of-memory recovery contract; allocation-failure reporting remains the existing runtime's responsibility. Async callback failure likewise retains the existing unpublished-result path.

## Verification scope

The public shared scheduler fixture adds nested-call chains at depths 64, 65 and 129. Every parent consumes its child result and adds one; depth 65 crosses the initial 64-activation reservation, and 129 exercises deeper growth in the current implementation. The fixture qualifies successful relocation and return propagation. It does not inject allocation failure or establish closure-failure recovery, GC safety or generated native invocation coverage by itself.

C++ review approved the extraction, insertion-before-publication ordering and fixture. Exactly two C++ source/test files differ from the preceding action-protocol generation; all other 7,387 source identities, Rust/Cargo and workloads are unchanged. [Retained source hashes and verification evidence](../plan/evidence/cpp-invocation-action-owner-2026-10-03/README.md) (unavailable).

| Policy flag | Debug component checks | Build/test exit |
|---|---:|---:|
| `cpp-native-baseline` | 60/60 | 0/0 |
| `cpp-typed-slot-interpreter` | 58/58 | 0/0 |
| `cpp-tiered-jit` | 60/60 | 0/0 |
| `cpp-trace-jit` | 60/60 | 0/0 |
| `cpp-whole-program-aot` | 60/60 | 0/0 |

The remaining three policies were configured, built and tested serially; all nine commands exited zero. Complete logs and assertion-active flags are retained. These are component suites, not evidence of current ReleaseFast product/source parity or full application AOT.

## Product qualification and current startup attribution

All five ReleaseFast products were rebuilt and retained with binary/resource hashes. Frontend checks, fifteen route checks and 155 ordinary-source gates passed. These gates include uncalled-body rejection, module re-exports, values, database writes, JSON/crypto ingress and compiled-continuation boundaries. They establish the exercised contracts, not complete language/application/platform coverage.

Separate startup diagnostics acquired three paired VJ/Node launches per policy on the unchanged populated nineteen-path public-read workload: 30,000 validated responses and thirty normal child exits. Source cache is disabled; OS caches are not purged. Tracing changes the measured process, so these rows are phase diagnostics, not accepted comparative scores.

| Policy | Dependency preparation | Checked-program lowering | Typed-program setup | Listener ready |
|---|---:|---:|---:|---:|
| `cpp-native-baseline` | 17.191 ms | 5.231 ms | 1.772 ms | 28.748 ms |
| `cpp-typed-slot-interpreter` | 17.033 ms | 5.267 ms | 1.657 ms | 28.492 ms |
| `cpp-tiered-jit` | 16.946 ms | 5.233 ms | 1.769 ms | 28.586 ms |
| `cpp-trace-jit` | 16.949 ms | 5.030 ms | 1.680 ms | 28.363 ms |
| `cpp-whole-program-aot` | 17.203 ms | 5.192 ms | 1.791 ms | 28.808 ms |

Each cell is a three-run median; retained JSON includes min/max. Listener readiness is relative to the child trace origin, not parent-observed first-valid response. `startup.end` follows scheduler execution and is not readiness. Semantic analysis includes dependency preparation; lowering includes function-body lowering; typed-program setup includes strategy eligibility. Do not add these parents and children. Eligibility scans take median 0.094–0.106 ms on the four relevant policies and cannot explain the main observed preparation interval.

A second diagnostic captures complete stdout/stderr for three native runs, each validating 10,000 responses. All six streams closed; byte counts match 846,765 retained bytes. Each run has 53 dependency parse records, 53 module analysis records and 159 semantic-pass records. Profiled totals have medians of 4.167 ms parsing, 0.442 ms module setup and 10.288 ms module semantic analysis. Declaration, type-resolution and validation pass sums have medians of 1.819, 2.384 and 4.925 ms. These pass medians are not an additive reconstruction of the parent median.

Internal validation records cover the 53 dependencies plus the entry. Median total is 5.134 ms, including type computation 2.839 ms, listener traversal 1.163 ms and initialization 0.486 ms. These scopes include profiling/output overhead and do not predict savings. The record count proves three distinct semantic phases per module; it does not prove the same work is redundantly checked three times.

The next startup investigation should trace ownership and reuse of checked type/body facts in dependency validation, with parsing and import resolution as separate costs. Module builtin/setup construction and strategy eligibility are not supported as the dominant cause by these observations. An architecture defect still requires source-level attribution; deleting checking or substituting cached/prepared input is not an equivalent fix.

Formal uninstrumented five-policy read/write acquisition completed on this frozen generation; fixed-workload results and individual failures are recorded below. Full application AOT and valid-artifact hot-start acceptance remain incomplete.

## Remaining gates

- Broaden current product/source acceptance beyond the exercised fixtures; all five ReleaseFast builds, frontend checks and 155 source gates are complete.
- Qualify generated entries and invocation coverage separately from policy flags.
- Implement and verify complete application AOT object/resume entry ownership and compatible artifacts.
- Attribute current cold-source preparation/materialization costs on the ordinary path before selecting further startup redesign. Historical generic-IR timings cannot rank current costs.
- Re-run equivalent ordinary cold/hot startup and read/write comparisons before claiming a performance change. Earlier frozen results remain earlier-generation evidence only.

## Final fixed-workload comparison

The serial five-policy read/write acquisition completed with 13M validated responses and 200 normal child exits. Sixty bootstrap intervals are independently reproduced, and frozen source/product/resource hashes match. [Complete absolute values, distributions, ratios, gates and limits](vj-cpp-invocation-action-five-policy-results-2026-10-03.md). Complete application differential parity, full AOT and valid-artifact startup remain open; no causal gain from this refactoring is established.
