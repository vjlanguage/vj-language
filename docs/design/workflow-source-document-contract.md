# Historical Workflow Source Document Proposal (2026-07-19)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical proposal record, not a current product API.
> The source-document service, operation names, and HTTP routes described here
> were not found in the current repository source or build graph. The C++
> workflow compiler, artifact, runtime, and sidecar code are separate owners.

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

This proposal described source-backed operations that did not accept a JSON
control-flow definition. Do not treat them as currently available operations.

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

The proposal described a loopback-only HTTP service and separated its routes
from the earlier `/v1/workflows/{workflowId}` JSON document route. Neither
route family is established as a current API by the repository source.

## Retired JSON Prototype

The WAM-005 record says the former `WorkflowDocument` JSON definition store,
`saveWorkflow`, `getWorkflow`, `compileWorkflow`, `/v1/workflows/*` HTTP routes,
Canvas JSON transports, and JSON-to-Workflow-IR compiler were removed. The
current repository does not contain the replacement source-document service
described above; this page therefore records a proposed migration state, not a
current workflow document API.

## Evidence

The original 2026-07-19 report named
`test-workflow-source-document-api` and
`test-workflow-source-document-http-api` build targets. Those targets and the
corresponding service operations were not found in the current repository. The
reported test results are retained as historical evidence only; they do not
establish current API availability or acceptance.
