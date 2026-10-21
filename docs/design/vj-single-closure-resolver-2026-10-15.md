# One closure identity resolver

Previous turn is progress; current producer and 440-file manifest were verified.
Full Blog ordinary source acquisition verified response/SQL/shutdown behavior and
records the duplicate closure's actual cardinalities in diagnostic-counts.json.
Component additionally copies the linked identity-to-slot table one more time.
This is duplicate publication/storage, not a required local-versus-linked body
representation. No precise memory/latency saving is claimed from row counts.

## Design comparison

Keep two lookup owners plus a consistency adapter; add a facade backed by both;
or retire the duplicate maps and use frozen CheckedLinkedProgram for every slot
and relocation lookup. Choose the last. Package units remain lifetime-bearing
local owners or authenticated flattened views; removing their independent tables
would lose relinking. LLVM ORC provides one execution-session lookup authority
with linkage namespaces and resource ownership rather than tier-specific copies:
https://llvm.org/docs/ORCv2.html. VJ applies that ownership principle to its own
checked identity map, not LLVM's APIs or a new backend.

## Boundaries and invariants

- Frozen linked-program binding is the single bijection between authenticated
  function identities and component slots. Descriptors contain the same identity;
  no extra per-component function map is needed.
- Move the old resolver's unit/body/entry/signature/asynchronous publication checks
  to component construction before any user effects. Use canonical metadata rows
  and existing unit owners; do not allocate another function/call dictionary.
- Retain the existing condition for that additional unit validation: complete
  unit set plus an explicit primary entry0. Implicit-primary old-format scopes
  continue existing canonical linked admission; their compatibility is not expanded.
- Runtime target resolution uses canonical metadata target lookup and frozen
  indices. Missing same-package relocations remain valid for checked lazy bodies.
  Explicit deferred external targets retain their current checked-site boundary.
  Both caller/target membership are required before this fallback.
- Missing or differing authenticated cross-package targets reject. Keep unit
  symbol bounds, slot existence and all existing semantic call-site admission.
- Owned metadata and units live with the immutable component generation. Lookup
  takes no new lock and is allocation-free; source lazy registry and scheduler/GC
  ownership/cancellation/shutdown do not change. Retained generations keep their
  resolver; invalidated generations never share mutable maps.
- Publication failure releases the private partial component; no registry sees
  it. Existing allocation/OOM settlement applies. No compatibility shim, alternate
  selector or duplicate runtime is retained.
- Delete CheckedPackageClosure, its resolved-function/call structs and accessor;
  delete package_function_indices_. Keep package units and optional package mode.

## Verification and expected benefit

Always-active unit tests must exercise actual projected two-package components,
source/artifact round trips, retained unit/metadata lifetime, canonical slot/call
resolution, unknown caller/target/slot, missing/different cross-package relocation,
lazy same-package/deferred external paths and relocated source package captures.
Check old resolver validation rejections remain at publication. Run guarded
Fast/Safe, C++ review, current full Blog GA and final producer source/normal/AOT
response/SQL/shutdown plus actual worker and package invalidation. Keep final mode
identities separate from the diagnostic binary. No Node comparisons.
Expected structural benefit: remove two per-function indexes, duplicate call/unit
index and linear relocation fallback. Net startup/CPU/memory remains unknown.
Physical body/owner wire-store unification remains incomplete and is not claimed.
Backend/automation benefit is one maintainable resolution contract; agent repair
has one ownership authority. Placement is the existing checked runtime core.
