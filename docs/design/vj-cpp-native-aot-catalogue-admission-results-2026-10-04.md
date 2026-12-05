# Native and AOT catalogue admission qualification

Status: current-source Native and AOT component builds and executions pass.
Public product cutover and current-generation application performance remain
incomplete. This record does not qualify REPL or debug routing.

## Acquisition

Separate Release CMake products select `cpp-native-baseline` and
`cpp-whole-program-aot`. Both use Clang; the AOT configuration uses LLVM 22.1.8.
The compiler flag catalogue is unchanged. The acquisition records project input
hashes, commands, build outputs, binary hashes and process ownership receipts.
Ten guarded commands complete successfully with unchanged recorded inputs,
reaped child processes and retired process groups:

- Configure and build each selected strategy.
- Execute checked function append, scheduler submission and the strategy's
  existing backend test for each product.

[Exact acquisition](../plan/evidence/cpp-native-aot-catalogue-admission-2026-10-04/commands.json) (unavailable)
is unsealed component evidence. The project-input manifest is not yet a complete
compiled dependency archive. No old product hash or performance score is assigned
to these newly built binaries.

## Exercised invariants

The append fixture verifies rejected invalid references and stale bases, copied
input ownership, a new caller reading retained globals, and unchanged state layout.
An old prepared activation survives 512 later single-function appends; it still
returns the retained value. A newly admitted entry returns its expected result.
A host callback's reentrant append is rejected without publishing a function.
The scheduler fixture verifies initialization once and subsequent queued roots,
retained globals and host binding, external-task settlement and cancellation
recovery. Invalid submissions preserve previous state and output.

AOT rejects execution without an admitted object entry. Its fixture's successful
initial execution therefore exercises full initial compilation. Appends after
that execution privately compile new tails and retain earlier code owners; the
pinned activation and later entries execute through this owner. This is scoped
runtime evidence, not formal package or platform acceptance.

Native compilation is demand driven and can initially interpret. A separate
census acquisition establishes actual compiled execution rather than inferring
it from selected flags. Appended function 2, `readAcceptedGlobal`, records two
compiled continuation calls and zero compilation failures in this acquisition.
The fixture also verifies its returned value. The census is diagnostic and must
not be used for performance comparison. The async caller remains below its own
64-entry promotion threshold, which is expected for this fixture.

[Native compiled-path verification](../plan/evidence/cpp-native-aot-catalogue-admission-2026-10-04/native-compiled-path-verification.json) (unavailable)
records the raw census identity. This observed count is not a guarantee that every
future run compiles before its second call; scheduling remains asynchronous.

## Remaining work

- Authenticated complete source/dependency archive and allocation-failure gates.
- Retained pending compilation, closure/managed/task roots and repeated growth.
- Incremental frontend, type/literal/global-layout publication and shared product
  session ownership.
- Public CLI, REPL and debug routes through the selected engine.
- Fresh ordinary products for all five flags and equivalent Node measurements.

All 3,399 pinned Rust/Cargo inputs remain unchanged; the check does not inventory
unlisted files. No standard-library redesign is undertaken. Backend/automation
benefit and core-runtime placement follow the persistent-session decision. This
round adds verification evidence, not language features. No startup, throughput,
latency or memory improvement is claimed.
