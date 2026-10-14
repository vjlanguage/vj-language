# Typed Product Session Ownership

Status: ordinary facade migrated and fixed-workload correctness-qualified; full feature and performance acceptance remain open.

Earlier integration checkpoints below describe their own source generations. The ordinary facade replacement checkpoint at the end supersedes their statements that the facade still used the predecessor owner.

## Cause and boundary

The ordinary facade still constructs `CheckedProgramSession`, which copies checked
function tables and binds their type and aggregate operands to scalar runtime
registries. The replacement preserves canonical component layouts throughout
execution. Before this ownership change, its source probe constructed the kernel
and transport itself, without a reusable product owner. `ComponentHttpService`
also closed its borrowed kernel during destruction, coupling service and language
session lifetimes. Those integration defects are now corrected; they are not
attribution of the whole measured CPU gap.

A product session owns one immutable component program and one execution kernel.
Creation performs admission and binding without running source or opening a
native loop. Each serialized drive owns its loop and registered services. Multiple
idle product sessions can therefore coexist on one thread. Native producers must
stop using a drive's loop before its destruction. Results retain typed frames and
their heap authority; aggregates are never squeezed into a scalar payload.

[libuv's loop contract](https://docs.libuv.org/en/v1.x/loop.html) separates loop
initialization, non-reentrant driving and retirement after handles and requests
have closed. VJ applies that lifetime distinction to its existing native loop;
it does not introduce libuv as a second transport. Recreating an idle drive has
a cost, which must be measured during eventual product qualification.

## Invariants and failure policy

- Full static checking remains upstream of immutable program publication.
- First execution runs the admitted entry and all initializers once. Later
  submissions run admitted, ordinary zero-argument functions without replaying
  initializers. Globals, heap and native environment persist.
- Admission rejection and foreign-thread calls leave the session and outputs
  unchanged. Runtime failure is terminal; there is no transaction for arbitrary
  mutations or external effects and no implicit retry after partial execution.
- One drive owns the kernel driver lease. Transport callbacks publish work;
  they never execute source or enter the loop recursively.
- Retiring a settled HTTP service releases its transport, callback sink and
  driver, preserving a ready kernel. Abandoning active execution aborts the
  kernel and joins producers before loop retirement.
- Shutdown is explicit and idempotent. Externally retained typed results remain
  rooted after subsequent drives and session close.

## Migration and acceptance

First move the complete-source correctness entry onto this owner and test
interleaved sessions, repeated submissions, initialization, invalid calls,
terminal failures, retained managed results and HTTP retirement. Validate native
task execution and complete telemetry source behavior under the same owner.
Then reconcile the public result ABI and remaining host contracts before replacing
the ordinary facade. Do not add a boxed fallback or application-based selector.
Only fresh ordinary source/artifact acquisitions can establish startup or runtime
gains. Expected gain from this ownership step alone is unknown.

Placement: product lifecycle, not a new language feature. Backend and automation
benefit from predictable persistent state and resource retirement. Agents receive
one explicit owner and terminal failure contract. Complexity is one scoped drive
around the existing kernel and services; the duplicated source-probe bootstrap
is removed.

## Result boundary contract

The legacy public session API returns a tag and a single payload word, borrowing
managed results from the session. That interface cannot carry the replacement's
inline record or tagged variant components and their exact checked shape. A
product result must therefore be a retained, read-only value owner, not a repacked
`VjValue` or a second boxed heap.

[V8's embedding guide](https://v8.dev/docs/embed) distinguishes scoped and
persistent handles so that collection cannot invalidate externally retained
values. [Lua's C API contract](https://www.lua.org/manual/5.4/manual.html#4.1)
keeps host access under the VM's value and lifetime rules. VJ adopts explicit
retained roots and owner-thread access while retaining its canonical inline
representation. It does not adopt either language's object representation.

`ComponentProductResult` owns a private rooted value, retains the exact
logical function result identity and exposes read-only component words and
immutable type/layout metadata. It does not expose the mutable completion frame
or permit construction by an embedder. Scalar extraction is explicit and rejects
records, variants and references; empty records remain distinct from Void.
Full-width integer and floating-point bits must be preserved. String inspection
uses the retained heap authority; optional/tagged values keep their complete
components. Result moves and final retirement obey the execution owner-thread
contract. A moved-from result is invalid and must reject access.

The current internal completion retains its entire finished activation. Escaping
that frame into a persistent product result also retains unrelated temporaries
and captures, even when the returned value is only one String. The sealed result
instead copies only its declared component range into a private registered frame.
Reference backings are shared under their existing authority; no deep clone or
second heap is introduced. The original frame stays rooted until publication
finishes, and the private result root is attached before it retires. Allocation
or transfer failure retires the candidate without an unrooted interval. This is
the counterpart of V8's escaping handle lifetime, applied to VJ's typed layouts.

Record fields, active alternatives and array indices can be inspected through
checked paths. Out-of-bounds and inactive alternatives are rejected. Borrowed
read-only ranges require the result to remain alive; live array backings are
immutable. Native capabilities remain opaque. Result retention may keep the
underlying heap domain alive and must be released on the owner thread.

The kernel's internal completion remains available to execution diagnostics;
the product owner returns only the sealed result. Admission checks authenticate
the declared result shape against the completed frame before publication. Failure
leaves no partial product result. This is the target product result boundary;
the ordinary facade's signatures must be replaced at cutover after host/lifecycle
gates, without adding a permanent boxed adapter or execution selector.

Required gates include scalar/managed/inline/zero-sized results, nominal identity,
foreign-thread and moved-from access, initializer-once submissions, collection,
session closure and destruction, and failure before result publication. This
boundary is required for general product correctness; its isolated performance
benefit is unknown.

### Result implementation and root-retention evidence

The sealed result and scoped escape are implemented. The product owner and
complete-source correctness entry return this boundary; the kernel's internal
diagnostic completion remains separate. The ordinary facade still returns its
legacy scalar pair and has not switched execution owners.

The final result acquisition at
`../plan/evidence/component-product-result-1791566756646233000/` passed all 24
ASan/UBSan and TSan compilation/execution commands, with 169 primary source hashes
unchanged during acquisition. The result suite covers Int64 minimum, Bool, Void,
zero-word nominal records, two-word records, three-word signed-tag variants,
present/absent nullable integers, arrays of records, nested NUL-containing Strings,
foreign-thread/moved-from access, session destruction and Float/negative-zero bits
produced by the typed JSON path. Invalid bounds and inactive alternatives fail.
The session suite retains its first String across 32 later JSON submissions with
only four heap entries available. Bootstrap allocation-failure retirement remains
covered by its 64 one-shot budgets.

Two earlier acquisitions remain rejected: the first fixture declared an undefined
SSA slot; the second used a host-contract type ordinal in the optional intrinsic's
different encoding namespace. Both failed admission, and only the fixtures were
corrected. Semantic/type admission was not relaxed.

The control at
`../plan/evidence/component-result-retention-control-1791566969917968000/`
passed eight commands. A generated header removes only result-range evacuation,
retaining the whole original activation under the same result API, execution and
four-entry JSON fixture. It fails the first later submission with `typed heap
entry limit reached`; the implemented range-root version completes all 32 and
retains its first String after owner destruction. This is a counterfactual of
root lifetime correctness, not a predecessor ordinary-product benchmark or a CPU
improvement claim. The same acquisition passes the existing clock suite under
ASan/UBSan and TSan using the sealed result owner. Borrowed native objects retain
their authenticated parent identities until control retirement. C++ review
approved the production boundary and corrected fixtures.

The fresh guarded frontend build at
`../plan/evidence/component-result-source-1791566968720430000/` passes with
7,741 primary source hashes unchanged during acquisition. Clock and filesystem
source programs return 42, the existing frontend regression passes, and the
complete telemetry source passes all 26 response contracts, returns 0 and exits
normally after SIGTERM and explicit product close. A prior build-only generation
is retained separately and supplies no current correctness or performance claim.
Ordinary CLI, artifacts, database/remaining host coverage and comparative metrics
remain unqualified for this generation.

All six result/control/build acquisitions are terminal. Source archives, product
identities, raw logs, supplemental control sources and compressed generated-file
inventories were verified before retiring 372,817,569 bytes of generated products.
The control's borrowed native object identities were checked while their parent
products remained live; the parent was retired last. Accepted and rejected
evidence remains independent of generated storage.

## Implementation checkpoint

`ComponentProductSession` now owns the immutable component program and kernel.
Complete-source correctness execution uses it instead of constructing its own
HTTP/non-HTTP drive. `ComponentHttpService` retires its borrowed driver and
transport without unconditionally closing a settled kernel. Active abandonment
still invokes the driver's existing abort/join boundary. The obsolete service
commit flag was removed.

The initial acquisition at
`../plan/evidence/component-product-session-1791565513537340000/` passed 32
warning-as-error ASan/UBSan and TSan compilation/execution commands, with 167
primary input hashes unchanged during acquisition. It covers HTTP, native tasks,
clocks and the product owner. The later test-only rebinding/OOM acquisition at
`../plan/evidence/component-product-rebinding-1791565738521978000/` passed all
20 commands and unchanged 167 hashes. Tests cover two idle sessions created on
one thread, 24 interleaved submissions, initializer state, rejected/foreign calls,
terminal uninitialized-global failure, retained String results after 32 further
drives and close, Bool results, repeated native timers, 24 HTTP-contract service
bindings and 64 one-shot allocation failure budgets. Allocation tests validate
retirement; they do not prove successful retry after failure. Read-only C++ review
approved the implementation and enhanced tests.

The guarded ReleaseFast frontend integration build at
`../plan/evidence/component-product-source-1791565527861776000/` passed with
7,739 primary source hashes unchanged during acquisition. Complete checked clock
and asynchronous filesystem sources returned 42; the existing frontend regression
executable passed. The complete telemetry application passed all 26 fixed response
contracts, exited normally after SIGTERM, returned 0 and explicitly closed its
product owner. These are correctness probes, not ordinary CLI performance results.
An initial collector assumed the wrong executable directory; no executable was
launched, the failure is retained as terminal, and the corrected collector selects
the unique authenticated binary from the build product inventory.

The ordinary facade still uses `CheckedProgramSession`. Public managed-result
representation and remaining typed host coverage must be reconciled before a
complete cutover. No new startup, CPU, throughput, p95 or RSS result is claimed.

All three acquisitions are terminal. Their source archive bytes, product
identities, logs and compressed generated-file inventories were verified before
retiring 268,776,382 bytes of experiment products. Correctness records, including
the rejected collector attempt, remain under the evidence directories. Storage
closeout receipts confirm the generated directories no longer exist.


## Output contract before ordinary cutover

Status: stdout Host implemented; normal and full-source correctness accepted.

`WriteStdout` is an admitted `String -> Void` effect. Product creation borrows a
non-null `FILE*`, defaulting to stdout, and passes it unchanged through execution
to Host binding. The embedder retains stream ownership and must keep it open for
all drives; neither shutdown nor destruction closes it. Sessions can bind different
streams without process-global reassignment. Source effects still start only after
upstream full static admission and explicit execution.

[Go's Writer contract](https://pkg.go.dev/io#Writer) treats byte counts and failures
as observable, and does not permit retaining the supplied byte slice.
[Lua's file write contract](https://www.lua.org/manual/5.4/manual.html#pdf-file:write)
separates writes, flushing and explicit file ownership. The applicable mechanism
is explicit output lifetime and checked native I/O, not either VM's value model.
The C++ native write primitive borrows immutable String bytes for one synchronous
operation, loops on positive short writes, rejects zero/error, and flushes before
successful effect acknowledgement. Its successful path requires no managed
allocation or boxed conversion. The old scalar caller delegates only native byte
I/O to the same primitive while replacement passes canonical String bytes.

The retained compatibility contract flushes each Host call, including an empty
String. This can block and adds per-call cost; changing to asynchronous or buffered
language semantics requires separate evidence and design. No performance benefit
is claimed. Partial external output cannot be rolled back; failure faults execution
and must never retry the source effect implicitly. All fallible operand validation
precedes the first byte; acknowledgement after a successful effect cannot allocate.
No newline, encoding conversion or C-string termination is added.

Acceptance covers direct/indirect typed calls, NUL and UTF-8 bytes, empty and long
writes, initializer-once and later submissions, independent borrowed streams,
foreign-thread rejection without output, runtime write/flush failure, terminal
failure, and caller usability after session shutdown. Placement is the existing
stdlib Host/runtime boundary, not a new core-language feature. Backend/automation
logs retain exact bytes and failures; agents see one ownership and error contract.


### Output implementation and accepted evidence

`ComponentProductSession::create` now forwards a borrowed output stream through
execution creation into Host binding. `WriteStdout` consumes canonical String
bytes directly under `complete_effect`, and the previous scalar Host delegates
its byte I/O to the same `native_write_stdout` primitive.

`component-stdout-full-source-1791576876726665000` passed a guarded frontend build
and six complete checked-source executions: database lifecycle and stdout cases
in both product and kernel modes. `componentStdout.vj` imports `std.io`, returns
zero and writes exact NUL-containing bytes. This remains a correctness entry,
not ordinary CLI acceptance or performance evidence.

`component-stdout-final-regression-1791577131134302000` passed compilation and all
four final normal suites: stdout, native-callable, Host executor and product
session. The one changed native-callable fixture was freshly compiled; unchanged
native objects and the other three executables were authenticated against their
producer. The stdout suite exercises two independent streams, initializer-once,
25 interleaved drives, foreign-thread rejection, empty and 100,000-byte output,
exact NUL/UTF-8 bytes, caller use after close, and terminal write/flush failures.
The macOS flush-failure test keeps its C stdio buffer alive until fclose.

Rejected acquisitions remain retained. The first new fixture used the wrong
Scalar accessor and failed compilation. The expanded regression then exposed an
old native-callable test indexing an unreturned slot after close. A diagnostic
rebuild (`component-native-callable-root-diagnostic-1791577007384115000`) safely
observes the exact uninitialized-slot rejection instead of indexing an empty
span. That fixture now returns a declared record containing the String and native
callable and verifies retained callable authority after close. Its negative case
still targets the actual direct call instruction. Root pruning was not relaxed.

The ordinary facade is unchanged. Missing Host and public result ABI contracts
must be reconciled before cutover; whole-product startup and runtime metrics for
this replacement remain unknown.


`component-stdout-sanitized-1791577111288506000` passed all three ASan/UBSan
regression executables: typed stdout, native-callable lifetime and predecessor
value-store stdout. C and C++ native libraries were rebuilt with both sanitizers;
primary source hashes stayed unchanged throughout acquisition. No comparative
performance or TSan acceptance is inferred from this run.

All seven output acquisitions are terminal. Accepted and rejected source, logs,
recipes and identities remain archived. Generated inventories and source bytes
were verified, borrowed consumers were retired before producers, and
322,756,760 bytes of generated experiment products were released.


## Ordinary facade replacement

Status: implementation plan; acceptance pending.

The remaining facade returns a scalar tag/payload pair and constructs
`CheckedProgramSession`. Its callers are the CLI's source/artifact/build-run
paths, source-owner transfer and product-owner tests. Replace that ABI atomically
with an opaque `VjCppProductResultOwner`. The result wrapper is allocated before
any execution effect and contains a moved sealed `ComponentProductResult` after
successful execution. Publication into the wrapper is noexcept. Read-only typed
inspection requires a retained wrapper on the common owner thread. The existing
canonical result API provides scalar, record, active variant and array access;
there is no new boxed representation or scalar payload adapter.

This follows V8's explicit retained-handle ownership and Lua's requirement that
embedding access remain under runtime lifetime rules, as cited above. An opaque
wrapper isolates CLI compilation from internal value storage; its allocation
and typed-frame evacuation are real costs to measure after cutover. CLI run has
always used execution status rather than the returned main integer as its process
exit code; the replacement preserves that rule and retains the typed result
through shutdown. Source ownership still transfers only after full static checks,
and all frontend owners retire before effects. Artifacts publish the same checked
source program and enter the same component freeze/kernel boundary.

The facade creates one component program and product session, propagates storage,
output and standalone shutdown policy, and uses no alternate execution selector.
Admission/foreign-thread/reentrant rejection does not run source. Runtime failure
is terminal; the predecessor's retry after a partially executed runtime failure
is explicitly removed. Result owners remain valid across submissions and session
close/destruction. Closing is explicit/idempotent and failure is observed before
publishing a one-shot result. The facade's entry path remains the admitted source
identity; filesystem directory Hosts require their own typed implementation and
must not silently derive a different entry directory.

Acceptance requires ordinary source, artifact and build-run commands for the
fixed output, clock, database and HTTP workloads, full checking before effects,
retained inline/managed results, initializer-once, interleaved sessions,
foreign-thread/reentrant rejection, invalid submissions, terminal runtime failure,
shutdown and failed publication. Missing operation/Host coverage is an execution
limitation and must be reported and repaired at its owner, not delegated to the
retired engine. The old owner may be removed from maintained production only once
these applicable gates pass; historical tests are evidence, not a fallback.


### Ordinary facade implementation checkpoint

The source/artifact/build-run CLI and source-owner transfer now use the opaque
retained result ABI and the canonical component owner. The publication slot is
allocated before effects; successful publication is a noexcept move. Facade busy
and thread guards cover trace callbacks, including close/submission reentry.
Directory Host snapshots retain the original source parent and captured working
directory, including artifact execution from a different generated-file location.

`component-ordinary-facade-1791577660009627000` passed four normal suites. The four
ASan/UBSan counterparts passed in
`component-ordinary-facade-sanitized-1791577920211416000`. The public-owner suite
covers 127 later submissions, initializer-once, independent sessions, retained
inline/NUL String results after 32 drives and owner destruction, foreign access,
trace reentry, pre-effect publication-slot allocation failure, and terminal runtime
failure. Source and artifact entry APIs no longer expose the predecessor payload.

The guarded `vj-compiler` ReleaseFast build in
`component-ordinary-cli-1791577766562262000` passed fifteen ordinary source/build/
artifact checks across stdout, directory identity, database lifecycle and clocks.
An invalid uncalled Bool-returning body declared as Int is rejected with the actual
return-type diagnostic, without executing the protected output effect.

Ordinary telemetry source and Node each pass 26 response status/body/header gates
and SIGTERM retirement in `component-ordinary-http-qualification-1791577919655486000`.
The ordinary produced artifact passes all 26 and retirement in
`component-ordinary-artifact-http-1791578019209377000`. The collector now recognizes
artifact lanes explicitly, authenticates their separate input identity and rejects
unknown lanes instead of silently launching Node. A rejected initial collector
used the wrong exported contract symbol before launching any application and is
retained separately. Read-only C++ and Python review approved the respective changes.

This is a fixed-workload integration checkpoint, not all-feature acceptance.
The old artifact suite still provides unmigrated crypto, Markdown, rate-limit,
array mutation and recursive-value behavioral evidence; complete canonical Host
coverage must be audited before removing that evidence owner. No old production
fallback remains in the facade. Fresh ordinary comparative measurements and
request-level cost attribution follow this checkpoint.

All facade/CLI, correctness, sustained and stack-diagnostic processes are terminal.
Independent sustained replay and seal preserve response evidence. The failed stack
diagnostic retains deadline and SIGTERM receipts without claiming stack attribution.
Borrowed observer, artifact and CLI products retired after their consumers, and
303,669,145 generated bytes were released. Source, logs, identities and compressed
inventories remain independent of generated storage. The current quantified
runtime gap is recorded in the performance scoreboard.
