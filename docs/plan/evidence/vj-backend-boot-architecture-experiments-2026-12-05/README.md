# Backend architecture comparisons

Owner: bounded backendBoot architecture prototypes. Target: native ARM64 macOS, aarch64-macos.27.2.1...27.2.1-none, selected ReleaseFast LLVM runtime built from bf279113. Retained evidence budget: 4 MiB. No native build or additional target cache is created. Inputs are the VJ fixture, its consumer manifest, the Python driver, the selected runtime and source standard library. Retain source, checked artifact, stdout/stderr, HTTP observations and failed results until the comparisons are accepted.

The comparisons use actual std.httpRouter and backendBoot routing, actual std.httpRouter middleware and a typed route-handler wrapper, and actual Plugin<T> acquisition against a prototype typed lexical registry. Registry code is confined to this evidence directory. Source and checked-program lanes use the same assertions. Route variants run through TCP; plugin variants run in separate processes so failed acquisition needs no unsupported try/catch.

A replaced uncompressed checked artifact may be retired under the build lock only after its retained gzip archive is verified byte for byte against that artifact.

## Observed comparison

The final [run records](run3/results.json) contain eight variants in each lane. Source and checked-program semantic observations agree. Both route variants register the late child after forming the group/mount and before creating the listener. The flat variant retains a child-table lookup and materializes prefixed routes at startup, so the late-registration comparison uses the same startup boundary.

| Prototype and compared contract | Source | Checked program |
| --- | --- | --- |
| Startup-flattened std.httpRouter, first registered parameter before literal | Returns `literal`; order contract fails | Same |
| Startup-flattened std.httpRouter, late child before listening | Returns `late:x`; passes | Same |
| Nested backendBoot, both routing assertions | Returns `parameter:fixed` and `late:x`; passes | Same |
| Existing whole-router Middleware, matched parameter before handler | Parameter unavailable; compared contract fails | Same |
| Typed RouteHandler wrapper, matched parameter before handler | `42` observed before downstream; passes | Same |
| Explicit Plugin<T> parameters, successful nested acquisition | Root/child capability output and reverse cleanup pass | Same |
| Resource-typed scoped lookup, successful nested acquisition | Local override, parent capability and reverse cleanup pass | Same |
| Explicit Plugin<T>, failed child acquisition | Exit 1, original SQLite diagnostic, root cleanup once | Same |
| Resource-typed scoped lookup, failed child acquisition | Exit 1, original SQLite diagnostic, root cleanup once | Same |

Successful plugin traces are `start:root`, `start:child`, `use:root|child`, `stop:child`, `stop:root`. Failed child acquisition traces are `start:root`, `start:child`, `stop:root`; no child capability was published. Starts and cleanup suspend through real VJ Tasks. Route observations use independent TCP requests; plugin failure uses a real failed SQLite open.

## Decision and authority

**Experiment:** the existing indexed dispatcher selects a literal over an earlier parameter route. Startup flattening can preserve late registration before listening when it retains the group lookup until startup; the experiment does not reject flattening in general. Select the implemented nested ordered dispatcher because the existing index does not pass ordered dispatch, while the nested implementation passes both compared assertions and the broader maintained routing gates.

**Source and experiment:** std.httpRouter Middleware wraps the complete Handler and carries Request only. It remains suitable for request/response concerns. Matched-parameter middleware needs the route-aware boundary; the typed wrapper receives the parameter before downstream execution. The selected package exposes that information through Context without duplicating route parsing.

**Experiment and API judgement:** explicit typed acquisition and the bounded scoped registry both pass the compared lifecycle and capability assertions. Select explicit Plugin<T> nesting and capability arguments for the independent storage sample: it needs no runtime registration names or fallback lookup contract. This comparison makes no registry performance claim.

## Rerun

From the repository root, set `vj` to the selected native executable and `output` to a fresh directory:

```sh
python3 docs/plan/evidence/vj-backend-boot-architecture-experiments-2026-12-05/runComparisons.py "$vj" --output "$output"
```

The driver builds one checked artifact, executes the same source/program variants and checks equal semantic observations. Exact inputs are retained in `run3/inputSnapshot`; `consumer` and `runComparisons.py` are the rerunnable fixture and driver. Earlier inputs and outcomes remain under their own run directories; the retained checked artifact archive is byte-verified.

## Known issues

The scoped registry prototype supports registered known names with one Resource type. Missing-name policy, nullable lookup, heterogeneous typed registration and general dependency resolution are unqualified. The [minimal nullable lookup reproduction](nullableLookup.vj) checks successfully but fails source execution and checked-program construction with `direct CFG result root missing after scalar derivation (result=4, type=6, identities=16)`. [Exact commands and results](nullable-lookup/results.json) retain this compiler-owned gap; no program artifact is produced for that reproduction.

These bounded prototypes do not establish full Express routing conformance, registry performance, partial-resource rollback inside a plugin start, or the full backend failure matrix. The maintained application TCP/SQLite gates qualify those implemented application behaviors separately.
