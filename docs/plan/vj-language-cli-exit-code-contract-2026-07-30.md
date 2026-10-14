# VJ CLI Exit Codes and Error-to-Exit Mapping

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-020.3`  
**Status:** Contract defined on top of `VJLANG-LT-020.1` and
`VJLANG-LT-020.2`. Completion/diagnostics remain `020.4`. Compiler-tool
fixture remains `020.5`. Public current-process `exit` is shipped as
`std.process.exit` (`VJLANG-STDLIB-LAYER-002.1`).

## Scope

Lock stable process exit codes for VJ product CLIs (server/game/compiler-tool
programs), and how parse/config/runtime failures map to those codes. Child
process wait status remains `std.process` ownership (`012.x`); this contract
covers **terminating the current process**.

## Exit API ownership

| Concern | Owner | Notes |
|---|---|---|
| Terminate current process | `std.process.exit(code: int)` (when shipped) | Does not return |
| Child exit observation | `std.process` wait/status | Existing process contracts |
| Argv/help/overlay failures | mapped by this table | Callers invoke `exit` after mapping |
| Uncaught throw at top level | runtime default | Maps to general failure |

1. Exit codes are integers in `0..255`. Values outside that range are reduced
   modulo 256 (or clamped — implementation must pick one and keep VM/native
   parity; **modulo 256** is the required rule).
2. Falling off the end of `main` / top-level script without `exit` is success
   (`0`) when no uncaught throw occurred.
3. `exit` flushes stdio where the platform allows; it does not invent a second
   resource-cleanup system beyond existing `defer` / abandoned sweeps (`019.x`).

## Stable product exit codes

| Code | Name (docs) | When |
|---|---|---|
| `0` | success | Work completed; **help-only** runs (`--help` / `-h`) also exit `0` |
| `1` | generalFailure | Unclassified runtime failure; uncaught throw; domain errors without a more specific code |
| `2` | usageError | Argv/parse/unknown option/unknown subcommand/missing required arg (`020.1`/`020.2`) |
| `3` | configError | Required config missing, invalid JSON, schema/required-field failure after overlay (`015`/`020.2`) |
| `4` | ioError | Filesystem/path/permission failures owned by the tool’s IO path when not folded into configError |
| `5` | timeoutFailure | Explicit deadline exceeded for the tool’s own work (not child-process status) |

Rules:

1. These five codes are the **first-wave public vocabulary** for product tools.
   Tools may use additional codes ≥ `10` for private domain meanings but must
   document them; they must not reuse `0`–`5` with different meanings.
2. Prefer the most specific applicable code (`usageError` before
   `generalFailure`).
3. Partial success (some files ok, some failed) is **not** `0`; tools choose
   `generalFailure` or a documented ≥`10` code — never silent `0`.
4. Child process non-zero status does not auto-become the parent exit code;
   the parent maps it explicitly (often `generalFailure` or a tool-specific
   code).

## Error-to-exit mapping

| Failure class | Exit code |
|---|---|
| Help printed successfully | `0` |
| Unknown flag / bad option value / unknown subcommand | `2` |
| Missing required positional/option | `2` |
| Env override type/spell failure for a declared mapping | `2` |
| Required config file missing / invalid JSON / required field | `3` |
| Optional config absent | continue (not an exit) |
| Declared IO read/write failure for tool inputs/outputs | `4` |
| Tool-level timeout | `5` |
| Uncaught exception / panic path | `1` |
| Explicit `exit(n)` | `n` (mod 256) |

Parse-result APIs from `020.1` should expose enough discrimination that tools
can apply this table without string-matching help text.

## Interaction with host `vj` CLI

The host compiler driver may use its own exit conventions. This contract does
not redefine `vj build`/`vj run` codes. Product programs compiled/run under
`vj` still use the table above for **their** process exit.

## Explicit non-goals

1. Full sysexits(3) / BSD catalog as VJ identity.
2. Shell completion exit behavior (`020.4`).
3. Mapping every `IOError` enum case in this document (fs contracts remain
   authoritative for error shapes).
4. Mapping every `IOError` enum case in this document (fs contracts remain
   authoritative for error shapes).

## Rejected alternatives

1. Exiting `1` for `--help` success.
2. Auto-propagating child exit codes as the parent code without an explicit map.
3. Using only `0`/`1` with no usage/config distinction for product tools.
4. Negative exit codes or platform `NTSTATUS` as the public VJ vocabulary.
5. Placing current-process exit on `std.args` instead of `std.process`.

## Relationship to adjacent owners

- Argv/help: `VJLANG-LT-020.1`
- Subcommands/env/config: `VJLANG-LT-020.2`
- Process handles: `VJLANG-LT-012.x`
- Product tool fixture: `VJLANG-LT-020.5` / `009.3` tool fixture precedent

## Verification

`scripts/checks/language/check_vj_cli_exit_code_contract.py` verifies the stable codes,
error-to-exit mapping, and rejected alternatives.
