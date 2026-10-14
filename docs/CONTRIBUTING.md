# Contributing to VJ

Status: Current contribution policy, 2026-10-02.

Read [repository rules](../AGENTS.md), [product direction](design/vj-agent-first-direction-2026-10-02.md),
and [source-state scopes](design/vj-current-state-2026-10-02.md) before choosing work.
Work on the requested task; historical unchecked queues do not authorize work.

For functional changes, answer the three review questions: benefit to backend or
automation development; benefit to agent understanding, verification, or repair;
and placement in core, standard library, package, or platform. Explain disposition,
complexity cost, compatibility impact, and validation proportionately.

Use [source setup](guides/first-time-setup.md) and [testing guidance](guides/TESTING.md).
Guarded build commands are required. Match the actual component's conventions;
VJ-facing names are camelCase-first. Project-authored documentation is English.
Record proposals, source findings, scoped tests, and measured results distinctly.

Before reporting completion, inspect the diff, run appropriate checks, and state
what was verified. Do not infer product behavior from documentation checks. Keep
unrelated active work and meaningful evidence intact. Follow explicit user scope
for commits, pushes, publishing, and queue continuation.
