# VJ Path Normalization and Traversal Semantics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Owner task:** `VJLANG-LT-011.2`
**Status:** Lexical `std.path` and filesystem-aware `resolveWithin` /
`resolveSymlinks` are implemented through the VM and native lowering paths.
Evidence: `scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh` (VM + native).

## Two different operations

VJ separates lexical path manipulation from filesystem-safe resolution:

1. `normalize(path)` transforms a path string without touching the filesystem.
2. `resolveWithin(root, child)` resolves a user-controlled child under a
   designated root and enforces containment using filesystem-aware checks.

`normalize` is not a security boundary. A normalized string can still name a
symlink that leaves the root, and callers must use `resolveWithin` for sandbox,
upload, cache, and package extraction paths.

## Implemented lexical surface

`std.path` currently exposes `normalize`, `join`, `relative`, `dirname`,
`basename`, `extension`, `stem`, `withExtension`, `isAbsolute`, `isRelative`,
`hasExtension`, `equals`, and component-aware `startsWith`. The implementation
and stateless `validate` diagnostic are owned by `src/stdlib/path_lexical.cpp`
and the VM/native path owners; the historical broad C filesystem
library remains separately owned by `src/stdlib/path.cpp` and is not linked
into the compiler core under the same symbol names.

## Lexical normalization

The normalization rules are:

- an empty path becomes `.`;
- repeated separators and `.` components are removed;
- on POSIX, `/` is the separator and the leading `/` root is preserved;
- on Windows, `/` and `\\` are accepted as separators and the native output
  separator is used;
- `..` removes the preceding normal component when one exists;
- `..` at an absolute root is discarded rather than escaping the root;
- leading `..` components remain in a relative path;
- normalization never follows symlinks, checks existence, or changes the
  process working directory;
- embedded NUL characters and output exceeding the path limit are rejected;
- the operation is deterministic for the same input and platform.

Examples:

| Input | POSIX normalized result |
|---|---|
| `""` | `.` |
| `"./a//b/../c"` | `a/c` |
| `"../../a"` | `../../a` |
| `"/a/../../b"` | `/b` |
| `"a/./b/"` | `a/b` |

Normalization is lexical, so `link/../file` is reduced without inspecting
whether `link` is a symlink.

## Joining and absolute paths

- `join(base, child)` treats an absolute `child` as a new root; it does not
  silently force an absolute child under `base`.
- A caller that requires containment must call `resolveWithin`, not `join`.
- `absolute(path)` makes a lexical absolute path from the current working
  directory and then normalizes it; it does not require the final path to
  exist.
- `realPath(path)` is a separate filesystem operation that resolves existing
  symlinks and fails when the path cannot be resolved.

This distinction prevents an existence-dependent `absPath` fallback from being
mistaken for a canonical security path.

## Root-constrained resolution

`resolveWithin(root, child)` follows these rules:

1. `root` is converted to an absolute canonical directory before resolution.
2. `child` must be relative; absolute, drive-qualified, and UNC children are
   rejected.
3. The child is lexically normalized and must not contain a leading `..` after
   normalization.
4. Existing path components are checked with symlink-aware filesystem
   resolution; a symlink may not escape the canonical root.
5. For a missing final component, the existing parent is resolved and must
   remain under the root; the missing suffix is appended lexically.
6. Containment is component-aware. `/srv/app2` is not inside `/srv/app`.
7. Permission failures, invalid paths, symlink escapes, and missing roots are
   distinct errors; none is converted into a successful fallback path.

The resolver must use filesystem-aware operations for symlink checks. A string
prefix comparison or `normalize(join(root, child))` alone is insufficient.

## Platform rules

- POSIX roots are `/`; containment comparisons are case-sensitive unless the
  host filesystem itself applies a different case rule through its canonical
  resolution.
- Windows drive roots and UNC roots are distinct roots; a child on another
  drive/share cannot be inside the selected root.
- Windows containment comparisons use the canonical native comparison rules,
  including case folding where required by the filesystem API.
- Separator conversion happens at the path boundary; VJ source literals keep
  their original text.

## Current implementation gap

The existing low-level `vj_path_normalize` covers basic lexical cases, but the
public VJ surface has no `std.path` module, no `resolveWithin` operation, and
the current native `absPath` behavior can fall back to the input when a path
does not exist. These are implementation gaps tracked by the next 011 tasks;
this contract does not mark them as already fixed.
