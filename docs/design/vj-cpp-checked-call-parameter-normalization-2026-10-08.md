# Checked calls and formal parameters: canonical compiler boundary

Status: Normalized named/lambda formals and receiver-first call operands are implemented and admitted in the v4 product. Generic concrete execution instances remain a proposal and an open gate. Current-version scored performance is pending.

## Historical failure boundary before v4

Legal receiver and generic method sources pass semantic checking but fail ordinary
source/artifact compilation. The retained v5 matrix records nine execution/build
failures; unavailable artifact execution is a consequence, not a second product.

`type_check_call_with_expected` records `checked_receiver_parameter_count`, but
only module-member bindings become ordinary static call targets. Known nominal
receiver methods can therefore arrive at direct CFG lowering without a target.
`CheckedExpressionCfg` rejects receiver-bearing indirect and direct calls.
Its function lowerer also requires `signature.param_count == ASTFuncDecl.param_count`
and initializes slots only from AST parameters. An implicit impl receiver exists
in the semantic signature but not that AST list. `self` and `this` are separately
bound semantic names, so independent slot reconstruction would lose their alias
relationship. These are shared call/formal-parameter transport gaps, not reasons
to add a special route for a particular method name.

## Selected design direction

Publish one definition-owned checked formal-parameter plan and one call-use-owned
checked argument plan after semantic checking. Source syntax and AST parameter
counts remain parser facts; execution consumes normalized plans.

| Record | Required ownership and contents |
|---|---|
| Formal plan | Defining declaration and lexical owner; ordered checked storage identities; canonical type anchors; receiver position; checked aliases sharing the same storage identity |
| Call plan | Authenticated selected definition or typed indirect callable; applied signature; ordered operand expressions including receiver; conversion/borrowing evidence; source range |
| Concrete instance | Definition identity, concrete generic/receiver substitutions, substituted expression and local types, and execution function identity |

Receiver calls normalize to ordinary receiver-first arguments, consistent with the
current semantic signature convention. Evaluate the receiver once, then explicit
arguments in source order. Do not reinterpret a nominal receiver method as a
property containing an arbitrary callable. Function-valued object fields remain
indirect calls with their existing contract. Interface dispatch needs its own
checked selection proof and cannot masquerade as a known nominal target.

For implicit impl receivers, semantic checking publishes the receiver binding
in the formal plan. `self` and `this` aliases map to one local storage identity;
only one parameter copy/admission occurs. Explicit self declarations participate
in the same plan. Preserve current value-copy/reference behavior rather than
silently introducing mutating-reference receivers. A different receiver ownership
policy would require a separate values/sharing decision and behavioral evidence.

Direct CFG lowering validates matching canonical signature/operand counts and
types against these plans, then emits the existing ordinary call operation. It
must not ignore receiver counts, fabricate an unknown type, or rebuild a partial
parameter list at a second owner. Wire validation and backend argument admission
must agree with normalized function and call tables.

## Generic boundary

Semantic templates may contain abstract parameters; executable checked graphs
require concrete type anchors. Separate fully checked semantic definitions from
concrete execution instances. Full transitive static-import checking, including
uncalled generic bodies and invalid bodies, still precedes user-visible effects.

Compare immutable substituted instance views with rechecked source clones. An
instance key must include the defining owner and canonical type substitutions,
including applied nominal receiver types. Do not mutate accepted template symbols
or leave abstract parameters in an execution graph. Capture every callable that
can escape through a global initializer, closure, callback or function value;
reachability cannot be approximated as direct calls from main only.

This generic work is a cross-component design task. Define template constraint
validation, recursive instance handling, concrete signature ownership, expression
conversion evidence, callback reachability and artifact persistence before
implementation. A receiver-only fix cannot establish generic-method acceptance.

## Migration and required gates

1. Record normalized formal and call data at semantic publication; retain exact
   aliases, ownership and conversion evidence.
2. Update source execution lowering to consume those records and validate ordinary
   calls, receiver calls and function-valued fields through one argument contract.
3. Validate source/artifact callable signatures and backend inputs against the same
   records; retire duplicate AST-only reconstruction once qualified.
4. Run implicit receiver, explicit-self sibling, namespace, cross-function overload,
   generic impl and imported nominal cases. Check that receiver side effects execute
   once, aliases share a slot, and mismatched receivers fail before effects.
5. Test value versus reference mutation behavior, escaped callbacks and static
   rejection of invalid uncalled bodies. Source and artifact must agree.
6. Requalify the representative D14K read/write application and all applicable C++
   execution strategies, then repeat performance with new product identities.

The proposed duplicate-method overload fixture is rejected by the current
language's collection rule; that policy is separate from legal receiver transport.
Do not silently turn it into accepted syntax or count it as a passing regression.

Placement is the core checked compiler publication boundary. It supports normal
backend/automation abstractions and gives agents one verifiable parameter/call
contract. Complexity is explicit owned plans and concrete-instance metadata;
there is no receiver opcode workaround, runtime selector or Rust bridge.

## Mature mechanisms and pre-v4 source checkpoint

The [Go method-expression contract](https://go.dev/ref/spec#Method_expressions)
provides a regular function signature with the receiver first. This supports
normalizing VJ calls at the checked boundary. It does not justify adopting Go's
implicit address/dereference rules or changing VJ receiver value semantics.
Bound method values require saved receiver ownership and are a separate callable
representation, not an instruction to evaluate a receiver again at invocation.

The [Rust monomorphization collector](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html)
separates checked generic definitions from concrete executable instances and
collects both function uses and statics. VJ can use definition-plus-substitution
instance keys with immutable checked instance views. The cost is additional
compile work and potentially larger artifacts. Source templates must remain
fully checked before effects, independently of execution instance collection.
This comparison selects a design direction, not an implemented mechanism.

Current `CheckedSourceProgram` closure discovery already retains references
from global initializers and visited bodies. Preserve that coverage. However,
`lower_impl` currently keys execution identity by declaration alone and requires
alias signatures to be equal. Generic instances cannot use that key: one
declaration can legitimately have multiple concrete signatures. Body discovery
then captures raw template expression/signature types. The concrete-instance
owner must therefore precede both type capture and function identity allocation;
substituting only a final function signature would leave abstract local and
expression types behind.

Pre-v4 semantic body checking created `self` and `this` as distinct symbols.
Equal types do not establish equal local storage. Publish explicit alias-to-slot
evidence; do not rely on the existing comment describing a shared slot.
Cloning source syntax must clear borrowed plans and bindings. Executable artifact
tables own normalized parameter/type/argument data and must retain no source
pointers after checking-session destruction.

The pre-v4 product acquisition passes 63/72 classified commands, with nine
legal receiver/generic failures retained. Duplicate struct methods are explicitly
negative under the existing collection rule, with forbidden effects checked.
See [current admission evidence](../plan/evidence/cpp-call-contract-classification-20261007T191237Z/README.md) (unavailable).
The earlier 60/73 acquisition is retained unchanged. No execution defect is
closed by this fixture classification.

## Implemented normalized boundary checkpoint

[Generation v4](../plan/evidence/cpp-normalized-parameters-v4-20261007T193728Z/README.md) (unavailable)
publishes `ASTCheckedFormal` plans for named functions and lambdas and checked
receiver-first operands for calls. CFG lowering consumes these plans and maps
receiver aliases to one slot. Lambda lowering transfers its published plan to
the shared function lowerer. Syntax clones clear borrowed plans; owned artifact
parameter and argument tables carry no checking-session pointers.

The earlier comment about alias slots now has explicit storage evidence.
Canonical method body signatures are published as a whole from the impl receiver
and method-local parameter/result owners. The rejected intermediate name-based
substitution is retained as failed evidence; it is not part of the implementation.
The immutable `self` contract remains in force and is a negative gate. Alias
reads do not establish general sharing or mutation semantics.

Admission is 90/93 semantic commands, 1,116 selected read responses, 32 selected
post cases, four predicate tests and the C++ frontend regression target. The
three remaining semantic commands are generic impl source/build/unavailable
artifact execution. The template passes static checking, including uncalled
body validation; a concrete execution instance owner still must precede raw
type capture and declaration-only function identity allocation. No generic
execution acceptance or performance improvement is claimed for this change.
