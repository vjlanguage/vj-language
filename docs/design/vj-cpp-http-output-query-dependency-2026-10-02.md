# Maintained HTTP Output Query Dependency

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: dependency API extension implemented and build-validated; graceful drain remains unimplemented.

## Interface and ownership

A pinned patch adds public `HttpResponse::pendingOutputBytes()` forwarding the existing protected `AsyncSocket::getBufferedAmount()` implementation. It is a read-only query of user-space socket backpressure. It does not change write behavior, object layout, connection lifetime, or ABI data members. The owner thread may query a socket only while an authoritative socket-open/close registry proves it live.

The value excludes kernel output and the current loop cork buffer. Drain code must query after uncorking, when native callback processing has completed, and cannot interpret it as peer receipt acknowledgment. Bodyless response completion alone still does not establish buffered-output completion.

## Reproducible dependency application

The tracked patch lives in `scripts/build/dependencies/uwebsockets-output-query.patch`. The helper verifies exact hashes before and after application, fails on an unexpected dependency revision, and accepts repeated application only for the expected final header. A concurrent application failure is accepted only after verifying the exact final hash.

The guarded product build runs this helper under its existing build lock before Zig. Standalone CMake applies the same contract during configuration. The ignored dependency header is not the authoritative deliverable; the tracked patch and helper reconstruct it. Direct Zig invocation that bypasses the guarded entry point is not verified here.

## Verification and limits

The public query compiled in a standalone syntax probe. CMake rebuilt the typed-slot transport test; the existing HTTP transport executable exited 0. The ordinary guarded typed-slot ReleaseFast product build exited 0. Scoped review approved the API and shell boundary; its concurrent configure concern was addressed by verifying the final hash on apply failure. Windows and other platform builds remain unverified.

This change exposes a required ownership fact, but does not implement socket tracking, service drain, signal delivery, or graceful product exit. It has no measured startup or throughput benefit. The previous five-strategy performance and SIGTERM records remain historical measurements of their retained binaries. Rust and Cargo were not modified.

Next: track all live HTTP sockets independently from request entries using native open/close callbacks, and retire output only after the post-callback buffer query reports no pending bytes. Verify large bodyless headers and keepalive reuse before service Task integration.
