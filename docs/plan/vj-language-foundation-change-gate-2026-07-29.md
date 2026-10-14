# VJ language foundation change gate

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-FOUNDATION-016`

The foundation task list is closed after this document. Future language work
must enter as a new finite owner task; it must not reopen this historical list
or silently expand a completed bucket.

## Required proposal fields

Every accepted language or VJ-facing runtime change must identify:

1. the concrete product problem and at least one real reproducing fixture;
2. why a library/API or existing construct cannot solve it;
3. the new syntax/type/runtime surface and its complexity cost;
4. the VM and each supported native target impact;
5. diagnostics, formatter, editor, documentation, and naming impact;
6. compatibility and migration behavior, including rejected alternatives;
7. positive, negative, cross-module, VM/native, and product-shaped tests;
8. the owning contract document, focused verification command, and independent
   change record.

## Acceptance gate

Implementation is accepted only after the owning source layer is fixed, focused
tests pass, the canonical contract and supporting docs agree, deferred features
remain explicitly deferred, and the change has an independently reviewable
commit. A proposal that only adds a parser rule, wrapper, alias, compatibility
shim, or documentation claim does not pass this gate.

This gate preserves VJ's simple, gradual, product-oriented identity while still
allowing justified server, game, tool, desktop, and native-runtime evolution.

Language-platform selection must also clear
[`vj-language-product-bar-2026-08-02.md`](vj-language-product-bar-2026-08-02.md):
the mandatory five-question gate and the must / staged / must-not product bar.
A change that passes proposal fields here but violates that product bar is not
accepted.
