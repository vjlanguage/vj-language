# Interactive submissions on the checked C++ execution owner

Status: proposed implementation contract after the source audit. This is not an implemented REPL or debugger, and it makes no performance claim. The provider-pinned comparison still owns its frozen source inputs. This design addresses the confirmed legacy REPL execution boundary without introducing another runtime.

## Mature mechanisms and their fit

Roslyn represents a continuation as a script linked to its preceding submission. Running from an existing state validates that relationship, constructs the current executor, and carries execution state forward; its `ScriptState` exposes continuation separately from compilation. This separates compilation history from persistent runtime state. See the official [Script source](https://github.com/dotnet/roslyn/blob/main/src/Scripting/Core/Script.cs) and [ScriptState source](https://github.com/dotnet/roslyn/blob/main/src/Scripting/Core/ScriptState.cs), inspected on 2026-10-05. Retaining submission history and execution storage has a memory cost. VJ should adopt the separation and checked continuation boundary; it does not need a .NET assembly or the CLR.

LLVM ORC groups code resources under explicit trackers and supports removing those groups or clearing a JIT symbol domain. See the official [ORC design](https://llvm.org/docs/ORCv2.html#how-to-remove-code), inspected on 2026-10-05. Removal support is useful for cancellation and session teardown. It does not itself prove that VJ closures or active tasks no longer reference that code. VJ must retain its own lifetime proof before retiring any accepted backend handle.

The following choices are VJ design decisions inferred from these mechanisms and the existing checked owner, not claims that another language implements VJ semantics.

## Existing owner and new frontend boundary

`CheckedSourceSession` already owns an accepted declaration index, stable execution slots, and `ExecutionSession`. Its `prepare` operation requires a live session on its owner thread and refuses submission while hosts are driving. The candidate declaration set, slots, layouts, hosts, and backend catalogue remain private until commit. Its read view retains accepted source ownership.

The interactive frontend should own parsing and semantic context for submissions; the engine should own runtime globals, tasks, values, and resources. Reuse these existing boundaries. Do not recreate a VM per line, concatenate and rerun prior effects, lower to legacy bytecode, or hide execution behind a compatibility adapter.

## Contract

1. **Persistent domain.** One interactive session has one declaration domain and one execution owner. Submitted source buffers, arenas, type contexts, and imported graphs remain alive while accepted declarations or backend code reference them. The frontend never hands the engine dangling compiler storage.
2. **Full admission.** Parse the candidate with the product parser. Resolve references against the accepted declaration view and the candidate declarations. Check every candidate body and newly imported transitive graph before publication or effects. Previously accepted immutable declarations are referenced, not re-executed.
3. **Candidate visibility.** The candidate sees prior accepted bindings plus its own declarations. Prior accepted code keeps its bound identities. Duplicate declarations in the same domain are rejected in the initial contract; runtime reassignment of an existing mutable global is distinct from redeclaration. This is the selected initial frontend policy: use one declaration scope per interactive domain, permit updates to existing mutable values, and use reset for a fresh declaration domain. It avoids changing old closure bindings through name lookup. Versioned cross-submission shadowing is a separate possible design, not an implicit compatibility requirement or a reason to ask for routine engineering approval. The implementation must test and document this policy explicitly.
4. **Atomic publication.** Build the checked submission against the live session. Commit declarations, slots, layouts, host bindings, and the backend catalogue together, then run its entry once. Syntax, semantic, unsupported-lowering, or pre-publication allocation failure leaves the accepted declaration view and runtime globals unchanged.
5. **Runtime failure.** Publication and execution are separate. An accepted submission that fails during execution remains admitted. Effects already performed are not rolled back. Report failure, retire its failed task roots, and preserve previously initialized globals. A new global whose initializer failed must not become silently readable as an ordinary zero value; represent initialization state and reject reads until a defined successful initialization path exists.
6. **Serialized ownership.** Admission, commit, execution, and close occur on the owner thread. While a submission is running, concurrent submission is refused or queued by the product frontend; it never races the engine's catalogue or heap. Cancellation follows the shared task lifecycle.
7. **Session close/reset.** Stop submissions, cancel and join owned tasks/services, release runtime roots and host capabilities, retire backend handles, then release accepted compiler storage. Reset starts a fresh domain. External file/database effects remain external effects.
8. **Source mapping.** Give each submission a stable source identity and keep original spans. An internally generated checked entry may execute top-level statements, but diagnostics must point to user source and existing language semantics must decide which declarations are globals. No textual replay wrapper may repeat earlier initializers.
9. **Debug transport.** DAP requests are copied into an owner-thread control queue. Inspection returns owned snapshots at scheduler safe points; the transport does not dereference live heap/frame pointers from another thread. Program output uses a separate sink from DAP protocol output. This contract does not yet specify the backend pause/deoptimization implementation.

## Implementation sequence and evidence

First establish incremental semantic import of the accepted declaration view and compiler-storage ownership. Then connect prepared submissions to the existing checked owner and replace the REPL execution routine. Introduce global initialization state at its owning boundary if the current runtime cannot represent failed initialization. Finally add checked frame observability and an owner-thread debugger control surface; retain the DAP protocol only as transport.

Required regression behaviors include: a definition used in a later submission; mutable global updates without re-running old effects; closures retaining earlier binding identities; forward references within one submission; recursive aliases and nominal types; invalid unused bodies rejected before effects; duplicate declarations rejected without publication; failed allocation/admission preserving previous state; runtime failure with earlier effects retained and failed initialization unreadable; ordinary HTTP/filesystem/SQLite task cleanup; reset and close after failure; cross-thread submission rejection; and source spans across submissions.

Debugger acceptance additionally needs actual stop/step/resume and variable inspection on the checked engine, including asynchronous tasks, native-code policy, cancellation, and teardown. Starting the DAP server is insufficient. No default-product switch occurs merely because this design exists.

## Product and performance disposition

This is engine/product integration for backend and automation diagnosis. It adds no unrelated language feature or standard-library redesign. An agent should be able to inspect a submission's admission result, runtime failure, source span, and resource state without inferring which runtime ran it.

The expected benefit is consistent persistent state and removal of the legacy interactive execution owner. The complexity cost is incremental name/type binding, initialization state, and debugger observability. Ordinary service startup and throughput gains are unknown; the interactive work must not be presented as fixing the measured per-request CPU gap. That gap still needs CPU profiling on the ordinary product path.
