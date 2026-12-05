# Concrete checked execution instances

Status: current C++ implementation map, rechecked 2026-12-05. This record makes
no application-wide correctness or performance qualification.

## Identity rule

A generic declaration may produce multiple concrete executable instances.
Each collected function retains its defining symbol and ordered concrete type
arguments; typed-body discovery and CFG lowering consume the same immutable
instance type view. A declaration identity alone is not sufficient to identify
an executable generic instance.

## Current owners

- [`CheckedExecutionInstances`](../../engine/cpp/include/vj/checked_execution_instances.hpp)
  collects per-function definitions, concrete arguments, checked signatures,
  and type views.
- [`CheckedSourceProgram`](../../engine/cpp/include/vj/checked_source_program.hpp)
  authenticates source/package owners and publishes the collected instances.
- [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp)
  lowers bodies from the immutable instance snapshot.
- [`SessionTypeCatalogue`](../../engine/cpp/include/vj/session_type_catalogue.hpp)
  owns runtime-facing nominal and concrete type identities.

## Focused fixtures

- [`session_type_catalogue_test.cpp`](../../tests/doctest/engine/session_type_catalogue_test.cpp)
  covers distinct generic instances and stable accepted instance identity.
- [`portable_template_package_test.py`](../../engine/cpp/tests/portable_template_package_test.py)
  exercises generic package instances, including a phantom type argument.
- [`portable_dependency_callable_test.py`](../../engine/cpp/tests/portable_dependency_callable_test.py)
  resolves a generic callable in its defining package.

The 2026-10-08 record cited four v4/v5, substitution, and reproduction evidence
paths. All four are absent from this checkout. Their acquisition counts and
fixed-workload acceptance are not retained here as independently verified
results. The listed code and fixtures do not establish general language
coverage or a startup/memory improvement.
