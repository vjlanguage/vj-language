# VJ Release Distribution Architecture Plan (2026-07-18)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical plan and evidence index. Its target schedule,
> release contents, completion states, and task order are not current release
> status or instructions.

This plan records the July 2026 release architecture proposal and its dated
execution evidence. The detailed queues and acceptance narrative were removed
because their current applicability is not established by the recorded dates.

## Current owners

- [Release readiness and current distribution contract](../project/RELEASE.md)
- [Manual native release workflow](../../.github/workflows/native-llvm-release-manual.yml)
- [Native release operation guide](../guides/native-release.md)
- Release staging and packaging: `scripts/build/release/`
- Release input and content definitions: `scripts/build/release/cpp_release_inputs.py`,
  `scripts/build/release/cpp_release_content.py`, and
  `scripts/build/release/cpp_release_schema.py`

Use those owners for current targets, archive contents, staging rules, and gate
status. Workflow and script presence does not itself prove that a release has
passed its gates.

## Historical evidence

The original July plan described a three-target candidate, a five-tool bundle,
mandatory bundled LLVM, and deferred Intel macOS acceptance. Later sections
recorded completed staging and portability tasks. These are dated claims; do
not infer current publication state from them. Historical links to this plan
remain valid for provenance.
