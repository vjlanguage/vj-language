# AOT preparation wall and current-thread CPU ownership

Status: diagnostic instrumentation, not a performance implementation or score.

The rejected batch-lookup experiment did not demonstrate core application benefit.
Existing AOT preparation schema 3 records wall intervals and static instruction
categories; neither attributes current-thread CPU. The original 149.213291 ms
scored outlier has no phase trace and cannot be retroactively assigned a root.

## Observation contract

Schema 4 retains the exact ordinary execution owners and adds process identity,
raw monotonic start/end, current-thread CPU duration, phase CPU durations and phase
sample counts. Nanoseconds use canonical unsigned decimal strings. Millisecond
fields are derived views. Every scope is synchronous on its profile's owner thread;
a cross-thread scope is invalid. Reuse the qualified CompilationTimeline clock
owner: macOS continuous wall clock / POSIX current-thread CPU, Linux POSIX clocks.
Other targets remain unqualified for this diagnostic.

No clock read, thread identity read, output or execution selector occurs when the
existing diagnostic environment variable is absent. No per-machine-instruction CPU
timing is added: its sampling cost and clock granularity would distort a short
emission phase. Phase intervals are inclusive; parent and child must not be added.
Parent durations include nested instrumentation and output. Profiling overhead
must not be treated as an application cost or performance score. CPU on other
threads is outside each observation; wall minus this CPU is not exact wait time.

## Validation and acquisition

Test disabled output, enabled fields/conversions and phase counts with an isolated
component fixture, then run the native suite and all 175 source gates across five
fresh build flags. Freeze source/products/dependencies/drivers before serialized
ordinary-source diagnostic captures. Replay exact PID/clock/raw integer identities,
field conversions, phase counts, emitted catalog work, response contracts and normal
shutdown. Reject incomplete or malformed observations. Retain phase anomalies.
Any future performance claim requires separate uninstrumented equivalent workloads.
