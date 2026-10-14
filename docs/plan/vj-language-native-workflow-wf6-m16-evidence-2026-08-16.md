# WF6-M16 Linux Clean-Profile Evidence — 2026-08-16

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This record closes the Linux arm64 clean-profile tooling gate for
`WF-LANG-006` / `WF6-M16`. The gate was executed in the repository's
`vj-linux-editor-gate:latest` container on Docker Desktop (`linux/arm64`).

## Focused evidence

| Gate | Result |
| --- | --- |
| Linux clean `vjls`/`vjfmt` build | `11/11` build steps passed with `-Dllvm=false` |
| Linux workflow install profile | `20/20` steps passed for `install-vj-workflow-verify` |
| Formatter | Four M14 dynamic-index fixtures passed `vjfmt --check` |
| Native LSP | Four exact workflow corpus cases passed |
| VM workflow fixtures | Four fixtures passed with results `42`, `21`, `212`, `213` |
| VS Code package contract | Passed; package contains the TypeScript backend and no native runtime library |
| Real Linux editor smoke | Passed with the complete editor-feature assertion set |

The Linux workflow install used the shared-core profile. The target-matched
vendor archives were generated inside the container with:

```text
bash scripts/build/release/build_vendor_archives.sh linux-aarch64
```

The clean build initially rejected the missing target-matched RE2 archive;
after generating the Linux arm64 vendor archive set, the same clean build
passed. This is recorded as environment preparation, not as a source
workaround.

The four source-backed VM runs were:

```text
workflowDynamicSchemaResultIndex.vj              -> memberResult=42
workflowDynamicSchemaResultIndexes.vj            -> selected=21
workflowDynamicSchemaResultTripleIndex.vj        -> selected=212
workflowDynamicSchemaResultTripleIndexExpression.vj -> result=213
```

The real editor smoke used `/usr/bin/code`, `xvfb-run`, and the packaged VSIX
with the TypeScript backend. It produced:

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

Linux arm64 artifact hashes from the focused run:

```text
vj-language-0.2.156.vsix  d036ce2b0ffaf0128b0ee38094fc40f090e8b3785356d24631a7c49cc2efd6d9
$VJ_ARTIFACT_ROOT/bin/vj            acf657c97a89861806917975e29c84eaa8fd514309ae9fcfc0c28b759ad3074b
$VJ_ARTIFACT_ROOT/bin/vjls          3bd576a3f73c8f1beabeda7d503a330398dcef7aeab41df7dc68b7c10519e6b7
$VJ_ARTIFACT_ROOT/bin/vjfmt         5787b60ccce86b975cfb07bb37e030726c21d329268dfedc370feca8f7c43b09
```

## Explicit residual

The optional Linux `-Dsingle_file_native=true` static profile still fails at
the final `vj` link because its static dependency closure does not include all
CAF, crypto, RE2, and Abseil symbols. That is a separate release-profile
defect. It does not invalidate this M16 clean-profile gate, which uses the
shared-core install profile and the VS Code package's TypeScript backend. It
must not be represented as a successful single-file-native release.

## Closure

The required M16 clean-profile bundle is complete for Linux arm64. The next
ordered WF6 work is M17 release/evidence-index synchronization, followed by
M18 cross-platform final regression.
