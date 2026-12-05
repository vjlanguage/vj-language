# Filesystem Runtime Boundary

<!-- VJ-DOC-SCOPE: current source-backed filesystem API and qualification boundary; source-reviewed 2026-12-05 -->

Date: 2026-09-28
Scope: Filesystem path and content operations in the C++ component runtime

## Current API

`engine/stdlib/std/fs.vj` and `src/module/intrinsic_module_provider.hpp` define the synchronous `std.fs` surface: entry and working directories, lexical absolute paths, canonicalization, existence and kind checks, metadata, one-level directory creation, byte writes, exclusive byte creation, file removal, and UTF-8 text reads. `FileMetadata` is declared in `engine/stdlib/std/fsTypes.vj`.

Relative paths use the process working directory captured by the host. `entryDirectory()` is derived from the entry source path. `absolutePath()` normalizes lexically without requiring the target to exist; `canonicalize()` follows links and requires an existing target. Metadata and kind probes follow links. Missing paths return false for existence and kind queries; metadata and text-read failures propagate as host failures. Paths that are empty or contain NUL are rejected.

`createDirectory` creates one level, succeeds for an existing directory, and returns false when the existing entry is not a directory. `writeBytes` creates or truncates; `writeBytesNew` uses exclusive creation. `removeFile` removes regular files and symlink entries, including directory symlinks, but not directories themselves. `readText` reads the complete file and rejects invalid UTF-8.

The async `std.fs` API provides existence and kind probes, one-level directory creation, byte writes, owner-only atomic replacement, exclusive byte creation, file removal, scope-owned commit, and advisory locks. It has no async text read/write or directory enumeration API. Awaited host errors fail the Task; boolean results are operation outcomes rather than typed I/O errors.

## Runtime ownership

`FilesystemHost` captures the working directory and derives the entry directory from the canonical entry source path (`engine/cpp/include/vj/filesystem_host.hpp`). Component execution lazily creates the filesystem worker service with two workers, a 256-job operation capacity, and a 128 MiB queued-input budget (`engine/cpp/include/vj/component_host_executor.hpp`, `engine/cpp/include/vj/component_filesystem_service.hpp`). The byte budget covers path, payload, and captured working-directory bytes; it is not a per-file limit.

The service detaches native inputs and results from VJ-managed values. Cancellation retires queued work and tracks scope-owned provisional files; `commitFileAsync` removes a newly created file from that rollback ownership. A completed filesystem operation does not expose an OS file handle to VJ.

## Evidence and remaining scope

`tests/doctest/engine/native_filesystem_test.cpp` covers missing paths, NUL rejection, lexical paths, symlink-following queries and canonicalization, metadata, writes, and removal. Focused runtime fixtures cover lexical path behavior, invalid UTF-8 reads, one-level directory creation, and removal of file and symlink entries. `tests/doctest/engine/component_host_services_test.cpp` covers queue admission, cancellation, provisional-file cleanup, commit, scope replacement, and active I/O. These tests qualify the named operations and service transitions only.

The service has no async text read/write or directory enumeration operation. VJBlog media-workflow migration and workload qualification are separate product work; this record does not claim them complete. The API is ambient-path based and does not provide capability-rooted access or a typed I/O result algebra.
