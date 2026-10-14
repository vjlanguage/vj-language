# VJ CLI Subcommands, Environment Overrides, and Configuration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-020.2`  
**Status:** Contract defined on top of `VJLANG-LT-020.1` and the serialization
configuration boundary (`VJLANG-LT-015.1`–`015.4`). Exit-code mapping remains
`VJLANG-LT-020.3`. Completion/diagnostics remain `020.4`. Tool fixture remains
`020.5`. Public `std.args` implementation is not claimed shipped by this
document alone.

## Scope

Lock how product CLIs nest commands, apply environment overrides, and compose
file configuration with argv — without inventing a second `std.config` module
or shell/`envsubst` ingress.

## Subcommands

1. A program may declare a **root** parser plus zero or more named
   **subcommands** (camelCase API when shipped; command tokens are argv
   strings).
2. The first non-option token after the program name selects the subcommand
   when subcommands are registered. Global options may appear before that
   token only when declared on the root.
3. Each subcommand owns its own options, positionals, and help text. Root help
   lists subcommand names and one-line summaries; `prog <cmd> --help` prints
   that command's help (`020.1` help rules).
4. Unknown subcommand names fail closed with a parse error and a hint to root
   help — they are not treated as positionals of the root.
5. Nested command trees deeper than one level (e.g. `prog a b c`) are
   **deferred**. First wave is `prog [globalOpts] <cmd> [cmdOpts] [positionals]`.
6. Subcommand dispatch does not spawn a shell and does not re-exec the binary.

## Precedence (configuration overlay)

Product configuration is **composed**, matching `015.1` / `015.4`:

| Priority (low → high) | Source | Owner |
|---|---|---|
| 1. Built-in defaults | declaration defaults / schema defaults | `std.args` + `015.3` |
| 2. Config file | explicit path via argv or a declared default path; `std.fs` + `std.json` | `015.x` |
| 3. Environment overrides | named `std.env.get` mappings | `std.env` + this contract |
| 4. Argv / subcommand options | declarative parse (`020.1`) | `std.args` |

Rules:

1. Higher priority wins field-by-field; missing higher layers leave lower
   values intact.
2. There is **no** auto-discovery of `config.json` from CWD unless the program
   declares an explicit default path.
3. There is **no** `std.config` module in this wave — tools compose fs + json +
   env + args.
4. Shell expansion, `envsubst`, and dotenv auto-load are rejected as language
   defaults (programs may implement dotenv themselves later under an owner).
5. Env override keys are **declared** (e.g. map `--port` ← `VJ_TOOL_PORT`).
   Undeclared environment variables never silently mutate parse results.
6. Empty env string vs unset: **unset** means “no override”; empty string is a
   present override of empty value unless the declaration marks empty as
   unset-equivalent.

## Environment override surface

1. Overrides apply after config-file merge and before or as part of final argv
   binding — final observable values must match the precedence table.
2. Boolean flags from env use a small closed set: `1`/`true`/`yes` → true;
   `0`/`false`/`no` → false; other spellings fail closed for that field.
3. Integer/string option env values use the same type coercion/fail-closed
   rules as argv options (`020.1`).
4. `std.env.set` remains process-global mutation for children; CLI parse must
   not require mutating the environment to report results.
5. Secret-bearing env keys are ordinary strings here; redaction in logs is
   `020.4` / logging owners, not parse.

## Configuration file interaction

1. File path may come from a root option such as `--config path` (name
   illustrative) or a declared default path string.
2. Load path: `std.fs.read` / `readChecked` → `std.json.parseValue` → product
   typed narrowing (`015.2`/`015.3`).
3. Unknown JSON keys follow schema policy (`015.3` open-object preserve unless
   the tool opts into reject-unknown).
4. Config file failure (missing required file when declared required, invalid
   JSON) fails closed before subcommand body runs; optional config absence is
   not an error.
5. Subcommands share the same merged config object unless a later owner adds
   per-command config sections; first wave is one document per process.

## Help and diagnostics interplay

- Root and per-command help remain `020.1` text rules (stdout help, stderr
  errors).
- When both `--help` and a subcommand appear, help for that subcommand wins if
  the token selects a command; bare `--help` is root help.
- Exit codes after help or overlay failure remain `020.3`.

## Explicit non-goals

1. Stable numeric exit-code table (`020.3`).
2. Shell completion (`020.4`).
3. Host `vj` CLI subcommand inventory.
4. TOML/YAML/INI as first-class config identity (`015.1` rejection stands).
5. Implementation shipping in this define-only task.

## Rejected alternatives

1. Inventing `std.config` that hides fs/json/env composition.
2. Auto-loading CWD `config.json` without a declared path.
3. Treating unknown subcommands as root positionals.
4. Letting undeclared environment variables override declared options.
5. Shell-string or `system()` based subcommand dispatch.
6. Deep nested command trees as a first-wave requirement.

## Relationship to adjacent owners

- Argv/help: `VJLANG-LT-020.1`
- Serialization/config composition: `VJLANG-LT-015.1`–`015.4`
- Env module: `stdlib/std/env.vj`
- Exit codes: `VJLANG-LT-020.3`

## Verification

`scripts/checks/language/check_vj_cli_subcommand_env_config_contract.py` verifies subcommand,
precedence, env-override, and rejected-alternative rules.
