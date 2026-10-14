# C++ product cutover boundary audit

Historical source audit: subsequent user authorization changed retirement order. Legacy REPL/debug surfaces were removed before replacements. See [the execution retirement record](../completed/vj-cpp-legacy-execution-retirement-2026-10-05.md) for the current product boundary; the line numbers and migration ordering below are historical.

Status: source audit, not runtime acceptance. This records remaining work for the user-authorized engine integration; it does not reactivate retired queues or change the language host. Product source is frozen during the provider-pinned performance acquisition. No Rust implementation change is authorized or needed.

## Verified entry-point ownership

| Entry | Current source evidence | Disposition |
|---|---|---|
| Ordinary source run | `src/main.cpp:17485` transfers the checked frontend inputs to `vj_cpp_product_run_source`; the selected-product branch returns before legacy bytecode execution. | New execution owner is integrated; exact workload and semantic gates still apply. |
| Explicit checked artifact | `src/main.cpp:15056` invokes the public checked-artifact runner after format and producer admission. | New execution owner is integrated; retained artifact gates qualify their recorded cases. |
| Build and build-and-run | `src/main.cpp:13841` compiles and publishes a checked program; build-and-run reads the public artifact and invokes the same artifact runner. | Integrated for checked program output; do not infer other emit-mode parity. |
| Legacy bytecode and startup images | `src/main.cpp:15251` rejects `.vjbc` and `.vjimg` when the C++ product is selected. | No legacy execution fallback in this branch. Legacy source remains compiled elsewhere; presence alone does not prove execution. |
| REPL | `src/main.cpp:12822` enters `repl_init`/`repl_run`; `src/repl/repl.cpp:839` creates `VjVM` after generic IR and bytecode emission. | Confirmed legacy execution owner; interactive integration is incomplete. |
| Debug / debug-server | `src/main.cpp:14880` enters the DAP server. `src/debug/diagnostics_runtime_session.cpp:406` creates `VjVM`; its compile routine builds generic IR, emits bytecode, and loads it into that VM. | Confirmed legacy diagnostics execution owner; debugger integration is incomplete. |
| Default product | `build/options.zig:52` defaults `cpp-solution` to `legacy`. | Changing only the default cannot establish full cutover. |

CodeGraph MCP transport was unavailable during this audit. Known source and targeted searches were used without creating or rebuilding an index. These references identify the inspected source generation; later edits require a fresh audit.

## Replacement requirements before implementation

The public interactive and debug surfaces must use the same checked execution owner, host catalogue, value representation, lifecycle, and failure rules as ordinary execution. They must not convert checked CFG back to legacy bytecode or create a second runtime to preserve old behavior.

Interactive execution needs a defined transaction for semantic admission, declaration publication, persistent globals, source locations, and resource lifetime. A rejected submission must not publish declarations or execute effects. Runtime failure must preserve the documented effect semantics and leave resource cleanup observable. Inspect existing source-session append/catalogue primitives before adding another owner.

Debug execution needs source locations and frame/value inspection on the checked scheduler. Define pause, resume, step, breakpoint, cancellation, and teardown boundaries, including how native frames are inspected or returned to checked execution. Existing DAP transport can remain only if its execution ownership changes. Do not claim debugger acceptance merely because the DAP server starts or emits a response.

After those owner gates pass, select the default C++ policy from the qualified representative workload comparison and its complexity/resource costs. Verify ordinary commands, installed provider resolution, source checking before effects, artifact rejection/admission, and representative service behavior on the default product. Retire replaced production owners and update build/package dependencies at their actual boundary. Keep historical tests as behavioral evidence.

## Proportionate product review

- Backend/automation benefit: one runtime contract for service execution, interactive diagnosis, and automated debugging; no hidden alternate runtime semantics.
- Agent understanding and repair: source locations, explicit state transitions, deterministic failure and cleanup, and executable public-command acceptance checks.
- Placement: engine owns execution, values, frames, and lifecycle. Product frontends own submission and DAP transport. This work does not expand the language or redesign the standard library.
- Complexity cost: interactive transactions and debugger observability require explicit designs; changing build flags does not provide them.
- Acceptance evidence: recorded source/artifact product suites and five-policy benchmark captures cover their stated scenarios. REPL/debug, default-owner, packaging/release, and broader semantic parity remain unqualified.

## Next decisions supported by evidence

Finish the running provider-pinned comparison before mutating its inputs. The earlier completed capture retains its AOT write-tail failure and late-provider-identity limitation. It supports continued C++ investigation but does not qualify strict final product acceptance. Then design and implement the remaining execution-owner boundaries, beginning with interactive submission and checked frame observability. CPU profiling is still required to identify the remaining per-response cost; timing ratios alone do not explain it.
