# L5 Commercial Introspection Scenario Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Scope:** L5-A bounded evaluation and the first portable-artifact slice of
L5-B. The matrix is executable through `zig build test-l5` and is not a
documentation-only checklist.

**Acceptance boundary:** The standard L5 gate is POSIX (macOS/Linux) plus the
platform-neutral VM/native scenarios. Windows portability and runtime rows are
retained as optional experimental evidence; they do not block standard L5
acceptance.

The standard hosted gate is the independent `l5-posix-standard` CI job. It runs
the focused L5 suite and ASan/UBSan suite on both `ubuntu-latest` and
`macos-latest`, followed by the scenario matrix, introspection contract,
budget, clean-host release, LSP manifest, and security checkers.

| ID | Lane | Surface | Scenario | Expected result | Evidence |
| --- | --- | --- | --- | --- | --- |
| L5-M01 | compiler-tool | L5-A | typed arithmetic expression | integer result `7` | `test_l5_expression_matrix` |
| L5-M02 | compiler-tool | L5-A | malformed expression | stable parse error | `test_l5_scenario_matrix` |
| L5-M03 | compiler-tool | L5-A | unresolved identifier | stable semantic error | `test_l5_scenario_matrix` |
| L5-M04 | server/plugin | L5-A | import or host effect in pure realm | fail before execution | `test_l5_policy_and_forbidden_effects` |
| L5-M05 | server/plugin | L5-A | source exceeds policy | source quota error | `test_l5_scenario_matrix` |
| L5-M06 | server/plugin | L5-A | result exceeds policy | output quota error | `test_l5_scenario_matrix` |
| L5-M07 | server/plugin | L5-A | memory quota | VM stops before result publication | `test_l5_scenario_matrix` |
| L5-M08 | server/plugin | L5-A | unbounded wall-time policy | capability creation rejected | `test_l5_scenario_matrix` |
| L5-M09 | server/plugin | L5-A | revoke before execution | existing artifact cannot run | `test_l5_scenario_matrix` |
| L5-M10 | compiler-tool | L5-B | module generation and entry call | isolated VM returns `42` | `test_l5_module_generation_and_budget` |
| L5-M11 | compiler-tool | L5-B | repeat identical generation | stable artifact identity | `test_l5_scenario_matrix` |
| L5-M12 | server/plugin | L5-B | publish two generations | active generation changes atomically | `test_l5_scenario_matrix` |
| L5-M13 | server/plugin | L5-B | rollback active generation | previous artifact becomes active | `test_l5_scenario_matrix` |
| L5-M14 | game/desktop | VM | bounded module execution | scalar result and usage count | `test_l5_module_generation_and_budget` |
| L5-M15 | server/plugin | native | native execution without opt-in | policy denial before native compilation | `test_l5_expression_matrix` |
| L5-M16 | all | realm | returned value lifetime | result owns VM until release | `vj_l5_execution_result_release` |
| L5-M17 | server/plugin | realm | cooperative revoke during execution | VM stops at safe point | `test_l5_capability_destroy_during_execution` |
| L5-M18 | server/plugin | L5-A | unrestricted loop input | forbidden effect before compilation | `test_l5_scenario_matrix` |
| L5-M19 | server/plugin | realm | peak allocation accounting | memory limit before publication | `test_l5_realm_memory_peak_accounting` |
| L5-M20 | server/plugin | realm | allocation count budget | allocation limit before publication | `test_l5_allocation_count_budget` |
| L5-M21 | server/plugin | realm | active artifact lease during store destruction | destruction waits until lease release | `test_l5_artifact_store_lease_drain` |
| L5-M22 | compiler-tool | L5-B | repeat identical artifact digest | SHA-256 digest is stable | `test_l5_scenario_matrix` |
| L5-M23 | server/plugin | L5-A | bounded source mutation corpus | structured error or valid artifact without crash | `test_l5_bounded_mutation_fuzz` |
| L5-M24 | server/plugin | L5-B | signature-required artifact execution | valid Ed25519 artifact executes | `test_l5_artifact_signature_boundary` |
| L5-M25 | server/plugin | L5-B | tampered or unsigned artifact | signature error before execution | `test_l5_artifact_signature_boundary` |
| L5-M26 | server/plugin | L5-B | valid signature from unregistered publisher | trust denied before execution | `test_l5_artifact_signature_boundary` |
| L5-M27 | server/plugin | L5-B | revoked publisher and rotated key | old key denied and new key executes | `test_l5_artifact_signature_boundary` |
| L5-M28 | server/plugin | L5-B | persisted trust store reload | rotation and revocation state preserved | `test_l5_artifact_signature_boundary` |
| L5-M29 | server/plugin | L5-B | corrupt persisted trust store | load fails closed | `test_l5_artifact_signature_boundary` |
| L5-M30 | server/plugin | L5-B | invalid persisted key state | load fails closed | `test_l5_artifact_signature_boundary` |
| L5-M31 | server/plugin | L5-B | duplicate persisted key | load fails closed | `test_l5_artifact_signature_boundary` |
| L5-M32 | server/plugin | L5-B | host-supplied cross-module dependency | imported function executes from bounded bundle | `test_l5_module_dependency_bundle` |
| L5-M33 | server/plugin | L5-B | missing cross-module dependency | dependency error before execution | `test_l5_module_dependency_bundle` |
| L5-M34 | server/plugin | native | explicitly opted-in scalar expression | arm64 native shared-library execution preserves VJ value ABI | `test_l5_native_scalar_expression_target` |
| L5-M35 | server/plugin | L5-A | module output builtin | forbidden effect before compilation | `test_l5_module_generation_and_budget` |
| L5-M36 | server/plugin | L5-A | internal output binding | forbidden effect before compilation | `test_l5_policy_and_forbidden_effects` |
| L5-M37 | server/plugin | L5-A | host-supplied typed arguments | rule evaluates with bounded argument vector | `test_l5_product_fixtures` |
| L5-M38 | server/plugin | L5-A | invalid or oversized argument vector | invalid argument error before execution | `test_l5_product_fixtures` |
| L5-M39 | server/plugin | L5-A | forged cross-realm object argument | invalid argument error before execution | `test_l5_product_fixtures` |
| L5-M40 | compiler-tool | L5-A | deterministic malformed-source fuzz corpus | 10000 inputs complete without process crash or lowering rejection | `test-fuzz-l5` |
| L5-M41 | server/plugin | L5-A | capability destruction during execution | execution is revoked and drains without publishing a result | `test_l5_capability_destroy_during_execution` |
| L5-M42 | compiler-tool | L5-A | compile-phase denial-of-service budget | oversized parse/semantic work fails with a time-limit error | `test_l5_scenario_matrix` |
| L5-M43 | server/plugin | native | scalar-only minimal runtime ABI | scalar native executes without linking the process-wide runtime ABI | `test_l5_native_scalar_expression_target` |
| L5-M44 | compiler-tool | L5-A | libFuzzer ASan/UBSan corpus | libFuzzer completes the configured run count without crash | `test-fuzz-l5-libfuzzer` |
| L5-M45 | server/plugin | L5-B | concurrent active reads and rollback | leased readers observe valid generations and deterministic rollback | `test_l5_concurrent_generation_rollback` |
| L5-M46 | server/plugin | L5-A | concurrent heap result ownership | concurrent VM results release without cross-realm corruption | `test_l5_concurrent_heap_result_ownership` |
| L5-M47 | compiler-tool | L5-A | concurrent compile execute destroy | concurrent L5 compile execute and artifact destruction remain safe | `test_l5_concurrent_compile_execute_destroy` |
| L5-M48 | server/plugin | native | missing native worker | native execution fails closed without worker fallback | `test_l5_native_scalar_expression_target` |
| L5-M49 | server/plugin | native | native worker memory limit | worker RSS is terminated at the memory boundary | `test_l5_native_scalar_expression_target` |
| L5-M50 | compiler-tool | L5-A | standalone compiler leak sanitizer matrix | 200 valid and invalid compile/execute cycles complete with zero VJ-owned leaks | `test-l5-lsan` |
| L5-M51 | compiler-tool | L5-A | Linux ThreadSanitizer deterministic fuzz corpus | 10000 inputs complete without a reported data race | `test-fuzz-l5-tsan-linux` |
| L5-M52 | compiler-tool | L5-A | macOS ThreadSanitizer deterministic fuzz corpus with LLVM 22 runtime | 10000 inputs complete without a reported data race | `test-fuzz-l5-tsan-macos` |
| L5-M53 | server/plugin | L5-B | dependency reuses entry module identity | bundle rejected before execution | `test_l5_module_dependency_bundle` |
| L5-M54 | server/plugin | realm | bound trust store survives capability drain | store release occurs after capability operations drain | `test_l5_capability_destroy_during_execution` |
| L5-M55 | compiler-tool | L5-A | embedded NUL in length-delimited source | invalid argument before parsing | `test_l5_scenario_matrix` |
| L5-M56 | server/plugin | realm | execution result retains published artifact | store destruction waits until result release | `test_l5_artifact_store_result_lease` |
| L5-M57 | server/plugin | security | host filesystem contains missing dependency | L5 bundle rejects filesystem fallback | `test_l5_module_dependency_bundle` |
| L5-M58 | compiler-tool | security | maximum output quota | policy rejects non-representable output capacity | `test_l5_policy_size_boundary` |
| L5-M59 | server/plugin | native | isolated pure module artifact | native worker preserves module scalar result | `test_l5_product_fixtures` |
| L5-M60 | server/plugin | native | string result wire ABI | native worker round-trips a length-delimited string result | `test_l5_product_fixtures` |
| L5-M61 | server/plugin | native | typed scalar native arguments | native worker preserves scalar argument ABI | `test_l5_product_fixtures` |
| L5-M62 | server/plugin | native | float native arguments | native worker preserves float argument and result | `test_l5_product_fixtures` |
| L5-M63 | server/plugin | native | bool native arguments | native worker preserves bool argument and result | `test_l5_product_fixtures` |
| L5-M64 | server/plugin | native | mismatched native argument type | typed argument mismatch is rejected before worker spawn | `test_l5_product_fixtures` |
| L5-M65 | server/plugin | native | null native argument | null is rejected for a typed scalar parameter before worker spawn | `test_l5_product_fixtures` |
| L5-M66 | server/plugin | native | native compilation wall-time budget | compile time is charged to the L5 wall-time budget | `test_l5_native_scalar_expression_target` |
| L5-M67 | server/plugin | native | recursive native call graph | recursive native module is rejected before worker spawn | `test_l5_product_fixtures` |
| L5-M68 | server/plugin | native | acyclic native helper call graph | acyclic direct helper call preserves native execution | `test_l5_product_fixtures` |
| L5-M69 | server/plugin | native | native instruction budget | native translated-IR ticks enforce the configured budget before result publication | `test_l5_native_scalar_expression_target` |
| L5-M70 | server/plugin | native | string argument wire ABI | native worker round-trips a length-delimited string argument | `test_l5_product_fixtures` |
| L5-M71 | server/plugin | native | dynamic native instruction budget | native translated-IR ticks stop a pure oversized expression before result publication | `test_l5_native_scalar_expression_target` |
| L5-M72 | compiler-tool | security | deep expression traversal guard | oversized expression fails with a bounded diagnostic instead of corrupting the compiler | `test_l5_native_scalar_expression_target` |
| L5-M73 | server/plugin | native | flat scalar array wire ABI | native worker round-trips a bounded typed array without sharing VM pointers | `test_l5_product_fixtures` |
| L5-M74 | server/plugin | native | nested array wire ABI | native worker round-trips a bounded nested typed array with recursive length-delimited elements | `test_l5_product_fixtures` |
| L5-M75 | server/plugin | native | nested dynamic object wire ABI | native worker round-trips a bounded nested dynamic object graph with typed field values and names without sharing VM pointers | `test_l5_product_fixtures` |
| L5-M76 | server/plugin | native | allocation quota | native worker stops a bounded pure module before publishing a result when the allocation budget is exceeded | `test_l5_native_scalar_expression_target` |
| L5-M77 | server/plugin | native | array object graph wire ABI | native worker round-trips a bounded object graph nested inside an array without sharing VM pointers | `test_l5_product_fixtures` |
| L5-M78 | server/plugin | native | closure wire rejection | native worker rejects function values before wire serialization | `test_l5_product_fixtures` |
| L5-M79 | server/plugin | native | native execution compile cancellation | revocation during native compilation publishes no result | `test_l5_product_fixtures` |
| L5-M80 | server/plugin | security | forged heap pointer wire rejection | unregistered string, array, and object pointers fail before native wire dereference | `test_l5_product_fixtures` |
| L5-M81 | server/plugin | security | malformed scalar result wire rejection | host rejects a forged NaN-box pointer returned by an untrusted worker on each supported worker host | `test_l5_product_fixtures` |
| L5-M82 | server/plugin | security | malformed usage counter wire rejection | host rejects a worker result whose instruction counter exceeds the capability budget on each supported worker host | `test_l5_product_fixtures` |
| L5-M83 | compiler-tool | native | VM/native scalar parity | same L5 artifact and input produce the same scalar result in VM and native targets | `test_l5_vm_native_parity` |
| L5-M84 | compiler-tool | native | VM/native aggregate parity | same L5 artifact and input preserve aggregate shape and values in VM and native targets | `test_l5_vm_native_parity` |
| L5-M85 | server/plugin | native | cooperative worker cancellation protocol | standard POSIX protocol passes; Windows protocol is an optional extension | `test_l5_product_fixtures` |
| L5-M86 | compiler-tool | native | VM/native string parity | same L5 artifact preserves string value and length in VM and native targets | `test_l5_vm_native_parity` |
| L5-M87 | compiler-tool | native | VM/native dynamic object parity | same L5 artifact preserves dynamic object fields and values in VM and native targets | `test_l5_vm_native_parity` |
| L5-M88 | compiler-tool | native | VM/native nested aggregate parity | same L5 artifact preserves nested aggregate shape and values in VM and native targets | `test_l5_vm_native_parity` |
| L5-M89 | compiler-tool | native | typed struct VM/native parity | same L5 artifact preserves typed struct identity and fields in VM and native targets | `test_l5_vm_native_parity` |
| L5-M90 | server/plugin | native | typed struct mismatch rejection | native execution rejects an object whose runtime type does not match the declared struct ABI | `test_l5_vm_native_parity` |
| L5-M91 | compiler-tool | native | optional Windows isolated worker cross-build | target-matched Windows worker produces a PE32+ artifact without the full host native-link dependency closure | `test-l5-windows-worker-build` |
| L5-M92 | server/plugin | native | typed array element mismatch rejection | native execution rejects an array whose element violates the declared recursive element ABI | `test_l5_product_fixtures` |
| L5-M93 | server/plugin | native | typed struct field schema rejection | native execution rejects an object with the declared struct identity but the wrong field schema | `test_l5_vm_native_parity` |
| L5-M94 | server/plugin | security | opaque map native rejection | native execution rejects an opaque map before wire serialization | `test_l5_product_fixtures` |
| L5-M95 | server/plugin | security | interface native rejection | native execution rejects an interface carrying vtable state before wire serialization | `test_l5_product_fixtures` |
| L5-M96 | server/plugin | security | typed struct malformed result wire rejection | native execution rejects a worker result with the declared struct identity but an incorrect field schema on each supported worker host | `test_l5_vm_native_parity` |
| L5-M97 | compiler-tool | native | optional Windows native worker runtime gate | hosted Windows LLVM CI executes the real L5 suite with the target-correct worker executable and validates the optional Windows surface | `test-l5-windows-runtime-ci` |
| L5-M98 | server/plugin | security | platform-private trust store persistence | standard POSIX mode is `0600`; Windows protected owner/SYSTEM ACL is an optional extension | `test_l5_artifact_signature_boundary` |

## Gate

The authoritative machine-readable matrix is
`tests/runtime/l5_scenario_matrix.csv`. It is structurally checked by
`scripts/checks/language/check_vj_l5_scenario_matrix.py`, and the runtime evidence is green
only when the focused target passes:

```text
zig build test-l5
```

The two gates are run together as:

```text
python3 scripts/checks/language/check_vj_l5_scenario_matrix.py && zig build test-l5
```

The cross-platform sanitizer row is executed separately in the pinned Linux
validation image:

```text
bash scripts/tests/test_vj_l5_tsan_linux.sh
```

The macOS sanitizer row uses the pinned dyld-compatible runtime:

```text
bash scripts/tests/test_vj_l5_tsan_macos.sh
```

## Verification snapshot (2026-08-06)

- Matrix structure: 98/98 rows validated: 96 standard rows and 2 Windows-only optional rows, with explicit ownership markers and platform-private trust-store persistence.
- A dedicated `l5-windows-runtime` hosted Windows job may invoke
  `zig build -Dl5_sanitizer_minimal=true test-l5 --summary all` on
  `windows-latest`, producing a static focused L5 core without unrelated CAF
  or graphical runtime dependencies, and then runs the matrix and introspection security
  checkers. The build graph supplies the `.exe` worker path. Keeping this as a
  separate job means unrelated full-repository LLVM failures cannot prevent the
  L5 runtime gate from executing. This is a real
  optional Windows runtime validation. Its result is informative and does not
  block standard L5 acceptance; the current macOS host cannot substitute for it.
- Focused L5 runtime suite: 19/19 tests passed, including same-artifact VM/native
  scalar and aggregate parity plus the opt-in scalar
  native target when `VJ_LLVM_BACKEND_PATH` points at the deployed LLVM backend.
- ASan+UBSan focused run: 19/19 tests passed with the deployed LLVM backend.
- Deterministic L5 fuzz harness: 10000 mutated inputs completed without a
  process crash or bytecode-lowering rejection. The run also fixed two root
  compiler defects: malformed AST pointers crossing the parser/semantic
  boundary and IR jumps missing their basic-block operand.
- The same deterministic fuzz harness completed under ASan+UBSan.
- Dedicated libFuzzer target: 10000 ASan+UBSan-mutated inputs completed without
  a process crash through `zig build test-fuzz-l5-libfuzzer`, using structured
  expression/module/effect seeds and a 1024MB RSS ceiling; this is bounded
  corpus evidence, not full-duration or independent security approval.
- Standalone LSan smoke matrix: 200 cycles across scalar, module, array, and
  malformed-source cases completed with no VJ-owned leak report through
  `zig build test-l5-lsan`; this separates compiler ownership evidence from
  libFuzzer's own RSS-monitor thread allocations.
- Linux/aarch64 ThreadSanitizer gate: 10000 deterministic fuzz inputs completed
  with exit code 0 through `scripts/tests/test_vj_l5_tsan_linux.sh`. The gate uses a
  fresh container-local Zig/CMake cache and the L5 minimal runtime, which
  excludes unused raylib/CAF dependencies; it is focused L5 race evidence, not
  proof of every unrelated native subsystem.
- macOS ARM ThreadSanitizer gate: 10000 deterministic fuzz inputs completed
  with exit code 0 through `scripts/tests/test_vj_l5_tsan_macos.sh`, using the
  explicitly supplied LLVM 22 runtime. The default Zig 0.16 runtime remains
  incompatible with the host dyld shared-cache initializer and is never used
  for this gate.
- Native pipeline: 269/269 end-to-end tests passed, including VM/native typed
  dynamic `any` catch, union/nullable catch, imported/generic catch, rethrow,
  and finally scenarios. The type-identity repair now resolves source-level
  legacy identities at runtime through the same registry used by object
  construction; the LLVM backend normalizes the native type-test ABI to IR
  boolean before logical composition.
- Documentation contract: 41/41 examples passed; grammar contract: 10/10
  examples passed.
- VM/native parity: 19/19 backend fixtures passed; L5 M83/M84/M86/M87/M88/M89
  also pass same-artifact scalar, aggregate, string, dynamic-object, nested
  aggregate, and typed-struct parity checks; M90 verifies typed-struct
  mismatch rejection. M91 cross-builds the isolated Windows worker into a
  PE32+ x86-64 artifact through the dependency-closed worker-only build path;
  this is compile evidence, not Windows runtime evidence. M92 rejects a
  recursively mismatched typed-array element before native worker spawn. M93
  rejects a same-identity object whose field names or field value types do not
  match the declared struct schema. M94 and M95 prove that opaque maps and
  interface values are rejected before native wire serialization. M96 proves
  that a malicious worker cannot return a same-identity object with a forged
  field schema; the cross-platform C++ malicious-worker fixture now drives
  M81/M82/M96 on Windows as well as the existing POSIX adversarial paths. The
  dependency-free C++ cooperative worker now drives M85 on Windows too;
  closures remain covered by M78.

- A macOS cross-target probe now compiles and links the complete focused L5
  target with target-matched crypto headers, Windows-safe logging/RSS
  boundaries, socket platform guards, the complete libuv Windows source set,
  native dependency archives, and Windows API import libraries. The focused
  target uses `-Dl5_sanitizer_minimal=true`; the macOS host cannot execute the
  resulting `.exe`, so this remains cross-target build evidence rather than
  Windows runtime evidence.

The current L5 execution contract is VM-first. An explicitly opted-in,
isolated pure native lane now performs worker-isolated native shared-library
execution through the deployed LLVM backend for scalar expressions and bounded
scalar/string/array/object pure module entries, with length-delimited bounded
value-wire transport and host-owned result adoption. It is
deliberately not a general native evaluator: complex module arguments,
runtime-dependent expressions, unrestricted control flow, and effects remain
denied. Native execution does not yet provide VM-equivalent cooperative
cancellation, so this lane is evidence for the
next acceptance review rather than a production-wide native approval.
The policy boundary also rejects output, random, process, filesystem, and
internal native bindings before compilation in both expression and module
fragment checks.
Ed25519 artifact signature verification now includes a
host-owned persistent trust-store boundary with key rotation, revocation,
atomic save/load, stable serialization, and corrupt-state rejection.
Cross-module L5 dependency loading, full
long-duration/independent sanitizer coverage and independent security review
remain open L5 gates. The full production toolchain still requires pinning a
dyld-compatible sanitizer runtime; the focused macOS and Linux L5 gates are
verified. These gates must not be reported as complete based on this matrix
alone. Cooperative cancellation and VM/native allocation quotas now have executable
concurrent/negative scenarios, while cross-realm GC ownership and rollback
selection under concurrent execution now have a lease-backed executable
scenario, but still require independent adversarial review.

The concurrent scenario exposed process-wide VM object/GC bookkeeping. L5 now
guards VM execution and returned-value destruction with a runtime gate, so the
scenario is memory-safe under concurrent callers; this is safe serialization,
not proof of parallel realm-local GC isolation.
