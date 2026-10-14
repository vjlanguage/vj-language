// Connection policy is independent of the database fixture's persistent state.
const policies = Object.freeze([
  Object.freeze({ name: "rollback-full", journal: "delete", fixtureJournal: "delete", journalModeScope: "connection", autocheckpoint: 0, allowsMemory: true, checkpointOnClose: false }),
  Object.freeze({ name: "rollback-persist-full", journal: "persist", fixtureJournal: "delete", journalModeScope: "connection", autocheckpoint: 0, allowsMemory: true, checkpointOnClose: false }),
  Object.freeze({ name: "wal-full-local", journal: "wal", fixtureJournal: "wal", journalModeScope: "database", autocheckpoint: 1000, allowsMemory: false, checkpointOnClose: true }),
]);

function getStoragePolicy(identity) {
  const policy = typeof identity === "string" && policies.find(value => value.name === identity);
  if (!policy) throw new RangeError("SQLite profile must be rollback-full, rollback-persist-full or wal-full-local");
  return policy;
}

function resolveStorageProfile(value = "rollback-full") {
  return getStoragePolicy(value === "auto" ? "rollback-full" : value).name;
}

function formatStorageDiagnostic(storage) {
  return `SQLite storage: profile=${storage.profile} journal=${storage.journal} synchronous=${storage.synchronous} autocheckpoint=${storage.autocheckpoint} ephemeral=${Number(storage.ephemeral)}`;
}

module.exports = Object.freeze({ policies, getStoragePolicy, resolveStorageProfile, formatStorageDiagnostic });
