# VJ CLI Completion and Diagnostic Behavior

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-020.4`  
**Status:** Contract defined on top of `VJLANG-LT-020.1`,
`VJLANG-LT-020.2`, and `VJLANG-LT-020.3`. Compiler-tool fixture remains
`VJLANG-LT-020.5`. Public `std.args` / shell-completion emitters are not
claimed shipped by this document alone.

## Scope

Lock how product CLIs emit **actionable diagnostics** for argv/config failures
and what **shell completion** support means in the first wave — without
requiring a full interactive TTY toolkit or inventing a second logging system.

## Diagnostic behavior (required)

### Streams and shape

1. Parse / usage / overlay failures write one primary diagnostic to **stderr**.
2. Help text stays on **stdout** (`020.1`). Success progress may use stdout;
   failure detail must not hide exclusively on stdout.
3. First-wave diagnostic line shape (UTF-8, no required ANSI):

   ```text
   <program>: <kind>: <message>
   ```

   Optional second line:

   ```text
   try: <program> --help
   ```

   or, when a subcommand is selected:

   ```text
   try: <program> <cmd> --help
   ```

4. `<kind>` is a stable token matching the exit vocabulary where applicable:
   `usageError`, `configError`, `ioError`, `timeoutFailure`, or
   `generalFailure` (`020.3`).
5. `<message>` names the offending flag/subcommand/path when known (e.g.
   `unknown option '--verbose'`, `missing required option '--out'`). It must
   not dump a stack trace for ordinary argv mistakes.
6. ANSI color / hyperlinks are off by default. A later opt-in (`NO_COLOR`
   respected when color exists) is allowed; never require a TTY for correct
   text.

### Secret and path hygiene

1. Environment override **values** for keys declared secret-sensitive follow
   logging redaction names when echoed (`password`, `token`, `apiKey` →
   `[REDACTED]` per `016.3`). Ordinary option names are not redacted.
2. Diagnostics may include config **paths** and option **names**; they must
   not print entire config file bodies on schema failure (point at the field
   / JSON path instead).
3. `std.log` remains the structured logging owner (`016.x`). CLI diagnostics
   are the human stderr path for tool UX; tools may also log, but must not
   require `std.log` to report a usage error.

### Verbosity

1. `--verbose` / `-v` (when declared) may add secondary stderr detail for
   config merge sources (which layer won a field). It must not change exit
   codes (`020.3`).
2. Quiet modes, if declared, may suppress progress stdout but must not
   suppress the primary failure diagnostic on stderr.

## Shell completion (where supported)

### First-wave support matrix

| Surface | First wave | Notes |
|---|---|---|
| Machine-readable completion data | Required (API contract) | List subcommands, long/short options, value hints from the same declarations as help |
| Bash completion script emitter | Supported when shipped | Emits a script sourcing completion data for the declared parser |
| Zsh completion script emitter | Supported when shipped | Same declaration source as bash |
| Fish / PowerShell | Deferred | Not first-wave product claims |
| Interactive menu / TUI | Rejected for this owner | Out of scope |

### Completion data rules

1. Completion is derived from the **same** declarative parser as help/parse
   (`020.1`/`020.2`) — no hand-maintained parallel option list.
2. After a selected subcommand, only that command’s options/positionals are
   offered (plus global root options if declared).
3. File-valued options may hint “path” completion to the shell; VJ does not
   implement filesystem walks inside the completion API beyond declaring the
   value kind (`file`, `dir`, `string`, `choice`).
4. `--` stops option completion; remaining tokens are positional/path hints
   only.
5. Completion emitters must not execute user subcommand bodies or load config
   files as a side effect of generating suggestions (env may be read only if
   a declaration explicitly says a completion choice comes from env — default
   is no).
6. Generating a completion script is an ordinary CLI mode (e.g. documented
   `prog --generate-completion bash`) that exits `0` on success (`020.3`),
   writing the script to **stdout**.

## Explicit non-goals

1. Implementing `std.args` in this define-only task.
2. Host `vj` CLI completion inventory.
3. IDE language-server completion (editor owners).
4. Replacing `016.x` structured logging.

## Rejected alternatives

1. Printing usage errors only to stdout.
2. Requiring ANSI color for diagnostics to be considered complete.
3. Hand-written completion scripts that diverge from parser declarations.
4. Running the full tool (network/fs side effects) to compute completions.
5. Claiming Fish/PowerShell completion as shipped in the first wave.
6. Dumping full config JSON or secret env values into stderr diagnostics.

## Relationship to adjacent owners

- Argv/help/overlay/exit: `VJLANG-LT-020.1`–`020.3`
- Logging/redaction: `VJLANG-LT-016.3`
- Tool fixture: `VJLANG-LT-020.5`

## Verification

`scripts/checks/language/check_vj_cli_completion_diagnostics_contract.py` verifies diagnostic
shape, completion matrix, and rejected alternatives.
