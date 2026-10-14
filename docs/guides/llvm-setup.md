# LLVM Setup for VJ Native Code Generation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Scope: source and developer builds only.** The installation steps below are
> for contributors compiling VJ from a checkout. A formal VJ portable release
> must bundle or otherwise close its LLVM runtime dependency, so an end user
> can download, extract, run `bin/vj`, and use supported native-build commands
> without Homebrew, APT, a separate LLVM install, Zig, or the VJ repository.
> The portable-release contract is owned by
> [`docs/plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).

VJ emits native assembly, LLVM IR, objects, shared libraries, and executables
only through its LLVM backend. It never substitutes VJ IR for native output.

## Install LLVM

Install LLVM for the architecture on which the VJ binary will run.

```bash
# macOS
brew install llvm

# Ubuntu/Debian
sudo apt install llvm-dev
```

Point VJ at the selected toolchain when automatic detection is insufficient:

```bash
export LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config
zig build -Dinstall_aux_tools=true
```

## Verify Native Emission

```bash
$VJ_ARTIFACT_ROOT/bin/vjc --emit-asm examples/demos/hello.vj -o hello.s
$VJ_ARTIFACT_ROOT/bin/vjc --emit-llvm examples/demos/hello.vj -o hello.ll
$VJ_ARTIFACT_ROOT/bin/vj build --emit asm examples/demos/hello.vj -o hello-vj.s
$VJ_ARTIFACT_ROOT/bin/vj build --emit llvm-ir examples/demos/hello.vj -o hello-vj.ll
```

Each command succeeds only when the VJ binary was built with
target-compatible LLVM support. A missing, disabled, or incompatible LLVM
backend produces a nonzero exit status before creating a native output file.

For VJ IR without LLVM, use `vjc --emit-ir`; for executable VM input, use the
default bytecode emission.

## Build Modes

- Default: VJ detects compatible LLVM automatically.
- `-Dllvm=false`: builds without the LLVM native backend; native emission
  commands reject their request explicitly. This is useful for contract tests.
- `-Drequire_llvm=true`: fails the build when compatible LLVM is unavailable.
  Formal release builds enable this requirement automatically.

## Troubleshooting

If native emission reports that LLVM backend support is required, confirm the
selected `llvm-config` belongs to the current target architecture, then rebuild
VJ with `LLVM_CONFIG` set to that path.
