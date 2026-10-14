# Workflow Source Document Contract v1

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Canonical Persistence Boundary

A source-backed workflow document persists only:

```text
workflowId
revision
entryName
workflow.vj source bytes
workflow.vjflow sidecar bytes
```

The source document store validates every write through:

```text
workflow.vj -> lexer -> parser -> semantic analysis -> Workflow IR
workflow.vjflow -> sidecar schema -> artifact identity/mapping match
```

It rejects the write if source compilation fails, the sidecar is malformed, or
the sidecar belongs to a different source artifact. An omitted sidecar creates
an empty canonical `.vjflow` presentation sidecar from the validated artifact.

The store owns optimistic revision control. Creation requires expected revision
`0`; updates require the exact current revision; stale writes return
`CONFLICT`. SQLite/WAL with synchronous full durability is the local storage
baseline.

## Local API v1

`vj-workflow-source-api` exposes these JSON-lines source operations:

| Operation | Request fields | Behavior |
| --- | --- | --- |
| `saveSourceWorkflow` | `workflowId`, `entryName`, `source`, `expectedRevision`, optional `sidecar`, optional `rebaseSidecar` | Compiles source, validates/generates sidecar, then writes atomically. A stale supplied sidecar is rejected unless `rebaseSidecar:true` explicitly requests presentation-only rebase against the newly compiled artifact. |
| `getSourceWorkflow` | `workflowId` | Returns persisted source, sidecar, entry name, and revision. |
| `compileSourceWorkflow` | `workflowId` | Recompiles persisted source and verifies the persisted sidecar against the resulting artifact before returning its identity and Workflow IR ABI. |
| `validateSourceWorkflow` | `entryName`, `source`, optional `sidecar` | Validates ephemeral source through the same artifact pipeline without persistence. |

These operations are the new production document path. They do not accept a
JSON control-flow definition.

Successful validation/compilation returns an engine-derived operation projection
with stable ID, kind, binding, and complete source anchor, plus artifact
identity. Failed validation returns an engine diagnostic based on the real
artifact phase (`parse`, `semantic`, or `lowering`) and compiler result fields;
Canvas must render it as engine authority rather than synthesize a browser
diagnostic.

The compile result also contains `editableAst`, the engine-derived lossless
projection of the currently published Canvas-editable VJ Workflow subset. It
uses recursive `{kind:"block", operations:[...]}` blocks; `if` entries expose
explicit `then` and `else` child blocks derived from Workflow IR child roles.
Canvas must consume this projection rather than infer branch ownership from a
flat operation order or parse VJ with a browser-owned grammar.

The same source contract is available from the loopback-only HTTP host:

| HTTP operation | Endpoint |
| --- | --- |
| Load | `GET /v1/source-workflows/{workflowId}` |
| Save | `PUT /v1/source-workflows/{workflowId}` |
| Validate | `POST /v1/source-workflows/{workflowId}/validate` |
| Compile | `POST /v1/source-workflows/{workflowId}/compile` |

The HTTP service remains loopback-only at this stage. Its source route is
deliberately separate from the historical `/v1/workflows/{workflowId}` JSON
document route.

## Retired JSON Prototype

WAM-005 removed the former `WorkflowDocument` JSON definition store,
`saveWorkflow`, `getWorkflow`, `compileWorkflow`, `/v1/workflows/*` HTTP
routes, Canvas JSON transports, and JSON-to-Workflow-IR compiler. There is no
runtime compatibility path or implicit JSON conversion. The source contract in
this document is the only workflow document API.

## Evidence

`zig build test-workflow-source-document-api
test-workflow-source-document-http-api test-workflow-document-api
test-workflow-sidecar test-workflow-artifact test-workflow-source-lowering`
passed on 2026-07-19. The source API proof uses a separate real process and
SQLite database to save source, generate and return a sidecar, reload it,
validate and compile the persisted source, return source-derived operation
anchors, reject a stale sidecar after source changes, explicitly rebase its
presentation payload only when requested, and reject semantically invalid VJ
with an engine diagnostic without creating a document. The loopback HTTP proof
covers `PUT`, `GET`, `POST validate`, `POST compile`, stale-sidecar rejection,
and explicit rebase. The same source/HTTP tests prove a nested `if` projection
retains explicit `then` and `else` children. The historical API regression also
passed unchanged, proving migration retention has not become a fallback path
for the new source API.
