# VJ Process Shell-String Rejection Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-012.4`  
**Status:** Contract defined. VM/native implementation evidence is covered by
`VJLANG-LT-012.5` (`scripts/checks/language/check_vj_process_shell_rejection_vm_native.sh`).

## Product rule

The public process API must not default to shell-string execution. Server,
game, and tool code pass discrete program and argument strings. A single
command line such as `"ls -la && rm -rf /tmp/x"` is rejected as an unsafe
default rather than being handed to `/bin/sh`, `cmd.exe`, or PowerShell.

## Rejected defaults

The following are forbidden as the default or only spawn path:

1. `system(commandString)`
2. `popen(commandString, ...)` exposed as the public VJ process API
3. `spawn("sh", ["-c", userCommand])` generated automatically from one string
4. Windows `cmd.exe /c` or PowerShell `-Command` wrappers generated from one
   string
5. Implicit expansion of shell metacharacters inside argv elements

Passing `sh`, `cmd.exe`, or `powershell` as an ordinary argv program remains
allowed when the caller deliberately names that executable and supplies
discrete arguments. The runtime must not invent that wrapper from a single
user string.

## Accepted creation shapes

Allowed public shapes are argv-based only:

```text
spawn(program, args)
run(program, args)
```

- `program` is one string naming the executable or PATH lookup key.
- `args` is a string array of discrete arguments, possibly empty.
- Optional structured options may carry cwd, env overlay, stdio mode, and
  timeout fields as ordinary typed values, never as a shell fragment.

## Diagnostics

When a proposed API or caller path attempts shell-string execution, the owner
must fail closed:

- stable code `invalidArgument` or a dedicated `shellRejected` code;
- message text that names shell-string execution as unsupported;
- no fallback to shell after failure.

Compatibility shims that accept one string and silently split on spaces are
also rejected. Space splitting is not argv parsing and is not a security or
correctness boundary.

## Relationship to adjacent owners

- Handle ownership: `VJLANG-LT-012.1`
- Stdio and exit status: `VJLANG-LT-012.2`
- Timeout/signal/environment: `VJLANG-LT-012.3`
- Implementation evidence that the public module has no shell default:
  `VJLANG-LT-012.5`

## Verification

`scripts/checks/language/check_vj_process_shell_rejection_contract.py` verifies that shell
defaults are rejected and argv-only creation remains the required public shape.
