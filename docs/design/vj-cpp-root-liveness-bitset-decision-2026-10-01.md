# Root liveness set representation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; scoped acceptance completed. See the
[verified stage result](vj-cpp-root-liveness-bitset-result-2026-10-01.md).

Three ordinary-source diagnostic runs attribute 7.923–7.942 ms of the
9.717–9.784 ms typed-program preparation to root liveness analysis. CFG copying
and validation account for 1.457–1.487 ms. These are instrumented attribution,
not uninstrumented benchmark gains. Root analysis is approximately 81% of this
preparation phase, not 81% of total startup.

The current analysis stores each membership fact in one byte, scans every
value/local for successor union and transfer, then scans every value/local again
for each safepoint root map. Replace this set representation with owned 64-bit
words and word-wise union/transfer. Enumerate only set bits when materializing
roots. Preserve the existing fixed-point equations, traversal order, phi edge
uses, suspension maps, root type filtering, and runtime slot identities.

Go's compiler liveness uses its bitvec representation; LLVM provides word-backed
BitVector set operations. Adapt this mechanism without adding an LLVM dependency
to the typed interpreter. Sources:
[Go liveness](https://go.dev/src/cmd/compile/internal/liveness/plive.go),
[Go bitvec](https://go.dev/src/cmd/compile/internal/bitvec/bv.go),
[LLVM BitVector](https://llvm.org/doxygen/classllvm_1_1BitVector.html).

The set owns its storage. Copies are independent. Its logical size is retained;
no bits beyond that size may be published. Empty sets and partial final words
must behave correctly. Validation remains unchanged. Allocation failure follows
the existing compile exception boundary. No collector, scheduler, Rust, or
language semantics changes are selected.

Acceptance: bit-boundary set tests, assertion-enabled root/suspension/closure
and host collection tests, ordinary product correctness, measured preparation
attribution, and controlled uninstrumented ordinary-source comparisons against
the retained previous product. Do not report a local analysis reduction as the
same percentage of end-to-end startup.

## Reordered block identity correctness

During acceptance, a preexisting root analysis defect was reproduced with actual
ValueStore collection. The public CFG permits reordered block tables. Dataflow
facts are indexed by block identity, but successor union indexed them by table
position. The zero-argument host safepoint therefore omitted a heap value needed
by the successor and collected it early.

Successor union now reads facts by successor ID. Instruction/phi traversal still
uses the ID-to-table-index map. Regression tests cover both SSA values and local
slots with table order `[1, 0]`. This is an owner-level correctness correction;
it does not select an ordered-table restriction or bypass GC. Final performance
must be measured after this fix rather than inherited from the preceding build.
