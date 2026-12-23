# VJ agent interoperability architecture

Status: proposed product contract. The API sketches below require compiling fixtures before they become public signatures.

## Decision

Build `vjAgent` as a first-party, optional VJ package. Its ordinary API describes tasks, results, sessions, events, and permission decisions. Its `vjAgent/acp` entry implements the Agent Client Protocol (ACP) client over stdio. The selected C++ product runtime and `std.process` own only the reusable child-process and duplex byte-stream capability needed underneath it. Published documentation and an installable skill teach coding agents how to use the package.

This division keeps three rates of change independent: the VJ language and host runtime, an external wire protocol, and application workflows. The stable contract is what a VJ caller asks an agent to do and what it can observe. ACP versions remain explicit at the adapter boundary. A future protocol receives a separate adapter once a real second protocol and workload establish its requirements.

ACP connects a client to a coding agent. It does not define a uniform raw model-provider API. The existing VJ documentation MCP serves language documentation to external agents. An ACP session may pass MCP server configuration to its agent where supported; this does not merge their implementations or release contracts. See the [ACP v1 overview](https://agentclientprotocol.com/protocol/v1/overview), [session setup](https://agentclientprotocol.com/protocol/v1/session-setup), and [VJ agent artifact instructions](../../integrations/agent/README.md).

## Evidence and current boundary

- The selected product is the Zig-built C++ component runtime. Rust/Cargo is an independent implementation scope: [current architecture](vj-current-architecture-2026-11-09.md).
- The selected product's [`std.process`](../../engine/vj/cpp/product/std/process.vj) currently exposes no child-process stream API. Another [`std.process`](../../engine/vj/cpp/std/process.vj) declares a framed channel, whose [implementation](../../src/runtime/vj_process_channel.cpp) uses a four-byte length prefix. ACP stdio requires newline-delimited UTF-8 JSON-RPC, so that channel cannot directly carry ACP messages: [ACP transport](https://agentclientprotocol.com/protocol/v1/transports).
- The product has typed JSON values, `Result`, and task declarations in [`std.jsonValue`](../../engine/vj/cpp/product/std/jsonValue.vj), [`std.result`](../../engine/vj/cpp/product/std/result.vj), and [`std.task`](../../engine/vj/cpp/product/std/task.vj). Their presence does not establish a child-process lifecycle or ACP interoperability contract.
- [`backendBoot`](../../vj_packages/backendBoot/vj.json) demonstrates an optional first-party package with explicit exports in the checkout. Public package acquisition currently uses staged local content or focused `file://` flows, not a certified VJ registry: [package policy](../features/package-manager.md). The earlier [compiled-package proposal](vj-compiled-package-boundary-2026-10-12.md) is not an implemented general distribution contract.
- [Standard-library rules](../standards/vj-standard-library-design-rules.md) require one recoverable error contract, explicit resource ownership, cancellation and shutdown semantics, demand-driven imports, and provider integrations above portable core capabilities. Compiler archives remain binary-only; learning material belongs on the documentation site and separate agent artifacts: [repository rules](../../AGENTS.md).

## Shapes considered

### Built-in `std.agent`

`std.agent` would own subprocess management, ACP, sessions, and task convenience calls. It gives users one familiar import, but ties protocol changes and vendor launch choices to the language release and makes the standard library own an agent framework.

### Optional `vjAgent` package

`std.process` owns generic process operations. `vjAgent/acp` owns ACP transport and wire state. `vjAgent` owns task and session semantics, with no wire JSON in its ordinary API. This is the selected shape. It requires a separately installed package and an explicit compiler compatibility declaration, which the existing release and documentation channels can carry.

There is no generic plugin registry in the initial design. The package/module boundary is enough for one ACP implementation. The first additional protocol should establish the common adapter contract through a working integration instead of an invented interface.

## Module and state ownership

```mermaid
flowchart LR
    User["VJ application or coding agent"] --> Facade["vjAgent: task and session API"]
    Facade --> Acp["vjAgent/acp: ACP v1 client"]
    Acp --> Proc["std.process: typed child and duplex streams"]
    Proc --> Host["C++ product host service"]
    Docs["Versioned docs, examples, skill, docs MCP"] -. "teaches published API" .-> User
```

| Owner | State and contract |
| --- | --- |
| `ChildProcess` | OS process, stdin/stdout/stderr streams, exit, termination, and close. A process closes its streams and retires its child at shutdown. |
| `AcpConnection` | One child transport, negotiated ACP version and capabilities, pending JSON-RPC IDs, input decoder, and agent-initiated requests. Closing settles pending operations once. |
| `AgentSession` | One ACP session ID and conversation lifetime. It cannot outlive its connection. |
| `PromptTurn` | One prompt's updates, permission requests, cancellation, and terminal outcome. Every accepted turn reaches one terminal state. |
| Application | Agent command, workspace, user authorization, permission decisions, and whether to use an answer. |

The ordinary one-shot call creates and closes its connection and session. A caller that needs another turn explicitly retains a session. There is no process-global mutable agent registry or implicit reuse of a previous conversation.

## Public API contract

The sketch describes the intended semantics; a compiling VJ fixture will settle the exact declaration and async syntax.

```vj
import agent from "vjAgent"

let target = agent.command("/path/to/acp-agent", ["--acp"])
let request = agent.TaskRequest {
    cwd: projectRoot,
    prompt: "Review the changed module and report the most important issue",
    timeoutMs: 120000,
    permission: agent.PermissionPolicy::Deny
}
let result = await agent.run(target, request)
match result {
    Result::Ok(outcome) => { print(outcome.text) },
    Result::Err(error) => { print(error.detail) }
}
```

`run(target, request) -> Result<TaskOutcome, AgentError>` is the canonical one-shot operation. Empty answer text remains a valid outcome. The outcome records the stop reason and session identity when supplied, plus observed metadata only when reported by the agent. Requested model settings are never presented as observed settings. The target is an explicit executable and argument array or a user-declared named profile; importing the package does not scan local tools or select a provider.

`open(target, options) -> Result<AgentSession, AgentError>` is the retained-session operation. A session offers `prompt(content)`, `cancel(turn)`, `events(turn)`, and `close()`. The events include answer chunks, tool progress, notices, permission requests, and terminal state. `close()` is idempotent; use after close produces a typed error. The caller can use the `vjAgent/acp` entry when it needs protocol capabilities, raw ACP content kinds, or explicit session loading.

Recoverable failures use one `AgentError` enum/record contract, including launch failure, authentication required, unsupported protocol or capability, permission required or denied, transport exit, malformed message, timeout, and cancellation. Errors retain the operation and relevant agent/session context. A denied or unhandled permission request is not silently approved. For unattended `run`, the default policy is `Deny`; a request requiring approval terminates with `PermissionRequired`. For an interactive turn, permission is an event with an ID; the caller resolves that ID with `AllowOnce` or `Deny` while the turn remains active. The implementation must process this response concurrently with the outstanding prompt request so that neither side waits on the other indefinitely. No claim of filesystem read-only isolation follows from a prompt or an ACP access label.

The API does not expose `any` process handles or arbitrary JSON as its canonical resource and result types. Wire JSON remains at the protocol boundary. Every state owner specifies cleanup on cancellation, child exit, malformed input, and host shutdown.

## ACP adapter contract and evolution

The initial adapter targets ACP v1 over stdio. Its baseline is `initialize`, capability negotiation, advertised authentication flow, `session/new`, `session/prompt`, `session/update`, agent-initiated permission requests, `session/cancel`, and prompt completion. `session/load` is available only when the connected agent advertises it. The adapter records exactly which ACP client capabilities it advertises; unsupported filesystem, terminal, content, authentication, or other methods are never advertised as implemented. See [initialization](https://agentclientprotocol.com/protocol/v1/initialization) and [prompt flow](https://agentclientprotocol.com/protocol/v1/overview).

The router correlates request IDs while also handling notifications and requests from the agent. Stderr is diagnostic output; stdout carries only ACP messages. The adapter admits only a protocol version and required fields it actually implements. Unknown optional updates can remain opaque at the advanced ACP boundary while ordinary callers receive stable typed events. The site currently labels ACP v1 as latest and v2 as preview; a v2 adapter gets its own qualification before being exposed as supported: [v1](https://agentclientprotocol.com/protocol/v1/overview), [v2](https://agentclientprotocol.com/protocol/v2/overview).

`vjAgent` uses its own semantic version and declares a minimum VJ release. Its release notes state supported ACP versions, transport, client capabilities, platforms, and tested agent implementations. An external agent's executable flags, credentials, and model configuration remain owned by that agent. A later HTTP transport or VJ-authored ACP agent/server role is a separate module and acceptance scope. A raw model-provider integration is also a separate product contract. Public delivery requires an admitted, source-free compiled package with only the required library and metadata payload; a checkout-local source package is a development input, not a public distribution artifact. The independent [VJ package registry](vj-package-registry-architecture.md) is its intended public package channel once both products pass their acceptance gates.

## Agent-facing documentation product

The canonical documentation site owns the published API reference and examples. Its `llms.txt` index and version-aware VJ documentation MCP expose the same pages to coding agents. A small installable `vj-agent-development` skill points to the matching release, supported compiler/package versions, exact import paths, runnable examples, and verification commands. It links to canonical reference pages instead of copying API definitions that can drift.

Publish these materials with one release identity:

1. **Quickstart:** install from the supported package source, configure a known ACP command, run one task, inspect a typed outcome, and close all resources.
2. **API reference:** actual compiled signatures, ownership, errors, event variants, permission defaults, and cancellation behavior.
3. **Compatibility matrix:** ACP version and transport, optional capabilities, authentication, session load, content kinds, platforms, and exact tested agent versions.
4. **Compiling example projects:** one-shot question; review with no permissions granted; multi-turn session; streaming progress; permission approval for a write; timeout and cancellation; agent exit; an agent-supplied MCP server; and two independent agents running in separate sessions.
5. **Extension guide:** adapter boundary, a custom ACP-compatible command, and the process for qualifying a new protocol, transport, or agent/server role.
6. **Troubleshooting and migration:** each typed error with a minimal correction, plus version-specific API changes.

Every example has a manifest pinning package compatibility, an expected result shape, and a deterministic fake ACP agent for offline verification. Selected examples also run against real agents and name the observed platform and version. Detailed examples and learning documents ship through the documentation channel, outside the binary-only compiler archive.

## Delivery and acceptance

1. **Generic process capability.** Specify and implement a typed, argv-only child process with bidirectional byte streams in the selected C++ product. Verify partial reads, newline traffic, EOF, stderr, child exit, timeout, cancellation, and resource retirement in source and checked-artifact execution. Blocking I/O must not hold the owner event loop. Record the build owner, target, budget, retained inputs, and retirement criteria before isolated build work.
2. **ACP v1 client.** Use a deterministic fake agent to verify initialization, version and capability negotiation, interleaved notifications, agent-initiated permission requests, request-ID matching, prompt completion, cancellation, unsupported capabilities, and clean exit. Assert only the advertised client capabilities. Use the official ACP test suite where its client coverage applies.
3. **Live interoperability.** From an extracted source-free VJ distribution, complete a one-shot task and a multi-turn session against one real ACP agent. Exercise a second independent agent implementation before claiming the public task API is portable. Record exact tool versions, platform, commands, and observed results.
4. **Distribution and agent use.** Establish and verify a source-free compiled package import path before public release. Reject unapproved files in the package and test its extracted contents outside the checkout with no implementation source available. Publish matching API pages and skill; have a coding agent in a clean workspace discover the documentation, compile an example, run a task, and inspect the result without repository source. Verify that a program that never imports `vjAgent` incurs no agent initialization cost.

Each gate qualifies only its exercised runtime, target, and workload. A public registry installation path is documented only after that path is itself released and verified.

## Current limitations

This document is a design, not an implementation claim. The selected product lacks the child-process stream and typed handle contract required by the proposed package. The API sketches have not been compiled. The source-free compiled package import path is not yet qualified for this product. No VJ ACP client interoperability, platform parity, or long-term compatibility has yet been established.
