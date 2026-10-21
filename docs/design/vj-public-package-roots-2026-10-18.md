# Checked public execution roots

Status: preimplementation decision; acceptance pending. This is a prerequisite
of independent package construction, not closure of the shared ownership gate.

## Evidence and comparison

The ordinary manifest-provider acquisition in
`../plan/evidence/public-package-roots-20261017T205354Z/red-v2/` builds a provider
which imports two public modules but calls only one. Fourteen support commands
pass; the consumer of the uncalled second module fails before initialization:
its callable is absent from the authenticated package export index.
The producer only collects entry-reachable instances unless a process-global
`VJ_PACKAGE_ALL_FUNCTIONS` variable changes its inventory.

Rust separates stable non-generic items and specialized instances during
[monomorphization collection](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html).
LLVM ORC separates the advertised symbol interface and initializer from later
[materialization](https://llvm.org/docs/ORCv2.html). VJ will derive public concrete
execution roots from checked exports before body materialization, rather than
use entry reachability to define a package's public executable surface.

## Boundaries and invariants

- The checked semantic export surface is authoritative, including local named
  exports and reexports. Flags, spellings across unrelated owners and package
  discovery's partial export index are not substitutes.
- Resolve public bindings to their exact admitted declaration owner and lexical
  overload set. Public retained methods of exported nominal types use their
  checked enclosing declaration and visibility. Never create a local instance
  for an authenticated external reexport.
- Preserve entry and all global initializer roots. Private helpers and lambdas
  follow checked references from the selected roots. Unused private functions
  need not acquire executable bodies.
- Unsubstituted generic/erased signatures remain checked templates. They do not
  become fabricated concrete execution instances. Existing use-driven concrete
  generic collection remains shared; full portable template/instance storage
  authority is still pending the package construction design.
- Root selection is a private synchronous compilation transaction. All pointers
  borrow the already pinned checked graph. The immutable instance owner retains
  lowering inputs before deferred jobs run. Failure publishes no new runtime.
- Body materialization, native/JIT/trace/AOT promotion, GC and fallback continue
  through the same checked source owner. No alternate evaluator is introduced.

## Migration and failure limits

Replace the instance collector's process-global all-functions switch with an
explicit checked-root span used by ordinary source compilation. The old variable
also controls stdlib bootstrap admission in other owners. Those consumers must be
retired with replacement standard-package admission; they are not claimed removed
by this root-selection step. They must no longer change function inventory.

Do not repair shared composition by weakening duplicate checks or prebuilding C.
Application-wide package hashing, traversal-order semantic IDs, mixed storage,
logical global references and portable generic construction remain open.

## Acceptance

First retain the real failing uncalled-public-subpath acquisition. Then require its
source/program/AOT consumer controls to pass without a function-root environment
selector. Verify direct/named/reexported public functions, public overloads,
public methods, private reachability, generic/erased nonmaterialization and checked
errors before effects. Re-run Fast/Safe product and representative package gates.
The original shared-source diamond remains mandatory and may still fail at its
independent ownership boundary; preserve that failure. Performance change is
unknown and no new Node comparison is permitted.

Backend/automation benefit: providers retain usable APIs independent of their
factory main. Agent benefit: root authority is inspectable in checked declarations.
Placement: checked compiler construction, not a standard or platform API. Cost:
one export/catalogue indexing pass plus concrete public instance discovery;
startup and memory effects are unmeasured.
