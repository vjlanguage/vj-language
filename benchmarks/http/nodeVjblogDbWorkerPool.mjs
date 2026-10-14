import { Worker } from "node:worker_threads";
import storageOwner from "./nodeVjblogSqliteStorage.cjs";

const workerUrl = new URL("./nodeVjblogDbWorker.cjs", import.meta.url);

export class VjblogDbWorkerPool {
  constructor(databasePath, { size = 8, queueCapacity = 4096, storageProfile = "rollback-full", workerConstructor = Worker } = {}) {
    if (!Number.isInteger(size) || size < 1) throw new RangeError("worker size must be positive");
    if (!Number.isInteger(queueCapacity) || queueCapacity < 1) throw new RangeError("queue capacity must be positive");
    const profile = storageOwner.resolveStorageProfile(storageProfile);
    this.queueCapacity = queueCapacity;
    this.queue = [];
    this.nextId = 1;
    this.closing = false;
    this.closed = false;
    this.closePromise = null;
    this.failure = null;
    this.idleWaiters = [];
    // SQLite rollback-journal writes require one explicit owner. Read jobs may
    // continue on the remaining workers, but transaction batches and revision
    // writes must not race each other and turn transient SQLITE_BUSY into an
    // application 500.
    this.writerBusy = false;
    this.slots = [];
    this.startPromise = null;
    this.startOptions = { databasePath, size, profile, workerConstructor };
  }

  async #start() {
    const { databasePath, size, profile, workerConstructor } = this.startOptions;
    try {
      for (let i = 0; i < size; ++i) {
        const worker = new workerConstructor(workerUrl, { workerData: { databasePath, storageProfile: profile } });
        const slot = { worker, busy: false, pending: null, exited: false, failed: false,
          initialized: false, closeRequested: false, closeAcknowledged: false, storage: null };
        slot.ready = new Promise((resolve, reject) => { slot.readyResolve = resolve; slot.readyReject = reject; });
        // A caller may close before awaiting startup; retain rejection for ready().
        slot.ready.catch(() => {});
        slot.exit = new Promise(resolve => { slot.exitResolve = resolve; });
        this.slots.push(slot);
        worker.on("message", message => {
          if (slot.closeRequested && !slot.busy && !slot.closeAcknowledged &&
              (message?.operation === "closed" || message?.operation === "close-failed")) {
            slot.closeAcknowledged = true; slot.closeOutcome = message;
            if (message.operation === "close-failed") {
              this.failure ??= new Error(message.message, { cause: message.errors });
            }
            return;
          }
          if (message?.operation === "ready" && !slot.initialized && !slot.failed) {
            if (message.storage?.profile !== profile) return this.#failWorker(slot, new Error("worker storage profile mismatch"));
            slot.initialized = true; slot.storage = message.storage;
            slot.readyResolve(message.storage); this.#dispatch(); return;
          }
          this.#complete(slot, message);
        });
        worker.on("error", error => this.#failWorker(slot, error));
        worker.on("exit", code => {
          slot.exited = true; slot.exitCode = code;
          if (!slot.closeRequested || !slot.closeAcknowledged || code !== 0) this.#failWorker(slot, new Error("database worker exited with code " + code));
          if (!slot.initialized) slot.readyReject(new Error("database worker exited before readiness"));
          slot.exitResolve(code); this.#resolveIdle();
        });
      }
      return await Promise.all(this.slots.map(slot => slot.ready));
    } catch (error) {
      this.failure ??= error;
      for (const job of this.queue.splice(0)) job.reject(error);
      for (const slot of this.slots) this.#failWorker(slot, error);
      await Promise.all(this.slots.map(slot => slot.exit));
      throw error;
    }
  }

  ready() {
    if (!this.startPromise) {
      if (this.closing) return Promise.reject(new Error("database worker pool is closed"));
      this.startPromise = this.#start();
    }
    return this.startPromise;
  }

  execute(operation, args = {}) {
    if (this.closing || this.closed || this.failure) return Promise.reject(this.failure ?? new Error("database worker pool is closed"));
    if (this.queue.length >= this.queueCapacity) return Promise.reject(new Error("database worker queue is full"));
    return new Promise((resolve, reject) => {
      this.queue.push({ id: this.nextId++, operation, args, resolve, reject });
      this.ready().catch(() => {}); this.#dispatch();
    });
  }

  close() {
    if (this.closePromise) return this.closePromise;
    this.closing = true;
    this.closePromise = this.#close();
    return this.closePromise;
  }

  async #close() {
    if (this.startPromise) await this.startPromise.catch(error => { this.failure ??= error; });
    if (this.queue.length || this.slots.some(slot => slot.busy)) {
      await new Promise(resolve => this.idleWaiters.push(resolve));
    }
    for (const slot of this.slots) {
      if (slot.exited || slot.failed) continue;
      slot.closeRequested = true;
      try { slot.worker.postMessage({ operation: "close" }); }
      catch (error) { this.#failWorker(slot, error); }
    }
    await Promise.all(this.slots.map(slot => slot.exit));
    this.closed = true;
    if (this.failure) throw this.failure;
  }

  #dispatch() {
    for (const slot of this.slots) {
      if (!this.queue.length) break;
      if (!slot.initialized || slot.busy || slot.exited || slot.failed) continue;
      const writerPending = this.queue.some(job => this.#isWriter(job));
      const index = writerPending
        ? (this.writerBusy
          ? this.queue.findIndex(job => !this.#isWriter(job))
          : this.queue.findIndex(job => this.#isWriter(job)))
        : 0;
      if (index < 0) break;
      const job = this.queue.splice(index, 1)[0];
      if (this.#isWriter(job)) this.writerBusy = true;
      slot.busy = true; slot.pending = job;
      try { slot.worker.postMessage({ id: job.id, operation: job.operation, args: job.args }); }
      catch (error) { this.#failWorker(slot, error); }
    }
  }

  #complete(slot, message) {
    const job = slot.pending;
    if (!job || message?.id !== job.id) { this.#failWorker(slot, new Error("database worker response did not match its request")); return; }
    slot.pending = null; slot.busy = false;
    if (this.#isWriter(job)) this.writerBusy = false;
    if (message.error) job.reject(new Error(message.error)); else job.resolve(message.value);
    this.#dispatch(); this.#resolveIdle();
  }

  #failWorker(slot, error) {
    this.failure ??= error;
    slot.failed = true; slot.readyReject(error);
    if (slot.pending) {
      if (this.#isWriter(slot.pending)) this.writerBusy = false;
      slot.pending.reject(error); slot.pending = null;
    }
    slot.busy = false;
    for (const job of this.queue.splice(0)) job.reject(error);
    if (!slot.exited) slot.worker.terminate().catch(terminationError => { this.failure ??= terminationError; });
    this.#resolveIdle();
  }

  #isWriter(job) {
    return job.operation === "transactionBatch" || job.operation === "queryRun";
  }

  #resolveIdle() {
    if (this.queue.length || this.slots.some(slot => slot.busy)) return;
    for (const resolve of this.idleWaiters.splice(0)) resolve();
  }
}
