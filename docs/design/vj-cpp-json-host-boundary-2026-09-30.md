# C++ JSON host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source contract integration in progress; runtime JSON operations are not
qualified. The current public API includes dynamic parse/stringify and recursively
typed parseValue/stringifyValue. Keep their distinct contracts explicit.

The compiler publishes Any as a checked annotation only where the public dynamic
API requires it. It is not a fallback for unknown types or an assertion of C++
dynamic runtime support. Execution must reject unsupported dynamic value paths
until boxed values, shape ownership, tracing, and conversions are implemented.
The typed API uses the canonical std.jsonValue JsonValue enum and JsonField
record. Their recursive schema is a shared finite graph; aliases must not be
expanded into unbounded trees. Intrinsic wrappers use the ordinary module graph,
parser, checker, and IR publication. Private host names confer no authority.

Runtime parsing must consume exactly one full document, validate UTF-8, escapes,
surrogate pairs, numbers, and nesting limits, and preserve insertion order under
an explicitly checked duplicate-key policy. Serialization must handle every
alternative, exact Int64 values, finite Float values, escaping, and recursive
ownership. Neither dynamic nor typed operations may substitute constant results,
validation-only parsing, or benchmark-specific host paths. Parsing and validation
must share a grammar owner. Resource-limit, malformed-input, and allocation
failures must propagate without publishing partial results. Existing parser and
runtime behavior are evidence, not permanent adapters.

Acceptance requires real parse/serialize source round trips, heterogeneous nested
objects/arrays, Unicode/NUL escapes, boundary integers/floats, malformed/trailing
input, depth/resource limits, ownership after collection, and equivalent complete
applications under each strategy. No application performance claim follows from
contract publication or parser component checks.

## Execution graph boundary correction

The previous C++ lowerer captured every imported host signature even though it
already lowered only entry-reachable ordinary functions. This made an unused
dynamic JSON host reject an otherwise typed program. Validate ownership,
declaration shape, and unique identities for all supplied bindings first. During
the existing function/reference closure, retain direct host references; preserve
first-class-host rejection until that capability is implemented. After closure,
validate executable scalar types and capture runtime signatures only for retained
hosts. Keep original binding order among survivors. Reachable unsupported hosts
remain errors. The source checker still analyzes all imported bodies before IR;
this is execution dependency selection, not lazy semantic checking.

## Mature reachability mechanism

LLVM's [GlobalDCE design](https://llvm.org/docs/Passes.html#globaldce-dead-global-elimination)
and [implementation](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/IPO/GlobalDCE.cpp)
compute dependencies from live roots and retain referenced global definitions.
VJ applies this principle at its existing checked execution boundary, extending
function/reference reachability to host signatures. VJ does not copy LLVM's
export/linkage assumptions: this product owner has an explicit entry, initialization
calls, function references, and closure targets. Runtime reflection or first-class
host functions require a new explicit root contract before support is claimed.
A conservative instruction scan retains references even in currently unreachable
basic blocks. It is not a claim of path-sensitive dead-code elimination.

## Qualification checkpoint

The five CMake configurations pass fresh checked-lowering tests. New regressions
show that an unused unsupported Any host does not enter execution capture, while
unused duplicate/foreign bindings still fail validation and a directly called
Any host fails executable ABI admission. Existing backend execution tests in the
same target remain enabled. Read-only C++ review found no actionable issues.
[Reachability evidence](../plan/evidence/cpp-reachable-host-capture-2026-09-30.json)
records actual build selections, commands, outputs, and source hashes.

B's frontend regression checks the canonical seven-alternative recursive enum,
JsonField record, and exact Any annotation matching. A public JSON import fixture
constructs/matches an Integer and returns 42 through ordinary run. It performs no
JSON parsing or serialization. A real dynamic parse call remains rejected by
executable ABI admission. Wrong parameters and a private host call in unused
bodies fail static checking; the latter prevents a main stdout sentinel.
[Source evidence](../plan/evidence/cpp-json-source-contract-2026-09-30.json)
retains the initial unused-host failure and the corrected result. The complete
application graph advances beyond intrinsic.json and stops at intrinsic.datetime.
All A–E application performance metrics remain Unknown. No Rust/Cargo edits or
builds, commit, or push were performed.
