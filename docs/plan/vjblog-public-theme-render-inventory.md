# VJ Blog Public Theme Render Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Capture every remaining public-facing string-built render boundary before the `VEJS` public-theme migration starts.

## Current Theme Dispatch Layer

- `vjblog/src/public/views/publicTheme.vj`
  - still routes every public page through string-returning theme functions
  - delegates to `defaultTheme` or `classicTheme` based on `public_theme`
  - current exported render entrypoints:
    - `renderHomePage(...)`
    - `renderAboutPage(...)`
    - `renderContentPage(...)`
    - `renderTaxonomyDirectoryPage(...)`
    - `renderMediaPage(...)`
    - `renderContactPage(...)`
    - `renderPostPage(...)`
    - `renderArchivePage(...)`
    - `renderSearchPage(...)`
    - `renderPublicErrorPage(...)`
    - `renderPagination(...)`
    - `renderTaxonomyLinks(...)`

## String-Built Handler Boundaries

### Home

- `vjblog/src/public/handlers/home.vj`
  - `renderPostList(rows, dbUrl)` builds article-card HTML with:
    - cover image / asset links
    - title links
    - publish + reading metadata
    - author link
    - category/tag chips
    - excerpt
  - `handleHome(...)` still concatenates:
    - `<section class='post-feed'>...</section>`
    - pagination wrapper
  - final page shell still comes from `theme.renderHomePage(...)`

### Post Detail

- `vjblog/src/public/handlers/post.vj`
  - major string-built helpers still live here:
    - `taxonomyItemsHtml(...)`
    - `renderNeighborLinks(...)`
    - `renderRelatedPosts(...)`
    - `renderCommentNode(...)`
    - `renderAuthorCard(...)`
    - author/taxonomy helper links
  - detail-page composition still assembles:
    - taxonomy block HTML
    - comments tree HTML
    - related-posts HTML
    - previous/next navigation HTML
    - author-card HTML
  - final shell still comes from `theme.renderPostPage(...)`

### Archive And Directory Pages

- `vjblog/src/public/handlers/archive.vj`
  - still contains string-built archive card helpers:
    - `renderPostList(...)`
    - `renderArchiveIndex(...)`
    - `renderAuthorDirectory(...)`
    - taxonomy/archive listing bodies
  - final shells still come from:
    - `theme.renderArchivePage(...)`
    - `theme.renderTaxonomyDirectoryPage(...)`

### Contact

- `vjblog/src/public/handlers/contact.vj`
  - `renderContactForm(...)` is string-built
  - `renderContactSuccess(...)` is string-built
  - handler passes those HTML fragments into `theme.renderContactPage(...)`

### About

- `vjblog/src/public/handlers/about.vj`
  - still relies on `theme.renderAboutPage(...)`
  - needs to be rechecked during layout migration because it already uses theme-owned shell rendering

### Media Public Page

- `vjblog/src/public/handlers/media.vj`
  - public media body HTML is still assembled in-handler
  - final shell still comes from `theme.renderMediaPage(...)`

### Error Pages

- `vjblog/src/web/errorPages.vj`
  - public error output still goes through `theme.renderPublicErrorPage(...)`
  - `404` and non-public-post behavior must stay stable during migration

## Migration Implications

- Phase 9.2 must replace the theme-shell contract first:
  - public layout
  - metadata/head contract
  - nav/footer chrome
- Phase 9.3 should target `home.vj` first because:
  - it has the smallest public content model
  - it defines the reusable post-card and empty-state shape
  - its pagination contract is simple and already covered by tests
- Phase 9.4 should target `post.vj` second because:
  - it is the most composition-heavy public surface
  - it must preserve raw stored `body_html`
  - it also owns 404 / unpublished behavior sensitivity
- Phase 9.5 should extract shared public partials from the home/post/archive overlap:
  - post cards
  - taxonomy chips/metadata
  - pagination / empty states

## Non-Negotiable Behavior To Preserve

- stored post `body_html` remains raw trusted content at the final render boundary
- unpublished / missing post flows keep current 404 and visibility behavior
- canonical URL / social preview metadata continues to come from the existing settings + request URL pipeline
- classic/default public theme switching must not regress during the first template migration slice
