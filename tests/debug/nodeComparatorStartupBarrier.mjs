// Test-owned preload: pause only the application's readiness await, after real
// SQLite/worker initialization. Production files contain no barrier selector.
import { writeSync } from "node:fs";
import { Server } from "node:net";
import { isMainThread } from "node:worker_threads";
import { VjblogDbWorkerPool } from "../../benchmarks/http/nodeVjblogDbWorkerPool.mjs";
import storageOwner from "../../benchmarks/http/nodeVjblogSqliteStorage.cjs";

if (isMainThread) {
  const listen = Server.prototype.listen;
  Server.prototype.listen = function (...args) {
    writeSync(3, "LISTENED\n");
    return listen.apply(this, args);
  };
  const ready = VjblogDbWorkerPool.prototype.ready;
  VjblogDbWorkerPool.prototype.ready = function () {
    return ready.call(this).then(() => {
      writeSync(3, "READY\n");
      return new Promise(() => {});
    });
  };
  const close = VjblogDbWorkerPool.prototype.close;
  VjblogDbWorkerPool.prototype.close = function () {
    return close.call(this).then(() => {
      const clean = this.slots.every(slot => slot.exited && slot.exitCode === 0 && slot.closeAcknowledged);
      writeSync(3, clean ? "POOL_CLOSED\n" : "POOL_FAILED\n");
    });
  };
  const closeDatabase = storageOwner.closeConfiguredDatabase;
  storageOwner.closeConfiguredDatabase = function (db, storage) {
    const result = closeDatabase(db, storage);
    writeSync(3, "MAIN_CLOSED\n");
    return result;
  };
}
