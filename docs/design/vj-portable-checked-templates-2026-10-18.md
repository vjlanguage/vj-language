# Portable checked templates

Status: implementation contract for the open package-correctness blocker.
2026-10-18. No portable-template implementation or acceptance is claimed here.

## Evidence and owning failure

The ordinary `portable_template_package_test.py` application uses explicit app
and provider manifests. Its source control prints `LOCAL`, `PROVIDER`, `DONE` in
that order, verifies integer and previously unused string instantiations, and
excludes the factory-only dormant initializer. The provider factory instantiates
only the integer case. Direct export, renamed facade, and phantom-parameter cases
all fail as checked consumers in ReleaseFast and ReleaseSafe. Program/interface
production succeeds first. The consumer rejects before any output with
`Generic call lacks matching declaration parameter ownership`.

Raw evidence is in
`docs/plan/evidence/portable-template-20261018T051020Z/`. Original acquisitions,
including failed attempts, remain intact. The `identity-*` acquisitions add
source-repeat and source/runtime logical-identity checks. They are correctness
observations, not performance measurements.

The failure spans these current boundaries:

- `src/semantic/type_checker.cpp`: `generic_function_owner` searches source
  declaration catalogues, including the loader cache. The generic call needs
  declaration-owned canonical variables for ordered substitution.
- `src/module/module_semantic_pack.cpp`: `write_type_params` writes names,
  constraints and defaults, but no explicit variable-to-parameter identity.
  `synthesize_decl` constructs bodyless declaration signatures. A phantom
  parameter cannot be recovered from function input/result types.
- `engine/cpp/include/vj/checked_execution_instances.hpp`: `parameters` requires
  an admitted body owner and rejects generic external executable declarations.
  Restoring the call signature alone cannot satisfy this boundary.
- `include/vj/checked_typed_body.hpp` and `checked_body_fact.hpp`: checked bodies
  already retain operation/topology/type/binding facts, but their ownership and
  reference fields still contain source pointers. These are not a portable wire
  representation.

## Design comparison

| Design | Consequence | Decision |
|---|---|---|
| Recover variables by name from a restored signature | Cannot distinguish nested/shadowed or phantom parameters; lacks a body | Reject |
| Reopen dependency source and its semantic analyzer | Restored packages remain dependent on the replaced source owner; package contract is incomplete | Reject |
| Reuse only factory concrete instances | New downstream type arguments cannot execute | Reject |
| Add another generic evaluator or runtime | Duplicates execution, GC, effects and tier contracts | Reject |
| Carry checked parametric bodies with exact declaration/parameter identities | Downstream specialization produces ordinary admitted concrete CFG and uses the common runtime | Select |

The previously consulted Rust monomorphization model distinguishes upstream
generic definitions from downstream concrete instances; see the official
[monomorphization description](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html).
This is a design comparison, not research-completion credit. Credit requires the
implemented design and the acceptance matrix below.

## Identity and ownership invariants

1. A template belongs to a sealed package generation and its complete checked
   declaration identity. Public facade/export names do not replace the defining
   identity. Preserve the declaration collision witness rather than trusting a
   truncated symbol hash alone.
2. Each parameter has an explicit key: declaring template/enclosing declaration
   identity plus ordinal. Preserve the enclosing-owner chain for generic methods.
   Keep unused parameters in the ordered list. Names are diagnostics, never keys.
3. A template type graph admits a variable only through one declared parameter
   key. Constraints, defaults and signatures reference that same graph. Concrete
   execution graphs continue to reject unresolved variables.
4. Concrete instance identity includes the defining template identity and the
   complete ordered canonical argument identities, including phantom arguments.
   Equal runtime signatures do not justify merging distinct instances.
5. Source publication and restored packages use the same immutable template
   product and instance interning contract. Source pointers are provenance during
   publication and cannot be a durable identity or a restoration prerequisite.
6. Parameter identity publication does not assert body admission. A signature
   without an authenticated checked body remains non-executable.

## Parametric body boundary

Publish the checked body with indexed expressions, statements, patterns, local
bindings, captures and callable references. Retain the existing checked operation
facts, conversions and normalized call operands. Replace every persisted pointer
edge with a range-checked index or an exact declaration reference. Literal strings
and field names are owned bytes. Local bindings use body-local identities, not
names. Private referenced definitions remain in the checked dependency closure.

Template publication must preserve the full admitted body, including nested
closures, globals, branches, loops and resolved host-effect contracts. Unsupported
body forms fail publication explicitly; they cannot silently disappear or trigger
a source fallback. Initial implementation of one form earns only that form's
acceptance, not full portable-template closure.

Specialization resolves parameter keys through one immutable argument environment,
substitutes checked types/call references and feeds the existing concrete CFG
lowering and admission boundary. It does not reparse source or re-run source name
discovery. Nested calls enqueue exact template/argument instance requests. Recursive
instances are interned before body expansion; resource limits fail atomically.
The existing type substitution graph must preserve recursive type topology and
explicit parameter identity.

The initial implementation locations are the semantic checked-product publisher,
the shared semantic type/template codec, the checked graph/template owner and
`CheckedExecutionInstances`. Do not install an analyzer-shaped adapter for restored
templates. Retire catalogue scans and external-generic rejection only after both
source and restored owners satisfy this shared product contract.

## Lifetime and concurrency

The checked package generation owns decoded body/type/declaration tables. Templates
retain that immutable generation. Specialization owns its argument environment and
temporary type substitution state; published executable tables retain their normal
owned metadata. No deferred body task borrows a destroyed source analyzer, caller
diagnostic string or decoder arena.

Decode/admission completes before publication. Concurrent specialization requests
for the same template/arguments join one instance state: discovered, collecting,
ready or failed. A failed/cancelled build publishes no partially admitted executable.
Recursive discovery may reference an interned identity but execution cannot observe
it until the complete checked program passes admission. OOM, malformed references,
version mismatch and hash conflicts return explicit failures with owners retained
until all requesting work retires.

## Package, effects and tier integration

The semantic interface authenticates the template catalogue and executable package
generation together. A caller cannot pair a signature from one generation with
body/parameter rows from another. Bump the owning artifact format when its layout
changes; reject obsolete formats instead of adding a permanent adapter.

Keep the public entry/facade initialization root distinct from the function's
defining module. Select reachable initialization through the existing sealed module
graph. Factory-only imports must remain dormant in consumers; shared provider
initializers run exactly once in static-import order.

Semantic validation still covers uncalled bodies in the entry's transitive static
import graph before effects. No specialization or publication step may execute
initializers, database effects, background work or host operations. After concrete
CFG admission, interpreter, baseline, JIT, trace and AOT share the existing value,
root/GC, scheduler, effects, cancellation and shutdown contracts. Normal fallback
and deoptimization resume through the ordinary concrete checked-program boundary.
There is no separate generic execution path.

Invalidation includes compiler/configuration identity, complete template body and
type graph, declaration/parameter identities, manifests/exports, and transitive
checked dependency generations. Restoring or relocating a package must authenticate
these inputs. A stale/mismatched catalogue fails before user-visible effects.

## Implementation sequence and required acceptance

1. Publish one immutable declaration/parameter/body product for source owners.
   Prove canonical parameter ordering and distinct phantom-instance identities.
2. Encode/decode that product with all references authenticated. Exercise malformed
   indices, owner mismatches, omitted/duplicate parameters, corrupt bodies,
   truncation and allocation failure. A valid unmodified control must precede
   mutation checks.
3. Consume the same product in generic call checking and concrete instance
   collection. Remove source-catalogue discovery and generic external-owner
   rejection at this boundary. Preserve receiver/enclosing parameter ownership.
4. Qualify direct, renamed and transitive exports, methods, private dependencies,
   nested closures/types, constraints/defaults, recursion and phantom parameters.
   Instantiate both a factory-known type and a genuinely new downstream type.
5. For each applicable Fast/Safe fixture, validate source, repeated source, checked
   consumer, consumer program build/replay and AOT build/replay. Validate exact
   outputs, initializer order, dormant exclusion and logical identities. AOT must
   restore its native image; replay must not re-enter the source compiler.
6. Validate package relocation, changed template/dependency/manifest invalidation,
   unchanged replay, full transitive uncalled-body rejection before effects and
   current representative applications/runtime regressions.

Source logical IDs must be stable across identical repeated inputs. Within an
unchanged checked input generation, consumer source/build/replay must retain the
same logical identities despite physical placement changes. Source-control and
checked-provider manifests differ in the current reproducer; do not require equal
package digests across those different input generations.

The current phantom oracle requires exactly two unique symbols in one defining
package, exact declaration source/offset/name, complete source/runtime ownership
tables, repeat stability and artifact replay membership. Mutations must reject
merged symbols, split-package imitation, missing/duplicate rows and lost replay
identities, while accepting changed physical placement. These controls do not
prove all argument-to-call mappings or complete template portability by themselves.

## Acceptance accounting

The six current checked-consumer failures are one family within existing B2, not
six additional major blockers. Oracle repairs and this contract close no compiler
root or final condition. Downstream artifact checks remain not reached until the
consumer can compile. Full template acceptance, B2 closure, all final conditions
and performance values remain open/unknown. No Node comparison is authorized by
this work.
