# One C++ Product Entry Image

Status: five products and clean compiler-only installation qualified; predecessor/new acquisition qualified; fresh Node acquisition failed on an AOT request deadline.

## Evidence and decision

Fifty traced ordinary-source launches place approximately 15 ms between parent spawn and compiler-main entry. The interval includes process creation, executable loading, selection and scheduling; it is not exclusive dyld time. Source inspection confirms that the C++ launcher immediately execs the compiler, without performing useful application admission. The build currently links and installs both images.

Install the maintained C++ CLI image as the ordinary `vj` command. Keep `vj-compiler` as an installed name for compiler tooling, with identical executable bytes and command ownership. This is one CLI implementation, not a wrapper or alternative performance selector. Remove C++ dispatch from the historical launcher and do not build that launcher for any of the five C++ flags. Historical legacy products retain their existing artifact-selector owner.

The mechanism matches the direct CLI-to-engine entry in [Node's main source](https://github.com/nodejs/node/blob/main/src/node_main.cc). It does not imply that Node and VJ have identical initialization or static checking requirements.

## Boundaries and invariants

- The ordinary product command owns argument validation, identity queries, compilation, complete semantic checking, host services and execution.
- `build-info` remains available before compiler initialization.
- `compiler-identity` moves to the same CLI owner. It hashes the current executable and its sibling server through the existing identity contract; both installed names yield the same identity.
- The C++ product's no-argument command reports usage and exits 2, consistently through both installed names. It does not enter the legacy REPL.
- A sibling provider/resource path stays relative to the executable directory. Installation under either CLI name must locate the same resources.
- Script argument contents and ordering, compiler errors before user effects, process signals, graceful shutdown and runtime ownership remain required acceptance behavior.
- No LLVM provider is eagerly linked into the entry executable. The provider's existing lazy ownership contract remains in force.
- The build-only `vj-compiler` step must install the ordinary product entry too; release-prefix and platform executable suffix handling must use the selected build target.

There is no new GC, scheduler, value model or compilation tier. The C++ entry uses the existing checked-program engine chosen by its build flag. Removing the intermediary exec changes startup ownership rather than application workload.

## Failure modes and migration

Missing executable/server identity inputs must produce the existing identity failure instead of a fabricated digest. Malformed/no arguments must fail without reaching frontend initialization. The five products must share the same public command contract. Unsupported platforms remain unverified until a native build and execution provide evidence.

First qualify command/identity/resource behavior and complete static checking. Then compare retained predecessor and replacement products in alternating rounds of the same ordinary-source application, and compare all five flags with fresh Node pairs. Frozen source, binaries and resources are checked before and after acquisition. Preserve first useful response, authenticated persistence, per-response CPU and shutdown checks. Archive commands, absolute measurements, ranges and paired intervals.

## Expected outcome and limits

The expected improvement is startup time by removing one executable transition. Its exclusive cost is unknown; 15 ms is a composite interval and must not be presented as the expected saving. Sustained throughput is expected to remain governed by the existing runtime; measurement must decide whether that expectation holds. Complete semantic checking remains before user effects. No cache or prepared lane is introduced. The whole-language performance goal stays open until its broader acceptance contract is established.

## Installation qualification

Five guarded products pass 65 command invocations, 100 ordinary-source semantic gates, and 130 predecessor/new route-contract responses. The installed ordinary and compiler commands are byte-identical for every strategy. PATH lookup works; identity queries match; isolated missing-server queries fail explicitly.

Each strategy was also built using only the `vj-compiler` target into a previously absent release-subpath product directory. Each resulting product included its public command, compiler name, server, installed standard library and applicable provider. Each ran compiled-continuation checks and 10,000 validated real application responses with graceful shutdown, totaling 50,000 installation-qualification responses. The shared build cache and system LLVM distribution were not cold; only the product installation namespace was initially absent. These runs prove native macOS installation behavior, not Windows runtime parity or comparative performance.

Review rejected an initial generation with incomplete compiler-only install dependencies and inconsistent Windows release executable suffixes. A subsequent graph build rejected two stale filename references after consolidating duplicate compiler install owners. Both generations retain zero qualified benchmark responses and are archived independently. The corrected owner now has one compiler install artifact, target-specific server/compiler filenames, and provider/server dependencies on the compiler-only install target. Source review approved the final delta.

## Discovered blocker: LLVM registry admission

The fresh Node comparison failed during sustained AOT requests and the same failure reproduced in a separate alternating diagnostic. The live sample places the HTTP/scheduler main thread and background compiler together in `TargetRegistry::lookupTarget`. Source calls native-target registration separately in scalar compilation, object loading, program compilation, continuation creation, JIT-session creation and trace compilation. The measured providers share the same `libLLVM` image.

[LLVM's registry contract](https://www.llvm.org/docs/doxygen/structllvm_1_1TargetRegistry.html) requires registration to exclude concurrent registry access. Its [registration implementation](https://llvm.org/doxygen/TargetRegistry_8cpp_source.html) publishes an unsynchronized linked-list head and target next pointer. Concurrent first initialization is therefore an actual ownership defect; a cyclic registry explains the observed spin but was not directly inspected. The buffered frontend stdout did not identify the failed phase.

The next replacement boundary is registry admission before exposing any compiler operation. The product's common provider loader should own admission once per LLVM registry, not once per compiler instance or independently in each shared library. A provider reports its registration identity and initializer through an authenticated same-build boundary. The common owner serializes first admission, publishes success or an explicit terminal failure, and retains the provider/LLVM lifetime so registered identities cannot outlive their image or be reused after unload. Providers sharing a dynamic LLVM image share admission; isolated static distributions must be distinguished by registry identity. No compiler/session operation performs target registration after admission.

This is a proposal, not implemented repair. Acceptance requires concurrent first use across continuation/native/trace compilers, provider failure and lifetime checks, ordinary application correctness, the retained failure reproduction and fresh equivalent performance. Do not eagerly load LLVM at CLI startup, disable background compilation, extend request deadlines, or exclude failed runs to disguise the defect.
