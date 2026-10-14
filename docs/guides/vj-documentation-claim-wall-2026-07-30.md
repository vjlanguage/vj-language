# VJ Documentation Claim Wall (Stage Five)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Owner tasks:** `VJLANG-LT-041.4`, `VJLANG-LT-041.5`  
**Date:** 2026-07-30

## CamelCase audit surface for Stage Five product docs

The following guides are the Stage Five product-doc set. Every fenced `vj`
snippet in them must use camelCase VJ naming (no new snake_case APIs):

- `docs/guides/vj-language-introduction.md`
- `docs/guides/vj-product-tutorials.md`
- `docs/guides/vj-runtime-boundaries.md`

Verification:

```text
python3 scripts/checks/stages/check_vj_stage_five_product_docs_contract.py
```

## Removed / forbidden claims

| Claim | Disposition |
|---|---|
| `async`/`await` as shipped concurrency | Reserved; use `std.task` |
| Hard-real-time GC / FPS | Refused; observability only |
| Public remote `vjpm` registry | Future scope (`040.4`) |
| Graphics/audio/input in core language | Deferred host contracts |
| Express/HTTP as Stage Four server identity | Non-HTTP TCP product fixture |
| `snake_case` as the VJ public style | Rejected; camelCase-first |

Historical guides under `docs/guides/` may still contain older examples; they
are not the Stage Five product-doc authority. Prefer the three guides above plus
the language/task/GC references.
