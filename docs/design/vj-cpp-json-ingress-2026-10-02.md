# C++ checked JSON ingress

## Decision before implementation

Normal VJBlog login fails at checked JsonIsValid (module 16, ordinal 73).
The C++ product accepts that host binding but implements only JsonStringifyValue.
This work implements syntax validation and parsing at the existing JSON host owner;
it does not replace them with a benchmark route or defer static checking.

Use the bundled yyjson strict, length-aware parser. Its document owns temporary
nodes and strings; see the [official API](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html).
Copy directly into the already bound recursive JsonValue/JsonField layouts of
one ValueStore. Destroy the temporary document before returning. Preserve array
and object order, duplicate fields, decoded embedded NUL, Unicode, integer bounds
and finite floating values. Unsigned integers beyond Int64 become Float as with
the parser's finite numeric fallback. Bound construction to the existing encoder's
512-level nesting rule. Illegal syntax produces the checked Null variant;
allocation, foreign ownership, wrong signature and depth failures propagate as
runtime errors. Publish the output slot only after successful construction.
Partially built unrooted heap values remain eligible for normal collection.

Backend development gains normal JSON ingress for authenticated writes. Agents
can verify exact recursive values, rejection and parser lifetime independently.
Placement is the C++ standard-library host, shared by all five execution strategies.
The complexity is one parser-backed implementation, existing schema-bound layouts
and focused correctness checks. No Rust, runtime selector, source-cache mechanism
or legacy VM value adapter is introduced. No startup or throughput gain is predicted:
this removes a correctness blocker before an equivalent write benchmark is possible.

## Acceptance

Qualify mixed/nested round trips, strict syntax/UTF-8, duplicate/order retention,
embedded NUL, integer extremes, invalid input, foreign/stale handles and depth.
Run the native component suite and sanitizers serially, then ordinary source
checks and the normal application login on freshly built products. A later crypto
or application failure must be recorded as a separate reached boundary; it cannot
be hidden or counted as write acceptance. Refresh frozen identities before timing.

## Implemented result

The C++ JSON host now implements JsonIsValid and JsonParseValue alongside the
existing JsonStringifyValue. Parse completion authenticates the checked variant
layout; Bool completion authenticates its compiler host identity. Parse-only
programs also bind the recursive schema before execution. The decoder uses the
bundled yyjson document directly and publishes owned typed records, arrays,
variants and strings, without legacy VM representations or intermediate textual
normalization. CMake links one yyjson component; the normal Zig product uses its
existing yyjson provider and the same new C++ codec source.

Serial qualification passes: 35 component executions across all five solutions,
70 ordinary source checks across five fresh ReleaseFast products, 39/39 native
CMake tests, and three ASan/UBSan components. The sanitizer C flags also instrument
the bundled JSON parser. Generated native code is not instrumented. The JSON unit
sweeps 100 C++ allocation budgets and preserves output on failures; parser C
allocator failure injection remains untested. Read-only C++ review approves the
source and allocation-test delta. clang-tidy and cppcheck were unavailable on PATH
and were not run.

Every solution's normal application login now reaches the database query and
CryptoBcryptVerify. All five fail with `C++ crypto operation not implemented: 67`
and exit with code 1, without a termination signal, in these probes. This proves
the selected JSON ingress blockage is removed; it does not prove authentication
or write acceptance. No measured PATCH responses qualify and no new throughput,
CPU, startup, latency or memory score is claimed. The former immutable aggregate
read scores remain evidence for their own retained revision, not this product.

Postchecks verify 7,322 frozen inputs, 15 retained product binaries and 100 adjacent
standard-library resources. No Rust/Cargo source changed. Continue with the
ordinary cryptographic Task/host boundary, including bounded expensive-work
admission, owner-thread settlement, failure and shutdown, then validate real login
and writes before paired performance measurement. Keep authentication checks and
normal product execution intact.

[Commands, records, source identities and raw probe output](../plan/evidence/cpp-json-ingress-2026-10-02/SHA256SUMS.json) (unavailable).
Large retained binaries remain in `zig-out/performance/cpp-json-ingress-2026-10-02/`.
Run `component_five.py`, `build_five.py`, `qualify_sources.py` and
`native_checks.py full` / `native_checks.py asan` serially from that stage.
`probe_five.py` expects the currently recorded next failure; revise its acceptance
when implementing that host rather than treating failure as application success.
