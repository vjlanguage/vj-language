// Only trusted application SQL descriptors enter this owner; user values are bound.
function runTransactionBatch(db, steps) {
  if (db.isTransaction) throw new Error("Nested transaction batches are not supported");
  if (!Array.isArray(steps) || steps.length === 0) throw new Error("Transaction steps are required");
  const results = [];
  db.exec("BEGIN");
  try {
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
      const statement = db.prepare(step.sql);
      results.push(step.kind === "queryOne" ? statement.get(...params) : statement.run(...params));
    }
    db.exec("COMMIT");
    return results;
  } catch (error) {
    try { if (db.isTransaction) db.exec("ROLLBACK"); }
    catch (rollbackError) {
      try { db.close(); } catch (closeError) {
        throw new AggregateError([error, rollbackError, closeError], "Transaction rollback and connection retirement failed");
      }
      throw new AggregateError([error, rollbackError], "Transaction rollback failed; connection retired");
    }
    throw error;
  }
}

module.exports = { runTransactionBatch };
