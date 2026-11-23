# VJ Documentation

## Current guidance

- [Accepted direction and change review](design/vj-agent-first-direction-2026-10-02.md)
- [Repository rules](../AGENTS.md)
- [Current source state and implementation scopes](design/vj-current-state-2026-10-02.md)
- [Active runtime backend validation plan](plan/vj-runtime-backend-validation-reset-2026-11-23.md)
- [Contribution policy](CONTRIBUTING.md)
- [Source setup](guides/first-time-setup.md)
- [Testing and evidence](guides/TESTING.md)
- [Package policy and implementation distinction](features/package-manager.md)
- [Documentation maintenance](guides/documentation-maintenance.md)
- [Cleanup plan](plan/vj-documentation-cleanup-2026-10-02.md)
- [Audit and per-file inventory](completed/vj-documentation-reconciliation-audit-2026-10-02.md)

Product direction and review policy are accepted. Implementation, performance,
platform, and release acceptance require separate evidence for the exact owner.
Foundation contracts are next development work, not completed language features.

## Scoped and historical records

- [Optional Linux musl GA output](plan/vj-optional-linux-musl-ga-output-2026-10-25.md)
  records the accepted opt-in ARM64 OpenWrt release scope; implementation and
  target-specific qualification are pending, and it does not block base GA.

[Design records](design/README.md) retain their own status and implementation scope.
Older [references](reference/), [API notes](api/), [architecture](design/architecture-overview.md),
[release records](project/RELEASE.md), [stages](stages/README.md), and
[migration records](migration/cpp20/README.md) are retained under applicability
notices. Their examples are not current verified quick starts.

[Plans](plan/), [completed records](completed/), and [research](research/) are evidence
and proposals, not automatic work queues. Historical unchecked items stay historical.
[Evidence archives](research/evidence/) retain original observations; missing local
evidence is marked unavailable in referencing prose, not replaced with a new result.

Use the per-file inventory to locate a document and its lifecycle. Do not treat a
directory listing, feature list, old version, or completion checkbox as current
product truth. Current entry points never route work into retired queues.
