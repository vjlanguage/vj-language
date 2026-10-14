import assert from "node:assert/strict";
import { Worker as NativeWorker } from "node:worker_threads";
import { test } from "node:test";
import { VjblogDbWorkerPool } from "./nodeVjblogDbWorkerPool.mjs";

test("partial native worker launch is reaped before readiness rejects", { timeout: 10_000 }, async () => {
  const workers = [];
  const MockWorker = class {
      constructor(url, options) {
        if (workers.length === 1) throw new Error("Injected second-worker launch failure");
        const worker = new NativeWorker(url, options); workers.push(worker); return worker;
      }
    };
  try {
    const pool = new VjblogDbWorkerPool(":memory:", { size: 2, workerConstructor: MockWorker });
    await assert.rejects(pool.ready(), /second-worker launch failure/);
    assert.equal(workers.length, 1);
    assert.equal(workers[0].threadId, -1);
    assert.equal(pool.slots[0].exited, true);
    await assert.rejects(pool.close(), /second-worker launch failure/);
  } finally { await Promise.all(workers.map(worker => worker.terminate())); }
});
