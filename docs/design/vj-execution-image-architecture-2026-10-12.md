# VJ Execution Image Architecture

## Decision

The ordinary product path will load one immutable execution image. A checked
source package is an input to image construction; it is not the runtime object
used by `vj run` after publication.

The image owns all process-independent execution facts needed by the typed-slot
interpreter and the native promotion tiers:

- canonical checked program identity and producer ABI;
- function and frame layouts;
- operation plans and native instruction classifications;
- direct, indirect, and closure call-site indexes;
- root-liveness and tier compatibility certificates;
- package entry and initialization metadata.

The image contains no process-local pointers, file descriptors, database
handles, scheduler objects, host capabilities, thread identities, or mutable
execution state. Those are bound by a separate runtime instance after image
authentication.

## Startup Contract

`vj run app.vj` has two explicit modes:

1. **Source-cold mode** checks and publishes the package, constructs the
   execution image, and then starts a runtime instance.
2. **Published-image mode** authenticates and restores the image, binds
   process-local capabilities, and starts the runtime instance without running
   semantic admission or the source `CheckedComponentProgram::freeze` owner.
   Restoration has its own `CheckedComponentProgram::restore` boundary and is
   being reduced to direct image hydration.

The normal artifact path must never rebuild operation plans, frame metadata,
native instruction classes, or call-site indexes. If the image is incompatible,
corrupt, or missing a required certificate, startup fails closed and reports a
package diagnostic; it must not silently fall back to the old reconstruction
path.

## Ownership and Invariants

- The image is immutable and shareable between runtime instances.
- A runtime instance owns scheduler state, heap state, host resources,
  cancellation state, and shutdown state.
- Every image reference is authenticated by producer ABI, runtime ABI, format
  version, content digest, and package identity.
- All five execution tiers consume the same image and value model. A promoted
  artifact may replace code, but never changes semantic layouts, ownership,
  host-effect contracts, or fallback rules.
- Host resources are validated at the binding boundary. A valid image does not
  imply that a process has the capability to use every host nominal.
- Tier publication is atomic. A failed optional tier leaves the interpreter
  and the last valid tier usable.
- Cancellation and shutdown retire runtime-owned work before image references
  are released.

## Migration Order

1. Define a versioned image section and a pointer-free wire representation.
2. Publish image metadata during the existing checked build and validate it
   against the checked source tables.
3. Restore the image into an immutable runtime metadata owner and add semantic
   and lifecycle tests for the restored owner.
4. Route ordinary artifact startup through the restored owner and remove the
   artifact-to-`CheckedComponentProgram::freeze` reconstruction call.
5. Remove the old reconstruction codec and compatibility selectors after the
   Express-shaped HTTP and VJ Blog product paths pass their correctness gates.
6. Only then measure Node.js source-cold, artifact, promoted, and steady-state
   comparisons.

## Acceptance Evidence

The migration is accepted only when all of the following are demonstrated:

- a restored image produces byte-for-byte equivalent validated responses;
- invalid image identity, ABI, digest, and capability cases fail closed;
- GC roots, cancellation, host effects, and shutdown remain correct;
- ordinary product startup contains no `CheckedComponentProgram::freeze` call;
- the five tiers share the restored image and their fallback boundaries;
- representative HTTP and VJ Blog workloads pass before any Node.js ratio is
  published.

The current VJCP v5 artifact is an intermediate checked-program transport. It
does not satisfy this architecture because it still requires runtime freeze
reconstruction.

The current v9 implementation has removed the product-level artifact-to-freeze
call and routes artifact startup through `restore`. Internally, `restore`
still shares the component owner construction body with source publication,
using image metadata branches for blocks, operations, native instructions, and
call sites. This is an explicit migration seam, not the final architecture:
the next split must make image hydration an independent owner builder with no
dependency on source-oriented construction code.

The image owner no longer depends on the legacy frame-baseline type-word input.
Frame ranges and binding metadata are authenticated from the execution image
itself; frame ranges are carried once in the execution image and the obsolete
artifact frame-baseline section is no longer emitted.

The source and image entry contracts now instantiate separate compile-time
builder specializations. This removes runtime mode dispatch and makes any
remaining shared code explicit migration machinery rather than a runtime
selector. The shared body is still scheduled for extraction into independent
owner builders.
