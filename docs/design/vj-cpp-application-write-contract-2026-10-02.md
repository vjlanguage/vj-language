# C++ application write workload contract

## Decision before implementation

Qualify the immutable aggregate candidate against the existing VJBlog taxonomy
editing service, using the ordinary source product and the equivalent Node
Express server. This is real application write acceptance for a selected route,
not a full cross-runtime application parity claim or an array microbenchmark.
No runtime selector, special prepared path, Rust or Cargo change is introduced.

The benefit is evidence for backend bulk editing. It improves agent verification
by checking persistent state independently of responses. Place this support in
benchmark tooling, not core or the standard library. Complexity is an explicit
request descriptor, a fixture/session/response contract and independent persistence
verification. The read workload remains the default and retains its contract.

## Equivalent workload and isolation

Use a fresh independently migrated and populated runtime database. Before each
measured child, reset a fixed category row for each client and install the same
public benchmark-only password credential for the existing administrator. No real
user database or credential is read or modified. Start ordinary `vj run api.vj`
or the existing Node server. The servers issue their own tokens through normal
login; no signature-validation or authentication bypass is allowed. Tokens remain
in memory and are not archived in benchmark output.

Each concurrent client sends sequential PATCH requests to its own category row.
Name, slug and escaped description change deterministically by client/version.
The application executes normal token validation, authorization, JSON parsing,
existence and uniqueness reads, SQL update and response serialization. Input,
output, persistence and lifecycle requirements are the same. The internal query
implementation may differ; no work or durability requirement may be omitted.

Each edited category is linked to the same fixed published article, so the public
read contract includes it with exactly one published post. Fixed rows keep the
dataset bounded. Responses must have status 200, exact item
identifier/name/slug/description and the existing security/cache/JSON headers.
Every counted body is validated outside the load timer; headers/status are checked
on arrival. Record final expected state per client. Independently query the actual
database after all requests finish, then qualify a public categories read of that
state and verify it remains after graceful shutdown. A successful echo response
without a committed update fails the benchmark.

## Timing and evidence

Provisioning and fixture reset are outside startup. /health is the first validated
response. Login and first route-use qualification precede sustained timing and
are reported separately in all-path readiness. Record valid throughput, CPU per
valid response, p95, end RSS, startup and shutdown. Exclude diagnostic instrumentation
and source caches. Cold source is not a purged OS filesystem cache measurement.

First qualify a small complete native/Node run and the fixture validator's negative
cases. Then qualify all five retained strategies with ten alternating pairs and
publish absolute metrics, ranges, confidence intervals and individual gates.
Compare the previous/candidate native products on the same write contract before
claiming a representation gain. Sample adverse outcomes without dropping them.
Full ownership, large persistent-state mutation, arbitrary errors, peak memory,
warm artifacts and all platform acceptance remain separate requirements.

## Qualification outcome and confirmed admission failure

The final contract suite passes 23/23 cases serially. Two separate real-child
shutdown regression checks also pass with 1 MiB of stdout and stderr, including
already-exited and SIGTERM-flushing children. Final read-only review reports no
new specific benchmark-tooling blocker. The Node-only application
probe validates 64 normal PATCH responses, their headers and bodies, exact stored
state, public visibility and persistence after graceful shutdown. This is fixture
qualification, not a throughput comparison. No VJ write score is established.

The retained immutable-aggregate native product fails normal login before the
measured PATCH loop. A separate LLDB launch of that same compiler reaches
`HttpService::fail` with the following scheduler diagnostic:

```
typed-slot host call failed or returned an invalid value
(module=16 ordinal=73 result_type=0 status=1 tag=0 arena=0 roots=0 args=1)
```

Ordinal 73 is `JsonIsValid`. `call_product_runtime` accepts the JSON module but
only dispatches `JsonStringifyValue`; it rejects this operation before the
application can validate its body. The source owner, JSON declaration, host
identity and login source match the retained product's frozen identities.
The breakpoint and backtrace establish this first failure; they do not establish
that every later login dependency is implemented. Source inspection also shows
that the crypto host dispatch lacks the SHA-256, random-token and bcrypt-verification
operations used by login. Those later calls have not been reached in this probe.

The ordinary harness records the connection failure and no successful VJ rows.
Its failed child needs SIGTERM cleanup; the socket error alone is not evidence of
a process crash. The debug launch is diagnostic and its timing is excluded.
The initial helper launch accidentally omitted its environment and exercised the
default read workload; its output is explicitly rejected as write evidence.

The next implementation boundary is ordinary checked host-operation coverage and
failure/resource settlement. A complete JSON decoder must produce the checked
recursive JsonValue layout under one ValueStore owner, with owned strings and
bounded construction. Document-owned temporary parsing must not escape into
runtime handles; the [yyjson API](https://ibireme.github.io/yyjson/doc/doxygen/html/api.html)
provides this ownership boundary and strict length-aware input parsing. Compare
and implement the required crypto operations at their host owner, preserving
normal authentication and bounded expensive-work admission. Verify malformed
input, failure propagation and terminal resource release before resuming a paired
write benchmark. Adding an authentication bypass or counting successful reads
as write acceptance would leave the owning defect in place.

Raw commands, logs, source-correspondence checks and fixture results are retained
in `zig-out/performance/cpp-application-writes-2026-10-02/`. This stage changed
benchmark tooling only; production C++ and Rust inputs remain unchanged.
