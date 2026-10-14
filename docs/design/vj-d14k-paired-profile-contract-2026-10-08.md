# D14K paired CPU attribution contract

Status: Diagnostic acquisition design, not a performance result.

## Boundary and work

Use the admitted D14K/v1 database and all 31 independent read-oracle cases.
Repeat the ordered case list equally for ordinary native C++ source execution,
Node synchronous SQL, and Node two-worker SQL. Use one common HTTP client with
16 keep-alive connections. Validate every response status, JSON value and required
header before counting it. Expected error responses are valid work when they
match the oracle. Retain a raw example per case and every failing response.

The diagnostic client records each request's wall-clock start and completion,
case identity, status and validated outcome. Completion counts are available for
the CPU capture interval; requests crossing an interval boundary are explicitly
reported. No profiler-instrumented latency or throughput is a scored result.

## Ownership and failure

Each acquisition owns an isolated database copy, server process group, client
process group and profiler process group. The server must be ready before tracing.
Start the fixed request workload only after the profiler reports recording.
End recording after the workload, before normal server termination. Revalidate
database bytes, source/dependency identities and terminal groups. Failure or
interruption retains partial records and retires owned groups; a failure cannot
publish a passing acquisition. Raw trace metadata may contain local environment
details; summaries must not print or publish those details.

## Attribution limits

Report sampled running CPU by thread, exclusive leaf and inclusive ownership
region. Preserve unknown/unwound samples. Inclusive regions overlap and must not
be summed. Node native stacks may lack JavaScript JIT symbolization; unresolved
CPU is unknown until a complementary diagnostic resolves it.

Audit route-specific statement plans and worker submissions alongside profiles.
Search currently uses VJ window-count/fallback versus Node separate count/query;
health uses separately awaited conditional schema/count phases on both sides.
These costs belong to their actual application/SQL or scheduling owner. Historical
1.402–1.487 CPU ratios remain tied to the old small fixture and old control. This
new diagnostic cannot retroactively explain them or complete expanded performance
acceptance. Artifact, full writes, startup and repeated scored runs remain separate
required acquisitions.
