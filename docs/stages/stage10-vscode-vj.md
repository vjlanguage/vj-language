# Stage 10 Track: `vscode-vj`

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Make the VS Code extension product-grade for real developers, not just internally demoable.

## P0 Install / Activation

- [x] extension package metadata, icon, README, and changelog are consistent with the real shipped feature set
- [x] extension installs cleanly from the local VSIX without manual patching
- [x] extension activates without startup errors on opening a `.vj` file
- [x] `.vj` files are recognized with the correct language id and grammar
- [x] base syntax highlighting works for the supported language surface and Markdown code fences

## P0 Editing

- [x] hover works for same-file functions, structs, and obvious builtins
- [x] same-file go-to-definition works on the supported language surface
- [x] same-file diagnostics are stable and do not spam duplicate errors
- [x] format document is safe to expose for the currently supported formatting contract
- [x] snippets and language configuration feel coherent with the shipped syntax

## P0 Workspace / Project

- [x] cross-file definition works for the supported import/module paths
- [x] workspace symbol and document symbol results are stable on small multi-file projects
- [x] module/import diagnostics reflect the real VJ language behavior instead of plugin guesses
- [x] file changes refresh language-server state without manual restart in the common path
- [x] known limitations document matches the real remaining gaps
  (2026-07-31: async/await marked shipped; Promise stays `std.promise`;
  LSP keyword/parse fixed in vscode-vj 0.2.28)

## P0 Debug / Run

- [x] default debug launch configuration works on the smallest supported `.vj` program
- [x] debug adapter startup does not fail on the documented happy path
- [x] stop-on-entry and basic program path resolution work on the documented happy path
- [x] debugger UI/docs do not claim unsupported breakpoint or stepping semantics
- [x] troubleshooting and publishing docs match the real debug/runtime setup

## P0 Publish

- [x] VSIX packaging is reproducible from the documented command path
- [x] local install / local upgrade workflow is documented and accurate
- [x] publish steps are documented against the real extension structure
- [x] shipped version, package metadata, and repository docs stay in sync
- [x] the extension can be described truthfully as product-grade on its current supported surface
