# Native resource ownership in checked C++ values

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Boundary and invariants

A source-visible nominal record is an ABI carrier, not authority. Its integer
fields cannot construct a signing or verification capability. Only trusted host
construction can attach a typed NativeResource to the record's backing storage.
Resources must not retain VJ handles; they are opaque GC leaves with deterministic
native destructors. NativeResource kind zero is invalid.

ValueStore validates the carrier's arena, live handle generation, heap kind and
attached resource kind on lookup. Source-created records of identical layout and
fields have no attached resource and fail capability lookup. The compiler's
existing canonical nominal checks remain required at the host boundary.

Aggregate header copies share immutable backing storage and the attached native
resource. Carrier field mutation is rejected. Collection releases the shared
backing; the final native owner invokes the resource destructor. Resource subclasses
own secret bytes and wipe them on destruction. Native resources do not create a
second token registry or retain permanently rooted source carriers.

## Failure and migration behavior

Construction validates fields and layout through the existing record owner before
publishing the capability. Failed construction releases the passed native owner.
No source token grants a capability. Host operations will validate canonical key
result layouts and consume the attached SigningKey or VerificationKey resource.
Existing non-capability record construction and mutation retain their semantics.

The generic resource storage is implemented in C++; key subclasses and crypto
operation dispatch remain pending. Verification tests exercise source-shaped
forgeries, wrong resource kinds, foreign owners, immutable carriers, header copies,
collection of the original while a copy remains live, and final reclamation.
This is a correctness boundary, not a performance result. All complete-app metrics
remain Unknown. Rust source and Cargo are outside the implementation scope.
