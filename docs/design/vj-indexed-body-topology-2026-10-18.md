# One indexed checked-body topology

## Root and selected design

Ordinary semantic packs retain indexed bodies but instance admission still expects
source-owned definitions. The expression lowerer now uses indices; statement
child admission and for-in/pattern lookup still require syntax addresses. The
body encoder separately reconstructs parents, order and lambda IDs through syntax
maps. These are remaining barriers to one checked-body input for source and
package consumers, not separate runtime implementations to preserve.

Extend the existing sealed body with canonical statement parent, statement
pattern, expression order and lambda-expression indices. The source sealer assigns
these once while checked provenance is available. Existing CFG lowering and body
capture consume those exact indices. Remove unused pointer-lookup helpers rather
than retaining source recovery. The wire already contains these indices, so no
wire version or compatibility reader is needed. LLVM's IR/source-debug separation
is the existing reference: https://llvm.org/docs/ProgrammersManual.html.

## Boundaries and invariants

All local references are zero-based with UINT32_MAX absence. The sealer resolves
source graph edges before retiring syntax; missing parents/patterns/order/lambda
facts reject. The encoder validates complete order and bounds through the normal
body codec. Indexed lowering cannot infer presence or length from syntax fields.
Pattern projection uses its index vectors, and required loop patterns must have
an in-range canonical ID. Missing or malformed edges reject without source
fallback. Type, symbol, declaration and lambda-owner authentication remain their
existing contracts; this change does not grant capability from metadata.

Indices borrow one retained body and cannot cross generations. Existing loader,
TypeContext and lowering transaction lifetimes remain required. There is no new
runtime owner, scheduler, GC root, host effect, cancellation or shutdown contract.
Mutable substitution stays under the existing transaction locks. Failure publishes
no CFG or body package; no alternate tier or synthetic execution AST is permitted.

## Acceptance and remaining migration

Require identical normal encoded body bytes before and after clearing syntax
pointers/maps, using real functions, closures, loops, matches and initializers.
Execute ordinary checked programs after statement/pattern provenance retirement;
reject malformed parent/order/lambda/loop-pattern/child identities. Requalify
Fast/Safe product/database and real service paths on stable source/product inputs.
Keep original portable consumer failures visible. This step does not admit decoded
templates into executable instances or close final conditions. The following
boundary is common declaration/instance admission against authenticated body rows.
Expected performance improvement and remaining effort remain unknown.
