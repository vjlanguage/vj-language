# VJ Express relocation matrix contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P2-04-03`

The package relocation gate installs the real `vj-express` archive into two
repository-external consumer roots: a nested path and a path containing dots
and spaces. Each installation must retain the exact package manifest,
lockfile, and archive file set. A VJ fixture then imports the bare package
entry (`vj-express`) and the request subpath (`vj-express/request`) and must
pass through both VM execution and an O2 native build/run.

The negative control imports a wrong-case package subpath and must fail during
module resolution. This keeps package identity, manifest entry selection,
import spelling, filesystem target relocation, and VM/native target behavior
in one observed matrix without consulting the repository's `stdlib/express`
directory after installation.
