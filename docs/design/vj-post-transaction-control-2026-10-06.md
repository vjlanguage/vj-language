# Post Mutation Transaction Control

Status: Implementation decision after ordinary-product fault acquisition.

## Evidence and boundary

The D14K create/update/delete fault acquisition observed rollback of the post and its taxonomy in all six VJ source/artifact cases. Both Node modes retained partial state in all six corresponding cases. Authentication and shutdown succeeded. The defect belongs to the Node business/storage control, not the C++ engine. Fixing it is required before full-write comparison; it is not an engine performance result.

Post plus category/tag changes form one atomic business update. Revisions are an explicitly separate best-effort operation after commit, matching the current VJ application contract. Validation and authentication remain before the transaction. Revision reliability, competing validation and concurrent update conflict policy remain separate admission questions.

## Mature mechanism and alternatives

[Go transactions](https://go.dev/doc/database/execute-transactions) execute their operations on one connection rather than routing through a general pool. [SQLite transactions](https://www.sqlite.org/lang_transaction.html) require explicit commit or rollback; a failed statement alone does not guarantee rollback of prior statements. [Node DatabaseSync](https://nodejs.org/api/sqlite.html) is synchronous on its owning thread.

Submitting BEGIN, writes and COMMIT independently through a pool is rejected: different connections can execute the statements. A connection lease spanning asynchronous worker messages is general but introduces lease queues, cancellation and shutdown states unnecessary for this control's known SQL sequence. The chosen control submits a generic SQL transaction batch as one accepted pool job. The worker owns one connection throughout and performs every step synchronously before returning. The synchronous mode uses the identical transaction owner on its normal connection. This is an ordinary storage mechanism available to the application control, not a fixture-specific execution path.

## Data flow and invariants

Steps contain trusted application SQL, a queryOne/run mode and bound parameters. A parameter may refer to a column of an earlier step's result; create uses INSERT RETURNING id and subsequent taxonomy writes bind that id. No user value becomes SQL text or a step reference. Steps do not contain transaction-control SQL. No callback or HTTP request object crosses the worker boundary.

The owner rejects nesting, begins with plain BEGIN (matching the current C++ SQLite owner), executes steps in order, commits once and publishes results only after success. Failure rolls back if SQLite still has an active transaction; automatic SQLite rollback is retained as failure. Rollback failure propagates with the original error and makes the connection unusable. Pool close drains this accepted job before native close; no transaction lease survives between worker messages. Whole-batch worker submission differs from VJ's separately awaited reserved-connection operations and must be disclosed in work/CPU attribution.

## Acceptance

Unit tests cover committed result references, later-statement rollback, duplicate failure, invalid references and no retained transaction. Real product tests must rerun create/update/delete late faults on source/artifact and both Node modes, checking exact errors, unchanged post/taxonomy/revision state, healthy subsequent service and graceful close. Full healthy post lifecycle and concurrent writer gates remain required. Old write scores belong to their old control identity.

Placement: Node application/storage control. Backend value: atomic business state. Agent verification: explicit descriptors and retained before/after state. Complexity: one transaction owner and one existing-pool operation; no Rust or C++ implementation change.
