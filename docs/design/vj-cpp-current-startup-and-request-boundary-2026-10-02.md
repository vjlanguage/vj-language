# Current C++ Startup and Request Boundaries

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: current diagnostic and proposed replacement boundary.
No production implementation changed in this investigation.

## Revision and workload

The retained native-root-chain stage contains five ReleaseFast products. Its
7,274 source identities and all retained launcher, compiler, and server binary
hashes were verified after this investigation. Rust was not modified.

Nine ordinary source diagnostic processes each qualified 30 responses with the
fixed 19-path public-read oracle and normal shutdown. Six used startup tracing
alone: three typed-slot and three tiered. Three additional typed-slot processes
used interface and program-preparation instrumentation. A separate tiered
120,000-response run qualified all responses and normal shutdown while sampling
the actual compiler process. Diagnostic durations are not performance scores.

The existing uninstrumented ten-pair-per-strategy comparison remains the current
performance evidence: cold readiness paired ratios are native 1.013, typed-slot
0.825, tiered 1.030, trace 0.995, and AOT 0.998. These are public-read workload
results, not complete application or warm-artifact acceptance. Native, tiered,
and AOT still fail runtime throughput, p95, and CPU gates. See the
[five-strategy report](vj-cpp-native-root-chain-five-result-2026-10-02.md).

## Startup diagnosis

The ordinary C++ command now calls `vj_cpp_product_run` with the checked semantic
session before constructing an entry IRBuilder. `CheckedSourceProgram` directly
constructs the checked executable. Generic IR is absent from all six current
startup traces. The historical 44 ms semantic and 75 ms generic-IR measurements
must not be used to describe this revision.

| Current interval | Typed-slot, three runs | Tiered, three runs |
| --- | --- | --- |
| Complete semantic analysis | 19.544-19.827 ms | 19.321-19.755 ms |
| Direct checked-program construction | 5.884-6.131 ms | 5.783-5.980 ms |
| Typed program preparation | 3.730-4.155 ms | 3.738-3.962 ms |
| Host services setup | 0.472-0.503 ms | 0.458-0.506 ms |

Complete semantic analysis includes dependency preparation. Do not add nested
intervals or subtract separately instrumented runs to predict a speedup.

The three interface diagnostics each admitted 51 modules and 168 edges:

| Dependency operation | Observed range |
| --- | --- |
| Entire graph discovery | 10.311-12.615 ms |
| Module loading within discovery | 5.367-6.431 ms |
| Edge scanning within discovery | 4.084-5.108 ms |
| Canonical resolution within scanning | 3.801-4.791 ms |
| Dependency checking and publication | 9.013-9.059 ms |
| Entire dependency preparation | 19.324-21.655 ms |

Program-preparation instrumentation reported 455 copied/validated functions and
455 root analyses per process: copy/validation 1.262-1.424 ms; root analysis
2.132-2.561 ms; total preparation 3.687-4.303 ms. Root analysis is required
execution metadata. Deleting verification or root analysis without a verified
replacement is not an optimization.

### Remaining graph ownership duplication

`run_prepare_source_interfaces_before_entry` constructs a temporary canonical
path graph and checks dependencies. `CheckedSourceProgram::lower_checked_graph`
then traverses checked sessions and resolves syntax import paths again. A second
loop repeats canonical resolution to recover initialization edges. A ready
module graph is therefore not passed as the authoritative lowering input.

This establishes repeated canonical-resolution queries in the current production
path. Subsequent source inspection found a session resolution table inside
`module_loader_resolve_cache_key`; a repeated query can return without filesystem
access. The complete query cost across graph discovery, semantic imports, and
lowering has not been separately measured. The 3.801-4.791 ms figure covers discovery
only. It cannot be assigned to all three phases or treated as wholly removable.

## Selected next startup replacement boundary

One compilation session should own canonical module identities and ordered,
bound static-import edges. Graph admission resolves identities; checking
publishes complete checked module state; executable lowering consumes those
identities and edges without filesystem resolution or graph rediscovery.

This is a design boundary, not an implemented feature or a gain estimate.

The owner must define:

1. Session-local stable ModuleId and ImportEdge identities, preserving each
   source import location and its original spelling for diagnostics.
2. Loader ownership and lifetime: IDs and module references cannot escape their
   session or be reused after owner destruction, cloning, or rechecking.
3. States for parsed, declarations available, fully checked, and failed modules.
   No checked program can be published with failed or incompletely checked
   transitive imports; all uncalled bodies remain checked before effects.
4. Source-order edges and a defined initialization ordering/cycle contract.
   Re-exports and aliases reference the same canonical owner; private names do
   not leak into another module's scope.
5. Symlink identity, packages, virtual intrinsic modules, self-import errors,
   missing dependencies, and invalid dependency diagnostics at graph admission.
6. Failure atomicity: partial graph/check results cannot be consumed as a ready
   executable graph. External file replacement remains subject to an explicit
   source snapshot contract rather than an unversioned persistent cache.

Before changing the owner, attribute resolver counts and time separately in
admission, semantic import binding, and checked lowering. Preserve current
binaries for a controlled comparison. Then replace the temporary graph and
lowering rediscovery as one component migration. Do not append a permanent
second graph or a resolver memoization side path.

Acceptance requires import/re-export/alias/symlink/cycle/error fixtures, full
static admission before side effects, ordinary application correctness and
shutdown, and equivalent cold readiness, first valid response, sustained
throughput, p95, CPU, and memory comparison. A reduction confined to diagnostic
resolution time is not an end-to-end performance claim.

## Mature implementation comparison

[V8 lazy parsing](https://v8.dev/blog/preparser) avoids generating executable
bodies that are not initially needed and retains scope metadata to avoid
repeated nested preparation. Its preparser validates syntax, which is weaker
than VJ's selected full static checking rule. VJ can borrow authoritative
metadata and delayed executable construction after checking; it cannot copy
V8's admission contract directly. Earlier VJ reachability experiments did not
establish an end-to-end gain, so deferral is not selected again without new
first-request and sustained-load evidence.

[Go's compiler overview](https://go.dev/src/cmd/compile/README) describes several
purpose-specific representations. It does not support declaring every IR
unnecessary. For VJ, the selected principle is checked facts and identities with
one owner, followed by lowering that has a stated purpose. Replacing the entire
compiler or changing its implementation language has no current measured
benefit estimate.

## Request-path evidence remains a separate priority

The current tiered sample visibly reaches root materialization from compiled
entry and vector insertion/allocation from native host root dispatch. Source
inspection confirms a fresh flat root vector at both boundaries. The sample
contains multiple threads, waiting intervals, and unsymbolized generated code;
its counts are not an additive CPU percentage or an explanation of the entire
2.61x CPU/response gap. It does establish that replacing generic IR did not
remove these runtime operations.

A borrowed root-source contract through compiled entry, native frames, host
collection capability, and the collector is the runtime replacement candidate.
It must preserve reentrancy, collection safepoints, captures, task roots, and
standalone embedding behavior. Removing roots merely because the benchmark
host does not collect is not acceptable. Runtime cost attribution and a
controlled comparison remain necessary before claiming a gain.

## Evidence

Raw startup traces and scripts:
`../plan/evidence/cpp-root-chain-current-attribution-2026-10-02-startup-refresh-summary.json`
and `startup-ownership-summary.json` under the same prefix. Preparation TSVs,
individual workload JSON/logs, and the tiered sample and command record are
archived with that prefix. Reproduction scripts expect the retained original
stage layout; copied evidence filenames are not a new runnable product path.


## Subsequent implemented edge boundary and attribution correction

The checked static import table has now replaced both resolver loops in direct
lowering. Its [five-strategy and controlled result](vj-cpp-checked-import-edge-five-result-2026-10-02.md)
does not confirm a readiness improvement or a runtime improvement; all-path
readiness improves modestly in the sampled controlled workload. Direct lowering
still takes approximately 6.1-6.7 ms in new diagnostics. The earlier suspicion
that these repeated queries were the main producer cost is not supported.

The existing session resolver table is an ordinary in-process compiler mechanism,
not a source-free execution artifact or benchmark cache. It explains why repeated
queries did not necessarily repeat filesystem work. Prior wording that implied
otherwise is corrected above. Do not repeat this hypothesis as an established
startup bottleneck or continue optimizing it as the largest cost.
