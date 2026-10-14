# Workflow test namespaces

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Every native workflow shell test belongs to a semantic owner namespace. The
directory itself must never contain a flat test file, and filenames must not
repeat the old `test_workflow_` prefix.

- `activities/`: Activity arguments and result materialization.
- `control/<operation>/`: parallel, retry, timeout, cancellation,
  compensation, join, map/reduce, and exception controls.
- `data/{scalar,array,object,destructuring}/`: workflow value contracts.
- `expression/{dynamic,arithmetic}/`: expression contracts.
- `module/imported/`: imported-module data-flow contracts.
- `type/{nullable,recursive,schema}/`: type-system and schema contracts.
- `infrastructure/{source,probe}/`: corpus infrastructure and focused probes.

The deterministic ownership rule is checked by:

```bash
python3 scripts/workflow/gates/check_workflow_test_namespace.py
```
