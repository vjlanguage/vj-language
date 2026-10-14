# Express Workaround Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This file tracks the remaining workaround-shaped text and patterns that still show up in the Express release surface.

Scope for this scan:

- `stdlib/express/**`
- `tests/express/**`
- `docs/express/**`

Scan date: 2026-06-28

## Summary

No executable workaround code was found in `stdlib/express/**` or `tests/express/**` during this pass.

The remaining hits are documentation, historical audit notes, or explanatory comments that still mention compatibility-era language. Those still matter for commercial-readiness truthfulness, but they are not runtime workaround paths.

Any temporarily retained workaround-shaped text in this inventory is outside the GA-supported Express contract until it is either removed or explicitly archived as historical-only context.

While the public line is still below GA, every retained workaround-shaped row below must carry an explicit demotion note or explicit removal condition instead of being left as implied future cleanup.

## Inventory

| File | Symptom | Original bug class | Owning root-cause lane | Current owner | Current GA-withheld demotion or removal note |
| --- | --- | --- | --- | --- | --- |
| `docs/express/KNOWN_ISSUES.md` | Historical workaround notes are kept as archive text instead of a live implementation guide. | Historical compiler/runtime regressions now covered by dedicated regressions. | No active `VJ Language C++ source-layer root cause`; historical notes only. | Stage 9C Express docs owner | Demoted to archive/reference-only now; remove any remaining workaround-era prose during the next Express doc-history cleanup rather than treating it as GA guidance. |
| `stdlib/express/README.md` | Legacy string-registration and compatibility-helper language still appears in onboarding copy. | Route registration / handler dispatch migration from legacy compatibility surfaces. | No active `VJ Language C++ source-layer root cause`; documentation-only residual language. | Express docs owner | Demoted below the GA workaround-free contract until the onboarding copy is rewritten to remove the residual compatibility-era wording. |
| `docs/express/vj-express-framework.md` | The architecture doc still contains repeated compatibility, legacy, and serialized-transport wording. | Post-fix doc drift after removal of old transport/state shapes. | No active `VJ Language C++ source-layer root cause`; documentation-only residual language. | Express architecture docs owner | Keep this wording explicitly architecture/history-only while GA is withheld; remove or rewrite the compatibility-era framing before promoting this text as GA-facing architecture guidance. |
| `docs/express/troubleshooting.md` | Troubleshooting guidance still references compatibility wrappers and legacy repro shaping. | Support-doc carryover from the workaround era. | No active `VJ Language C++ source-layer root cause`; support documentation migration task. | Express support docs owner | Demoted to support-only guidance now; remove or fully reclassify the workaround-era wording before any GA support promise points readers here as canonical API behavior. |
| `docs/express/node-express-gap-audit.md` | The gap audit still uses legacy compatibility framing for historical product gaps. | Historical product-gap tracking, not an active runtime bug. | No active `VJ Language C++ source-layer root cause`; historical product-gap inventory only. | Stage 9C audit owner | Keep this file historical/audit-only while GA is withheld, and remove the old compatibility framing before using it as current product guidance again. |

## Removal Rule

Keep the inventory until the remaining compatibility-era wording is either:

- removed from public-facing docs, or
- explicitly retained as archival history outside the GA-supported contract, with a removal condition.

Do not use this file as an implementation guide. It is a tracking artifact only.
