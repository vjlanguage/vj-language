# Frame transfer scratch initialization

Status: candidate rejected; product change reverted.

Two ARM64 Linux Blog samples (20,000 validated responses each) attribute 7.34%
and 6.97% of user-space samples to memset. The frame-push call stack accounts
for 1.36% and 2.68% respectively; these are small samples, not a measured
speedup. The acquisition and producer identity are recorded in
`docs/plan/evidence/aarch64-linux-router-blog-perf-sampling-20261102-r2/`.

The frame arena stores an initialized-value bitmap followed by transaction
destination marks. The bitmap is authoritative for reads and GC root scanning;
it must be cleared on every activation. Bindings also remain cleared. Destination
marks are scratch, and every transfer clears the entire scratch region before
reading it. Recycled bytes are defined stale bytes, not uninitialized C++ storage.
This distinction mirrors the explicit initialization boundary described in
[Rust Vec documentation](https://doc.rust-lang.org/std/vec/struct.Vec.html);
[LLVM MemorySanitizer](https://clang.llvm.org/docs/MemorySanitizer.html)
detects uninitialized reads but does not prove stale marks are semantically safe.

The candidate removes only the redundant destination-mark clear at frame push.
Transactions retain full pre-clear, duplicate detection, staging before commit,
and reference validation. No payload, root, binding, scheduler, generation,
native eligibility, checked fallback, cancellation, or deoptimization rule is
changed. Frame ownership remains confined to its owner thread; collection and
enumeration remain guarded by the existing leases. A failed transfer must not
publish staged values, and the next transaction must reset all marks again.
Native code must not read destination marks except through a transaction that
clears them; the native frame exposes the pointer, so its generated-code uses
must be audited whenever that ABI changes.

Acceptance requires recycled-frame transfer and failed-transaction coverage,
GC/root checks, ARM64 and x86 correctness on separate products, and matched
ordinary-workload measurements with the same package and inputs. The full
replacement correctness gate and Node comparisons remain separate requirements.

The scoped Linux ARM64 frame regression passed with assertions enabled; see
`docs/plan/evidence/aarch64-linux-frame-scratch-20261102-r4/summary.json`.
The earlier r2 exit status is not a correctness pass: ReleaseFast disabled the
test's assertions. The candidate product, x86, and performance checks remain
outstanding.

The candidate ARM64 producer passed scoped service checks but a matched Blog
source comparison showed higher mean CPU per response and a possible p95
regression. The four-block interval is descriptive and does not establish a
general causal regression. Because no improvement was demonstrated, the
product frame initialization was restored. The frame regression remains in the
guarded test graph. See
`docs/plan/evidence/aarch64-linux-frame-scratch-product-20261102-local/abba/summary.json`.
