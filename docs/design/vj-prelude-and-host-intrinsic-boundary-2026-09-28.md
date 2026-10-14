# Prelude and Host Intrinsic Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Replacement boundary selected; typed monomorphic prelude declarations, pre-execution host ABI linking, synchronous `std.io`/`std.json` adapters, and the clock/date adapters described below are implemented; broader application-service coverage remains incomplete
Scope: Name visibility and type contracts for language built-ins, standard-library functions, and compiler/runtime operations

## Decision

The replacement compiler uses three distinct ownership boundaries:

1. **Language prelude.** A small, explicit set of names required by the
   language is visible without imports. Each value has a compiler-owned
   declaration and type contract. Names do not become callable merely because
   they appear in a name table.
2. **Standard library.** Ordinary user-facing capabilities live in imported
   modules and are type-checked as module declarations. A standard-library
   wrapper may call a host operation, but that implementation detail does not
   make the operation a process-wide source name.
3. **Host intrinsics.** Runtime or compiler operations are declared through
   immutable toolchain-owned host-interface modules. A host module is an
   explicit node in the static module graph, not fabricated VJ source and not
   a source file. Only compiler-owned standard-library modules may import the
   reserved intrinsic namespace. Intrinsics have explicit argument, result,
   failure, effect, and ownership contracts before code generation can use
   them.

Ordinary monomorphic callable declarations use ordinary function types. A
type-dependent operation must instead use a compiler-known call form or a
future generic/trait mechanism that expresses its real rule. It must not be
given a misleading `any` signature to make the checker accept it. Dynamic
behavior may use `any` only where the language API deliberately exposes a
dynamic boundary.

The legacy compiler's global builtin registration and native contract tables
are behavioral inventory only. They do not define the replacement prelude,
host ABI, or public standard-library surface.

## Evidence from mature implementations

Go's specification says built-in functions do not have ordinary Go function
types and can only appear in call expressions; some accept a type as an
argument. This keeps operations whose typing depends on context from being
misrepresented as first-class function values. VJ adopts the separation
between ordinary functions and compiler-known type-dependent operations, but
does not copy Go's exact built-in set or type rules. Source:
[Go specification: built-in functions](https://go.dev/ref/spec#Built-in_functions).

Rust documents compiler-known standard-library types and traits separately
from general language types. Its `core::intrinsics` documentation calls those
operations implementation details and recommends stable wrapper functions.
VJ adopts a narrow compiler/runtime boundary with ordinary library wrappers;
it does not copy Rust's unsafe contract or stability policy. Sources:
[Rust special types and traits](https://doc.rust-lang.org/reference/special-types-and-traits.html),
[Rust core intrinsics](https://doc.rust-lang.org/core/intrinsics/).

The useful common mechanism is explicit ownership: language semantics,
ordinary library APIs, and backend/runtime operations are not one undifferentiated
global namespace. The cost is additional interface declarations and a stricter
integration boundary. This is appropriate because it permits whole-program
checking without exposing runtime implementation names as accidental language
features.

Clock APIs keep wall time separate from elapsed time. Rust's `SystemTime` and
`Instant` make this distinction explicit; Go's `time` package similarly
preserves a monotonic reading for elapsed-time operations while exposing wall
clock behavior for calendar and timestamp work. VJ exposes Unix seconds and
milliseconds for externally meaningful timestamps, a process-relative
monotonic millisecond counter for elapsed durations, and asynchronous sleep as
a task. UTC parsing returns an optional timestamp on invalid input instead of
an in-band negative sentinel. Calendar formatting and parsing are delegated to
Chrono rather than reimplementing calendar rules in the host adapter. Sources:
[Rust `SystemTime`](https://doc.rust-lang.org/std/time/struct.SystemTime.html),
[Rust `Instant`](https://doc.rust-lang.org/std/time/struct.Instant.html),
[Go `time`](https://pkg.go.dev/time),
[Chrono `NaiveDateTime`](https://docs.rs/chrono/latest/chrono/struct.NaiveDateTime.html).

## Source inventory and limits

A textual scan found 776 distinct underscore-prefixed call spellings in
non-test `.vj` files below `stdlib/`. This is not a builtin count: it includes
wrapper-local helpers and application/library implementation functions. The
legacy semantic registration and contract headers also contain large groups
of broad `any` contracts and variadic operations. Neither source is sufficient
to derive accurate replacement signatures.

A current Rust CLI diagnostic of the 85-source VJBlog/Express import closure
against the legacy standard-library source reports 465 unresolved names:
435 underscore-prefixed runtime calls and 30 other globals, across 26 source
files in the earlier snapshot. These represent 394 distinct unresolved names.
The selected production source has since removed its legacy array calls and
direct `std.array` imports. The refreshed legacy-overlay probe reports the
same unresolved-name total across 27 source files because the old `std.json`
still imports the old `std.array`; the replacement's default import path does
not. The fresh ordinary CLI probe on 2026-09-28 finds 18 directly imported
`std.*` modules across VJBlog and Express, with eight missing from the
replacement root: `std.object`, `std.dispatch`, `std.promise`, `std.net`,
`std.process`, `std.crypto`, `std.task`, and `std.markdown`. The missing imports
are concentrated in the old Express product graph; they are not a request to
recreate its intrinsic surface. The new `std.url` query parser is implemented
for migration to the replacement request/router model. These workload counts
do not define a host ABI or justify porting the legacy intrinsic table.
`std.env` is now implemented as an owned environment snapshot; see the
[environment runtime boundary](vj-environment-runtime-boundary-2026-09-28.md)
and the dated [VJBlog replacement standard-library
inventory](../research/vjblog-replacement-standard-library-blockers-2026-09-28.md).
The replacement now provides `std.clock` and `std.datetime`; VJBlog and the
Express source use the new APIs for timestamps, elapsed measurements, UTC
formatting/parsing, and asynchronous worker delays. The full VJBlog graph still
still needs process, crypto, task, markdown, and migrated HTTP/database
composition; the legacy Express imports also mention object, dispatch,
promise, and network modules. Filesystem path/metadata and environment access
are implemented, but file contents and application migration remain incomplete.

Before adding an intrinsic, the implementation must identify its actual
runtime owner and source callers, define the typed contract and failure/effect
behavior, and prove the wrapper uses it. Undocumented or unused legacy entries
do not migrate automatically.

## Implementation boundary

The replacement semantic session owns prelude declaration IDs and lowers
source-independent monomorphic signatures into its own type arena. Current
prototype types include built-ins, arrays, optionals, and nested function
types. This supports ordinary fixed-signature calls but is not a complete
prelude model: generic declarations, overloads, effects, nominal host handles,
and type-dependent call forms are not implemented.

The replacement graph and resolver distinguish a canonical source identity
from a toolchain host-module identity. The graph owns nodes of both kinds, with
distinct typed ID spaces so a source module ID cannot be mistaken for a host
module ID. Source nodes own source, syntax, imports, and bodies; host nodes own
immutable ABI declarations and no source or body. Import deduplication uses
the canonical source identity or stable host-module identity, never a display
name alone.
Declaration collection exposes host function signatures beside source
declarations, while body checking skips host declarations because there is no
source body. Typed CFG retains the selected host ABI declarations.
Interpreter construction calls the active host runtime's link hook before
module initialization; a hostless runtime rejects any program with host
modules. A production adapter must validate stable module names, ABI versions,
and function signatures in that hook. A source-level declaration alone is not
evidence that the active runtime provides the operation.

This keeps source loading and parsing out of the host ABI while preserving one
graph-wide name/type-checking boundary. It does require a graph API change and
an explicit trust boundary in package resolution; those are root-owner changes
for the replacement, not adapters around the current source-only graph.

Each host-interface declaration has a stable toolchain ABI key and a
session-local declaration identity. The host interface stores source-independent
type descriptors, never `TypeId`s. Semantic analysis lowers each descriptor
into the active type arena. A host graph node records the selected interface
identity and its declarations but has no source buffer or executable body.
Diagnostics for an invalid call point to the source call site; missing or
version-mismatched host declarations are toolchain/link failures before user
effects. The runtime resolves a checked host declaration through its stable
ABI key. Host calls also need an explicit ownership/lifetime contract before
they can cross async, request, or thread boundaries.

The resolver accepts `intrinsic.<module>` only when the importer is a
compiler-owned standard-library source within the selected toolchain root.
User packages may import the public `std.<module>` wrappers but cannot import
the intrinsic namespace directly. Provenance comes from the resolver's
canonical package owner, never from a source-controlled name or path string
provided by the importing module.

## Migration and acceptance

1. Implemented: name resolution retains explicit prelude binding identities.
2. Implemented: callable prelude declarations can carry monomorphic signatures
   that are lowered into the active type arena; duplicate callable names are
   rejected, and call sites are checked against the declared argument/result
   types.
3. Implemented: source-free host-interface modules are explicit graph nodes
   with a stable module name/ABI version key and session-local host module and
   function IDs. Duplicate imports deduplicate to one node; conflicting
   declarations for one identity fail. The parser is called only for source
   nodes.
4. Implemented: package resolution exposes the reserved intrinsic namespace
   only to source paths inside the toolchain standard-library root and rejects
   application packages rooted within that root. Host imports support named
   functions only; default and namespace imports fail semantic validation.
5. Partially implemented: `intrinsic.io` provides stdout writes,
   `intrinsic.json` provides JSON parse/stringify/validation,
   `intrinsic.env` provides owned process-environment snapshot access, and
   `intrinsic.url` provides ordered form-urlencoded query pairs through the
   `std.url` wrapper. Filesystem path/metadata, clock/date, HTTP, and SQLite
   adapters are also present at their typed boundaries; full application
   lifecycle and behavior remain incomplete.
6. Not started: model generic/type-dependent call contracts, failures, effects,
   and host-value ownership without erasing them to `any`.
7. Partially implemented: source wrappers for `std.io` and `std.json` pass
   static checking and process-level behavior tests. The complete replacement
   standard library has not been checked or validated.
8. Partially implemented: the Rust `vj` binary target runs synchronous
   zero-argument programs through the source driver. It is not wired into the
   repository's current launcher, and no fixed application workload or
   performance metric has been validated.

## Acceptance gates

- A source import resolves to one canonical source module; an intrinsic import
  resolves to one host module from the selected toolchain interface.
- Repeated imports of one source or host module produce one graph node and one
  declaration identity per exported item.
- User packages cannot resolve any intrinsic namespace path, even if they
  guess a valid host module or ABI key. Compiler-owned standard-library
  modules can resolve only the host modules shipped by their selected
  toolchain.
- Host declarations are checked with the same type compatibility rules as
  source functions and remain bodyless external declarations in the checked
  program.
- An absent or incompatible host ABI key is diagnosed before user initializers,
  listeners, database mutations, or other program effects.
- The graph never invents source text for a host module, and the parser is never
  called for a host node.
- Host contracts state sync/async behavior, failure mapping, and ownership
  before the runtime exposes any operation that can suspend or retain values.
- These structural and semantic gates do not count as performance evidence;
  ordinary cold-source and warm-artifact application benchmarks remain
  required.
