# C++ canonical value-flow ownership

The current checked component path borrows inline values from a physical frame
through `ComponentValueAccess::CanonicalValue`. The evidence is noncopyable and
nonmovable, bound to its frame borrow and mutation epoch; writes invalidate prior
views. `with_child` projects only an existing inline child and validates active
variant alternatives. `publish` checks the destination shape and write authority
before committing. Reference validation and frame root ownership remain with the
component owners.

Owners: `engine/cpp/include/vj/component_value_access.hpp`,
`component_frame.hpp`, `component_aggregate_executor.hpp`, and
`component_heap.hpp`. The registered `canonical component value flow preserves
ownership and roots` fixture covers nonescaping evidence, foreign/invalidated
borrows, active alternatives, failed and overlapping publication, and reference
roots through collection.

The former value-flow report's allocation counters and five-strategy workload
results describe `ValueStore` diagnostics. They do not measure the checked
component heap path; the cited acquisition is unavailable in this checkout.
`value_flow_profile_test.cpp` tests ValueStore counter behavior. No current
component performance conclusion is claimed here.
