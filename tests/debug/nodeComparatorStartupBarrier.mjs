// Test-owned preload pauses readiness only after real native initialization.
import { writeSync } from "node:fs";
import { Server } from "node:net";
import { VjblogDatabase } from "../../benchmarks/http/nodeVjblogDatabase.mjs";

const listen = Server.prototype.listen;
Server.prototype.listen = function (...args) {
  writeSync(3, "LISTENED\n");
  return listen.apply(this, args);
};
let barrierHandle;
const ready = VjblogDatabase.prototype.ready;
VjblogDatabase.prototype.ready = function () {
  return ready.call(this).then(() => {
    barrierHandle = setInterval(() => {}, 1000);
    writeSync(3, "READY\n");
    return new Promise(() => {});
  });
};
const close = VjblogDatabase.prototype.close;
VjblogDatabase.prototype.close = function () {
  return close.call(this).then(() => {
    clearInterval(barrierHandle);
    writeSync(3, this.slots.every(slot => slot.closed) ? "DATABASE_CLOSED\n" : "DATABASE_FAILED\n");
  });
};
