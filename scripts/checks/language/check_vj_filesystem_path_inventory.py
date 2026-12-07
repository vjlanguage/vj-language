#!/usr/bin/env python3
"""Check that the LT-011 filesystem inventory matches the current source surface."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
AUDIT = ROOT / "docs/plan/vj-language-filesystem-path-audit-2026-07-29.md"
FS_MODULE = ROOT / "engine/vj/cpp/std/fs.vj"
CONTRACT = ROOT / "src/semantic/fs_builtin_contracts.hpp"

EXPECTED_PUBLIC = {
    "exists", "read", "write", "append", "delete", "listDir", "mkdir",
    "mkdirAll", "permissions", "setPermissions", "tempFile", "tempDir", "tempPath",
    "readChecked", "writeChecked", "listDirChecked", "mkdirAllChecked", "deleteChecked",
    "permissionsChecked", "setPermissionsChecked", "tempFileChecked", "tempDirChecked",
    "fileSize", "lastModified", "absPath", "isFile", "isDir", "copyFile",
    "rename", "cwd", "chdir", "scriptDir", "scriptFile",
}

EXPECTED_BUILTINS = {
    "_fs_read_file", "_fs_read_dir", "_fs_write_file", "_fs_append_file",
    "_fs_exists", "_fs_mkdir", "_fs_remove", "_fs_is_file", "_fs_is_dir",
    "_fs_mkdir_all", "_fs_permissions", "_fs_set_permissions", "_fs_temp_file",
    "_fs_temp_dir", "_fs_temp_path",
    "_fs_read_checked", "_fs_write_checked", "_fs_list_dir_checked", "_fs_mkdir_all_checked",
    "_fs_delete_checked", "_fs_permissions_checked", "_fs_set_permissions_checked",
    "_fs_temp_file_checked", "_fs_temp_dir_checked",
    "_fs_file_size", "_fs_last_modified", "_fs_copy_file", "_fs_rename",
    "_fs_absolute_path", "_fs_script_dir", "_fs_script_file", "_fs_cwd",
    "_fs_chdir",
}


def main() -> int:
    failures = []
    audit = AUDIT.read_text(encoding="utf-8")
    public = set(re.findall(r"^export func ([A-Za-z][A-Za-z0-9_]*)\s*\(", FS_MODULE.read_text(encoding="utf-8"), re.MULTILINE))
    builtins = set(re.findall(r'X\("(_fs_[a-z_]+)"', CONTRACT.read_text(encoding="utf-8")))

    if public != EXPECTED_PUBLIC:
        failures.append(f"public std.fs mismatch: expected {sorted(EXPECTED_PUBLIC)}, got {sorted(public)}")
    if builtins != EXPECTED_BUILTINS:
        failures.append(f"filesystem builtin mismatch: expected {sorted(EXPECTED_BUILTINS)}, got {sorted(builtins)}")
    if "33 functions" not in audit:
        failures.append("audit does not record the current 33-function public surface")
    if "VJLANG-LT-011.6" not in audit:
        failures.append("audit does not identify LT-011.6 as the next owner task")
    for relative in (
        "include/vj/path.hpp",
        "src/stdlib/path.cpp",
        "src/vm/vm_stdlib_fs.cpp",
        "src/runtime/vj_native_runtime.cpp",
        "tests/stdlib/test_path.cpp",
    ):
        if not (ROOT / relative).is_file():
            failures.append(f"missing inventory evidence: {relative}")

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1
    print("VJ filesystem/path inventory: 33 public fs functions and 33 builtin entries verified")
    print("VJ filesystem/path inventory: low-level path, VM, native, and C++ test owners recorded")
    print("VJ filesystem/path inventory: product and parity matrix recorded under LT-011.6")
    return 0


if __name__ == "__main__":
    sys.exit(main())
