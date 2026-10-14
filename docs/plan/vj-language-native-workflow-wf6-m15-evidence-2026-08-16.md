# WF6-M15 macOS Clean-Profile Evidence — 2026-08-16

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

This record covers the macOS arm64 clean-profile tooling boundary for
WF-LANG-006. It is separate from the M14 VM/native fixture-parity evidence.
The packaged editor uses the supported TypeScript backend; the native `vjls`
and `vjfmt` binaries remain standalone optional tools and are not embedded in
the VSIX.

## Evidence bundle

| Gate | Command/result |
| --- | --- |
| Clean native tool build | `zig build --cache-dir <fresh> --global-cache-dir <fresh> vjls vjfmt -Dllvm=false --summary all` — `11/11` steps passed |
| Workflow fixture | `test_workflow_dynamic_result_index_native.sh` — native object/link/host PASS |
| Formatter | Four M14 dynamic-index fixtures pass `vjfmt --check` |
| Native LSP corpus | Four exact dynamic-index cases pass `test_vjls_lsp_corpus.py` (`4/4`) |
| Server self-check | `vjls self-check` passed; LL(*) parser bridge available |
| VSIX package | `npm --prefix vscode-vj run package` passed; `check_vscode_package_contract.py` passed |
| Native runtime packaging policy | VSIX contains the TypeScript backend only; no `libvj_core.dylib`, `vjls`, or `vjfmt` payload |
| Clean-profile editor smoke | TypeScript backend passed on `/usr/local/bin/code` with an isolated user-data/extensions profile |

The real editor smoke observed:

```text
extensionActive=true
diagnosticsBefore=2
diagnosticsAfterRestart=2
overlayDiagnostics=4
symbols=6
completions=114
definitions=1
references=3
documentHighlights=3
documentLinks=1
codeLenses=6
inlayHints=3
codeActions=3
extractVariableAction=true
extractFunctionAction=true
organizeImportsAction=true
typeHierarchy=1
typeHierarchySupertypes=1
renameEdit=true
formattingEdits=5
```

## Status

The macOS clean-profile execution, packaging, formatter, native-LSP, and
workflow-fixture evidence bundle passed on macOS arm64. This closes the
implementation/evidence boundary for `WF6-M15`; the matrix status transition
must be synchronized in the user-owned WF6 matrix before the next batch is
reported as closed.
