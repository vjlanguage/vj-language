# VEJS SSR Guidelines

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document defines the repository contract for server-rendered VEJS templates in VJ Express and `vjblog`.

## Status

- `VEJS` is the default template format for all new SSR page work.
- File-based SSR templates must use the `.vejs` extension.
- Legacy placeholder templates such as `{{title}}` remain supported only for compatibility surfaces that still call `templateRenderString(...)`, `templateRenderFileResult(...)`, `templateRenderFileWithConfigResult(...)`, or existing `.tpl` fixtures.
- Do not build new page surfaces on top of the legacy placeholder-only syntax.

## Template Syntax

Use these VEJS tags:

- Escaped output: `<%= expression %>`
- Raw output: `<%- expression %>`
- Conditional block: `<% if condition %> ... <% end %>`
- Loop block: `<% for item in items %> ... <% end %>`
- Include: `<% include "partials/card" %>`

Current expression guidance:

- Keep expressions simple and controller-prepared.
- Prefer booleans such as `showPagination`, `showAuthorCard`, `hasSelectedRows`.
- Avoid pushing normalization or branching complexity into templates.

## Include Rules

- Includes resolve relative to the current template first.
- If no relative match exists, include lookup falls back to configured `includeRoots`.
- Keep partial names stable and intention-revealing:
  - `partials/public/postCard`
  - `partials/public/postMeta`
  - `partials/admin/deleteConfirm`
- Shared partials must accept a stable data contract instead of depending on hidden global state.

## Escaping Rules

- Default rule: use `<%= ... %>`.
- Use `<%- ... %>` only for HTML that is already sanitized, trusted, or intentionally pre-rendered by the controller/view-model layer.
- Never pass unreviewed user input through raw output.
- Treat these as explicit raw-boundary examples:
  - stored `body_html`
  - prebuilt taxonomy link HTML
  - prebuilt author-card HTML
  - nested partial output already rendered through VEJS

## View-Model Guidelines

- Controllers/process layers own request parsing, auth, pagination, redirects, and repository orchestration.
- View-model builders own display-state shaping.
- Templates own presentation only.

Recommended view-model responsibilities:

- precompute booleans for optional sections
- precompute labels, URLs, and human-readable summary strings
- normalize empty-state copy
- provide already-grouped row data for lists and partials

Template responsibilities:

- render markup from prepared fields
- choose between already-prepared branches
- include shared partials

Templates must not:

- fetch data
- parse request state
- perform permission checks
- compute pagination math
- reconstruct domain rules from raw records

## Controller Vs Template Boundary

Put logic in the controller or view-model when it affects:

- routing behavior
- authorization
- persistence
- sorting/filtering/pagination
- canonical URLs
- error handling
- sanitization and trust boundaries

Keep logic in the template only when it is presentation-local:

- whether to render a prepared section
- whether to show an already-computed label
- iterating over already-shaped rows

## Legacy Placeholder Policy

Decision:

- Keep the old placeholder-only syntax supported for legacy compatibility APIs and existing regression fixtures.
- Do not extend that syntax for new SSR work.
- All new `vjblog` page migrations must use file-based `.vejs` templates and shared partials where appropriate.

Removal of the legacy placeholder path can happen only after:

- compatibility callers are migrated or intentionally retained
- fixture coverage is updated
- template API deprecation is announced in docs and tests
