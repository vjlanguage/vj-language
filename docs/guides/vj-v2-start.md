# VJ v2 workspace

This directory is an independent snapshot of the current VJ working tree,
including local source changes and populated third-party dependency sources.
It has no Git repository or submodule metadata.

Benchmark acquisitions, experiment datasets, build products, compiler caches,
CodeGraph indexes, application databases, and deployment state were excluded.
Benchmark tools and source fixtures remain available.

## Build

Run from this directory:

```sh
scripts/maintenance/vj_build.sh vj-compiler --release=fast
```

The local `.env` contains only the LLVM 18 toolchain selection for this Mac.
Application credentials were not copied. The build prints its artifact root;
run its `bin/vj` executable with `run examples/demos/hello.vj`.

Build products are regenerated under `zig-out` and `.zig-cache`. These are
new products owned by this workspace, not copied artifacts from the original.
The original workspace remains available at `../vj`.

## Verification

The ReleaseFast compiler build completed in this workspace. Running
`examples/demos/hello.vj` exited successfully and exercised standard-library
output, integer and floating-point arithmetic, and loops. Historical tutorial
`01HelloWorld.vj` uses undeclared global output functions and is not the verified
startup example for this snapshot.
