# Native Slot Address Selection

Status: target address selection is implemented and reviewed. AOT Debug 60/60,
ReleaseFast, three routes and 31 ordinary-source gates pass. Five-policy
fixed-workload comparison is independently verified; full goal acceptance remains
open.
The predecessor detailed ordinary-source cohort attributes a 36.884 ms median to
native emission, larger than normal owner loading (10.106 ms). Its 455 functions
generate 542,885 native instructions. Counts are mechanism evidence, not a standalone
application benchmark or proof of throughput cost.

## Design and ownership

Native continuation emission owns target address selection. Checked slot identities
are compile-time constants; activation array bases remain borrowed canonical
pointers. Select hardware displacement operands instead of materializing an
encodable constant offset in a scratch register. This replaces the helper's normal
address form for all functions and workloads; no runtime selector or benchmark
special case is added. Large offsets use the general register address form.

For ARM64 64-bit slots, unsigned scaled offsets encode indices 0–4095 (byte offsets
0–32760); byte initialization flags encode indices 0–4095 directly. LLVM MC expects
scaled slot indices for LDRXui/STRXui and unscaled byte indices for STRBBui.
For SysV x86-64, word offsets must fit a nonnegative signed 32-bit displacement
(index <= INT32_MAX/8), and byte offsets must not exceed INT32_MAX. Test before
multiplication. The general form remains necessary beyond those limits.

These rules follow the installed LLVM 18 target operand contracts and its
[AArch64 instruction definitions](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.8/llvm/lib/Target/AArch64/AArch64InstrInfo.td).
The local llvm-mc instruction-shape output is retained as API-contract evidence,
not execution or performance acceptance on another architecture.

Canonical values, local arrays, shared cells, initialization bytes, callback
boundaries, roots, phi scratch staging, cursor publication and owner lifetimes
remain unchanged. Array bases are reloaded after callbacks as before. No value
or base is retained in an untracked register across a safepoint.

## Verification and measurement

Add independent whole-state fixtures at indices 0, 1, 4094, 4095, 4096, 8191, 8192. They
exercise constants, local writes/reads, arithmetic, initialized bytes, untouched
sentinels, cursor state and opcode census through both the LLVM per-function emitter
and the direct object catalog. These are correctness fixtures, not benchmarks.
ARM64 boundary tests cover both encodable and general forms. x86 operand encoding
can be checked structurally, but cross-platform execution remains unqualified.

After review, build/test the selected product, validate ordinary-source gates and
real response contracts, then compare equivalent read/write applications with Node.
Predicted mechanism: fewer native instructions and object bytes, with less encoding
work. No timing gain is assigned before measurement. Loader spikes and their cause
remain separate open work; this change does not claim to fix them.

## Ordinary application diagnostic checkpoint

Three instrumented ordinary-source executions validate 3,000 response bodies and
headers and normal child exits. All 455 functions and 19,469 checked instructions
remain. Each generates 444,228 native instructions and a 1,848,960-byte object,
compared with the predecessor's 542,885 instructions and 2,243,312 bytes. The
structural reduction comes from target address selection, not catalog trimming.

Native emission/encoding is 29.101–29.944 ms (median 29.259 ms); complete object
emission/loading is 38.870–39.506 ms (median 39.179 ms). First valid response is
93.411–94.684 ms. Provider loading remains 9.765–10.008 ms and is not replaced by
this change. External LLVM dependency bytes are verified before and after this
acquisition. These are instrumented diagnostics; predecessor/current timing cohorts
are not randomized paired causal measurements, and no Node-relative or sustained
throughput gain is inferred. Historical startup spikes remain unresolved.

Fresh five-policy qualification passes 298 Debug tests, five ReleaseFast products,
the frontend suite, fifteen route checks and 155 ordinary-source gates. Formal
read/write comparison validates 13M responses and 200 normal exits. All sixty
median/interval gates pass; individual gates are 597/600, with three retained
persisted-write p95 failures. External LLVM bytes match before and after acquisition.
[Complete source-specific results and evidence](vj-cpp-constant-address-five-policy-results-2026-10-03.md).
Original source/product versions retain their own scores. Rust and Cargo remain
unchanged. Full goal acceptance and all-round stability remain open.
