# Source Checkout Setup

Date: 2026-10-02. Status: Source-inspected workflow; clean-machine build not executed.
Scope: Repository development, not certified end-user installation.

## Choose the implementation scope

Read the [current architecture map](../design/vj-current-architecture-2026-11-09.md) first.
The root Makefile uses the guarded Zig build. A separate Rust package lives in
engine; its toolchain and feature set are not interchangeable with the root product.

The [Zig manifest](../../build.zig.zon) declares minimum Zig 0.16.0. This is a
manifest requirement, not proof that arbitrary later Zig versions work. Select a
compatible toolchain and inspect the [build options](../../build/options.zig).
Vendor and LLVM requirements depend on the selected strategy and build options;
inspect [dependency scripts](../../scripts/build/tooling/) and
[runtime build ownership](../../build/runtime.zig) before downloading or rebuilding.
An existing local checkout does not prove clean-machine setup parity.

## Guarded build and tests

From the repository root:

```sh
make build
make test
```

Both targets route through [vj_build.sh](../../scripts/maintenance/vj_build.sh),
which uses the [build lock and resource guard](../../scripts/lib/maintenance/with_vj_build_lock.py).
Use ZIG to select a compiler path. Pass strategy-specific options through the
wrapper when a task explicitly requires that strategy. The current default is
legacy; listing a strategy is not recommending or validating it for all workloads.
For product-consuming Make targets, VJ_ARTIFACT_ROOT identifies the actual artifact
root. Inspect retained build output before choosing a binary; do not assume a
source-tree path or combine outputs from different strategies.

## Deployment and examples

No portable installation, download URL, platform matrix, or clean-machine acceptance
is certified by this guide. Historical release instructions remain in
[release records](../project/RELEASE.md) under their dated scope. Historical snippets
are not current runnable examples. New examples need a declared language/toolchain
version, execution strategy, expected behavior, and reproduced acceptance before
being added to a current quick start. Do not install toolchains or publish artifacts
merely to reconcile documentation.
