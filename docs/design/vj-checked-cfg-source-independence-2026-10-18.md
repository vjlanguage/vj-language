# Checked CFG execution metadata authority

Status: pending source-independence verification (2026-10-18).

In `engine/cpp/include/vj/checked_expression_cfg.hpp`, `expression_kind` and
`expression_offset` prefer sealed checked metadata but retain AST fallbacks when
the checked lookup is absent. This confirms the fallback exists; it does not by
itself prove a reachable failure for a complete sealed body. No direct test was
found that poisons syntax payloads after sealing and then verifies sync/async
lowering.

The intended boundary remains: sealed execution decisions should use admitted
expression/statement facts and source offsets, with legacy syntax access limited
to unsealed entry points. Portable body encoding and source-arena retirement
remain separate, unverified goals.
