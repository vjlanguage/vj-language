# VJ `run` artifact-selection contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

P2-03-02 defines automatic selection for a development invocation of
`vj run app.vj`. Production artifact startup remains the explicit `vj start`
or `vj-server` path.

## Selection order

For an ordinary source run, without watch mode or cache-preparation-only
options, VJ evaluates the same-stem `app.vjimg` first. The image is eligible
only when its adjacent `app.vjimg.manifest` has schema
`vj-prepared-run-1`, the exact runtime version, the canonical source and image
paths, a matching SHA-256 source fingerprint, and a structurally valid
prepared image for the current runtime/target. A valid candidate runs through
the prepared restore/deserialize-main path without source compilation.

If no valid prepared candidate exists, VJ evaluates the existing run-cache
manifest and linked module graph. If that cache is valid, it runs the cache
without source compilation. Otherwise it compiles and runs the source, then
may publish the development cache according to the existing cache policy.

Prepared-image or run-cache invalidation is therefore a development fallback
to the next lower source-owned mode. It is not a production artifact fallback:
`vj start` rejects invalid bundles instead of compiling source.

## Evidence

`scripts/checks/stages/check_vj_run_artifact_selection.py` builds a prepared
image and verifies prepared selection, changes the source and verifies
source-fingerprint invalidation, verifies a warm run-cache hit, corrupts the
prepared manifest and verifies source fallback, and runs the changed fixture
through native AOT as the parity control. The source trace is required to be
absent from the prepared selection output; the native control remains on
ordinary `main`.
