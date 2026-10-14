# Native VJ Workflow Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

These examples use workflow controls as native VJ syntax. They are compiled
through the normal LL(*) parser, semantic analysis, Workflow IR, VM, and native
code-generation paths. They do not use a JSON workflow definition or a
`workflow.*` helper-call API.

## Examples

| File | Focus |
| --- | --- |
| [`nativeComposition.vj`](nativeComposition.vj) | `parallel`, `race firstSuccess`, and a sequential Activity |
| [`../tutorial/13Workflow.vj`](../tutorial/13Workflow.vj) | `join all` and `choose` for first-time users |

## Run with the VM

```bash
$VJ_ARTIFACT_ROOT/bin/vj run --workflow release examples/workflow/nativeComposition.vj
$VJ_ARTIFACT_ROOT/bin/vj run --workflow release examples/tutorial/13Workflow.vj
```

## Build and run native executables

```bash
$VJ_ARTIFACT_ROOT/bin/vj build --workflow release \
    examples/workflow/nativeComposition.vj -o /tmp/vj-native-composition
/tmp/vj-native-composition

$VJ_ARTIFACT_ROOT/bin/vj build --workflow release \
    examples/tutorial/13Workflow.vj -o /tmp/vj-workflow-tutorial
/tmp/vj-workflow-tutorial
```

The workflow entry is `release`; `vj run` without `--workflow release` is for
ordinary VJ programs whose entry point is `main`.
