# LLVM Target Registration Admission Owner

Status: implemented and source-reviewed; operation-ABI-1 correctness, finite reproduction and fresh performance archived. Current operation-ABI-2 source and products pass independent correctness, finite reproduction and fresh two-workload performance qualification.

## Evidence and root cause

The retained single-entry AOT product exceeded the 10-second request deadline at public-read request 60. An independent alternating Node/VJ acquisition reproduced the same failure at source round 71. A live one-second sample places the main HTTP/scheduler thread creating a continuation compiler and the background compiler creating a native JIT session, both spinning in LLVM target lookup. Six independent compiler entry points previously registered native targets without synchronization.

[LLVM requires registration to exclude concurrent registry access](https://www.llvm.org/docs/doxygen/structllvm_1_1TargetRegistry.html). Its [LLVM 18.1.8 implementation](https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-18.1.8/llvm/lib/MC/TargetRegistry.cpp) checks an unsynchronized target name before publishing linked-list pointers. A corrupted cyclic list explains the captured spin, but list pointers were not inspected; that exact corruption is an inference. Distributed registration is a confirmed contract violation.

## Owner and data flow

Provider loading now performs target admission before returning any compiler symbols. Each native or trace provider exports a versioned, sized target descriptor with the linked `TargetRegistry::RegisterTarget` function address as registry identity and a native-target/printer/parser initializer. Providers sharing the same LLVM dynamic image share this identity. Separate LLVM registries have distinct identities. Supported platforms convert a function address to `uintptr_t`; native qualification remains required per platform.

The common `CodegenModule` loader mutex owns discovery, descriptor validation, first registration and publication. The first provider initializes each registry exactly once; later loads reuse its terminal outcome. Compilation/session creation never registers targets. Success publishes the provider; initialization failure stays explicit and terminal for that registry. Missing or incompatible descriptors fail before compiler API admission.

LLVM's registry retains code and target metadata pointers. Admission therefore deliberately retains the first initializer module for process lifetime, including failure, preventing unload/reload and address reuse. Registration records survive static teardown; normal session/code lifetimes still retire their generated entries and resources before releasing their module borrows. This bounded process lifetime retention is compiler image ownership, not an application artifact cache. LLVM remains lazily loaded and is not admitted during the CLI's early identity/build-info queries.

## Scope and failure boundaries

All scalar, program, object-load, continuation, native-session and trace registration calls were removed. Only the target descriptor initializer can mutate native registration. The provider boundary is internal and requires a matching build; old providers without the descriptor are rejected. Application semantics, checked CFG, tier policy and benchmark workload are unchanged. Rust and Cargo are not modified.

A dynamically loaded embedding that independently registers targets in the same LLVM registry is outside this owner's control and must follow the same LLVM contract. Legacy non-C++ compiler owners are not part of this product path. Windows and isolated static LLVM distributions require native parity evidence; this design does not claim that evidence from macOS.

## Acceptance

The native provider test starts 16 threads together, alternating fresh continuation and native-session creation before other LLVM use. Existing loader tests cover missing/mismatched providers and generated-code lifetimes. All five products must retain complete source checking, ordinary resource resolution and real application response contracts. The retained AOT failure reproduction must run against the repaired frozen product; successful finite repetitions establish only that disclosed stability scope. Fresh alternating Node comparisons must preserve correctness, shutdown, failed-run history and immutable product identities.

The expected benefit is removal of a fatal first-use race and repeated registration work. No startup or throughput improvement is claimed without the equivalent full-application measurements. A corrected runtime does not by itself remove remaining frontend admission costs or meet whole-language acceptance.

## Qualified native boundaries

Five guarded ReleaseFast product bundles passed 65 CLI probes, 100 complete source-checking gates, 130 predecessor/new route-contract responses and 50,000 real application responses from initially absent compiler-only installation namespaces. Product and compiler executable bytes match for each strategy. C++ ownership review approved the design and tests.

The assertion-active Debug native suite passes 50/50. Its exported compile commands were inspected: all 58 test translation units retain assertions. An earlier RelWithDebInfo full-suite run is retained as diagnostic evidence because some unrelated historical test targets disable assertions; it is not the full correctness gate. The changed native loader test explicitly retains assertions in optimized mode and passes in 100 fresh processes, each racing 16 continuation/native-session creations.

Mock admission checks cover 32 concurrent loads across two providers sharing a registry identity, distinct identities, retained initialization lifetime, sticky failure, and version/size/null/zero/missing descriptor rejection. Wrong native/trace compiler-API fixtures have valid target descriptors so they reach their original compiler-specific rejection boundary. A real-provider probe concurrently loads retained native and trace compiler libraries in one process and verifies their actual LLVM registry identities match. Copied provider hashes match frozen product resource identities. These are correctness and ownership checks, not performance measurements; Windows and static-linkage parity remain unverified.

## Retained failure reproduction

The exact public-read source workload, concurrency 16, 10,000 requests per run and 10-second request deadline was repeated in 100 alternating Node/AOT pairs. All 100 ordinary AOT launches and 2,000,000 diagnostic responses passed body/header validation and graceful exit. The three-second live-stack watchdog never triggered. Startup tracing stayed disabled, as in the failing acquisition. The observer retained process IDs and full streams; this batch is instrumented diagnostic evidence and does not supply comparative performance scores.

The preceding source round 71 timeout and live sample remain preserved under the single-entry checkpoint. This finite reproduction, direct registration ownership proof and concurrent first-use checks support the repair; they do not prove absence of all runtime failures or satisfy long-duration whole-language acceptance.

## Operation ABI admission contract

Native and trace operation APIs now advertise ABI 2. Removing operation-local target initialization changed the invocation precondition even though the table layout is unchanged. The common loader must complete registry admission before an operation is invoked. Exact version checks reject old clients using new providers and new clients using old providers. Target descriptor ABI remains 1. Negative operation fixtures advertise ABI 1 with valid target descriptors, exercising the operation-version rejection specifically. Source review approved this boundary; new-generation qualification is complete for the disclosed two-workload scope.

[Final operation-ABI-2 results and remaining startup owners](vj-cpp-llvm-registration-abi-results-2026-10-03.md) retain 2,000,000 fresh comparative responses, independently of the preceding ABI-1 generation.
