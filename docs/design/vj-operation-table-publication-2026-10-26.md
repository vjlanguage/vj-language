# Operation-table publication and read ownership

## Evidence and scope

Native Linux x86 diagnostic40281710320 used immutable productd73d988b and the unchanged warmed POST8192-response,c16 workload. All12 closed cases and98304 complete response/header/database effects passed independent retained-data audit. The outer acquisition failed its16MiB diagnostic text limit and did not execute its final gate/source checks;it is diagnostic evidence,not a new performance acceptance result.

Independent sampling aggregation and process/thread lifetime audit bind65092 total samples and57087 samples in the12 application PIDs. Program main-thread user sample weight was92.17–92.82%. `ComponentOperationTable::ensure() const` contributed2.78–3.00% of each program process's sampled user weight;`compiler_rt.memset` contributed6.06–6.25% but has no caller stack and remains unattributed. Generated-code map symbols remain unresolved. These are inclusive sampled user weights,not exact load-window CPU percentages or predicted speedups.

The current table source SHA256ce6bda109e228df2dc85c86fc33de9d2853d6833b31bcffc9931011ae53b5a71 matches the original3867-input d73 inventory. Artifact hydration installs a lazy table in checked_component_program.hpp. Every operator[],data,begin and end calls ensure. Even after successful materialization,ensure copies a shared_ptr and enters call_once. Native canonical-operation checks can access that table multiple times per admitted instruction. The costs belong to immutable plan access,not to new type validation or host business work.

## Design comparison

- Eagerly restore all artifact tables: removes lazy reads but regresses cold startup and pays for unused functions. Rejected.
- Clear lazy_ after materialization: races with concurrent readers and can release captured frame/operand owners referenced by plans. Rejected.
- Cache a second operation view at every frame/native call site: broadens generation/lifetime state across multiple executors. Not selected for this measured owner-local cost.
- Retain one table-owned lazy state, with an acquire publication check and outlined once-only slow path: selected. The table is move-only and no API shares the state,so unique ownership expresses its actual lifetime without per-read reference-count traffic.

Go sync.Once uses a compact atomic completion read and outlined slow path;its documentation explicitly rejects publishing completion before initialization returns. Rust OnceLock checks publication before lending its stored value. LLVM libc++ call_once already uses an acquire read of its internal completed flag;VJ's extra per-access shared_ptr ownership and large inline closure wrapper are unnecessary. VJ retains std::call_once for first initialization and exception retry;it does not copy Go's panic-as-complete behavior.

Primary references:
- https://go.dev/src/sync/once.go
- https://raw.githubusercontent.com/rust-lang/rust/master/library/std/src/sync/once_lock.rs
- https://raw.githubusercontent.com/llvm/llvm-project/main/libcxx/include/__mutex/once_flag.h

## Boundaries and invariants before implementation

One move-only ComponentOperationTable owns its optional LazyState and operation vector. The checked program/function lease must outlive every table read. Builder methods,set_lazy,moves and destruction require exclusive ownership and never overlap readers. This is the existing publication boundary,not a new lifetime exemption. Retain the materializer closure for the table lifetime because its captured normalized operations/frame can back spans in published plans.

LazyState contains an initially false atomic publication flag and one once_flag. The slow path builds a temporary vector,checks exact expected size,moves it into values_,then release-publishes readiness. A fast reader uses acquire before touching the vector. A reader entering slow initialization before publication waits through std::call_once. Failed callbacks or size checks leave readiness false and preserve standard retry semantics;partially built vectors are never published. An empty lazy table still initializes exactly once. Eager tables retain their direct vector path.

Do not reset a live lazy owner,change canonical plan pointer/generation checks,alter allocation/root metadata,skip checked fallback,or change cancellation/host-effect/GC semantics. First materialization retains its existing synchronous failure boundary. Native and checked callers continue to use the same operation objects. No serialized format,public ABI,tier selector or alternate runtime is added.

Migration changes the private table implementation only. Existing artifacts are rehydrated through the same checked contract;any rebuilt product receives a new producer identity and requires renewed full native correctness before Node performance comparisons. Prior d73 measurements remain historical baseline evidence for their exact source. Do not relabel them as candidate performance.

## Acceptance and storage

Write container contract tests before changing implementation:deferred/eager reads,stable canonical addresses,simultaneous first readers,exception retry,size-mismatch retry,empty initialization,moves before/after publication and capture lifetime. Use barriers/latches rather than sleeps. Run through the guarded build graph in the existing target-specific cache/artifact namespace;add a maintained header-only operation-table test target. Local ARM/macOS tests and sanitizers establish only their own C++ owner scope,not Linux x86 runtime acceptance. No LLVM or whole-product rebuild is needed for these tests.

Retain exact commands,source hashes and test receipts outside caches. Use the shared architecture-specific build roots;new test products have a256MiB budget and are retired only after verification. No additional hosted CI or automatic retries are permitted while the user CI quota/spending boundary is unknown. Native Linux x86 correctness,matched CPU/p95 measurements and improvement/regression decisions remain unknown until independently verified. This optimization is not sufficient evidence that the2.135x CPU gap is closed.

Placement:private checked-runtime plan storage. Backend benefit:remove repeated ownership/publication work on ordinary admitted operations. Agent benefit:one explicit publication state and focused deterministic concurrency tests. Complexity cost:one atomic flag and one outlined initialization function;no new execution owner or compatibility layer.
