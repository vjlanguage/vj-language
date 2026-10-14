#!/usr/bin/env python3
"""Run representative product-path checks for the VJ language contract gate."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[3]


def run(label, command):
    print(f"=== VJ language contract: {label} ===")
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True)
    if result.stdout:
        sys.stdout.write(result.stdout)
    if result.stderr:
        sys.stderr.write(result.stderr)
    if result.returncode != 0:
        raise SystemExit(f"VJ language contract check failed: {label} ({result.returncode})")


def run_expected_failure(label, command):
    print(f"=== VJ language contract: {label} ===")
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True)
    if result.returncode == 0:
        raise SystemExit(f"VJ language contract check unexpectedly passed: {label}")
    diagnostic = (result.stdout + "\n" + result.stderr).strip()
    if diagnostic:
        print(diagnostic)


def check_declaration_extension_contract(vj):
    fixture = "tests/misc/testDeclarationExtensionKeywordContract.vj"
    run("VM declaration-extension keyword contract", [vj, "run", fixture])

    with tempfile.TemporaryDirectory(prefix="vj-declaration-extension-contract-") as temp_dir:
        output = str(Path(temp_dir) / "declaration_extension_keywords")
        run("native declaration-extension keyword contract", [
            vj, "build", fixture, "-o", output, "--run",
        ])

        negative_cases = {
            "struct getter": "struct Box { get value -> int { return 1; } }",
            "struct setter": "struct Box { set value(next: int) { return; } }",
            "struct static member": "struct Box { static value: int }",
            "interface operator": "interface Addable { func operator+(other: Addable) -> Addable; }",
            "interface getter": "interface Named { get name -> string; }",
            "interface setter": "interface Named { set name(value: string); }",
            "interface static member": "interface Factory { static func create() -> Factory; }",
            "new expression": "func main() { let value = new Box(); }",
            "delete expression": "func main(target: any) { delete target.value; }",
        }
        for label, source in negative_cases.items():
            source_path = Path(temp_dir) / (re.sub(r"[^a-z0-9]+", "_", label.lower()) + ".vj")
            source_path.write_text(source + "\n", encoding="utf-8")
            run_expected_failure(label, [vj, "run", str(source_path)])


def check_metaprogramming_contract(vj):
    llstar_source = (ROOT / "src/parser/llstar_parser.cpp").read_text(encoding="utf-8")
    required_owners = (
        "llstar_parse_macro_decl_direct",
        "llstar_parse_macro_call_direct",
        "llstar_parse_comptime_stmt_direct",
        "llstar_parse_comptime_expr_direct",
        # Keep this tied to the maintained direct-parser owner and its typed
        # token-view location boundary rather than a legacy C-token spelling.
        "ParserTokenLocation const loc = macro_view.location",
    )
    for owner in required_owners:
        if owner not in llstar_source:
            raise SystemExit(f"missing LL(*) metaprogramming owner: {owner}")
    if re.search(r"parser_parse_(?:macro|comptime)", llstar_source):
        raise SystemExit("LL(*) metaprogramming path still references an RD parser fallback")

    retained_fixtures = (
        ("language macro", "tests/misc/testLanguageMacroExpressionContract.vj"),
        ("comptime", "tests/misc/testComptimeExpressionContract.vj"),
        ("preprocessor plus language macro", "tests/misc/testPreprocessorLanguageMacroComposition.vj"),
    )
    for label, fixture in retained_fixtures:
        run(f"VM {label} contract", [vj, "run", fixture])

    with tempfile.TemporaryDirectory(prefix="vj-metaprogramming-contract-") as temp_dir:
        output_dir = Path(temp_dir)
        for label, fixture in retained_fixtures:
            output = output_dir / re.sub(r"[^a-z0-9]+", "_", label.lower())
            run(f"native {label} contract", [
                vj, "build", fixture, "-o", str(output), "--run",
            ])
        for label, fixture in (
            ("unsupported comptime block", "tests/misc/testComptimeBlockInvalid.vj"),
            ("runtime comptime dependency", "tests/misc/testComptimeRuntimeDependencyInvalid.vj"),
        ):
            run_expected_failure(label, [vj, "run", fixture])


def check_formatter_visualizer_contract(vj):
    fixture = ROOT / "tests/parser/fixtures/task042FormatterRoundtrip.vj"
    result = subprocess.run(
        [vj, "dump", "--ast", str(fixture)],
        cwd=ROOT,
        text=True,
        capture_output=True,
    )
    output = result.stdout + "\n" + result.stderr
    if output:
        sys.stdout.write(output)
    if result.returncode != 0:
        raise SystemExit(
            "VJ language contract check failed: LL(*) formatter/visualizer dump "
            f"({result.returncode})"
        )

    forbidden = ("UnknownDecl", "UnknownStmt", "UnknownExpr")
    present_forbidden = [name for name in forbidden if name in output]
    if present_forbidden:
        raise SystemExit(
            "LL(*) AST dump contains unknown nodes: " + ", ".join(present_forbidden)
        )

    required_names = (
        "VarDecl", "FuncDecl", "StructDecl", "EnumDecl", "InterfaceDecl",
        "ImplDecl", "DestructureDecl", "MacroDecl", "ImportDecl", "ExportDecl",
        "ModuleDecl", "TypeAliasDecl", "ExprStmt", "BlockStmt", "IfStmt",
        "WhileStmt", "ForStmt", "ForInStmt", "ReturnStmt", "ThrowStmt",
        "BreakStmt", "ContinueStmt", "DeferStmt", "EmptyStmt", "ComptimeStmt",
        "DeclStmt", "TryStmt", "IntegerLit", "FloatLit", "StringLit",
        "InterpolatedString", "BoolLit", "NullLit", "Identifier", "BinaryExpr",
        "UnaryExpr", "TernaryExpr", "Grouping", "CallExpr", "IndexExpr",
        "MemberExpr", "ScopeAccess", "ArrayLit", "TupleLit", "StructLit",
        "ObjectLit", "Assignment", "DestructAssignment", "LambdaExpr",
        "ComptimeExpr", "MacroCall", "MatchExpr",
    )
    missing = [name for name in required_names if name not in output]
    if missing:
        raise SystemExit("LL(*) AST dump is missing retained nodes: " + ", ".join(missing))


def check_vscode_shared_grammar_fixture(vj):
    fixture = "tests/grammar/vscodeVjCanonical.vj"
    run("VM VS Code shared grammar fixture", [vj, "run", fixture])
    run("AST VS Code grammar matrix fixture", [vj, "dump", "--ast", "tests/parser/fixtures/task042FormatterRoundtrip.vj"])


def check_circular_import_contract(vj):
    fixture = "tests/bugs/testCircularImportInvalid.vj"
    result = subprocess.run([vj, "run", fixture], cwd=ROOT, text=True, capture_output=True)
    output = result.stdout + "\n" + result.stderr
    if result.returncode == 0:
        raise SystemExit("VJ language contract check unexpectedly accepted a circular import")
    if "Circular dependency detected" not in output:
        raise SystemExit(
            "VJ language contract check lost the canonical circular-import diagnostic:\n"
            + output
        )
    print("Circular import VM rejection: Circular dependency detected")

    with tempfile.TemporaryDirectory(prefix="vj-circular-import-contract-") as temp_dir:
        output_path = str(Path(temp_dir) / "circular_import")
        result = subprocess.run(
            [vj, "build", fixture, "-o", output_path],
            cwd=ROOT,
            text=True,
            capture_output=True,
        )
        native_output = result.stdout + "\n" + result.stderr
        if result.returncode == 0:
            raise SystemExit("VJ language contract check unexpectedly built a circular import")
        if "Circular dependency detected" not in native_output:
            raise SystemExit(
                "VJ language contract check lost the native circular-import diagnostic:\n"
                + native_output
            )
    print("Circular import native rejection: Circular dependency detected")


def check_duplicate_import_binding_contract(vj):
    fixture = "tests/bugs/testDuplicateImportBindingInvalid.vj"
    result = subprocess.run([vj, "run", fixture], cwd=ROOT, text=True, capture_output=True)
    output = result.stdout + "\n" + result.stderr
    if result.returncode == 0:
        raise SystemExit("VJ language contract check unexpectedly accepted a duplicate import binding")
    if "Imported symbol already declared" not in output:
        raise SystemExit(
            "VJ language contract check lost the canonical duplicate-import diagnostic:\n"
            + output
        )
    print("Duplicate import binding rejection: Imported symbol already declared")


def check_reexport_contract(vj):
    fixture = "tests/bugs/testReexportContract.vj"
    run("VM re-export binding contract", [vj, "run", fixture])
    with tempfile.TemporaryDirectory(prefix="vj-reexport-contract-") as temp_dir:
        output_path = str(Path(temp_dir) / "reexport_contract")
        run("native re-export binding contract", [
            vj, "build", fixture, "-o", output_path, "--run",
        ])


def check_import_initialization_order_contract(vj):
    fixture = "tests/module/workstream2/testModuleGlobalInitOrderImport.vj"
    run("VM import initialization-order contract", [vj, "run", fixture])
    with tempfile.TemporaryDirectory(prefix="vj-import-init-order-contract-") as temp_dir:
        output_path = str(Path(temp_dir) / "import_init_order")
        run("native import initialization-order contract", [
            vj, "build", fixture, "-o", output_path, "--run",
        ])


def check_private_export_import_contract(vj):
    fixture = "tests/bugs/testPrivateImportInvalid.vj"
    result = subprocess.run([vj, "run", fixture], cwd=ROOT, text=True, capture_output=True)
    output = result.stdout + "\n" + result.stderr
    if result.returncode == 0:
        raise SystemExit("VJ language contract check unexpectedly imported a private symbol")
    if "does not export 'secretValue'" not in output:
        raise SystemExit(
            "VJ language contract check lost the canonical private-import diagnostic:\n"
            + output
        )
    print("Private import rejection: Module does not export 'secretValue'")

    with tempfile.TemporaryDirectory(prefix="vj-private-import-contract-") as temp_dir:
        output_path = str(Path(temp_dir) / "private_import")
        result = subprocess.run(
            [vj, "build", fixture, "-o", output_path],
            cwd=ROOT,
            text=True,
            capture_output=True,
        )
        native_output = result.stdout + "\n" + result.stderr
        if result.returncode == 0:
            raise SystemExit("VJ language contract check unexpectedly built a private import")
        if "does not export 'secretValue'" not in native_output:
            raise SystemExit(
                "VJ language contract check lost the native private-import diagnostic:\n"
                + native_output
            )
    print("Private import native rejection: Module does not export 'secretValue'")


def check_imported_operator_contract(vj):
    fixture = "tests/misc/testImportedOperatorOverloadContract.vj"
    run("VM imported operator contract", [vj, "run", fixture])
    with tempfile.TemporaryDirectory(prefix="vj-imported-operator-contract-") as temp_dir:
        output_path = str(Path(temp_dir) / "imported_operator")
        run("native imported operator contract", [
            vj, "build", fixture, "-o", output_path, "--run",
        ])


def main():
    vj = str(Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj")
    check_circular_import_contract(vj)
    check_duplicate_import_binding_contract(vj)
    check_reexport_contract(vj)
    check_import_initialization_order_contract(vj)
    check_private_export_import_contract(vj)
    check_imported_operator_contract(vj)
    run("incremental import/cache/watch closure", [
        sys.executable,
        "scripts/checks/stages/check_stage12_2_closure_audit.py",
    ])
    check_declaration_extension_contract(vj)
    check_metaprogramming_contract(vj)
    check_formatter_visualizer_contract(vj)
    check_vscode_shared_grammar_fixture(vj)
    run("VM run with import/literal coverage", [
        vj,
        "run",
        "tests/misc/testImportBindingContract.vj",
    ])

    with tempfile.TemporaryDirectory(prefix="vj-language-contract-") as temp_dir:
        output = str(Path(temp_dir) / "returning_mutable_closure")
        run("native build and run with closure/type coverage", [
            vj,
            "build",
            "tests/misc/testReturningMutableClosureContract.vj",
            "-o",
            output,
            "--run",
        ])

    print("VJ language contract product-path checks: passed")


if __name__ == "__main__":
    main()
