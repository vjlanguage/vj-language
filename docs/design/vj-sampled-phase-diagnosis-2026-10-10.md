# Sampled Execution Phase Diagnosis

Status: implemented and verified diagnostic mode. No runtime performance gain
or complete root-cause proof is claimed.

The current native sampler times out for both the ordinary VJ server and an
independent Python process. Developer mode is disabled; noninteractive sudo also
requires an unavailable password. These observations do not establish that the
permission setting is the only cause. Retain the failed acquisition and tool
probes. Do not repeat the same timed-out command or discard failures.

The existing coalesced function profiler identifies source owners but cannot
separate instruction execution, managed calls, returns and builtin costs. Timing
every boundary materially perturbs the application. Add an explicit optional
phase sampling mode to the existing diagnostic owner. Independent pseudorandom
selection observes approximately one scope in a configured power-of-two period.
Record the seed, total calls, selected calls, inclusive thread CPU durations and
clock calibration. Disable function intervals and the enclosing Dispatch interval
in this mode so they do not force high-frequency clock reads. No change occurs
when diagnostic profiling is disabled.

Nested phase intervals overlap; sampled inclusive durations must not be summed.
Short scopes include clock/measurement overhead. Raw and calibration-adjusted
estimates are diagnostic sensitivities, not exact CPU attribution or goal scores.
Compare repeated same-binary control and profile runs under the unchanged real
workload, replay every response and report perturbation. Do not declare a largest
root from an operation count or an unstable short-scope estimate. Use this evidence
with source invariants to select a general architecture intervention and validate
that intervention through ordinary uninstrumented source/artifact/Node comparison.

The owner remains bound to its execution thread and program generation. Scopes,
function turns, binding, exceptions and close retain existing lifetime guards.
Invalid period configuration fails before source effects. Synthetic clock tests
verify selection counts, inclusive nesting, schema and clock-read reduction; they
are profiler correctness evidence, not application benchmarks. Placement is the
core diagnostic owner; complexity is one explicit sampling mode and seed/counter
state. It improves agent cost attribution without adding a product execution path.

## Verified acquisitions and limits

Seeded clock tests, inclusive nested timing, disabled function-time nulls, native
environment parsing, and normal/ASan/UBSan checks pass. Fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. Two paired
profile/control runs at each period 128 and 1024 use the unchanged real telemetry
application. All responses and process resources are independently replayed.

Period 128 reads 1.246–1.272 million clocks over each five-second profile, with
8.80–12.40% CPU perturbation. Period 1024 reads 161234–163660 clocks, with
6.75–7.66% perturbation. Less clock traffic did not eliminate per-scope selection
overhead. Raw advance estimates exceed actual CPU in some views; no CPU share
is inferred. Calibration sensitivities consistently rank activation advance
ahead of Host/String and managed-call/return phases, supporting the baseline
execution comparison. This does not isolate dispatch from useful scalar work,
range lookup, initialization, local transfer or CFG control. Nested Boundary and
StringHost estimates overlap; rare phases with fewer than 30 samples are excluded
from a stable ranking claim.

See the [attribution comparison](../plan/evidence/component-sampled-phase-sparse-diagnostic-1791585351153191000/attribution-comparison.json) (unavailable)
for every seed, count, calibration, estimate and perturbation. Native sampling
failure and the separate authorization probe remain retained evidence; developer
mode being disabled is not established as the sole cause.
