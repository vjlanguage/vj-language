# C++ Synchronous Void-Call Strategy Coverage

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-01

## Change

The strategy eligibility scan rejected every function with a `Void` result,
including synchronous functions and direct-call instructions whose result is
intentionally unused. The C++ scalar-CFG ABI and its Native, Tiered, Trace,
and AOT backends already represent void returns and void calls. Eligibility
now permits `Void` as a function result and only permits a void instruction
result for direct and host calls. Parameters and value-producing instructions
remain restricted to supported scalar types.

The typed-slot product build also exposed that the shared strategy executor
compiled its asynchronous-submission lambda even when that backend has no
asynchronous compiler. The lambda is now compiled only for Native, Tiered,
and AOT. The typed-slot ReleaseFast product builds successfully.

## Strategy-path diagnostic

A separate Debug Native run used the ordinary VJBlog source path, 300
contract-validated requests at concurrency 1, and strategy tracing. The
checked program contained 443 functions; 274 passed the strategy eligibility
scan. The process submitted and completed 25 native compilation subsets, and
the trace recorded 13,681 backend calls, including 6,436 calls to
`routeMatches`. This confirms the strategy executes real route work. The
tracing run is diagnostic and is not used for timing or performance claims.

## ReleaseFast comparison

Each C++ product was built with its own `-Dcpp-solution` flag and ran ten
alternating ordinary cache-cold source pairs against Node v24.14.1. Each pair
sent 10,000 requests at concurrency 16 through the same populated VJBlog
fixture. Status, body, relevant headers, and runtime identity were validated
for every response. Values below are VJ/Node median ratios with 95% paired
bootstrap intervals.

| C++ strategy | Ready time | Throughput | p95 | CPU per response | RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Native baseline | 3.486x (3.334–3.561) | 0.521x (0.506–0.540) | 1.878x (1.801–1.940) | 3.619x (3.594–3.669) | 1.463x (1.451–1.471) |
| Typed-slot interpreter | 3.370x (3.251–3.426) | 0.615x (0.605–0.620) | 1.472x (1.454–1.498) | 1.866x (1.840–1.889) | 0.910x (0.906–0.913) |
| Tiered JIT | 3.560x (3.499–3.620) | 0.549x (0.542–0.567) | 1.689x (1.664–1.716) | 3.609x (3.496–3.652) | 1.536x (1.515–1.552) |
| Trace JIT | 3.579x (3.504–3.651) | 0.334x (0.332–0.336) | 2.652x (2.643–2.672) | 3.098x (3.067–3.121) | 1.085x (1.081–1.089) |
| Whole-program AOT | 3.625x (3.406–3.698) | 0.536x (0.534–0.540) | 1.804x (1.787–1.814) | 3.657x (3.632–3.701) | 1.511x (1.507–1.513) |

Raw paired data: [Native](../plan/evidence/cpp-void-call-native-c16-10000-2026-10-01.json),
[Typed-slot](../plan/evidence/cpp-void-call-typed-c16-10000-2026-10-01.json),
[Tiered](../plan/evidence/cpp-void-call-tiered-c16-10000-2026-10-01.json),
[Trace](../plan/evidence/cpp-void-call-trace-c16-10000-2026-10-01.json),
and [AOT](../plan/evidence/cpp-void-call-aot-c16-10000-2026-10-01.json).

These are valid Node-relative measurements of the changed C++ products, not a
counterbalanced before/after experiment. They do not establish that permitting
void calls caused any cross-build difference. Typed-slot remains the strongest
balanced result, and no backend satisfies the complete two-times gate because
startup remains between 3.37x and 3.63x Node. Native, Tiered, Trace, and AOT
also exceed the CPU gate. Continue C++ work; do not start a Rust fallback.

## Startup root cause and next C++ design

The source graph profile reports 51 modules and 168 dependency edges, including
18 VJBlog modules and VJ standard-library source modules. Ordinary C++ source
startup checks the complete imported graph, then its IR support walk builds
module globals, helpers, type methods, and exported function bodies. Node also
resolves and evaluates its imported graph, but V8 separates function identity
and module linking from function-body compilation. Its preparser preserves
syntax and metadata so unused function bodies can be compiled when first
called ([V8 preparser design](https://v8.dev/blog/preparser)); Node's ESM
documentation describes a loader that resolves and links module imports
([Node ESM documentation](https://nodejs.org/api/esm.html)).

VJ's complete static-checking contract prevents copying V8's reduced
parse/check behavior. The applicable design is to statically check every body
before entry, then defer backend IR/CFG materialization for functions whose
identity is registered but whose body is not needed to publish the listener.
The existing `reachable` experiment does not do this: it follows function
values created during route registration and materializes most of the graph
before readiness. The next C++ prototype must preserve those function IDs while
compiling the handler body at its ordinary first invocation. It must also keep
async suspension, closure captures, recursive calls, program storage, GC roots,
and compile failures correct. The prototype should be selected independently
from all five `cpp-solution` backends and qualified on the same route contract.
