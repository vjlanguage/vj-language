# Checked component test link ownership

Status: decision after a failing guarded Fast baseline, before implementation. Safe baseline is acquired separately.

The dedicated GC/scheduler graph currently fails ten executable links. Undefined symbols include `symbol_table_overload_next`, both `symbol_table_lookup_in_scope` overloads, `module_compiler_intrinsic_owner` and `module_loader_checked_context_identity`. References originate in shared checked-package/callable admission instantiated by the component fixtures and native code support. They are real compiler admission definitions, not a competing evaluator.

Ordinary VJ and the maintained component product test already link the canonical `vj_core` compiler archive. Scheduler main, GC main and the scheduler regression loop omit it. The selected repair gives those three recipe sites the same explicit dependency before `host_link.finish`, using the existing target and dependency tracking. No symbols are stubbed, copied, weakly substituted or supplied by another runtime.

[LLVM's component linking guidance](https://llvm.org/docs/CMake.html#embedding-llvm-in-your-project) models compiled admission/IR dependencies as explicit library targets. The relevant principle is to link the owner of the used component, rather than reproduce its definitions in clients. Splitting VJ's compiler admission from the current checked-program headers is a separate architecture decision; it is unnecessary to run these fixtures and would change much more than the demonstrated failing boundary. These tests are not claimed to be compiler-independent runtime libraries.

## Invariants and failure boundaries

- Only the three test-recipe dependencies change. Ordinary installation, product, database and parser recipes, production sources, flags, values, tiers, scheduler, GC roots, host effects, cancellation and shutdown stay byte-identical.
- Test executables consume the same `vj_core` target as the product. Existing guarded native-link forwarding and cross-unit interior-pointer qualification remain active. No cache deletion or forced source edit substitutes for dependency tracking.
- Existing test owners and native archives retain their lifetimes. Static archive extraction supplies required compiler symbols; it must not introduce duplicate-symbol failures or select another implementation. Both configurations must actually link and execute all ten targets.
- No fallback, compatibility interface, migration, language API or runtime concurrency change is introduced. A link or executed assertion failure remains a failed acquisition, with raw command/source/owner receipts retained.
- Reuse ordinary product qualification only with exact unchanged installed bytes and a recorded scoped recipe diff proving no production recipe change. Do not describe the new test build as a fresh ordinary product build.

## Placement and acceptance

This build-owner repair makes lifecycle/root acceptance executable for backend/automation development and agent verification. Complexity is three explicit graph edges to the existing owner. Expected improvement is test reachability, not runtime performance.

Retain failing Fast/Safe acquisitions and baseline sources. After implementation, run the same guarded `test-component-gc test-component-scheduler` commands in Fast/Safe, archive exact ten executable identities and execution lines, and inspect the relevant assertions. Check active typed/native GC markers, root reclamation and scheduler/Await/spawn/environment/native-completion controls. Review the patch and verify unchanged ordinary product bytes. These checks cannot alone close G4/G5 or permit Node comparisons.
