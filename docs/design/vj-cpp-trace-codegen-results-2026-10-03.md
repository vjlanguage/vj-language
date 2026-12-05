# C++ trace compiler split (2026-10-03)

This dated result described a `cpp-trace-jit` product build that loaded an
installed LLVM compiler provider and reported five-strategy measurements. Its
referenced evidence and performance directories are absent from this checkout,
so the binary identities, provider linkage results, sanitizer counts, and
performance tables are not reproducible here.

The current root build identifies the product as `component-runtime` in
`build/runtime.zig`; package build selection checks that product name. The
component runtime has internal trace-compilation tiers, but that does not
establish the older standalone `cpp-trace-jit` product or provider split.
`engine/cpp/include/vj/codegen_module.hpp` declares a provider loader, but no
implementation or caller for `CodegenModule::load` is present in the current
source tree. The old `engine/cpp/codegen/CMakeLists.txt` describes a separate
provider build and is not connected to the root product route.

The historical readiness and RSS results are not current product performance
evidence. Re-evaluate trace compilation against the selected component build
and fresh retained application measurements before making provider or
performance claims.
