# VJ Blog Native Empty-Data Fix Summary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

This note captures the root-cause investigation and fix set for the native VJ Blog regression where:

- public pages rendered the shell but lost real content data
- admin dashboard sections rendered headings/cards but lost live queue and metrics data
- the issue reproduced on the real native executable, not just in isolated unit tests

## User-visible symptom

After a native `zig build` and real app launch:

- `/` rendered the blog chrome but not the expected post content
- `/categories` and `/contact` rendered the page frame but not the expected data blocks
- `/admin` rendered the dashboard structure but the data-driven sections were empty

The regression affected both the frontend and backend surfaces because the same native value transport path fed SSR templates, JSON/native bridge code, dynamic arrays, and admin view-model rendering.

## Root cause

The primary production bug was caused by native LLVM/runtime representation mismatches across three connected surfaces:

1. `any` boxing and unboxing in the LLVM backend
2. dynamic array / object handle transport in the native runtime
3. string and JSON/native bridge conversion for template-facing values

The concrete failure mode was:

- runtime-managed arrays and strings crossed native call boundaries with inconsistent boxing rules
- array read/write operations sometimes treated boxed `any` payloads as raw integers or raw pointers
- JSON/native conversion sometimes failed to recognize dynamic-array handles as arrays
- SSR and admin view-model code then received structurally valid containers whose payload values were unreadable or empty at render time

That is why the page shell still appeared while the data sections disappeared.

## Fixes

### Native codegen

[Updated `/Users/linkworld01/lab/vj/src/codegen/llvm_backend.cpp`](../../src/codegen/llvm_backend.cpp) so that native lowering consistently boxes and unboxes array/string/`any` values:

- box value slots for array mutation and membership runtime calls
- unbox array read results back to the requested semantic type
- preserve already-boxed `i64` payloads when re-packing `any`
- correctly handle boxed string values when a string is recovered from an `i64`/`any` path
- apply the same coercion rules to ordinary lowered calls, not only the specialized runtime-call fast path

### Native runtime

[Updated `/Users/linkworld01/lab/vj/src/runtime/vj_native_runtime.cpp`](../../src/runtime/vj_native_runtime.cpp) so that runtime handles are validated and interpreted consistently:

- tightened object/tag checks
- added dynamic-array magic validation
- unwrapped int-tagged handle bits before treating them as runtime handles
- taught array helpers to accept both raw dynamic-array handles and boxed array values
- boxed string payloads before pushing them into runtime arrays
- taught JSON conversion to recognize int-tagged dynamic arrays as arrays instead of plain numbers

## Additional test fix

While closing out the native regression, one residual admin test failure was traced to test data isolation rather than the production runtime:

- `/Users/linkworld01/lab/vj/vjblog/tests/integration/testAdminDashboard.vj` (unavailable retained target: `/Users/linkworld01/lab/vj/vjblog/tests/integration/testAdminDashboard.vj`) used a timestamp-based `uniqueToken()` that could collapse into the same scientific-notation-shaped token across repeated fast reruns
- that caused test roots, slugs, and usernames to collide with an older database, which made seed creation appear to fail even though the native app itself was already healthy

The test now uses `crypto.uuid()`-backed uniqueness so repeated native reruns do not reuse the same test database identity.

## Verification

The following were re-verified on the native path after the fixes:

- `zig build`
- native public taxonomy integration flow
- native admin dashboard rendering flow
- real native VJ Blog HTTP pages

## Final live-server diagnosis

One last confusing symptom remained during local verification: after the source-level fix and passing native tests, `http://localhost:3101/about` still returned raw HTML as `text/plain`.

That turned out to be a process-state problem, not a remaining code bug:

- in-process dispatch against the real `vjblog/data/vjblog.db` returned correct HTML for `/about`, `/contact`, and `/categories`
- the long-running `3101` server process was still serving an older in-memory executable image
- rebuilding `/tmp/vjblog_native.out` alone was not sufficient; the old process had to be stopped and restarted from the freshly built binary

After restarting the server from the new native executable, the live endpoints returned the expected HTML again:

- `/about` -> `Content-Type: text/html; charset=utf-8`
- `/contact` -> `Content-Type: text/html; charset=utf-8`
- `/categories` -> `Content-Type: text/html; charset=utf-8`

Observed outcomes:

- home page rendered real posts again
- categories and contact pages rendered their expected data sections again
- admin dashboard rendered metrics, editorial health, quick actions, and queue data again

## Result

The production native empty-data regression was fixed at the compiler/runtime boundary, not with a framework workaround. The remaining admin test instability was separately fixed at the test-isolation layer so repeated reruns stay trustworthy.
