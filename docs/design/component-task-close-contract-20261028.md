# Shared Task close contract

Status: alias policy accepted; Task store operation and compiler/public API
integration implemented for the maintained aarch64 macOS source, checked-
program, and AOT lanes. Linux qualification and performance remain separate.

The user selected preservation of other Task aliases and await results, with
physical reclamation owned by GC. This supersedes any historical interpretation
of `close` as slot destruction or generation invalidation.

## Required behavior

- A pending Task cannot be closed as a terminal handle; return false without
  cancelling work, removing waiters, settling the Task, or changing its scope.
- A fulfilled, rejected, or cancelled Task accepts close and returns true.
  Repeating close is idempotent. The result, failure, and cancellation state stay
  available to every alias and future await.
- Close does not free a task slot or clear its retained result. A rooted alias
  remains valid. The existing joint collector retires the task only after it is
  unreachable from all root domains and execution owners.
- A foreign/stale handle remains an ownership error at the checked boundary.
  No raw integer, pointer, or name-based capability may impersonate a Task.
- Execute on the existing Task store owner thread. No new lock, cross-thread
  mutation, scheduler, cancellation scope, or value model is introduced.
- Source, checked artifact, AOT, and promoted execution share this operation.
  Native rejection resumes checked execution with the same retained Task.

## Current implementation gap

### Checked operation boundary

The compiler-private `_task_close` wrapper is lowered directly to the existing
`TaskClose` CFG opcode after validating its sealed `Task<T> -> bool` contract.
It is not retained as an ordinary generic callable and therefore does not
require a fabricated execution-instance identity. This closes the former
`direct CFG call lacks its sealed instance reference` failure at its owner
boundary.

Use one unary `TaskClose` CFG instruction: a concrete, nonnullable Task operand
and a Boolean result. Admission must check scalar storage, SSA dominance, and
the exact Task graph node; root liveness must retain the operand through the
instruction. Execution reads the existing Task store on its owner thread and
publishes the result only after successful handle validation. It neither
allocates nor changes Task state. A missing store or invalid handle fails the
frame. Native engines that do not implement this instruction must hand the
unchanged cursor to typed-slot execution. They must never treat close as a
constant or infer completion from heat/promotion state. Artifact decoding uses
the same admission checks; older readers reject unknown instruction identities.
Acceptance includes pending/terminal execution and rejection of forged storage,
undefined operands, and missing exact Task types, before source integration.

The checked operation passes `test-component-task-close -Doptimize=ReleaseFast`
on aarch64 macOS. Four malformed CFG cases are rejected; missing Task binding
fails without settling the Task; pending, terminal, repeated close, retained
result, and operand liveness controls pass. Native cases cross the existing
promotion threshold and assert both Native and CheckedLoopExecution scope
counts, proving native entry followed by checked execution. The test clock is
constant and provides no timing evidence. Scoped C++ review has no blocking
findings. Source lowering and the public library call now pass source,
checked-program, and AOT execution in the guarded generic-task suite. Full
lifecycle parity, Linux targets, and performance qualification remain pending.
Evidence: [checked Task close acquisition](../plan/evidence/aarch64-macos-task-close-cfg-20261028T1/result.json).

`ComponentTaskStore::close` now delegates to the existing owner-thread, busy,
tag, arena, slot, and generation checks. Its `optional<bool>` distinguishes a
pending Task (`false`) from an invalid operation (no value plus diagnostic).
It performs no mutation, allocation, cancellation, or root registration on the
valid path. The maintained `test-component-task-store` entry runs the alias,
settlement, collection, failure, and cyclic-reference regression suite and is
also included in scheduler and GC aggregates.

The first ReleaseFast acquisition exposed an existing test-owner defect:
standard `assert` removed fixture mutations under `NDEBUG`. The suite now uses
the project's always-evaluated `VJ_TEST_REQUIRE`, matching maintained scheduler
tests. That failed acquisition is not runtime acceptance.

The public wrapper now takes `Task<T>` and references a compiler-private
`_task_close<T>(Task<T>) -> bool`. It is published only in the component
semantic prelude, has no compiler-host contract identity, and is lowered
directly to `TaskClose`. Its `SYMBOL_FLAG_COMPILER_PRIVATE` marker is checked
by semantic access, execution-instance discovery, and CFG lowering; the access
check additionally requires the authenticated intrinsic provider owner, so a
filesystem path merely ending in `/stdlib/std/task.vj` cannot forge ownership.
Execution-instance discovery explicitly excludes this private intrinsic
because it has no source declaration; ordinary functions continue to require
authenticated declaration identities. This keeps the
concrete completion shape in the checked type graph without introducing a
second dynamic-value representation or pretending every Task is `Task<void>`.

The maintained `test-component-task-generics` step now exercises the public
`std.task.close` wrapper from source, checked program, and AOT artifacts. The
fixture checks a retained awaited result and idempotent terminal close. The
same guarded aarch64 macOS acquisition passes; x86 correctness and ARM/Linux
performance remain separate, unclaimed evidence.

## Acceptance cases

### Generic completion inference prerequisite

The ordinary source probe `executableGenericRoots/taskForwarding.vj` fails
before execution: argument-driven generic binding descends through arrays,
functions, and references but not the compiler-owned Task constructor. Before
adding the public close operation, repair that existing inference owner.
For `Task<T>` matched against `Task<U>`, infer through the completion types using
the existing binding policy; final assignability still checks the complete Task
type. Do not unwrap a non-Task argument or weaken Task invariance. Generic
forwarding must preserve outer declaration variables and each concrete instance.

This follows structural type-equation decomposition described in the
[Go type inference specification](https://go.dev/ref/spec#Type_inference), while
retaining VJ's existing binding and compatibility rules. It adds no runtime
allocation, owner, root, scheduler state, or fallback rule. Errors remain in
semantic checking, before main and user-visible effects. Validate inferred and
explicit integer/string/void Task arguments, nested forwarding, repeated awaits,
and rejection of scalar arguments and incompatible explicit completion types.

The prerequisite now passes the guarded `test-component-task-generics
-Doptimize=ReleaseFast` suite on aarch64 macOS. The identical positive source
failed with producer `d68db867d01bbfeb59dbfe75ace4d570db96a5d1f9fe55f01cbff2a30d0c788d`
and succeeds with `a4f3d2d304edb684cb835c51e068fc412bf1a209892faf03062bc64f1b705f36`.
Source, program, and AOT runs pass; traces authenticate artifact loading and
AOT native-image decoding. Three uncalled invalid bodies reject scalar,
string-completion, and numeric-widening arguments before main. Scoped C++
review found no blocking issue. This is not public-close or Linux acceptance.
Evidence: [Task generic inference acquisition](../plan/evidence/aarch64-macos-task-generic-boundary-20261028T2/acceptance.json).

Pending close followed by normal settlement; terminal close followed by await
through two aliases; repeated close; fulfilled/rejected/cancelled outcomes;
collection with a rooted alias; collection after all aliases are gone; stale and
foreign owner rejection; source/program/AOT parity; cancellation and shutdown
with a close operation in flight. Package compilation alone is insufficient.

Placement is the compiler-owned Task operation plus the existing Task store and
collector contracts. This supports backend lifecycle correctness and gives
agents deterministic, auditable behavior without resurrecting legacy handles.
