#!/usr/bin/env python3
"""Require engine doctest entry points to use the isolated module runner."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]
TEST_ROOT = ROOT / "tests/doctest/engine"
TEST_CASE = re.compile(r"\bTEST_CASE\s*\(")
MAIN = re.compile(r"\bint\s+main\s*\(")
DIRECT_MAIN = "DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN"
RUNNER = "run_doctest_modules"


def main() -> int:
    failures = []
    source_files = sorted(TEST_ROOT.rglob("*.cpp"))
    runtime_build = (ROOT / "build/runtime.zig").read_text()
    doctest_build = (ROOT / "build/tests/doctest.zig").read_text()
    platform_build = (ROOT / "build/platform.zig").read_text()
    direct_code_owner = (ROOT / "engine/cpp/cmake/DirectCodeOwner.cmake").read_text()
    direct_code_test_is_registered = (
        "buildCppDirectCodeOwner" in runtime_build
        and "buildCppDirectCodeOwner" in platform_build
        and "direct_code_memory_test.cpp" in direct_code_owner
        and "isolated_doctest.cpp" in direct_code_owner
        and "vj_cpp_direct_code_memory_test" in direct_code_owner
        and '"test-component-code-memory-module"' in runtime_build
        and '"test-component-code-memory"' in runtime_build
        and "target.result.os.tag == .linux and target.result.cpu.arch == .x86_64" in runtime_build
    )
    test_files = 0
    test_cases = 0
    conditional_files = 0
    conditional_cases = 0
    inactive_sources = []

    for path in source_files:
        source = path.read_text()
        cases = len(TEST_CASE.findall(source))
        if cases == 0:
            continue

        relative = path.relative_to(ROOT).as_posix()
        registered_in_zig = f'"{relative}"' in runtime_build or f'"{relative}"' in doctest_build
        registered_in_direct_code_owner = (
            relative == "tests/doctest/engine/direct_code_memory_test.cpp"
            and direct_code_test_is_registered
        )
        if not registered_in_zig and not registered_in_direct_code_owner:
            inactive_sources.append(relative)
            continue

        if registered_in_direct_code_owner:
            conditional_files += 1
            conditional_cases += cases
        else:
            test_files += 1
            test_cases += cases
        if DIRECT_MAIN in source:
            failures.append(f"{relative}: direct Doctest main bypasses module isolation")
        if MAIN.search(source) and RUNNER not in source:
            failures.append(f"{relative}: custom main does not use the isolated module runner")

    shared_main = (ROOT / "tests/doctest/isolated_main.cpp").read_text()
    if RUNNER not in shared_main:
        failures.append("tests/doctest/isolated_main.cpp: shared main does not invoke the module runner")
    if '"tests/doctest/isolated_main.cpp"' not in doctest_build:
        failures.append("build/tests/doctest.zig: isolated runner is not linked to doctest targets")
    if "doctest.addIsolatedRunner(b," not in runtime_build:
        failures.append("build/runtime.zig: test targets are missing the isolated doctest main")
    if '"tests/doctest/engine/isolated_doctest.cpp"' not in runtime_build:
        failures.append("build/runtime.zig: isolated doctest implementation is not linked")

    module_runner = (ROOT / "engine/cpp/tests/support/isolated_module_runner.hpp").read_text()
    if "clear_inherited_environment()" not in module_runner or "::unsetenv(name.c_str())" not in module_runner:
        failures.append("isolated_module_runner.hpp: module child inherits the parent environment")
    if '"VJ_ARTIFACT_ROOT"' not in module_runner:
        failures.append("isolated_module_runner.hpp: declared artifact-root input is not preserved")
    runner_contract = (TEST_ROOT / "isolated_module_runner_test.cpp").read_text()
    if '"tests/doctest/engine/isolated_module_runner_test.cpp"' not in doctest_build:
        failures.append("build/tests/doctest.zig: isolated runner contract test is not registered")
    if "VJ_TEST_ISOLATION_AMBIENT_SENTINEL" not in runner_contract or \
            "ambient test state leaked into the module child" not in runner_contract:
        failures.append("isolated_module_runner_test.cpp: ambient environment leak is not covered")

    resource_test = (ROOT / "tests/doctest/engine/component_resource_test.cpp").read_text()
    if RUNNER not in resource_test:
        failures.append("component_resource_test.cpp: executable entry bypasses the module runner")

    if failures:
        print("C++ doctest isolation check failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    print(
        f"C++ doctest isolation check passed: {test_cases} cases across "
        f"{test_files} Zig-registered engine sources use isolated entry points; "
        f"{conditional_cases} cases across {conditional_files} conditionally "
        f"registered CMake source(s) use isolated entry points (Linux x86_64 run step); "
        f"{len(inactive_sources)} sources are outside the active test build: "
        f"{', '.join(inactive_sources) or 'none'}."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
