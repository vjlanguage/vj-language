# VJ Express clean npm install contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P2-04-02`

The clean-install gate consumes only the real `npm pack` archive produced for
`vj-express`. It creates a consumer project outside the repository, uses an
isolated npm user configuration and cache, runs offline `npm install` with
scripts disabled, and requires a generated `package-lock.json` plus a real
`node_modules/vj-express` directory. The installed file set must exactly match
the archive inventory, resolve the current release identity, contain no
symlinks or nested `node_modules`, and retain no repository source path.

The negative control installs an archive whose package version was tampered
after copying the source package. Installation itself may unpack that archive,
but the clean-install identity gate must reject it before it can count as the
published `vj-express` package. This task proves npm installation isolation;
runtime migration/API execution remains covered by P2-04-01 and later clean
machine gates.
