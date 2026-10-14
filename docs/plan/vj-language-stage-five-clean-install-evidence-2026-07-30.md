# VJ Stage Five — Clean-Install Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-23
**Host:** Darwin/arm64
**Verified target:** `macos-aarch64`
**Owner:** `VJLANG-LT-039`

## Verified on this host

- Staging via `install-vj-release` for `macos-aarch64`
- Archive extract + relocate + `bin/vj --version` / `--help` with `PATH=/nonexistent`
- Stage Four server/game/tool fixtures under clean PATH

## Unavailable / unverified on this host

- `linux-x86_64`: unavailable / unverified (not this host; no completion claim)
- `linux-aarch64`: unavailable / unverified (not this host; no completion claim)
- `macos-x86_64`: unavailable / unverified (not this host; no completion claim)
- `macos-aarch64`: verified (this host)

## Forbidden

1. Claiming multi-target candidate package completion from one host.
2. Publishing raw `zig-out` without extract/relocate proof.
3. Shipping `vjpm` in the stage.
