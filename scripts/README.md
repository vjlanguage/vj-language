# Script namespaces

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

`scripts/` is organized by the owner of the contract, not by the historical
date on which a file was added.

## Namespaces

- `build/`: build graph and artifact-producing operations. `build/release/`
  owns release vendor archives, staging, linking, packaging, and the release
  target manifest; `build/tooling/` owns build-time generators and manifests;
  `build/platform/` owns platform/toolchain setup.
- `ci/`: host preparation and CI-only orchestration. These scripts select a
  target from the current runner and delegate artifact creation to `build/`.
- `checks/`: executable contract gates, subdivided by owner: `release/`,
  `language/`, `language/stdlib/`, `language/concurrency/`, `stages/`,
  `editor/`, `workflow/`, and `product/{express,vjblog}/`.
- `benchmarks/`: performance and measurement runners.
- `tests/`: test and editor/LSP test runners.
- `quality/`: formatting, linting, static-analysis, and code-quality tools.
- `distribution/`: source-checkout and install/distribution helpers.
- `loop/`: staged execution-loop drivers and their state/turn artifacts.
- `product/`: product-owned operational runners, currently `product/vjblog/`.
- `lib/`: shared, side-effect-free policy helpers. `lib/artifacts/` owns the
  fail-closed validation of `VJ_ARTIFACT_ROOT`.
- `workflow/`: native workflow-language gates and workflow-specific native
  fixtures. `workflow/gates/` owns structural gates; `workflow/native/` owns
  generated native workflow checks; `workflow/tests/` owns the native corpus
  runners.
- `archive/`: retired or historical scripts. Archived files are not valid
  build or release entry points.

The scripts root is reserved for this README; new executable scripts must not
be added there. A script may consume a build product only through an explicit
`VJ_ARTIFACT_ROOT` that names the complete target/configuration namespace;
an unqualified or shared artifact directory is never a valid product input.
Workflow
corpus runners source `lib/artifacts/workflow_root.sh`, which enforces this
rule and resolves runtime libraries below the same namespace.

When moving a script, update all live callers in `build/`, `Makefile`, CI, and
documentation, then run the owner-specific focused gate. Historical evidence
may retain the original command only when it is explicitly labelled as a
historical record.
