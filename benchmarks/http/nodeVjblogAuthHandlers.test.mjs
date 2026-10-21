import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import bcrypt from "bcryptjs";
import { VjblogDatabase } from "./nodeVjblogDatabase.mjs";
import { after, before, test } from "node:test";
import { registerAuthHandlers } from "./nodeVjblogAuthHandlers.mjs";

let tempDirectory;
let database;
let handlers;
let owner;

before(async () => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-auth-"));
  database = new DatabaseSync(join(tempDirectory, "auth.db"));
  database.exec(`
    CREATE TABLE users (
      id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL,
      role TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '', bio TEXT NOT NULL DEFAULT '',
      website_url TEXT NOT NULL DEFAULT '', github_url TEXT NOT NULL DEFAULT '',
      x_url TEXT NOT NULL DEFAULT '', avatar_media_id INTEGER NOT NULL DEFAULT 0,
      is_active INTEGER NOT NULL DEFAULT 1, auth_version INTEGER NOT NULL DEFAULT 0
    );
    CREATE TABLE refresh_tokens (
      id INTEGER PRIMARY KEY, token_hash TEXT NOT NULL UNIQUE, family_id TEXT NOT NULL,
      user_id INTEGER NOT NULL, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
      expires_at TEXT NOT NULL, used_at TEXT NOT NULL DEFAULT '', revoked_at TEXT NOT NULL DEFAULT '',
      replaced_by_hash TEXT NOT NULL DEFAULT '', created_ip TEXT NOT NULL DEFAULT '',
      user_agent TEXT NOT NULL DEFAULT ''
    );
  `);
  database.prepare(`INSERT INTO users
    (id, username, password_hash, role, display_name, auth_version)
    VALUES (1, 'admin', ?, 'admin', 'Site Admin', 2)`).run(bcrypt.hashSync("correct-horse", 4));

  const routes = new Map();
  const app = {
    get: (path, handler) => routes.set(`GET ${path}`, handler),
    post: (path, handler) => routes.set(`POST ${path}`, handler),
  };
  owner = new VjblogDatabase(join(tempDirectory, "auth.db"), { readConnections: 1 });
  await owner.ready();
  handlers = registerAuthHandlers(app, {
    readOne: (...args) => owner.readOne(...args), write: (...args) => owner.write(...args),
    withTransaction: (...args) => owner.withTransaction(...args), env: { VJ_ENV: "test" },
  });
  handlers.routes = routes;
});

after(async () => {
  await owner?.close();
  database?.close();
  if (tempDirectory) rmSync(tempDirectory, { recursive: true, force: true });
});

function request(body, headers = { "content-type": "application/json" }) {
  return {
    body,
    get(name) { return headers[name.toLowerCase()] ?? ""; },
  };
}

function response() {
  return {
    statusCode: 200,
    body: undefined,
    status(code) { this.statusCode = code; return this; },
    json(value) { this.body = value; return this; },
  };
}

async function call(method, path, body, headers) {
  const result = response();
  await handlers.routes.get(`${method} ${path}`)(request(body, headers), result);
  return result;
}

test("login rejects malformed and incorrect credentials without issuing tokens", async () => {
  const malformed = await call("POST", "/api/auth/login", { username: "admin", password: "x" }, { "content-type": "text/plain" });
  assert.equal(malformed.statusCode, 400);
  assert.deepEqual(malformed.body, { error: "invalid_request", message: "JSON username and password are required." });

  const invalid = await call("POST", "/api/auth/login", { username: "admin", password: "wrong" });
  assert.equal(invalid.statusCode, 401);
  assert.equal("access_token" in invalid.body, false);
  assert.equal("refresh_token" in invalid.body, false);
});

test("login, session, refresh rotation, replay rejection, and logout follow the auth lifecycle", async () => {
  const login = await call("POST", "/api/auth/login", { username: "admin", password: "correct-horse" });
  assert.equal(login.statusCode, 200);
  assert.equal(login.body.user.id, "1");
  assert.equal(login.body.user.role, "admin");
  assert.ok(login.body.access_token);
  assert.ok(login.body.refresh_token);

  const session = await call("GET", "/api/auth/session", undefined, {
    authorization: `Bearer ${login.body.access_token}`,
  });
  assert.equal(session.statusCode, 200);
  assert.deepEqual(session.body, { user: login.body.user });

  const rotated = await call("POST", "/api/auth/refresh", { refresh_token: login.body.refresh_token });
  assert.equal(rotated.statusCode, 200);
  assert.notEqual(rotated.body.refresh_token, login.body.refresh_token);

  const replay = await call("POST", "/api/auth/refresh", { refresh_token: login.body.refresh_token });
  assert.equal(replay.statusCode, 401);
  assert.deepEqual(replay.body, { error: "refresh_invalid", message: "The refresh token is invalid." });
  const tokenRows = database.prepare(`SELECT used_at, revoked_at FROM refresh_tokens
    WHERE user_id = 1 ORDER BY id`).all();
  assert.ok(tokenRows[0].used_at);
  assert.ok(tokenRows[0].revoked_at);
  assert.ok(tokenRows[1].revoked_at);

  const secondLogin = await call("POST", "/api/auth/login", { username: "admin", password: "correct-horse" });
  const logout = await call("POST", "/api/auth/logout", { refresh_token: secondLogin.body.refresh_token });
  assert.deepEqual(logout.body, { ok: true });
  const loggedOut = await call("POST", "/api/auth/refresh", { refresh_token: secondLogin.body.refresh_token });
  assert.equal(loggedOut.statusCode, 401);
});

test("mutation authorization validates the signed token and current user version", async () => {
  const login = await call("POST", "/api/auth/login", { username: "admin", password: "correct-horse" });
  const allowed = response();
  const user = await handlers.requireAuthenticatedUser(request(undefined, {
    authorization: `Bearer ${login.body.access_token}`,
  }), allowed);
  assert.equal(user.id, 1);
  assert.equal(allowed.body, undefined);

  const denied = response();
  const missing = await handlers.requireAuthenticatedUser(request(undefined), denied);
  assert.equal(missing, null);
  assert.equal(denied.statusCode, 401);
});


test("concurrent refresh admits one replacement and replay revokes the entire family", async () => {
  const login = await call("POST", "/api/auth/login", { username: "admin", password: "correct-horse" });
  const attempts = await Promise.all([0, 1].map(() => call("POST", "/api/auth/refresh", { refresh_token: login.body.refresh_token })));
  assert.deepEqual(attempts.map(item => item.statusCode).sort(), [200, 401]);
  const winner = attempts.find(item => item.statusCode === 200);
  assert.equal((await call("POST", "/api/auth/refresh", { refresh_token: winner.body.refresh_token })).statusCode, 401);
});
