# Filesystem Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-09-28
Status: Synchronous path, metadata, directory, and UTF-8 read operations plus bounded asynchronous byte-file operations are implemented; asynchronous text reads and VJBlog media migration remain incomplete
Scope: Filesystem paths, metadata, directory creation, file operations, and async ownership for the replacement runtime

## Problem evidence

The current VJBlog/Express source closure imports filesystem operations for
entry-directory discovery, configuration roots, upload writes and deletes,
static responses, and template loading. The existing `std.fs` surface mixes
these needs with open handles, permission editing, temporary paths, checked
and unchecked duplicate variants, and legacy runtime-specific failure
conventions. Import names alone do not define the replacement API.

The replacement must distinguish a path used as a name from a path resolved
against the filesystem. An absolute path that does not exist is still useful
for configuration, while canonicalization requires an existing path and
resolves symbolic links. Collapsing those operations into one `absolutePath`
function would preserve ambiguity rather than define the contract.

## Design principles

1. **Use explicit path bases.** Relative operating-system paths are relative to
   the process working directory. Applications that need a source-relative
   data directory use the entry module's directory explicitly. The runtime
   does not silently change the process working directory.
2. **Separate lexical resolution from filesystem canonicalization.** A lexical
   resolver makes a path absolute without requiring the target to exist or
   following symbolic links. Canonicalization is a separate operation and
   reports missing paths and other I/O failures.
3. **Keep metadata queries separate from reads and writes.** File type, length,
   and modification time come from one metadata operation internally where
   possible. Public calls may expose the fields needed by workloads without
   repeatedly reopening or rereading file contents.
4. **Do not block the async owner on ordinary file contents.** Metadata and
   path operations needed during short startup/configuration steps may be
   synchronous. Reads and writes used from request handlers return VJ tasks
   and execute on a bounded blocking-I/O owner. A single whole-file operation
   should be batched into one blocking dispatch where practical.
5. **Preserve failures.** Invalid paths, permission failures, missing files,
   encoding failures, and I/O errors must not silently become empty text or a
   successful-looking value. Awaiting an asynchronous filesystem operation
   propagates the host failure. Boolean convenience queries may report false
   for a missing path, but must distinguish other I/O errors through a
   separate error-returning API before they are used for correctness-sensitive
   decisions.
6. **Keep path strings honest.** VJ strings are UTF-8. A filesystem result
   that cannot be represented as UTF-8 is an explicit conversion error; it is
   never silently lossy-converted. Embedded NUL is rejected at the host
   boundary.

## Mature implementation evidence

Rust separates `std::fs::metadata`, `canonicalize`, and path manipulation.
Metadata follows symbolic links, while `symlink_metadata` inspects the link
itself. `canonicalize` resolves links and requires the target to exist; lexical
absolute-path construction is a different operation. VJ should preserve these
semantic distinctions rather than present them as one convenience call.
Sources: [Rust `std::fs`](https://doc.rust-lang.org/std/fs/),
[Rust `Metadata`](https://doc.rust-lang.org/std/fs/struct.Metadata.html),
[Rust `Path`](https://doc.rust-lang.org/std/path/struct.Path.html).

Most operating systems do not expose ordinary file IO as natively asynchronous
operations. Tokio runs its filesystem helpers through a blocking thread pool
and recommends batching work into fewer blocking dispatches. VJ should keep
the single-owner interpreter responsive while avoiding a per-small-read
blocking dispatch design. This is a scheduling boundary, not a claim that
disk IO itself becomes nonblocking. Sources: [Tokio filesystem module](https://docs.rs/tokio/latest/tokio/fs/),
[Tokio filesystem implementation](https://docs.rs/tokio/latest/src/tokio/fs/mod.rs.html).

## Candidate source API

The source API includes these synchronous path and metadata operations:

```vj
import fs from "std.fs"

let entryRoot = fs.entryDirectory()
let configuredRoot = fs.absolutePath("data")
let metadata = fs.metadata(configuredRoot)
```

The concrete API must define whether write
creates parent directories, replacement/truncation behavior, directory
enumeration ordering, and whether symlinks are followed for each operation.
It must not add both checked and unchecked spellings of each operation.

Implemented path and metadata operations are `entryDirectory`,
`currentDirectory`, `absolutePath`, `canonicalize`, `exists`, `metadata`,
`isFile`, `isDirectory`, and one-level `createDirectory`. The package resolver
supplies its canonical entry source path as host context; the host does not
independently inspect the entry path.
Relative `absolutePath` inputs use the captured working directory and do not
resolve symlinks. `canonicalize` requires an existing target and follows
symlinks. `metadata` follows symlinks and returns one typed `FileMetadata`
value containing file/directory flags, byte length, and an optional Unix
modification timestamp. Missing metadata and other metadata errors propagate
as host failures. `exists` and kind checks return false for missing entries
and propagate other metadata errors.

`readText` reads one complete UTF-8 file synchronously and propagates IO or
UTF-8 errors. The async standard-library API provides bounded worker-backed
existence, file/directory checks, directory creation, byte writes, private
atomic replacement, create-new writes, removal, commit, and scoped advisory
locks. It does not provide async text reads or a text-write wrapper. The worker
service bounds queued input at 128 MiB per filesystem scope; this is an
admission budget, not a single-file size guarantee.

## Ownership and failure model

- The CLI supplies the canonical entry source path to the process host. The
  host derives and exposes its parent as the entry directory. This does not
  depend on the VJ executable path or the current working directory.
- The process working directory is captured as process state. Changing it
  later, if ever supported, must be explicit and serialized because it affects
  every relative path in the process.
- The host runtime owns filesystem workers and their bounded command/event
  queues. VJ tasks own only their completion state; OS file handles remain in
  the host until an operation completes or an explicit future handle API is
  designed.
- Whole-file text reads validate UTF-8 before returning. Async file APIs use
  the `Bytes` type for binary data.
- `createDirectory` is idempotent for an already existing directory; it does
  not create parent directories and returns false for other creation failures.
- Async `writeBytes` creates or truncates; private replacement atomically
  replaces with owner-only permissions. Neither silently creates missing
  parent directories.
- Delete removes a file or an empty directory and never recursively deletes a
  directory tree. Recursive deletion, if needed, is a separately named,
  explicitly dangerous capability.

## Alternatives rejected for this boundary

- **Copy the old `std.fs` module and implement each `_fs_*` call.** This would
  preserve duplicate checked/unchecked variants, integer handle IDs,
  sentinel-based errors, and old wrapper contracts instead of defining the new
  ownership boundary.
- **Expose every `std::fs` operation at once.** The active workload does not
  demonstrate a need for every low-level handle, permission, and temporary
  directory operation. Start from the reachable application requirements and
  add operations only with a source owner and an acceptance case.
- **Run synchronous file reads inside request callbacks.** This would block the
  interpreter owner and interfere with unrelated requests. Tokio's
  implementation confirms that portable ordinary-file IO needs a blocking
  execution owner; VJ must make that scheduling explicit.
- **Treat `canonicalize` as path normalization.** It fails for not-yet-created
  configuration paths and resolves symlinks, which changes the meaning of a
  path. Keep lexical resolution and filesystem canonicalization separate.

## Implementation and acceptance gates

1. **Implemented:** configure the process host from the canonical entry path
   already resolved by the package resolver; distinguish the entry source
   directory from the process working directory.
2. **Implemented:** add ordinary VJ path and metadata APIs, including
   symlink-following metadata and explicit lexical absolute paths.
3. Trace the exact file operations required by the new VJBlog handler and
   startup graph after the Express composition is replaced. Do not implement
   APIs used only by retired Express paths as a reason to keep Express alive.
4. **Partially implemented:** one-level directory creation and typed async
   byte operations run on the bounded shared host-service workers. Async text
   reads, a text-write wrapper, and complete media migration remain open.
5. Add ordinary `vj run` tests for relative and absolute paths, non-UTF-8 and
   NUL rejection, missing and permission-denied paths, directory/file
   distinction, text encoding, write truncation, delete behavior, and async
   completion while another HTTP request remains serviceable.
6. Run the migrated VJBlog startup and media workflows against temporary
   directories. Verify file contents, metadata, response behavior, and failure
   responses before removing the old filesystem owner.
7. Re-run the same VJBlog/Node application benchmark after the filesystem path
   is in the measured application. Until then, startup and runtime performance
   remain `Unknown`.

## Unresolved decisions

- Whether the public filesystem API should be fully capability-rooted or grant
  ambient process filesystem access. The current source workload assumes
  ambient paths; a capability-rooted model requires an explicit product
  security boundary and migration of path construction.
- Whether file reads and writes should initially support only UTF-8 text or
  require a byte-buffer value type before implementing uploads.
- Whether cancellation should stop queued work, interrupt active OS work when
  possible, or only suppress completion delivery. Cancellation must be
  specified before accepting the async service as complete.
- The exact error value type. A typed IO error/result model is preferable to
  sentinel values, but depends on the replacement language's accepted error
  algebra and catch behavior.
