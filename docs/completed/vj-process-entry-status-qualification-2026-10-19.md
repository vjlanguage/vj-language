# Standalone process entry status qualification

## Result

The CLI now uses one process-entry facade on its four source/artifact branches. It admits the checked completion type before runtime creation and initializers, delegates to the existing component runner exactly once, waits for acknowledged shutdown, then reads the retained canonical scalar. Void maps to zero; integers in 0 through 255 retain their exact status. Negative and larger integers fail with an explicit diagnostic. Other completion types are rejected before user effects. Asynchronous completion uses the existing unwrapped checked type. General embedding sessions still return typed retained values, including managed aggregates.

This fixes the Blog worker's missing-schema failure being reported to automation as process success. Nonzero application status is preserved without an engine-error diagnostic. No new executor, selector, boxed result ABI, cache, GC or scheduler owner was added. See [the prior design contract](../design/vj-process-entry-status-2026-10-19.md).

## Executed evidence

| Fixed population | Result | Evidence limit |
|---|---|---|
| Guarded Fast/Safe builds and product/database/GC/scheduler/parser targets | Both builds and requested targets pass | Exact macOS/arm64 configurations |
| Maintained replacement jobs | 124 pass: 61 maintained plus typed JSON job per configuration | Current declared VJ population; not universal language acceptance |
| New entry status checks | 128 pass: 16 cases, four CLI paths, two configurations | Exact exit, stdout, diagnostic and lane witnesses |
| Wrong completion shapes | 40 pre-effect rejections within the 128 checks | Includes synchronous and asynchronous wrong types |
| Out-of-range integer completion | 32 explicit failures within the 128 checks | Includes negative, 256, 2^32 and maximum signed integer; no wrap to success |
| Blog worker | Six source/program/AOT populations pass; six missing-schema failures now exit one | Full logical state and native-cancellation checks retained |
| Service regression after process-manager repair | 480 validated responses | VJ-only; no Node comparison |
| Service/oracle and process-owner controls | 18 unit tests pass, including real TERM/HUP retirement | Baseline orphan/missing-receipt failures retained |

New runtime cases exercise source-cold, explicit program, authenticated adjacent program and AOT loading. Trace assertions reject source fallback and prove native-image decode on AOT. Rejected shapes must lack runtime/initializer execution phases. Each fixture, program and sidecar has a retained identity; later builds cannot refresh a previously captured identity, and the complete generated map is rechecked at completion.

## Review findings and migration

Review identified an independent acquisition-owner flaw: interruption during Process.finish could mark a process closed before retiring its separately sessioned child. Actual TERM/HUP controls reproduced the orphan and absent receipt. Process now reuses the maintained group-retirement owner, records reap/group/interruption state, and marks closed only after confirmed retirement. Explicit expected nonzero exit is supported without weakening default zero checks. Group-owner source is included in consumed-input inventories.

Both original 62-job replays completed before this Python-only repair. Their compiler/runtime/package results retain the same host identities. Services, computation cancellation and typed JSON are the three maintained consumers of the modified helper; all three were reacquired per configuration afterward. Entry-status and worker populations were also reacquired. No host rebuild was required for this acquisition-only change. A repeated JSON output-directory collision is retained as an acquisition failure, explicitly superseded by fresh output directories; it is not a product JSON failure.

The signature inventory located historical non-int/void entry fixtures. They were not rewritten to preserve CLI success. General embedding callers remain on the retained-result interface; product-session tests still validate integer 101 and managed aggregate results. The standalone contract intentionally changes the CLI behavior of non-int/void entries and out-of-range integers.

## Remaining work

The observed failure/exit gap is closed for the fixed population. No additional final goal condition is claimed complete. Full replacement correctness admission, full application background/lifecycle equivalence and all performance acceptance remain unproven; no new Node comparison ran. Earlier host-producer results remain historical for their original identities. Next audit the complete correctness prerequisite before admitting further cross-runtime acquisitions.

See [verification](../plan/evidence/entry-status-20261019T073557Z/verification.json) (unavailable) and [sealed evidence](../plan/evidence/entry-status-20261019T073557Z/seal.json) (unavailable).
