# `.vjes` File Icon Association Fix

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-09  
Status: Closed and live-workspace confirmed

Final user confirmation for this plugin surface: "It is working normally now."

## Final Summary

- Symptom: only `.vjes` fell back to the generic text icon in Explorer, while `.vj` and `.vejs` were already correct.
- Root cause: the bug lived in `vscode-vejs` extension contribution ownership, not in the VJ parser, VEJS grammar, SSR runtime, or workspace file associations.
- Durable fix: keep `.vejs` and `.vjes` under the same `vejs` language contribution and keep the shared `icon` metadata on that same owner.
- Final result: `.vjes` now shows the same VEJS Explorer icon as `.vejs` in the live workspace.

## Fast Diagnosis Rule

- `VEJS language mode correct + generic text icon wrong` means inspect extension manifest ownership first.
- `VEJS language mode wrong` means inspect extension association ownership first.
- Do not escalate an icon-only regression into parser, grammar, or SSR work unless file recognition is also broken.

## Source Of Truth

[Primary owner: `/Users/linkworld01/lab/vj/vscode-vejs/package.json`](../package.json)

Required contract:

- `contributes.languages[*].id = "vejs"`
- `extensions = [".vejs", ".vjes"]`
- the same language contribution owns `icon.light` and `icon.dark`

## What Changed

The accepted implementation stayed deliberately narrow:

- do not split `.vjes` into a separate language contribution
- do not patch this through workspace `files.associations`
- do not treat this as a grammar or parser defect

The durable rule is simple: legacy `.vjes` must remain inside the same `vejs` language-and-icon ownership boundary as `.vejs`.

## Recovery Flow

```bash
cd /Users/linkworld01/lab/vj/vscode-vejs
npm run vs:local
```

Then:

1. Run `Developer: Reload Window`.
2. Reopen the affected `.vjes` file if Explorer still looks stale.
3. Confirm `.vjes` now uses the same VEJS icon as `.vejs`.

## Acceptance Snapshot

Live acceptance was rechecked on 2026-07-09.

- `.vj`: normal
- `.vejs`: normal
- `.vjes`: normal
- local plugin install: healthy
- follow-up engineering work: none required for the current build

Live operator confirmation:

- final plugin-surface confirmation: "It is working normally now."
- this confirms the current local extension build is behaving correctly in the real editor, not only in manifest inspection or test expectations

## Closed Scope

This incident is closed specifically for:

- legacy `.vjes` Explorer file icon presentation
- the local packaged-and-installed `vscode-vejs` plugin surface

This incident is not evidence of a bug in:

- the VJ parser
- the VEJS grammar
- the SSR rendering path
- workspace-level `files.associations`

Recorded closure references:

- detailed workspace incident note: [`/Users/linkworld01/lab/vj/docs/completed/vscode-vejs-vjes-icon-association-fix.md`](../../docs/completed/vscode-vejs-vjes-icon-association-fix.md)
- [plugin changelog entry: `/Users/linkworld01/lab/vj/vscode-vejs/CHANGELOG.md`](../CHANGELOG.md)

Final closure summary:

- user confirmed the environment is already back to normal
- the fix is accepted as complete for the current local build
- the only durable owner to protect is the shared `vejs` language-and-icon contribution in `package.json`
- future regressions should start from extension manifest ownership before any parser or SSR investigation

## Triage Rule

If this ever regresses again:

1. Check whether `.vjes` already opens in `VEJS`.
2. Inspect `vscode-vejs/package.json` language ownership.
3. Inspect shared `icon` metadata on the `vejs` language contribution.
4. Confirm the newest VSIX is actually installed and the window was reloaded.

If `.vjes` already opens in `VEJS`, then the remaining issue is still editor-surface metadata or stale editor state, not parser or SSR behavior.
