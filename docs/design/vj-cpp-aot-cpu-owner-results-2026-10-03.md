# C++ AOT startup CPU ownership results (2026-10-03)

Status: validated diagnostic observations; no new performance score or speedup claim.

Five fresh C++ builds, 66 native component tests and 175 ordinary-source gates passed. Twenty serialized ordinary AOT source processes completed 2,400,000 validated public-read responses at concurrency 16 across 19 populated fixture routes, with normal exits. Source artifact caching was disabled; OS caches were not purged. Complete static checking was retained. Rust and Cargo were unchanged.

The accepted independent replay is `cpu-owner-replay-resolved.json`. The original executed replay and its output are retained; the separate resolved replay adds exact qualification argv/environment authentication. No acquisition was repeated or changed for that correction.

## Measured startup owners

| Owner | Wall median (ms) | Wall min–max (ms) | Current-thread CPU median (ms) | CPU min–max (ms) |
| --- | ---: | ---: | ---: | ---: |
| provider_module | 2.087813 | 1.979584–38.134416 | 2.087708 | 1.979500–7.590167 |
| continuation_native_owner | 0.147041 | 0.135250–4.893791 | 0.146854 | 0.135042–1.074667 |
| object_catalog | 25.282042 | 23.735250–30.721125 | 25.281875 | 23.735167–27.138792 |
| runtime_admission | 30.291188 | 28.466542–76.649333 | 30.237063 | 28.465834–38.604125 |

Parent scopes contain child scopes and diagnostic output. Do not add these rows. Current-thread CPU excludes other threads, and wall minus CPU is not an exact waiting duration. Profiling overhead is included.

| Startup trace owner | Wall median (ms) | Wall min–max (ms) |
| --- | ---: | ---: |
| semantic.analysis | 18.288000 | 17.233000–20.855000 |
| cpp.checked-program-lowering | 5.306500 | 4.902000–5.751000 |
| cpp.scheduler-setup | 30.364500 | 28.537000–76.729000 |

These trace rows are wall-only; they do not establish CPU ownership for semantic analysis or checked lowering.

## Catalog phases

| Phase | Calls | Wall median (ms) | Thread CPU median (ms) |
| --- | ---: | ---: | ---: |
| native_emission | 1 | 14.315375 | 14.315084 |
| machine_object_generation | 1 | 4.586083 | 4.585875 |
| object_loading_lookup | 1 | 5.125834 | 5.125375 |

The catalog contains exactly 455 functions, 19,469 checked instructions, 325,560 emitted machine instructions and a 1,430,864-byte object. Both LLVM IR block and instruction counts are zero. The catalog work and all disjoint instruction-category counts match the sealed predecessor. The static expansion ratio is 16.722 emitted machine instructions per checked instruction, including entry/exit and recovery machinery; it is not a dynamic execution ratio or CPU attribution.

| Static emitted category | Instructions | Share |
| --- | ---: | ---: |
| semantic_control | 68,747 | 21.117% |
| frame_base_reload | 1,709 | 0.525% |
| frame_value_access | 35,486 | 10.900% |
| initialized_flags | 28,276 | 8.685% |
| cursor_publication | 95,650 | 29.380% |
| resume_dispatch | 44,872 | 13.783% |
| host_callback | 33,240 | 10.210% |
| phi_transfer | 3,020 | 0.928% |
| prologue_epilogue | 14,560 | 4.472% |
| census | 0 | 0.000% |

Cursor publication plus resume dispatch accounts for 43.163% of emitted instructions. This establishes a substantial generated-code footprint, not 43.163% of request or compilation CPU. Replacing assembly alone would leave that execution protocol intact.

## Retained slow sample

Sample 7 reached its first valid response at 120.876709 ms; the cohort median was 74.890021 ms and range 69.249791–120.876709 ms. Its semantic trace was 20.369 ms, checked lowering 5.601 ms and scheduler/code preparation 76.729 ms.

Inside that process, the provider-module scope took 38.134416 ms wall and 7.590167 ms current-thread CPU. The exact `dlopen(..., RTLD_NOW | RTLD_LOCAL)` phase took 35.461958 ms wall and 7.125583 ms current-thread CPU; the cohort phase medians were 2.008083 ms and 2.007708 ms. The native-owner scope took 4.893791 ms wall / 1.074667 ms CPU; catalog preparation took 30.721125 ms wall / 27.138792 ms CPU.

This localizes the largest exceptional interval in this fresh sample to provider admission, especially dynamic loading. It does not identify the operating-system loader mechanism responsible, prove exact waiting time, or explain the earlier scored 149.213291 ms process, which had no phase trace. No sample was discarded.

## Design consequence

The next candidate replaces first-tier LLVM MC/object/ORC ownership with direct code-buffer emission and an explicit executable-memory owner. It must retain the current checked-program, activation and publication contracts. This targets the entire normal catalog preparation owner and the provider-loading boundary, rather than another lookup patch. Reduced recovery-code generation is a separate subsequent candidate to preserve causal attribution.

Expected direction: lower cold-source startup and code-preparation CPU. Magnitude is unknown. The approximately 25 ms catalog observation is an instrumented phase cost, not a promised removable duration. Unchanged request code should still be requalified for throughput, p95, CPU and memory.

## Evidence limits and next gates

- No Node comparator was run for this diagnostic source version. All current performance ratios are unknown. Earlier ratios apply only to their frozen generations.
- No warm-artifact, complete differential parity, full-lifetime resource or other-platform acceptance is established here.
- Independent replay checks exact qualification commands/environments, terminal exits, source/product/dependency identities, report/profile hashes, health/resources, PID and clock conversions, raw brackets, parent containment, owner order, phase counts, catalog work and response contracts.
- Implement the separately documented code-memory owner, prove semantic/lifetime/unwind/platform contracts, then run uninstrumented alternating controls and fixed equivalent Node workloads.

[Code-memory replacement candidate](vj-cpp-first-tier-code-memory-replacement-2026-10-03.md).
[Replay and acquisition evidence](../plan/evidence/cpp-aot-cpu-owners-2026-10-03/README.md) (unavailable).
