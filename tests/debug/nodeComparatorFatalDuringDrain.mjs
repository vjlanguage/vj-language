// Test-owned fatal listener event injection; the application keeps its owner.
import { Server } from "node:net";

const listen = Server.prototype.listen;
let server;
Server.prototype.listen = function (...args) {
  server = this;
  return listen.apply(this, args);
};
process.on("SIGUSR2", () => server.emit("error", new Error("Injected fatal listener failure during drain")));
