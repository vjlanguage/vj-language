# VJ Compatibility and Migration Policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-043.1` … `VJLANG-LT-043.5`  
**Status:** Stage Five compatibility/migration policy locked.  
**Current identity:** `VERSION` → `v1.0.0-beta.1` (C++20 migration prerelease).

## 043.1 Semantic versioning boundaries
(`VJLANG-LT-043.1`)

VJ follows SemVer for the language + public stdlib + public CLI contract once a
GA line exists. Until GA:

| Version class | Compatibility promise |
|---|---|
| `1.0.0-beta.N` (current) | Breaking changes allowed when a finite owner task + migration note exists; no silent aliases |
| `MAJOR` (post-1.0.0) | Breaking language/stdlib/CLI removals require MAJOR bump + migration fixtures |
| `MINOR` | Additive APIs, new diagnostics, new optional tools after gates |
| `PATCH` | Bug fixes that preserve documented public behavior |

Boundaries owned by this policy (not by ad-hoc PR habit):

- Public VJ syntax and semantics in the language reference
- Public `stdlib/std/*.vj` camelCase exports
- Public `bin/vj` CLI contract (`038`)
- Public C ABI in `include/vj/*.h`

Out of SemVer “public API” until promoted: `vjpm`, debug/profiler backends,
benchmarks, or retired product surfaces.

## 043.2 Deprecation diagnostics and migration windows
(`VJLANG-LT-043.2`)

| Phase | Behavior |
|---|---|
| Announce | Diagnostic `deprecated: <name> → use <replacement>` with owner task id |
| Window | At least one MINOR (or one prerelease train) while both paths exist **only** if the replacement is already the canonical owner |
| Remove | Hard error or delete; fixture proves old path fails |

Prerelease exception: incomplete features may be removed without a long window
when they were never documented as stable, but the removal still needs an owner
task and a negative fixture.

## 043.3 Formatter and automated-migration responsibilities
(`VJLANG-LT-043.3`)

| Tool | Responsibility |
|---|---|
| `vjfmt` | Format only; must not silently rewrite deprecated APIs into different semantics |
| Automated migrators | Optional, owner-authored scripts/fixtures per migration; never a substitute for root-cause language fixes |
| Docs | Claim wall + migration note required before shipping a breaking rename |

## 043.4 Reject implicit compatibility aliases
(`VJLANG-LT-043.4`)

Forbidden:

1. New `snake_case` public VJ APIs or dual-export shims “for comfort”
2. Alias wrappers that hide language/runtime bugs
3. Undocumented import redirects that preserve wrong behavior

Canonical style remains camelCase-first (Stage 11 / foundation naming gate).

## 043.5 Compatibility fixtures for supported migrations
(`VJLANG-LT-043.5`)

Every supported migration must have:

1. a negative fixture for the removed/deprecated form (or an explicit inventory
   if still temporary under RELEASE.md), and
2. a positive fixture for the canonical form.

Current Stage Five fixture lane:

- `tests/misc/testStageFiveCompatibilityCamelCase.vj` — canonical camelCase
  stdlib/task usage that must keep working across migrations
- Gate rejects inventing a snake_case alias “for migration comfort”

## Forbidden

1. Shipping compatibility aliases without an owner task and end date.
2. Using `vjfmt` as a silent semantic migrator.
3. Claiming GA SemVer stability while `VERSION` remains prerelease.

## Verification

```text
make check-vj-stage-five-compatibility-migration
```
