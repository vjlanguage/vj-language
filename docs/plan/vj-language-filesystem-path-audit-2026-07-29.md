# VJ File System and Path Foundation Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Owner task:** `VJLANG-LT-011.1`
**Status:** Inventory, lexical path implementation, the bounded VM/native
file/directory/permission/temporary and checked-error surface, and the
server/game/tool plus traversal/platform/negative VM/native parity matrix are
complete for the current `VJLANG-LT-011` scope. Filesystem-aware
`resolveWithin` and explicit file/directory handles remain deferred follow-up
owner work, not claimed by this audit.

## Current public VJ surface

The current public module is `stdlib/std/fs.vj`. It exports 33 functions:

| Area | Current functions | Current failure shape |
|---|---|---|
| Existence/type | `exists`, `isFile`, `isDir` | `false` |
| Whole-file I/O | `read`, `write`, `append` | empty string or `false` |
| Directory mutation/query | `mkdir`, `mkdirAll`, `listDir`, `delete` | empty array or `false` |
| Permissions | `permissions`, `setPermissions` | `-1` or `false` |
| Temporary resources | `tempPath`, `tempFile`, `tempDir` | empty string |
| Checked file operations | `readChecked`, `writeChecked`, `listDirChecked`, `mkdirAllChecked`, `deleteChecked` | throws `IOError` with an owned filesystem payload |
| Checked metadata/resources | `permissionsChecked`, `setPermissionsChecked`, `tempFileChecked`, `tempDirChecked` | throws `IOError` with an owned filesystem payload |
| Metadata | `fileSize`, `lastModified` | `-1` |
| Path-derived values | `absPath`, `cwd`, `scriptDir`, `scriptFile` | empty string or fallback path |
| Mutation | `copyFile`, `rename`, `chdir` | `false` |

These functions are VJ-facing wrappers over the registered `_fs_*` builtin
contracts in `src/semantic/fs_builtin_contracts.hpp`. The VM owner is
`src/vm/vm_stdlib_fs.cpp`; the native owner is the `vj_fs_*` implementation in
`src/runtime/vj_native_runtime.cpp`. The separate lexical public module is
`stdlib/std/path.vj`; filesystem resolution remains in `std.fs` and later
path-runtime tasks.

## Existing lower-level path capability

`stdlib/std/path.vj` now provides the bounded lexical path surface described
in `vj-language-path-semantics-2026-07-29.md`. `include/vj/path.hpp` and
`src/stdlib/path.cpp` provide a broader C/C++
path library, including:

- join, normalize, absolute, and relative paths;
- basename, dirname, extension, and stem operations;
- file metadata and file-type inspection;
- directory handles and directory entries;
- temporary files/directories;
- file copy, move, remove, and recursive directory helpers.

The low-level library has dedicated coverage in `tests/stdlib/test_path.cpp`,
while the lexical VJ module has VM/native coverage in
`tests/misc/testPathModule.vj`, `tests/misc/testFsResources.vj`,
`tests/misc/testFsCheckedErrors.vj`, and
`tests/misc/testFsTraversalPlatformNegative.vj`. Existing
`std.fs.absPath` is not a replacement for a path-value API: it resolves one
path and does not expose joining, normalization, relative paths, or components.

## Current evidence surfaces

- `tests/stdlib/test_path.cpp` covers the C path implementation directly.
- `examples/tests/testFs.vj` covers the older VJ filesystem surface.
- `tests/misc/testDbJsonParams.vj` and product fixtures exercise filesystem
  paths indirectly through standard-library products.
- `src/semantic/fs_builtin_contracts.hpp` covers 33 builtin entries, including
  the internal directory-listing entry used by the public `listDir` wrapper.
- VM and native implementations exist for the current wrapper set, but no
  complete VJ filesystem/path parity matrix exists yet.

## Confirmed gaps

The following are gaps, not implementation claims:

1. **Filesystem path API:** lexical `std.path` is present, but filesystem-aware
   `resolveWithin` and structured path containment checks remain unimplemented.
2. **Traversal policy:** `std.fs` accepts arbitrary path strings and does not
   define normalization, symlink, root-confinement, or `..` traversal rules.
3. **Error contract:** most operations collapse OS errors into `false`, `""`,
   `[]`, or `-1`; callers cannot distinguish missing paths, permission
   failures, invalid paths, and I/O failures through a structured VJ error.
4. **Resource API:** bounded temporary file/directory, temporary-location, and
   permission APIs now exist. Explicit directory/file handles, scoped resource
   objects, and checked error transport remain missing from `std.fs`. Their
   bounded contract is recorded in `vj-language-filesystem-api-contract-2026-07-29.md`.
5. **Platform contract:** Windows and POSIX behavior is implemented in
   different branches, but separator, drive/UNC, symlink, permission, and
   atomic rename behavior are not stated in one public contract.
6. **Parity/product coverage:** the VJ wrapper path/fs matrix now covers
   lexical path, resource, checked-error, traversal/platform/negative, and
   server/game/tool product fixtures through
   `scripts/checks/language/check_vj_fs_path_parity_vm_native.sh`. Deferred `resolveWithin`
   and explicit handles remain separate gaps.

## Ownership and implementation order

`VJLANG-LT-011.6` is complete for the current path/fs product and parity
matrix. Remaining deferred owners are filesystem-aware `resolveWithin` and
explicit handle APIs; do not add aliases or silently reinterpret paths.

The later 011 subtasks are intentionally not marked complete by this audit:

- 011.2 owns normalization, containment, and traversal rules;
- 011.3.2 owns the public read/write/directory/permission/temp API contract;
- 011.3.3 owns structured errors and ownership rules;
- 011.4 owns cleanup, explicit close, and platform differences;
- 011.5 owns VM/native implementation and diagnostics;
- 011.4 owns cleanup and platform differences;
- 011.5 owns VM/native implementation and diagnostics;
- 011.6 owns the full product and parity matrix.
