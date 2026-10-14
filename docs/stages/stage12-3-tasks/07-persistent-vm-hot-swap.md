# Stage12.3 Task 07: Persistent VM Hot Swap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Apply newly linked module code to the existing VM without stopping the HTTP
server or destroying the VM.

## Output

- Request-boundary-safe module/function replacement
- Old artifact retirement after active calls finish
- Explicit policy for entry initialization and exported API changes

## Acceptance

- The listening socket remains valid across a successful reload.
- Existing connections are not forcibly closed by the compiler path.
- New requests observe the new function bindings.
- A failed reload keeps the old VM code serving requests.

## Implemented So Far

- Hot reload now accepts an owner-provided compile callback.
- `vj run --watch` publishes leaf dirty-module bytecode directly into the
  existing VM and retains published `BCModule` objects until VM shutdown.
- The real vjblog smoke path reports `worker hot swap ... VM/server kept alive`
  after a one-module edit.
- Non-entry exported-API edits now compile their reverse-dependent closure in
  dependency levels and publish it to the same VM without restarting the
  server; entry-module edits still use the safe semantic-graph fallback.

The hot-reload owner failure regression confirms that failed compilation leaves
the VM alive. Publication runs from the owning network poll boundary, and
published bytecode modules are retained until VM shutdown so active frames
cannot reference freed code.
