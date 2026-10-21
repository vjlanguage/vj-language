# Source entry authority and retirement of the application override

Status: implemented and verified; old-owner failure retained; complete architecture acceptance remains open.

## Baseline and root

Ordinary source run checks the requested source, then consults the old
VJ_APPLICATION_BYTECODE_AGGREGATE environment selector. It reads that executable
package and checks only its canonical entry pathname against the request. Current
source content and the old executable's compiled body can differ. The compiler's
standard-dependency discovery also consults that selector to occupy an external
package slot retained from the earlier linker migration.

A real CLI acquisition builds a package printing17, changes the same source to
print29 and runs the source with that selector pointing to the old package. The
ordinary source without the selector prints29; the selected source prints17.
Different-entry and nonexistent selected packages also change source behavior.
An explicit run of the original package correctly prints17. The selector conflates
source authority, executable admission and standard dependency resolution.

## Compared contracts and decision

[Node's command entry contract](https://nodejs.org/api/cli.html#program-entry-point)
identifies the requested program entry. Python's
[hash-based invalidation design](https://peps.python.org/pep-0552/) separates source
freshness from stored compiled content. VJ already has an authenticated adjacent
checked-package manifest and explicit checked-program execution. Keep those two
formal admission contracts and retire the obsolete application selector entirely.
Adding more validation to the migration selector would preserve a third executable
admission route and dependency-role ambiguity without a required product behavior.

Delete both getenv owners and the source-run override branch. Source cold uses
its checked source publication; valid adjacent packages use the existing complete
source manifest; explicit artifact run uses its authenticated compiled revision.
Standard dependency discovery considers only its standard dependency inputs.
Unknown historical environment variables are not interpreted, remapped or adapted.
No replacement selector, wrapper, compatibility alias or second runtime is added.

## Invariants, lifetimes, concurrency and failure

- Complete static semantic checks still precede source effects. The checked source
  generation owns its frontend storage and lazy bodies until the runtime no longer
  needs them. The change removes no lifetime token or publication checks.
- Adjacent package freshness and explicit artifact validation remain at their
  existing checked-package boundary, including producer and entry identity.
- No environment variable at this obsolete application key can replace the source,
  require an unrelated executable, or inject an executable as a standard package.
- Missing/corrupt explicit artifacts still fail closed. An old explicit artifact
  remains a distinct compiled revision, never proof of current source execution.
- Package linking, tier generation, fallback cursor, GC, host effects, cancellation
  and shutdown owners remain unchanged. No additional concurrency is introduced.
- Allocation/I/O failures use current source/compiler/artifact diagnostics. Retained
  acquisition records include failed commands; failure cannot become acceptance.

## Migration and acceptance

The selector is an obsolete migration interface and is removed without an adapter.
Existing scripts in the maintained source graph have no required use of it. Keep
historical evidence unchanged. Add a CLI correctness gate covering ordinary current
source, same-entry/different-entry/missing stale selector, explicit original package,
and build/run of current source while the obsolete key is present. Retain original
red source/output evidence, rebuild the ordinary product, and run the same gate
against the new producer. Verify core product/database Fast/Safe and three ordinary
service lanes. Strengthen the product-owner guard to reject this selector's return.

Core/source package admission placement benefits backend and automation correctness
and removes an undocumented input for agent diagnosis. Complexity decreases by two
selector reads and one whole execution branch. Numerical startup/runtime performance
benefit is unknown. All fixed G/R/I/C/B/P populations remain unchanged; complete
retirement and all five tiers require broader evidence. No Node comparison runs.

A separate audit found synchronous promotion is enabled only after entry completion.
Its impact on single-invocation CLI hot loops is a distinct open design investigation;
this selector retirement does not repair or claim qualification of that boundary.

## Verification

New CLI passes ten authority/revision cases. Stable Fast/Safe product/database and
fresh three-lane services pass240 validated responses. The checker retains failed
acquisitions, command/input identities and unknown unrun cases; independent mocked
timeout review passes. C++/Python reviews find no scoped blockers. Two preliminary
fixture errors and the original red gate remain separate. The synchronous-promotion
probe confirms a distinct ordinary first-root reachability defect; it is registered
open, not repaired by this retirement.
