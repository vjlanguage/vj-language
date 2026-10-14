# VJ Product Logging Examples

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-016.4`  
**Status:** Server/game/tool examples use public `std.log` (`VJLANG-STDLIB-LAYER-002.2`)
for redaction and record shape against `VJLANG-LT-016.1`–`016.3`. Deterministic
test-output closure remains `VJLANG-LT-016.5`.

## Approach

Public `std.log` is shipped. These examples exercise:

1. Level + logger + message + fields record shape (`016.1`) via `formatCanonical`
2. Capture sink without opening files (`016.2` callback role) via `useCapture`
3. `[REDACTED]` leaf redaction for `password` / `token` / `apiKey` (`016.3`)
4. `passwordHash` preserved (not a denylist leaf)

## Lanes

| Lane | Logger | Events |
|---|---|---|
| Server | `server` | request admitted (`correlationId`, redacted `token`); auth failed (redacted `password`) |
| Game | `game` | tick field; asset missing with redacted `apiKey` |
| Tool | `tool` | scan start; scan failed with redacted `token` and `exitCode` |

## Evidence

- Fixture: `tests/misc/testProductLoggingExamples.vj`
- Gate: `scripts/checks/language/check_vj_product_logging_examples_vm_native.sh`
- Contract check: `scripts/checks/language/check_vj_product_logging_examples_contract.py`
