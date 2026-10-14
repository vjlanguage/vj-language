# VJ Express no-local-fallback contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P2-04-04`

When an application has an installed `vj-express` directory in an ancestor
`node_modules`, that directory owns the package identity and subpath closure.
A missing subpath is a package error; resolution must not continue into a
different configured package root such as a repository or bundled
`stdlib/express` copy. This prevents a source tree from silently replacing
the installed package for only part of an application.

The focused gate installs the real archive, adds a same-name decoy under a
local `stdlib/express` root, proves the installed bare package through VM and
native O2 execution, and requires a missing package subpath to fail in both
execution paths rather than resolving the decoy.
