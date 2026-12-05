# Portable checked generic templates

Status: pending. Checked packages carry generic declaration and parameter
identity, but current source does not provide a portable parametric body that a
consumer can specialize into an admitted concrete function. This is separate from
ordinary source generics and from packages that ship only prebuilt concrete uses.

## Current boundary

[`CheckedCallableDeclaration`](../../engine/cpp/include/vj/checked_callable_declaration.hpp)
validates canonical generic binders from the admitted package declaration. The
semantic package reader restores declaration and type metadata in
[`module_semantic_pack.cpp`](../../src/module/module_semantic_pack.cpp).
[`CheckedExecutionInstances`](../../engine/cpp/include/vj/checked_execution_instances.hpp)
can map external callable references, while its body collection still requires a
locally admitted checked body. These owners establish signature identity and
external callable lookup; they do not establish portable generic body execution.

The direct, re-export facade, and phantom-parameter probes are defined in
[`portable_template_package_test.py`](../../engine/cpp/tests/portable_template_package_test.py).
That script checks source/repeat identities, package build, checked consumer,
program/AOT restore, initializer effects, and an invalid uncalled-body control.
It is not registered in the maintained build graph. The old raw acquisition path
(`docs/plan/evidence/portable-template-20261018T051020Z/`) is absent here. The
October metrics record six checked-consumer failures, with program/AOT consumer
replay not reached; treat those results as historical. Current source confirms
the missing body-admission boundary, but this checkout contains no current run of
the harness.

## Decision

Carry checked parametric bodies with exact declaration and ordered parameter
identity, then specialize through the ordinary concrete CFG admission and runtime
path. Do not infer binders from names, reopen source during restoration, limit
consumers to provider-factory instances, or add a second generic evaluator.

Parameter identity alone does not authorize a body. A generic signature without an
authenticated body remains non-executable. Concrete instance identity includes
the defining declaration and every ordered argument, including unused parameters.
Template state may not execute initializers or host effects during admission or
specialization. Restored consumers must use the same immutable package generation
as the signature and body.

## Acceptance boundary

A maintained gate must qualify direct, renamed/re-exported, and phantom generic
exports across source, checked consumer, consumer program restore, and AOT restore.
It must check exact outputs, source-repeat logical identity, provider ownership,
dormant initializer exclusion, invalid uncalled bodies before effects, and no
source-compiler re-entry during artifact replay. Add malformed owner/body and
stale-generation rejection before effects. These cases establish only the tested
body forms; broader closure, nested generic, recursion, host-effect, and
invalidation combinations remain separate until exercised.

The focused Python harness is currently not a maintained target. The ordinary
source generic and package-provenance tests in
[`executable_generic_roots_test.py`](../../engine/cpp/tests/executable_generic_roots_test.py)
cover concrete roots and package identity, not portable generic body admission.
