# VJ follow-up task list

Use this list to select the next execution goal. See the editor gate results below for completed qualification and promotion decisions. A prerequisite is listed only when it affects acceptance. Existing passes apply to the recorded artifact, target, and workload.

The Rust and VS Code P0 workflow passed on macOS ARM64 in a clean VS Code profile outside the checkout. The cumulative GA module ledger closed at 341/341 and the runtime backend ledger at 29/29, including the R432 ARM64 comparison. The tasks below cover remaining work and qualification of future artifacts. See the [GA ledger](vj-ga-remaining-modular-acceptance-2026-11-12.md) and [runtime backend ledger](vj-runtime-backend-validation-reset-2026-11-23.md).

## VS Code P1

| ID | Task | Prerequisite | Acceptance |
| --- | --- | --- | --- |
| EDITOR-01 | Qualify the Linux VS Code workflow | Linux desktop and matching Rust archive and VSIX | A clean profile outside the checkout verifies standard-library completion and definition, formatting, run, and source debugging. |
| EDITOR-02 | Close native `vjls` parity and decide default promotion | EDITOR-01 and the supported editor matrix | Compare the advertised capabilities of the TypeScript server and native `vjls` on the supported targets. Record the promotion decision using installed VSIX evidence. |
| EDITOR-03 | Establish the VSIX release workflow | Selected target matrix | The workflow builds and checks target VSIXs, verifies installation, records the Marketplace version, and produces versioned artifacts ready for publication. |
| EDITOR-04 | Add Rust debugger attach | Running Rust debug session | VS Code attaches to a real process, inspects it, and disconnects with the documented process lifecycle. |
| EDITOR-05 | Add pause while running | Rust debug session | Pause interrupts a running fixture, exposes its real stack and locals, and allows execution to resume. |
| EDITOR-06 | Add conditional breakpoints | Rust debug session | A representative conditional breakpoint stops only when its condition is true. |
| EDITOR-07 | Pass debuggee arguments | Rust CLI argument contract | The debuggee observes its arguments as supplied by the VS Code launch configuration. |

Sources [LSP GA plan](vj-language-native-lsp-ga-plan-2026-08-07.md) and [Rust debugger](../../engine/rust/src/debugger.rs).

The current editor syntax and diagnostic defects are scheduled as **EDITOR-08–EDITOR-19** in the [editor language parity plan](vj-editor-language-parity-plan-2026-12-23.md). These tasks cover the keyword matrix, workflow syntax, semantic diagnostics and focused installed-extension acceptance.

### EDITOR-01 through EDITOR-03 results

- **EDITOR-01 passed on Linux ARM64 and Linux x86-64.** Clean VS Code profiles outside the checkout installed the 0.2.157 platform VSIX and used the extracted Rust release. Both language servers passed standard-library module and member completion, definition, formatting, run, and source debugging. Linux x86-64 used emulation for correctness.
- **EDITOR-02 passed the local three-platform parity matrix.** Native `vjls` retains receiver type information for unfinished member access and reads the same installed Rust standard-library declarations as the TypeScript backend. TypeScript remains the default because the VSIX contains its server and formatter. Native `vjls` requires a separately installed executable and explicit selection.
- **EDITOR-03 qualified the 0.2.157 VSIX candidates.** The [VSIX workflow](../../.github/workflows/vscode-vsix.yml) checks the grammar, both language servers, and clean-profile installation for macOS ARM64, Linux ARM64, and Linux x86-64. Marketplace dispatch uses a version tag and an expected source commit.


### EDITOR-04 through EDITOR-07 results

The macOS ARM64 Rust release and platform VSIX passed in a clean VS Code profile outside the checkout. VS Code attached to a real loopback debug process, inspected its source frame, paused the running interpreter twice, and detached without terminating it. The debuggee resumed and exited successfully. A conditional breakpoint skipped false hits and stopped with the expected typed local. An invalid assignment condition produced an unverified breakpoint with a message. Launch arguments preserved spaces, an option-like argument, and an empty string through `std.processArgs.args()`. Focused Rust CLI checks also covered the socket lifecycle, the stdio session, and argv through source and checked program execution.

The [editor documentation](../../vscode-vj/README.md#rust-release) describes the one-session loopback attachment, detach behavior, and argument contract.


## Rust release and runtime

| ID | Task | Prerequisite | Acceptance |
| --- | --- | --- | --- |
| RUST-01 | Select and qualify the Rust release target matrix | Supported operating systems and ABIs are agreed | Each selected target has an independently verified archive with `vj`, `vj-run`, and the required binary runtime content. The extracted archive passes the supported smoke checks outside the checkout. |
| RUST-02 | Establish a repeatable Rust distribution workflow | RUST-01 | CI records artifact, source, version, and target identity and stages the verified Rust archives for release. |
| RUST-03 | Close remaining HTTP socket-control compatibility gaps | Documented socket operations used by backendBoot | Each selected operation has a focused Rust/C++ behavior check over the supported transport. |
| RUST-04 | Align live file response completion | Agreed transport completion contract | Success, read failure, and peer disconnect at the last-frame boundary produce the documented outcome. |

Sources [Rust package script](../../scripts/build/release/package_rust.sh) and [Rust HTTP runtime](../../engine/rust/src/http_runtime.rs).

### RUST-01 and RUST-02 results

The first Rust matrix covers macOS ARM64 and Linux glibc on ARM64 and x86-64. All three `v1.0.0-rc.3` archives passed content, architecture, binary version, source compilation, and checked-program execution through both `vj` and `vj-run`. macOS ran natively and reported a 13.3 deployment target for both binaries. Linux ran on Ubuntu 22.04 with glibc 2.35 and no checkout mounted, using ARM64 virtualization and x86-64 emulation for correctness.

The [Rust candidate workflow](../../.github/workflows/rust-release-candidate.yml) stages each archive with source commit and tree, target, version, toolchain, and verification logs. The aggregate receipt gate passed against the three locally produced candidates. The hosted workflow is ready for dispatch on the release branch.

### RUST-03 and RUST-04 results

- **RUST-03.** The macOS ARM64 Rust and C++ runs exercised pause and resume, timeout callbacks, HTTP and raw input on the same socket, wire byte counts, idle and queued `destroySoon`, and a local TCP reset. The Rust runtime also passed split-request and peer-reset checks. The default C++ release build now takes its standard library from [the C++ product tree](../../engine/vj/cpp/product/std). The macOS ARM64 archive passed the socket checks against current backendBoot through both source execution and the paired checked-program runner in a fresh workspace with repository reads denied.
- **RUST-04.** Live file completion is resolved after Hyper flushes the final output to the transport. A bounded transport test verified normal delivery, a file truncated after open, and a peer disconnect with the final frame backpressured.

## Agent distribution and website

| ID | Task | Prerequisite | Acceptance |
| --- | --- | --- | --- |
| AGENT-01 | Package a version-aware VJ documentation MCP service | Canonical docs index and release identity | A supported MCP client installs the service, discovers the intended release, and retrieves official Markdown with canonical URLs. |
| AGENT-02 | Package installable VJ Skills | Released compiler and canonical documentation | A clean supported Agent client installs the Skills and completes a representative VJ development task using the matching release. |
| AGENT-03 | Integrate MCP and Skills into a VJ release | AGENT-01 and AGENT-02 | Both artifacts have matching versions, installation and update instructions, and fresh-environment evidence. |
| WEB-01 | Qualify and deploy the website update | Selected website artifact and production deployment access | The production ingress serves the intended build and passes the agreed website and API smoke checks. |
| WEB-02 | Verify production documentation discovery | WEB-01 and published canonical documentation | The official site serves its `/llms.txt` mirror, the mirror resolves to the canonical index, and linked Markdown pages can be retrieved directly. |

Sources [Agent distribution roadmap](vj-agent-documentation-distribution-2026-12-14.md) and [product artifact release SOP](../guides/product-artifact-release-sop.md).

### AGENT-01 and AGENT-02 results

- **AGENT-01.** The independently installable npm archive contains 144 official Markdown documents for `v1.0.0-rc.3`. A fresh Codex CLI 0.167.0 profile installed the stdio service, confirmed the release, searched the catalog and read the official modules guide using its canonical URL.
- **AGENT-02.** The separate Skills archive installs `vj-development` and `vj-editor-debugging` into a Codex workspace. In a fresh macOS ARM64 workspace outside the checkout, Codex used the development skill and MCP to write a two-module program. Source execution and checked-program execution with the matching Rust candidate produced `VJ AGENT`. The same program built and ran as a standalone AOT executable with the published C++ release.

[Build and installation instructions](../../integrations/agent/README.md).

### AGENT-03 results

The [Native LLVM Release workflow](../../.github/workflows/native-llvm-release-manual.yml) assembles the VJ documentation MCP and Skills as separate, version-matched GitHub Release assets alongside the five compiler archives. The release checksum manifest covers all seven archives. The aggregate job verifies a clean Codex install and runs a checked program with the matching Linux x86-64 archive before uploading.

Local acceptance assembled the formal output with the five verified published `v1.0.0-rc.3` compiler inputs. Clean Codex CLI 0.167.0 passed discovery, official Markdown retrieval, and source and checked-program smoke checks on native macOS ARM64 and in a Linux x86-64 container. A clean macOS Codex model session used the installed development skill and MCP to implement and run the two-module VJ task through the assembled compiler archive. The [publication checklist](../project/RELEASE.md#checksums) lists the upload set.

## VJBlog production acceptance

| ID | Task | Prerequisite | Acceptance |
| --- | --- | --- | --- |
| BLOG-01 | Qualify the selected Linux deployment candidate | Selected architecture and production ingress | Verify migration, startup, navigation, feeds, sitemap, and missing-article HTTP status for the deployed candidate. |
| BLOG-02 | Verify shared OSS caching (`PUB-05`) | Cache-enabled production OSS proxy | Record a shared-cache hit and verify that replacing an object invalidates the warmed response for the supported image styles. |
| BLOG-03 | Rehearse production WordPress migration (`MIG-06`) | Real WordPress export and linked media inventory | Reconcile migrated content, terms, media, and representative legacy URLs against the export. |
| BLOG-04 | Rehearse restoration of deployed data (`OPS-02`) | Deployed database backup and object inventory | Restore to an isolated instance and reconcile database state, local/OSS objects, publication jobs, and public links. |
| BLOG-05 | Verify production publishing and operations (`TEAM-06`, `OPS-01`) | BLOG-01 and nominated test accounts | Verify private publication and cache boundaries, session behavior, and failure history and retry through the deployed ingress. |

Source [CMS remaining delivery priorities](vjblog-cms-development-backlog-2026-11-20.md#remaining-delivery-priorities).

## VEJS editor

| ID | Task | Prerequisite | Acceptance |
| --- | --- | --- | --- |
| VEJS-01 | Complete include paths | Supported include syntax and project resolution rules | Completion resolves fixture include paths in an installed VSIX. |
| VEJS-02 | Navigate partials and layouts | Shared resolution rules from VEJS-01 | Definition opens the correct template across files. |
| VEJS-03 | Diagnose template errors | Supported block and include grammar | Unmatched blocks and unresolved includes are reported at the right source locations. |
| VEJS-04 | Index template symbols | Supported template declaration forms | Document and workspace symbol search find fixture declarations. |
| VEJS-05 | Format mixed markup and VEJS | Approved formatting rules | Format Document aligns tags and preserves embedded VJ and visible text in fixtures. |
| VEJS-06 | Qualify controller and view-model hooks | A representative controller/view-model contract | The selected integration supports a documented navigation or editing workflow in a fixture application. |

Source [VEJS roadmap](../../vscode-vejs/docs/ROADMAP.md).

## Candidate execution goal

VS Code P1 is the first candidate for selection. EDITOR-01 establishes the missing Linux baseline and EDITOR-03 carries verified artifacts through the release process. EDITOR-02 uses the platform evidence for its promotion decision. EDITOR-04 through EDITOR-07 can be accepted independently. For any selected batch, exercise the affected features and commit by functional module.
