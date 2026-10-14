# VJ Runtime Superset: package script run Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_run` package-tool boundary on 2026-08-31.

## Boundary

`pm_run` loads the project manifest, resolves a named package script, and
executes it from the project root. It is a C++ package-tool API, not a VJ
standard-library function, so no VM/native VJ fixture applies. The owning
native CLI tests are the evidence source.

## Result representation

The public API returns `VJPackageRunResult`:

- `value` is true only when the script exits with code zero.
- `exit_code` preserves the process exit code, including non-zero script
  exits.
- `error` classifies invalid input, manifest loading, absent scripts, missing
  script names, and execution failure.
- `message` carries the exact diagnostic and is null on success.

The CLI consumes the structured result directly, returning a script's own
non-zero exit code while using status 1 for invocation/setup failures. No
nullable or integer-sentinel compatibility path remains at `pm_run`.

## Verification

`zig build test-vjpm` passed 62/62 CLI tests, including named-script execution,
invalid manager input, and missing-script negative coverage. This does not
close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
