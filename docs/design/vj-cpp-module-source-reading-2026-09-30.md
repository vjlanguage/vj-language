# C++ module source reading and implicit async dependency audit

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source-reader correction implemented; typed-slot product rebuilt for diagnosis. Full five-strategy revalidation remains pending for this change.

## Owning contract

Filesystem source reads validate arguments, open, seek, size, rewind, allocation and complete read. Empty source is a valid owned NUL-terminated buffer. Module arena duplication preserves that empty buffer. File ownership is scoped, and failed reads free allocated source. A short read fails rather than admitting truncated source. Concurrent file growth is not an atomic snapshot guarantee; a successful read may contain the originally measured prefix.

Ordinary load, cached-error root retry and explicit reload copy read failures into loader-owned arena storage. Diagnostics identify the actual attempted path and failed operation. Dependency diagnostics can appear at an importing source location; that location is not necessarily the unreadable path.

## Confirmed full-application blocker

The earlier full probe reported 18 existing files as unreadable. The corrected reader identifies the attempted path as `std/promise`, with an open failure. Source inspection confirms that `async_await_prepare_imports` injects this dependency for async declarations before declaration collection, and the inherited async desugaring rewrites bodies to legacy Promise wrappers. This is a shared frontend mechanism, not evidence that any C++ execution strategy is ineffective.

The selected C++ Task continuation contract must own async typing and lowering before replacing that mechanism. Adding a dummy `std/promise` module or importing the legacy VM would preserve the wrong execution owner. Async calls must retain typed Task results and await suspension edges, with complete static checking before effects. The interpreter, native, tiered, trace and AOT paths must consume the same checked semantics. This replacement is not implemented by the reader correction.

Evidence: `../plan/evidence/cpp-module-read-diagnosis-2026-09-30.json`. Missing intrinsic services are additional confirmed coverage gaps. Full-application startup and runtime metrics remain unknown; no performance conclusion follows from this diagnosis.
