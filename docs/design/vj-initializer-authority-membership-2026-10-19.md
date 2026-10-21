# Initializer authority membership without a second owner

Status: pre-implementation decision; scoped diagnostics are not full lifecycle acceptance.

## Baseline and attribution

The sealed parser-owner cohort retains a whole-component diagnostic with five leaked 64-byte nodes. All five allocation stacks pass through the `CheckedFunctionId` unordered-set copy in `CheckedSourceProgram::publish_linked_storage`. They occur in link, catalog encode, artifact encode and artifact decode allocation-failure sweeps. Successful return is not proof that partially constructed container nodes were reclaimed.

The local macOS SDK libc++ `__hash_table::__copy_construct` links each copied node before constructing the next, without an exception cleanup guard. [LLVM commit 66a0203502d2105c027b8494f6fd6d22cc9b6cfc](https://github.com/llvm/llvm-project/commit/66a0203502d2105c027b8494f6fd6d22cc9b6cfc) adds that guard and an allocation-failure regression. The implementation explains the ownership issue: the containing table destructor does not run when construction fails. This matches the retained stacks; a fresh full-component baseline and repaired diagnostic must establish the VJ effect.

## Design comparison

Updating or patching the host standard library would address the upstream defect but introduce a toolchain dependency without removing VJ's unnecessary second set. Building a second set by guarded insertion would retain an allocation and failure point per member. Replacing equality with membership checks plus cardinality eliminates that second owner altogether. The latter is selected at the linker admission boundary.

`CheckedModuleInitializationGraph::admit` privately constructs the immutable graph, rejects duplicate initializer identities, verifies storage/module ownership and limits the complete initializer population. `modules()` returns a const view. The linker independently constructs its existing unique `initializer_authority` from the admitted raw or retained storage inputs. Therefore graph membership is a subset of that authority exactly when every graph initializer is found; equality additionally requires equal cardinality. This relies on admitted graph uniqueness, not package identity alone, selected-root reachability or a caller-supplied count.

## Boundaries and invariants

- Retain the independent authority set. Reject duplicate input owners and unknown bodies exactly as before. Do not trust the graph to supply its own authority.
- Iterate every immutable graph row, including dormant modules. Check each identity against the independent authority and count it. Equal count plus unique graph membership proves equality; missing, foreign and substituted identities reject before publication.
- Graph admission bounds the count to 65,536 unique initializers; the local `size_t` count cannot overflow. No graph mutation or concurrent admission is introduced.
- The authority remains stack-local and lives through selected execution-order validation. No references escape. Existing published program/storage lifetimes, locks, ownership transfer and transactional rollback remain unchanged.
- Removing the second set removes its copy-construction failure path. Other allocation failures still follow the existing recoverable admission boundary. No failed candidate may publish or mutate accepted inputs. Existing caller error and retry contracts remain in force.
- Scheduler, values, GC roots, host effects, cancellation, shutdown, fallback and tier promotion do not change. There is no alternate selector, compatibility path or new runtime owner.

## Placement, migration and complexity

This core linker change benefits backend/automation source and artifact admission. It reduces ownership and makes the membership proof explicit for agent verification. Public APIs, wire identities and initializer order remain unchanged; no package migration or cache-invalidation version change is needed. Work remains expected O(n) time and O(n) authority storage, with one temporary node set removed. Performance and application memory improvements are unmeasured.

## Acceptance before publishing current claims

1. Authenticate the preceding source/products and retain a fresh whole-component baseline without leak exclusions. Bind SDK/compiler context and raw commands.
2. Preserve existing graph admission, missing/duplicate/foreign authority, dormant module, schedule and allocation-failure tests. Add a same-cardinality substituted raw initializer control, so cardinality alone cannot pass.
3. Build ordinary Fast and Safe products and component/database/parser contracts through guarded shared roots. Re-run the whole component diagnostic, including all failure sweeps. All remaining roots stay visible.
4. Requalify the fixed 43-case package population, service effects, target promotion and computation cancellation/drain against exact new producers. Re-run real Blog migration diagnostics with authenticated workload inputs.
5. Retain failures and exact provenance, review the code and check raw oracles, then seal evidence. G4/G5 remain open until their entire condition-level obligations pass. No new Node comparison is permitted before the full replacement correctness gate.

Storage budgets and retirement policy are declared in the new initializer-authority cohort before acquisition. Older product evidence becomes historical after source changes; no six-metric performance acceptance is inferred from allocation counts.
