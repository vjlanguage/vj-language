# VJ Runtime Boundaries — Task, Resource, Error, GC, Native

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Owner task:** `VJLANG-LT-041.3`

## Tasks (`std.task`)

- Opaque handles; owner-thread queue pumping.
- API: spawn / waitFor / cancel / close / state observers.
- See [`../reference/vj-task-api.md`](../reference/vj-task-api.md).
- `async` / `await` syntax is reserved and not a runtime contract.

## Resources

- File/socket/DB handles have explicit open/close ownership.
- Use-after-close fails closed; do not resurrect handles.
- Filesystem portable permissions and temp dirs: `std.fs` / `std.path`.

## Errors

- Prefer typed / actionable diagnostics (`kind` + message + path/key).
- Tool CLI shape: `vjtool: <kind>: <message>`.
- Do not embed secrets in diagnostics.

## GC (`std.gc`)

- Public `std.gc` is diagnostic-only (observe, do not “tune to hard RT”).
- See [`../reference/vj-runtime-observability.md`](../reference/vj-runtime-observability.md).
- No hard-real-time pause claims from foundation gates.

## Native / VM parity

- Supported language features must agree on VM `vj run` and native
  `vj build --emit exe` for exit status and observables.
- Native backend gaps are parity defects, not silent feature removals.
- Matrix: [`../plan/vj-language-vm-native-parity-matrix-2026-07-29.md`](../plan/vj-language-vm-native-parity-matrix-2026-07-29.md).

## Explicit non-claims

Do **not** document or market these as delivered foundation facts:

- hard-real-time or FPS guarantees;
- portable cross-host performance numbers;
- public remote package registry / auth;
- graphics/audio/input host backends (deferred `HOST-*`);
- Express as the core language identity.
