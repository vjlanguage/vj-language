# Stage12.1 Follow-up Archive: vjblog MVC/MVP + VEJS Convergence Debt

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This file stores residual migration debt that remains after Stage12.1 closure so it is not mixed into the active Stage12.1 queue.

## Moved Debt (from `docs/plan/vjblog-ssr-template-mvc-refactor-plan.md`)

- discovery XML/text request assembly is now split into `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, and `src/public/robotsRequestSupport.vj`, but the concrete template execution fallback policy still converges in `src/public/discoveryExecutionSupport.vj`; if those surfaces continue diverging, the execution layer may also deserve a per-surface split instead of one shared discovery executor
- `src/public/pageRequestSupport.vj` is now narrower, but it still centralizes the standard public page request shape for multiple public surface families and can likely be split further once the remaining page-family seams settle
- `src/public/pageExecutionSupport.vj` is now narrower after layout execution moved into `src/public/layoutExecutionSupport.vj`, but it still owns shared page-level fallback policy for multiple HTML surfaces and can likely be split further once more page-surface owners stabilize
- `src/public/discoveryExecutionSupport.vj` now owns discovery XML/text fallback execution, but it still encapsulates fallback-template resolution for multiple discovery surfaces and may deserve a further split if feed/sitemap/robots execution diverges
- `src/services/markdownHtmlContract.vj` now sits on top of dedicated `markdownTemplateSupport` and `markdownTagScanner` layers, but it still owns substantial non-page HTML normalization/transformation policy in code such as raw-html omission cleanup and structural rewrite control flow, so the service split is progress but not yet the end of template/process separation inside the markdown render pipeline

## Note

Retained as non-blocking follow-up debt for the next loop.
