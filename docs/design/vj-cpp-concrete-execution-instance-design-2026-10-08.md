# Concrete checked execution instances

Status: Concrete instance collection and the unified ordinary-product source/artifact path are implemented and qualified for the v5 fixture and D14K read/write acquisitions. Broader acceptance remains incomplete. The v4
source-read acquisition and independent replay have completed; its retained inputs remain authenticated.

## Required outcome

A fully checked generic definition may produce multiple concrete executable
functions. Ordinary source execution and public artifact construction must use
the same collector, concrete type graph and CFG producer. Complete checking of
all transitive static-import bodies remains earlier than user-visible effects.
Generic execution cannot accept abstract variables as `any`, delegate to Rust,
mutate accepted templates, or use a benchmark-specific compilation path.

## Confirmed source boundaries

| Owner | Current fact | Required replacement |
|---|---|---|
| `CheckedSourceProgram::lower_impl` | Function identity deduplicates by AST declaration and requires aliases to have equal signatures | Definition plus ordered concrete arguments identifies an execution instance; aliases of the same definition/instance share it |
| `CheckedExpressionCfg::FunctionIdentities` | Map from symbol pointer to function ID | Instance-aware function references authenticated against the defining owner |
| `CheckedExpressionCfg::LambdaIdentities` | Map from lambda AST pointer to function ID | Lambda origin plus enclosing instance identifies concrete closure code |
| `CheckedBodyDiscovery::scan` | Captures original expression, binding, signature, capture and conversion types | Captures concrete types from the same checked-instance view consumed by CFG lowering |
| `expression_type` and `expression_input_type` | Read original AST type/conversion records directly | One instance-aware type access boundary supplies result, pre-conversion and storage types |
| `TypeSubstitution` and `type_substitute(TYPE_VAR)` | Substitution looks up variable names, including an internal prefix spelling | Definition-owned parameter identity determines substitution; names serve diagnostics |

The first four facts directly explain why the admitted generic template cannot
become a valid concrete graph. The current product passes its static check but
rejects source execution and artifact construction with unresolved type evidence.
This is a correctness/coverage defect, not a measured source-read performance
bottleneck.

The existing receiver-body fix publishes an entire signature in one lexical
owner and passes uncalled same-name generic body checks. A new
[ordinary-product alpha-renaming reproduction](../plan/evidence/cpp-generic-call-identity-reproduction-20261007T201603Z/README.md)
now proves name-sensitive call specialization: Box<int>.choose("ok") is rejected
as an int argument when the method parameter is named T, while renaming that
parameter to U passes static checking. Both have a string result contract.
The U case then fails source/artifact execution type capture. This separates
identity-safe semantic substitution from concrete execution instance collection.
Both remain positive regression gates; neither is a permitted rejection.

## Mature mechanisms and tradeoffs

[Go's substitution implementation](https://github.com/golang/go/blob/master/src/cmd/compile/internal/types2/subst.go)
keys replacements by type-parameter objects and returns substituted types without
modifying incoming types. Its [parameter representation](https://github.com/golang/go/blob/master/src/go/types/typeparam.go)
retains a declaration object and source-order index. This supports separate
parameter identities even when names are equal.

[Rust's generic argument construction](https://github.com/rust-lang/rust/blob/main/compiler/rustc_middle/src/ty/generic_args.rs)
assembles parent arguments before an item's own arguments and uses parameter
indices. The [monomorphization collector](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html)
collects concrete function uses and statics before code generation. Concrete
specialization adds compile work and code size; it is not automatically a
startup improvement.

The VJ decision is to use declaration-owned parameter identities, immutable
checked-instance views and a shared concrete collector. This takes the identity
and collection mechanisms, without adopting unrelated ownership, interface or
ABI rules from another language.

## Identity and ownership contracts

### Parameter identity

A parameter key contains its defining module/session identity, declaring item
and ordinal. A method's own parameter key differs from its enclosing impl's
parameter key. Spelling and raw process-global counters are insufficient.

Declaration collection publishes parameter keys once. Signature resolution, body
checking, constraints/defaults and call argument inference refer to those same
keys. A body-checking scope references its parameter owner; it must not create a
new unrelated variable and repair the mismatch by matching names afterward.

Selected generic type/call substitution must use these keys. Retire name-based
selected-path substitution after its replacement passes declaration, shadowing,
import, constraint and default tests. Do not retain a permanent name fallback.

### Instance identity

A function instance key contains the authenticated definition identity and its
complete ordered ground argument vector, including enclosing owner parameters.
A concrete signature is a consistency check, not the identity by itself. Two
different definitions with equal signatures remain different functions. Two
instances of one definition with different arguments remain different functions.

A lambda instance key additionally contains its origin and enclosing function
instance. Capture bindings keep definition-local identities; their types are
resolved through the enclosing substitution. Globals preserve their declared
initialization order and retain callable instances that escape through values.

### Lifetimes

Checking sessions own immutable templates and their lexical bindings. The
compilation instance owner retains those sessions while collecting/lowering.
It owns ground type construction, substitution maps, instance states and the
function/closure reference tables. It does not install temporary types into
shared symbols or AST nodes.

Executable tables own ground type nodes, formals, arguments, captures, literals
and numeric function IDs. They retain no session pointer after publication.
Source and decoded artifacts converge on the same execution admission checks.

## One instance view for discovery and lowering

The checked-instance view must supply all of the following through one type
resolver: function signature and completion; parameter/alias types; local and
pattern types; expression input/output types; conversion source/target and
storage types; checked call signature and selected instance; record/array/variant
payloads; lambda signature and capture types; nested callable references.

Changing only a final return type or signature leaves abstract local/expression
roots behind. Providing a resolver only to the lowerer leaves discovery/layout
identity wrong. Both owners consume the same immutable instance view.

Nongeneric definitions use the same view with an empty substitution. Their
normalization preserves already checked anchors without eagerly copying an
entire syntax tree. There is one production producer, not a second generic
engine or syntax replay lane.

Recursive types need memoized graph construction by type origin and argument
vector, including in-progress anchors. Recursive functions need instance states
`Discovered`, `Collecting`, `Ready` and `Failed`. A call to the same in-progress
instance reuses its provisional identity; it does not recursively rebuild its
body. Expanding recursion that generates endlessly different arguments must
fail with a bounded, source-located compiler diagnostic before effects.

## Collection and data flow

1. Complete static checking and freeze the admitted template graph.
2. Root collection at the entry and every required module/global initializer.
3. Resolve referenced callable uses under their enclosing instance substitution.
   Include direct calls, function values, callback arguments, globals and nested
   lambda bodies/captures. Preserve existing escape/reference coverage.
4. Authenticate defining owners and constraints/defaults, then intern concrete
   instance keys. Reserve identities before visiting recursive references.
5. Capture ground roots and layout/host contracts through instance views.
6. Lower bodies through the same views and ordinary CFG operations.
7. Admit complete owned tables. Any failed instance rejects the whole publication
   before main or externally visible initialization runs.
8. Serialize and decode the same owned tables through the public artifact path.

Dynamic/interface dispatch needs its existing checked dispatch evidence; a
collector cannot invent a static target. An unresolved generic callable value
requires a precise diagnostic unless its checked use supplies concrete arguments.
No host type, unsupported conversion or missing binding may become a fabricated
unknown/`any` anchor.

## Migration order

1. Publish stable generic parameter ownership and identity-based selected-path
   substitution, with method/impl shadowing call tests.
2. Introduce the checked-instance graph before `lower_impl` assigns IDs or
   `CheckedBodyDiscovery` captures types. Replace declaration-only deduplication.
3. Make type discovery, layouts, formals, conversions and CFG lowering consume
   the common instance view. Replace raw template reads at that boundary.
4. Qualify lambda/capture and escaping callable collection; replace AST-only
   lambda identities.
5. Validate source/artifact parity, owner destruction and all applicable C++
   strategies. Retire superseded selected-path identity maps.
6. Requalify the representative application and acquire fresh equivalent
   performance evidence for the changed generation.

## Required acceptance cases

| Case | Contract | Product paths |
|---|---|---|
| Existing `forwardGenericImpl` | Concrete Box<int> receiver and sibling method return 41 | Check, source, artifact build/run |
| Two instances | One definition used with int and string retains different signatures/layouts | Source, artifact |
| Method/impl same-name parameters | Box<int> method-local string stays distinct from receiver int | Check, source, artifact |
| Uncalled invalid generic body | Constraint/body errors reject before forbidden main effect | Check, source, artifact build rejection |
| Finite recursion | Same concrete recursive instance reuses identity and returns the oracle value | Source, artifact |
| Expanding recursion | Unbounded distinct instance expansion receives a bounded diagnostic before effects | Check or compilation as applicable; source/artifact build rejection |
| Escaping callable | Callback/global/function value preserves its selected concrete function | Source, artifact |
| Generic closure | Each enclosing instance has the correct closure capture/result types | Source, artifact |
| Imports and aliases | Re-exported definition identity shares an instance without merging another owner | Source, artifact, clean installation |
| Nested data/conversions | Concrete types agree for arrays, variants, nullable values and conversion chains | Source, artifact |
| Owner retirement | Published tables execute after checking/instance owners are destroyed | Component and ordinary artifact path |
| Representative workload | Existing D14K read/write contracts remain exact | Source, artifact, clean installation; equivalent multi-round timing |

The new alpha-renaming pair has retained failing product evidence; the other
rows remain proposed gates unless separately linked to acquisitions. Each needs a retained independent
oracle, source/binary/input identities and command receipts. The completed v4
benchmark does not qualify a future changed compiler generation.

## Change review

Backend/automation benefit is correct reusable typed application code and
callbacks. Agent verification benefits from one definition/instance identity and
source-located failures. Placement is the core semantic/checked compilation
boundary; runtime needs only admitted ground tables. Complexity cost is explicit
parameter ownership, canonical type resolution and instance collection. No new
user-facing feature or standard-library redesign is selected here.

## Declaration identity failure reproduced during migration

The first identity-based receiver substitution build, recorded in `../plan/evidence/cpp-generic-variable-identity-20261007T210440Z`, passed 91 of 101 commands. It fixed the same-name method call check but regressed the previously valid `forwardGenericImpl` check. The inferred return remained `$T` when the caller required `int`. This generation was not accepted.

Source inspection found that signature resolution allocated impl variables separately from body checking. Collected method receivers also retained struct-declaration variables while return annotations referenced impl-declaration variables. Name substitution had concealed this disconnected graph.

The declaration catalogue now owns a borrowed mapping from source-owned `ASTTypeParam` nodes to canonical arena-owned variables. Impl and method signature resolution publish these variables, construct the receiver with impl arguments, and body checking reuses the published variables. The source admission must outlive all catalogue references. Context frames remain temporary; identity belongs to the declaration rather than each frame. New execution instances must consume these identities without mutating template types. This change is pending verification and does not establish universal migration of generic call substitution.

Go's [type parameter substitution implementation](https://raw.githubusercontent.com/golang/go/master/src/cmd/compile/internal/types2/subst.go) maps parameter objects to replacement types and preserves incoming types. The borrowed mechanism is stable parameter identity and immutable replacement; VJ still needs its own recursive graph and execution-instance rules.

## Nominal owner prerequisite

Receiver and operator binding must authenticate the nominal declaration before descending into fields or applied arguments. Matching a printed struct name is insufficient. The current helper compares canonical declaration pointers when both exist; restored types use a canonical consumer module path and declaration offset. Owned types are guarded by this rule in equality and compatibility as well as receiver binding. Unowned synthetic structural types retain their existing equality behavior; they do not gain an authenticated receiver owner.

Semantic-pack version 12 adds a relocatable owner identity and declaration offset for structs. The writer rejects partial owned identities, the reader restores paths through the existing identity resolver, and publication requires an owner in the admitted selected-module records with an in-file offset. Process pointers are not serialized. This is module membership and range validation, not verification that the offset identifies an actual struct/enum AST declaration. End-to-end codec restoration and relocated installation evidence remain required.

The `cpp-nominal-owner-pack-20261007T211220Z` and `cpp-nominal-owner-relocatable-20261007T211346Z` generations each passed the product build, 92/101 semantic commands, and the frontend component target. Neither establishes complete codec acceptance. The final admission checks have a separate generation and must be evaluated against its own evidence. No benchmark conclusion transfers to these generations.

## Shared substitution graph implementation

`TypeSubstitutionGraph` replaces the old recursive substitution visitor; the existing `type_substitute` entry point uses the same implementation. An instance owner can retain one graph across signature, expression, binding, conversion and capture roots. Memo keys are source type pointers within one immutable substitution environment. Composite construction anchors are inserted before outgoing edges are visited, so recursive types reuse in-progress nodes. Source nodes and bindings remain unchanged. Nonrecursive unchanged nodes retain their original identity.

The graph copies type flags and nominal ownership, transforms function parameters/results and generic metadata, struct fields/arguments/interfaces/enum constructor signatures, interface signatures/fields/bases, union members, pointers, references, tasks, arrays and aliases. Canonical variable substitution does not fall back to names. Existing name-based callers still use the old matching contract through the shared traversal; their remaining identity migration is separate work.

Replacement values are supplied by the environment and are not recursively substituted into that same environment. Resolved-variable cycles fail; recursive composite graphs use anchors. Missing required edges, invalid count/pointer pairs, arena allocation failures, and traversal limits produce a sticky graph failure. Standard-library memo-container allocation retains the compiler's existing no-exceptions heap policy and is not claimed as recoverable OOM. Constructed nodes live in the destination type context's arena; source names, declaration pointers and other immutable metadata remain borrowed under the admitted source owner's lifetime.

The initial acquisition `cpp-substitution-graph-20261007T212011Z` failed compilation because the new include preceded the existing C ABI declaration macros. That failure is retained. The corrected include order and unchanged-node behavior have separate acquisition evidence. Concrete instance collection and CFG integration remain unfinished; this mechanism alone does not make the three failing generic programs executable.

The corrected graph acquisition `../plan/evidence/cpp-substitution-graph-v2-20261007T212147Z` passed product build, frontend component target, 92/101 semantic commands and 1,116 representative read responses. The nine generic execution/artifact failures are unchanged. Read-only review accepted pointer reuse and recursive anchor consistency, but noted that unchanged composites still allocate provisional arena nodes and copied edge arrays. Pointer reuse alone does not eliminate this allocation; staged change discovery remains necessary before claiming improved startup or memory behavior.

## Instance collection prerequisites confirmed in current source

The generic call branch in `type_checker.cpp` checks substituted arguments and computes a substituted result, but publishes `selected_signature`, captured before receiver/method instantiation, as `ASTCallExpr.checked_signature`. The source producer therefore cannot assume this record is the concrete signature used to validate the call. Whole-call publication must carry the defining parameter identities, their ordered checked arguments, and the complete instantiated signature together; substituting only the return type is insufficient.

The current `CheckedBodyDiscovery` also records the raw selected binding type and callee expression type alongside the call signature. Even corrected call publication cannot by itself eliminate abstract roots. An instance-aware discovery/lowering view must interpret these binding and expression references in the same enclosing environment and authenticate the selected instance. `CheckedExpressionCfg` currently rejects generic call metadata and compares against the raw target signature, while `lower_impl` interns functions by declaration alone. These are three parts of one missing instance boundary; none should be bypassed independently.

The registry currently covers impl and method parameter declarations. Signature resolution for ordinary generic functions and other generic declarations still has separate variable construction and name-based rules. Before ordered instance keys can cover all source functions, canonical declaration publication must cover those function scopes as well. A method-only collector or three-fixture signature patch would not satisfy the general product contract.

## Allocation staging implemented and qualified

The `cpp-substitution-impact-v2-20261007T212916Z` generation adds reverse-dependency preflight to the shared substitution graph. Actual replacement/resolved-variable/interface-ABI changes seed propagation; nodes outside the affected closure retain source identity before arena construction. Nodes and edges are bounded; recursive components propagate without recursive expansion. Environments validate canonical identity entries once under the immutable borrowed-lifetime contract.

Product build, frontend component target, 92/101 semantic commands, 1,116 representative reads and 32 selected post-write cases passed their stated contracts. Permanent assertions verify that unrelated substitution consumes no additional arena bytes or registered types for the tested acyclic and recursive shapes. This closes the prior provisional-arena-allocation concern for unaffected graph traversal, while adding general-heap preflight bookkeeping whose whole-application costs remain unmeasured. Concrete function instance integration and performance qualification are not completed.

## Generic call publication implementation

The old generic branch published facts only when `selected_signature` was nonnull, which was normally set by overload selection. An ordinary unoverloaded generic call therefore had no published checked signature/operands. For selected overloads, its signature could still contain pre-instantiation metadata. These findings refine the earlier source audit.

Ordinary function signature parameters now have isolated lexical scopes and canonical catalogue entries reused during body checking. Successful generic calls publish their complete substituted parameter/result signature with the function's own generic metadata removed, their own arguments in declaration order, and a separate canonical receiver substitution. Overload probing retains inferred arguments rather than dropping them after selection. Phantom parameters require explicit/default/inferred arguments; they cannot be silently omitted from the instance key.

Source-function substitution uses canonical declaration variables. Constructor and anonymous callable parameter ownership still have separate name-based admission paths, as does candidate inference; this is not a claim that all generic ownership has migrated. Calls inside enclosing templates may retain enclosing variables in argument values until the instance view resolves them.

Member and qualified method syntax share receiver specialization. Qualified syntax retains operand zero as an ordinary argument and receiver_parameter_count zero; it does not add an implicit second operand. The v3 finalization helper reuses the already checked receiver type and preserves contextual conversion evidence without repeating its AST traversal. Method overloading remains a rejected source shape in the current acceptance contract; generic free-function overloads are covered.

The permanent component fixture checks independent same-name function parameters, impl/method shadowing, member and qualified calls, generic free-function overload arguments, explicit phantom arguments, and clone invalidation of borrowed call facts. Function instance collection, common discovery/lowering views and escaping lambda/function instances remain unfinished. The same nine execution/artifact failures remain open; metadata publication alone does not qualify them.

## Common instance type view integration

`CheckedInstanceTypeView` owns the ordered canonical parameter/replacement vector and its immutable substitution graph. Its admitted source facts and destination type context remain borrowed. It is noncopyable and nonmovable, so the graph cannot outlive or lose its substitution backing arrays. The empty view preserves checked anchors without graph traversal or arena allocation. A callable use can publish its checked concrete signature separately from the shared declaration; conflicting publication makes all subsequent reads fail.

The ordinary source producer now shares an empty view between body discovery and CFG lowering. Discovery resolves type roots through the view. Expression input/output types, formal comparisons, storage representation checks, conversion types and lambda signatures use the same resolver. A component regression lowers one immutable template separately with int and string environments, captures each discovered ground graph, and checks distinct parameter representations and unchanged template facts. Additional assertions cover identity-view allocation invariants, malformed substitution failure, and cached callable reads after conflict.

This is a partial migration of type access, not completed instance collection. The product still allocates function IDs by declaration, and selected direct calls still read shared template targets. Per-instance collection, direct-call identity publication, escaping references, closure identities and the remaining raw template accesses must be replaced before generic source execution or artifact construction can be accepted. No performance improvement is claimed from this integration. Final product acquisition results are recorded independently under `docs/plan/evidence/cpp-instance-type-view-v3-20261007T220841Z/`.

## Concrete collection and product boundary qualification

The v5 generation (`../plan/evidence/cpp-execution-instances-v5-20261007T222722Z/`) passed the guarded frontend target, product build, all 121 semantic/source/build/artifact commands, 1,116 selected reads and 32 selected post-write cases. Thirty-two static-check contracts passed. The five added positive fixtures cover two argument types, an exact recursive step sequence, per-instance closures, nested array arguments and explicit phantom arguments. A component probe verifies distinct phantom function IDs despite identical concrete signatures, and reads owned metadata after frontend retirement.

`CheckedExecutionInstances` roots collection at the entry, required global initializers and callable uses. Keys authenticate the source definition and ordered enclosing/own canonical parameter arguments. A function ID is reserved before scanning the body, so finite recursive uses reuse it. Each function owns an immutable type view; lambdas receive IDs within the enclosing instance's domain. Source templates are unchanged. Expansion is bounded by 65,536 function instances and a cumulative 262,144-node ground argument graph budget. Ordinary expanding-recursion rejection still needs a retained end-to-end acquisition. The hash is deliberately coarse; full checked equality determines key equivalence, and its scalability is not benchmark-qualified.

The initial v3 acquisition passed component build and public artifact execution for the generic fixtures but failed their ordinary source execution. Source still entered a second declaration-only compiler in `CheckedSourceSubmission`, which captured raw template roots. That was a production boundary defect rather than a reason to preserve the older compiler.

Production now compiles both ordinary source and public artifact construction with `compile_checked_graph` and `CheckedSourceProgram::lower_admitted_graph`. Source execution receives owned, admitted in-memory program tables, releases `CheckedSourceOwner`, and enters the same `CheckedProgramSession` used by decoded artifacts. No file serialization, compiler cache, source fallback, prepared command or benchmark selector is introduced. The old artifact-specific facade name/header was removed. The separate incremental source-submission component remains outside ordinary product routing; its existing tests are not proof of this product's generic support or continuation semantics.

Nested literal checking previously treated unresolved rigid formal variables as concrete argument contexts. The generic checking phase now synthesizes noncontextual arguments before binding; lambdas retain contextual signature information. The unresolved-variable query is iterative and handles guarded recursive composites and malformed transparent cycles. Constraints, argument compatibility and the complete checked signature still precede publication.

Escaping generic callable values without published concrete arguments are still rejected. Generic inline struct/interface parameter ownership, semantic-pack roundtrip/offset authentication, broader resource/cancellation contracts, installed-path qualification and equivalent performance are not completed by these results. Historical performance ratios cannot be transferred to v5.
