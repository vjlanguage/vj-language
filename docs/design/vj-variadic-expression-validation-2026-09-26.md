# Validate every call argument before IR generation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Reproduction and root cause

The current `vj run` accepts `print("value=" + 1)` and prints `value=1`.
The native build of the same source succeeds, but the executable interprets
the string pointer as an integer addition result and emits unrelated binary
memory. In a larger nominal-type fixture, LLVM verification rejects the same
shape as `add ptr, i64`. A typed local initializer containing the expression
is correctly rejected during semantic analysis. The inconsistency depends
on whether the invalid expression is nested in a variadic call argument.

`type_binary_result_impl` permits string addition only when both operands
are strings. `type_check_call_with_expected` skips the entire argument loop
when a variadic function has zero fixed parameters. Consequently the body
validator never visits an expression passed to `print`. The IR builder then
constructs `IR_ADD` using its left operand's string type, and LLVM receives
pointer and integer operands. The root cause is incomplete recursive semantic
validation of call arguments, not LLVM's verifier.

## Contract and implementation

Every call argument is an expression and must be semantically visited once,
including arguments to variadic, unknown, and FFI functions. Fixed parameters
use their declared expected type for checking. Variadic tail arguments are
checked without an expected type unless the variadic signature declares an
element type. A nested invalid expression rejects source compilation before
IR generation on both `vj run` and `vj build`. Valid explicit conversion,
such as `"value=" + string.str(1)`, remains available and must behave alike
in VM and native code.

The type checker owns this rule. The IR builder may enforce its existing
typed arithmetic invariant as an internal assertion or diagnostic, but it
must not perform an implicit conversion that contradicts the language type
rule. LLVM must only receive numeric `IR_ADD` operands or a lowered
string/string concatenation call. No native output is published after a
semantic failure.

This changes no ownership or thread boundary. The AST and type context live
for one compilation; argument validation must not materialize unrelated
function bodies. A failed argument leaves the compiler diagnostic and no
partial executable artifact. The existing linked image format needs no
migration because accepted source semantics do not change; invalid source
that previously escaped validation is rejected on recompilation.

## Acceptance

1. A focused negative source test rejects invalid arithmetic nested in a
   zero-fixed-parameter variadic call on both ordinary VM and native build.
2. A positive source test with explicit conversion has identical VM and
   native output and does not emit raw binary bytes.
3. The nominal declaration identity fixture uses valid source syntax and
   passes native compilation and execution, so it tests identity rather than
   an unrelated arithmetic error.
4. The compiler's focused semantic and IR tests pass. Ordinary startup and
   equivalent HTTP benchmarks remain separate gates; this correctness repair
   alone establishes no performance gain.

## September 26 implementation evidence

The type checker now visits every variadic tail argument, including a call
with zero fixed parameters. The new semantic regression passed in the focused
semantic analyzer suite (46/46). The ordinary cold `vj run` path and `vj build`
both reject `print("value=" + 1)` with an invalid-binary-operand diagnostic.
The valid explicit conversion prints `value=1` in both VM and native execution.
The nominal identity fixture now uses that valid conversion. Native compilation
succeeds, but its runtime identity assertion still fails because all four
declarations report type ID 15; that remaining native nominal-ID defect is
separate from the variadic argument validation fixed here.
