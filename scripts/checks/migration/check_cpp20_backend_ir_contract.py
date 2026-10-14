#!/usr/bin/env python3
"""Check that every native backend consumes the one C++ IR build graph.

This is intentionally a source/build contract check.  It rejects a backend
that grows a private IR or semantic source list, or that receives a C source
unit instead of the canonical C++ implementation and interop boundary.
"""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
COMPILER_CORE = ROOT / "build/compiler_core.zig"
RUNTIME_BUILD = ROOT / "build/runtime.zig"

BACKEND_SOURCES = (
    "src/codegen/backend.cpp",
    "src/codegen/backend_targets.cpp",
    "src/codegen/native.cpp",
    "src/codegen/wasm.cpp",
    "src/codegen/llvm_backend.cpp",
)


def fail(message: str) -> None:
    print(f"FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    compiler_core = COMPILER_CORE.read_text()
    runtime_build = RUNTIME_BUILD.read_text()

    ir_entries = re.findall(r'"(src/(?:ir|workflow/ir)/[^\"]+\.(?:cpp|c))"', compiler_core)
    if not ir_entries:
        fail("compiler_core.zig has no canonical IR source entries")
    if any(path.endswith(".c") for path in ir_entries):
        fail(f"canonical IR source list contains C input: {ir_entries}")

    ir_impls = {path for path in ir_entries if not path.endswith("_interop.cpp")}
    missing_interop = {
        f"{path[:-4]}_interop.cpp"
        for path in ir_impls
        if f"{path[:-4]}_interop.cpp" not in ir_entries
        and path not in {"src/workflow/ir/workflow_ir.cpp"}
    }
    if missing_interop:
        fail(f"canonical IR implementation lacks interop boundary: {sorted(missing_interop)}")

    for source in BACKEND_SOURCES:
        text = (ROOT / source).read_text()
        if '"vj/ir.hpp"' not in text:
            fail(f"backend source does not consume canonical IR header: {source}")
        if source != "src/codegen/llvm_backend.cpp" and "src/ir/" in text:
            fail(f"backend source embeds a private IR source path: {source}")

    backend_block = runtime_build[runtime_build.find("const vj_llvm_backend"):]
    if "compiler_core.linkInstalledVjCore(backend, vj_core" not in backend_block:
        fail("LLVM backend is not linked against the canonical vj_core IR graph")
    if re.search(r'addCSourceFile\(\.\{ \.file = b\.path\("src/(?:ir|semantic)/', backend_block):
        fail("backend build block adds private IR or semantic sources")

    print(
        "PASS: canonical C++ IR graph covers "
        f"{len(ir_entries)} source entries; {len(BACKEND_SOURCES)} backends consume vj/ir.hpp "
        "and LLVM links the shared vj_core graph"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
