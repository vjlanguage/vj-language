# VJLang current architecture

This diagram describes the ordinary product path in the repository as inspected
on 2026-11-09. It follows the selected Zig-built C++ `component-runtime` path.
The separate Rust/Cargo package is shown as an independent implementation scope,
not as a stage in the ordinary product pipeline.

## Product architecture

```mermaid
flowchart TB
    Source["VJ source files"] --> CLI["vj CLI / launcher<br/>src/main.cpp"]
    CLI --> Prep["Preprocess + parse<br/>preprocessor · ParserSession"]
    Prep --> AST["AST"]
    AST --> Modules["Module loader + package compilation session<br/>imports · package closure · source lifetime"]
    Modules --> Sem["Semantic analysis<br/>builtins · types · complete transitive static-import graph"]
    Pack["Authenticated semantic interface packs"] -. "optional input; validated against source identity" .-> Modules
    Sem --> Checked["Checked source program"]
    Checked --> Lower["Component lowering / freeze"]
    Artifact["Authenticated checked artifact"] --> Hydrate["Artifact validation + hydration"]
    Hydrate --> Component
    Lower --> Component["CheckedComponentProgram<br/>typed CFG · layouts · call/host plans"]

    Component --> Session["ComponentProductSession"]
    Session --> Scheduler["Component scheduler / job runtime"]
    Scheduler --> Exec["Component baseline execution<br/>direct executable-memory tier where available"]
    Exec --> Values["Component values, heap, frames, task and environment stores"]
    Exec <--> Host["Host capabilities and services"]
    Host --> IO["stdout/stderr · filesystem · environment · clock"]
    Host --> Net["HTTP server/client and networking"]
    Host --> Data["SQLite / database services"]
    Exec --> Result["Product result / process exit status"]

    Build["Zig build + guarded wrapper<br/>build.zig · scripts/maintenance/vj_build.sh"] -. "builds and selects product" .-> CLI
    Tools["Adjacent tools and surfaces<br/>formatter · LSP · docgen · package CLI · VS Code extension"] -. "separate entry points; not all share execution path" .-> Source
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
Do not read Rust feature presence as ordinary product selection or as proof of
parity with the C++ path.

## Reading the boundaries

- Static semantic admission covers the entry module's transitive static-import
  graph, including bodies that are not reached during execution. Component
  lowering then creates executable plans for the admitted entry and its
  reachable execution references.
- The ordinary source path feeds `CheckedComponentProgram`; the artifact path
  validates and hydrates an authenticated component image into that same
  execution owner.
- Zig owns build orchestration and target-specific artifact selection. The
  language frontend and selected runtime implementation on this path are C++.
- The formatter, LSP, doc generator, package CLI, and editor extension are
  adjacent tools. Their presence does not mean they all run through the product
  launcher or have identical semantic coverage.
- This is a source-routing architecture view, not a claim of complete language,
  standard-library, platform, or performance acceptance. See the
  [current source-state record](vj-current-state-2026-10-02.md) for evidence
  limits and implementation details.

## Source anchors

- `src/main.cpp`: ordinary CLI, source parsing, package/module loading,
  semantic admission, and handoff to the product runner.
- `engine/cpp/src/cpp_product_runner.cpp`: freezes checked source into a
  component program and creates/drives `ComponentProductSession`.
- `build.zig`, `build/runtime.zig`, and `scripts/maintenance/vj_build.sh`:
  guarded product build and runtime selection.
- `engine/Cargo.toml` and `engine/src/main.rs`: separate Rust package and
  binary.
