# Stage12.1 Track: `vjblog` MVC/MVP + VEJS Convergence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Finish the `vjblog` migration to the intended server-rendered architecture:

- views live in `.vejs`
- page/document render contracts are shaped by process/controller owners
- repositories/services do not leak page markup ownership
- `.vj` code does not directly assemble first-party page/document HTML as a normal authoring pattern

## Current State

- `vjblog/views/**/*.vejs` already owns the main admin/public page shells, forms, cards, partials, system snippets, and discovery templates.
- `vjblog/src/**` already has substantial request-owner and execution-owner splits.
- The remaining work is now about convergence and enforcement, not about redoing the entire app from scratch.

## Phase 0: Freeze The Live Baseline

- [x] freeze a truthful inventory of the remaining `vjblog` render owners that still shape page/document output from `.vj`, including:
  - shared public request owners
  - shared public execution owners
  - discovery/document execution owners
  - markdown/system snippet owners that still sit on the render boundary
-  - Frozen 2026-07-09 inventory:
   - shared public request owners: `src/public/pageRequestSupport.vj`, `src/public/publishedPageRequestSupport.vj`, `src/public/archivePageRequestSupport.vj`, `src/public/contactPageRequestSupport.vj`, `src/public/mediaPageRequestSupport.vj`, `src/public/homePageRequestSupport.vj`, `src/public/searchPageRequestSupport.vj`, `src/public/previewPageRequestSupport.vj`, `src/public/errorPageRequestSupport.vj`, `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, `src/public/robotsRequestSupport.vj`, `src/public/discoveryTemplateRequestSupport.vj`
   - shared public execution owners: `src/public/pageExecutionSupport.vj`, `src/public/requestExecutionSupport.vj`, `src/public/layoutExecutionSupport.vj`, `src/public/discoveryExecutionSupport.vj`, `src/public/templateErrorExecutionSupport.vj`
   - discovery/document execution owners: `src/public/discoveryExecutionSupport.vj`, `src/public/feedRequestSupport.vj`, `src/public/sitemapRequestSupport.vj`, `src/public/robotsRequestSupport.vj`, `src/public/discoveryTemplateRequestSupport.vj`, `src/public/templateErrorExecutionSupport.vj`
  - markdown/system snippet owners on render boundary: `src/public/themeCssSupport.vj`, `src/services/markdownTemplateSupport.vj`, `src/services/markdownHtmlTaskLists.vj`, `src/services/markdownHtmlSliceSupport.vj`, `src/services/markdownHtmlAttributeSupport.vj`, `src/admin/templateSupport.vj`, `src/admin/viewModels/templateErrors.vj`
- [x] classify every remaining owner in that inventory as exactly one of:
  - `view template owner`
  - `view-model owner`
  - `request owner`
  - `execution owner`
  - `non-page HTML/text transform owner`
  - `src/public/pageRequestSupport.vj` — `request owner`
  - `src/public/publishedPageRequestSupport.vj` — `request owner`
  - `src/public/archivePageRequestSupport.vj` — `request owner`
  - `src/public/contactPageRequestSupport.vj` — `request owner`
  - `src/public/mediaPageRequestSupport.vj` — `request owner`
  - `src/public/homePageRequestSupport.vj` — `request owner`
  - `src/public/searchPageRequestSupport.vj` — `request owner`
  - `src/public/previewPageRequestSupport.vj` — `request owner`
  - `src/public/errorPageRequestSupport.vj` — `request owner`
  - `src/public/feedRequestSupport.vj` — `request owner`
  - `src/public/sitemapRequestSupport.vj` — `request owner`
  - `src/public/robotsRequestSupport.vj` — `request owner`
  - `src/public/discoveryTemplateRequestSupport.vj` — `request owner`
  - `src/public/pageExecutionSupport.vj` — `execution owner`
  - `src/public/requestExecutionSupport.vj` — `execution owner`
  - `src/public/layoutExecutionSupport.vj` — `execution owner`
  - `src/public/discoveryExecutionSupport.vj` — `execution owner`
  - `src/public/templateErrorExecutionSupport.vj` — `execution owner`
  - `src/public/themeCssSupport.vj` — `non-page HTML/text transform owner`
  - `src/services/markdownTemplateSupport.vj` — `non-page HTML/text transform owner`
  - `src/services/markdownHtmlTaskLists.vj` — `non-page HTML/text transform owner`
  - `src/services/markdownHtmlSliceSupport.vj` — `non-page HTML/text transform owner`
  - `src/services/markdownHtmlAttributeSupport.vj` — `non-page HTML/text transform owner`
  - `src/admin/templateSupport.vj` — `non-page HTML/text transform owner`
  - `src/admin/viewModels/templateErrors.vj` — `view-model owner`
- [x] update `docs/plan/vjblog-ssr-template-mvc-refactor-plan.md` so its live-graph summary matches the current filesystem and no longer preserves stale owner claims as if they were still canonical

## Phase 1: Public Render-Boundary Convergence

- [x] extract the next smallest remaining public page-family request seam out of `vjblog/src/public/pageRequestSupport.vj` so one fewer concrete page/document family depends on the broad shared owner
- [x] extract the next smallest remaining public HTML fallback seam out of `vjblog/src/public/pageExecutionSupport.vj` so one fewer concrete page/document family depends on the broad shared execution owner
- [x] decide whether `vjblog/src/public/discoveryExecutionSupport.vj` should stay shared or split per discovery surface by proving the current feed/sitemap/robots fallback policy is either:
  - truly identical and stable
  - or different enough to justify a per-surface execution split
-   Decision recorded: keep shared. All three discovery flows (`feed`, `sitemap`, `robots`) differ only in request payload (`templateName`, `fallbackTemplateName`, and `contentType`) and are routed through the same request-kind execution branch in `src/public/requestExecutionSupport.vj`, so execution policy is identical and stable.
- [x] remove the next remaining temporary forwarding/duplicate request owner that exists only because the public page-family boundaries have not fully settled yet

## Phase 2: Markdown/System Render Boundary Cleanup

- [x] freeze the long-term ownership rule for markdown/system template snippets so VEJS-backed snippet rendering, HTML transformation, and raw string cleanup are not mixed arbitrarily across service modules
   - Frozen rule (2026-07-09):
     - `src/services/markdownTemplateSupport.vj`, `src/admin/templateSupport.vj`, and `src/services/markdownHtmlTaskLists.vj` own template-output and snippet normalization decisions that require VEJS-aware decisions.
     - `src/services/markdownHtmlSliceSupport.vj`, `src/services/markdownHtmlAttributeSupport.vj`, and `src/public/themeCssSupport.vj` own structural HTML/token traversal and cleanup helpers that should stay transport-neutral.
     - `src/admin/viewModels/templateErrors.vj` remains view-model only and must not decide render transport or inline document fallback policy.
     - `src/public/pageExecutionSupport.vj` and `src/public/requestExecutionSupport.vj` remain request/execution owners and must not own markdown-system cleanup policy.
- [x] extract one more concrete markdown/system render boundary out of a mixed helper module if the current owner still combines:
  - VEJS snippet rendering
  - HTML traversal/rewrite control flow
  - fallback text/document policy
- [x] ensure the remaining markdown/system `.vj` owners are documented as transform/execution layers rather than being mistaken for normal page-view ownership

## Phase 3: Anti-Regression Guardrails

- [x] add a repository guardrail that detects newly introduced first-party page/document HTML string assembly inside `vjblog/src/{admin,public,web}` `.vj` files while allowing documented non-page transform helpers
  - 2026-07-09: `scripts/checks/stages/check_stage12_1_vjblog_html_guardrail.py` added. The guardrail currently scans `vjblog/src/{admin,public,web}` `.vj` files for inline HTML-tag string literals in `string.concat`/direct return/assignment sites. `vjblog/src/public/postTocSupport.vj` is retained as a documented non-page transform helper allowlist entry.
- [x] document the allowed exceptions explicitly so the guardrail does not punish:
  - HTML escaping helpers
  - XML escaping helpers
  - markdown tag scanners
  - other non-page structural text transforms
  - Implemented in `scripts/checks/stages/check_stage12_1_vjblog_html_guardrail.py` as `EXCEPTION_CATEGORIES` with explicit owner allowlists:
    - HTML escaping helpers: `vjblog/src/htmlSupport.vj`
    - XML escaping helpers: `vjblog/src/xmlSupport.vj`
    - markdown tag scanners: `vjblog/src/services/markdownTagScanner.vj`
    - other non-page structural text transforms:
      - `vjblog/src/public/themeCssSupport.vj`
      - `vjblog/src/public/postTocSupport.vj`
      - `vjblog/src/services/markdownTemplateSupport.vj`
      - `vjblog/src/services/markdownHtmlTaskLists.vj`
      - `vjblog/src/services/markdownHtmlSliceSupport.vj`
      - `vjblog/src/services/markdownHtmlAttributeSupport.vj`
      - `vjblog/src/services/markdownHtmlHeadings.vj`
      - `vjblog/src/services/markdownHtmlImages.vj`
      - `vjblog/src/services/markdownHtmlAnchors.vj`
      - `vjblog/src/services/markdownHtmlCleanup.vj`
      - `vjblog/src/services/markdownHtmlStructure.vj`
      - `vjblog/src/services/markdownHtmlContract.vj`
      - `vjblog/src/admin/templateSupport.vj`
 - [x] wire that guardrail into a focused command path suitable for repeated loop use
  - Added command path: `make stage12_1-html-guardrail` runs `scripts/checks/stages/check_stage12_1_vjblog_html_guardrail.py` and is suitable for repeated loop invocation.

## Phase 4: Completion Closure

- [x] prove the Stage12.1 queue is complete with one final owner audit showing:
  - page/document views live in `.vejs`
  - remaining `.vj` render-related modules are clearly request/execution/transform owners
  - no first-party page/document handler regressed back to inline HTML assembly
-   Proven on 2026-07-09 via owner audit + guardrail verification:
   - `views/**/*.vejs` continues to own first-party page/document shells.
   - Remaining render-related `.vj` owners are documented as request/execution/transform modules; no mixed page-level HTML assembly ownership remains as a steady-state pattern.
   - `make stage12_1-html-guardrail` returns `status=OK` and reports zero inline first-party page/document HTML assembly hits in `admin/public/web` `.vj` files.
 - [x] close `docs/plan/vjblog-ssr-template-mvc-refactor-plan.md` or move its remaining debt into narrower follow-up archives once the live Stage12.1 queue is fully green

Completed on 2026-07-09: `docs/plan/vjblog-ssr-template-mvc-refactor-plan.md` moved its remaining open debt items into `docs/stages/stage12-1-vjblog-mvc-vejs-followups.md`.

## Non-Negotiable Rules

- If a blocker is really in the VJ language/runtime/tooling layer, fix that root cause there first.
- Do not hide remaining owner confusion behind wrapper facades, duplicate request builders, or compatibility shims.
- Do not count wording-only cleanup as progress unless it closes the current checkbox itself.
- Do not reintroduce page/document HTML assembly inside `.vj` just because a VEJS boundary feels inconvenient.

## Completion

Stage12.1 is complete only when:

- the smallest remaining MVC/MVP + VEJS queue items are closed truthfully
- the anti-regression guardrail exists
- and the live `vjblog` render graph no longer depends on "temporary" mixed render owners as a normal steady state
