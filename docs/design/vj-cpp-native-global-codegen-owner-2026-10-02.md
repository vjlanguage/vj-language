# C++ checked global access

The checked component runtime owns module globals. Native machine code forwards
admitted global operations to that owner; the generated function does not keep a
second mutable copy of module state. This is an implementation map, not a
performance qualification.

## Owners

- `ComponentModuleState` owns global storage, package routes, typed reads/writes,
  and enumeration of initialized globals as collection roots.
- `ComponentJobFrames::NativeMachineContext::global` authenticates the checked
  instruction and operation plan before dispatching to `ComponentModuleState`.
- The ARM64 and x86 native emitters call the frame's global-operation callback
  for `LOAD_GLOBAL` and `STORE_GLOBAL`.
- `ComponentRootLiveness` treats the stored value as an input to the store.

The owner uses `ComponentValueAccess` for checked shape and value publication.
`ComponentModuleState::root_source` enumerates current initialized storage while
its collection lease is held, so collection observes completed writes.

## Evidence

`engine/cpp/tests/component_job_operations_test.cpp` exercises checked global
read/write, module-state binding, owner rejection, and rooting a written string
through collection. `tests/doctest/engine/component_product_session_test.cpp`
contains `native_scalar_handoff_preserves_global_commits`,
`rooted_globals_keep_package_roots_and_committed_stores`, and
`x86_baseline_admits_checked_global_load`.

These tests establish the named paths only. They do not establish equal behavior
for every execution policy, application workload, or performance metric.
