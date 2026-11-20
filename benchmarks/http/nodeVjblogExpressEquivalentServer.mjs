import express from "express";
import { parseJsonDocument } from "./strictJsonDocument.mjs";
import { identityContentCoding } from "./httpIdentityCoding.mjs";
import { blogEnvironment, blogHttpPolicies, blogRouteRegistration } from "./nodeVjblogHttpPolicies.mjs";
import { AsyncLocalStorage } from "node:async_hooks";
import { join } from "node:path";
import { mkdirSync } from "node:fs";
import { VjblogDatabase } from "./nodeVjblogDatabase.mjs";
import { registerPublicReadHandlers } from "./nodeVjblogPublicReadHandlers.mjs";
import { healthFromProbe } from "./nodeVjblogHealth.mjs";
import { readHealthProbe } from "./nodeVjblogHealthProbe.mjs";
import { registerAuthHandlers } from "./nodeVjblogAuthHandlers.mjs";
import { registerAdminReadHandlers } from "./nodeVjblogAdminReadHandlers.mjs";
import { registerTaxonomyMutationHandlers } from "./nodeVjblogTaxonomyMutationHandlers.mjs";
import { registerSettingsMutationHandler } from "./nodeVjblogSettingsMutationHandlers.mjs";
import { registerPageMutationHandlers } from "./nodeVjblogPageMutationHandlers.mjs";
import { registerPostMutationHandlers } from "./nodeVjblogPostMutationHandlers.mjs";
import { registerMediaMutationHandlers } from "./nodeVjblogMediaMutationHandlers.mjs";

const root = process.env.VJBLOG_ROOT;
const port = Number(process.env.VJBLOG_PORT ?? 3341);
if (!root) throw new Error("VJBLOG_ROOT is required");

for (const directory of ["data", "content", "media/uploads", "media/derived"]) {
  mkdirSync(join(root, directory), { recursive: true });
}
const databasePath = join(root, "data", "vjblog.db");
const database = new VjblogDatabase(databasePath, {
  connections: Number(process.env.VJBLOG_DB_CONNECTIONS ?? 2),
  storageProfile: process.env.VJBLOG_SQLITE_PROFILE,
  queueCapacity: Number(process.env.VJBLOG_DB_QUEUE_CAPACITY ?? 4096),
});
const requestContext = new AsyncLocalStorage();
const activeRequests = new Set();
function databaseOptions() { return { signal: requestContext.getStore()?.signal }; }
let closeDatabasePromise = null;
const shutdownErrors = [];
let server = null, shutdownStarted = false, shutdownPromise = null;
process.on("SIGINT", () => { void shutdown(); });
process.on("SIGTERM", () => { void shutdown(); });
try {
  await database.ready();
  if (shutdownStarted) await shutdownPromise;
} catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Database startup and cleanup failed"); }
  throw error;
}

async function healthAsync() {
  const probe = await readHealthProbe(sql => readOne(sql));
  return healthFromProbe(probe, { root, environment: blogEnvironment(process.env) });
}

function readAll(sql, params = []) { return database.readAll(sql, params, databaseOptions()); }
function readOne(sql, params = []) { return database.readOne(sql, params, databaseOptions()); }
function write(sql, params = []) { return database.write(sql, params, databaseOptions()); }
function transaction(steps) { return database.transaction(steps, databaseOptions()); }
function withTransaction(callback) { return database.withTransaction(callback, databaseOptions()); }
function closeDatabase() { return closeDatabasePromise ??= database.close(); }

// VJBlog validates its data-plane schema before constructing and listening on
// the API app. Do the same work before Node reports readiness.
try {
  if ((await healthAsync()).status !== "ok") {
    throw new Error("VJBlog schema is not ready; run vjblog/migrate.vj before starting the API");
  }
} catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Schema validation and cleanup failed"); }
  throw error;
}
if (shutdownStarted) await shutdownPromise;

const app = express();
app.enable("case sensitive routing");
app.enable("strict routing");
app.disable("x-powered-by");
app.use(identityContentCoding);
app.use(express.raw({ type: () => true, limit: 67108864, inflate: false }));
app.use((request, response, next) => {
  const controller = new AbortController();
  activeRequests.add(controller);
  const cancel = () => controller.abort();
  const closed = () => { if (!response.writableFinished) cancel(); cleanup(); };
  const cleanup = () => {
    activeRequests.delete(controller);
    request.off("aborted", cancel); response.off("close", closed); response.off("finish", cleanup);
  };
  request.once("aborted", cancel); response.once("close", closed); response.once("finish", cleanup);
  requestContext.run(controller, next);
});
app.use(blogHttpPolicies());
app.use((request, _response, next) => {
  request.rawBody = request.body ?? Buffer.alloc(0);
  try { request.body = parseJsonDocument(request.rawBody); }
  catch { request.body = undefined; }
  return next();
});
const registered = blogRouteRegistration(app);

const publicReadRoutes = [
  ["/health", async (_request, response) => {
    const body = await healthAsync();
    return response.status(body.status === "ok" ? 200 : 500).json(body);
  }],
];

registerPublicReadHandlers(registered, { readAll, readOne });
for (const [path, handler] of publicReadRoutes) registered.get(path, handler);

const auth = registerAuthHandlers(registered, { readOne, write, withTransaction, env: process.env });
registerAdminReadHandlers(registered, {
  readAll,
  readOne,
  requireAuthenticatedUser: auth.requireAuthenticatedUser,
});
registerTaxonomyMutationHandlers(registered, { readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerSettingsMutationHandler(registered, { readAll, readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerPageMutationHandlers(registered, { readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerPostMutationHandlers(registered, { readOne, write, transaction, withTransaction, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerMediaMutationHandlers(registered, { root, readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registered.finish();
app.use((error, _request, response, _next) => {
  if (error.type === "entity.too.large") return response.status(413).set("Connection", "close").set("Content-Length", "27").end("request body limit exceeded");
  response.status(error.status ?? 500).json({ error: "internal_error", message: "The API could not complete the request." });
});
try { server = app.listen(port, "127.0.0.1"); }
catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Listener startup and cleanup failed"); }
  throw error;
}
server.on("error", error => { void shutdown(error); });

function shutdown(cause = null) {
  // A fatal failure can escalate an already running graceful drain.
  if (cause) {
    shutdownErrors.push(cause);
    for (const controller of activeRequests) controller.abort();
  }
  if (shutdownPromise) return shutdownPromise;
  shutdownStarted = true;
  shutdownPromise = (async () => {
    const errors = shutdownErrors;
    if (server?.listening) {
      try { await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve())); }
      catch (error) { errors.push(error); }
    }
    try { await closeDatabase(); } catch (error) { errors.push(error); }
    if (errors.length) console.error(new AggregateError(errors, "Application shutdown failed"));
    process.exit(errors.length ? 1 : 0);
  })();
  return shutdownPromise;
}
