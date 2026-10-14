# VJ Runtime Superset: package audit Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_audit` package-tool boundary on 2026-08-31.

## Boundary

`pm_audit` loads the project manifest and scans installed runtime and dev
packages for the currently implemented vulnerability patterns. It is a C++
package-tool API, not a VJ standard-library function, so no VM/native VJ
fixture applies.

## Result representation

The public API returns `VJPackageAuditResult`:

- `value` is true when the audit completes, including zero findings.
- `vulnerability_count` reports findings and `packages_scanned` reports scan
  coverage.
- `error` classifies invalid manager input and manifest loading failure.
- `message` carries the exact diagnostic and is null on success.

The CLI consumes the structured result and exits non-zero for setup failures;
zero findings are not confused with an invalid invocation.

## Verification

`zig build test-vjpm` passed 64/64 CLI tests, including clean audit output,
invalid manager input, and missing-manifest negative coverage. This does not
close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
