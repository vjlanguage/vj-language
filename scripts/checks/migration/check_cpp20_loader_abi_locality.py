#!/usr/bin/env python3
"""Check that dynamic-backend ABI and OS loader code stay backend-local."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
ABI_HEADER = ROOT / "include/vj/vj_llvm_backend_abi.hpp"
LOADER = ROOT / "src/codegen/native_codegen_backend_loader.cpp"
API_OWNER = ROOT / "src/codegen/llvm_backend_api.cpp"


def fail(message: str) -> None:
    print(f"FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    header_text = ABI_HEADER.read_text()
    loader_text = LOADER.read_text()
    api_text = API_OWNER.read_text()

    if "VjLlvmBackendApi" not in header_text:
        fail("LLVM backend ABI record is missing")
    if "VjLlvmBackendApi" not in loader_text or "VjLlvmBackendApi" not in api_text:
        fail("LLVM backend ABI record is not shared by both local owners")

    include_owners = []
    for path in (ROOT / "src").rglob("*.cpp"):
        if '"vj/vj_llvm_backend_abi.hpp"' in path.read_text():
            include_owners.append(path.relative_to(ROOT).as_posix())
    expected = {
        "src/codegen/native_codegen_backend_loader.cpp",
        "src/codegen/llvm_backend_api.cpp",
    }
    if set(include_owners) != expected:
        fail(f"LLVM loader ABI leaked to non-local sources: {sorted(include_owners)}")

    for marker in ("VJ_OS_WINDOWS", "VJ_OS_MACOS", "vj_dylib_open", "vj_dylib_sym"):
        if marker not in loader_text:
            fail(f"OS loader marker missing from loader owner: {marker}")
    if any(marker in api_text for marker in ("LoadLibrary", "dlopen", "dyld", "VJ_OS_WINDOWS")):
        fail("dynamic-loader platform declarations leaked into API table owner")

    print(
        "PASS: LLVM loader ABI has 2 local owners, OS dynamic-loader branches "
        "stay in native_codegen_backend_loader.cpp, and no source leakage exists"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
