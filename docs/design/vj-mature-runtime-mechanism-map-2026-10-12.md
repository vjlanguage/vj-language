# VJ Mature-Runtime Mechanism Map

## Purpose

VJ will use mature language mechanisms as design inputs while keeping one
package and runtime contract. The five execution tiers are coordinated modes of
one checked program; they are not independent runtimes or permanent selectors.

## Selected mechanisms

| VJ boundary | Mature mechanisms | VJ decision | Required invariant |
|---|---|---|---|
| Package identity and reusable interfaces | Go export data, Rust crate metadata, JVM class metadata, .NET assemblies | Publish authenticated, versioned interface data and checked executable aggregates | Compiler identity, source fingerprints, dependency closure, and export ownership must match before publication |
| Incremental semantic work | Rust query-style dependency invalidation, Swift dependency scanning, LLVM ThinLTO summaries | Reuse declaration and checked-body products by dependency identity; reopen only invalidated owners | A stale product fails closed; source fallback is semantically equivalent and explicitly observable |
| Values and call sites | V8 tagged values and inline caches, LuaJIT traces, JVM tiered compilation | Keep one checked value model and promote call sites from typed slots to native, JIT, trace, or AOT representations | Promotion and deoptimization preserve value identity, effects, exceptions, and cancellation |
| Memory and ownership | Rust ownership/RAII, Go stack growth and arenas, JVM/.NET managed heaps | Make roots, lifetimes, host resources, and cancellation ownership explicit in the runtime contract | Every published task, frame, resource, and callback has one owner and one release path |
| Scheduling and concurrency | Go work-stealing scheduler, Swift actors, JVM structured concurrency, Node/libuv host loop | Keep scheduler state separate from language frames and make host effects resumable | Await, cancellation, failure settlement, and shutdown are idempotent and observable |
| Host effects and ABI | Node/libuv handles, JVM/.NET stable host boundaries | Admit typed host capabilities once and route all effects through the same scheduler/resource protocol | No hidden global capability, duplicate callback, or untracked native handle |
| Errors and invalidation | Rust `Result`, Swift cancellation propagation, .NET exception metadata | Carry typed failure and cancellation through every tier and package boundary | A failed promotion or invalidation cannot silently execute an older body |

## Current implementation consequence

The authenticated standard-library semantic pack is the first reusable package
boundary. The 2026-10-12 VJ-only evidence shows that it removes most standard
library semantic analysis from one representative source check. Application
modules still use the package discovery and body-admission path, so this is an
implemented boundary, not completion of the package redesign.

The next implementation must make application dependencies body-complete checked
owners that can be persisted and loaded without reopening source. It must retain
full static validation for the entry closure, publish an immutable checked graph,
and invalidate by package identity and dependency fingerprint. Only after that
owner passes the Express and VJ Blog correctness gates should new Node comparison
runs resume.

## Non-async mechanisms to adopt next

Asynchronous control flow is only one part of the redesign. The synchronous
startup and execution path will also use established mechanisms where they fit:

1. **Package metadata and loading**: use a Go-export-data and JVM-class-file
   style immutable, versioned runtime image. Authentication and structural
   validation happen once at the package boundary; the process then adopts
   validated tables through bounded views instead of rebuilding per-function
   maps and plans.
2. **Semantic reuse**: use Rust-query and Swift-dependency-scanning style
   dependency identities. A changed declaration invalidates only its owning
   package and dependants; an unchanged package is loaded from its checked
   product and never reopened through source fallback.
3. **Execution representation**: use V8-style tagged value invariants and
   inline-cache feedback, LuaJIT-style trace guards, and JVM-style tier
   promotion. These are representations of one checked program, not separate
   runtimes. Every promotion must retain the same value, effect, exception,
   and cancellation semantics.
4. **Native optimization**: use LLVM ThinLTO-style summaries and code-object
   ownership. Cross-function optimization consumes authenticated summaries and
   publishes one relocatable image; it must not trigger a second semantic or
   execution-plan construction at startup.
5. **Memory and resource safety**: use Rust ownership/RAII for release paths,
   Go-style bounded arenas for short-lived compiler data, and JVM/.NET-style
   tracing only for language-owned references. Host handles remain explicit
   capabilities with one owner and one shutdown path.
6. **Errors and tooling**: use Rust `Result`-like typed failures, Swift-style
   cancellation propagation, and JVM/.NET metadata-rich diagnostics. Package
   invalidation, failed promotion, and shutdown must be observable and fail
   closed. Debuggers, profilers, and language services consume the same
   published metadata rather than maintaining a second semantic model.

The first implementation boundary is the authenticated runtime image. The
current startup trace shows that `cpp.restore.value-layouts`, function-layout
hydration, frame/block reconstruction, and operation-plan reconstruction are
still materializing runtime objects after artifact validation. The replacement
will keep validation but make the validated image the immutable source of these
objects, with explicit relocation only for process addresses and host
capabilities. This is the architectural fix for startup cost; changing the
implementation language alone cannot remove it.

The application package now also exposes a shared immutable prelude view. Each
dependency retains its own mutable symbol table and full semantic passes, but
builtin names are resolved from the package root rather than re-registering the
entire builtin catalogue per module. This follows the prelude boundary used by
mature language toolchains. It removes duplicate setup work without changing
module scope ownership. Host-contract symbols published by the first checked
dependency are now also visible through that package prelude, so later
dependencies can reuse the authenticated declaration instead of redefining it.
Concrete imported function signatures are cached once per package type space,
following the immutable query-result model used by Rust-style incremental
frontends; individual analyzers retain only local lookup entries.
Re-export lookup now uses a module-local name-to-record table rather than
scanning every exported declaration for each alias, matching the hash-indexed
export tables used by package metadata formats.
The semantic importer now reads that persistent table directly, avoiding a
temporary composite key allocation on every named import.
Package-level semantic ownership is now represented by `PackageSemanticOwner`.
It is the single owner of the package TypeContext, immutable prelude, and
cross-module imported-function products; `PackageCompilationSession` owns graph
metadata and delegates semantic identity to it. The loader keeps its type
context pointer only as a migration handle for callers that have not yet moved
to the owner accessor. This makes the package boundary explicit without
claiming that all per-module semantic passes have been eliminated.

Package admission now has an explicit two-phase boundary. Application
dependencies first publish declarations and signatures with deferred bodies;
the package then completes every deferred body from both the discovered graph
and the loader's authoritative cache before checked-graph publication. This
keeps full static validation while preventing an interface-only owner from
crossing into execution. Indirect re-export leaves are included through the
cache because they may be loaded while import bindings are being resolved.
Compiler-host setup publication is also guarded by the package owner: the first
package analyzer publishes the shared setup declarations and later analyzers
reuse the immutable prelude. Their type-resolution checks still run, so this
removes duplicate setup work without weakening static validation.
