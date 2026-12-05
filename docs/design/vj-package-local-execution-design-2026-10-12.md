# Package execution ownership

The current C++ runtime authenticates package-local owners, but executable
storage is still linked into one physical closure. `CheckedPackageUnit` creates
immutable per-package views over that linked `CheckedSourceProgram`, mapping
package symbols and globals to physical slots. It does not own an independent
type graph or copied function table. See
[`checked_package_unit.hpp`](../../engine/cpp/include/vj/checked_package_unit.hpp),
[`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp),
and [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp).

Closure publication validates package identities, body/global ownership,
relocation targets, signatures, and async contracts. Direct calls resolve the
authenticated target package/symbol through its unit view. The maintained
`function_values_link_beyond_two_packages` test exercises a three-package
function-value relocation, execution, codec round-trip, and package-order
permutation in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

Independent physical package storage remains a design direction, not the current
runtime contract. The historical startup timings in the former proposal have
no retained acquisition in this checkout; no performance or whole-application
acceptance is claimed here.
