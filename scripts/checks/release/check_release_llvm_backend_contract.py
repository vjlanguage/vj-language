#!/usr/bin/env python3
"""Static ownership check for the portable LLVM backend boundary."""

from pathlib import Path
import sys


def require(text: str, needle: str, label: str, failures: list[str]) -> None:
    if needle not in text:
        failures.append(f"missing {label}: {needle}")


def main() -> int:
    root = Path(__file__).resolve().parent.parent.parent
    build = "\n".join(
        (root / relative_path).read_text(encoding="utf-8")
        for relative_path in (
            "build/runtime.zig",
            "build/context.zig",
        )
    )
    manifest = (root / "scripts/build/release/stage_manifest.sh").read_text(encoding="utf-8")
    staging = (root / "scripts/build/release/stage_artifacts.sh").read_text(encoding="utf-8")
    loader = (root / "src/codegen/native_codegen_backend_loader.cpp").read_text(encoding="utf-8")
    failures: list[str] = []

    require(build, '.name = "vj_llvm_backend"', "dynamic backend target", failures)
    require(build, 'src/codegen/native_codegen_backend_loader.cpp', "core facade source", failures)
    require(build, 'src/codegen/native_codegen.cpp', "backend native-codegen source", failures)
    require(build, 'src/codegen/llvm_backend.cpp', "backend LLVM source", failures)
    require(build, 'backend.root_module.linkSystemLibrary(llvm_lib_name', "backend LLVM link", failures)
    if 'vj_core.root_module.linkSystemLibrary(llvm_lib_name' in build:
        failures.append("libvj_core still links LLVM directly")
    require(manifest, 'release_llvm_backend_library_for_target', "backend stage manifest", failures)
    require(staging, 'release_llvm_backend_library_for_target', "backend staging", failures)
    require(loader, 'vj_dylib_open(path)', "bundle-relative lazy loader", failures)
    require(loader, 'libvj_llvm_backend', "backend file names", failures)
    require(loader, 'get_api(VJ_LLVM_BACKEND_ABI_VERSION)', "backend ABI negotiation", failures)
    require(loader, 'api->abi_version != VJ_LLVM_BACKEND_ABI_VERSION', "backend ABI validation", failures)
    require(loader, 'native_codegen_backend_last_error', "backend loader diagnostics", failures)
    require(loader, 'VJ native backend is missing: expected ', "missing-backend diagnostic", failures)
    require(loader, 'VJ native backend ABI mismatch: expected ', "ABI mismatch diagnostic", failures)
    if 'getenv("PATH")' in loader or 'getenv("VJ_LLVM_BACKEND' in loader:
        failures.append("loader contains a prohibited environment fallback")

    if failures:
        for failure in failures:
            print(f"release LLVM backend contract failed: {failure}", file=sys.stderr)
        return 1
    print("release LLVM backend contract passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
