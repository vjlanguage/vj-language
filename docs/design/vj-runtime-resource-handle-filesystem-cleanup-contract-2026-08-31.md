# Native Filesystem Handle Shutdown Contract

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Source-backed native filesystem cleanup boundary. The
> behavior below is specific to runtime shutdown and the file-handle fixture.

`native_fs_register` installs the runtime cleanup hook before inserting a
`NativeFsHandleRecord` into the registry. `fs_handle_cleanup_impl` holds the
registry mutex while releasing and deleting each record, then clears the
registry. `native_fs_release_record` is idempotent and closes a file stream or
platform directory iterator at most once. The runtime cleanup owner invokes the
filesystem cleanup after task and socket cleanup.

After shutdown removes a token from the registry, filesystem `isOpen` and close
operations reject that token. The focused native fixture also checks that a
plain integer is rejected, the file path can be reopened, and the reopened file
can be explicitly closed and removed.

Owners:

- [Native filesystem registry and cleanup](../../src/runtime/vj_native_fs.cpp)
- [Native runtime cleanup order](../../src/runtime/vj_native_runtime.cpp)
- [Filesystem shutdown fixture](../../tests/runtime/test_native_runtime_strings.cpp)
- [Native runtime test target](../../build/tests/aggregate.zig)
