# VJ Stage Four — Server Module, Package, FFI, and Resource Cases

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-029.3`  
**Status:** Server acceptance includes a named-export module helper, resource
fail-closed cases, and attached foundation package/FFI suite evidence.
Repeatable commands remain `029.4`.

## Cases

| Case | Evidence |
|---|---|
| Module | `tests/misc/stageFourServerRoutes.vj` named exports used by `testStageFourServerProduct.vj` |
| Package | `zig build test-package` (foundation package/lockfile contract; not a remote registry) |
| FFI | `zig build test-ffi` plus server wrong-kind check (`dbConn` is not a `TcpListener`) |
| Resource | use-after-close accept/query fail closed; idempotent second `socket.close` |

## Entry point

```text
./scripts/checks/stages/check_vj_stage_four_server_module_package_ffi_resource.sh
```

## Forbidden

1. Inventing a remote package registry for this task.
2. Claiming typed product FFI APIs beyond the foundation C ABI / test-ffi suite.
3. Softening wrong-kind or use-after-close fail-closed behavior.

## Verification

Observed pass of the entry-point script on the development host.
