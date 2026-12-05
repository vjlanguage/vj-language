# C++ header build inputs

`build/cpp_header_inputs.zig` binds project header content and include
namespace identities to each reachable C++ compile module. The content input
and empty namespace directory use separate producers so content-only changes
do not change unrelated translation-unit include arguments.

`scripts/build/tooling/cpp_header_inputs.py` computes the content and namespace
identities. `build/host_link.zig` attaches them to the compilation graph.
`scripts/checks/product/check_vj_native_compile_dependencies.py` exercises
header-only changes, include lookup changes, no-op rebuilds, and configuration
variants in its isolated acceptance fixture.

The fixture and implementation establish build dependency behavior. Historical
CLI producer identities and application qualification in the former note are
specific to its October 2026 acquisition.
