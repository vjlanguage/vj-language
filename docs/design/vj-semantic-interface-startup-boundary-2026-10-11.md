# Semantic Interface Startup Boundary

## Finding

The repository contains a versioned semantic interface pack reader and writer
(`module_semantic_pack_load*` and `module_semantic_pack_write`), but the current
ordinary CLI source path does not call either API. `src/main.cpp` creates a
fresh module loader and runs full source semantic analysis; imported standard
library modules therefore enter the source parser and analyzer path on every
cold `vj run`. Existing environment variables and checks only point at missing
pack files, so they do not prove that a pack is active.

This is a structural startup problem. The component runtime can lower only
after semantic ownership exists, so runtime-side allocation changes cannot
remove this repeated dependency analysis.

## Mature implementation comparison

- Go publishes export data for package interfaces and type checking consumes
  that data without reparsing package bodies.
- Rust publishes crate metadata and monomorphizes bodies only when reachable
  code requires them.
- JVM languages load verified class metadata and defer method bytecode work
  until execution or compilation needs it.

The shared mechanism is an authenticated, versioned interface boundary. It is
not a runtime cache shortcut: source fingerprints, compiler identity, export
ownership, and dependency closure must be validated before publication.

## Required redesign

1. Make the installed standard library interface pack an explicit input to the
   ordinary source loader, with a compiler-input fingerprint derived from the
   same build identity used to create the pack.
2. Hydrate only the entry's transitive imported interface closure. Keep the
   application source module as the checked source owner so full static checks
   still run for application code and uncalled application bodies.
3. Let component lowering consume the hydrated interfaces and the reachable
   application executable closure. Do not deserialize or lower dependency
   bodies unless an admitted reference requires them.
4. Fail closed on missing, stale, or mismatched packs and record the fallback
   reason in the startup trace. A source fallback must remain semantically
   equivalent and must never be mistaken for a warm result.

## Current status

The ordinary CLI now has a product integration point with deterministic
discovery. `VJ_STDLIB_SEMANTIC_PACK` takes precedence; when it is absent, the
launcher checks only the installed `stdlib.vjsi`/`std.vjsi` locations beside
the configured standard-library root, artifact root, or executable prefix. It
never scans arbitrary directories. It loads a pack when a configured or
discovered file is present and uses the build's
`VJ_SEMANTIC_INPUT_FINGERPRINT` by default; a
`VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT` value can override it for an explicitly
matching producer. It calls
`module_semantic_pack_load_for_entry` before application semantic analysis. The
loader authenticates the pack and hydrates only the entry-reachable dependency
closure. A path without a fingerprint is not trusted and does not activate the
pack unless the compiled build identity supplies the fingerprint; a real
configured or discovered pack that fails authentication or closure validation
rejects startup rather than silently changing semantics. If no installed pack
is found, the source path remains the explicit fallback and is not reported as
an artifact or warm result. Automatic discovery additionally requires the pack to authenticate as an
installed-dependency pack; application interface packs are never selected
implicitly. An installed executable pack must name a separately authenticated
checked aggregate. A declaration-only installed pack may be used for static
checking only and is rejected before executable lowering. The focused
producer/consumer check also copies the standard-library tree into a fresh
installation root and verifies both the pack and its aggregate owner.

The producer-side CLI boundary has two explicit outputs:
`vj build <entry.vj> --emit semantic-interface -o <interfaces.vjsi>` publishes
an application-scoped interface pack without coupling it to an executable
aggregate, while `--emit semantic-pack` publishes a relocatable
installed-dependency pack. `VJ_BYTECODE_AGGREGATE_OUTPUT` is required for `--emit semantic-pack`; an
executable package requires that separately authenticated checked aggregate
owner. A pack without that owner is declaration-only and cannot cross the
executable lowering boundary. Both use the compiled
`VJ_SEMANTIC_INPUT_FINGERPRINT` and record the canonical CLI producer identity.
This separation keeps semantic export data independently reusable, as in Go
export data and Rust crate metadata, while retaining fail-closed validation
when a pack claims an installed executable owner. The previous source-owned
promotion path has been deleted. A declaration-only pack remains valid for
static import checking, but executable lowering rejects it until the
body-complete package owner exists.

Installed dependency packs are relocatable across installation roots. The
recorded logical module identity is resolved against the consumer's current
standard-library root; if copied-file metadata differs, the loader
authenticates the relocated source by content hash. Application packs retain
their existing metadata boundary unless strict source checking is enabled.
The focused relocation check authenticates the copied pack and aggregate. The
aggregate-owned executable lane remains pending until the checked graph can
link the aggregate's body owner without source promotion.

The interface format also records the type-table identity for every exported
symbol. This is required for re-exported nominal types: a forwarding module may
have no local declaration, but its consumer still needs the authenticated type
owner to construct the same declaration boundary without reopening source. The
format version is 13, and older packs fail closed. The application interface
producer and consumer have been exercised through `vj build ... --emit
semantic-interface` followed by `vj check` on `vjblog/api.vj`; this validates
metadata hydration and full static checking, but does not establish runtime
performance parity.
