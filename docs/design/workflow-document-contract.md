# Retired JSON Workflow Document Prototype

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This file is retained only as a historical tombstone for the pre-WAM-005 JSON
workflow prototype. The former JSON definition store, `workflow_document.h`,
`saveWorkflow`, `getWorkflow`, `compileWorkflow`, and `/v1/workflows/*` routes
were removed on 2026-07-19.

There is no compatibility compiler, runtime fallback, or automatic JSON-to-VJ
conversion. The active workflow persistence and API contract is
[Workflow Source Document Contract v1](workflow-source-document-contract.md):
canonical `workflow.vj` source plus a nonsemantic `workflow.vjflow` sidecar.
