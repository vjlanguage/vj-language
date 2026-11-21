#!/usr/bin/env python3
"""Guard the maintained C++ product graph against retired execution owners."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]


def fail(message: str) -> int:
    print(f"component product owner check: FAIL: {message}", file=sys.stderr)
    return 1


def main() -> int:
    runtime = (ROOT / "build/runtime.zig").read_text(encoding="utf-8")
    runner = (ROOT / "engine/cpp/src/cpp_product_runner.cpp").read_text(encoding="utf-8")
    launcher = (ROOT / "src/main.cpp").read_text(encoding="utf-8")

    required = (
        '"component-runtime"',
        'engine/cpp/src/cpp_product_runner.cpp',
        'engine/cpp/src/cpp_product_compile.cpp',
        'engine/cpp/src/cpp_product_artifact.cpp',
        'engine/cpp/src/cpp_product_artifact_reader.cpp',
    )
    for marker in required:
        if marker not in runtime:
            return fail(f"maintained build graph is missing {marker}")

    retired = (
        "program_instance.cpp",
        "typed_slot_interpreter.cpp",
        "native_root_dispatch.cpp",
        "strategy_call_executor.cpp",
        "cpp_checked_scalar_lowering.cpp",
        "cpp_native_baseline.cpp",
        "cpp_native_codegen.cpp",
        "session_host_catalogue",
        "http_service.hpp",
    )
    for marker in retired:
        if marker in runtime:
            return fail(f"retired owner {marker} is reachable from build/runtime.zig")

    retired_files = (
        "engine/cpp/include/vj/checked_program_instance.hpp",
        "engine/cpp/include/vj/cpp_checked_scalar_lowering.hpp",
        "engine/cpp/include/vj/cpp_native_baseline.hpp",
        "engine/cpp/include/vj/cpp_native_codegen.hpp",
        "engine/cpp/include/vj/program_instance.hpp",
        "engine/cpp/include/vj/strategy_call_executor.hpp",
        "engine/cpp/src/cpp_checked_scalar_lowering.cpp",
        "engine/cpp/src/native_baseline.cpp",
        "engine/cpp/src/native_program.cpp",
        "engine/cpp/src/native_root_dispatch.cpp",
        "engine/cpp/src/program_instance.cpp",
        "engine/cpp/src/strategy_call_executor.cpp",
        "engine/cpp/src/tiered_jit.cpp",
        "engine/cpp/src/trace_jit.cpp",
        "engine/cpp/src/typed_slot_interpreter.cpp",
        "engine/cpp/include/vj/cpp_scalar_cfg_abi.h",
        "engine/cpp/include/vj/http_request_dispatch.hpp",
        "engine/cpp/include/vj/compiled_continuation.hpp",
        "engine/cpp/include/vj/trace_codegen.hpp",
        "engine/cpp/cmake/CompilerProvider.cmake",
        "engine/cpp/include/vj/function_catalogue_admission.hpp",
    )
    for relative in retired_files:
        if (ROOT / relative).exists():
            return fail(f"retired execution source still exists: {relative}")

    direct_cmake = (ROOT / "engine/cpp/direct-code/CMakeLists.txt").read_text(encoding="utf-8")
    if "vj_add_direct_code_owner()" in direct_cmake:
        return fail("canonical component CMake graph still enables historical continuation compilation")

    if "ComponentProductSession" not in runner:
        return fail("the C++ product runner does not enter ComponentProductSession")
    if "vj_cpp_product_run" not in launcher:
        return fail("the CLI launcher does not call the component product C ABI")

    # Source authority cannot be replaced by the retired migration aggregate.
    for path in (ROOT / "src/main.cpp", ROOT / "engine/cpp/src/cpp_product_compile.cpp"):
        if "VJ_APPLICATION_BYTECODE_AGGREGATE" in path.read_text(encoding="utf-8"):
            return fail(f"retired application selector owns product admission: {path.relative_to(ROOT)}")

    # Native calls must execute emitted code or enter the common checked frame.
    # The former private C++ opcode evaluators duplicated the runtime owner.
    frames = (ROOT / "engine/cpp/include/vj/component_job_frames.hpp").read_text(encoding="utf-8")
    for owner in ("run_native_scalar_leaf_call", "run_native_linear_body_call", "run_native_linear_frame_call"):
        if owner in frames:
            return fail(f"retired native-call instruction evaluator remains: {owner}")

    component_roots = [ROOT / "engine/cpp/include/vj", ROOT / "engine/cpp/src"]
    legacy_include = 'cpp_native_baseline.hpp'
    legacy_abi = 'cpp_scalar_cfg_abi.h'
    legacy_symbols = (
        'ProgramInstance',
        'StrategyCallExecutor',
        'vj_cpp_native_',
        'vj_cpp_tiered_',
        'vj_cpp_trace_',
    )
    for directory in component_roots:
        for path in directory.glob("component_*.hpp"):
            text = path.read_text(encoding="utf-8")
            if legacy_include in text or legacy_abi in text:
                return fail(f"component header depends on the legacy backend ABI: {path.relative_to(ROOT)}")
        for path in directory.glob("checked_*.hpp"):
            text = path.read_text(encoding="utf-8")
            if legacy_include in text or legacy_abi in text:
                return fail(f"checked header depends on the legacy backend ABI: {path.relative_to(ROOT)}")

    source_program = (ROOT / "engine/cpp/include/vj/checked_source_program.hpp").read_text(encoding="utf-8")
    if "CheckedProgramInstance" in source_program:
        return fail("checked source program retains the retired CheckedProgramInstance owner")

    product_sources = (
        ROOT / "engine/cpp/src/cpp_product_compile.cpp",
        ROOT / "engine/cpp/src/cpp_product_runner.cpp",
        ROOT / "engine/cpp/src/cpp_product_artifact.cpp",
        ROOT / "engine/cpp/src/cpp_product_artifact_reader.cpp",
        ROOT / "engine/cpp/src/vj_run_main.cpp",
        ROOT / "engine/cpp/include/vj/cpp_product_runner.h",
    )
    for path in product_sources:
        text = path.read_text(encoding="utf-8")
        if legacy_include in text or legacy_abi in text:
            return fail(f"product owner imports the legacy backend ABI: {path.relative_to(ROOT)}")
        for symbol in legacy_symbols:
            if symbol in text:
                return fail(f"product owner references retired execution symbol {symbol}: {path.relative_to(ROOT)}")

    for relative in ("benchmarks/http/vjExpressBenchmarkServer.vj", "examples/demos/expressDemo.vj"):
        source = (ROOT / relative).read_text(encoding="utf-8")
        if any("import" in line and "vj-express" in line for line in source.splitlines()):
            return fail(f"maintained HTTP source still imports retired vj-express: {relative}")

    print("component product owner check: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
