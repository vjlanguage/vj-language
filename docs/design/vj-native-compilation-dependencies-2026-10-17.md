# Native translation-unit dependency ownership

On macOS, `build/native_compile.zig` compiles configured C/C++ translation units
with the native SDK compiler, emits a depfile per object, tracks include-lookup
namespace identities, orders generated prerequisites, and memoizes native static
archives. `build/host_link.zig` recursively links source-owned static libraries
through that archive owner. Non-macOS executables retain the configured Zig
linker path. Unsupported or untracked native recipe forms fail the build.

`check_vj_native_compile_dependencies.py` defines an 18-case product acquisition
for cold builds, selective header invalidation, missing/precedence headers,
configuration modes and unchanged-cache reuse. `test_native_compile_dependencies.py`
checks the object-change oracle and include namespace identity. Repository search
found no maintained build or CI invocation of either script, and no acquisition
receipt in this checkout. Their presence does not establish the full product
matrix or selective-rebuild acceptance.

This source map establishes the current build owners and boundaries. It does not
claim cross-target qualification, broad recipe compatibility, or runtime and
performance effects. Earlier failed-acquisition chronology and unrun acceptance
lists have been removed.
