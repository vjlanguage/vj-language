# VJ Stage Four — Tool Module / Package / FFI Cases

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-036.2`  
**Status:** Cross-module scan helper plus package/FFI regression evidence.

## Cases

| Case | Evidence |
|---|---|
| Cross-module exports | `tests/misc/stageFourToolScan.vj` → `scanOne`, `formatToolExit`, `toolDiagCode` |
| Product import | `testStageFourToolProduct.vj` imports `./stageFourToolScan` |
| Package suite | `zig build test-package` |
| FFI suite | `zig build test-ffi` |

## Forbidden

1. Inlining the helper back into the product fixture without an owner task.
2. Treating package/FFI suite green as a new public CLI ship claim.

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_tool_module_package.sh
```
