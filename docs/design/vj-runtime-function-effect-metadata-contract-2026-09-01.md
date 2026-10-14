# VJ Runtime Function-Effect Metadata Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: accepted for the current semantic, IR, diagnostic, and native-tier
admission slices (2026-09-01).

## Scope

Function effects are explicit metadata owned by the semantic contract that
declares a callable. This slice defines the vocabulary and preserves the
metadata through builtin contract registration, trusted public stdlib export
contracts, `Symbol`, and an IR function reference. It does not infer effects
from names, does not change diagnostics, and does not create a second effect
vocabulary in the native tier.

## Metadata

`VJFunctionEffectMask` is a bitmask with these independent dimensions:

| Bit | Meaning |
| --- | --- |
| `PURE` | No externally observable mutation, blocking, async scheduling, unsafe/native boundary, or external resource consumption. |
| `MUTATING` | May mutate caller-visible or shared program state. |
| `BLOCKING` | May synchronously wait for external work. |
| `ASYNC` | May suspend, schedule, or resume through an asynchronous owner. |
| `UNSAFE_NATIVE` | Crosses an unsafe/native boundary whose safety is not expressed by ordinary VJ types. |
| `RESOURCE_CONSUMING` | Acquires, retains, or consumes an externally owned resource. |

`VJ_FUNCTION_EFFECT_UNKNOWN` is the zero mask. It means no effect contract was
provided and is conservative; it is never an implicit `PURE` declaration.
`PURE` is a semantic assertion and must not be combined with a contradictory
dimension. The remaining dimensions may be combined when a callable has more
than one behavior.

## Ownership and propagation

- `BuiltinContractSpec::function_effects` is the source-owned metadata for a
  builtin contract. Existing unclassified rows remain `UNKNOWN`.
- `Symbol::function_effects` is the semantic owner visible to downstream
  call-resolution code. Contract registration copies the field without
  re-inferring it from a printable symbol or link name.
- `IRValue::function_effects` carries the same metadata on function references,
  so later effect-aware diagnostics and JIT admission can consume the exact
  semantic result.
- Missing metadata remains `UNKNOWN` across all copies. No fallback alias,
  wrapper, or compatibility path is permitted.

The first classified contract families are the pure string builtin table and
the lexical portion of the `std.path` builtin table. These classifications are
limited to operations whose observable behavior is local computation; any
allocation is GC-managed and does not by itself make the operation an external
resource consumer. The filesystem-aware `std.path` resolution operations remain
`UNKNOWN` because they inspect real filesystem state. Other builtin families
require their own owner-level audit before classification.

## Verification boundary

`tests/integration/test_w15_midend_integration.cpp` checks every vocabulary bit,
the conservative unknown case, the pure string contract row, the pure lexical
`std.path` row, the filesystem-aware `std.path` negative, and propagation from
a semantic `Symbol` to an IR function reference. The same current source also
passes VM and separately built native execution of
`tests/express/testCallableNameContract.vj`; those lanes are runtime controls
that confirm the metadata carrier does not alter callable behavior. The
 focused current-source `zig build test-cpp20-runtime` suite passed
`9862/9862`. The async effect checker also passed VM and separately built
native positive controls for pure async and public `std.process` observation,
plus direct-private and public-member blocking negatives in both compiler
lanes.

## Accepted lexical `std.path` classification slice

The owner table explicitly marks the fourteen lexical path operations
(`normalize`, `join`, `relative`, `dirname`, `basename`, `extension`, `stem`,
`withExtension`, `isAbsolute`, `isRelative`, `hasExtension`, `equals`,
`startsWith`, and `validate`) as `PURE`. `resolveWithin` and `resolveSymlinks`
remain `UNKNOWN`; they use realpath/stat-backed state and must not be admitted
by a pure-only consumer until a more specific contract exists.

The path owner test sets the semantic source owner to `std.path` so private
builtin access is checked through the real ownership rule. It asserts the
contract row, semantic `Symbol`, and IR function-reference metadata for both
the pure positive and conservative unknown negative. The source-backed
`testPathModule.vj` and `testStdPathResolveWithin.vj` fixtures pass in VM and
separately built native executions; the latter is run by
`check_vj_std_path_resolve_within.sh`.

Effect-aware semantic diagnostics and JIT admission consume this carrier rather
than re-create a second effect vocabulary. Broader owner classification,
listener-specific admission, and the aggregate P3-04 gate remain separate
ordered work.

## Accepted public `std.path` wrapper propagation slice

The trusted public `std.path` export contract marks the fourteen lexical
exports as `PURE` and leaves `resolveWithin` and `resolveSymlinks` as
`UNKNOWN`. Import binding applies this contract only when both the configured
stdlib root and the resolved module path identify the canonical `std/path.vj`
owner. Namespace imports, named imports, and re-exported symbols therefore
carry the same explicit metadata into `Symbol` and then into IR function
references; project-local lookalikes remain unknown.

`tests/misc/testStdPathEffectPropagation.vj` passes in VM and in a separately
built native O2 executable. The midend owner test checks namespace and named
imports, the IR reference, the filesystem-aware negative, and a project-local
lookalike path. Other public stdlib wrappers still require their own owner
contracts.

## Accepted public `std.string` wrapper propagation slice

The trusted public `std.string` export contract marks its local string
operations as `PURE`. Import binding applies it only to the canonical
`std/string.vj` resolved owner, covering namespace, named, and re-exported
function symbols; unknown exports and project-local lookalikes remain
`UNKNOWN`.

`tests/misc/testStdStringEffectPropagation.vj` passes in VM and in a
separately built native O2 executable. The midend owner test checks namespace
and named imports, IR-reference propagation, an unclassified export negative,
and a project-local path negative. Filesystem, process, network, and other
resource-owning public wrappers remain separate ordered work.

## Accepted public `std.math` wrapper propagation slice

The trusted public `std.math` export contract marks deterministic numeric
operations as `PURE`. The process-global random-state exports `random`,
`randomInt`, and `seed` remain `UNKNOWN` until their mutation owner is
specified. As with the other public contracts, only the canonical resolved
`std/math.vj` owner receives these classifications.

`tests/misc/testStdMathEffectPropagation.vj` passes in VM and in a separately
built native O2 executable. The midend owner test checks namespace and named
imports, IR-reference propagation, the random-state negative, and a
project-local module negative.

## Accepted public `std.array` observation propagation slice

The trusted public `std.array` export contract marks only the read-only
observations `len`, `getAt`, `at`, and `contains` as `PURE`. Creation,
update, and reordering operations remain `UNKNOWN` until their ownership
contract is audited. Only canonical resolved `std/array.vj` receives the
classification; lookalike modules remain unknown.

`tests/misc/testStdArrayEffectPropagation.vj` passes in VM and in a separately
built native O2 executable. The midend owner test checks namespace and named
imports, IR-reference propagation, the update negative, and the project-local
module negative.

## Accepted public `std.bytes` value propagation slice

The trusted public `std.bytes` export contract marks local GC-managed value
conversions, observations, slicing, concatenation, equality, and encoding
operations as `PURE`. The in-place `set` operation remains `UNKNOWN` until
its aliasing and ownership contract is audited. Only canonical resolved
`std/bytes.vj` receives the classification; lookalike modules remain
unknown.

`tests/misc/testStdBytesEffectPropagation.vj` passes in VM and in a
separately built native O2 executable. The midend owner test checks namespace
and named imports, IR-reference propagation, the update negative, and the
project-local module negative.

## Accepted public `std.object` observation propagation slice

The trusted public `std.object` export contract marks only the local
narrowing and observation operations `asObject`, `get`, `has`, `keys`,
and `keyCount` as `PURE`. Object creation and in-place updates remain
`UNKNOWN` until their ownership contract is audited. Only canonical resolved
`std/object.vj` receives the classification; lookalike modules remain
unknown.

`tests/misc/testStdObjectEffectPropagation.vj` passes in VM and in a
separately built native O2 executable. The midend owner test checks namespace
and named imports, IR-reference propagation, the update negative, and the
project-local module negative.

## Accepted public `std.collections` observation propagation slice

Collection handles are mutable runtime-owned state, so the trusted public
`std.collections` export contract marks only read-only map, set, and vector
observations as `PURE`. Creation, updates, deletion, clearing, and release
operations remain `UNKNOWN` until ownership and concurrent-access contracts
are audited. Only canonical resolved `std/collections.vj` receives the
classification; lookalike modules remain unknown.

`tests/misc/testStdCollectionsEffectPropagation.vj` passes in VM and in a
separately built native O2 executable. The midend owner test checks namespace
and named imports, IR-reference propagation, the update negative, and the
project-local module negative.

## Accepted public `std.markdown` transformation propagation slice

The trusted public `std.markdown` export contract marks `renderHtml` as
`PURE`: it is a deterministic local source-to-HTML value transformation with
no shared mutable owner. Only canonical resolved `std/markdown.vj` receives
the classification; lookalike modules and unclassified exports remain
`UNKNOWN`.

`tests/misc/testStdMarkdownEffectPropagation.vj` passes in VM and in a
separately built native O2 executable. The midend owner test checks namespace
and named imports, IR-reference propagation, an unclassified export negative,
and a project-local module negative.

## Accepted public `std.re` observation propagation slice

Regex handles have an explicit lifecycle. The trusted public `std.re` export
contract marks existing-handle matching, finding, replacement, and splitting
as `PURE`. `compile`, `create`, `free`, and the one-shot `isMatch` helper
remain `UNKNOWN` until handle ownership is audited. Only canonical resolved
`std/re.vj` receives the classification; lookalike modules remain unknown.

`tests/misc/testStdReEffectPropagation.vj` passes in VM and in a separately
built native O2 executable. The midend owner test checks namespace and named
imports, IR-reference propagation, handle-creation and unclassified-export
negatives, and a project-local module negative.
## Accepted semantic diagnostic slice

The process contract explicitly marks `_process_wait_for` and the trusted
public `std.process.waitFor` export as `BLOCKING | UNSAFE_NATIVE`. The
pre-desugaring async/await semantic check runs after imported symbols have been
collected, so a direct call carrying the `BLOCKING` bit is rejected with an
owning diagnostic before async lowering. This keeps a synchronous external
wait off the event-loop owner; an awaitable API must be used when the operation
is intended to suspend. Calls with unknown metadata are not rejected by this
slice, and the rule does not infer effects from names or ordinary wrapper
bodies.

`tests/misc/testAsyncEffectMetadata.vj` passes the async pure-call control in
the VM and separately built native lanes. `tests/misc/testStdProcessEffectPropagation.vj`
passes its public observation in both lanes. Both
`tests/bugs/testAsyncBlockingCallInvalid.vj` and
`tests/bugs/testAsyncPublicProcessBlockingCallInvalid.vj` are rejected with the
same diagnostic in both compiler lanes by
`scripts/checks/runtime/check_vj_async_effect_diagnostics_vm_native.sh`.

## Accepted public `std.process` blocking-effect propagation slice

The trusted public `std.process` export contract marks only `waitFor` as
`BLOCKING | UNSAFE_NATIVE`; observation helpers such as `isProcess` remain
`UNKNOWN` until their ownership and scheduling behavior is audited. The
semantic import owner applies the contract only when the configured stdlib
root and resolved module path identify canonical `std/process.vj`, and it uses
the module's true exported name for namespace and named-import bindings.
Canonical public symbols therefore carry the contract into IR function
references, while project-local lookalikes remain unknown.

`tests/integration/test_w15_midend_integration.cpp` checks canonical,
lookalike, unknown-export, namespace, named-import, and IR-reference cases.
The public process fixture passes in VM and separately built native O2. The
async checker proves the public-member blocking diagnostic in VM and native
compiler lanes. Listener-specific admission, concurrent access, and the
aggregate P3-04 gate remain open.

## Accepted native-tier admission slice

The native tier admits a direct local leaf call only when its IR function
reference carries a known mask equal to `PURE`. `UNKNOWN`, `MUTATING`,
`BLOCKING`, `ASYNC`, `UNSAFE_NATIVE`, `RESOURCE_CONSUMING`, and every combined
mask remain on the managed bytecode path. At the promotion boundary this is a
rejection, not a fallback implementation: the existing machine-readable trace
records `function_effect_unknown` or `function_effect_not_pure` and the
managed caller remains executable.

`tests/unit/test_cpp20_runtime.cpp` proves the positive pure local-leaf
promotion control and the blocking/unsafe negative: the latter preserves the
managed result, records `native_promotion_attempted`, leaves
`native_entry == nullptr`, and emits `function_effect_not_pure` in the native
tier trace. The current-source C++20 runtime lane passed `9925/9925` with the
native-tier code linked; this is VM native-tier evidence, not a claim that an
AOT native executable uses JIT admission.

## Accepted synchronous-listener admission slice

Trusted Express route registration now validates the handler that will execute
on the synchronous listener owner. For direct and native route APIs, semantic
analysis follows the registered local function or inline lambda and rejects a
call whose resolved `Symbol::function_effects` contains `BLOCKING`. The check
is bound to the canonical standard-library `express/appRoutes.vj` or
`express/mod.vj` owner; it does not infer effects from a function name or
recreate a second effect table. Async route registration remains governed by
the separate async owner-continuation contract.

`tests/express/blockingListenerRoutePositive.vj` and
`tests/express/blockingListenerRouteInvalid.vj`, exercised by
`scripts/checks/runtime/check_vj_runtime_http_blocking_listener_vm_native.sh`,
pass the positive route through VM execution and a separately built native
executable. The negative route is rejected with the same blocking-listener
diagnostic in both compiler lanes. Unknown or transitive callable effects are
not upgraded by this slice; the aggregate P3-04 evidence gate remains open.

## Accepted public `std.time.sleep` classification slice

`std.time.sleep` is the canonical public wrapper around the synchronous
`_time_sleep` builtin. Its owner contract marks only `sleep` as `BLOCKING`;
other time exports remain `UNKNOWN` until their observable ownership is audited.
The private builtin contract and trusted public export contract both bind to
the actual time implementation, while a project-local `time.vj` lookalike
remains unknown. The existing async semantic diagnostic therefore rejects
`time.sleep` before desugaring, and the same metadata reaches the IR function
reference used by downstream native-tier consumers.

The focused midend test checks the builtin row, trusted public symbol, IR
reference, unknown export, and lookalike-module negative. The public positive
fixture passes in the VM and a separately built native executable; the public
async negative is rejected with the same diagnostic in both VM and native
compiler lanes by `check_vj_async_effect_diagnostics_vm_native.sh`.

## Accepted public `std.net.httpGet` classification slice

The legacy public `std.net.httpGet` wrapper is a synchronous network request
through `_net_http_get`. Its owner contract marks the private and public
callables as `BLOCKING | UNSAFE_NATIVE`; Result-based and other network
exports remain `UNKNOWN` until their own scheduling and lifecycle contracts
are audited. The classification is bound to the canonical `std/net.vj` path
and export name, so project-local lookalikes do not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, unknown export, and lookalike-module negative. A real local HTTP
server backed `tests/misc/testStdNetHttpGetEffectPropagation.vj` through VM
and a separately built native executable. The async negative was rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_net_http_get_effect_vm_native.sh`.


## Accepted public `std.fs.exists` classification slice

The public `std.fs.exists` wrapper synchronously consults the host filesystem
through `_fs_exists`. Its owner contract marks both callables as
`BLOCKING | UNSAFE_NATIVE`; other filesystem exports remain `UNKNOWN` until
their separate I/O, mutation, and resource-lifetime contracts are audited.
The contract is bound to canonical `std/fs.vj` and the `exists` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, unknown export, and lookalike-module negative. The source-backed
positive checks the real repository filesystem and passes in VM and a
separately built native executable. The async negative is rejected with the
same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_exists_effect_vm_native.sh`.

## Accepted public `std.fs.existsResult` classification slice

The public `std.fs.existsResult` wrapper synchronously consults the host
filesystem through `_fs_exists_checked` before constructing its `Result`.
Its owner contract marks both callables as `BLOCKING | UNSAFE_NATIVE`; other
filesystem Result and legacy exports remain `UNKNOWN` until their own I/O,
mutation, and resource-lifetime contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `existsResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, unknown Result export, and lookalike-module negative. The
source-backed positive verifies a real repository filesystem `Result::Ok` in
VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_exists_result_effect_vm_native.sh`.

## Accepted public `std.fs.read` classification slice

The public `std.fs.read` wrapper synchronously opens and reads a host file
through `_fs_read_file`. Its owner contract marks both callables as
`BLOCKING | UNSAFE_NATIVE`; checked read, mutation, and other filesystem
exports remain `UNKNOWN` until their own I/O and resource-lifetime contracts
are audited. The contract is bound to canonical `std/fs.vj` and the `read`
export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, unknown Result export, and lookalike-module negative. The
source-backed positive reads the real repository `std/fs.vj` file and passes
in VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_read_effect_vm_native.sh`.

## Accepted public `std.fs.write` classification slice

The public `std.fs.write` wrapper synchronously writes a host file through
`_fs_write_file`. Its owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; checked write, append, and other
filesystem exports remain `UNKNOWN` until their own mutation, I/O, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `write` export, so a project-local lookalike does not
acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes and reads back a
real temporary filesystem file in VM and a separately built native executable.
The async negative is rejected with the same blocking diagnostic in both VM
and native compiler lanes by `check_vj_std_fs_write_effect_vm_native.sh`.

## Accepted public `std.fs.append` classification slice

The public `std.fs.append` wrapper synchronously appends to a host file
through `_fs_append_file`. Its owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; checked append, write Result, and other
filesystem exports remain `UNKNOWN` until their own mutation, I/O, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `append` export, so a project-local lookalike does not
acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes, appends, and
reads back a real temporary filesystem file in VM and a separately built
native executable. The async negative is rejected with the same blocking
diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_append_effect_vm_native.sh`.

## Accepted public `std.fs.appendResult` classification slice

The public `std.fs.appendResult` wrapper synchronously appends to a host file
through `_fs_append_file_checked` before constructing its `Result`. Its owner
contract marks both callables as `MUTATING | BLOCKING | UNSAFE_NATIVE`; other
filesystem Result and legacy exports remain `UNKNOWN` until their own
mutation, I/O, and resource-lifetime contracts are audited. The contract is
bound to canonical `std/fs.vj` and the `appendResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive verifies a real temporary-file
`Result::Ok(true)` in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_append_result_effect_vm_native.sh`.

## Accepted public `std.fs.openResult` classification slice

The public `std.fs.openResult` wrapper synchronously acquires a host
filesystem handle through `_fs_open_checked` before constructing its `Result`.
Its owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING`; `openDir`, other
filesystem Result exports, and legacy exports remain `UNKNOWN` until their own
I/O, mutation, and resource-lifetime contracts are audited. The contract is
bound to canonical `std/fs.vj` and the `openResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive acquires, checks, closes, and removes a
real temporary filesystem handle in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic in
both VM and native compiler lanes by
`check_vj_std_fs_open_result_effect_vm_native.sh`.

## Accepted public `std.fs.openDir` classification slice

The public `std.fs.openDir` wrapper synchronously acquires a host directory
handle through `_fs_open_dir`. Its owner contract marks the callable as
`BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING`; `openDirResult`, other
filesystem Result exports, and legacy exports remain `UNKNOWN` until their
own I/O, mutation, and resource-lifetime contracts are audited. The contract
is bound to canonical `std/fs.vj` and the `openDir` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive acquires, identifies,
closes, and removes a real temporary directory handle in VM and a separately
built native executable. The async negative is rejected with the same
blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_open_dir_effect_vm_native.sh`.

## Accepted public `std.fs.openDirResult` classification slice

The public `std.fs.openDirResult` wrapper synchronously acquires a host
directory handle through `_fs_open_dir_checked` before constructing its
`Result`. Its owner contract marks both callables as
`BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING`; other filesystem Result and
legacy exports remain `UNKNOWN` until their own I/O, mutation, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `openDirResult` export, so a project-local lookalike does
not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive acquires, identifies, closes, and removes
a real temporary directory handle in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic in
both VM and native compiler lanes by
`check_vj_std_fs_open_dir_result_effect_vm_native.sh`.

## Accepted public `std.fs.close` classification slice

The public `std.fs.close` wrapper synchronously releases a file or directory
handle through `_fs_close_handle`. Its owner contract marks the callable as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING`: closing changes
the handle's observable state, may wait while the native resource is released,
crosses the native handle boundary, and consumes the externally owned
resource. `closeResult`, other filesystem Result exports, and legacy exports
remain `UNKNOWN` until their own I/O, mutation, and resource-lifetime
contracts are audited. The contract is bound to canonical `std/fs.vj` and the
`close` export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive opens a real temporary
file, closes it, observes the closed state, and removes it in VM and a
separately built native executable. The async negative is rejected with the
same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_close_effect_vm_native.sh`.

## Accepted public `std.fs.closeResult` classification slice

The public `std.fs.closeResult` wrapper synchronously releases a file or
directory handle through `_fs_close_handle_checked` before constructing its
`Result`. Its owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING`: closing changes
the handle's observable state, may wait while the native resource is released,
crosses the native handle boundary, and consumes the externally owned
resource. Other filesystem Result and legacy exports remain `UNKNOWN` until
their own I/O, mutation, and resource-lifetime contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `closeResult` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive opens a real temporary file, observes a
`Result::Ok(true)` close and the closed state, and removes it in VM and a
separately built native executable. The async negative is rejected with the
same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_close_result_effect_vm_native.sh`.

## Accepted public `std.fs.readChunk` classification slice

The public `std.fs.readChunk` wrapper synchronously reads from an open host
file through `_fs_read_chunk`. Its owner contract marks the callable as
`BLOCKING | UNSAFE_NATIVE`; `readChunkResult`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation,
and resource-lifetime contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `readChunk` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes and flushes a
real temporary file, reads its contents through an open handle, and cleans up
the handle and file in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_read_chunk_effect_vm_native.sh`.

## Accepted public `std.fs.readChunkResult` classification slice

The public `std.fs.readChunkResult` wrapper synchronously reads from an open
host file through `_fs_read_chunk_checked` before constructing its `Result`.
Its owner contract marks both callables as `BLOCKING | UNSAFE_NATIVE`;
`writeChunk`, other filesystem Result exports, and legacy exports remain
`UNKNOWN` until their own I/O, mutation, and resource-lifetime contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`readChunkResult` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, flushes, reopens, and reads a real
temporary file through a checked Result in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic
in both VM and native compiler lanes by
`check_vj_std_fs_read_chunk_result_effect_vm_native.sh`.

## Accepted public `std.fs.writeChunk` classification slice

The public `std.fs.writeChunk` wrapper synchronously writes to an open host
file through `_fs_write_chunk`. Its owner contract marks the callable as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `writeChunkResult`, other filesystem
Result exports, and legacy exports remain `UNKNOWN` until their own I/O,
mutation, and resource-lifetime contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `writeChunk` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes, flushes, closes,
and reads back a real temporary file in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic
in both VM and native compiler lanes by
`check_vj_std_fs_write_chunk_effect_vm_native.sh`.

## Accepted public `std.fs.writeChunkResult` classification slice

The public `std.fs.writeChunkResult` wrapper synchronously writes to an open
host file through `_fs_write_chunk_checked` before constructing its `Result`.
Its owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `flush`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation,
and resource-lifetime contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `writeChunkResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, flushes, closes, and reads back a
real temporary file through a checked `Result` in VM and a separately built
native executable. The async negative is rejected with the same blocking
diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_write_chunk_result_effect_vm_native.sh`.

## Accepted public `std.fs.flush` classification slice

The public `std.fs.flush` wrapper synchronously flushes an open host file
through `_fs_flush_handle`. Its owner contract marks the callable as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `flushResult`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `flush` export, so a project-local lookalike does not
acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes, flushes, closes,
and reads back a real temporary file in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic
in both VM and native compiler lanes by
`check_vj_std_fs_flush_effect_vm_native.sh`.

## Accepted public `std.fs.flushResult` classification slice

The public `std.fs.flushResult` wrapper synchronously flushes an open host
file through `_fs_flush_handle_checked` before constructing its `Result`. Its
owner contract marks both callables as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `seek`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation,
and resource-lifetime contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `flushResult` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, flushes through a checked
`Result::Ok(true)`, closes, and reads back a real temporary file in VM and a
separately built native executable. The async negative is rejected with the
same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_flush_result_effect_vm_native.sh`.

## Accepted public `std.fs.seek` classification slice

The public `std.fs.seek` wrapper synchronously changes the position of an
open host file through `_fs_seek`. Its owner contract marks the callable as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `seekResult`, `tell`, other filesystem
Result exports, and legacy exports remain `UNKNOWN` until their own I/O,
mutation, and resource-lifetime contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `seek` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown Result export, and
lookalike-module negative. The source-backed positive writes, seeks to the
start, reads back, and closes a real temporary file in VM and a separately
built native executable. The async negative is rejected with the same
blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_seek_effect_vm_native.sh`.

## Accepted public `std.fs.seekResult` classification slice

The public `std.fs.seekResult` wrapper synchronously changes the position of
an open host file through `_fs_seek_checked` before constructing its `Result`.
Its owner contract marks the checked callable and public export as
`MUTATING | BLOCKING | UNSAFE_NATIVE`; `tell`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation,
and resource-lifetime contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `seekResult` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, seeks through a checked
`Result::Ok(true)`, reads back, and closes a real temporary file in VM and a
separately built native executable. The async negative is rejected with the
same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_seek_result_effect_vm_native.sh`.

## Accepted public `std.fs.tell` classification slice

The public `std.fs.tell` wrapper synchronously observes the current position
of an open host file through `_fs_tell`. Its owner contract marks the callable
as `BLOCKING | UNSAFE_NATIVE`; `tellResult`, `eof`, other filesystem Result
exports, and legacy exports remain `UNKNOWN` until their own I/O, mutation,
and resource-lifetime contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `tell` export, so a project-local lookalike does
not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown Result export, and lookalike-
module negative. The source-backed positive writes, seeks to the start, reads
the current offset, and closes a real temporary file in VM and a separately
built native executable. The async negative is rejected with the same
blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_tell_effect_vm_native.sh`.

## Accepted public `std.fs.tellResult` classification slice

The public `std.fs.tellResult` wrapper synchronously observes the current
position of an open host file through `_fs_tell_checked` before constructing
its `Result`. Its owner contract marks the checked callable and public export
as `BLOCKING | UNSAFE_NATIVE`; `eof`, other filesystem Result exports, and
legacy exports remain `UNKNOWN` until their own I/O, mutation, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `tellResult` export, so a project-local lookalike does not
acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, seeks to the start, observes the
offset through a checked `Result::Ok(0)`, and closes a real temporary file in
VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_tell_result_effect_vm_native.sh`.

## Accepted public `std.fs.eof` classification slice

The public `std.fs.eof` wrapper synchronously observes the host EOF state of
an open file through `_fs_eof`. Its owner contract marks the callable as
`BLOCKING | UNSAFE_NATIVE`; `eofResult`, other filesystem Result exports, and
legacy exports remain `UNKNOWN` until their own I/O, mutation, and
resource-lifetime contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `eof` export, so a project-local lookalike does not acquire
the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown Result export, and lookalike-
module negative. The source-backed positive writes, seeks, reads to EOF, and
observes the host EOF state on a real temporary file in VM and a separately
built native executable. The async negative is rejected with the same
blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_eof_effect_vm_native.sh`.

## Accepted public `std.fs.eofResult` classification slice

The public `std.fs.eofResult` wrapper synchronously observes the host EOF
state through `_fs_eof_checked` before constructing its `Result`. Its owner
contract marks the checked callable and public export as
`BLOCKING | UNSAFE_NATIVE`; other filesystem Result exports and legacy
exports remain `UNKNOWN` until their own I/O, mutation, and resource-lifetime
contracts are audited. The contract is bound to canonical `std/fs.vj` and the
`eofResult` export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes, seeks, observes EOF through a
checked `Result::Ok`, and closes a real temporary file in VM and a separately
built native executable. The async negative is rejected with the same
blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_eof_result_effect_vm_native.sh`.

## Accepted public `std.fs.isOpenResult` classification slice

The public `std.fs.isOpenResult` wrapper observes the runtime-owned handle
registry through `_fs_is_open_checked`. The owner contract marks the checked
registry observation and public export as `BLOCKING | UNSAFE_NATIVE` because
the native owner serializes access through its handle mutex; it does not mark
the operation `MUTATING`. `isFileHandleResult`, other handle-kind exports,
and legacy exports remain `UNKNOWN` until their own contracts are audited.
The contract is bound to canonical `std/fs.vj` and the `isOpenResult` export,
so a project-local lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes both live and closed states for
a real temporary file in VM and a separately built native executable. The
async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_is_open_result_effect_vm_native.sh`.

## Accepted public `std.fs.isFileHandleResult` classification slice

The public `std.fs.isFileHandleResult` wrapper observes the runtime-owned
handle registry through `_fs_is_file_handle_checked`. The owner contract marks
the checked registry observation and public export as `BLOCKING | UNSAFE_NATIVE`
because the native owner serializes access through its handle mutex; it does
not mark the operation `MUTATING`. `isDirHandleResult`, other handle-kind
exports, and legacy exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`isFileHandleResult` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes live and closed file-handle kind
on a real temporary file in VM and a separately built native executable. The
async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_is_file_handle_result_effect_vm_native.sh`.

## Accepted public `std.fs.isDirHandleResult` classification slice

The public `std.fs.isDirHandleResult` wrapper observes the runtime-owned
handle registry through `_fs_is_dir_handle_checked`. The owner contract marks
the checked registry observation and public export as `BLOCKING | UNSAFE_NATIVE`
because the native owner serializes access through its handle mutex; it does
not mark the operation `MUTATING`. Legacy `isOpen`, other handle-kind exports,
and legacy exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `isDirHandleResult` export,
so a project-local lookalike does not acquire the metadata.

The focused midend test checks the checked builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes live and closed directory-handle
kind on a real temporary directory in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic
in both VM and native compiler lanes by
`check_vj_std_fs_is_dir_handle_result_effect_vm_native.sh`.

## Accepted public `std.fs.isOpen` classification slice

The public `std.fs.isOpen` wrapper observes the runtime-owned handle registry
through `_fs_is_open`. The owner contract marks the synchronous registry
observation and public export as `BLOCKING | UNSAFE_NATIVE` because the native
owner serializes access through its handle mutex; it does not mark the
operation `MUTATING`. Legacy `isFileHandle`, other handle-kind exports, and
legacy exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `isOpen` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes live and closed file-handle
state on a real temporary file in VM and a separately built native executable.
The async negative is rejected with the same blocking diagnostic in both VM
and native compiler lanes by
`check_vj_std_fs_is_open_effect_vm_native.sh`.

## Accepted public `std.fs.isFileHandle` classification slice

The public `std.fs.isFileHandle` wrapper observes the runtime-owned handle
registry through `_fs_is_file_handle`. The owner contract marks the
synchronous registry observation and public export as `BLOCKING | UNSAFE_NATIVE`
because the native owner serializes access through its handle mutex; it does
not mark the operation `MUTATING`. Legacy `isDirHandle`, other handle-kind
exports, and legacy exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`isFileHandle` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes live and closed file-handle kind
on a real temporary file in VM and a separately built native executable. The
async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_is_file_handle_effect_vm_native.sh`.

## Accepted public `std.fs.isDirHandle` classification slice

The public `std.fs.isDirHandle` wrapper observes the runtime-owned handle
registry through `_fs_is_dir_handle`. The owner contract marks the
synchronous registry observation and public export as `BLOCKING | UNSAFE_NATIVE`
because the native owner serializes access through its handle mutex; it does
not mark the operation `MUTATING`. Other handle-kind exports and legacy exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `isDirHandle` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes live and closed directory-handle
kind on a real temporary directory in VM and a separately built native
executable. The async negative is rejected with the same blocking diagnostic in
both VM and native compiler lanes by
`check_vj_std_fs_is_dir_handle_effect_vm_native.sh`.

## Accepted public `std.fs.readDirNext` classification slice

The public `std.fs.readDirNext` wrapper advances the runtime-owned directory
handle through `_fs_read_dir_next`. The owner contract marks the synchronous
directory-stream observation as `BLOCKING | UNSAFE_NATIVE` because the native
owner serializes the complete `readdir` operation through its handle mutex; it
does not mark the operation `MUTATING`. Other filesystem exports remain
`UNKNOWN` until their own contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `readDirNext` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates a real directory entry and
observes it through a live directory handle in VM and a separately built
native executable. The async negative is rejected with the same blocking
diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_read_dir_next_effect_vm_native.sh`.

## Accepted public `std.fs.delete` classification slice

The public `std.fs.delete` wrapper removes a filesystem path through
`_fs_remove`. The owner contract marks the synchronous removal as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because the native owner performs a host
filesystem mutation outside the VJ heap; it does not mark the operation
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their own
contracts are audited. The contract is bound to canonical `std/fs.vj` and the
`delete` export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and removes a real temporary file
in VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_delete_effect_vm_native.sh`.

## Accepted public `std.fs.listDir` classification slice

The public `std.fs.listDir` wrapper reads a directory through `_fs_read_dir`.
The owner contract marks the synchronous directory listing as
`BLOCKING | UNSAFE_NATIVE` because the native owner performs host filesystem
I/O outside the VJ heap; it does not mark the operation `MUTATING` or
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their
own contracts are audited. The contract is bound to canonical `std/fs.vj` and
the `listDir` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and observes two real directory
entries in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler lanes
by `check_vj_std_fs_list_dir_effect_vm_native.sh`.

## Accepted public `std.fs.mkdir` classification slice

The public `std.fs.mkdir` wrapper creates a directory through `_fs_mkdir`. The
owner contract marks the synchronous creation as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because the native owner performs a host
filesystem mutation outside the VJ heap; it does not mark the operation
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their own
contracts are audited. The contract is bound to canonical `std/fs.vj` and the
`mkdir` export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates a real child directory under a
temporary parent in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_mkdir_effect_vm_native.sh`.

## Accepted public `std.fs.mkdirAll` classification slice

The public `std.fs.mkdirAll` wrapper recursively creates a directory tree
through `_fs_mkdir_all`. The owner contract marks the synchronous recursive
creation as `MUTATING | BLOCKING | UNSAFE_NATIVE` because the native owner
performs host filesystem mutations outside the VJ heap; it does not mark the
operation `RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN`
until their own contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `mkdirAll` export, so a project-local lookalike does not
acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates a real nested directory tree
under a temporary parent in VM and a separately built native executable. The
async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_mkdir_all_effect_vm_native.sh`.

## Accepted public `std.fs.permissions` classification slice

The public `std.fs.permissions` wrapper observes portable permission bits
through `_fs_permissions`. The owner contract marks the synchronous host
`stat` operation as `BLOCKING | UNSAFE_NATIVE` because it consults filesystem
state outside the VJ heap; it does not mark the operation `MUTATING` or
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their
own contracts are audited. The contract is bound to canonical `std/fs.vj` and
the `permissions` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes permissions on a real temporary
file in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler
lanes by `check_vj_std_fs_permissions_effect_vm_native.sh`.

## Accepted public `std.fs.setPermissions` classification slice

The public `std.fs.setPermissions` wrapper applies portable permission bits
through `_fs_set_permissions`. The owner contract marks the synchronous host
`chmod` operation as `MUTATING | BLOCKING | UNSAFE_NATIVE` because it changes
filesystem state outside the VJ heap and crosses a host boundary; it does not
mark the operation `RESOURCE_CONSUMING`. Other filesystem exports remain
`UNKNOWN` until their own contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `setPermissions` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive changes and re-reads permission bits on a
real temporary file in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_set_permissions_effect_vm_native.sh`.

## Accepted public `std.fs.tempFile` classification slice

The public `std.fs.tempFile` wrapper creates a unique caller-owned temporary
file through `_fs_temp_file`. The owner contract marks the synchronous
creation as `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because
the native owner mutates host filesystem state, performs blocking temporary
file allocation, crosses the VJ/native boundary, and returns a resource whose
cleanup remains the caller's responsibility. Other filesystem exports remain
`UNKNOWN` until their own contracts are audited. The contract is bound to
canonical `std/fs.vj` and the `tempFile` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates, observes, and removes a real
temporary file in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_temp_file_effect_vm_native.sh`.

## Accepted public `std.fs.tempDir` classification slice

The public `std.fs.tempDir` wrapper creates a unique caller-owned temporary
directory through `_fs_temp_dir`. The owner contract marks the synchronous
creation as `MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because
the native owner mutates host filesystem state, performs blocking temporary
directory allocation, crosses the VJ/native boundary, and returns a resource
whose cleanup remains the caller's responsibility. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `tempDir` export, so a project-local lookalike
does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates, observes, and removes a real
temporary directory in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_temp_dir_effect_vm_native.sh`.

## Accepted public `std.fs.tempPath` classification slice

The public `std.fs.tempPath` wrapper resolves the platform temporary
directory through `_fs_temp_path`. The owner contract marks the synchronous
host-directory lookup as `BLOCKING | UNSAFE_NATIVE` because it crosses the
VJ/native boundary and consults host configuration; it does not mark the
operation `MUTATING` or `RESOURCE_CONSUMING` because it creates no filesystem
resource. Other filesystem exports remain `UNKNOWN` until their own contracts
are audited. The contract is bound to canonical `std/fs.vj` and the
`tempPath` export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive resolves and validates the real host
temporary directory in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_temp_path_effect_vm_native.sh`.

## Accepted public `std.fs.readChecked` classification slice

The public `std.fs.readChecked` wrapper performs a checked host file read
through `_fs_read_checked`. The owner contract marks the synchronous read as
`BLOCKING | UNSAFE_NATIVE` because it performs filesystem I/O outside the VJ
heap; it does not mark the operation `MUTATING` or `RESOURCE_CONSUMING`.
Other filesystem exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the `readChecked`
export, so a project-local lookalike does not acquire the metadata.

The focused midend test checks the builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes and reads real file contents in VM
and a separately built native executable. The async negative is rejected with
the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_read_checked_effect_vm_native.sh`.

## Accepted public `std.fs.readResult` classification slice

The public `std.fs.readResult` wrapper performs a checked host file read
through `_fs_read_checked` and converts its error boundary into a canonical
`Result`. The owner contract marks the synchronous read as
`BLOCKING | UNSAFE_NATIVE` because it performs filesystem I/O outside the VJ
heap; it does not mark the operation `MUTATING` or
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their
own contracts are audited. The contract is bound to canonical `std/fs.vj`
and the `readResult` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the trusted public symbol, IR-reference, both
effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive writes and reads real file contents through a `Result`
in VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_read_result_effect_vm_native.sh`.

## Accepted public `std.fs.writeChecked` classification slice

The public `std.fs.writeChecked` wrapper performs a checked host file write
through `_fs_write_checked`. The owner contract marks the synchronous write as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `writeChecked` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive writes and reads real temporary-file
contents in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler lanes
by `check_vj_std_fs_write_checked_effect_vm_native.sh`.

## Accepted public `std.fs.writeResult` classification slice

The public `std.fs.writeResult` wrapper performs a checked host file write
through `_fs_write_checked` and converts its error boundary into a canonical
`Result`. The owner contract marks the synchronous write as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `writeResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all
three effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive writes and reads real file contents through a `Result`
in VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_write_result_effect_vm_native.sh`.

## Accepted public `std.fs.listDirChecked` classification slice

The public `std.fs.listDirChecked` wrapper performs a checked host directory
listing through `_fs_list_dir_checked`. The owner contract marks the
synchronous listing as `BLOCKING | UNSAFE_NATIVE` because it performs
filesystem I/O outside the VJ heap; it does not mark the operation `MUTATING`
or `RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until
their own contracts are audited. The contract is bound to canonical
`std/fs.vj` and the `listDirChecked` export, so a project-local lookalike does
not acquire the metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates real directory entries and lists
them in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler lanes
by `check_vj_std_fs_list_dir_checked_effect_vm_native.sh`.

## Accepted public `std.fs.listDirResult` classification slice

The public `std.fs.listDirResult` wrapper performs a checked host directory
listing through `_fs_list_dir_checked` and converts its error boundary into a
canonical `Result`. The owner contract marks the synchronous listing as
`BLOCKING | UNSAFE_NATIVE` because it performs filesystem I/O outside the VJ
heap; it does not mark the operation `MUTATING` or
`RESOURCE_CONSUMING`. Other filesystem exports remain `UNKNOWN` until their
own contracts are audited. The contract is bound to canonical `std/fs.vj` and
the `listDirResult` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the trusted public symbol, IR-reference, both
effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive creates real directory entries and observes them
through a `Result` in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_list_dir_result_effect_vm_native.sh`.

## Accepted public `std.fs.mkdirAllChecked` classification slice

The public `std.fs.mkdirAllChecked` wrapper performs checked host directory
creation through `_fs_mkdir_all_checked`. The owner contract marks the
synchronous operation as `MUTATING | BLOCKING | UNSAFE_NATIVE` because it
mutates host filesystem state and performs the operation outside the VJ heap.
Other filesystem exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`mkdirAllChecked` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and removes a real nested
directory tree in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_mkdir_all_checked_effect_vm_native.sh`.

## Accepted public `std.fs.deleteChecked` classification slice

The public `std.fs.deleteChecked` wrapper performs checked host filesystem
deletion through `_fs_delete_checked`. The owner contract marks the
synchronous operation as `MUTATING | BLOCKING | UNSAFE_NATIVE` because it
mutates host filesystem state and performs the operation outside the VJ heap.
Other filesystem exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`deleteChecked` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and removes a real temporary file
in VM and a separately built native executable. The async negative is rejected
with the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_delete_checked_effect_vm_native.sh`.

## Accepted public `std.fs.deleteResult` classification slice

The public `std.fs.deleteResult` wrapper performs checked host filesystem
deletion through `_fs_delete_checked` and converts its error boundary into a
canonical `Result`. The owner contract marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `deleteResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all
three effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive deletes a real temporary file through a `Result` in VM
and a separately built native executable. The async negative is rejected with
the same blocking diagnostic in both VM and native compiler lanes by
`check_vj_std_fs_delete_result_effect_vm_native.sh`.

## Accepted public `std.fs.permissionsChecked` classification slice

The public `std.fs.permissionsChecked` wrapper performs checked host
filesystem permission observation through `_fs_permissions_checked`. The owner
contract marks the synchronous operation as `BLOCKING | UNSAFE_NATIVE` because
it reads host filesystem state and performs the operation outside the VJ heap.
Other filesystem exports remain `UNKNOWN` until their own contracts are
audited. The contract is bound to canonical `std/fs.vj` and the
`permissionsChecked` export, so a project-local lookalike does not acquire the
metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, both effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive observes permissions on a real temporary
file in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler lanes
by `check_vj_std_fs_permissions_checked_effect_vm_native.sh`.

## Accepted public `std.fs.permissionsResult` classification slice

The public `std.fs.permissionsResult` wrapper performs checked host filesystem
permission observation through `_fs_permissions_checked` and converts its
error boundary into a canonical `Result`. The owner contract marks the
synchronous operation as `BLOCKING | UNSAFE_NATIVE` because it reads host
filesystem state and performs the operation outside the VJ heap. Other
filesystem exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `permissionsResult` export,
so a project-local lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, both
effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive observes permissions on a real temporary file through a
`Result` in VM and a separately built native executable. The async negative is
rejected with the same blocking diagnostic in both VM and native compiler lanes
by `check_vj_std_fs_permissions_result_effect_vm_native.sh`.

## Accepted public `std.fs.setPermissionsChecked` classification slice

The public `std.fs.setPermissionsChecked` wrapper performs checked host
filesystem permission mutation through `_fs_set_permissions_checked`. The
owner contract marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `setPermissionsChecked` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all three effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive changes and observes permissions on a real
temporary file in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_set_permissions_checked_effect_vm_native.sh`.

## Accepted public `std.fs.setPermissionsResult` classification slice

The public `std.fs.setPermissionsResult` wrapper performs checked host
filesystem permission mutation through `_fs_set_permissions_checked` and
converts its error boundary into a canonical `Result`. The owner contract
marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `setPermissionsResult` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all
three effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive changes and observes permissions on a real temporary
file through a `Result` in VM and a separately built native executable. The
async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_set_permissions_result_effect_vm_native.sh`.

## Accepted public `std.fs.tempFileChecked` classification slice

The public `std.fs.tempFileChecked` wrapper performs checked host temporary-file
creation through `_fs_temp_file_checked`. The owner contract marks the
synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because it creates
and retains a caller-owned external filesystem resource, mutates host
filesystem state, and performs the operation outside the VJ heap. Other
filesystem exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `tempFileChecked` export, so
a project-local lookalike does not acquire the metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and removes a real caller-owned
temporary file in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_temp_file_checked_effect_vm_native.sh`.

## Accepted public `std.fs.tempFileResult` classification slice

The public `std.fs.tempFileResult` wrapper performs checked host temporary-file
creation through `_fs_temp_file_checked` and converts its error boundary into a
canonical `Result`. The owner contract marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because it creates
and retains a caller-owned external filesystem resource, mutates host
filesystem state, and performs the operation outside the VJ heap. Other
filesystem exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `tempFileResult` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all four
effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive creates and removes a real caller-owned temporary file
through a `Result` in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_temp_file_result_effect_vm_native.sh`.

## Accepted public `std.fs.tempDirChecked` classification slice

The public `std.fs.tempDirChecked` wrapper performs checked host
temporary-directory creation through `_fs_temp_dir_checked`. The owner contract
marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because it creates
and retains a caller-owned external filesystem resource, mutates host
filesystem state, and performs the operation outside the VJ heap. Other
filesystem exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `tempDirChecked` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the private builtin row, trusted public symbol,
IR-reference, all four effect dimensions, unknown export, and lookalike-module
negative. The source-backed positive creates and removes a real caller-owned
temporary directory in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by
`check_vj_std_fs_temp_dir_checked_effect_vm_native.sh`.

## Accepted public `std.fs.tempDirResult` classification slice

The public `std.fs.tempDirResult` wrapper performs checked host
temporary-directory creation through `_fs_temp_dir_checked` and converts its
error boundary into a canonical `Result`. The owner contract marks the
synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE | RESOURCE_CONSUMING` because it creates
and retains a caller-owned external filesystem resource, mutates host
filesystem state, and performs the operation outside the VJ heap. Other
filesystem exports remain `UNKNOWN` until their own contracts are audited. The
contract is bound to canonical `std/fs.vj` and the `tempDirResult` export, so a
project-local lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all four
effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive creates and removes a real caller-owned temporary
directory through a `Result` in VM and a separately built native executable.
The async negative is rejected with the same blocking diagnostic in both VM and
native compiler lanes by
`check_vj_std_fs_temp_dir_result_effect_vm_native.sh`.

## Accepted public `std.fs.mkdirAllResult` classification slice

The public `std.fs.mkdirAllResult` wrapper performs checked host directory
creation through `_fs_mkdir_all_checked` and converts its error boundary into
a canonical `Result`. The owner contract marks the synchronous operation as
`MUTATING | BLOCKING | UNSAFE_NATIVE` because it mutates host filesystem state
and performs the operation outside the VJ heap. Other filesystem exports
remain `UNKNOWN` until their own contracts are audited. The contract is bound
to canonical `std/fs.vj` and the `mkdirAllResult` export, so a project-local
lookalike does not acquire the metadata.

The focused midend test checks the trusted public symbol, IR-reference, all
three effect dimensions, unknown export, and lookalike-module negative. The
source-backed positive creates and removes a real nested directory tree
through a `Result` in VM and a separately built native executable. The async
negative is rejected with the same blocking diagnostic in both VM and native
compiler lanes by `check_vj_std_fs_mkdir_all_result_effect_vm_native.sh`.
