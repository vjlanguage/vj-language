# VJ Typed-Body IR Lowering Contract

## Decision

Semantic checking and executable lowering use one immutable typed-body
product. The executable lowerer must consume that product by stable IDs; it
must not rediscover expression or statement topology from the source AST.
Source AST pointers may remain as diagnostics provenance during migration, but
they are not valid execution inputs.

## Current root cause

The semantic checker already publishes `CheckedBodySummary` and
`CheckedTypedBody`. The current CFG producer still enters `expression(const
ASTExpr*, ...)` and `statement(const ASTStmt*, ...)`, then uses the typed-body
maps to recover operands. This avoids repeating type checking, but it still
walks the AST and performs pointer hash lookups for every node. That is the
remaining duplicate body-lowering cost.

## Replacement product

Each sealed body owns these immutable tables:

* expression records in semantic order;
* statement records in control-flow order;
* operand and child IDs;
* literal payloads and operation kinds;
* checked bindings, call targets, signatures, conversions, captures, and
  storage locations;
* source offsets only for diagnostics.

The lowerer receives a body ID and produces CFG instructions from those
records. It may resolve a record by integer index, but it may not read
`ASTExpr::as`, `ASTStmt::as`, `inferred_type`, or checked AST links on the
execution path.

## Invariants

1. Every operand and child ID is inside the same sealed body.
2. Every expression has one canonical checked type and operation record.
3. Every call has an authenticated target or an authenticated host identity,
   plus its normalized argument IDs.
4. Every conversion is represented by an owned conversion record, including
   its complete chain and storage identity.
5. Every statement branch, loop edge, return, throw, and declaration refers to
   sealed statement/expression IDs.
6. Missing records are admission errors. The lowerer must not fall back to
   the source AST to repair them.
7. The source generation owner retains the body product until all deferred
   bodies and diagnostic metadata have been published.

The current seal implementation additionally rejects duplicate or incomplete
expression and statement owners, statement/control-flow mismatches, and
semantic facts without checked types. These checks protect the product
boundary while the ID-based lowerer is being migrated.

The current migration has sealed conversion chains, array operand topology,
array spread markers, record field names, record spread markers, lambda
capture records, admitted callable references, and borrowable access-chain
facts. Lambda formal identities and body kind/topology are also sealed. The
local declaration binding, type, and initializer contract is sealed as part of
statement topology. The lowerer uses those records for conversion, array,
record, closure capture,
ordinary and indirect callable, match arm topology, variant identity and
payload shape, borrow propagation, and deferred lambda setup. Deferred
lambda bodies now require the sealed typed body of their enclosing function;
a lambda without that owner is rejected. Typed lambda admission and lowering
do not read scope, inferred type, body, or formal metadata back from the AST.
Remaining statement-level AST
provenance still has migration work. Statement
dispatch, local declarations, if-let binding identity, loop range mode, and
return workflow flags now consume sealed metadata. For-in ranges are
normalized during semantic publication, including inclusive/exclusive mode,
so typed lowering does not rediscover range syntax from AST. Other
control-flow payloads remain explicitly outside the completed typed-body
boundary. Pattern kind, checked binding/type, variant identity, variant inner
shape, tuple elements, record field names, and rest markers are now copied into
the semantic body facts before sealing. Match variant payload bindings consume
those sealed pattern facts; source pattern unions are retained only as
provenance for the current migration.

## Migration order

1. Extend the semantic body product with the fields currently read from the
   AST by `CheckedExpressionCfg`.
2. Add an ID-based lowerer for expressions and statements while retaining the
   existing AST lowerer only as a test oracle.
3. Make source-owned bodies use the ID-based lowerer and reject AST fallback.
4. Keep the AST oracle for external legacy artifacts until their package
   owner is converted to the same typed-body format.
5. Remove the AST lowerer and pointer indexes after the complete product and
   artifact gates pass.

## Acceptance

Each migration slice must pass the existing component, package-owner, and
VJBlog correctness gates. It must also show, in a source-cold trace, that the
new path has zero source-AST fallback functions and zero AST reads from the
typed-body lowerer. Only a qualified equivalent VJ/Node acquisition may be
used for a performance claim.
