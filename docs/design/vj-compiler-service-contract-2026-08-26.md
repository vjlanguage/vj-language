# VJ Compiler Service Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: Persistent development launcher integration and owned-service lifecycle
implemented; edit/reload benchmark and cancellation closure remain open

`vj compiler-service <entry.vj>` is a long-lived development process. It owns
one parser arena, semantic analyzer, module loader, and compiler cache context
for the lifetime of the process. Application processes consume the published
cache artifacts; they do not receive VM objects or pointers from the service.

## Protocol

The service reads UTF-8 line commands from stdin and writes tab-separated
machine-readable events to stdout. On POSIX development hosts it can instead
listen on a Unix-domain socket with `--socket <path>`; each client connection
uses the same one-command/one-response line protocol:

```text
status
refresh\t<changed-module-path>
refresh-all
quit
```

It emits `compiler-service ready` after the initial graph has been materialized,
`status ready` for a health probe, and `refresh ok` with rebuilt/reused counts
after an incremental module refresh. An entry-module or graph-shape change is
reported as `refresh error` and requires a service restart; it must not be
silently treated as a leaf-module edit.

## Ownership and safety

- The service owns its semantic loader and arena until `quit` or EOF.
- The launcher owns the service process, PID record, socket record, and
  identity record; an application process never adopts that ownership.
- The launcher handshake is the exact `SERVICE_IDENTITY_VERSION` plus the
  content digest of the selected `vj` binary and its LLVM backend. A missing
  or changed identity stops the owned service before reuse.
- Published bytecode is written through the existing staged cache transaction.
- Refreshes use the Stage12.2 dirty-closure planner and preserve unchanged
  module artifacts.
- The service never publishes a partially compiled generation.
- Idle shutdown is explicit: the owner sends `quit` or closes the service
  through the lifecycle manager. There is no undocumented autonomous timeout;
  EOF and owner cleanup are the deterministic shutdown boundaries.
- A dead, unowned, stale-identity, unresponsive, or graph-incompatible
  service is removed and replaced by a newly owned service. The replacement
  must pass readiness and artifact publication before the application starts.
- The service is a development optimization, not a production runtime and not
  a replacement for the native or portable application artifact contract.

The persistent-context boundary is directly exercised by the Stage12.2
socket gate: one service retains the parser, semantic analyzer, module loader,
stdlib interface-pack state, and target configuration while handling initial
materialization, a leaf refresh, a clean refresh, and a restart that consumes
the valid linked artifact. A separate real VJBlog API + React launcher run
observes the same service PID across application launches. No VM object or
foreign pointer crosses this compiler boundary.

## Current evidence and boundary

`scripts/checks/stages/check_stage12_2_compiler_service.py` starts one Unix-
socket service, probes its status, edits one leaf module, and verifies
`rebuilt=1, reused=4` without starting a second compiler process.
`scripts/checks/stages/check_vj_compiler_service_source_root.py` starts the
real service against two distinct temporary source roots using the same
runtime state. The launcher detects the PID as belonging to the selected
compiler binary but rejects the entry-point mismatch, terminates that stale
owner, and starts a replacement whose command line names the requested root.
The same launcher retains the exact compiler/backend identity handshake;
source-root matching and binary/backend matching are both required before
reuse.
`scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` additionally
starts the real VJBlog API + React launcher twice and verifies that the second
application start reuses the same service PID with `rebuilt=0, reused=81`.
The same gate then terminates that owned service and verifies that the next
launcher start creates a new service PID and reaches API + React readiness.
The launcher lifecycle and crash recovery are now wired. The edit/reload gate
records initial-ready, dirty-refresh, and clean-refresh durations; cancellation
semantics remain open for B03-T01.

The startup split is measured by
`scripts/checks/stages/check_vj_compiler_service_startup_split.py`: it first
waits for the real compiler-service artifact response, then starts the VM
application with the same service PID, and finally starts the native artifact
path after stopping the service. A passing macOS run recorded daemon ready
`2.936s`, VM backend/frontend readiness `3.853/4.193s`, and native
backend/frontend readiness `1.262/1.592s`; the native path emitted no
compiler-service marker and created no service state. These are separate
startup lanes, not a combined application number.

The ten-launch gate
`scripts/checks/stages/check_vj_compiler_service_ten_launches.py` then ran ten
unchanged real VJBlog VM launches against the prewarmed service. All ten
reached backend/frontend readiness with one service PID and one linked-artifact
inode, nanosecond mtime, and size; the first launch measured `3.855/4.193s`
and launches 2-10 stayed at approximately `0.42/0.75s`. This proves the
unchanged sequence does not restart the compiler graph or rewrite the linked
artifact.

The lifecycle contract is intentionally narrower than a general distributed
daemon protocol: identity validation belongs to the launcher, shutdown belongs
to the owner, and process replacement is required after a failed health check.
