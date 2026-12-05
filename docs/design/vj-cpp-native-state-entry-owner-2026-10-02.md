# Authenticated Strategy Program State Entry

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Date: 2026-10-02. Status: strategy-entry owner implemented and accepted.
C++ only. This entry-owner integration authenticates program state before native globals, captures, and resumable execution. Later records establish selected global operations; this record does not qualify every operation or backend.

The typed compiled program issues its owning immutable layout reference. Product
strategy creation consumes that reference after typed program validation, rather
than inventing a second type/identity table. StrategyCallExecutor retains the
reference for its own lifetime, authenticates ProgramInstance and both arenas
before function admission, compilation, root enumeration or host execution, and
rejects absent/foreign state with FAILED rather than FALLBACK. The previously
discarded program_instance argument is now consumed and validated. Mutable instances remain isolated; backends cannot
substitute anonymous state or recreate globals at function entry.

The strategy constructor also verifies the provided layout against the program's
global descriptor count/types. Invalid publication leaves every function
ineligible and dispatch fails; it must not read a missing descriptor table.
The product checks explicit publication validity before installing eligibility,
so failed binding cannot silently become checked-only execution. Validity is
distinct from a valid strategy having no supported functions.
Product destruction destroys the strategy before the typed owner because native
compilation borrows the source program and its checked tables. Shared layout
ownership does not extend the lifetime of those function bodies.

This component does not change C ABI/native frame layout, native global opcode
admission, async policy or Rust. Later native-baseline/AOT work qualifies synchronous
scalar globals; function/Task globals and tiered/trace admission remain separate. There is no legacy constructor overload or null
state compatibility path. Standalone component callers explicitly own layouts
and instances, including empty layouts; identity remains mandatory.

Acceptance: valid state, same-layout isolated instances, null/identical-types
foreign layout, each wrong arena, invalid descriptor publication, failures before
host/root/compile effects and preserved results. Validate all five backend flags,
ordinary module/uncalled-body checks and retained-product equivalent controls.
Expected speedup is unknown; authentication is a correctness prerequisite, not a
claimed explanation of request CPU. Existing common-state/frame mechanisms are
compared in the full execution-state contract; this implementation supplies the
missing common entry authentication before expanding execution coverage.

## Acceptance

[Five-strategy results and retained AOT control](vj-cpp-native-state-entry-five-result-2026-10-02.md)
record correctness acceptance and no established speedup. Native-baseline and AOT scalar global generation has a later component qualification; this state-entry record does not qualify every backend or global value kind.
