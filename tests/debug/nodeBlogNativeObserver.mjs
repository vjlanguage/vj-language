// Test-owned observation only: no production SQL selector or cancellation hook.
import { createRequire } from "node:module";
import { writeSync } from "node:fs";
import { Server } from "node:net";
import { VjblogDatabase } from "../../benchmarks/http/nodeVjblogDatabase.mjs";
const require = createRequire(new URL("../../benchmarks/http/package.json", import.meta.url));
const sqlite3 = require("@appthreat/sqlite3").default;
const listen = Server.prototype.listen;
Server.prototype.listen = function (...args) {
  this.once("listening", () => writeSync(3, `LISTENING ${this.address().port}\n`));
  return listen.apply(this, args);
};
const all = sqlite3.Database.prototype.all;
sqlite3.Database.prototype.all = function (sql, params, callback) {
  if (/^\s*SELECT posts\.id, posts\.title/.test(sql)) {
    const started = statement => {
      if (/^\s*SELECT posts\.id, posts\.title/.test(statement)) { this.off("trace", started); writeSync(3, "SQL_STARTED\n"); }
    };
    this.on("trace", started);
    return all.call(this, sql, params, function (error, rows) {
      writeSync(3, `SQL_RESULT ${error?.code ?? "ok"}\n`);
      return callback.call(this, error, rows);
    });
  }
  return all.call(this, sql, params, callback);
};
const close = VjblogDatabase.prototype.close;
VjblogDatabase.prototype.close = function () {
  return close.call(this).then(() => {
    writeSync(3, this.slots.every(slot => slot.closed) ? "DATABASE_CLOSED\n" : "DATABASE_FAILED\n");
  });
};
