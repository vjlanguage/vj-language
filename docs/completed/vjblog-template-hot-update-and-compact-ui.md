# VJ Blog Template Hot Update and Compact UI

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Status

Completed on 2026-07-10.

The VJ Blog public and management surfaces now use a compact, information-dense layout. VEJS template and CSS changes are visible on the next HTTP request without restarting the running VJ process.

## Root Cause

The earlier restart conclusion was incorrect. The running VJ process does not permanently embed the rendered HTML or CSS. Blog templates are read by the VM at request time.

`vjblog/src/viewSupport.vj` creates a template configuration with `cacheEnabled: true`, but this cache stores parsed template results rather than immutable output. Before using a cached entry, `stdlib/express/template.vj` reads the current template file and compares its complete source content with the cached `source` value. A changed source invalidates that entry and causes the template to be parsed and cached again.

This applies to:

- `layouts/public.vejs` and `layouts/admin.vejs`
- public and management page templates
- included partials
- `system/public*.css.vejs`
- `system/adminBaseStyles.css.vejs`
- page-local template styles such as the media library styles

The CSS is emitted inline in the response, so it does not depend on a separately cached browser stylesheet.

## Hot Update Contract

1. Change a `.vejs` template or template CSS file.
2. Navigate or issue another HTTP request.
3. The renderer reads the current source.
4. A source mismatch invalidates the runtime cache entry.
5. The renderer reparses the changed template and serves the new output.

No `vj run` restart, VM restart, or VJ bytecode rebuild is required for template-only changes.

The VJ source watch path is separate. It handles `.vj` module changes and VM bytecode publication. Template-only changes should stay in the running server and be picked up by the template renderer.

## UI Changes

### Public Site

- Reduced shell width and page-level vertical spacing.
- Replaced the oversized homepage lead panel with a compact thumbnail and information layout.
- Reduced article card padding, title sizes, metadata density, taxonomy chips, and action spacing.
- Added compact mobile rules without restoring large card padding or hero imagery.

### Management Console

- Reduced topbar, navigation, card, form, table, pagination, and button dimensions.
- Normalized compact link buttons and action links.
- Fixed contact inbox filter layout: an unspanned search field now receives a wide grid span instead of being squeezed into one narrow column.
- Reduced contact message feature cards and action panels.

### Media Library

- Changed the library to denser multi-column cards.
- Reduced preview height, card padding, badge size, menu size, and Copy Markdown button size.
- Kept image/video/file type labels and the Actions menu while removing the large explanatory summary block from the library surface.
- Kept the preview as a compact reference rather than allowing it to dominate the page.

## Verification

- `zig build` passed after the style changes.
- `git diff --check` passed.
- The existing process on port `3101` was queried after the template changes.
- The live homepage response contained the new compact rules, including the `148px` lead thumbnail layout.
- The management media route correctly required its existing authentication session; no process restart was required to make template changes observable.

## Operational Rule

Do not restart VJ Blog for `.vejs` or template CSS changes. First issue a new request and inspect the rendered response. Restart is only relevant when changing VJ source modules, native runtime code, or when intentionally replacing the server process.

