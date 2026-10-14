# Checked projected Place lowering

Implementation and five-strategy qualification are now recorded in the
[result](vj-cpp-projected-place-result-2026-10-02.md). The contract below predates
implementation. Full ownership and failure/lifetime gates remain open; no
performance improvement is established.

## Contract before implementation

The ownership reset needs canonical storage roots and writeback before shared aggregate identities can replace mutable wrappers. The current producer separately handles scalar/root assignment and single-projection mutation of a local identifier, rejects nested append, and does not represent a projected storage path. Replace both source mutation branches with one checked Place producer, loader and commit operation. No alternate product selector or benchmark-only path is introduced.

A Place consists of a checked mutable binding, its canonical local/capture-cell or global slot, its declared type, and an ordered vector of record-field/array-index projections. Each projection retains the registered aggregate layout, receiver kind, selected value type and one numeric SSA index. These source/type identities belong to the compilation session; runtime tables contain only numeric loads, primitive operations and stores. This first producer implementation is not ownership SSA or a new backend Place ABI.

## Evaluation and lifetime

1. Resolve the storage binding and evaluate dynamic indices from root to leaf once, in source order. Record field ordinals are constants. Only a mutable canonical root is writable; no temporary receiver or overloaded index setter is inferred.
2. Evaluate the assignment RHS or append argument once, including any suspension, and retain the checked storage conversion separately from the assignment expression result.
3. Load the current root from canonical storage after argument/RHS evaluation. This makes a Place identify variable/cell storage rather than a stale mutable receiver handle. Root rebinding during a call or await is therefore observed at commit. This is an explicit VJ semantic choice and changes the old single-projection receiver-snapshot behavior in that case; do not present it as an unchanged legacy behavior.
4. Load intermediate projections as independent owned aggregate values. Perform the leaf mutation, then write changed children back from leaf to root and publish the resulting root to its canonical slot. No user call, collection or suspension occurs in this commit sequence.
5. Ordinary assignment still returns its original RHS value independently of the stored copy. Whole-root assignment uses the existing checked copying rule. Shared closure cells preserve reference-to-storage behavior; independent source aggregate values remain independently mutable.

Captured indices are normal SSA uses after suspension and belong to existing edge-specific liveness/spill analysis. No native pointer or borrowed mutable projection spans RHS evaluation or await. Bounds/layout checks during commit apply to the current root. RHS/index side effects are not rolled back by a failed commit.

## Failure and ownership boundary

Intermediate owned projection reads separate mutable wrapper identities under the current value model. Failed validation or allocation before root publication leaves the stored root and its independent aliases unchanged. The final root mutation helper prepares copies/detachment before publishing its field update; final numeric slot publication must not allocate or invoke user code. Heap temporaries created before a failed commit remain collector-managed.

This mechanism still uses the existing ValueStore wrapper/COW representation. It does not eliminate copy allocations or introduce ownership counts. The target follow-up must encode Place and ownership effects in the canonical checked IR, replace in-place mutation with owned value writeback, and cover every frame/global/cell/closure/task/host/collector edge before sharing aggregate handles. Backend load/store/primitive admission and borrow validation remain in force; this is not a trusted skip flag.

## Mature design comparison

Rust MIR separates a storage Place (root plus projections) from produced values and explicit copy/move operands. That distinction motivates the VJ producer design. [Rust MIR guide](https://rustc-dev-guide.rust-lang.org/mir/index.html).

Evaluation order is a separate language contract. Go specifies assignment operand/index evaluation followed by assignment, whereas Rust evaluates ordinary assignment RHS before its destination. VJ retains index-before-RHS ordering and selects current canonical storage at commit. These are different choices; borrowing a Place mechanism does not automatically import another language's expression order. [Go assignment specification](https://go.dev/ref/spec#Assignment_statements), [Rust assignment expressions](https://doc.rust-lang.org/reference/expressions/operator-expr.html#assignment-expressions).

## Owners and replacement

`CheckedExpressionCfg` owns transient typed Places. Its old assignment-specific receiver branch and identifier-only append branch are removed. `LOAD_LOCAL`/`STORE_LOCAL` already address captured shared cells through the activation owner; `LOAD_GLOBAL`/`STORE_GLOBAL` address ProgramInstance storage. Every backend executes the same numeric CFG with its existing root and type contracts. No Rust, native context or ABI layout changes are needed for this producer step.

Acceptance requires local/global/captured roots, nested records and arrays, append through projections, independent copies, assignment-result independence, index/RHS ordering, root rebinding during RHS, suspend/resume, ordinary product execution through all five flags, sanitizer/component checks and current equivalent benchmark qualification. Full failure-path atomicity and mutation-heavy performance remain separate required gates for the final ownership representation; small fixtures are correctness checks, not performance evidence.

Expected result is a general writeback owner with no permanent local-only mutation special case. Performance benefit is unmeasured and may be negative because nested owned reads still allocate wrappers. Preserve an old/current comparison and publish absolute five-strategy data before any performance claim.
