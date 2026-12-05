# Selected C++ Product and Release Content

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->

This record describes the current C++ CLI and release-content boundary. It
does not claim formal release acceptance.

## Product entry

The build embeds `component-runtime` and `component` as the execution solution
and startup policy. `vj build-info` reports those identities with target,
optimization, linkage, sanitizer and LLVM availability. The CLI dispatches
`run`, `build`, `check` and `lex` through `src/main.cpp`; product execution
uses `vj_cpp_product_run_process`. The no-argument/help path displays help and
does not start an interactive REPL.

See [`build/runtime.zig`](../../build/runtime.zig),
[`src/main.cpp`](../../src/main.cpp), and
[`cpp_product_runner.h`](../../engine/cpp/include/vj/cpp_product_runner.h).

## Release content boundary

The content contract accepts only `component-runtime` and the four declared
Linux/macOS x86_64/aarch64 targets. Installed and release layouts require
`bin/vj` plus the declared `cpp-runtime/stdlib/std` files. The inspector rejects
missing or extra standard-library files, symlinks, escaped paths and a
non-executable CLI. It records bytes and SHA-256 identities for declared files.

Release input verification binds a content root to build-info and target
metadata. `package_artifacts.sh` requires an explicit artifact root or staged
input and rejects runtime-only inputs as formal product approval. These checks
establish selected input and required-content boundaries; the content inspector
itself explicitly does not establish dependency relocation, signatures or
release acceptance.

See [`cpp_release_content.py`](../../scripts/build/release/cpp_release_content.py),
[`cpp_release_inputs.py`](../../scripts/build/release/cpp_release_inputs.py),
and [`package_artifacts.sh`](../../scripts/build/release/package_artifacts.sh).
