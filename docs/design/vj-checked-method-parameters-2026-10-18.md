# Checked method parameter scope

## Evidence and cause

The previous sealed ordinary product passes private non-generic structure methods,
generic implementation methods and methods with independent generic parameters
through source, checked source, program and AOT. A generic structure containing
read(self: Box<U>) -> U fails ordinary source checking: U is unknown in its body
checker. Evidence is retained in checked-method-composition-20261018T120928Z.

The semantic signature pass retains the structure's canonical declaration variables.
The body checker establishes receiver state but no enclosing parameter context for
structure methods. Implementation methods separately construct symbols with fresh
variables, then replace only the generic lookup variables with declaration-owned
ones. The two environments can disagree about identity. This is a lexical binder
boundary, before runtime lowering; weakening type or package admission is invalid.

## Compared designs and selected boundary

Do not redirect inline methods to a separate implementation body or infer outer
variables from their spelling during package decoding. One scoped method-parameter
environment serves both structure and implementation body checking. It installs
exact variables from SemanticDeclarationCatalogue in both lexical symbols and
the generic context. A single existing generic-context constructor supports an
optional exact variable array internally; the public signature remains unchanged.
Ordinary callers without supplied variables retain their current construction
semantics. Method checking supplies canonical variables without minting replacements.

Swift's official generics documentation describes generic types whose methods
use the enclosing element type and extensions that retain those parameters:
https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/Generics.md
This supports lexical enclosing-parameter visibility. VJ's declaration identity,
context capture and checked-package admission algorithm remain VJ decisions.

## Invariants, lifetime, concurrency and failure

Every enclosing AST parameter maps to its exact checked declaration variable.
Equal spellings in different owners remain distinct. A method's own generic
parameters shadow outer names without retargeting the outer variables. Receiver,
parameter-symbol and generic lookup contexts must agree. Deferred sibling method
checking captures the active environment through the existing declaration owner.

The context and symbols use the current checker arena and compilation generation;
no persisted pointer identity is introduced. Scope guards restore lexical and
generic state on every success/failure exit. Existing method receiver restoration
and checked-body ownership remain in force. Checking is sequential; no shared
mutable/global cache is added. Missing catalogues, missing declaration variables,
invalid parameter storage, failed context/symbol allocation or invalid constraints
reject with diagnostics before executable publication. No weaker fallback or
recoverable system-OOM guarantee is added. Runtime scheduling, roots, effects,
cancellation and shutdown are unchanged.

## Migration and acceptance

Use one scope helper in structure and implementation body checking, removing the
old implementation-only symbol/context setup and fresh variable creation. Add a
source-owned unit proof for exact outer variable identity, independent sibling
owners and method-generic shadowing, plus no leaked outer parameter visibility.
Qualify the failing ordinary generic structure method through source, checked
source, program and AOT, and retain the three passing method composition controls.
Require Fast/Safe qualification and applicable earlier package/semantic/service
regressions on frozen inputs. Further failures exposed after source admission
remain required failures, not accepted subsets.

This belongs in compiler binding/type checking. Backend and automation libraries
can use generic data types with encapsulated methods; agents see one canonical
binder and precise errors. Complexity replaces duplicate setup with bounded
parameter initialization and lexical scope restoration. Expected speedup and
remaining effort are unknown. Complete package invalidation, lifecycle, owner
retirement, tier transitions and performance acceptance remain open.
