# Component deferred body activation

Activation publishes a lowered component body and its admission metadata under
the component index lock. The canonical source body remains separately owned.
`CheckedSourceProgram`/`CheckedComponentProgram` implement this boundary in
`engine/cpp/include/vj/checked_component_program.hpp`; plan admission checks the
component activation state before using deferred bodies.

Activation prepares publication state before making the body visible. Direct,
closure and indirect call sites use stable snapshots so readers retain a
consistent view. Lock order is component index, deferred body, call state, then
call-table writers. Lowering happens outside publication locks.

The implementation and allocation-failure paths are exercised by the guarded
component test suite. The former linked qualification directory is absent from
this checkout, so its detailed allocation counts and product-gate results are
not asserted here. Closure publication under wider concurrency and static
analyzer/race-detector acceptance remain unverified.
