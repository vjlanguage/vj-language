# Aggregate borrow admission contract

## Boundary before implementation

The ownership reset requires an independent checked-IR verifier before sharing mutable backing identities. Existing Record BorrowRead and Array BorrowRead already express a borrowed projection but have no lifetime admission contract. The initial verifier covers these existing operations; it is not the complete Copy/Move/Place model and does not authorize removing mutable wrapper copies.

A Handle or NullableHandle BorrowRead result is a guaranteed view of its receiver. Immutable scalar, string and callable results retain their existing representation conventions. A mutable borrowed view may be used as the receiver of a read, borrowed projection, length or explicit owned copy in the same basic block, before a scope barrier. It cannot be stored, returned, captured, passed to another function/host, used as a construction field, mutation target/value, phi input or across a suspension/CFG edge. Copy and ordinary owned read terminate the dependence for their owned result, even when the input is borrowed.

Calls, storage publication, closure construction, resume entries, aggregate construction and mutation are conservative scope barriers. Pure scalar calculations and nonmutating aggregate projections/copy/length do not collect, suspend, call user code or mutate the owner and can remain inside the scope. Unknown opcodes are barriers. Borrow definition positions prevent use before creation; per-block epochs prevent use after a barrier. The existing type/identity/dominance validators remain prerequisites. No raw pointer is retained, no ABI layout changes and no runtime borrowing optimization is introduced.

One shared C++ verifier is called by typed-function materialization, native program admission and standalone trace-function admission. Tiered and AOT paths must use these owners. Lazy bodies are verified when materialized, before their execution; complete language semantics still checks all imported source bodies before application effects. This is an execution admission boundary, not a relaxation of semantic checking.

Acceptance requires valid nested access, an explicit owned copy crossing a barrier, scalar extraction, dead borrow before a barrier, invalid escape/store/return/phi, cross-block use, mutation/call/resume barriers, use before definition and all ordinary-source checks. Representation sharing remains blocked until explicit storage Places, complete ownership transfer, host/task/collector edges and general CFG lifetimes are implemented. Any valid source rejected by this initial contract requires correction of the producer's ownership output; it does not justify an unchecked backend bypass.

## Mature design basis

Swift Ownership SSA assigns value ownership and operand lifetime constraints and verifies that uses stay within lifetimes. The VJ initial borrow verifier applies that principle to existing projection instructions, using conservative block/epoch scopes rather than claiming full OSSA. The next representation still needs explicit owned transfers, Places and all-path lifetime endings. [Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md). Rust MIR separates copy/move operands and storage Places; those remain the larger replacement direction, not completed by this admission guard. [Rust MIR guide](https://rustc-dev-guide.rust-lang.org/mir/index.html).

## Implemented and qualified checkpoint

Five component configurations pass 10 component executions; native ASan/UBSan passes two. Five ordinary products pass 60 source checks and 1,000,000 equivalent measured responses. A controlled 400,000-response native comparison leaves every measured performance effect inconclusive. This implements existing BorrowRead scope admission, not complete ownership SSA or representation sharing. [Results, source identities and limitations](vj-cpp-borrow-admission-result-2026-10-02.md).
