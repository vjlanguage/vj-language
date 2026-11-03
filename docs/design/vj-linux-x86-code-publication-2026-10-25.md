# Linux x86-64 executable code publication

Status: implemented; code-memory regression and scoped x86 service correctness passed. Native x86 performance and complete replacement acceptance remain open.

## Evidence and owning boundary

The emulated Linux x86-64 runner returns stale code after a write through the writable alias of a dual mapping. The executable alias reads the new bytes but still executes the old return value. A protection transition on the executable alias makes execution observe the new value. See `docs/plan/evidence/current-x86-executable-alias-coherence-20261025T1`.

This is a confirmed execution-environment coherence defect. Its connection to the VJ service crash remains a hypothesis until the unchanged service workload passes with the new publication mechanism. It is not evidence of a checked-CFG semantic defect or native x86 performance.

## Design comparison and decision

LLVM ORC reserves writable memory, copies/finalizes code, changes permissions to executable, then invalidates instruction caches. Wasmtime similarly separates writable unpublished code from executable published code. QEMU documents that translated code and target bytes must agree for correct exception handling.

- LLVM implementation: https://llvm.org/doxygen/MemoryMapper_8cpp_source.html
- Wasmtime implementation: https://github.com/bytecodealliance/wasmtime/blob/main/crates/wasmtime/src/runtime/code_memory.rs
- QEMU translation invalidation: https://www.qemu.org/docs/master/devel/tcg.html

For Linux x86-64, replace shared dual-mapped executable slabs with independently owned, page-aligned mappings. Allocate RW, relocate/copy/patch while private, seal RX, synchronize instructions, register unwind data, then publish entries. A published page is never edited or made writable again. Baseline, promoted versions and serialized AOT images use the same code-memory owner and publication procedure. Other platform implementations retain their own qualified protection mechanisms.

Toggling permissions on a shared live executable slab is rejected because another activation may be executing on that page. Retaining a writable alias and relying on a translator-specific flush is rejected because the owner cannot establish portable coherence for that alias.

## Invariants, lifetimes and concurrency

1. No callable entry escapes before relocation, RX sealing, instruction synchronization and unwind registration succeed.
2. Linux x86-64 published code has no writable alias. Each allocation owns every page whose protections it changes.
3. Publishing another allocation never changes permissions or bytes of a live allocation.
4. Frames retain the existing shared code/version owner; retirement removes unwind metadata before unmapping the allocation.
5. Checked frames, values, roots, host effects, scheduler quantum, cancellation and deoptimization are unchanged.
6. Code-generation or protection failure returns the existing admission error and preserves the existing checked fallback or AOT initialization failure contract. Partial allocations roll back through the allocation owner.
7. The target and OS select the implementation at compile time; no runtime, benchmark or compatibility selector is introduced.

## Migration and acceptance

Use the sealed allocation procedure for both runtime emission and serialized-image admission. Preserve all current relocation validation, function-range checks, CFI registration, operation-descriptor lifetime and profiling identities. Refresh producer identities after rebuilding. Existing persistent checked-program/native-image bytes retain their format; mapping policy is process-local.

First run the existing executable-allocation reuse/concurrency test against the old implementation. Then verify repeat allocation/release, simultaneously live code, RX permissions, native unwind and invalid-catalog rollback against the replacement. Rerun source/program/AOT Express and Blog API/migration/worker including the original media bulk request and cancellation/shutdown checks. Emulated success is correctness evidence for that environment only; independent native x86 performance and the complete replacement gate remain required before Node comparisons.

## Product assessment and cost

The change belongs to the platform implementation of the existing native code-memory owner. It improves backend and automation reliability and gives agents a deterministic code-publication invariant. It adds page rounding and a protection syscall per emitted allocation; memory and compile cost must be measured on the target. There is no claimed numerical performance improvement. Batching immutable units may be considered only after profiling shows that allocation overhead is material.

## Implemented verification and remaining boundary

The old real code-memory reuse test fails under the x86 emulator. The sealed implementation passes the same reuse test plus serialized allocation reuse, concurrent live calls, RX write protection, unwind and failed-admission rollback. The ordinary guarded build now exposes `test-component-code-memory`, and the enabled Linux x86-64 `test-component-product` gate depends on it with or without LLVM. The regression is built by the code owner's C++ toolchain so its stack metadata and unwinder agree.

Baseline-only and coordinated-tier plus GC-stress acquisitions both pass source/program/AOT lanes, each validating 40 Express and 94 Blog responses. Every original `POST /api/v1/admin/media/bulk` request is validated with status 200. Producer `115a13fec2d14055e32576a4523dd2fca58a38154a3ac9d04ffee57b324bf676` is byte-identical after the final rebuild. The 105 selected application/stdlib source inputs match the failing acquisition. Original producer-bound checked artifacts are correctly rejected by the new producer; fresh artifacts preserve the same application source inputs.

ARM64 remains separately qualified: its existing allocation, lifetime and unwind regression passes with the unchanged allocator policy. Adding the Linux-specific serialized-reuse stress ahead of Apple's unwind test exposed an existing test-order issue in both old and new implementations; that additional stress remains scoped to Linux x86-64 and does not establish new ARM64 acceptance.

This repair establishes code publication correctness. It does not establish a speedup: the observed source-lane checked work remains 209,770 instructions, and native work changes from 704 to 702 in the diagnostic sample. Trace work is a subset of rooted native work and must not be added again when computing the denominator. Performance ratios and confidence intervals remain unknown.
