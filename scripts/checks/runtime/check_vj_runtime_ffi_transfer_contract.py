#!/usr/bin/env python3
"""Verify the P3-02 FFI ownership transfer contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-ffi-transfer-contract-2026-08-31.md"
OWNERSHIP = ROOT / "include/vj/runtime/ownership.hpp"
HEADER = ROOT / "include/vj/ffi.hpp"
VIEW = ROOT / "include/vj/ffi_view.hpp"
IMPLEMENTATION = ROOT / "src/runtime/ffi.cpp"
CPP_TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
FFI_TEST = ROOT / "tests/runtime/test_ffi.cpp"


def main() -> int:
    sources = {
        CONTRACT: CONTRACT.read_text(encoding="utf-8"),
        OWNERSHIP: OWNERSHIP.read_text(encoding="utf-8"),
        HEADER: HEADER.read_text(encoding="utf-8"),
        VIEW: VIEW.read_text(encoding="utf-8"),
        IMPLEMENTATION: IMPLEMENTATION.read_text(encoding="utf-8"),
        CPP_TEST: CPP_TEST.read_text(encoding="utf-8"),
        FFI_TEST: FFI_TEST.read_text(encoding="utf-8"),
    }
    errors: list[str] = []
    required = {
        CONTRACT: (
            "moving it transfers the sole destroy obligation",
            "moves descriptor ownership to the context",
            "remains caller-owned",
            "borrowed for the duration of one foreign call",
            "must not retain it",
            "call_vj_value_identity",
            "reject_raw_struct_option_abi",
        ),
        OWNERSHIP: (
            "struct FfiBoundaryOwnership",
            "context = HandleTransfer::MoveOnly",
            "registered_descriptor = HandleTransfer::MoveOnly",
            "foreign_vj_value = HandleTransfer::BorrowedView",
            "function_signature = HandleTransfer::BorrowedView",
        ),
        HEADER: (
            "borrowed for this call only",
            "registration transfers descriptor ownership to ctx",
            "its signature remains caller-owned",
            "VJ arguments are borrowed for the duration of the call",
        ),
        VIEW: (
            "FfiBoundaryOwnership::context",
            "FfiBoundaryOwnership::foreign_vj_value",
            "FfiBoundaryOwnership::function_signature",
        ),
        IMPLEMENTATION: (
            "ctx->types[ctx->type_count] = type",
            "ctx->functions[ctx->function_count++] = func",
            "ffi_type_free_impl(ctx->types[i])",
            "ffi_function_free_impl(ctx->functions[i])",
        ),
        CPP_TEST: (
            "FfiContextGuard moved_context(std::move(context_guard))",
            "context ownership moves once",
        ),
        FFI_TEST: (
            "TEST(call_vj_value_identity)",
            "FFI_TYPE_VJ_VALUE copies one borrowed NaN-boxed word",
            "TEST(reject_raw_struct_option_abi)",
        ),
    }
    for path, phrases in required.items():
        for phrase in phrases:
            if phrase not in sources[path]:
                errors.append(f"missing FFI-transfer anchor in {path.name}: {phrase}")

    for forbidden in (
        "foreign function owns VjValue",
        "context destroys the parent VM",
        "function owns its signature",
    ):
        if forbidden in sources[CONTRACT]:
            errors.append(f"forbidden FFI-transfer claim: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 FFI transfer: context and descriptor move owners verified")
    print("VJ P3-02 FFI transfer: VJ value and signature borrowed views verified")
    print("VJ P3-02 FFI transfer: native positive/negative evidence anchors verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
