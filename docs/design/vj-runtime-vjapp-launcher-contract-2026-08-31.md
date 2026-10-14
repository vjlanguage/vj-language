# VJ Runtime `vj start app.vjapp` launcher contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

P2-03-01 defines the production launcher surface for a portable bytecode or
prepared-startup-image `.vjapp` bundle. The bundle is a directory containing
a root `manifest` and a declared `.vjbc` or `.vjimg` entry. `vj start`
validates the bundle and then hands the entry to the adjacent `vj-server`
runtime host.

The launcher does not parse VJ source, read the development cache, invoke the
compiler, or select a fallback artifact. The `vj-server` handoff is an
`execv` replacement on Unix and a synchronous process launch on Windows, so
the started application owns the runtime process rather than a compiler CLI
child.

## Manifest

The implemented schema-1 manifest uses one `key=value` record per line:

```text
format=vjapp-1
entry_kind=portable-bytecode|prepared-startup-image
runtime=1.0.0-beta.1
entry=app.vjbc|app.vjimg
entry_sha256=<64 lowercase hexadecimal characters>
```

Duplicate keys, malformed records, another entry kind, a runtime-version
mismatch, an absolute or parent-traversing entry, an extension that does not
match its entry kind, a missing entry, and a digest mismatch are rejected
before the runtime host is started. `portable-bytecode` entries use `.vjbc`;
`prepared-startup-image` entries use `.vjimg` and must satisfy the startup
image header, target, checksum, and restore contract in `vj-server`. The entry
path is relative to the bundle root.

## Evidence boundary

`scripts/checks/stages/check_vj_vjapp_launcher.py` builds one VJ fixture into a
portable bytecode entry and a separate prepared startup image, packages both
without source, starts them through `vj start app.vjapp`, and checks the
startup traces for the absence of compiler phases. It also runs the native
executable control and verifies malformed, tampered, traversal, and extension
mismatch manifests fail before runtime startup. This closes the prepared
startup-image entry boundary; VJBlog application packaging, explicit
production-mode policy, and the clean-machine listener gate remain later
tasks.
