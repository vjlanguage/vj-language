# Inline module declaration and checking ownership

Status: implemented in the C++ semantic owner. All five actual product strategies
passed the fixed lexical admission fixtures; broader language and performance
acceptance remains incomplete. C++ only.

## Confirmed ordinary-product failures

Capture: `cpp-source-scope-callable-qualified-2026-10-04`. The exact Native
ReleaseFast executable is identified by `native-rejected-identity.json`.

1. `scopeCallableEntry.vj` rejects the integer overload call because registration
   looks up one qualified symbol and overwrites its declaration/type with the
   later boolean overload. A function set must retain all declaration identities.
2. The unchanged inline nominal fixture reaches checked type capture after the
   scope callable fix, but fails on `TYPE_UNKNOWN` (kind 16).
3. `invalidInlineBody.vj` contains an uncalled function returning a string where
   an integer is required. Ordinary `vj run` exits zero and prints
   `UNEXPECTED_EFFECT`. This is a reproduced semantic contract violation.

The validation pass iterates top-level declarations and ignores the boolean
result of `type_check_decl`. That dispatch has no module case. Existing module
collection performs separate shallow body work and signature reconstruction;
it is not proof of full checked bodies. A successful top-level pass status
therefore cannot certify the contained declaration graph. These findings explain
source admission failure, not the application's measured performance gap.

## Selected boundary and invariants

Use one declaration catalogue for each admitted source graph. Each declaration
records its canonical AST identity, lexical namespace owner, symbol or overload
member, signature state, body state and diagnostics. Collection, resolution,
validation and executable discovery consume that same catalogue. Inline modules
are lexical owners in it, not a separate compiler algorithm. File import order
continues to own top-level initialization order.

Collection visits contained modules and export wrappers before signature
resolution. Re-visiting the same declaration is idempotent. A different function
declaration with the same name joins an overload set; it cannot overwrite its
predecessor. Other conflicting declarations produce diagnostics. Signature
resolution runs after collection so forward references and enum payloads see
all admitted nominal declarations.

Every contained function body is checked, including uncalled bodies, in its
recorded lexical scope. Name resolution returns both checked type and canonical
symbol for callable values. Imported and re-exported static members use the same
result contract. No successful callable reconstruction may publish a type without
its callable identity. Scoped lookup must preserve shadowing and private/public
visibility; adding global aliases to make bodies pass is not the target design.

Complete checking is issued only after all required catalogue entries reach their
successful state and all fatal diagnostics are absent. A false checker result
without an error is an internal failure, never a successful certificate. Distinguish
valid signature-only declarations from executable body declarations explicitly;
do not turn the current default-false handling of enums into a blanket rejection.
Execution reachability can reduce generated code only after this graph-wide
certificate. Checked executable values may not contain unresolved types.

The graph owns AST, namespace scopes, symbols and semantic arenas through source
lowering. Catalogue entries borrow those owners; no stack binding or copied AST
becomes a canonical declaration. Allocation failure aborts admission before user
initialization or main. Failed checking cannot publish executable code. Concurrent
mutation and retained-session append are outside this one-shot change; later
session publication must stage this catalogue with code/layout revisions.

## Mature mechanisms and trade-offs

[Go object collection](https://raw.githubusercontent.com/golang/go/master/src/go/types/resolver.go)
associates declarations with scopes and objects before later checking.
[Go checking orchestration](https://raw.githubusercontent.com/golang/go/master/src/go/types/check.go)
separates object collection, declaration checking and delayed work.
[Rust name resolution](https://rustc-dev-guide.rust-lang.org/name-resolution.html)
uses explicit namespace and scope structures and retains resolution results for
later compiler stages. VJ borrows stable declaration/scope ownership and phase
separation, retaining its own overload semantics and complete-before-effects rule.
Neither language's syntax or whole implementation is copied.

A recursive type-check call alone cannot repair overwritten declaration sets or
missing lexical scope. Renaming overloads or injecting flattened global aliases
would preserve duplicate owners. Rejecting modules permanently would reduce the
requested language coverage. The shared catalogue costs per-declaration metadata
and changes resolver interfaces; it removes independent shallow registration and
body-check paths. Performance benefit is unknown until measured.

## Replacement order and acceptance

1. Introduce the namespace/declaration catalogue and completeness states; map
   existing source ownership into it without copying declarations.
2. Replace inline registration and signature rebuilding with catalogue traversal,
   including nested modules, enums, export wrappers and overload sets.
3. Check bodies in the catalogue's lexical scopes and publish type-plus-symbol
   resolution on every callable path, including imported static members.
4. Replace coarse successful-session admission with declaration completeness;
   remove the superseded shallow module body path after acceptance.
5. Qualify all five actual product flags before fresh equivalent Node cohorts.

Required source gates: current imported nominal fixture; unchanged inline nominal
fixture; function values; integer/boolean overload selection; nested scopes;
forward references; lexical shadowing; uncalled invalid bodies before effects;
imported/re-exported callable identity; database and recursive JSON. Include
failure/rollback and sanitizer evidence for new owner lifetimes. Component tests
cannot substitute for ordinary-product runs. Missing coverage stays unqualified.

Backend/automation benefit: reusable local modules and reliable startup rejection.
Agent benefit: one declaration state and resolution contract to inspect and repair.
Placement: compiler semantic/admission owner; no stdlib redesign or Rust change.

## Current implementation and evidence boundary

The compiler now retains lexical namespace scopes and a canonical declaration
catalogue. Collection, signature resolution, body checking, and checked-source
admission share those records. The former flattened module registration and
independent signature repair paths have been removed. Qualified overload lookup
and selection apply accessibility to individual declarations without rewriting
or copying the overload chain. Restricted visibility modes and contextual
inference for untyped qualified callbacks remain unqualified.

Capture `cpp-lexical-module-owner-2026-10-04` passed the actual Native imported,
scoped callable, and unchanged inline nominal gates. The uncalled invalid inline
body was rejected before user output, correcting the earlier reproduced violation.
A scoped fixture was rejected for a missing required receiver; it was corrected
for the next generation. Review also found mixed public/private overload exposure;
fresh candidate filtering and both declaration-order regressions require a new
five-product acquisition. These results establish partial correctness progress,
not language-wide admission coverage or a performance result.

Capture `cpp-lexical-overload-owner-2026-10-04` passed the actual Native mixed
visibility positive fixture. Its scoped fixture used unsupported qualified
record-literal syntax; the rejected original is retained. A supported equivalent
uses a module factory to construct the same record and calls its method through
the external qualified path. On the same executable this fixture passed, and
both private-overload orders produced type/overload rejection before user output.
The next capture, `cpp-lexical-module-products-2026-10-04`, authenticates retained
Release/ASan/UBSan component evidence for unchanged compiler sources and acquires
fresh ordinary fixture runs for all five actual product strategies. Restricted
visibility, imported/re-exported fallback identity, retained-session rollback,
and untyped qualified callback inference still need their applicable gates.

## Completed fixed-fixture product gate

`cpp-lexical-module-products-2026-10-04/acceptance.json` records five successful
actual builds and 60 ordinary product cases, with unchanged source hashes and
inventory. The authenticated component prerequisite records eight successful
Release/ASan/UBSan test executions for identical compiler sources. This gate
qualifies the fixed lexical fixtures only. Remaining coverage boundaries above
are unchanged, and current Node performance ratios are still unknown.
