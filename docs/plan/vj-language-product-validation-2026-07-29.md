# VJ representative product validation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-FOUNDATION-014`

The foundation is validated against three product shapes without adding
domain-specific language syntax:

| Product shape | Fixture | VM | Native |
|---|---|---:|---:|
| Server | `examples/demos/serverSimple.vj` — imports `std.net`, binds port 8080, and reports a live listener | pass | exit 0; listener smoke passed |
| Game/update loop | `examples/tests/12GameSimple.vj` — structs, state update, and health transition | pass | exit 0 |
| CLI/compiler tool | `examples/advanced/01Generics.vj` — functions, structs, pairs, and generic-shaped utility flow | pass | exit 0 |
| Shared product foundation | `tests/misc/testTypedCollectionsProductAcceptance.vj` — server aggregation, game inventory/state, and compiler symbol table | pass | exit 0 |

## Findings

- The same core language surface is sufficient for stateful game and tool
  programs without async or Web-specific syntax.
- Typed collections cover the shared product data structures and retain their
  values across VM/native execution.
- The server sample proves the current VM network ingress path can bind a
  listener, but this turn does not claim a full HTTP lifecycle or native server
  release acceptance.
- No new language defect was reproduced in these three samples. Future
  complexity must enter as a finite owner task with a reproducing fixture.

Verification commands:

```text
$VJ_ARTIFACT_ROOT/bin/vj run examples/demos/serverSimple.vj
$VJ_ARTIFACT_ROOT/bin/vj build examples/demos/serverSimple.vj --emit exe -o <temp>/server.out
$VJ_ARTIFACT_ROOT/bin/vj run examples/tests/12GameSimple.vj
$VJ_ARTIFACT_ROOT/bin/vj build examples/tests/12GameSimple.vj --emit exe -o <temp>/game.out
$VJ_ARTIFACT_ROOT/bin/vj run examples/advanced/01Generics.vj
$VJ_ARTIFACT_ROOT/bin/vj build examples/advanced/01Generics.vj --emit exe -o <temp>/tool.out
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCollectionsProductAcceptance.vj
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testTypedCollectionsProductAcceptance.vj --emit exe -o <temp>/product.out
```
