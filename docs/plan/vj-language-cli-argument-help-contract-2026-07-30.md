# VJ CLI Argument Parsing and Help Output

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-020.1`  
**Status:** Contract defined. Subcommands/env/config remain `VJLANG-LT-020.2`.
Exit-code mapping remains `020.3`. Completion/diagnostics remain `020.4`.
Compiler-tool fixture remains `020.5`. Public `std.args` `args()` and `std.process.exit` are
shipped (`VJLANG-STDLIB-LAYER-002.1`); declarative parse/help/nested CLI and
short clusters are shipped (`VJLANG-CWAVE-001`).

## Scope

Lock the first public VJ program argument and help surface for server, game,
and compiler-tool products. This is distinct from the `vj` host CLI
(`src/main.cpp` / CLI11). Host tooling may share conventions later; product
programs must parse their own argv through stdlib without shelling out.

## Module ownership

| Concern | Owner module | Notes |
|---|---|---|
| Raw argv snapshot | `std.args` | Program argv as VJ strings |
| Flag/positional parse | `std.args` | Declarative parse helpers |
| Help / usage text | `std.args` | Generated from the same declarations |
| Process environment | `std.env` | Already shipped; not argv |
| Child processes | `std.process` | Does not own parent argv |
| Exit codes | later `020.3` | Help success exit is defined there |

## Raw argv

1. `args()` returns `[string]` — a snapshot of the process argument vector at
   program start (VM and native must agree).
2. Index `0` is the program invocation name when the host provides it; when
   absent (empty argv), return an empty array, not a synthetic placeholder.
3. The snapshot is immutable from the caller's view: mutating the returned
   array must not change later `args()` results (copy-on-return or frozen
   semantics).
4. No public API exposes `argc`/`char**` or mutates the OS argv in place.

## Declarative parse surface (first wave)

Programs declare options and positionals; one parse call consumes argv after
the program name.

Required shapes (names illustrative; camelCase required when shipped):

| Kind | Forms | Value |
|---|---|---|
| Flag (bool) | `--verbose`, `-v` | present → true |
| Option (string/int) | `--out path`, `--out=path`, `-o path` | typed value |
| Positional | remaining tokens | ordered strings |
| Rest | after `--` | unparsed trailing tokens |

Rules:

1. Long options use `--name`; short options are a single ASCII letter after `-`.
2. Combined short clusters (`-abc`) are **deferred** — first wave requires
   separate short flags or rejects clusters with a defined parse error.
3. Unknown options fail closed with a structured parse error (message +
   suggested help hint). They must not be silently ignored.
4. Missing required option/positional values fail closed the same way.
5. `--` ends option scanning; subsequent tokens are positionals/rest only.
6. Parse does not invoke a shell, expand globs, or read env files (`020.2`).

## Help output

1. `-h` / `--help` are reserved help triggers when the program opts into the
   declarative parser (or registers them explicitly).
2. Help text is generated from declarations: program summary, usage line,
   options with short/long names and help strings, positional names.
3. Help writes to **stdout** by default (not stderr). Error diagnostics for
   bad argv write to **stderr** (`020.4` may refine formatting).
4. Help text is UTF-8, stable field order (usage → description → options →
   positionals), and must not embed ANSI color by default.
5. Process exit after help is owned by `020.3` (success exit for help-only
   runs). This contract only requires that help generation is a pure text
   result APIs can print.

## Failure model

- Expected parse failures are returned values or throw — choose one style per
  public API and keep VM/native parity (`FOUNDATION-008` two-style rule).
- First wave preference: **returned parse-result / error value** for argv
  mistakes (not exceptional control flow), so tools can map to exit codes in
  `020.3` without try/catch noise.
- Invalid declaration setup (duplicate option names) fails at parser-build
  time, fail-closed.

## Explicit non-goals (this task)

1. Subcommands and nested command trees (`020.2`).
2. Environment / config-file overlays (`020.2`).
3. Stable numeric exit-code table (`020.3`).
4. Shell completion scripts (`020.4`).
5. Replacing or documenting the host `vj` CLI surface.
6. Shipping implementation in this define-only task.

## Rejected alternatives

1. Parsing argv via `std.process` spawn APIs or shell strings.
2. Requiring CLI11 / getopt FFI from VJ product code.
3. Auto-exiting the process inside `args()` when `--help` appears without an
   explicit parse/help API call.
4. Treating unknown flags as positionals by default.
5. Claiming `std.args` lacks a raw `args()` snapshot (raw argv is shipped;
   first-wave declarative parse/help may still be incomplete).

## Relationship to adjacent owners

- Env: `std.env`
- Child process: `VJLANG-LT-012.x`
- Exit codes: `VJLANG-LT-020.3`
- Tool fixture: `VJLANG-LT-020.5` / `034`–`036`

## Verification

`scripts/checks/language/check_vj_cli_argument_help_contract.py` verifies the argv, parse,
help, and rejected-alternative rules.
