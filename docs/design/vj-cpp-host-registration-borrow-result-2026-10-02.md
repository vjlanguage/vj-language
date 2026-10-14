# Fixed Host Ownership and Borrowed Registration: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: component and sampled public-read acceptance passed; full goal incomplete.

## What changed

The product now registers one immutable host callback/context with its scheduler before user execution. Native and scheduled execution use the same callback. HTTP no longer stores a second callback registry. The scheduler borrows its fixed registration once per execution turn; it does not reload it through the scheduler on every host invocation. The old scheduled callback type and per-drive callback selection are deleted. No Rust/Cargo/FFI code changes belong to this scope. Complete static checking before side effects is preserved.

The first fixed-host candidate caused a stable throughput/CPU/p95 regression. That candidate and its negative results remain archived. The borrowed-registration candidate does not show an incremental difference from the retained package-selection baseline in ten alternating pairs. A separate completed comparison against the first fixed-host candidate isolates the borrow change; its result is recorded below.

## Environment and qualification

Apple M4, 24 GiB RAM, macOS 27.0.1 ARM64, Node v24.14.1, guarded ReleaseFast C++ builds. Git HEAD is 941033a3f37b9908b4862f7edc0db5f59fb10d2d with preexisting working-tree changes; 7,275 source SHA-256 entries, including application and harness inputs, identify the measured revision. All 15 retained product binaries have SHA-256 records.

Ordinary `vj run vjblog/api.vj`; source cache disabled, no prepared image or linked application path. The populated-response-contract-v2 dataset is provisioned before either process starts; provisioning is excluded from both readiness measurements. The identical 19 GET paths include expected 404 cases, pagination, metadata, archive, feed, search, categories and tags. Concurrency is 16 with keep-alive; each flag has ten alternating VJ/Node pairs and 10,000 measured responses per process. One validated warmup request per path is excluded from sustained measurements. Exact status, body and relevant headers qualify every counted response. Child exit must be 0, without signal or forced shutdown.

One million measured responses qualify across the five Node comparisons. Ratios are medians of paired VJ/Node observations, not quotients of absolute medians. Bracketed intervals below use 10,000 percentile bootstrap samples, seed 20261002. The raw harness also retains its own deterministic summaries. Both summaries have the same sampled gate outcome.

## Absolute VJ medians

| Flag | Ready ms | All paths ready ms | Requests/s | p95 ms | CPU ms/response | End RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-typed-slot-interpreter | 47.3025 | 52.3435 | 10559.5181 | 2.9705 | 0.1215 | 51.1406 |
| cpp-native-baseline | 58.8699 | 63.8771 | 11725.0400 | 2.7251 | 0.1305 | 85.4375 |
| cpp-tiered-jit | 58.5632 | 63.5029 | 11923.3495 | 2.6683 | 0.1400 | 98.4219 |
| cpp-trace-jit | 58.3771 | 63.2811 | 10475.1057 | 3.0415 | 0.1240 | 67.2812 |
| cpp-whole-program-aot | 60.3757 | 65.2854 | 11950.0516 | 2.6685 | 0.1255 | 84.9453 |

## Paired VJ / Node ratios with 95% intervals

| Flag | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-typed-slot-interpreter | 0.7769 [0.7457, 0.8153] | 0.7703 [0.7524, 0.7992] | 0.7118 [0.6935, 0.7206] | 1.6374 [1.6223, 1.6538] | 1.6013 [1.5855, 1.6360] | 0.5514 [0.5477, 0.5748] |
| cpp-native-baseline | 0.9805 [0.9473, 1.0133] | 0.9447 [0.9270, 0.9850] | 0.7820 [0.7735, 0.7891] | 1.4950 [1.4809, 1.5055] | 1.7105 [1.6948, 1.7256] | 0.9231 [0.9197, 0.9649] |
| cpp-tiered-jit | 0.9594 [0.9459, 0.9745] | 0.9379 [0.9233, 0.9552] | 0.7956 [0.7768, 0.8006] | 1.4755 [1.4625, 1.4940] | 1.8421 [1.8289, 1.8750] | 1.0664 [1.0533, 1.1109] |
| cpp-trace-jit | 0.9657 [0.9520, 1.0111] | 0.9370 [0.9260, 0.9804] | 0.6944 [0.6865, 0.7072] | 1.6826 [1.6528, 1.6899] | 1.6424 [1.6041, 1.6556] | 0.7420 [0.7230, 0.7579] |
| cpp-whole-program-aot | 0.9633 [0.9480, 1.0255] | 0.9546 [0.9273, 0.9930] | 0.7963 [0.7857, 0.8046] | 1.4714 [1.4654, 1.4802] | 1.6579 [1.6447, 1.6847] | 0.9355 [0.9134, 0.9621] |

Every central estimate and interval satisfies the six sampled gates: throughput at least 0.5x; times, CPU/response and end RSS at most 2x. This statement applies only to this fixed public-read workload. End RSS is not peak RSS. The flag named whole-program-aot still has unsupported user functions executed by the checked-CFG owner; these scores do not establish complete AOT.

## Correctness and implementation checks

- All five Debug backend component suites and StrategyCallExecutor checks pass.
- Fifteen ordinary module fixtures and five invalid uncalled imported bodies pass, with invalid bodies rejected before execution.
- ASan/UBSan typed scheduler and all seven HTTP request/dispatch/lifecycle cases pass. An initial CTest filter selected zero tests and is explicitly excluded; the corrected selection uses `--no-tests=error`.
- The first fixed-host revision also passed 44 selected IR tests and checked-source frontend tests. The borrow delta changes only internal scheduler turn context; current component checks exercise both construction sites. These earlier tests are attributed to their original revision.
- Read-only C++ source review approves lifetime, root publication and arena ownership, with no critical/high findings.

## Incremental comparison against the package-selection baseline

Ten alternating retained baseline/candidate pairs with Node controls qualify another 400,000 responses. Throughput ratio 1.008441 [0.994954, 1.018834], CPU/response 0.995968 [0.984127, 1.008000], p95 0.992515 [0.988135, 1.000201], readiness 1.013055 [0.992979, 1.062182], and end RSS 0.996951 [0.994219, 1.001524]. Every interval includes 1. No incremental speedup is established by this comparison.

## Controlled comparison against the first fixed-host candidate

Ten alternating retained first-candidate/borrowed-candidate pairs with Node
controls qualify a further 400,000 responses. Throughput improves 4.0904%: ratio
1.040904 [1.028865, 1.049789]. CPU/response decreases 3.1373%: ratio 0.968627
[0.957031, 0.976501]. p95 decreases 3.7166%: ratio 0.962834 [0.956468, 0.970726].
Readiness ratio 1.003376 [0.983560, 1.016571], all-path readiness 1.002357
[0.983444, 1.015778], and end RSS 0.996790 [0.996036, 1.002300] do not establish
change. The total current-candidate acceptance corpus contains 1.8 million
qualified measured responses across the five Node comparisons and two controls.

The stable gain is relative to the regressed first candidate. Combined with the
separate original-baseline comparison, it supports removing the regression while
retaining one fixed host registration; it does not establish a gain over the
pre-refactor product. Current ARM64 scheduled_host_call occupies 508 bytes and
retains a 144-byte stack frame. Static instruction count alone cannot explain the
measured difference or attribute the remaining Node gap.

## Remaining gap and next boundary

Full application differential parity, authenticated write/media paths, valid-artifact warm startup, peak memory, long duration, platform coverage, complete checking and complete native async execution remain incomplete or unmeasured. The current native dispatcher discards the passed ProgramInstance, and native admission excludes globals, captures and async execution. The selected next ownership boundary is authenticated common program state followed by resumable activation/root contracts. These are architectural gaps, not quantified CPU shares; do not assign a hypothetical gain.

The historical 44 ms semantic / 75 ms generic IR quotation describes an older binary. The current source path directly produces checked CFG and does not use that generic IR stage. Older startup ratios cannot be used as current evidence.

## Reproduction and evidence

Stage: `zig-out/performance/cpp-host-registration-borrow-2026-10-02`. Archived text/JSON/scripts/snapshots: `docs/plan/evidence/cpp-host-registration-borrow-2026-10-02/`. Retained binaries stay outside the documentation archive. `build_five.py` rebuilds all five flags and verifies frozen identities; `qualify_five.py`, `uncalled_import.py`, `compare_five.py`, `summarize_five.py`, `controlled_typed.py` and `controlled_fixed_host.py` record exact calls and qualification assertions. `environment.json`, build records, source identities and the archive SHA-256 manifest identify the run. Raw records include absolute Node values, per-round variance and normal exits. The first candidate is archived separately under `cpp-bound-host-owner-2026-10-02`.
