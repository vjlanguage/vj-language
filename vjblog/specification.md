# VJ Blog specification history

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-12-05 -->
> **Applicability:** Historical proposal. This page is not the current product
> contract or an implementation checklist.

This 2026 design proposal preceded the maintained React/Vite client and
component-native JSON API. Its route layout, authentication assumptions, storage
and theme decisions, test commands, and success criteria were superseded as the
product evolved. The original proposal is not retained as agent-facing guidance.

## Current owners

- Product layout and supported workflows: [`README.md`](README.md)
- HTTP request and response contract: [`API_CONTRACT.md`](API_CONTRACT.md)
- Route assembly: [`src/api/applicationRoutes.vj`](src/api/applicationRoutes.vj)
- Database and persistence owners: [`src/db/repositories/`](src/db/repositories/)
- HTTP and authentication integration suites: [`tests/integration/`](tests/integration/)
- Release validation: [`../scripts/build/tooling/release_validate.sh`](../scripts/build/tooling/release_validate.sh)

The API contract and implementation are the current behavior owners. Their
presence does not imply that every documented route or product flow has passed
release acceptance.
