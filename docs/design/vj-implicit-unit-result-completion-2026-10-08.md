# Complete implicit unit results before checked publication

Status: Initial body-completion product built; 27 of 30 original command gates pass. Forward unit source/build remain rejected at checked graph admission. A fresh forward-valued reproduction confirms declaration-order dependence during semantic checking; complete repair remains unverified.

## Confirmed defect and boundary

An ordinary source with implicit async-main result passes `vj check` but fails
`vj run` at checked type-graph admission with kind 16 (`TYPE_UNKNOWN`). The named
function checker begins omitted result inference with unknown and only writes
back a resolved result from return statements. With no return, that unknown
survives even though a block lambda already completes the same body to void.

Complete the named body's omitted result at the existing type-checking owner:
no return means void/unit; a return keeps the current result inference and error
handling. Async signatures wrap the completed result in `Task<result>` through
the existing writeback. Explicit annotations still require their declared result.
Do not map unknown nodes to void/any in graph capture, lower a special main path,
skip body validation, or change the runtime's result contract.

A bare return completes an unknown return context to unit at the same statement
owner. Returning a known non-unit value from that completed unit context is an
error; a void-valued expression remains valid. Unknown/error expressions are not
silently mapped to unit. This also prevents a bare return followed by a valued
return from preserving a warning-only check/run disagreement.

## Invariants and acceptance

The function's body scope and return context finish before publishing its checked
callable result. Return statements in nested lambdas belong to their own context.
Errors remain errors; annotations and value-producing inference retain their
current checks. Forward references and imported signatures must agree with the
completed owner, and unresolved metadata must not leak into execution graphs.

Permanent fixtures cover implicit async and synchronous entry results, a forward
async unit call, an imported async unit helper, preserved inferred async integers,
and an explicitly annotated missing-return rejection before the forbidden effect.
Bare async returns and mixed unit/value rejection are included as well.
Validate ordinary check/run and public checked-artifact build/run. Retain failure
records. Broaden signature completion only if these gates identify another owning
cause; a graph-capture fallback is not an acceptable repair.

The bounded-pool benchmark completed with immutable binaries and collector
inputs. Its earlier `type_checker.cpp` remains preserved against the original
source hash. Semantic changes are not attributed to that measured generation;
fresh products require independent correctness and performance qualification.

Backend/automation value: check/run agreement for ordinary async tasks. Agent value:
known completed result shapes and diagnostic consistency. Placement: semantic
function result completion. Complexity cost: reuse the current lambda/body policy
and return context; no new runtime, standard-library or compatibility mechanism.

## Forward-signature root investigation (2026-10-08)

The original product failure is retained under
`docs/plan/evidence/cpp-implicit-unit-20261007T173453Z/`.
A newly retained ordinary-product reproduction under
`docs/plan/evidence/cpp-forward-value-reproduction-20261008/` calls an inferred
async integer function before its declaration. Both check and run reject the
integer argument as unknown. The corresponding declaration-before-call fixture
passes in the original 30-command gate. This is a general signature-completion
problem, not only implicit unit entry behavior. The permanent runner now includes
this forward-valued case, expanding the planned command matrix to 34; no 34-command
passing result is claimed.

At signature resolution (`semantic_resolve_decl`), omitted results begin as the
shared unknown type. At body checking (`type_check_func_decl`), a newly constructed
function type replaces the symbol; completed result writeback updates that new
signature. Expressions checked earlier can retain the old unknown result.
Consequently, finishing the callee body does not necessarily complete callers.
These inspected assignments establish an identity/publication defect; a complete
repair must also handle constraints evaluated before a forward callee completes.

### Mechanism and next design boundary

Rust uses inference-context-owned variables and constraints rather than treating
an unresolved type as a final value. Its guide also warns that type-kind inspection
during inference must account for unresolved variables.
[Inference context](https://rustc-dev-guide.rust-lang.org/type-inference.html),
[type representation](https://rustc-dev-guide.rust-lang.org/ty.html).
This is a mechanism reference, not a claim that Rust permits VJ's omitted named
return syntax.

VJ already has `type_var_new`, `type_var_resolve`, and `type_resolve`. Merely swapping
unknown for a variable is insufficient: current return inference checks unknown
specifically, and early argument checks do not automatically defer constraints.
The selected design direction is a declaration-owned result identity, completed
before dependent expression checking or resolved through owned pending constraints.
Compare dependency-ordered signature completion against a constraint work list,
including recursive call components, imports, overloads, generics and annotations,
before implementing. Unresolvable recursive inference must receive a semantic
diagnostic before effects; it cannot leak into checked publication.

Reject unit-only syntax scanning as the full repair: it would leave the confirmed
forward-valued defect and create a second inference policy. Preserve strict graph
admission. Keep nested function result ownership, current explicit annotations,
error propagation, and transitive static checks. This design adds no runtime path,
standard-library behavior, or Rust modification.

### Selected implementation: dependency-ordered body completion

Use the existing declaration catalogue as the owner of function checking state:
Unchecked -> Checking -> Complete or Failed. Before an expression publishes a
local named callable with an unknown result, check its defining body in its
collected lexical scope. Restore the caller's function, loop, generic, receiver,
narrowing and lexical contexts on every exit. Do not replay a completed function
body in the later declaration walk. Imported functions retain their already
checked definition-owned signatures.

Overload probing uses argument-side signature information first. Complete only
the selected target and re-probe its finished signature; completing every
candidate before selection can falsely diagnose a different overload as recursive. A dependency cycle whose result remains unknown is a
semantic error requiring an explicit result annotation; an annotated recursive
callee already has a usable result and does not trigger body completion. All
uncalled bodies still pass through the normal full validation walk, including
semantic rules and definite initialization. This is compile-time ordering, not
runtime laziness or a bypass of the static-import contract.

Compared with a general constraint work list, dependency completion reuses the
existing expression checker and avoids provisional types escaping into its eager
argument/operator checks. Its cost is retained checking state and bounded nested
checking; overloads and namespace references must share the same completion rule.
The source checks must validate cycles, restored scope, branch narrowing, forward
chains, callbacks, imports and explicit annotations before acceptance.

### Product checks and broadened failures

The first dependency-completion product passes all 46 original expanded command
checks. The second product's expanded matrix passes 53/65; struct fixtures lacked
required explicit receiver declarations and generic impl results were still read
as void. After correcting legal syntax and retaining canonical method transport
signatures, the third product passes 56/69: method checks now pass, but ordinary
source/artifact compilation rejects receiver calls and unresolved generic method
types. Cross-overload inference also reproduces false recursion before selection.
These failures are retained under the separate v1/v2/v3 evidence generations;
source snapshots preserve changed implementation bytes before subsequent edits.
No full semantic or production acceptance is established by these checkpoints.

The declaration catalogue now retains each method's enclosing struct/impl owner.
Completion enters ordinary owner dispatch, or borrows the active owner context
for a sibling, with receiver, impl generics and lexical scope restored. Those
borrowed context pointers are cleared on terminal owner completion. Method body
checking preserves the canonical receiver-bearing signature instead of replacing
it with the AST-only parameter list. Remaining source CFG receiver/generic
publication failures belong to compiler execution lowering, not graph admission
fallbacks.

### Final dependency-completion guard checkpoint

Generation v4 passes60/69 command gates and all representative D14K reads/posts.
Generation v5 centralizes the overload-group guard in the completion helper, with
an explicit selected-target request after argument probing; read-only review
found no actionable defect in that refinement. It passes60/73 command gates and
all1,116 reads/32 post cases. Nine method execution failures remain. Four extra
proposed method-overload expectations are rejected by current duplicate-method
collection policy and must be classified separately from legal-source defects.
No new execution path or unknown-to-unit graph fallback was added. Current
performance qualification remains pending after these frontend changes.
