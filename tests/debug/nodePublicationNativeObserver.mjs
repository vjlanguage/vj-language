// Test-only observation of ordinary native work; no alternate execution path.
import { writeSync } from "node:fs";
import sqlite3 from "../../benchmarks/http/node_modules/@appthreat/sqlite3/lib/sqlite3.js";
import { VjblogDatabase } from "../../benchmarks/http/nodeVjblogDatabase.mjs";
import { publishSql } from "../../benchmarks/http/nodeVjblogPublishService.mjs";

const run = sqlite3.Database.prototype.run;
sqlite3.Database.prototype.run = function (sql, ...args) {
  if (sql === publishSql) {
    const started = statement => {
      if (statement === publishSql) {
        this.off("trace", started);
        writeSync(3, "SQL_STARTED\n");
      }
    };
    this.on("trace", started);
    const callback = args.pop();
    args.push(function (error, ...values) {
      writeSync(3, `SQL_RESULT ${error?.code ?? "ok"}\n`);
      return callback.call(this, error, ...values);
    });
  }
  return run.call(this, sql, ...args);
};
const close = VjblogDatabase.prototype.close;
VjblogDatabase.prototype.close = function () {
  return close.call(this).then(() => writeSync(3, "DATABASE_CLOSED\n"));
};
