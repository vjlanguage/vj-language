# vjAgent

`vjAgent` is a first-party VJ package for calling a local
[ACP v1](https://agentclientprotocol.com/protocol/v1/overview) coding agent.
It is a development package and has no published registry artifact yet.

## One-shot task

Add a path dependency while developing in the VJ checkout:

```json
{
  "dependencies": {
    "vjAgent": { "path": "../path/to/vj_packages/vjAgent" }
  }
}
```

```vj
import { AgentCommand, TaskRequest, run, errorKindName } from "vjAgent"
import { Result } from "std.result"
import io from "std.io"

async func main() -> int {
    let command = AgentCommand {
        executable: "/absolute/path/to/acp-agent",
        arguments: ["--acp"]
    }
    let request = TaskRequest {
        cwd: "/absolute/path/to/project",
        prompt: "Review the current change"
    }
    match await run(command, request) {
        Result::Ok(outcome) => {
            io.print(outcome.text)
            return 0
        },
        Result::Err(error) => {
            io.print(errorKindName(error.kind) + ": " + error.detail)
            return 1
        }
    }
    return 1
}
```

The caller selects the executable, arguments, working directory, and prompt.
The package launches no agent on import. `run` creates one session, collects
`agent_message_chunk` text, returns the agent's `stopReason` and `sessionId`,
and closes its child. Permission requests are rejected or cause the turn to
be cancelled when the agent offers no reject option. Both cases return
`PermissionRequired` after the agent finishes the turn.

The ACP adapter is also exported as `vjAgent/acp`. Both entry points currently
provide the same one-shot `run` operation.

## Current contract

- ACP v1 over newline-delimited UTF-8 JSON-RPC on stdio.
- Text prompts and text response chunks. Stderr is drained and discarded.
- No client filesystem, terminal, authentication, or MCP capability is advertised.
- A JSON-RPC line is limited to 1 MiB.
- Errors are `AgentError { operation, kind, detail }`; `kind` is an
  `AgentErrorKind` variant. The variants include
  `LaunchFailed`, `UnsupportedProtocol`, `AuthenticationRequired`,
  `PermissionRequired`, `MalformedMessage`, `TransportExit`, `TransportError`,
  and `RemoteError`.

Retained sessions, streaming events, client-side cancellation, interactive
permission approval, non-text content, and an agent timeout are outside this
first API slice.

## Offline verification

`tests/test_one_shot.sh <installed-bin/vj>` exercises source and checked
programs against the deterministic ACP peer. It covers Unicode split across
stdout reads, stderr backpressure, permission denial, protocol and response-ID
mismatches, malformed JSON, stdout EOF, and repeated child lifetimes.
