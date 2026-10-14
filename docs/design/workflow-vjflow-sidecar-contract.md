# VJ Workflow `.vjflow` Sidecar Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Purpose

`workflow.vjflow` is a JSON presentation sidecar for one canonical
`workflow.vj` artifact. It is never an executable workflow definition and
cannot be supplied to the VJ parser, Workflow IR lowerer, bytecode compiler,
runtime, orchestrator, or executor as a semantic input.

The implementation owner is `include/vj/workflow_sidecar.hpp` and
`src/workflow/compiler/workflow_sidecar.cpp`.

## Version 1 Shape

```json
{
  "schemaVersion": 1,
  "artifact": {
    "sourceHash": "sha256 hex",
    "artifactAbiVersion": 1,
    "workflowProfileVersion": 1,
    "workflowIrAbiVersion": 1,
    "bytecodeVersionMajor": 1,
    "bytecodeVersionMinor": 0,
    "bytecodeVersionPatch": 0
  },
  "operations": [
    {
      "id": 1,
      "source": { "line": 2, "column": 3, "endLine": 2, "endColumn": 3 }
    }
  ],
  "layout": {},
  "viewport": {},
  "comments": {},
  "groups": {},
  "collapsed": {},
  "provenance": {},
  "extensions": {}
}
```

`operations` is derived only from the source-backed artifact's Workflow IR.
Each entry contains a stable operation ID and source anchor, but no operation
kind, binding, branch, edge, retry policy, connector configuration, or other
semantic data.

The presentation objects have these responsibilities:

| Field | Allowed content |
| --- | --- |
| `layout` | node positions and visual geometry |
| `viewport` | zoom and camera state |
| `comments` | annotations and review notes |
| `groups` | visual grouping only |
| `collapsed` | Canvas expand/collapse state |
| `provenance` | Canvas/editor provenance metadata |
| `extensions` | forward-compatible nonsemantic UI metadata |

## Compatibility and Rejection Rules

- `schemaVersion` other than `1` is rejected as unsupported.
- Unknown top-level fields are rejected. `extensions` is the only extension
  container, so future UI metadata cannot accidentally become workflow syntax.
- Every presentation field must be a JSON object.
- Operation IDs must be positive and unique; each source anchor must be
  complete and positive.
- A sidecar applies only when its full artifact identity and complete
  operation/source mapping equal the loaded `workflow.vj` artifact.
- Source hash, Workflow Profile, IR ABI, bytecode version, operation ID, or
  source-anchor mismatch is `STALE_ARTIFACT`; Canvas must not apply the
  sidecar's view state until it is regenerated or explicitly migrated.
- An explicit rebase is the only migration path after a source edit. It copies
  only `layout`, `viewport`, `comments`, `groups`, `collapsed`, `provenance`,
  and `extensions`, then derives a new artifact identity and complete mapping
  from the freshly compiled VJ source. It never preserves a prior identity,
  mapping, binding, edge, or other executable meaning.

## Nonsemantic Invariant

Changing a sidecar may alter Canvas presentation only. It cannot alter the VJ
source hash, Workflow IR, bytecode identity, runtime behavior, or activity
binding resolution. The sidecar create API accepts a compiled VJ artifact and
derives mappings from it; there is no API that constructs an artifact from a
sidecar.

## Evidence

`zig build test-workflow-sidecar test-workflow-artifact
test-workflow-source-lowering` passed on 2026-07-19. The sidecar test proves
JSON round trip, complete artifact/mapping match, layout-only changes retaining
artifact identity, rejection of unknown top-level fields and unsupported
versions, stale rejection after VJ source changes, and explicit rebase retaining
presentation data while deriving a new identity/mapping. The companion artifact
and source-lowering tests prove the sidecar remains attached to the real VJ
parser, semantic, Workflow IR, and VM path.
