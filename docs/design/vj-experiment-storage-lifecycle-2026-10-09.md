# Experiment Storage Lifecycle

Date: 2026-10-09
Status: Required contract for new acquisitions; automatic closeout is not yet implemented.

## Ownership

Every experiment owns one unique evidence directory and one explicit generated-product prefix. Evidence is retained outside build/cache storage. A running build, acquisition, replay, or diagnosis keeps its products leased. Build completion alone does not release an experiment's products. Shared caches are not owned by a single experiment and must not be deleted by its closeout.

## Bounded acquisition

New sustained producers must validate every response online before counting it. Retain exact counts, bounded histograms or exact latency sequences, CPU/resource observations, input identities, complete commands and build configuration, and deterministic correctness/replay data. Preserve every invalid response and its request context. Successful repetitive bodies and headers must not be expanded into millions of nested JSON objects: use streaming compressed records when raw replay needs them. Hashes alone cannot replace records required to replay or audit correctness. A summary or percentile alone cannot replace the latency evidence used to derive it.

Record the storage budget, current bytes, and projected bytes in the acquisition state. Budget exhaustion is a retained acquisition failure, never permission to silently drop samples or overwrite previous evidence. Storage-related instrumentation must remain outside scored timing or have equal disclosed treatment on both sides. Contract and producer changes require fresh input identities.

## Terminal states

Both success and failure enter closeout. Retain failed runs and process-retirement failures. A cancelled experiment must establish child/process-group retirement before releasing generated storage. A state file alone is not proof that a process stopped; verify the live handle and then retain its terminal receipt.

## Closeout sequence

1. Finish acquisition and required independent replay; record unresolved checks explicitly.
2. Retire all child/process groups and native resources, retaining exit and cleanup receipts.
3. Authenticate commands, source snapshot, inputs, binary identities, results, failures, and derivation/replay records.
4. Losslessly compress large raw records or place them in a lossless archive. Verify restored bytes against every original identity before deleting duplicate originals. Retain an archive index and documented extraction/replay command so references remain recoverable.
5. Publish a closure receipt naming the exact archive, verified entries, checks completed or failed, outstanding reproduction needs, and product lease release.
6. Delete only the experiment-owned generated prefix after lease release and verification that no mapped executable, open file, process, or ongoing experiment uses it. Do not infer eligibility from age or absence of handles alone.
7. Record actual bytes before/after, released paths, retained archive identity, and deletion failures. A failed cleanup remains outstanding and must not be reported as complete.

Historical sealed evidence remains immutable. Compression migration must preserve authenticated originals and provide an explicit old-path-to-archive-entry mapping. Rebuilt products receive fresh identities; old scores do not qualify a rebuild.

## Retention matrix

| Data | Default disposition at closeout |
| --- | --- |
| Small report, command, environment allowlist, identities, closure receipt | Keep readable |
| Raw responses, exact latency records, verbose logs, source snapshots | Lossless compressed retention with verified replay mapping |
| Failed response and associated request | Always retain; compress losslessly |
| Experiment binary, object files, temporary database and profiling output copied into evidence | Release after archive/replay and lease checks |
| Shared Zig/compiler cache | Separate maintenance owner; not experiment closeout |
| Unarchived or actively leased data | Keep until its owner completes closeout |

## Current acquisition

The mainstream representative baseline is still building. Its product prefix must remain leased through telemetry qualification and scored acquisitions. Its source identities and build logs are already written directly into its unique evidence directory. The old telemetry diagnostic expands every successful response into JSON and pins a historical build matrix; the new producer must replace that storage owner rather than retain its output model.
