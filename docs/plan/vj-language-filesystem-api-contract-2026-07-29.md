# VJ File, Directory, Permission, and Temporary Resource API Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-LT-011.3.2`  
**Status:** Contract defined; the convenience surface is implemented, the
bounded checked surface is owned by `VJLANG-LT-011.5.5`, and the current
product/parity matrix is owned by `VJLANG-LT-011.6`.

## Design boundary

This contract defines the smallest useful filesystem foundation for server,
game, and tool products. It does not turn path strings into a security
boundary. Lexical operations belong to `std.path`; filesystem-aware
containment belongs to `resolveWithin` and follows the contract in
`vj-language-path-semantics-2026-07-29.md`.

The first public layer keeps ordinary code simple. It uses VJ strings,
booleans, integers, and string arrays. It does not expose POSIX structs,
native file descriptors, C `FILE*` values, or platform-specific handles.
Explicit resource objects remain separate follow-up work in
`VJLANG-LT-011.4`; checked wrappers use the structured error contract from
`VJLANG-LT-011.3.3`.

## Public API surface

The existing convenience operations remain valid and receive the semantics
below. New names are specified in camelCase so VJ-facing APIs do not inherit
the historical C naming style.

| Domain | API | Result | Contract |
|---|---|---|---|
| file | `read(path)` | `string` | Returns the exact file bytes represented by a VJ string; an empty file returns `""`. It does not perform implicit UTF-8 validation or newline conversion. |
| file | `write(path, content)` | `bool` | Opens or creates the target and replaces its contents; success means all content bytes were written and the file was closed successfully. |
| file | `append(path, content)` | `bool` | Appends all content bytes at the end of the file and closes it before reporting success. |
| file | `copyFile(source, target)` | `bool` | Copies regular-file contents; it does not recursively copy directories and does not follow a source path that resolves to a directory. |
| file | `rename(source, target)` | `bool` | Performs one filesystem rename operation; it does not silently copy-and-delete across filesystems. |
| directory | `listDir(path)` | `[string]` | Returns immediate entry names only, excludes `.` and `..`, never returns absolute paths, and uses deterministic lexicographic ordering. |
| directory | `mkdir(path)` | `bool` | Creates one directory and succeeds if the directory is created. Existing-directory success is not assumed by this single-level operation. |
| directory | `mkdirAll(path)` | `bool` | Creates missing parent directories and succeeds when the complete directory exists as a directory. |
| directory | `delete(path)` | `bool` | Removes one file or an empty directory; it never recursively deletes a non-empty directory. Recursive deletion is a separate explicitly named API. |
| metadata | `fileSize(path)` | `int` | Returns the non-negative byte size of a regular file; non-regular objects and failures use the existing failure result until structured errors are added. |
| metadata | `lastModified(path)` | `int` | Returns Unix seconds for the last modification time; it does not expose platform-native timestamp units. |
| metadata | `exists(path)` | `bool` | Follows the final symlink for existence; broken symlinks return `false`. |
| metadata | `isFile(path)` | `bool` | Follows the final symlink and reports only regular files. |
| metadata | `isDir(path)` | `bool` | Follows the final symlink and reports only directories. |
| permission | `permissions(path)` | `int` | Returns portable low permission bits as an integer mask: read/write/execute for owner, group, and other. Unsupported bits are not exposed. |
| permission | `setPermissions(path, mode)` | `bool` | Applies only the portable low permission mask. Invalid bits are rejected; Windows may report `false` when the requested mode cannot be represented. |
| temporary | `tempFile(prefix, suffix)` | `string` | Creates a new unique file atomically in the platform temporary directory and returns its path. The file remains caller-owned and is not automatically deleted. |
| temporary | `tempDir(prefix)` | `string` | Creates a new unique directory atomically in the platform temporary directory and returns its path. The directory remains caller-owned. |
| temporary | `tempPath()` | `string` | Returns the platform temporary directory as a location only; it does not create a resource or guarantee private ownership. |

`absPath`, `cwd`, `scriptDir`, `scriptFile`, and `chdir` remain existing
process/path conveniences. They are not replacements for `resolveWithin`, and
`absPath` must not claim to resolve symlinks or prove containment.

## Input and mutation rules

- Every filesystem API rejects embedded NUL characters and paths that exceed
  the platform-supported path limit.
- `read`, `write`, `append`, `copyFile`, `rename`, and directory operations
  operate on the path supplied by the caller; they do not invoke a shell or
  interpret shell metacharacters.
- `write` and `append` must not report success before closing the file. A
  partial write is failure.
- `rename` is not promised to be atomic across devices. Cross-device failure
  remains failure; no copy/delete fallback is permitted.
- `delete` is non-recursive by default. Recursive behavior, if added later,
  must have an explicit name and separate traversal/symlink contract.
- `listDir` does not follow directory-entry symlinks merely to enumerate
  names. Type queries apply the final-symlink rules in the table above.
- Temporary creation uses exclusive creation and unpredictable names. A
  caller must use `delete` or a later scoped-resource API for cleanup.

## Permission portability

The public `mode` integer is a portable permission mask, not a native `mode_t`
or Windows attribute word. The bit layout is fixed by the API implementation
contract:

| Bit | Meaning |
|---:|---|
| `0x100` | owner read |
| `0x080` | owner write |
| `0x040` | owner execute |
| `0x020` | group read |
| `0x010` | group write |
| `0x008` | group execute |
| `0x004` | other read |
| `0x002` | other write |
| `0x001` | other execute |

On POSIX, these bits map to the corresponding permission bits. On Windows,
the implementation may reject a request that cannot be represented rather
than silently claiming POSIX-equivalent enforcement. This distinction must
remain observable through the later structured error API.

## Failure and ownership boundary

The convenience layer keeps the current result shapes (`false`, `""`, empty
array, or `-1`) until `VJLANG-LT-011.3.3` defines structured errors. It must
not manufacture a fallback path, convert a permission failure into success,
or silently retry a mutation using a different operation.

Returned temporary paths are borrowed values describing caller-owned external
resources. No hidden global cleanup, process-exit deletion, or garbage
collector finalizer is part of this contract. Explicit resource handles and
scope cleanup are owned by `VJLANG-LT-011.4`.

The `*Checked` wrappers are the explicit structured-error surface. They do not
return a sentinel on failure: they throw one `IOError` carrying the owned
filesystem record defined by
`vj-language-filesystem-error-ownership-contract-2026-07-29.md`.

## Deferred items

The following are intentionally not part of this acceptance step:

- `resolveWithin`, canonical real paths, symlink-safe extraction, and sandbox
  containment;
- recursive deletion and directory walking callbacks;
- open file handles, streaming readers/writers, locks, and descriptors;
- atomic write/replace helpers and fsync durability guarantees;
- watch APIs, permissions beyond the portable mask, ACLs, and extended
  attributes;
- additional checked wrappers for operations outside the bounded 011.5.5
  surface, and full platform-specific parity diagnostics.

These omissions are bounded follow-up tasks, not implicit implementation
claims.
