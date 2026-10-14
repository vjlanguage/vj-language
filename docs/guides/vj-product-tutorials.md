# VJ Product Tutorials — Server, Game, and Tool

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Owner task:** `VJLANG-LT-041.2`  
**Fixtures:** Stage Four durable products under `tests/misc/`.

These tutorials teach the three Stage Four product shapes. They are not HTTP
Express, graphics-engine, or public `std.args` tutorials.

## Server product

**Goal:** config + log sink + local TCP line protocol + SQLite + tasks + clean
shutdown.

**Run:**

```bash
vj run tests/misc/testStageFourServerProduct.vj
# or
make check-vj-stage-four-server
```

**Learn:**

1. Load config from a temp work tree (`std.fs` / `std.json` / `std.path`).
2. Serve a non-HTTP local TCP protocol (`OK 201` / `ERR 500`).
3. Admit request work through `std.task` and close handles on shutdown.
4. Keep Express/HTTP out of the core language product identity.

Cross-module helper: `tests/misc/stageFourServerRoutes.vj`.

## Game product (headless)

**Goal:** fixed frame loop, synthetic input, background load/cancel, shutdown.

**Run:**

```bash
vj run tests/misc/testStageFourGameProduct.vj
# or
make check-vj-stage-four-game
```

**Learn:**

1. Update deterministic state across a small number of frames.
2. Cancel unused background loads before wait.
3. Do not claim FPS or hard-real-time from this fixture.
4. Graphics/audio/input hosts remain deferred (`HOST-001`…`005`).

## Tool product

**Goal:** scan files, typed diagnostics, parallel tasks, cancel, progress, exit.

**Run:**

```bash
vj run tests/misc/testStageFourToolProduct.vj
vj run tests/misc/testStageFourToolCli.vj
# or
make check-vj-stage-four-tool
make check-vj-stage-four-tool-cli
```

**Learn:**

1. Emit `TOOL-IO-001`-style diagnostics with path-named messages.
2. Aggregate progress (`completed` / `failed` / `cancelled`).
3. Map CLI failures to stable exit codes `0..5` (synthetic argv until `std.args`).

## CamelCase reminder

Tutorial and fixture VJ must stay `camelCase`-first. Prefer
`formatToolExit`, `scanOne`, `usersRoute` — not snake_case helpers.
