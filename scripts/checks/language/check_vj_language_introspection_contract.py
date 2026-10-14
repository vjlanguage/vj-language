#!/usr/bin/env python3
"""Check the bounded VJ language introspection contract preparation."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PLAN = ROOT / "docs/plan/vj-language-introspection-contract-2026-08-05.md"
FIXTURE_DIR = ROOT / "docs/plan/introspectionFixtures"


def main() -> int:
    errors: list[str] = []
    if not PLAN.is_file():
        errors.append("missing introspection contract")
        print("\n".join(f"ERROR: {error}" for error in errors))
        return 1

    plan = PLAN.read_text(encoding="utf-8")
    required_plan_phrases = (
        "VJ Language Introspection and Reflection Contract",
        "VJLANG-INTROSPECTION-001",
        "Product reproductions",
        "Server/plugin adapter",
        "Game/component inspector",
        "Compiler-tool serializer",
        "Read-only by default",
        "VM/native parity is mandatory",
        "minimal",
        "standard",
        "full",
        "Runtime source evaluation and arbitrary code generation are not part of this plan.",
        "**Status:** Complete implementation contract",
        "Requirement-by-requirement acceptance matrix",
        "Source-level overload grouping is closed",
        "functionCallCount",
    )
    for phrase in required_plan_phrases:
        if phrase not in plan:
            errors.append(f"contract missing: {phrase}")

    fixtures = (
        ("serverPluginAdapter.vj", ("reflect.typeOf", "parameters", "reflect.isAssignable")),
        ("gameComponentInspector.vj", ("reflect.typeOf", "typeInfo.fields", "isReadable")),
        ("compilerToolSerializer.vj", ("reflect.typeOf", "field.get", "serializeValue")),
    )
    for filename, phrases in fixtures:
        path = FIXTURE_DIR / filename
        if not path.is_file():
            errors.append(f"missing fixture: {filename}")
            continue
        text = path.read_text(encoding="utf-8")
        for phrase in phrases:
            if phrase not in text:
                errors.append(f"fixture {filename} missing: {phrase}")
        if "std.reflect is intentionally not implemented yet" not in text and filename == "serverPluginAdapter.vj":
            errors.append("server fixture must remain explicitly design-only")

    executable_fixture = ROOT / "tests/misc/testReflectProductFixtures.vj"
    if not executable_fixture.is_file():
        errors.append("missing executable product fixture")
    else:
        executable_text = executable_fixture.read_text(encoding="utf-8")
        for phrase in (
            "validatePluginBoundary",
            "inspectGameComponent",
            "validateCompilerToolBoundary",
            "INTROSPECTION_PRODUCT_FIXTURES vm-native-contract=pass",
        ):
            if phrase not in executable_text:
                errors.append(f"executable product fixture missing: {phrase}")

    visibility_fixture = ROOT / "tests/misc/testReflectVisibilityBoundary.vj"
    if not visibility_fixture.is_file():
        errors.append("missing visibility boundary fixture")
    elif "authorizedFieldGet" not in visibility_fixture.read_text(encoding="utf-8"):
        errors.append("visibility fixture missing authorized private field read")

    derive_tool = ROOT / "scripts/build/tooling/vj_reflect_derive.py"
    derive_fixture = ROOT / "tests/misc/testReflectDeriveSource.vj"
    if not derive_tool.is_file():
        errors.append("missing build-time reflect derive tool")
    if not derive_fixture.is_file():
        errors.append("missing reflect derive fixture")
    else:
        derive_text = derive_fixture.read_text(encoding="utf-8")
        for phrase in ("handwrittenUserToJson", "handwrittenUserSchema",
                       "handwrittenUserToDebug"):
            if phrase not in derive_text:
                errors.append(f"derive fixture missing handwritten baseline: {phrase}")

    release_gate = ROOT / "scripts/checks/language/check_vj_introspection_release.py"
    minimal_fixture = ROOT / "tests/misc/testReflectMinimalRuntime.vj"
    if not release_gate.is_file():
        errors.append("missing introspection clean-host release gate")
    if not minimal_fixture.is_file():
        errors.append("missing minimal metadata runtime fixture")
    if not (ROOT / "tests/misc/testReflectStandardRuntime.vj").is_file():
        errors.append("missing standard metadata clean-host fixture")

    access_measurement = ROOT / "scripts/benchmarks/measure_vj_introspection_access.py"
    access_fixture = ROOT / "tests/misc/testReflectTypedAccessBenchmark.vj"
    if not access_measurement.is_file():
        errors.append("missing typed-access introspection measurement")
    if not access_fixture.is_file():
        errors.append("missing typed-access benchmark fixture")
    budget_gate = ROOT / "scripts/checks/language/check_vj_introspection_budget.py"
    if not budget_gate.is_file():
        errors.append("missing introspection metadata budget gate")

    manifest_api = ROOT / "vscode-vj/server/src/metadataManifest.ts"
    if not manifest_api.is_file():
        errors.append("missing LSP canonical metadata consumer")
    else:
        manifest_text = manifest_api.read_text(encoding="utf-8")
        for phrase in ("inspect-metadata", "artifactIdentity", "canonical type", "canonical function"):
            if phrase not in manifest_text:
                errors.append(f"LSP metadata consumer missing: {phrase}")
    if "vj_metadata_render_json" not in (ROOT / "include/vj/types.hpp").read_text(encoding="utf-8"):
        errors.append("missing canonical metadata JSON producer")
    if "vj.metadata.path" not in (ROOT / "vscode-vj/package.json").read_text(encoding="utf-8"):
        errors.append("missing LSP metadata path setting")
    if not (ROOT / "scripts/checks/language/check_vj_introspection_lsp_manifest.py").is_file():
        errors.append("missing real-process LSP metadata gate")
    if not (ROOT / "tests/misc/testReflectLspMetadata.vj").is_file():
        errors.append("missing dedicated LSP full-profile fixture")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ introspection contract: scope, product reproductions, and safety boundary recorded")
    print("VJ introspection contract: executable server/game/compiler-tool fixture recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
