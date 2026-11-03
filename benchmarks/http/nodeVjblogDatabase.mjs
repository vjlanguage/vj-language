import sqlite3 from "@appthreat/sqlite3";
import policyOwner from "./sqliteStoragePolicy.cjs";

function abortError(reason) {
  return new DOMException(reason instanceof Error ? reason.message : "Database operation canceled", "AbortError");
}
function call(db, method, sql, params = []) {
  return new Promise((resolve, reject) => {
    if (method === "exec") {
      db.exec(sql, error => error ? reject(error) : resolve());
    } else {
      db[method](sql, params, function (error, value) {
        if (error) reject(error);
        else resolve(method === "run" ? { changes: this.changes, lastInsertRowid: this.lastID } : value);
      });
    }
  });
}
async function readOnlyCall(db, method, sql, params, signal) {
  const statement = await new Promise((resolve, reject) => {
    const prepared = db.prepare(sql, error => error ? reject(error) : resolve(prepared));
  });
  let result, failure;
  try {
    if (signal.aborted) throw abortError(signal.reason);
    if (!statement.readonly) throw Object.assign(new Error("Read operation requires a read-only statement"), { code: "SQLITE_READONLY", errno: 8 });
    result = await new Promise((resolve, reject) => {
      statement[method](params, (error, value) => error ? reject(error) : resolve(value));
    });
    if (signal.aborted) throw abortError(signal.reason);
  } catch (error) { failure = error; }
  try { await new Promise((resolve, reject) => statement.finalize(error => error ? reject(error) : resolve())); }
  catch (error) { throw failure ? new AggregateError([failure, error], "SQLite read and finalize failed") : error; }
  if (failure) throw failure;
  return result;
}
function nativeClose(db) {
  return new Promise((resolve, reject) => db.close(error => error ? reject(error) : resolve()));
}
async function open(filename, profile, readOnly) {
  const db = await new Promise((resolve, reject) => {
    const handle = new sqlite3.Database(filename, error => error ? reject(error) : resolve(handle));
  });
  try {
    db.configure("integerMode", "mixed");
    const policy = policyOwner.getStoragePolicy(profile);
    if (filename === ":memory:") throw new Error("Blog database requires a shared file database");
    const scalar = async sql => Object.values(await call(db, "get", sql))[0];
    const journal = await scalar(`PRAGMA journal_mode=${policy.journal}`);
    // Keep the equivalent Node workload on the same cancellable 5 s busy
    // budget as the VJ component runtime. A 100 ms control silently turns
    // ordinary concurrent write contention into a different failure/latency
    // contract rather than measuring the same application.
    await call(db, "exec", `PRAGMA synchronous=FULL; PRAGMA busy_timeout=5000; PRAGMA locking_mode=NORMAL; PRAGMA wal_autocheckpoint=${policy.autocheckpoint}`);
    const storage = { profile, journal, synchronous: await scalar("PRAGMA synchronous"),
      busyTimeout: await scalar("PRAGMA busy_timeout"), autocheckpoint: await scalar("PRAGMA wal_autocheckpoint"),
      locking: await scalar("PRAGMA locking_mode"), ephemeral: false };
    if (journal !== policy.journal || storage.synchronous !== 2 || storage.busyTimeout !== 5000 ||
        storage.autocheckpoint !== policy.autocheckpoint || storage.locking !== "normal") {
      throw new Error("SQLite effective storage configuration mismatch");
    }
    if (readOnly) await call(db, "exec", "PRAGMA query_only=ON");
    console.error(policyOwner.formatStorageDiagnostic(storage));
    return { db, storage, busy: false, readOnly };
  } catch (error) {
    try { await nativeClose(db); } catch (closeError) {
      throw new AggregateError([error, closeError], "SQLite initialization and close failed");
    }
    throw error;
  }
}

// One lease per native handle; a cancellation never targets a shared connection.
export class VjblogDatabase {
  constructor(filename, { connections = 2, queueCapacity = 4096, storageProfile = "rollback-full" } = {}) {
    if (!Number.isInteger(connections) || connections < 1) throw new RangeError("connections must be positive");
    if (!Number.isInteger(queueCapacity) || queueCapacity < 1) throw new RangeError("queueCapacity must be positive");
    this.filename = filename; this.profile = policyOwner.resolveStorageProfile(storageProfile);
    this.exclusiveWriter = policyOwner.getStoragePolicy(this.profile).journal !== "wal";
    this.connections = connections; this.queueCapacity = queueCapacity;
    this.slots = []; this.queue = []; this.active = new Set(); this.idleWaiters = [];
    this.startPromise = null; this.closePromise = null; this.closing = false; this.failure = null;
    this.nextLeaseId = 0n; this.failureDiagnostics = new Set();
  }
  ready() {
    if (this.closing) return Promise.reject(new Error("Database is closed"));
    return this.startPromise ??= this.#start();
  }
  async #start() {
    try {
      for (let i = 0; i < this.connections; ++i) this.slots.push(await open(this.filename, this.profile, false));
      this.initialized = true; this.#dispatch();
      return this.slots.map(slot => slot.storage);
    } catch (error) {
      this.failure = error;
      for (const job of [...this.queue]) this.#rejectQueued(job, error);
      const cleanup = await Promise.allSettled(this.slots.map(slot => nativeClose(slot.db)));
      this.slots = [];
      const errors = cleanup.filter(item => item.status === "rejected").map(item => item.reason);
      if (errors.length) this.failure = new AggregateError([error, ...errors], "Database startup cleanup failed");
      throw this.failure;
    }
  }
  readAll(sql, params = [], options) { return this.#submit(false, lease => lease.all(sql, params), options); }
  readOne(sql, params = [], options) { return this.#submit(false, lease => lease.get(sql, params), options); }
  write(sql, params = [], options) { return this.#submit(true, lease => lease.run(sql, params), options); }
  withTransaction(callback, options) {
    return this.#submit(true, async lease => {
      try {
        await lease.exec("BEGIN IMMEDIATE");
        const value = await callback(lease);
        lease.check();
        await lease.exec("COMMIT");
        return value;
      } catch (error) {
        // An interrupt may already have rolled the transaction back. An explicit
        // rollback is still required when SQLite left it active.
        try { await lease.rollback(); }
        catch (rollbackError) {
          this.failure = new AggregateError([error, rollbackError], "Transaction rollback failed; database poisoned");
          for (const job of [...this.queue]) this.#rejectQueued(job, this.failure);
          throw this.failure;
        }
        throw error;
      }
    }, options);
  }
  transaction(steps, options) {
    return this.withTransaction(async lease => {
      if (!Array.isArray(steps) || steps.length === 0) throw new Error("Transaction steps are required");
      const results = [];
      for (const step of steps) {
        if (!["queryOne", "run"].includes(step.kind) || typeof step.sql !== "string" || !Array.isArray(step.params)) {
          throw new Error("Invalid transaction step");
        }
        const params = step.params.map(value => {
          if (value === null || typeof value !== "object" || ArrayBuffer.isView(value)) return value;
          if (!Number.isInteger(value.step) || value.step < 0 || value.step >= results.length ||
              typeof value.column !== "string" || !Object.hasOwn(results[value.step] ?? {}, value.column)) {
            throw new Error("Invalid transaction result reference");
          }
          return results[value.step][value.column];
        });
        results.push(await (step.kind === "queryOne" ? lease.get(step.sql, params) : lease.run(step.sql, params)));
      }
      return results;
    }, options);
  }
  #submit(writer, callback, { signal } = {}) {
    if (this.closing || this.failure) return Promise.reject(this.failure ?? new Error("Database is closed"));
    if (signal?.aborted) return Promise.reject(abortError(signal.reason));
    if (this.queue.length >= this.queueCapacity) return Promise.reject(new Error("Database queue is full"));
    return new Promise((resolve, reject) => {
      const controller = new AbortController();
      const job = { id: (++this.nextLeaseId).toString(), writer, callback, resolve, reject, controller,
        signal: signal ? AbortSignal.any([signal, controller.signal]) : controller.signal };
      job.abortQueued = () => this.#rejectQueued(job, abortError(job.signal.reason));
      this.queue.push(job); job.signal.addEventListener("abort", job.abortQueued, { once: true });
      this.ready().catch(() => {}); this.#dispatch();
    });
  }
  #rejectQueued(job, error) {
    const index = this.queue.indexOf(job);
    if (index < 0) return;
    this.queue.splice(index, 1); job.signal.removeEventListener("abort", job.abortQueued); job.reject(error);
    this.#dispatch();
    this.#idle();
  }
  #admit(slot, job) {
    job.signal.removeEventListener("abort", job.abortQueued);
    slot.busy = true; this.active.add(job);
    void this.#run(slot, job);
  }
  #dispatch() {
    if (!this.initialized || this.closing || this.failure) return;
    for (const slot of this.slots) {
      if (slot.busy || !this.queue.length) continue;
      const writerActive = [...this.active].some(job => job.writer);
      const next = this.queue[0];
      if (next.writer && (writerActive || (this.exclusiveWriter && this.active.size))) return;
      if (!next.writer && this.exclusiveWriter && writerActive) return;
      this.#admit(slot, this.queue.shift());
    }
  }
  #recordFailure(job, error) {
    const code = typeof error?.code === "string" && /^SQLITE_[A-Z0-9_]{1,64}$/.test(error.code)
      ? error.code : error?.name === "AbortError" ? "ABORT_ERR" : "NON_SQLITE_ERROR";
    const errno = Number.isSafeInteger(error?.errno) ? error.errno : null;
    const operation = job.lastNativeOperation ?? "lease";
    const key = `${code}:${errno}:${operation}:${job.writer}`;
    if (this.failureDiagnostics.has(key) || this.failureDiagnostics.size >= 32) return;
    this.failureDiagnostics.add(key);
    // Preserve native failure identity without retaining SQL,parameters or
    // exception messages. Repeated failures cannot grow diagnostics unboundedly.
    console.error("SQLite operation failure: " + JSON.stringify({ code, errno, lastNativeOperation: operation,
      writer: job.writer, leaseId: job.id }));
  }
  async #run(slot, job) {
    let pending = null, valid = true, interruptTimer;
    const check = () => {
      if (!valid) throw new Error("Transaction lease expired");
      if (job.signal.aborted) throw abortError(job.signal.reason);
      if (pending) {
        this.failure ??= new Error("Outstanding native work at transaction boundary; database poisoned");
        for (const queued of [...this.queue]) this.#rejectQueued(queued, this.failure);
        throw this.failure;
      }
    };
    const interrupt = () => {
      if (pending) slot.db.interrupt();
      // Native async work may still be waiting for a libuv worker when the
      // first interrupt arrives. Keep interrupting only this canceled lease
      // until its native callback acknowledges completion.
      interruptTimer ??= setInterval(() => { if (pending) slot.db.interrupt(); }, 5);
    };
    job.signal.addEventListener("abort", interrupt, { once: true });
    const query = async (method, sql, params = [], cleanup = false) => {
      if (!cleanup) check();
      if (pending) throw new Error("Concurrent transaction queries are not supported");
      job.lastNativeOperation = method;
      pending = !job.writer && (method === "get" || method === "all")
        ? readOnlyCall(slot.db, method, sql, params, job.signal) : call(slot.db, method, sql, params);
      try { return await pending; }
      finally { pending = null; }
    };
    const lease = {
      get: (sql, params) => query("get", sql, params), all: (sql, params) => query("all", sql, params),
      run: (sql, params) => query("run", sql, params), exec: sql => query("exec", sql), check,
      rollback: async () => {
        if (!valid) throw new Error("Transaction lease expired");
        // Do not interrupt cleanup, even when the request was canceled.
        if (pending) {
          interrupt();
          await pending.catch(() => {});
        }
        clearInterval(interruptTimer); interruptTimer = undefined;
        job.signal.removeEventListener("abort", interrupt);
        try { await query("exec", "ROLLBACK", [], true); }
        catch (error) { if (error.code !== "SQLITE_ERROR" || !/no transaction is active/.test(error.message)) throw error; }
      },
    };
    try {
      check(); const result = await job.callback(lease);
      if (pending) throw new Error("Transaction returned with outstanding native work");
      job.resolve(result);
    } catch (error) {
      // Error getters and diagnostic sinks are not trusted. A secondary
      // diagnostic failure must never replace or strand the original rejection.
      try { this.#recordFailure(job, error); } catch { /* Preserve the primary failure. */ }
      job.reject(error);
    } finally {
      valid = false; job.signal.removeEventListener("abort", interrupt); clearInterval(interruptTimer);
      if (pending) {
        this.failure ??= new Error("Transaction escaped with outstanding native work");
        await pending.catch(() => {});
        for (const queued of [...this.queue]) this.#rejectQueued(queued, this.failure);
      }
      slot.busy = false; this.active.delete(job); this.#dispatch(); this.#idle();
    }
  }
  #idle() {
    if (this.active.size || this.queue.length) return;
    for (const resolve of this.idleWaiters.splice(0)) resolve();
  }
  close() {
    if (this.closePromise) return this.closePromise;
    this.closing = true;
    for (const job of [...this.queue]) this.#rejectQueued(job, abortError());
    for (const job of this.active) job.controller.abort();
    return this.closePromise = this.#close();
  }
  async #close() {
    const errors = [];
    if (this.startPromise) await this.startPromise.catch(error => errors.push(error));
    if (this.active.size) await new Promise(resolve => this.idleWaiters.push(resolve));
    for (const slot of this.slots) {
      if (policyOwner.getStoragePolicy(this.profile).checkpointOnClose && !slot.readOnly) {
        try { await call(slot.db, "get", "PRAGMA wal_checkpoint(PASSIVE)"); } catch (error) { errors.push(error); }
      }
      try { await nativeClose(slot.db); slot.closed = true; } catch (error) { errors.push(error); }
    }
    if (this.failure && !errors.includes(this.failure)) errors.push(this.failure);
    if (errors.length) throw new AggregateError(errors, "Database close failed");
  }
}
