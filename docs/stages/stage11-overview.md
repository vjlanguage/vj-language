# Stage 11 Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Stage 11 makes the VJ language surface read like one language instead of a mix of VJ and transplanted C naming.

The target is full camelCase convergence across the VJ-facing source surface:

1. standard library
2. `stdlib/express`
3. `vjblog`
4. examples
5. canonical tests
6. tutorials and docs snippets
7. tooling and gates that define or enforce VJ naming

This stage is not about preserving older snake_case habits.
This stage is about making the VJ code style internally consistent and product-grade.

## Naming Policy

VJ source is camelCase-first:

- files: `lowerCamelCase.vj`
- functions: `lowerCamelCase`
- variables and fields: `lowerCamelCase`
- modules: `lowerCamelCase`
- types: `PascalCase`

`snake_case` remains acceptable for repository implementation code in C/C++, Zig, shell, and external/vendor boundaries, but not as the primary style for the VJ language surface.

## Why Stage 11 Exists

Stage 9 only closed the launch-critical camelCase gate for the Express/stdlib GA surface.
That was necessary, but it was not whole-repo convergence.

The remaining VJ-facing surface is still visibly fragmented.
That fragmentation now hurts:

- perceived language quality
- Express and `vjblog` product consistency
- example/tutorial readability
- first impression of the standard library
- future docs generation consistency
- linter/formatter credibility

## Current Baseline Snapshot (2026-07-04)

Machine scan across `stdlib/`, `examples/`, and `tests/`:

| Area | `.vj` files | underscore filenames | functions | underscore functions | export funcs | underscore export funcs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `stdlib` | 44 | 0 | 1,112 | 208 | 884 | 0 |
| `examples` | 212 | 201 | 671 | 259 | 21 | 0 |
| `tests` | 322 | 299 | 11,349 | 10,928 | 88 | 11 |
| Total | 578 | 500 | 13,132 | 11,395 | 993 | 11 |

Additional observation:

- the launch-scope public API gate from Stage 9 worked, but long-tail VJ source remains predominantly snake_case
- `stdlib` filename debt is closed; remaining work there is symbol-level cleanup
- `examples` debt is broad and user-visible, so it is the next product-critical wave
- `tests` contain the largest raw debt and must be split between canonical usage tests and historical/fixture debt

## Stage 11 Strategy

Stage 11 should execute in this order:

1. close remaining `stdlib` VJ naming debt completely
2. fully close `stdlib/express` and `vjblog` as product-facing VJ application/framework surfaces
3. migrate all public-facing and docs-facing examples to camelCase
4. migrate canonical tests that define intended VJ usage
5. add a whole-repo VJ naming gate with explicit allowlist debt only where intentionally deferred
6. clean long-tail historical fixtures until no important VJ-facing snake_case debt remains

## Product Rules

- Prefer direct renames and real source convergence, not alias layers.
- Do not preserve old snake_case VJ APIs just for compatibility comfort.
- If a VJ naming issue is rooted in tooling, fix the tooling/linter/gate directly.
- Treat `stdlib/express` and `vjblog` as first-class product surfaces, not as internal exceptions.
- Treat examples and docs snippets as product surface, not as throwaway files.
- Canonical tests define public usage and must read like intended VJ code.
- Historical fixtures may be deferred only when they are explicitly labeled as debt.

## Queue

Primary execution document:

- [stage11-vj-camelcase-convergence.md](stage11-vj-camelcase-convergence.md)

## Completion Signal

Stage 11 is complete only when:

- all remaining intended VJ-facing standard-library APIs are camelCase
- `stdlib/express` and `vjblog` no longer expose or teach snake_case VJ naming on their active source surfaces
- public examples and docs examples are camelCase
- canonical tests no longer teach snake_case usage
- a repo gate prevents new snake_case VJ debt from being introduced
- all remaining exemptions are explicit, narrow, and non-canonical
