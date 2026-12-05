# Retired JSON Workflow Document Prototype

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical reference.

This file is retained only as a historical tombstone for the pre-WAM-005 JSON
workflow prototype. The former JSON definition store, `workflow_document.h`,
`saveWorkflow`, `getWorkflow`, `compileWorkflow`, and `/v1/workflows/*` routes
were removed on 2026-07-19.

The linked [source-document proposal](workflow-source-document-contract.md)
records a later migration design, but its service operations and HTTP routes are
not present in the current repository source. The compiler, Workflow IR,
artifact, runtime, and sidecar implementations do not by themselves establish
a persisted workflow-document API.
