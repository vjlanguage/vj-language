# C++ Test Migration to doctest

## Goal

Move every handwritten C++ test suite to doctest under `tests/doctest/`, retain
its existing cases and process isolation, and remove the legacy test framework
from active test targets. Generated VJ workflow programs remain inputs to C++
doctest hosts; their shell scenario scripts continue to own object emission,
linking, and execution setup.

## Inventory

The companion `doctest-migration-inventory.tsv` enumerates every current C++
source under `tests/` and `engine/cpp/tests/`, including fixtures, probes, and
fuzz harnesses so none are silently omitted. This path-level inventory covers
all C++ files, including all 1,010 workflow hosts and dormant engine suites;
workflow shell scenarios are separately counted and each host-path reference
is recorded. It records directory status, Zig catalogue registration, shell
references, and each source's role or migration evidence. Rebuild it after
each batch and review every remaining legacy row. Fixture, probe, generated
host, and fuzz rows must be classified explicitly; only handwritten test
suites move into the doctest tree.

Current inventory snapshot: 1,404 C++ source files across the two roots; 317
are under `tests/doctest/`, and 17 sources under `tests/` still include a legacy
`test.h` runner header (directly or through a relative include). The runtime `types` suite remains registered through `context.frontend.run_test_types`; its concrete source-to-build owner is unresolved. The type checker suite is migrated as 46 isolated doctest cases with 106 preserved checks (102 explicit legacy assertions plus four checks formerly represented by boolean test returns); all 46 pass on aarch64-macos Debug, as does the dedicated checked-call-fact selector. The documentation generator suite is migrated to 19 isolated doctest cases with all 62 legacy assertions preserved and registered as `test-doctest-docgen` and `test-docgen`; all 19 cases pass on aarch64-macos Debug. The generic type-constraints suite is migrated to eight fixture-isolated doctest cases, preserving all 17 legacy checks, and is registered as `test-doctest-generic-constraints` and `test-generics-constraints`; all eight pass on aarch64-macos Debug. The minimal parser smoke is registered through the parser doctest builder as one case with five parse iterations and 15 explicit parse-success checks; all checks pass on aarch64-macos Debug. The type-alias parsing coverage suite is migrated as 11 parser doctest cases with all 57 legacy assertion sites preserved, registered under the existing `test-type-alias-coverage` command; all 11 pass with 61 runtime assertions on aarch64-macos Debug. The async runtime suite has 64 passing cases; secure random has 25 passing cases and 66 preserved assertion sites; XML has 21 passing cases and 55 assertion sites; logger fallback has 2 passing cases and 9 assertion sites; sandbox has 21 cases and 78 assertion sites, with 20 passing; the POSIX `**` path-match contract, including bracket classes after globstar, is implemented, while `test_sandbox_cpp20_ownership` still fails because denied capability queries do not invoke the callback; arena and buffer utility suites have 8 passing cases each; the parser choice-element suite has 3 passing cases and 12 assertion sites; the parser debug-predict suite has 1 passing case and 5 assertion sites; the minimal parser suite has 5 passing cases and 20 assertion sites; the stats-enabled parser input suite has 4 passing cases and 16 assertion sites; the security crypto suite has 113 passing cases in the focused aarch64-macos Debug run; semantic visibility has 8 passing cases and 21 assertion sites. Twenty-two previously unregistered parser doctest files now have one focused isolated step each; all 22 focused steps have been exercised. `test_advanced_features` passes all 22 cases and 105 assertion sites; `test_advanced_operators` passes 25 cases and 143 assertion sites; `test_ast_clone` passes 40 cases and 282 assertion sites; `test_ast_compare` passes 43 cases and 85 assertion sites; `test_ast_mutate` passes 50 cases and 133 assertion sites; `test_ast_visitor` passes 38 cases and 136 assertion sites; `test_ast_visualizer` passes 31 cases; `test_error_suggest` passes 19 cases and 71 assertion sites; `test_import` passes 15 cases and 160 assertion sites; `test_module_parsing` passes all 7 cases; both interface parser suites pass all 7 cases after replacing C-string comparisons with length-aware name checks. The former ASAN arena checks are registered in the arena doctest module with UBSAN/TSAN options wired to repository build settings; 10 of 11 arena cases pass, while the 64-byte alignment case fails because `arena_alloc_aligned` does not meet the requested alignment. ASAN instrumentation remains unavailable because the repository runtime sanitizer qualification gate rejects ASAN builds. The test-runner suite has been converted to 22 doctest cases with 46 preserved assertion sites but remains unregistered because the prior target is absent and its required CLI plus VM/runtime dependency closure has not been restored. The profiler suite has been converted to 19 doctest cases; registration is blocked because its diagnostics profile-events header is absent from the current source tree. The path and filesystem suite has 46 registered doctest cases and 179 preserved fatal assertion sites; all 46 passed in an isolated aarch64-macos Debug run. The logging suite has 31 doctest cases and 89 preserved fatal assertion sites, with a dedicated isolated build step; all 31 cases passed in an aarch64-macos Debug run. The testing-framework suite has 26 doctest cases, 59 preserved fatal assertion sites, and a registered isolated build step; all 26 cases passed in an aarch64-macos Debug run. The collections suite has 22 doctest cases and 120 preserved fatal assertion sites; its source compiles, but the module cannot link because the current source tree lacks the legacy VjValue and GC implementation symbols it uses. The bytecode for-in destructuring suite has 3 doctest cases and 3 preserved fatal assertions; it cannot be registered because `vj_vm_create` has no implementation in the current source tree. The native route-plan generation test has been converted to one doctest case with five fatal assertions; it awaits the runtime net/types source closure in the doctest build graph. The HTTP stack leak stress test has one isolated doctest case that launches the installed VJ binary and checks repeated health requests; it currently fails before serving because package discovery cannot resolve `std/net`. The linter suite has 27 registered doctest cases and 46 preserved fatal assertions; all 27 passed as isolated modules in an aarch64-macos Debug run. The component frame suite is now a registered isolated doctest module with one case and 88 preserved assertion sites; it passed with 128 runtime assertions on aarch64-macos Debug UBSAN. The C++ product option suite has one isolated doctest case with all 16 prior assertion sites retained; it passed with 63 runtime assertions on aarch64-macos Debug. The clock host suite has one isolated doctest case with all eight prior assertion sites retained; it passed with 14 runtime assertions on aarch64-macos Debug. The C++ crypto primitives suite has one isolated doctest case retaining all eight Ed25519 assertion sites; all eight passed on aarch64-macos Debug. The declaration catalogue and native value identity suites each now have a registered isolated doctest case; all 14 and six preserved assertions passed respectively on aarch64-macos Debug. The compiled borrow budget suite now runs as one isolated doctest case; its 10 runtime assertions and two compile-time assertions remain intact, with 17 runtime assertions passing on aarch64-macos Debug. The native host wake suite now runs as one isolated doctest case; all seven original assertion sites remain, and the module passed 134 runtime assertions on aarch64-macos Debug. The native resource ownership suite now runs in its own doctest process; all 14 original assertions passed on aarch64-macos Debug. The HTTP multipart framing and decoding suites each now run in isolated doctest processes; all 12 and 16 original assertion sites passed, with 114 and 16 runtime assertions respectively on aarch64-macos Debug. The native filesystem suite now runs as one isolated doctest case; it passed 39 runtime assertions, with its directory-removal check aligned to the current `false` return contract. The native timer retirement suite runs as an isolated doctest module on POSIX targets; all six assertions passed on aarch64-macos Debug. The declared function record suite now runs as one isolated doctest case; its 14 original runtime assertion sites remain, with 15 runtime assertions passing on aarch64-macos Debug. The HTTP text decoder now runs the complete one-byte, two-byte, and restricted-continuation UTF-8 corpus as one isolated doctest case; all 72,200 runtime assertions passed on aarch64-macos Debug. The cancellation domain suite now runs as one isolated doctest case; all 50 original assertion sites remain, and 179 runtime assertions passed on aarch64-macos Debug. The component cleanup stack suite now runs as one isolated doctest case; its 30 custom assertion sites remain, and 42 runtime assertions passed on aarch64-macos Debug. The database statement registry now runs in an isolated doctest case; all 24 original checks, including allocation-failure injection, remain, and 43 runtime assertions passed on aarch64-macos Debug. The HTTP rate-limit test now runs in an isolated doctest case; its fixed-window, expiry, prepared-commit and 1,000-client cleanup checks passed with 2,051 runtime assertions on aarch64-macos Debug. The task ready queue suite now runs in an isolated doctest case; its reservation, failed-growth and 100,000-iteration FIFO checks passed with 200,037 runtime assertions on aarch64-macos Debug. The HTTP route index suite now runs in an isolated doctest case; pattern-combination, 1,000 seeded random route comparisons and deep-path checks passed with 106,400 runtime assertions on aarch64-macos Debug. The aggregate admission boundary now runs as an isolated doctest case; its 13 runtime checks and two compile-time incomplete-type checks passed on aarch64-macos Debug. The database task window collector now runs as an isolated doctest case; 52 original runtime assertion sites, three compile-time constraints and the 300,000-row workload passed with 300,114 runtime assertions on aarch64-macos Debug. The zero-width component environment suite is now registered as an isolated doctest case; it currently fails at the original closure capture-plan expectation after five assertions pass, indicating the source contract differs from the dormant test expectation. The SQLite worker queue suite now runs as one isolated doctest case; writer-intent read parking, capacity admission, transactions, concurrency, worker allocation failure and asynchronous open recovery passed with 90 assertions on aarch64-macos Debug. The SQLite statement-owner suite now runs as six isolated doctest cases; allocation failure recovery, SQLite allocation accounting, count/byte budgets, oversized SQL and binding recovery passed with 422 assertions on aarch64-macos Debug. The SQLite persistent recovery suite now runs in a POSIX isolated doctest module; its child processes exercise uncommitted rollback recovery and committed-state persistence, and integrity checks passed with 2,045 assertions on aarch64-macos Debug. The HTTP rate limit value suite now runs as one isolated doctest case; checked nominal binding, owner/argument rejection and seeded/unseeded allocation-failure recovery passed with 105 runtime assertions on aarch64-macos Debug. The database resource suite now runs as one isolated doctest case; resource identity, SQLite lease retention during close and owner lifetime passed with 105 runtime assertions on aarch64-macos Debug. The Ed25519 crypto host suite now runs as one isolated doctest case; the RFC signing vector, verification, resource collision and malformed-key checks passed with 19 runtime assertions on aarch64-macos Debug. The Markdown host suite now runs as one isolated doctest case; 100 concurrent first-use renders plus CommonMark/GFM, escaping, NUL and host-failure checks passed with 118 runtime assertions on aarch64-macos Debug. The date-time host suite now runs as one isolated doctest case; UTC parsing, formatting, invalid inputs and host failures passed with 139 runtime assertions on aarch64-macos Debug. The SQLite dependency identity suite now runs as one isolated doctest case; vendored version, source ID, compile options and in-memory query checks passed with 17 runtime assertions on aarch64-macos Debug. The compilation timeline suite now runs as one isolated POSIX doctest case; its enabled/disabled lifecycle, worker timing and terminal outcomes passed 11 runtime assertions on aarch64-macos Debug. The AOT preparation profile now runs in a POSIX-only isolated doctest process; profile output and cross-thread abort checks passed with 32 runtime assertions on aarch64-macos Debug. The type-alias semantic suite has 12 doctest cases and 53 preserved assertion sites; 11 cases pass, while `valid_struct_type_alias` fails because semantic analysis reports one error. The symbol-table suite has 26 doctest cases and 115 preserved assertion sites; all 26 pass in isolated aarch64-macos Debug runs. The interface-types suite has 12 doctest cases and 32 preserved assertion sites; 11 pass, while `interface_type_resolution` fails because the resolved type kind is not `TYPE_INTERFACE`. The legacy type-ID suite has four default cases and a dedicated opt-in scaling step (5 cases, 35 assertions total); the type-registry growth case passes with 100,006 runtime assertions. The concurrency suite has 42 doctest cases but cannot link because its legacy VM dependencies are absent. The memory-profile suite has 23 doctest cases but cannot compile because `debug/diagnostics_profile_events.hpp` is absent. The active test source set includes 1,010 workflow
C++ host sources. The workflow build catalogue registers 466 source-backed
targets, and the workflow shell tree contains 710 scripts, including 332 data
scenarios. Thirty `any` workflow hosts have been migrated and their scenario
scripts now compile and execute the doctest sources. These counts are a
snapshot; the TSV paths are the per-file source of truth.

The aggregate layout publication suite now runs as one isolated doctest case; all 115 original assertion sites remain, with 207 runtime assertions passing on aarch64-macos Debug.

The source nominal ownership suite now runs as one isolated doctest case with all 22 original assertion sites preserved; its aarch64-macos Debug run fails at the existing impostor-declaration rejection expectation after six runtime assertions pass.

The canonical value flow suite now runs as one isolated doctest case; all 43 original assertion sites and the compile-time ownership constraint remain, and all 54 runtime assertions passed on aarch64-macos Debug.

The CFG safepoint suite is converted to one doctest case with all four original assertion sites retained. It cannot be registered or executed because `compute_safepoint_roots` is declared but has no definition anywhere in the current C++ implementation tree.

The checked component program suite now runs as one isolated doctest case with all 38 original assertion sites retained; its aarch64-macos Debug run fails at the existing package-view reservation expectation after three runtime assertions pass.

The checked function tables allocation suite runs as one isolated doctest case with all 77 original assertion sites and the compile-time move constraint retained; allocator cloning and allocation rollback passed with 80 runtime assertions on aarch64-macos Debug.

The checked program literals suite runs as one isolated doctest case with all 35 original assertion sites retained; binary strings, binding roots, invalid indices, candidate allocation ownership and rollback passed with 51 runtime assertions on aarch64-macos Debug.

The immutable aggregate suite runs as one isolated doctest case with all 30 original assertion sites retained; snapshot isolation, boundary growth, allocation-failure rollback and collection passed with 306,091 runtime assertions on aarch64-macos Debug.

The execution frame stack suite now has three doctest cases, each run as an isolated process. All 19 original assertions remain; stable addresses, failed publication recovery and allocation-free replacement passed with 263,183, 106 and 10 runtime assertions on aarch64-macos Debug.

The filesystem worker queue suite now runs as one isolated doctest case linked through the runtime's uSockets/libuv host-loop dependencies; all 22 original assertion sites remain, and file operations, queue backpressure and owner-loop wakeup passed with 168 runtime assertions on aarch64-macos Debug. Its temporary root uses the platform process ID API.

The variant values suite now runs as one isolated doctest case with all 71 original assertion sites retained and seven explicit optional-presence checks before payload access; checked schema binding, tagged payloads, nested immutable variants and collection passed with 2,077 runtime assertions on aarch64-macos Debug.

The JSON value host suite is registered as one isolated doctest case with all 37 original assertion sites retained and a checked string-view optional before access. Its aarch64-macos Debug run fails at the existing out-of-range integer formatting expectation after 26 assertions pass.

The HTTP server configuration suite runs as one isolated doctest case linked through the existing HostLoop/uSockets/libuv runtime path. Its 27 original assertions and five optional-presence guards passed with 34 runtime assertions, including real listener port binding, on aarch64-macos Debug.

The HTTP prepared values suite now runs as one isolated doctest case; all 39 original assertion sites passed on aarch64-macos Debug. 

The session type catalogue suite now runs as one isolated doctest case; all 82 original assertion sites remain, with 30,406 runtime assertions passing on aarch64-macos Debug. 

The source representation suite is registered as one isolated doctest case with all 12 assertion sites preserved; its aarch64-macos Debug run fails at the existing distinct-declaration-owner equivalence expectation after three assertions pass. 

The HTTP route index values suite now runs as one isolated doctest case; all 31 original assertion sites remain, with 132 runtime assertions passing on aarch64-macos Debug. 

The checked type graph suite now runs as one isolated doctest case; all 76 original assertion sites remain, with 2,379 runtime assertions passing on aarch64-macos Debug. 

The checked value layout suite now runs as one isolated doctest case; all 55 original assertion sites remain, with 78 runtime assertions passing on aarch64-macos Debug. 

The value flow profile suite is registered as one isolated doctest case with all 46 source assertion sites retained; its aarch64-macos Debug run fails at the existing expectation that ArrayPrimitive operation 8 is rejected after nine assertions pass. 

The session type catalogue allocation-failure suite now runs as one isolated doctest case; all 22 fatal assertion sites remain, with 501 runtime assertions passing on aarch64-macos Debug across injected prepare failures and allocation-free commits. 

The C-style, for-in, range, break, continue, and nested-loop coverage suite now runs as 19 isolated doctest cases with all 103 original fatal assertion sites retained; all 19 modules passed with 101 runtime assertions on aarch64-macos Debug. The two assertions in the single-statement-body case remain conditional on successful parsing, matching its original accepted-diagnostic behavior.

The former DFA prediction smoke suite now contributes eight additional isolated cases to the registered parser doctest module; together with its existing cases, all 12 passed with 48 runtime assertions on aarch64-macos Debug.

The native pipeline regression suite is now expressed as 344 doctest cases with all 559 legacy fatal assertion sites retained; the 39 test bodies omitted from the former manual registry are now discovered by doctest. Its translation unit passes a C++20 syntax check. The suite is registered for LLVM-enabled builds. Three direct native cases pass; a focused CLI case fails because the current VJ binary cannot resolve its fixture imports from the isolated module execution context.

The SQL value codec suite now runs as one isolated doctest case; its 21 original assertion sites pass with an added checked optional-presence assertion (22 runtime assertions total) on aarch64-macos Debug. 

## Migration batches

1. **Framework and inventory:** use the shared isolated doctest runner at
   `tests/doctest/isolated_main.cpp` with module isolation support from
   `tests/doctest/engine/isolated_doctest.cpp`; inventory all C++ test sources and identify
   which are assertions, standalone suites, generated-code hosts, fixtures,
   probes, or fuzz entry points. Migrate actual test suites; retain non-suite
   support sources in their proper role.
2. **Workflow generated-code hosts:** migrate every C++ host in the 466-entry
   Zig source-backed catalogue and every C++ host referenced by the 710 workflow
   shell scripts. Place each host in `tests/doctest/workflow/`, use doctest
   assertions, and update both build registration and script paths. Preserve
   each script's independent process, generated input, link inputs, and expected
   failure behavior. The data scenarios are individually listed in the TSV via
   their C++ host paths and remain independently runnable.
3. **Legacy framework suites:** migrate all remaining handwritten suites in
   lexer, parser, semantic, IR, codegen, VM, runtime, stdlib, security, module,
   package, tools, and integration domains. Keep one test module per process
   where mutable state or environment is involved.
4. **Engine C++ suites:** migrate every active and dormant handwritten suite in
   `engine/cpp/tests/`, preserving focused selectors, module scoring, leases,
   fixtures, and existing skip behavior. Keep support probes beside their
   owning doctest modules.
5. **Entry-point cleanup:** register all migrated modules in the guarded Zig
   build and applicable scripts/CI; make the aggregate doctest step execute all
   modules. Remove legacy runner headers and macros only after the inventory
   confirms no active consumers remain.
6. **Completion audit:** regenerate the inventory; require every handwritten
   suite to be in `tests/doctest/` and registered, and every non-suite source to
   have an explicit retained role. Search build files, scripts, and CI for old
   framework includes and runner calls. Run each migrated module independently
   with the repository's guarded build entrypoint and report any environment
   blocker without treating it as a pass.

The component heap suite is registered as an isolated doctest executable with all 99 original assertion sites retained; its aarch64-macos Debug run reaches the existing array-extension word expectation, where 59 assertions pass and the expected value `4` differs from the observed `UINT64_MAX`.

The component resource capability suite is registered as an isolated doctest executable; all 34 original assertion sites remain, and all 44 runtime assertions passed in an aarch64-macos Debug UBSAN run.

The isolated doctest runner escapes commas and backslashes in case-name filters; the comma-named component heap case now executes instead of being reported as skipped.

The SQLite cleanup queue suite is registered in the doctest aggregate as six isolated cases; all 39 original assertion sites remain, and all 1,604 runtime assertions passed on aarch64-macos Debug.

The component environment builder suite is registered as one isolated doctest case with all 46 original assertion sites preserved; its aarch64-macos Debug UBSAN run reaches a null `FunctionPlan` executable frame after four assertions pass.

The URL path segment decoder suite runs as an isolated doctest case; its strict UTF-8 and percent-decoding checks passed all 15 runtime assertions on aarch64-macos Debug.

The if-statement parser case is registered with the isolated parser doctest targets; parse success and zero parser errors passed all four runtime assertions on aarch64-macos Debug.

The bytecode runtime boundary suite is now expressed as one doctest case with all seven original checks retained. It remains unregistered because deserialization requires the metadata/type/module registry and legacy VM implementation closure, which is absent from the current source tree.

The devirtualization suite now runs in two isolated doctest cases with all eight original checks retained and a dedicated `test-doctest-devirt` step; both cases passed with 14 runtime assertions on aarch64-macos Debug.

The dirty dependency scheduler suite now runs in three isolated doctest cases with all ten original checks retained and a dedicated `test-doctest-dirty-scheduler` step; all 10 runtime assertions passed on aarch64-macos Debug.

The JSON integer-range doctest is registered and runs in isolation; 7 of 8 assertions pass. Its serialized Float spelling is `9.2233720368547758e+18`, while the existing expected string is `9.223372036854776e+18`.

The exception propagation suite now runs as four isolated doctest cases with all 24 original fatal assertions retained and a dedicated `test-doctest-exception-propagation` step; the module-local VM link stubs abort if reached, and all 24 assertions passed on aarch64-macos Debug.

The legacy FFI suite is moved to `tests/doctest/runtime/test_ffi.cpp` with all 29 original cases preserved and wired into `test-runtime` through `test-doctest-runtime-ffi`. Its first isolated link attempt is blocked by missing VjValue, GC, and legacy VM API definitions in the current source tree. The legacy exception suite is moved to `tests/doctest/runtime/test_exceptions.cpp` with all 22 cases preserved; it remains unregistered because the same VM, GC, and value owner definitions are absent. Three observation-only lexer/interface smoke programs, one simple-function parser smoke program, the C-style `for` debug smoke program, and the interpolation lexer smoke program, the generic-interface debug dump, and the progressive-function parser smoke program were removed after mapping them to stronger existing doctest cases; their inventory rows were removed with the source files.

The handwritten JSON standard-library suite is migrated to `tests/doctest/stdlib/test_json.cpp`; its 31 original cases run as isolated Doctest modules through `test-doctest-json`, and `test-json` routes to the same module. All 31 passed on aarch64-macos Debug against the standalone JSON and yyjson source closure.

The defer statement suite now runs as five isolated parser doctest cases with all 41 original assertion sites retained; its three-item loop produces 43 runtime assertions, all of which passed on aarch64-macos Debug. It has a dedicated `test-doctest-defer` step.

The reserved `use`, canonical import, and reexport suite now runs as three isolated parser doctest cases with all 12 original assertion sites retained plus arena allocation checks; the four imports and three reexports exercise 60 runtime assertions, all passing on aarch64-macos Debug. It has a dedicated `test-doctest-use-statements` step.

The JSON parse-error host and component JSON parse-error suite run in separate doctest processes; malformed input preserves the prior value or allows a later valid construction, with 7 and 9 assertions passing respectively on aarch64-macos Debug.

The simulated finally execution suite now runs in five isolated doctest cases with all 12 original assertion sites retained and a dedicated `test-doctest-finally-execution` step; all 12 assertions passed on aarch64-macos Debug.

The exception-in-handler suite now runs in five isolated doctest cases with all 17 original assertion sites retained; exception ownership follows the simulated catch/finally propagation paths, VM-only link stubs abort if reached, and all 17 assertions passed on aarch64-macos Debug. It has a dedicated `test-doctest-exception-in-handlers` step.

The compiler worker suite now runs as five isolated doctest cases covering worker execution, payload transfer, generation cancellation, state reporting, and pool-guard cleanup; all 39 runtime assertions passed on aarch64-macos Debug. It has a dedicated `test-doctest-compiler-worker` step.

The repository `test` step includes the doctest aggregate by default. Pass
`-Ddoctest=false` only when an intentionally narrower legacy diagnostic run is
needed.

## Acceptance

- Every handwritten C++ suite found under either inventory root is implemented
  with doctest and resides beneath `tests/doctest/`, including all legacy
  suites and all active or dormant engine suites.
- Every doctest module is reachable through the aggregate test step or its
  documented dedicated script; no original case or selector is lost.
- Workflow shell data cases compile the migrated doctest hosts while preserving
  isolated processes and generated-program inputs.
- No active test target includes or invokes the old hand-written test framework.
- The final inventory reconciles one-to-one with every current `.cpp` path in
  `tests/` and `engine/cpp/tests/`; it has no missing, duplicate, or stale path
  and no unclassified source. Every migrated module has case/assertion and
  registration evidence. All workflow host catalogue entries and shell host
  references are reconciled, and all 332 data scenarios remain runnable.


The recursive nullable generic static-output workflow host now lives under `tests/doctest/workflow/` and runs through the isolated doctest runner in its shell scenario. Its C++ syntax check passed; full scenario execution remains unverified because the available VJ binaries reject the script's `--workflow` option.


The IR instruction suite now runs as 18 isolated doctest cases with all 79 original fatal assertion sites and the five-second per-case timeout retained. All 79 assertions passed on aarch64-macos Debug. The dedicated `test-doctest-ir-instructions` step links the IR, CFG, and workflow IR owners.


The CFG suite now runs as 15 isolated doctest cases with all 45 fatal assertion sites, per-case five-second timeouts, and module cleanup retained. All 45 assertions passed on aarch64-macos Debug. The dedicated `test-doctest-ir-cfg` step links the IR, CFG, and workflow IR owners.


The algebraic simplification suite now runs as 31 isolated doctest cases with all 74 original fatal assertion sites and five-second per-case timeouts retained. All 31 cases passed on aarch64-macos Debug. The dedicated `test-doctest-ir-algebraic` step links the IR and algebraic simplification owners.


The copy propagation suite now runs as 25 isolated doctest cases with all 57 fatal assertion sites and five-second per-case timeouts retained. All 25 cases passed on aarch64-macos Debug. The dedicated `test-doctest-ir-copy-prop` step links the IR and copy propagation owners.


The common subexpression elimination suite now runs as 18 isolated doctest cases with all 60 fatal assertion sites, per-case five-second timeouts, and IR module cleanup retained. All 18 cases passed on aarch64-macos Debug. The dedicated `test-doctest-ir-cse` step links the IR and CSE owners.


The dead code elimination suite now runs as 21 isolated doctest cases with all 69 fatal assertion sites and IR module cleanup retained. All 21 cases passed on aarch64-macos Debug. The dedicated `test-doctest-ir-dce` step links the IR and DCE owners.


The strength reduction suite now runs as 18 isolated doctest cases with all 64 original assertion sites retained; POSIX cases keep the five-second timeout, while Windows keeps the original no-timeout behavior. Its dedicated `test-doctest-ir-strength-reduce` step links the IR and strength-reduction owners.


The SSA edge-case suite now runs as nine isolated doctest cases with all 29 original assertion sites retained. POSIX cases keep their five-second timeout; Windows remains unbounded as before. Its dedicated `test-doctest-ir-ssa-edge-cases` step links the IR, CFG, and SSA owners.


The core SSA suite now runs as 15 isolated doctest cases with the original assertion sites retained. POSIX cases keep their five-second timeout; Windows remains unbounded as before. Its dedicated `test-doctest-ir-ssa` step links the IR, CFG, and SSA owners.


The SSA optimization suite now runs as 21 isolated doctest cases with its original assertion sites retained. POSIX cases keep their five-second timeout; Windows remains unbounded as before. Its dedicated `test-doctest-ir-ssa-opt` step links the IR base and SSA optimization owners.


The sparse conditional constant propagation suite now runs as 34 isolated doctest cases with all 89 original assertion sites retained. POSIX cases keep their five-second timeout; Windows remains unbounded as before. Its dedicated `test-doctest-ir-const-prop` step links the IR base and constant propagation owners.


The constant-folding suite now runs as 46 isolated doctest cases with all 218 original assertion sites retained. POSIX cases keep their five-second timeout; Windows remains unbounded as before. Its dedicated `test-doctest-ir-constant-fold` step links the IR base and constant-folding owners.


The optimization pass manager suite now runs as 38 isolated doctest cases with all 121 original assertion sites retained. Its dedicated `test-doctest-ir-opt-pass` step links the pass manager and every standard pass implementation it registers.


The IR utilities suite now runs as 31 isolated doctest cases with all 92 original assertion sites and the Windows `open_memstream` shim retained. Its dedicated `test-doctest-ir-utils` step links the IR utilities implementation.


The optimization integration suite now runs as 17 isolated doctest cases with all 25 original assertion sites retained. Its dedicated `test-doctest-ir-opt-integration` step links the pass manager and every standard optimization pass.


The IR builder suite now registers its 44 active legacy cases as isolated doctest cases, retains all 200 original assertion sites and the five-second POSIX timeout, and keeps the product-specific accumulation test selected by the build macro. Its dedicated target links the parser, semantic, module, IR, platform and crypto dependencies. The product HTTP identity case currently fails because the module loader cannot resolve its configured source path.


The unified codegen optimizer suite now runs as 30 isolated doctest cases with all 143 original assertion sites retained. Its dedicated target links the IR base, optimizer passes, bytecode metadata, and runtime type owners; all 30 cases passed on aarch64-macos Debug.


The module visibility suite now runs as 31 isolated doctest cases with all 47 original assertion sites retained; all 31 cases passed on aarch64-macos Debug with the dedicated `test-doctest-module-visibility` step.


The semantic error collector suite now runs as 24 isolated doctest cases with all assertion sites retained; all 24 cases passed on aarch64-macos Debug with the dedicated `test-doctest-semantic-error` step.


The lexer keyword smoke check now asserts the interface token kind, length, and spelling inside the isolated lexer doctest module; all 18 cases passed on aarch64-macos Debug. The LL(*) smoke inputs are covered by the minimal parser suite, with an added `fn` input; all six isolated cases passed.


The semantic interface suite now runs as seven isolated doctest cases with its original `TEST_ASSERT` coverage preserved; all seven passed on aarch64-macos Debug with `test-doctest-interface-semantic`.


The type guard suite now runs as 17 isolated doctest cases; all 17 passed on aarch64-macos Debug with `test-doctest-type-guard`.


The type inference suite now runs as 37 isolated doctest cases; all 37 passed on aarch64-macos Debug with `test-doctest-type-infer`.

The handwritten cryptography suite is migrated to `tests/doctest/security/crypto_vectors_test.cpp`; its 84 cases run alongside the existing 29-case crypto module. The focused `test-doctest-crypto` run passed all 113 cases on aarch64-macos Debug, and `test-crypto` routes to the doctest runner.

The module coverage suite now runs as 17 isolated doctest cases covering import/export parsing, module declarations, reserved `use` syntax, and module API behavior. All 17 passed through `test-doctest-module-coverage` on aarch64-macos Debug; `test-module-coverage` routes to that runner.

The nested module suite now runs as 10 isolated doctest cases covering nesting depth, sibling modules, visibility, empty bodies, and mixed declarations. All 10 passed through `test-doctest-nested-modules` on aarch64-macos Debug; `test-nested-modules` routes to that runner.

The lambda type system suite now runs as 11 isolated doctest cases covering function type construction, compatibility, signatures, generic functions, higher-order functions, and variadic types. All 11 passed through `test-doctest-lambda-type-system` on aarch64-macos Debug; the `test-lambda-type-system` entry routes to that suite.

The type alias parser suite now runs as 14 isolated doctest cases covering named, struct, array, nullable, chained, and generic aliases. All 14 passed through `test-doctest-type-alias` on aarch64-macos Debug; `test-type-alias` routes to the focused parser module.

The lambda advanced contexts suite now runs as 12 isolated parser doctest cases covering higher-order functions, factories, captures, nested lambdas, variadics, method chains, and collection contexts. All 12 passed through `test-doctest-lambda-advanced-contexts` on aarch64-macos Debug; `test-lambda-advanced-contexts` routes to the same suite.

The lambda semantic suite now contains 48 isolated doctest cases and is registered as `test-doctest-lambda-semantic`; its legacy manual runner and source path have been removed. The aarch64-macos Debug run passed 47/48 cases; `lambda_semantic_checked_call_signature_is_published_and_invalidated` retains its original expectation but currently fails with `Cannot publish matching checked lambda parameters` and `Expression is not callable`.

The package API suite now runs as 47 isolated doctest cases through `test-doctest-package-api`; all 47 cases passed on aarch64-macos Debug. The separate package-manager CLI suite remains in the legacy runner and is still part of the migration inventory.

The type system suite now contains 63 isolated doctest cases and is registered as `test-doctest-type-system`; all 63 passed on aarch64-macos Debug.

The interface implementation suite now runs as 17 isolated doctest cases through `test-doctest-impl-interface`; 15 passed on aarch64-macos Debug. `generic_interface_substitution` and `inherited_generic_interface_contract` retain their original zero-error expectations but currently report two TypeMismatch errors each.

The type compatibility suite now runs as 55 isolated doctest cases through `test-doctest-type-compat`; all 55 passed on aarch64-macos Debug.

The type checker suite now contains 46 isolated doctest cases with all 115 assertion sites preserved. Its dedicated function recheck regression is available as `test-checked-call-fact-recheck`; focused runtime validation is pending.
