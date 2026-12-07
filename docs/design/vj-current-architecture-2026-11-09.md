# VJLang current architecture

This diagram follows the selected Zig-built C++ `component-runtime` product
path. The separate Rust/Cargo package is an independent implementation scope,
not a stage in the ordinary product pipeline.

## Product architecture

```mermaid
flowchart TB
    Source["VJ source files"] --> CLI["vj CLI / launcher<br/>src/main.cpp"]
    CLI --> Prep["Preprocess + parse"]
    Prep --> AST["AST"]
    AST --> Modules["Module loading and package compilation"]
    Modules --> Sem["Semantic analysis"]
    Pack["Optional authenticated semantic interface packs"] -.-> Modules
    Sem --> Checked["Checked source program"]
    Checked --> Prepare["Prepare in-memory checked component"]
    Prepare --> SourceRun["Source run"]
    SourceRun --> Component["Executable checked component"]
    SourceRun -. "unless valid adjacent manifest and artifact" .-> Adjacent["Adjacent .vjp cache"]
    Adjacent --> ArtifactPath["Validate + hydrate artifact"]
    Artifact["Explicit .vjp input"] --> ArtifactPath
    ArtifactPath --> Component
    Checked --> Build["build writes checked artifact"]

    Component --> Session["ComponentProductSession"]
    Session --> Scheduler["Component scheduler / job runtime"]
    Scheduler --> Exec["Component execution<br/>typed-slot tier retained; packaged native baseline may be loaded"]
    Exec --> Values["Component execution state"]
    Exec <--> Host["Host capabilities and services"]
    Host --> IO["I/O services"]
    Host --> Net["Network services"]
    Host --> Data["Database services"]
    Exec --> Result["Product result / process exit status"]

    BuildSystem["Zig build and guarded wrapper"] -. "builds selected product" .-> CLI
    Tools["Formatter · LSP · docgen · package CLI · VS Code extension"] -. "separate entry points" .-> Source
```

## Separate implementation scope

```mermaid
flowchart LR
    RustSource["VJ source"] --> RustCLI["engine Cargo binary / driver"]
    RustCLI --> RustFront["Rust lexer/parser · module/type analysis · typed HIR"]
    RustFront --> RustChecked["Rust checked program / CFG artifact"]
    RustChecked --> RustExec["Rust interpreter and separately gated backend features"]
```

The Rust graph is independent of the root Makefile's ordinary Zig/C++ product.
Rust features do not select the ordinary product or establish parity with C++.

For `vj run file.vj`, the launcher uses `file.vjp` only when its authenticated
source manifest and artifact are admitted; otherwise it compiles the source
into an in-memory checked component. An explicit `.vjp` input goes directly to
artifact admission. The runtime retains the typed-slot tier; an admitted native
image can provide the packaged baseline.

## Reading the boundaries

- This map records product selection and implementation scope. It does not
  certify language, standard-library, platform, or performance acceptance.
  Dated checkpoints are historical evidence; verify claims against current
  owners before applying them.

## Source anchors

- [C++ launcher](../../src/main.cpp) and [product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Artifact reader](../../engine/cpp/src/cpp_product_artifact_reader.cpp), [execution tiers](../../engine/cpp/include/vj/component_job_runtime.hpp), and [runtime build](../../build/runtime.zig)
- [Product build](../../build/runtime.zig), [tool build](../../build/tools.zig), and [build guard](../../scripts/maintenance/vj_build.sh)
- [Rust package](../../engine/rust/Cargo.toml) and [Rust launcher](../../engine/rust/src/main.rs)
