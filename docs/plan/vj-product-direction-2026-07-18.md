# VJ Direction — Retired Product Roadmap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Retired on 2026-08-07
**Replacement:** `vj-language-native-workflow-plan-2026-08-07.md`

This document formerly prioritized Workflow Canvas, industrial connectors,
ERPNext integration, distributed workflow infrastructure, and Siemens/WFC
comparison evidence. Those are no longer VJ project goals.

VJ now executes a language-only direction:

```text
VJ source -> parser/AST -> semantic analysis -> Workflow IR -> C++20 VM/native runtime
```

The replacement plan is the only priority authority for native workflow
language work. Siemens-related products, Canvas, industrial protocols, field
evidence, WFC scorecards, and product-leadership tasks are retired scope and
must not be selected, tested in CI, or used as acceptance evidence.

Historical product documents remain repository history only until their source,
tests, scripts, and build wiring are removed in a dependency-safe cleanup.
