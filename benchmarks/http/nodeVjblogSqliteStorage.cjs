const { DatabaseSync } = require("node:sqlite");
const { getStoragePolicy, resolveStorageProfile, formatStorageDiagnostic } = require("./sqliteStoragePolicy.cjs");

function scalar(db, sql) {
  const row = db.prepare(sql).get();
  const values = row && Object.values(row);
  if (!values || values.length !== 1) throw new Error("SQLite setup must return one value");
  return values[0];
}

function openConfiguredDatabase(filename, requestedProfile = "rollback-full") {
  const profile = resolveStorageProfile(requestedProfile);
  const policy = getStoragePolicy(profile);
  const ephemeral = filename === ":memory:";
  if (ephemeral && !policy.allowsMemory) throw new Error("WAL requires a file database");
  const db = new DatabaseSync(filename, { timeout: 5000 });
  try {
    const journal = scalar(db, ephemeral ? "PRAGMA journal_mode" :
      `PRAGMA journal_mode=${policy.journal}`);
    if (journal !== (ephemeral ? "memory" : policy.journal)) {
      throw new Error("SQLite refused the selected journal mode");
    }
    db.exec("PRAGMA synchronous=FULL");
    db.exec(`PRAGMA wal_autocheckpoint=${policy.autocheckpoint}`);
    if (!ephemeral && scalar(db, "PRAGMA locking_mode=NORMAL") !== "normal") {
      throw new Error("SQLite refused normal file locking");
    }
    const storage = Object.freeze({ profile, journal, synchronous: scalar(db, "PRAGMA synchronous"),
      autocheckpoint: scalar(db, "PRAGMA wal_autocheckpoint"),
      busyTimeout: scalar(db, "PRAGMA busy_timeout"), ephemeral });
    if (storage.synchronous !== 2 || storage.autocheckpoint !== policy.autocheckpoint || storage.busyTimeout !== 5000) {
      throw new Error("SQLite effective storage configuration mismatch");
    }
    console.error(formatStorageDiagnostic(storage));
    return { db, storage };
  } catch (error) {
    try { db.close(); } catch (closeError) { throw new AggregateError([error, closeError], "SQLite setup and cleanup failed"); }
    throw error;
  }
}

function closeConfiguredDatabase(db, storage) {
  const errors = [];
  let checkpoint = null;
  // A closing connection cannot publish an unfinished transaction or checkpoint
  // while its own write transaction still holds the pager lock.
  let transactionRetired = false;
  try {
    if (db.isTransaction) db.exec("ROLLBACK");
    transactionRetired = !db.isTransaction;
    if (!transactionRetired) throw new Error("SQLite transaction remained active during close");
  } catch (error) { errors.push(error); }
  if (transactionRetired && getStoragePolicy(storage.profile).checkpointOnClose) {
    try { checkpoint = db.prepare("PRAGMA wal_checkpoint(PASSIVE)").get(); }
    catch (error) { errors.push(error); }
  }
  try { db.close(); } catch (error) { errors.push(error); }
  if (errors.length) throw new AggregateError(errors, "SQLite checkpoint/native close failed");
  return { checkpoint };
}

module.exports = { resolveStorageProfile, openConfiguredDatabase, closeConfiguredDatabase };
