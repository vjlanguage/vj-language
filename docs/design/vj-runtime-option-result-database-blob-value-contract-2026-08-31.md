# Database blob Option contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

`std.db.getBlobResult(result, col)` is the canonical database blob getter for
the Runtime Superset Option contract. It returns `Option<any>` whose `Some`
payload is the first-class `std.bytes` value, not a string or an unowned driver
pointer.

## Semantics

- A valid non-NULL blob returns `Option::Some(bytes)` with every byte and its
  length preserved.
- A valid empty blob returns `Option::Some(bytes)` with length zero. It is not
  conflated with SQL NULL.
- SQL NULL, an invalid result handle, an invalid column, or an allocation
  failure returns `Option::None`.
- The VM constructs a GC-owned `VjBytes` after copying the driver-owned blob.
- Native code copies the driver-owned blob into the existing native bytes
  handle table, then releases the driver allocation before returning the
  handle. The established native bytes handle ABI is preserved through the
  `any` and Option payloads.

## Ownership and parity evidence

The SQLite driver returns a copied blob allocated by `vj_heap_alloc`; the
checked getter releases it with `vj_heap_free` after constructing the VM or
native bytes value. `tests/misc/testDbBlobValueOption.vj` covers non-empty,
empty, NULL, invalid-column, and invalid-result cases and is run in both VM
bytecode and LLVM native modes.

The public boundary is intentionally limited to the in-tree SQLite driver.
PostgreSQL and MySQL remain ecosystem Driver SPI implementations.
