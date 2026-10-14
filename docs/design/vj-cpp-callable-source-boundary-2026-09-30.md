# C++ callable source boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Implemented boundary

Named function references now retain their owned target in the reachable program graph, including references in call arguments and phi inputs. The checked graph compares each reference's complete function signature with its target. Lowering accepts typed function slots and emits indirect calls for non-declaration callees. Runtime references contain program-local function IDs rather than frontend pointers. First-class host references remain explicitly rejected.

The ordinary B source fixture passes a function through a parameter and return value, invokes it indirectly, and produces Int(42). A mismatched callback in an unused function fails static checking before main effects. Fresh CMake builds for A–E pass eight CTests each, including a forged-reference signature rejection and corrected-reference reachability test. See raw results (unavailable retained target: `../plan/evidence/cpp-function-values-2026-09-30.json`). Other ordinary-source product flags have not been rebuilt for this component. This is correctness evidence only.

Reproduce the source probes with `/opt/homebrew/opt/zig/bin/zig build vj-compiler test-cpp-frontend -Dcpp-solution=cpp-typed-slot-interpreter`, then use the printed artifact root's `bin/vj-compiler run` on `tests/fixtures/cppFunctionValues.vj` and `tests/fixtures/cppFunctionSignatureRejected.vj`. Set `VJ_CPP_EXECUTION_TRACE=1` to inspect the successful result. Expected exits are zero and one respectively; the negative fixture must not print its entry marker.

## Captured closure audit

### B captured-source execution checkpoint

The ordinary B product now publishes the owned V2 capture table and lowers capture loads, stores, and closure construction into typed environment slots. Mutable captures retain their owning shared cell, including forwarding from a parent closure. Immutable record and array captures receive independent COW handles; String and Bytes retain immutable handles. Other selectors have not acquired captured-environment execution through this change.

A fresh B product/frontend build succeeds. Ordinary `vj run` probes for escaping Int captures, String captures, a mutable counter, and nested sibling counters each return Int(42). The nested fixture verifies that closures created by separate calls to the returned factory share the original mutable binding. A fresh B CMake build passes all eight CTests. These are correctness checks, not application benchmarks. Dedicated captured aggregate mutation, async suspension, collection, host retention, and failure-path acceptance remain incomplete. Complete-application startup and runtime metrics remain Unknown. No Rust source, FFI, Cargo, or Rust build changes are authorized or required for this bridge.

Two additional ordinary-source probes return Int(42): record/array captures remain valid after independent local copies are mutated, and an escaping mutable counter remains usable across an immediately completing child await. This does not cover mutation of the original captured handle, externally pending I/O, forced collection, or reclamation. Read-only review confirmed those evidence boundaries. [Reproducible commands, source hashes, raw outputs, and fresh eight-test CTest result](../plan/evidence/cpp-captured-source-execution-2026-09-30.json) record all six passing source probes.

The checkpoints below describe earlier states and are superseded by this checkpoint for B captured-source execution.

### Owned capture-table preflight checkpoint

The shared C++ program owner now rejects capturing code with missing mode/name/type tables, inconsistent lengths or closure status, null names/types, or duplicate names. Every admitted capture type joins the owned checked type graph before layout binding. A malformed captured target test verifies the early rejection. Fresh D CMake tests pass eight cases, and B product/frontend builds pass. [Results and source hashes](../plan/evidence/cpp-capture-preflight-2026-09-30.json).

This does not enable captured code execution: constructing backend environment slots and publishing the closure-bearing program view remain incomplete. All complete-application performance metrics remain Unknown. No Rust code changed.

### Explicit capture mode checkpoint

IRFunction now owns an ordered mutable-capture table alongside capture types. Source construction records the capture's declared mode; nested forwarding inherits the parent environment's mode exclusively rather than ORing it with a separately looked-up symbol's mutable flag. A missing historical parent table retains the earlier conservative mode; the new builder always supplies the table.

The independently recorded metadata length survives executable capture_count rewriting, so module teardown retains the allocation's actual ownership boundary. Capture names, types, and modes are released by the IR owner. A B rebuild and frontend checks validate integration; captured closure execution is still not admitted, so no runtime capture-mode or performance result is claimed. The next bridge must consume this metadata and reject incomplete layouts instead of inferring capture semantics from pointer shape.

### Capture metadata ownership checkpoint

C++ source construction now rejects unresolved lexical capture types or values instead of substituting Int or zero. Capture metadata allocation is checked and tables are zero initialized. Module destruction owns capture names and both metadata arrays; capture types join the existing deduplicated type graph. The nested capture-index rejection releases its temporary operand table. An unused separately allocated function reference was removed.

A fresh B product/frontend build succeeds. `cppCapturedLambda.vj` completes static checking and IR generation, then explicitly rejects at capture-free construction lowering. The capture-free fixture still produces Int(42). [Actual results](../plan/evidence/cpp-capture-owner-2026-09-30.json). Read-only review confirmed the cleanup fixes; allocation-failure injection and leak instrumentation were not performed. This checkpoint establishes frontend ownership and error handling, not captured closure execution. Connecting owned capture tables, shared cells, async roots, and HTTP is still required. No Rust code changed.

### Trace backend callable checkpoint

D now admits Function descriptors for parameters, returns, locals, and call results. Indirect calls require a defined callable and defined arguments. At execution the selected program ID is bounds-checked, the target result type is checked, and the existing activation initializer validates parameter count and types. Unknown targets or mismatched signatures fail before entering the child. Host arguments retain their earlier prohibition on callable values. Standalone function compilation rejects both call forms because it has no program owner.

A fresh ordinary D build executes named callback transfer, returned capture-free lambdas, and recursive callback relay, each yielding Int(42). A fresh CMake D build passes eight CTests, including factory-returned callable invocation and runtime rejection of an incompatible result signature. [Raw outputs and hashes](../plan/evidence/cpp-trace-callable-flow-2026-09-30.json). Calls remain unsupported in compiled traces; they execute in D's ordinary activation interpreter. No trace-native call performance is claimed. This supersedes D's descriptor rejection in the earlier checkpoint. Captured environments and real HTTP remain incomplete.

### Native interprocedural flow checkpoint

The A/E function-result restriction described in the construction checkpoint below is now removed with its owning analysis replaced. Native validation first establishes all function, value, local, and call descriptors. A whole-program fixed point then propagates finite sets of owned function IDs through parameters, returns, phi inputs, local loads/stores, and direct/indirect call edges. Recursive calls use the same iterative analysis. Local stores replace the current binding's target set; predecessor joins merge alternatives. Calls and return summaries monotonically add targets. Indirect calls with no known target still reject, and every inferred target must match the call's parameter and result types before LLVM generation. Unknown runtime IDs reach the failure branch rather than arbitrary code.

Fresh ordinary A and E product builds each execute `cppFunctionValues.vj`, `cppCaptureFreeLambda.vj`, and `cppCallableRecursiveRelay.vj` with Int(42), six successful runs in total. A fresh native CMake build passes eight CTests; read-only review approved the analysis. [Actual outputs and hashes](../plan/evidence/cpp-native-callable-flow-2026-09-30.json). The test probes include a recursive callable relay and a factory-created lambda called after return. D remains incomplete. Captured closures and real HTTP remain incomplete. These Debug probes are correctness evidence and cannot rank application performance.

### Construction checkpoint

The C++ source builder now gives IR_CLOSURE and its result the checked function type at construction. Capture-free constructors lower to the same program-local FunctionId representation as named functions. This supersedes the pointer-result observation below for C++ construction; captured environments are still rejected. No capture-free allocation is required.

Fresh ordinary A–E product builds run `cppCaptureFreeLambda.vj`, which returns a lambda from a factory, relays it through another function, and invokes it later. B and C produce Int(42). A and E reject function-valued call results; D rejects the instruction descriptor. All 40 CTests pass, demonstrating that the current unit suite does not establish ordinary callable parity. See the actual product outputs and source hashes (unavailable retained target: `../plan/evidence/cpp-lambda-construction-2026-09-30.json`).

The native program validator in `native_program.cpp` explicitly prohibits function-valued call results, and its function-target analysis propagates identities within one function through constants, phis, and locals. It does not propagate returned callable identities across calls. Removing the prohibition alone would leave indirect dispatch without target evidence. The next native change must define the interprocedural callable contract and dispatch validation together. The trace validator also restricts ordinary scalar descriptors; its execution and compilation owners require equivalent callable coverage rather than a selector fallback. These are product capability gaps, not measured performance causes. Capture environments and real HTTP remain incomplete.

The remaining blocker spans three owners:

| Owner | Current source evidence | Required replacement contract |
| --- | --- | --- |
| Source IR builder | `ir_builder.cpp` constructs IR_CLOSURE with a pointer result; calls may recover its function type later | Publish the checked callable signature at construction and preserve it through stores, returns, arrays, and calls |
| Checked program owner | `cpp_checked_scalar_lowering.cpp` rejects capturing functions; the program view exposes only the base ABI | Own ordered capture layouts and the versioned closure capture table; no borrowed compiler metadata |
| Execution and roots | `typed_slot_interpreter.cpp` already implements value/shared-cell environments, generation checks, and async environment initialization | Validate exact checked capture types and keep environment, cells, and referenced values rooted during host retention and suspension |

These facts explain why captured application handlers cannot yet enter the C++ product. They do not establish the cause of the historical throughput or startup gap.

## Mechanisms and tradeoffs

[Go closure lowering](https://go.dev/src/cmd/compile/internal/walk/closure.go) distinguishes capture-free literals, directly invoked literals, and retained closure environments. Its direct-call transformation passes captures explicitly and can avoid environment allocation. Retained HTTP handlers require an owned environment, so VJ must first implement that general path before considering allocation elimination.

[Rust capture analysis](https://rustc-dev-guide.rust-lang.org/closure.html) determines both captured places and their access modes. VJ can borrow the separation of capture analysis from runtime layout without adopting Rust's borrow checker or adding a Rust implementation. The existing [closure semantics decision](vj-closure-and-managed-heap-decision-2026-09-28.md) supplies immutable value captures, shared mutable bindings, nested forwarding, and iteration identity. Its implementation claims describe the earlier replacement engine and do not prove C++ product support.

## C++ implementation sequence and invariants

1. Publish precise callable and capture types from the checked source owner. Unresolved capture types are errors; integer or Any fallbacks are forbidden.
2. Lower each lexical captured binding to a typed environment slot. Immutable values are captured after evaluating their source load. Mutable bindings use one shared cell visible to creator and sibling closures; never retain a stack address.
3. Own the versioned capture tables in the program set. All A–E selectors consume the same checked metadata. Validate target signature, capture count, order, type, mode, and bounds before execution.
4. Root retained environments across returns, handler storage, async suspension, collection, and cancellation. Validate generation and owning program before invocation. An external callback cannot outlive its scheduler or program.
5. Reject malformed layouts and missing captures before publication. Failed construction must not expose a partially initialized callable. Keep unsupported paths explicit until their acceptance gates pass.

Acceptance requires ordinary-source escaping, shared mutation, sibling and nested closures, loop capture identity, record/String/Bytes captures, async suspension, collection, and failure cases. Then execute the actual VJBlog route factory and connect real HTTP I/O. Backend-only fixtures cannot qualify complete application startup or throughput. Every A–E performance metric remains Unknown. No Rust source, FFI, Cargo, or Rust build path changes are authorized.
