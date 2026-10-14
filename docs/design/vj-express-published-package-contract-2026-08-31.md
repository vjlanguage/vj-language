# VJ Express published package contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P2-04-01`

`stdlib/express` is published as the `vj-express` source package. Its npm and
VJ manifests share the current VJ release identity from `VERSION`, use
`mod.vj` as the package entry, and publish exactly the top-level VJ modules,
README, and both manifests. The framework has no external VJ package
dependencies: its `std.*` imports are provided by the VJ runtime distribution.

`vjblog/package.json` and `vjblog/vj.json` must resolve the same package
identity through `^<current-release>`. The package closure is verified from
real `npm pack` archives extracted into a temporary package-local
`node_modules/vj-express` directory. The relocated closure must execute the
VJBlog migration and test-mode API through both VM source execution and an O2
native executable build/run. A copied manifest with a changed package
identity is a required negative case and must fail before runtime execution.

This contract proves source-package identity and closure only. Clean npm
installation, path relocation policy, and prohibition of repository fallback
are separate P2-04 tasks.
