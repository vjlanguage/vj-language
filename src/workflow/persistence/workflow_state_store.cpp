// NOLINTBEGIN(performance-no-int-to-ptr): SQLite's SQLITE_TRANSIENT is a
// documented destructor sentinel, not an owned project pointer conversion.
#include "vj/workflow_state_store.hpp"

#include "sqlite3.h"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_artifact.hpp"
#include "vj/workflow_state_store_cli_impl.hpp"

#include <cstdint>
#include <climits>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

struct VjWorkflowStateStore {
    sqlite3* database;
};

struct VjWorkflowStateStoreAuditBinding {
    VjWorkflowStateStore* store;
    std::string instance_id;
    uint64_t generation;
    bool succeeded;
};

namespace {

bool execute(sqlite3* database, const char* sql) {
    return database != nullptr && sqlite3_exec(database, sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool table_has_column(sqlite3* database, const char* table_name, const char* column_name) {
    if (database == nullptr || table_name == nullptr || column_name == nullptr) return false;
    const char* pragma = nullptr;
    if (std::strcmp(table_name, "workflow_standalone_artifacts") == 0) {
        pragma = "PRAGMA table_info(workflow_standalone_artifacts)";
    } else if (std::strcmp(table_name, "workflow_timers") == 0) {
        pragma = "PRAGMA table_info(workflow_timers)";
    } else if (std::strcmp(table_name, "workflow_events") == 0) {
        pragma = "PRAGMA table_info(workflow_events)";
    } else if (std::strcmp(table_name, "workflow_event_subscriptions") == 0) {
        pragma = "PRAGMA table_info(workflow_event_subscriptions)";
    } else {
        return false;
    }
    sqlite3_stmt* statement = nullptr;
    // SQLite does not allow parameters in PRAGMA table_info(), so only fixed
    // table names owned by this function are accepted above.
    if (sqlite3_prepare_v2(database, pragma, -1,
                           &statement, nullptr) != SQLITE_OK) {
        return false;
    }
    bool found = false;
    while (sqlite3_step(statement) == SQLITE_ROW) {
        const unsigned char* name = sqlite3_column_text(statement, 1);
        if (name != nullptr && std::strcmp(reinterpret_cast<const char*>(name), column_name) == 0) {
            found = true;
            break;
        }
    }
    sqlite3_finalize(statement);
    return found;
}

bool initialize_schema(sqlite3* database) {
    const bool schema_ready = execute(database, "PRAGMA journal_mode=WAL") &&
           execute(database, "PRAGMA synchronous=FULL") &&
           execute(database, "PRAGMA foreign_keys=ON") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_instances("
                   "instance_id TEXT PRIMARY KEY, status INTEGER NOT NULL, generation INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_checkpoints("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, suspension_id INTEGER NOT NULL,"
                   "operation_id INTEGER NOT NULL, status INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_runtime_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, abi_version INTEGER NOT NULL, block_id INTEGER NOT NULL,"
                   "next_operation_index INTEGER NOT NULL, iteration_index INTEGER NOT NULL,"
                   "has_iteration INTEGER NOT NULL, suspension_kind INTEGER NOT NULL,"
                   "suspension_id INTEGER NOT NULL, operation_id INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_try_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_parallel_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_for_each_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_map_reduce_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_choice_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_race_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_snapshot_claim_sequence("
                   "claim_token INTEGER PRIMARY KEY AUTOINCREMENT)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_snapshot_claims("
                   "claim_token INTEGER PRIMARY KEY,"
                   "instance_id TEXT NOT NULL, snapshot_kind INTEGER NOT NULL,"
                   "generation INTEGER NOT NULL, lease_expires_unix_ms INTEGER NOT NULL,"
                   "UNIQUE(instance_id, snapshot_kind))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_compensation_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_audit_records("
                   "sequence INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "instance_id TEXT NOT NULL REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, transition INTEGER NOT NULL, operation_id INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_retries("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "operation_id INTEGER NOT NULL, attempt INTEGER NOT NULL,"
                   "max_attempts INTEGER NOT NULL, due_unix_ms INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_retry_snapshots("
                   "instance_id TEXT PRIMARY KEY REFERENCES workflow_instances(instance_id),"
                   "generation INTEGER NOT NULL, payload BLOB NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_standalone_artifacts("
                   "instance_id TEXT PRIMARY KEY,artifact_abi INTEGER NOT NULL,"
                   "profile_version INTEGER NOT NULL,ir_abi INTEGER NOT NULL,"
                   "bytecode_major INTEGER NOT NULL,bytecode_minor INTEGER NOT NULL,"
                   "bytecode_patch INTEGER NOT NULL,source_hash BLOB NOT NULL,"
                   "ir_hash BLOB NOT NULL,"
                   "entry_name TEXT NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_task_results("
                   "result_id INTEGER PRIMARY KEY AUTOINCREMENT,instance_id TEXT NOT NULL,"
                   "operation_id INTEGER NOT NULL,sequence INTEGER NOT NULL,outcome INTEGER NOT NULL,"
                   "claim_token INTEGER,lease_expires_unix_ms INTEGER,completed INTEGER NOT NULL DEFAULT 0,"
                   "UNIQUE(instance_id,operation_id,sequence))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_task_result_claim_sequence("
                   "claim_token INTEGER PRIMARY KEY AUTOINCREMENT)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_idempotency("
                   "scope TEXT NOT NULL, key TEXT NOT NULL, PRIMARY KEY(scope, key))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_idempotency_audit_records("
                   "sequence INTEGER PRIMARY KEY AUTOINCREMENT, scope TEXT NOT NULL,"
                   "key TEXT NOT NULL, transition INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_idempotency_results("
                   "scope TEXT NOT NULL, key TEXT NOT NULL, outcome INTEGER NOT NULL,"
                   "payload BLOB NOT NULL, PRIMARY KEY(scope, key))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_timers("
                   "instance_id TEXT NOT NULL REFERENCES workflow_instances(instance_id),"
                   "timer_id INTEGER NOT NULL, due_unix_ms INTEGER NOT NULL,"
                   "operation_id INTEGER NOT NULL, suspension_id INTEGER NOT NULL DEFAULT 0,"
                   "PRIMARY KEY(instance_id, timer_id))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_timer_claims("
                   "claim_token INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "instance_id TEXT NOT NULL, timer_id INTEGER NOT NULL,"
                   "lease_expires_unix_ms INTEGER NOT NULL,"
                   "UNIQUE(instance_id, timer_id),"
                   "FOREIGN KEY(instance_id, timer_id) REFERENCES workflow_timers(instance_id, timer_id))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_event_subscriptions("
                   "instance_id TEXT NOT NULL REFERENCES workflow_instances(instance_id),"
                   "event_key TEXT NOT NULL, operation_id INTEGER NOT NULL,"
                   "suspension_id INTEGER NOT NULL, generation INTEGER NOT NULL DEFAULT 0,"
                   "PRIMARY KEY(instance_id, event_key))") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_events("
                   "event_id INTEGER PRIMARY KEY, instance_id TEXT NOT NULL REFERENCES workflow_instances(instance_id), event_key TEXT NOT NULL,"
                   "payload BLOB NOT NULL, created_unix_ms INTEGER NOT NULL,"
                   "claim_token INTEGER, lease_expires_unix_ms INTEGER)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_event_delivery_ids("
                   "event_id INTEGER PRIMARY KEY, instance_id TEXT NOT NULL REFERENCES workflow_instances(instance_id),"
                   "event_key TEXT NOT NULL, payload BLOB NOT NULL, created_unix_ms INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_event_claim_sequence("
                   "claim_token INTEGER PRIMARY KEY AUTOINCREMENT)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_control_definitions("
                   "name TEXT PRIMARY KEY, version INTEGER NOT NULL)") &&
           execute(database,
                   "CREATE TABLE IF NOT EXISTS workflow_control_instances("
                   "instance_id TEXT PRIMARY KEY, definition_name TEXT NOT NULL,"
                   "definition_version INTEGER NOT NULL, generation INTEGER NOT NULL,"
                   "state INTEGER NOT NULL, events INTEGER NOT NULL, active_leases INTEGER NOT NULL)");
    if (!schema_ready) return false;
    if (!table_has_column(database, "workflow_standalone_artifacts", "ir_hash") &&
        !execute(database, "ALTER TABLE workflow_standalone_artifacts ADD COLUMN ir_hash BLOB")) {
        return false;
    }
    if (!table_has_column(database, "workflow_timers", "suspension_id") &&
        !execute(database, "ALTER TABLE workflow_timers ADD COLUMN suspension_id INTEGER NOT NULL DEFAULT 0")) {
        return false;
    }
    // Existing databases may contain pre-correlation event rows. Keep those
    // rows readable for migration, but new records and claims require the
    // exact instance_id and therefore cannot fall back to key-only delivery.
    if (!table_has_column(database, "workflow_events", "instance_id") &&
        !execute(database, "ALTER TABLE workflow_events ADD COLUMN instance_id TEXT")) {
        return false;
    }
    if (!table_has_column(database, "workflow_event_subscriptions", "generation") &&
        !execute(database, "ALTER TABLE workflow_event_subscriptions ADD COLUMN generation INTEGER NOT NULL DEFAULT 0")) {
        return false;
    }
    return true;
}

bool bind_text(sqlite3_stmt* statement, int index, const char* value) {
    return value != nullptr && sqlite3_bind_text(statement, index, value, -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

bool valid_runtime_snapshot(const VjWorkflowRuntimeSnapshot& snapshot) {
    return snapshot.abi_version == VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION &&
           snapshot.block_id != VJ_WORKFLOW_INVALID_ID &&
           snapshot.pending_suspension.operation_id != VJ_WORKFLOW_INVALID_ID &&
           snapshot.pending_suspension.suspension_id != 0 &&
           (snapshot.pending_suspension.kind == VJ_WORKFLOW_SUSPENSION_WAIT ||
            snapshot.pending_suspension.kind == VJ_WORKFLOW_SUSPENSION_AWAIT_EVENT);
}

bool append_audit_record(VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
                         VjWorkflowAuditTransition transition, VjWorkflowOperationId operation_id) {
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_audit_records(instance_id,generation,transition,operation_id) VALUES(?,?,?,?)",
        -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_int(statement, 3, static_cast<int>(transition)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    return ok;
}

bool instance_generation(VjWorkflowStateStore* store, const char* instance_id,
                         uint64_t* out_generation) {
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation FROM workflow_instances WHERE instance_id=?", -1,
        &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    sqlite3_finalize(statement);
    return found;
}

bool upsert_instance_row(VjWorkflowStateStore* store, const char* instance_id,
                         VjWorkflowRuntimeStatus status, uint64_t generation) {
    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT INTO workflow_instances(instance_id,status,generation) VALUES(?,?,?) "
                      "ON CONFLICT(instance_id) DO UPDATE SET status=excluded.status,generation=excluded.generation";
    const bool ok = sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
                    bind_text(statement, 1, instance_id) &&
                    sqlite3_bind_int(statement, 2, static_cast<int>(status)) == SQLITE_OK &&
                    sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
                    sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    return ok;
}

bool append_idempotency_audit_record(VjWorkflowStateStore* store, const char* scope,
                                     const char* key,
                                     VjWorkflowIdempotencyAuditTransition transition) {
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_idempotency_audit_records(scope,key,transition) VALUES(?,?,?)",
        -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key) &&
        sqlite3_bind_int(statement, 3, static_cast<int>(transition)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    return ok;
}

const char* snapshot_table(VjWorkflowSnapshotClaimKind kind) {
    if (kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE) return "workflow_choice_snapshots";
    if (kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE) return "workflow_race_snapshots";
    return "workflow_runtime_snapshots";
}

VjWorkflowAuditTransition snapshot_claim_audit(VjWorkflowSnapshotClaimKind kind) {
    if (kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE) return VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_CLAIMED;
    if (kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE) return VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_CLAIMED;
    return VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CLAIMED;
}

VjWorkflowAuditTransition snapshot_complete_audit(VjWorkflowSnapshotClaimKind kind) {
    return kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE
        ? VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED
        : VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED;
}

VjWorkflowAuditTransition snapshot_reschedule_audit(VjWorkflowSnapshotClaimKind kind) {
    return kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE
        ? VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESCHEDULED
        : VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESCHEDULED;
}

VjWorkflowSnapshotClaimResult claim_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowSnapshotClaimKind kind, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, VjWorkflowSnapshotClaim* out_claim) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        (kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE &&
         kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE &&
         kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME) ||
        lease_duration_ms == 0 || now_unix_ms > UINT64_MAX - lease_duration_ms ||
        out_claim == nullptr || !execute(store->database, "BEGIN IMMEDIATE")) {
        return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
    }
    sqlite3_stmt* expired = nullptr;
    const bool expired_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_snapshot_claims WHERE snapshot_kind=? AND lease_expires_unix_ms<=?",
        -1, &expired, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(expired, 1, static_cast<int>(kind)) == SQLITE_OK &&
        sqlite3_bind_int64(expired, 2, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK &&
        sqlite3_step(expired) == SQLITE_DONE;
    sqlite3_finalize(expired);
    if (!expired_ok) {
        execute(store->database, "ROLLBACK");
        return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
    }
    if (kind == VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME) {
        sqlite3_stmt* timer_claim = nullptr;
        const bool timer_claim_prepared = sqlite3_prepare_v2(
            store->database,
            "SELECT 1 FROM workflow_timer_claims "
            "WHERE instance_id=? AND lease_expires_unix_ms>? LIMIT 1",
            -1, &timer_claim, nullptr) == SQLITE_OK && bind_text(timer_claim, 1, instance_id);
        const bool timer_claim_bound = timer_claim_prepared &&
            sqlite3_bind_int64(timer_claim, 2, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK;
        const bool timer_claim_found = timer_claim_bound &&
            sqlite3_step(timer_claim) == SQLITE_ROW;
        sqlite3_finalize(timer_claim);
        if (!timer_claim_bound) {
            execute(store->database, "ROLLBACK");
            return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
        }
        if (timer_claim_found) {
            execute(store->database, "ROLLBACK");
            return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
        }
    }
    const std::string query =
        std::string("SELECT s.generation,c.claim_token FROM ") + snapshot_table(kind) +
        " s LEFT JOIN workflow_snapshot_claims c ON c.instance_id=s.instance_id "
        "AND c.snapshot_kind=? WHERE s.instance_id=?";
    sqlite3_stmt* select = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database, query.c_str(), -1, &select, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(select, 1, static_cast<int>(kind)) == SQLITE_OK && bind_text(select, 2, instance_id);
    const int select_result = prepared ? sqlite3_step(select) : SQLITE_ERROR;
    const bool found = select_result == SQLITE_ROW;
    const uint64_t generation = found ? static_cast<uint64_t>(sqlite3_column_int64(select, 0)) : 0;
    const bool already_claimed = found && sqlite3_column_type(select, 1) != SQLITE_NULL;
    sqlite3_finalize(select);
    if (select_result != SQLITE_ROW && select_result != SQLITE_DONE) {
        execute(store->database, "ROLLBACK");
        return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
    }
    if (!found || already_claimed) {
        execute(store->database, "ROLLBACK");
        return !found ? VJ_WORKFLOW_SNAPSHOT_CLAIM_NO_SNAPSHOT
                      : VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
    }
    sqlite3_stmt* sequence = nullptr;
    const bool sequence_ok = sqlite3_prepare_v2(
        store->database, "INSERT INTO workflow_snapshot_claim_sequence DEFAULT VALUES",
        -1, &sequence, nullptr) == SQLITE_OK && sqlite3_step(sequence) == SQLITE_DONE;
    const uint64_t claim_token = sequence_ok
        ? static_cast<uint64_t>(sqlite3_last_insert_rowid(store->database)) : 0;
    sqlite3_finalize(sequence);
    sqlite3_stmt* insert = nullptr;
    const bool inserted = sequence_ok && claim_token != 0 && sqlite3_prepare_v2(
        store->database,
        "INSERT INTO workflow_snapshot_claims(claim_token,instance_id,snapshot_kind,generation,lease_expires_unix_ms) VALUES(?,?,?,?,?)",
        -1, &insert, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(insert, 1, static_cast<sqlite3_int64>(claim_token)) == SQLITE_OK &&
        bind_text(insert, 2, instance_id) &&
        sqlite3_bind_int(insert, 3, static_cast<int>(kind)) == SQLITE_OK &&
        sqlite3_bind_int64(insert, 4, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_int64(insert, 5, static_cast<sqlite3_int64>(now_unix_ms + lease_duration_ms)) == SQLITE_OK &&
        sqlite3_step(insert) == SQLITE_DONE;
    sqlite3_finalize(insert);
    const bool audit_ok = inserted && append_audit_record(
        store, instance_id, generation, snapshot_claim_audit(kind), VJ_WORKFLOW_INVALID_ID);
    if (!audit_ok || !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return VJ_WORKFLOW_SNAPSHOT_CLAIM_RETRYABLE_FAILURE;
    }
    *out_claim = VjWorkflowSnapshotClaim{claim_token, generation, kind};
    return VJ_WORKFLOW_SNAPSHOT_CLAIMED;
}

bool complete_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || claim == nullptr ||
        claim->claim_token == 0 || next_generation <= claim->generation ||
        (claim->kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE &&
         claim->kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE) ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* claim_delete = nullptr;
    const bool claim_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_snapshot_claims WHERE claim_token=? AND instance_id=? AND snapshot_kind=? AND generation=?",
        -1, &claim_delete, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 1, static_cast<sqlite3_int64>(claim->claim_token)) == SQLITE_OK &&
        bind_text(claim_delete, 2, instance_id) &&
        sqlite3_bind_int(claim_delete, 3, static_cast<int>(claim->kind)) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(claim_delete) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim_delete);
    const std::string table = snapshot_table(claim->kind);
    sqlite3_stmt* snapshot_delete = nullptr;
    const std::string delete_sql = "DELETE FROM " + table + " WHERE instance_id=? AND generation=?";
    const bool snapshot_ok = claim_ok && sqlite3_prepare_v2(
        store->database, delete_sql.c_str(), -1, &snapshot_delete, nullptr) == SQLITE_OK &&
        bind_text(snapshot_delete, 1, instance_id) &&
        sqlite3_bind_int64(snapshot_delete, 2, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(snapshot_delete) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot_delete);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation, snapshot_complete_audit(claim->kind),
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool reschedule_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation,
    const uint8_t* payload, size_t payload_size) {
    if (store == nullptr || instance_id == nullptr || claim == nullptr ||
        claim->claim_token == 0 || payload == nullptr || payload_size == 0 ||
        next_generation <= claim->generation ||
        (claim->kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE &&
         claim->kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE) ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* claim_delete = nullptr;
    const bool claim_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_snapshot_claims WHERE claim_token=? AND instance_id=? AND snapshot_kind=? AND generation=?",
        -1, &claim_delete, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 1, static_cast<sqlite3_int64>(claim->claim_token)) == SQLITE_OK &&
        bind_text(claim_delete, 2, instance_id) &&
        sqlite3_bind_int(claim_delete, 3, static_cast<int>(claim->kind)) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(claim_delete) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim_delete);
    const std::string table = snapshot_table(claim->kind);
    const std::string update_sql = "UPDATE " + table +
        " SET generation=?,payload=? WHERE instance_id=? AND generation=?";
    sqlite3_stmt* snapshot_update = nullptr;
    const bool snapshot_ok = claim_ok && sqlite3_prepare_v2(
        store->database, update_sql.c_str(), -1, &snapshot_update, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(snapshot_update, 1, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        sqlite3_bind_blob(snapshot_update, 2, payload, static_cast<int>(payload_size), SQLITE_TRANSIENT) == SQLITE_OK &&
        bind_text(snapshot_update, 3, instance_id) &&
        sqlite3_bind_int64(snapshot_update, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(snapshot_update) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot_update);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(VJ_WORKFLOW_RUNTIME_SUSPENDED)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation, snapshot_reschedule_audit(claim->kind),
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

} // namespace

VjWorkflowStateStore* vj_workflow_state_store_open(const char* path) {
    if (path == nullptr || path[0] == '\0') {
        return nullptr;
    }
    sqlite3* database = nullptr;
    if (sqlite3_open_v2(path, &database, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK ||
        !initialize_schema(database)) {
        sqlite3_close(database);
        return nullptr;
    }
    sqlite3_busy_timeout(database, 5000);
    auto* store = new (std::nothrow) VjWorkflowStateStore{database};
    if (store == nullptr) {
        sqlite3_close(database);
    }
    return store;
}

bool vj_workflow_state_store_bind_artifact(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowArtifactIdentity* identity, const char* entry_name) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        identity == nullptr || entry_name == nullptr || entry_name[0] == '\0' ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* select = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT artifact_abi,profile_version,ir_abi,bytecode_major,bytecode_minor,"
        "bytecode_patch,source_hash,ir_hash,entry_name FROM workflow_standalone_artifacts WHERE instance_id=?",
        -1, &select, nullptr) == SQLITE_OK && bind_text(select, 1, instance_id);
    const bool found = prepared && sqlite3_step(select) == SQLITE_ROW;
    bool ok = false;
    if (found) {
        const void* hash = sqlite3_column_blob(select, 6);
        const int hash_size = sqlite3_column_bytes(select, 6);
        const void* ir_hash = sqlite3_column_blob(select, 7);
        const int ir_hash_size = sqlite3_column_bytes(select, 7);
        const char* stored_entry = reinterpret_cast<const char*>(sqlite3_column_text(select, 8));
        ok = sqlite3_column_int(select, 0) == static_cast<int>(identity->artifact_abi_version) &&
             sqlite3_column_int(select, 1) == static_cast<int>(identity->workflow_profile_version) &&
             sqlite3_column_int(select, 2) == static_cast<int>(identity->workflow_ir_abi_version) &&
             sqlite3_column_int(select, 3) == static_cast<int>(identity->bytecode_version_major) &&
             sqlite3_column_int(select, 4) == static_cast<int>(identity->bytecode_version_minor) &&
             sqlite3_column_int(select, 5) == static_cast<int>(identity->bytecode_version_patch) &&
             hash != nullptr && hash_size == VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE &&
             std::memcmp(hash, identity->source_hash, VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE) == 0 &&
             ir_hash != nullptr && ir_hash_size == VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE &&
             std::memcmp(ir_hash, identity->ir_hash, VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE) == 0 &&
             stored_entry != nullptr && std::strcmp(stored_entry, entry_name) == 0;
    }
    sqlite3_finalize(select);
    if (!found && prepared) {
        sqlite3_stmt* insert = nullptr;
        ok = sqlite3_prepare_v2(store->database,
            "INSERT INTO workflow_standalone_artifacts(instance_id,artifact_abi,profile_version,ir_abi,"
            "bytecode_major,bytecode_minor,bytecode_patch,source_hash,ir_hash,entry_name) VALUES(?,?,?,?,?,?,?,?,?,?)",
            -1, &insert, nullptr) == SQLITE_OK && bind_text(insert, 1, instance_id) &&
            sqlite3_bind_int(insert, 2, static_cast<int>(identity->artifact_abi_version)) == SQLITE_OK &&
            sqlite3_bind_int(insert, 3, static_cast<int>(identity->workflow_profile_version)) == SQLITE_OK &&
            sqlite3_bind_int(insert, 4, static_cast<int>(identity->workflow_ir_abi_version)) == SQLITE_OK &&
            sqlite3_bind_int(insert, 5, static_cast<int>(identity->bytecode_version_major)) == SQLITE_OK &&
            sqlite3_bind_int(insert, 6, static_cast<int>(identity->bytecode_version_minor)) == SQLITE_OK &&
            sqlite3_bind_int(insert, 7, static_cast<int>(identity->bytecode_version_patch)) == SQLITE_OK &&
            sqlite3_bind_blob(insert, 8, identity->source_hash, VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE,
                              SQLITE_TRANSIENT) == SQLITE_OK &&
            sqlite3_bind_blob(insert, 9, identity->ir_hash, VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE,
                              SQLITE_TRANSIENT) == SQLITE_OK && bind_text(insert, 10, entry_name) &&
            sqlite3_step(insert) == SQLITE_DONE;
        sqlite3_finalize(insert);
    }
    return execute(store->database, ok ? "COMMIT" : "ROLLBACK") && ok;
}

bool vj_workflow_state_store_record_task_result(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowOperationId operation_id, uint64_t sequence,
    VjWorkflowTaskResultOutcome outcome) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        operation_id == VJ_WORKFLOW_INVALID_ID || sequence == 0 ||
        (outcome != VJ_WORKFLOW_TASK_RESULT_SUCCEEDED &&
         outcome != VJ_WORKFLOW_TASK_RESULT_FAILED)) return false;
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_task_results(instance_id,operation_id,sequence,outcome) VALUES(?,?,?,?)",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(sequence)) == SQLITE_OK &&
        sqlite3_bind_int(statement, 4, static_cast<int>(outcome)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    return ok;
}

bool vj_workflow_state_store_claim_task_result(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowOperationId operation_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, VjWorkflowTaskResultClaim* out_claim) {
    if (store == nullptr || instance_id == nullptr || operation_id == VJ_WORKFLOW_INVALID_ID ||
        lease_duration_ms == 0 || now_unix_ms > UINT64_MAX - lease_duration_ms ||
        out_claim == nullptr || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* select = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT result_id,sequence,outcome FROM workflow_task_results WHERE instance_id=? AND "
        "operation_id=? AND completed=0 AND (claim_token IS NULL OR lease_expires_unix_ms<=?) "
        "ORDER BY sequence LIMIT 1", -1, &select, nullptr) == SQLITE_OK &&
        bind_text(select, 1, instance_id) &&
        sqlite3_bind_int64(select, 2, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(select, 3, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK;
    const bool found = prepared && sqlite3_step(select) == SQLITE_ROW;
    const uint64_t result_id = found ? static_cast<uint64_t>(sqlite3_column_int64(select, 0)) : 0;
    const uint64_t sequence = found ? static_cast<uint64_t>(sqlite3_column_int64(select, 1)) : 0;
    const auto outcome = found ? static_cast<VjWorkflowTaskResultOutcome>(sqlite3_column_int(select, 2))
                               : VJ_WORKFLOW_TASK_RESULT_FAILED;
    sqlite3_finalize(select);
    sqlite3_stmt* token_statement = nullptr;
    const bool token_ok = found && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_task_result_claim_sequence DEFAULT VALUES", -1,
        &token_statement, nullptr) == SQLITE_OK && sqlite3_step(token_statement) == SQLITE_DONE;
    sqlite3_finalize(token_statement);
    const uint64_t claim_token = token_ok ? static_cast<uint64_t>(sqlite3_last_insert_rowid(store->database)) : 0;
    sqlite3_stmt* update = nullptr;
    const bool claimed = token_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_task_results SET claim_token=?,lease_expires_unix_ms=? WHERE result_id=? "
        "AND completed=0 AND (claim_token IS NULL OR lease_expires_unix_ms<=?)",
        -1, &update, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(update, 1, static_cast<sqlite3_int64>(claim_token)) == SQLITE_OK &&
        sqlite3_bind_int64(update, 2, static_cast<sqlite3_int64>(now_unix_ms + lease_duration_ms)) == SQLITE_OK &&
        sqlite3_bind_int64(update, 3, static_cast<sqlite3_int64>(result_id)) == SQLITE_OK &&
        sqlite3_bind_int64(update, 4, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK &&
        sqlite3_step(update) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(update);
    const bool committed = execute(store->database, claimed ? "COMMIT" : "ROLLBACK") && claimed;
    if (committed) *out_claim = VjWorkflowTaskResultClaim{result_id, claim_token, operation_id, sequence, outcome};
    return committed;
}

bool vj_workflow_state_store_complete_task_result_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowTaskResultClaim* claim) {
    if (store == nullptr || instance_id == nullptr || claim == nullptr ||
        claim->result_id == 0 || claim->claim_token == 0) return false;
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(store->database,
        "UPDATE workflow_task_results SET completed=1 WHERE result_id=? AND instance_id=? "
        "AND operation_id=? AND sequence=? AND claim_token=? AND completed=0",
        -1, &statement, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(claim->result_id)) == SQLITE_OK &&
        bind_text(statement, 2, instance_id) &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(claim->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(claim->sequence)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(claim->claim_token)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(statement);
    return ok;
}

void vj_workflow_state_store_close(VjWorkflowStateStore* store) {
    if (store == nullptr) return;
    sqlite3_close(store->database);
    delete store;
}

namespace vj::workflow {
namespace {

bool cli_bind_text(sqlite3_stmt* statement, int index, const char* value) {
    return value != nullptr && sqlite3_bind_text(statement, index, value, -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

bool cli_set_error(std::string* error, const char* message) {
    if (error != nullptr) *error = message != nullptr ? message : "workflow command failed";
    return false;
}

bool cli_scalar_count(sqlite3* database, const char* sql, uint64_t now_unix_ms, uint64_t* value) {
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        (sqlite3_bind_parameter_count(statement) == 0 ||
         sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found && value != nullptr) *value = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    sqlite3_finalize(statement);
    return found;
}

bool cli_command_count(int argc, const char* const* argv, const char* command) {
    return argc >= 1 && argv != nullptr && argv[0] != nullptr && std::strcmp(argv[0], command) == 0;
}

} // namespace

bool execute_state_store_cli(const char* database_path, uint64_t now_unix_ms,
                             int argc, const char* const* argv,
                             std::string* output, std::string* error) {
    if (output == nullptr || database_path == nullptr || database_path[0] == '\0' ||
        argc < 1 || argv == nullptr || argv[0] == nullptr) {
        return cli_set_error(error, "usage: vj workflow <database> <now-unix-ms> <command>");
    }
    VjWorkflowStateStore* store = vj_workflow_state_store_open(database_path);
    if (store == nullptr) return cli_set_error(error, "failed to open workflow state store");
    bool ok = false;
    if (cli_command_count(argc, argv, "health") && argc == 1) {
        uint64_t executor_tasks = 0;
        uint64_t lease_tasks = 0;
        uint64_t timers = 0;
        ok = cli_scalar_count(store->database,
                              "SELECT COUNT(*) FROM workflow_task_results WHERE completed=0",
                              now_unix_ms, &executor_tasks) &&
             cli_scalar_count(store->database,
                              "SELECT COUNT(*) FROM workflow_task_results WHERE claim_token IS NOT NULL AND lease_expires_unix_ms>?",
                              now_unix_ms, &lease_tasks) &&
             cli_scalar_count(store->database,
                              "SELECT COUNT(*) FROM workflow_timers WHERE due_unix_ms<=?",
                              now_unix_ms, &timers);
        if (ok) *output = "healthy executorTasks=" + std::to_string(executor_tasks) +
            " leaseTasks=" + std::to_string(lease_tasks) + " timers=" + std::to_string(timers);
    } else if (cli_command_count(argc, argv, "publish") && argc == 3) {
        sqlite3_stmt* statement = nullptr;
        ok = execute(store->database, "BEGIN IMMEDIATE") &&
             sqlite3_prepare_v2(store->database,
                "INSERT INTO workflow_control_definitions(name,version) VALUES(?,?) "
                "ON CONFLICT(name) DO UPDATE SET version=excluded.version",
                -1, &statement, nullptr) == SQLITE_OK && cli_bind_text(statement, 1, argv[1]);
        unsigned long long version = 0;
        ok = ok && std::sscanf(argv[2], "%llu", &version) == 1 && version > 0 &&
             sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(version)) == SQLITE_OK &&
             sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_finalize(statement);
        ok = execute(store->database, ok ? "COMMIT" : "ROLLBACK") && ok;
        if (ok) *output = "published";
    } else if (cli_command_count(argc, argv, "start") && argc == 4) {
        unsigned long long version = 0;
        ok = std::sscanf(argv[3], "%llu", &version) == 1 && version > 0 &&
             execute(store->database, "BEGIN IMMEDIATE");
        sqlite3_stmt* statement = nullptr;
        ok = ok && sqlite3_prepare_v2(store->database,
            "INSERT INTO workflow_control_instances(instance_id,definition_name,definition_version,generation,state,events,active_leases) "
            "SELECT ?,name,version,1,?,?,0 FROM workflow_control_definitions WHERE name=? AND version=? "
            "ON CONFLICT(instance_id) DO UPDATE SET definition_name=excluded.definition_name,"
            "definition_version=excluded.definition_version,generation=excluded.generation,state=excluded.state,"
            "events=excluded.events,active_leases=excluded.active_leases",
            -1, &statement, nullptr) == SQLITE_OK && cli_bind_text(statement, 1, argv[1]) &&
            sqlite3_bind_int(statement, 2, static_cast<int>(VJ_WORKFLOW_RUNTIME_RUNNING)) == SQLITE_OK &&
            sqlite3_bind_int(statement, 3, 1) == SQLITE_OK && cli_bind_text(statement, 4, argv[2]) &&
            sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(version)) == SQLITE_OK &&
            sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
        sqlite3_finalize(statement);
        sqlite3_stmt* canonical = nullptr;
        ok = ok && sqlite3_prepare_v2(store->database,
            "INSERT INTO workflow_instances(instance_id,status,generation) VALUES(?,?,?) "
            "ON CONFLICT(instance_id) DO UPDATE SET status=excluded.status,generation=excluded.generation",
            -1, &canonical, nullptr) == SQLITE_OK && cli_bind_text(canonical, 1, argv[1]) &&
            sqlite3_bind_int(canonical, 2, static_cast<int>(VJ_WORKFLOW_RUNTIME_RUNNING)) == SQLITE_OK &&
            sqlite3_bind_int(canonical, 3, 1) == SQLITE_OK && sqlite3_step(canonical) == SQLITE_DONE;
        sqlite3_finalize(canonical);
        ok = execute(store->database, ok ? "COMMIT" : "ROLLBACK") && ok;
        if (ok) *output = "started";
    } else if (cli_command_count(argc, argv, "observe") && argc == 2) {
        sqlite3_stmt* statement = nullptr;
        ok = sqlite3_prepare_v2(store->database,
            "SELECT definition_version,generation,state,events,active_leases FROM workflow_control_instances WHERE instance_id=?",
            -1, &statement, nullptr) == SQLITE_OK && cli_bind_text(statement, 1, argv[1]) &&
            sqlite3_step(statement) == SQLITE_ROW;
        if (ok) {
            *output = "definitionVersion=" + std::to_string(sqlite3_column_int(statement, 0)) +
                " generation=" + std::to_string(sqlite3_column_int64(statement, 1)) +
                " state=" + std::to_string(sqlite3_column_int(statement, 2)) +
                " events=" + std::to_string(sqlite3_column_int(statement, 3)) +
                " activeLeases=" + std::to_string(sqlite3_column_int(statement, 4));
        }
        sqlite3_finalize(statement);
    } else if (cli_command_count(argc, argv, "cancel") && argc == 2) {
        sqlite3_stmt* statement = nullptr;
        ok = execute(store->database, "BEGIN IMMEDIATE") &&
             sqlite3_prepare_v2(store->database,
                "UPDATE workflow_control_instances SET generation=generation+1,state=?,events=events+1,active_leases=0 WHERE instance_id=?",
                -1, &statement, nullptr) == SQLITE_OK &&
             sqlite3_bind_int(statement, 1, static_cast<int>(VJ_WORKFLOW_RUNTIME_CANCELLED)) == SQLITE_OK &&
             cli_bind_text(statement, 2, argv[1]) && sqlite3_step(statement) == SQLITE_DONE &&
             sqlite3_changes(store->database) == 1;
        sqlite3_finalize(statement);
        sqlite3_stmt* canonical = nullptr;
        ok = ok && sqlite3_prepare_v2(store->database,
            "UPDATE workflow_instances SET status=?,generation=generation+1 WHERE instance_id=?",
            -1, &canonical, nullptr) == SQLITE_OK &&
            sqlite3_bind_int(canonical, 1, static_cast<int>(VJ_WORKFLOW_RUNTIME_CANCELLED)) == SQLITE_OK &&
            cli_bind_text(canonical, 2, argv[1]) && sqlite3_step(canonical) == SQLITE_DONE &&
            sqlite3_changes(store->database) == 1;
        sqlite3_finalize(canonical);
        ok = execute(store->database, ok ? "COMMIT" : "ROLLBACK") && ok;
        if (ok) *output = "cancelled";
    } else {
        cli_set_error(error, "usage: health | publish <name> <version> | start <instance> <name> <version> | observe <instance> | cancel <instance>");
    }
    vj_workflow_state_store_close(store);
    return ok ? true : (error != nullptr && !error->empty() ? false : cli_set_error(error, "workflow command failed"));
}

} // namespace vj::workflow

bool vj_workflow_state_store_upsert_instance(
    VjWorkflowStateStore* store, const char* instance_id, VjWorkflowRuntimeStatus status,
    uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    const bool row_ok = upsert_instance_row(store, instance_id, status, generation);
    const bool audit_ok = row_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_INSTANCE_UPSERTED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_checkpoint(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableCheckpoint* checkpoint) {
    if (store == nullptr || instance_id == nullptr || checkpoint == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    const bool instance_ok = upsert_instance_row(
        store, instance_id, checkpoint->status, checkpoint->generation);
    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT INTO workflow_checkpoints(instance_id,generation,suspension_id,operation_id,status) "
                      "VALUES(?,?,?,?,?) ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,"
                      "suspension_id=excluded.suspension_id,operation_id=excluded.operation_id,status=excluded.status";
    const bool checkpoint_ok = instance_ok &&
        sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(checkpoint->generation)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(checkpoint->suspension_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(checkpoint->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int(statement, 5, static_cast<int>(checkpoint->status)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = checkpoint_ok && append_audit_record(
        store, instance_id, checkpoint->generation, VJ_WORKFLOW_AUDIT_CHECKPOINT_SAVED,
        checkpoint->operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_load_checkpoint(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableCheckpoint* out_checkpoint) {
    if (store == nullptr || instance_id == nullptr || out_checkpoint == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT generation,suspension_id,operation_id,status FROM workflow_checkpoints WHERE instance_id=?";
    const bool prepared = sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
                          bind_text(statement, 1, instance_id);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) {
        *out_checkpoint = VjWorkflowDurableCheckpoint{
            static_cast<uint64_t>(sqlite3_column_int64(statement, 0)),
            static_cast<uint64_t>(sqlite3_column_int64(statement, 1)),
            static_cast<VjWorkflowOperationId>(sqlite3_column_int64(statement, 2)),
            static_cast<VjWorkflowRuntimeStatus>(sqlite3_column_int(statement, 3))};
    }
    sqlite3_finalize(statement);
    const bool audit_ok = found && append_audit_record(
        store, instance_id, out_checkpoint->generation, VJ_WORKFLOW_AUDIT_CHECKPOINT_RESTORED,
        out_checkpoint->operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableRuntimeSnapshot* durable_snapshot) {
    if (store == nullptr || instance_id == nullptr || durable_snapshot == nullptr ||
        !valid_runtime_snapshot(durable_snapshot->snapshot) ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, durable_snapshot->generation);
    sqlite3_stmt* statement = nullptr;
    const VjWorkflowRuntimeSnapshot& snapshot = durable_snapshot->snapshot;
    const char* sql =
        "INSERT INTO workflow_runtime_snapshots("
        "instance_id,generation,abi_version,block_id,next_operation_index,iteration_index,"
        "has_iteration,suspension_kind,suspension_id,operation_id) VALUES(?,?,?,?,?,?,?,?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,"
        "abi_version=excluded.abi_version,block_id=excluded.block_id,"
        "next_operation_index=excluded.next_operation_index,"
        "iteration_index=excluded.iteration_index,has_iteration=excluded.has_iteration,"
        "suspension_kind=excluded.suspension_kind,suspension_id=excluded.suspension_id,"
        "operation_id=excluded.operation_id";
    const bool snapshot_ok = instance_ok &&
        sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(durable_snapshot->generation)) == SQLITE_OK &&
        sqlite3_bind_int(statement, 3, static_cast<int>(snapshot.abi_version)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(snapshot.block_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(snapshot.next_operation_index)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 6, static_cast<sqlite3_int64>(snapshot.execution_context.iteration_index)) == SQLITE_OK &&
        sqlite3_bind_int(statement, 7, snapshot.execution_context.has_iteration ? 1 : 0) == SQLITE_OK &&
        sqlite3_bind_int(statement, 8, static_cast<int>(snapshot.pending_suspension.kind)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 9, static_cast<sqlite3_int64>(snapshot.pending_suspension.suspension_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 10, static_cast<sqlite3_int64>(snapshot.pending_suspension.operation_id)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    // Registration callbacks run before the runtime snapshot is persisted.
    // Bind an event subscription to the committed snapshot generation inside
    // this same transaction instead of leaving a generation-0 placeholder.
    sqlite3_stmt* subscription_generation = nullptr;
    const bool subscription_generation_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_event_subscriptions SET generation=? WHERE instance_id=? AND operation_id=? AND suspension_id=?",
        -1, &subscription_generation, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(subscription_generation, 1,
                           static_cast<sqlite3_int64>(durable_snapshot->generation)) == SQLITE_OK &&
        bind_text(subscription_generation, 2, instance_id) &&
        sqlite3_bind_int64(subscription_generation, 3,
                           static_cast<sqlite3_int64>(snapshot.pending_suspension.operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(subscription_generation, 4,
                           static_cast<sqlite3_int64>(snapshot.pending_suspension.suspension_id)) == SQLITE_OK &&
        sqlite3_step(subscription_generation) == SQLITE_DONE;
    sqlite3_finalize(subscription_generation);
    const bool audit_ok = subscription_generation_ok && append_audit_record(
        store, instance_id, durable_snapshot->generation,
        VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_SAVED,
        durable_snapshot->snapshot.pending_suspension.operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_load_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableRuntimeSnapshot* out_snapshot) {
    if (store == nullptr || instance_id == nullptr || out_snapshot == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "SELECT generation,abi_version,block_id,next_operation_index,iteration_index,has_iteration,"
        "suspension_kind,suspension_id,operation_id FROM workflow_runtime_snapshots WHERE instance_id=?";
    const bool prepared = sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
                          bind_text(statement, 1, instance_id);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) {
        *out_snapshot = VjWorkflowDurableRuntimeSnapshot{
            static_cast<uint64_t>(sqlite3_column_int64(statement, 0)),
            VjWorkflowRuntimeSnapshot{
                static_cast<uint32_t>(sqlite3_column_int(statement, 1)),
                static_cast<VjWorkflowBlockId>(sqlite3_column_int64(statement, 2)),
                static_cast<uint64_t>(sqlite3_column_int64(statement, 3)),
                VjWorkflowExecutionContext{
                    static_cast<uint64_t>(sqlite3_column_int64(statement, 4)),
                    sqlite3_column_int(statement, 5) != 0},
                VjWorkflowPendingSuspension{
                    static_cast<VjWorkflowSuspensionKind>(sqlite3_column_int(statement, 6)),
                    static_cast<VjWorkflowOperationId>(sqlite3_column_int64(statement, 8)),
                    static_cast<uint64_t>(sqlite3_column_int64(statement, 7))}}};
    }
    sqlite3_finalize(statement);
    const bool snapshot_ok = found && valid_runtime_snapshot(out_snapshot->snapshot);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, out_snapshot->generation,
        VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_RESTORED,
        out_snapshot->snapshot.pending_suspension.operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_runtime_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim) {
    return claim_snapshot(store, instance_id, VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME,
                          now_unix_ms, lease_duration_ms, out_claim);
}

bool vj_workflow_state_store_complete_runtime_snapshot_cancellation_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || claim == nullptr ||
        claim->kind != VJ_WORKFLOW_SNAPSHOT_CLAIM_RUNTIME || claim->claim_token == 0 ||
        next_generation <= claim->generation || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* claim_delete = nullptr;
    const bool claim_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_snapshot_claims WHERE claim_token=? AND instance_id=? "
        "AND snapshot_kind=? AND generation=?",
        -1, &claim_delete, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 1, static_cast<sqlite3_int64>(claim->claim_token)) == SQLITE_OK &&
        bind_text(claim_delete, 2, instance_id) &&
        sqlite3_bind_int(claim_delete, 3, static_cast<int>(claim->kind)) == SQLITE_OK &&
        sqlite3_bind_int64(claim_delete, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(claim_delete) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim_delete);
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = claim_ok && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_runtime_snapshots WHERE instance_id=? AND generation=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_bind_int64(snapshot, 2, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);

    sqlite3_stmt* timer_claims = nullptr;
    const bool timer_claims_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_timer_claims WHERE instance_id=?", -1,
        &timer_claims, nullptr) == SQLITE_OK && bind_text(timer_claims, 1, instance_id) &&
        sqlite3_step(timer_claims) == SQLITE_DONE;
    sqlite3_finalize(timer_claims);

    sqlite3_stmt* timers = nullptr;
    const bool timers_ok = timer_claims_ok && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_timers WHERE instance_id=?", -1,
        &timers, nullptr) == SQLITE_OK && bind_text(timers, 1, instance_id) &&
        sqlite3_step(timers) == SQLITE_DONE;
    sqlite3_finalize(timers);

    sqlite3_stmt* subscriptions = nullptr;
    const bool subscriptions_ok = timers_ok && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_event_subscriptions WHERE instance_id=?", -1,
        &subscriptions, nullptr) == SQLITE_OK && bind_text(subscriptions, 1, instance_id) &&
        sqlite3_step(subscriptions) == SQLITE_DONE;
    sqlite3_finalize(subscriptions);

    sqlite3_stmt* events = nullptr;
    const bool events_ok = subscriptions_ok && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_events WHERE instance_id=?", -1,
        &events, nullptr) == SQLITE_OK && bind_text(events, 1, instance_id) &&
        sqlite3_step(events) == SQLITE_DONE;
    sqlite3_finalize(events);

    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = events_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(VJ_WORKFLOW_RUNTIME_CANCELLED)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(claim->generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);

    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation,
        VJ_WORKFLOW_AUDIT_RUNTIME_SNAPSHOT_CANCELLED,
        VJ_WORKFLOW_INVALID_ID);
    if (!claim_ok || !snapshot_ok || !timer_claims_ok || !timers_ok || !subscriptions_ok ||
        !events_ok || !instance_ok || !audit_ok ||
        !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_save_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowTrySnapshot* snapshot) {
    const size_t payload_size = vj_workflow_try_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        payload_size == 0 || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_try_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_try_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()),
                          SQLITE_TRANSIENT) == SQLITE_OK && sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_SAVED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowTrySnapshot* vj_workflow_state_store_load_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_try_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement);
        execute(store->database, "ROLLBACK");
        return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowTrySnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_try_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot != nullptr && append_audit_record(
        store, instance_id, *out_generation, VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_RESTORED,
        VJ_WORKFLOW_INVALID_ID);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_try_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_complete_try_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || next_generation <= expected_generation ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_try_snapshots WHERE instance_id=? AND generation=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_bind_int64(snapshot, 2, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation, VJ_WORKFLOW_AUDIT_TRY_SNAPSHOT_COMPLETED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_parallel_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowParallelSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_parallel_snapshot_serialized_size(snapshot);
    VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
    if (store == nullptr || instance_id == nullptr || payload_size == 0 ||
        !vj_workflow_parallel_snapshot_operation_id(snapshot, &operation_id) ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_parallel_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_parallel_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_SAVED, operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowParallelSnapshot* vj_workflow_state_store_load_parallel_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_parallel_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement); execute(store->database, "ROLLBACK"); return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowParallelSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_parallel_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
    const bool audit_ok = snapshot != nullptr &&
        vj_workflow_parallel_snapshot_operation_id(snapshot, &operation_id) &&
        append_audit_record(store, instance_id, *out_generation,
                            VJ_WORKFLOW_AUDIT_PARALLEL_SNAPSHOT_RESTORED, operation_id);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_parallel_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_save_for_each_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowForEachSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_for_each_snapshot_serialized_size(snapshot);
    VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
    if (store == nullptr || instance_id == nullptr || payload_size == 0 ||
        !vj_workflow_for_each_snapshot_operation_id(snapshot, &operation_id) ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_for_each_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_for_each_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_SAVED, operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowForEachSnapshot* vj_workflow_state_store_load_for_each_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_for_each_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement); execute(store->database, "ROLLBACK"); return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowForEachSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_for_each_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
    const bool audit_ok = snapshot != nullptr &&
        vj_workflow_for_each_snapshot_operation_id(snapshot, &operation_id) &&
        append_audit_record(store, instance_id, *out_generation,
                            VJ_WORKFLOW_AUDIT_FOR_EACH_SNAPSHOT_RESTORED, operation_id);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_for_each_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_save_map_reduce_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowMapReduceSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        payload_size == 0 || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_map_reduce_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_map_reduce_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()),
                          SQLITE_TRANSIENT) == SQLITE_OK && sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_SAVED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowMapReduceSnapshot* vj_workflow_state_store_load_map_reduce_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_map_reduce_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement);
        execute(store->database, "ROLLBACK");
        return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowMapReduceSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_map_reduce_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot != nullptr && append_audit_record(
        store, instance_id, *out_generation, VJ_WORKFLOW_AUDIT_MAP_REDUCE_SNAPSHOT_RESTORED,
        VJ_WORKFLOW_INVALID_ID);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_map_reduce_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_save_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowChoiceSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        payload_size == 0 || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_choice_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_choice_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()),
                          SQLITE_TRANSIENT) == SQLITE_OK && sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_SAVED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowChoiceSnapshot* vj_workflow_state_store_load_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_choice_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement);
        execute(store->database, "ROLLBACK");
        return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowChoiceSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_choice_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot != nullptr && append_audit_record(
        store, instance_id, *out_generation, VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_RESTORED,
        VJ_WORKFLOW_INVALID_ID);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_choice_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_complete_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || next_generation <= expected_generation ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_choice_snapshots WHERE instance_id=? AND generation=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_bind_int64(snapshot, 2, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation, VJ_WORKFLOW_AUDIT_CHOICE_SNAPSHOT_COMPLETED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowRaceSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_race_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        payload_size == 0 || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_race_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const bool snapshot_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_race_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()),
                          SQLITE_TRANSIENT) == SQLITE_OK && sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_SAVED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowRaceSnapshot* vj_workflow_state_store_load_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_race_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement);
        execute(store->database, "ROLLBACK");
        return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowRaceSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_race_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot != nullptr && append_audit_record(
        store, instance_id, *out_generation, VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_RESTORED,
        VJ_WORKFLOW_INVALID_ID);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_race_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_choice_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim) {
    return claim_snapshot(store, instance_id, VJ_WORKFLOW_SNAPSHOT_CLAIM_CHOICE,
                          now_unix_ms, lease_duration_ms, out_claim);
}

bool vj_workflow_state_store_complete_choice_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    return complete_snapshot_claim(store, instance_id, claim, status, next_generation);
}

bool vj_workflow_state_store_reschedule_choice_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation,
    const VjWorkflowChoiceSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_choice_snapshot_serialized_size(snapshot);
    if (payload_size == 0) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_choice_snapshot_serialize(snapshot, payload.data(), payload.size())) return false;
    return reschedule_snapshot_claim(
        store, instance_id, claim, next_generation, payload.data(), payload.size());
}

VjWorkflowSnapshotClaimResult vj_workflow_state_store_claim_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowSnapshotClaim* out_claim) {
    return claim_snapshot(store, instance_id, VJ_WORKFLOW_SNAPSHOT_CLAIM_RACE,
                          now_unix_ms, lease_duration_ms, out_claim);
}

bool vj_workflow_state_store_complete_race_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    return complete_snapshot_claim(store, instance_id, claim, status, next_generation);
}

bool vj_workflow_state_store_reschedule_race_snapshot_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowSnapshotClaim* claim, uint64_t next_generation,
    const VjWorkflowRaceSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_race_snapshot_serialized_size(snapshot);
    if (payload_size == 0) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_race_snapshot_serialize(snapshot, payload.data(), payload.size())) return false;
    return reschedule_snapshot_claim(
        store, instance_id, claim, next_generation, payload.data(), payload.size());
}

bool vj_workflow_state_store_complete_race_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || next_generation <= expected_generation ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_race_snapshots WHERE instance_id=? AND generation=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_bind_int64(snapshot, 2, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, next_generation, VJ_WORKFLOW_AUDIT_RACE_SNAPSHOT_COMPLETED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowCompensationSnapshot* snapshot) {
    const size_t payload_size = vj_workflow_compensation_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || payload_size == 0 ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_compensation_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK"); return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT INTO workflow_compensation_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload";
    const bool snapshot_ok = instance_ok &&
        sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(statement, 3, payload.data(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_SAVED,
        VJ_WORKFLOW_INVALID_ID);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowCompensationSnapshot* vj_workflow_state_store_load_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_compensation_snapshots WHERE instance_id=?", -1,
        &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement); execute(store->database, "ROLLBACK"); return nullptr;
    }
    const uint64_t generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const void* payload = sqlite3_column_blob(statement, 1);
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowCompensationSnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_compensation_snapshot_deserialize(
            static_cast<const uint8_t*>(payload), static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    const bool audit_ok = snapshot != nullptr && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_COMPENSATION_SNAPSHOT_RESTORED,
        VJ_WORKFLOW_INVALID_ID);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_compensation_snapshot_destroy(snapshot);
        return nullptr;
    }
    *out_generation = generation;
    return snapshot;
}

bool vj_workflow_state_store_complete_compensation_snapshot(
    VjWorkflowStateStore* store, const char* instance_id,
    uint64_t expected_generation, VjWorkflowRuntimeStatus status,
    uint64_t next_generation) {
    if (store == nullptr || instance_id == nullptr || next_generation <= expected_generation ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_compensation_snapshots WHERE instance_id=? AND generation=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_bind_int64(snapshot, 2, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(next_generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(expected_generation)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    return execute(store->database, instance_ok ? "COMMIT" : "ROLLBACK") && instance_ok;
}

size_t vj_workflow_state_store_audit_record_count(
    VjWorkflowStateStore* store, const char* instance_id) {
    if (store == nullptr || instance_id == nullptr) return 0;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT COUNT(*) FROM workflow_audit_records WHERE instance_id=?", -1,
        &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    const size_t count = found ? static_cast<size_t>(sqlite3_column_int64(statement, 0)) : 0;
    sqlite3_finalize(statement);
    return count;
}

bool vj_workflow_state_store_audit_record_at(
    VjWorkflowStateStore* store, const char* instance_id, size_t index,
    VjWorkflowAuditRecord* out_record) {
    if (store == nullptr || instance_id == nullptr || out_record == nullptr || index > INT_MAX) return false;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT sequence,generation,transition,operation_id FROM workflow_audit_records "
        "WHERE instance_id=? ORDER BY sequence LIMIT 1 OFFSET ?", -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) && sqlite3_bind_int(statement, 2, static_cast<int>(index)) == SQLITE_OK;
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) {
        *out_record = VjWorkflowAuditRecord{
            static_cast<uint64_t>(sqlite3_column_int64(statement, 0)),
            static_cast<uint64_t>(sqlite3_column_int64(statement, 1)),
            static_cast<VjWorkflowAuditTransition>(sqlite3_column_int(statement, 2)),
            static_cast<VjWorkflowOperationId>(sqlite3_column_int64(statement, 3))};
    }
    sqlite3_finalize(statement);
    return found;
}

VjWorkflowStateStoreAuditBinding*
vj_workflow_state_store_create_runtime_audit_binding(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0') return nullptr;
    auto* binding = new (std::nothrow)
        VjWorkflowStateStoreAuditBinding{store, instance_id, generation, true};
    return binding;
}

void vj_workflow_state_store_destroy_runtime_audit_binding(
    VjWorkflowStateStoreAuditBinding* binding) {
    delete binding;
}

void vj_workflow_state_store_record_runtime_audit_transition(
    void* context, VjWorkflowRuntimeTransition transition,
    VjWorkflowOperationId operation_id) {
    auto* binding = static_cast<VjWorkflowStateStoreAuditBinding*>(context);
    if (binding == nullptr || !binding->succeeded) return;
    VjWorkflowAuditTransition durable_transition;
    switch (transition) {
        case VJ_WORKFLOW_RUNTIME_TRANSITION_SUSPENSION_DELIVERED:
            durable_transition = VJ_WORKFLOW_AUDIT_SUSPENSION_DELIVERED;
            break;
        case VJ_WORKFLOW_RUNTIME_TRANSITION_COMPENSATION_EXECUTED:
            durable_transition = VJ_WORKFLOW_AUDIT_COMPENSATION_EXECUTED;
            break;
        default:
            binding->succeeded = false;
            return;
    }
    binding->succeeded = append_audit_record(binding->store, binding->instance_id.c_str(),
                                              binding->generation, durable_transition, operation_id);
}

bool vj_workflow_state_store_runtime_audit_binding_succeeded(
    const VjWorkflowStateStoreAuditBinding* binding) {
    return binding != nullptr && binding->succeeded;
}

bool vj_workflow_state_store_save_retry(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableRetry* retry) {
    if (store == nullptr || instance_id == nullptr || retry == nullptr ||
        retry->operation_id == VJ_WORKFLOW_INVALID_ID || retry->attempt == 0 ||
        retry->max_attempts == 0 || retry->attempt > retry->max_attempts ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    uint64_t generation = 0;
    if (!instance_generation(store, instance_id, &generation)) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    sqlite3_stmt* statement = nullptr;
    const bool ok = sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_retries(instance_id,operation_id,attempt,max_attempts,due_unix_ms) "
        "VALUES(?,?,?,?,?) ON CONFLICT(instance_id) DO UPDATE SET "
        "operation_id=excluded.operation_id,attempt=excluded.attempt,"
        "max_attempts=excluded.max_attempts,due_unix_ms=excluded.due_unix_ms",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(retry->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(retry->attempt)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(retry->max_attempts)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(retry->due_unix_ms)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_RETRY_RECORD_SAVED,
        retry->operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_load_retry(
    VjWorkflowStateStore* store, const char* instance_id,
    VjWorkflowDurableRetry* out_retry) {
    if (store == nullptr || instance_id == nullptr || out_retry == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT operation_id,attempt,max_attempts,due_unix_ms FROM workflow_retries WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) {
        *out_retry = VjWorkflowDurableRetry{
            static_cast<VjWorkflowOperationId>(sqlite3_column_int64(statement, 0)),
            static_cast<uint64_t>(sqlite3_column_int64(statement, 1)),
            static_cast<uint64_t>(sqlite3_column_int64(statement, 2)),
            static_cast<uint64_t>(sqlite3_column_int64(statement, 3))};
    }
    sqlite3_finalize(statement);
    const bool retry_ok = found && out_retry->operation_id != VJ_WORKFLOW_INVALID_ID &&
        out_retry->attempt > 0 && out_retry->max_attempts >= out_retry->attempt;
    uint64_t generation = 0;
    const bool audit_ok = retry_ok && instance_generation(store, instance_id, &generation) &&
        append_audit_record(store, instance_id, generation,
                            VJ_WORKFLOW_AUDIT_RETRY_RECORD_RESTORED,
                            out_retry->operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_save_retry_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t generation,
    const VjWorkflowDurableRetry* retry, const VjWorkflowRetrySnapshot* snapshot) {
    const size_t payload_size = vj_workflow_retry_snapshot_serialized_size(snapshot);
    VjWorkflowRetrySnapshotState snapshot_state{};
    if (store == nullptr || instance_id == nullptr || retry == nullptr || payload_size == 0 ||
        retry->operation_id == VJ_WORKFLOW_INVALID_ID || retry->attempt == 0 ||
        retry->max_attempts == 0 || retry->attempt > retry->max_attempts ||
        !vj_workflow_retry_snapshot_state(snapshot, &snapshot_state) ||
        snapshot_state.operation_id != retry->operation_id ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_retry_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK"); return false;
    }
    const bool instance_ok = upsert_instance_row(
        store, instance_id, VJ_WORKFLOW_RUNTIME_SUSPENDED, generation);
    sqlite3_stmt* retry_statement = nullptr;
    const bool retry_ok = instance_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_retries(instance_id,operation_id,attempt,max_attempts,due_unix_ms) VALUES(?,?,?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET operation_id=excluded.operation_id,attempt=excluded.attempt,"
        "max_attempts=excluded.max_attempts,due_unix_ms=excluded.due_unix_ms",
        -1, &retry_statement, nullptr) == SQLITE_OK && bind_text(retry_statement, 1, instance_id) &&
        sqlite3_bind_int64(retry_statement, 2, static_cast<sqlite3_int64>(retry->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 3, static_cast<sqlite3_int64>(retry->attempt)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 4, static_cast<sqlite3_int64>(retry->max_attempts)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 5, static_cast<sqlite3_int64>(retry->due_unix_ms)) == SQLITE_OK &&
        sqlite3_step(retry_statement) == SQLITE_DONE;
    sqlite3_finalize(retry_statement);
    sqlite3_stmt* snapshot_statement = nullptr;
    const bool snapshot_ok = retry_ok && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_retry_snapshots(instance_id,generation,payload) VALUES(?,?,?) "
        "ON CONFLICT(instance_id) DO UPDATE SET generation=excluded.generation,payload=excluded.payload",
        -1, &snapshot_statement, nullptr) == SQLITE_OK && bind_text(snapshot_statement, 1, instance_id) &&
        sqlite3_bind_int64(snapshot_statement, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(snapshot_statement, 3, payload.data(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_step(snapshot_statement) == SQLITE_DONE;
    sqlite3_finalize(snapshot_statement);
    const bool audit_ok = snapshot_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_SAVED,
        retry->operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

VjWorkflowRetrySnapshot* vj_workflow_state_store_load_retry_snapshot(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t* out_generation) {
    if (store == nullptr || instance_id == nullptr || out_generation == nullptr ||
        !execute(store->database, "BEGIN IMMEDIATE")) return nullptr;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT generation,payload FROM workflow_retry_snapshots WHERE instance_id=?",
        -1, &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, instance_id);
    if (!prepared || sqlite3_step(statement) != SQLITE_ROW) {
        sqlite3_finalize(statement); execute(store->database, "ROLLBACK"); return nullptr;
    }
    *out_generation = static_cast<uint64_t>(sqlite3_column_int64(statement, 0));
    const auto* payload = static_cast<const uint8_t*>(sqlite3_column_blob(statement, 1));
    const int payload_size = sqlite3_column_bytes(statement, 1);
    VjWorkflowRetrySnapshot* snapshot = payload == nullptr || payload_size <= 0 ? nullptr :
        vj_workflow_retry_snapshot_deserialize(payload, static_cast<size_t>(payload_size));
    sqlite3_finalize(statement);
    VjWorkflowRetrySnapshotState snapshot_state{};
    const bool audit_ok = snapshot != nullptr &&
        vj_workflow_retry_snapshot_state(snapshot, &snapshot_state) &&
        append_audit_record(store, instance_id, *out_generation,
                            VJ_WORKFLOW_AUDIT_RETRY_SNAPSHOT_RESTORED,
                            snapshot_state.operation_id);
    if (!execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") || !audit_ok) {
        vj_workflow_retry_snapshot_destroy(snapshot);
        return nullptr;
    }
    return snapshot;
}

bool vj_workflow_state_store_claim_idempotency(
    VjWorkflowStateStore* store, const char* scope, const char* key) {
    return vj_workflow_state_store_claim_idempotency_result(store, scope, key) ==
           VJ_WORKFLOW_IDEMPOTENCY_CLAIMED;
}

VjWorkflowIdempotencyClaimResult
vj_workflow_state_store_claim_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key) {
    if (store == nullptr || scope == nullptr || key == nullptr || scope[0] == '\0' || key[0] == '\0' ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return VJ_WORKFLOW_IDEMPOTENCY_CLAIM_ERROR;
    }
    sqlite3_stmt* statement = nullptr;
    const bool inserted = sqlite3_prepare_v2(store->database,
        "INSERT OR IGNORE INTO workflow_idempotency(scope,key) VALUES(?,?)", -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key) &&
        sqlite3_step(statement) == SQLITE_DONE;
    const bool claimed = inserted && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(statement);
    const VjWorkflowIdempotencyAuditTransition transition = claimed
        ? VJ_WORKFLOW_IDEMPOTENCY_AUDIT_CLAIMED
        : VJ_WORKFLOW_IDEMPOTENCY_AUDIT_DUPLICATE_REJECTED;
    const bool audit_ok = inserted && append_idempotency_audit_record(store, scope, key, transition);
    if (!audit_ok || !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return VJ_WORKFLOW_IDEMPOTENCY_CLAIM_ERROR;
    }
    return claimed ? VJ_WORKFLOW_IDEMPOTENCY_CLAIMED : VJ_WORKFLOW_IDEMPOTENCY_DUPLICATE;
}

size_t vj_workflow_state_store_idempotency_audit_record_count(
    VjWorkflowStateStore* store, const char* scope, const char* key) {
    if (store == nullptr || scope == nullptr || key == nullptr) return 0;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT COUNT(*) FROM workflow_idempotency_audit_records WHERE scope=? AND key=?", -1,
        &statement, nullptr) == SQLITE_OK && bind_text(statement, 1, scope) &&
        bind_text(statement, 2, key);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    const size_t count = found ? static_cast<size_t>(sqlite3_column_int64(statement, 0)) : 0;
    sqlite3_finalize(statement);
    return count;
}

bool vj_workflow_state_store_idempotency_audit_record_at(
    VjWorkflowStateStore* store, const char* scope, const char* key, size_t index,
    VjWorkflowIdempotencyAuditRecord* out_record) {
    if (store == nullptr || scope == nullptr || key == nullptr || out_record == nullptr ||
        index > INT_MAX) return false;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(store->database,
        "SELECT sequence,transition FROM workflow_idempotency_audit_records "
        "WHERE scope=? AND key=? ORDER BY sequence LIMIT 1 OFFSET ?", -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key) &&
        sqlite3_bind_int(statement, 3, static_cast<int>(index)) == SQLITE_OK;
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (found) {
        *out_record = VjWorkflowIdempotencyAuditRecord{
            static_cast<uint64_t>(sqlite3_column_int64(statement, 0)),
            static_cast<VjWorkflowIdempotencyAuditTransition>(sqlite3_column_int(statement, 1))};
    }
    sqlite3_finalize(statement);
    return found;
}

bool vj_workflow_state_store_save_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome outcome, const uint8_t* payload,
    size_t payload_size) {
    if (store == nullptr || scope == nullptr || key == nullptr || scope[0] == '\0' ||
        key[0] == '\0' || (payload == nullptr && payload_size != 0) ||
        (outcome != VJ_WORKFLOW_IDEMPOTENCY_RESULT_SUCCEEDED &&
         outcome != VJ_WORKFLOW_IDEMPOTENCY_RESULT_FAILED) ||
        payload_size > static_cast<size_t>(INT_MAX) ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(
        store->database,
        "INSERT INTO workflow_idempotency_results(scope,key,outcome,payload) "
        "SELECT ?,?,?,? WHERE EXISTS(SELECT 1 FROM workflow_idempotency WHERE scope=? AND key=?)",
        -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key) &&
        sqlite3_bind_int(statement, 3, static_cast<int>(outcome)) == SQLITE_OK &&
        (payload_size == 0
            ? sqlite3_bind_zeroblob(statement, 4, 0) == SQLITE_OK
            : sqlite3_bind_blob(statement, 4, payload, static_cast<int>(payload_size), SQLITE_TRANSIENT) == SQLITE_OK) &&
        bind_text(statement, 5, scope) && bind_text(statement, 6, key);
    const bool inserted = prepared && sqlite3_step(statement) == SQLITE_DONE &&
        sqlite3_changes(store->database) == 1;
    sqlite3_finalize(statement);
    const bool audit_ok = inserted && append_idempotency_audit_record(
        store, scope, key, VJ_WORKFLOW_IDEMPOTENCY_AUDIT_RESULT_SAVED);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

size_t vj_workflow_state_store_idempotency_result_size(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome* out_outcome) {
    if (store == nullptr || scope == nullptr || key == nullptr || out_outcome == nullptr) return 0;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(
        store->database, "SELECT outcome,length(payload) FROM workflow_idempotency_results "
        "WHERE scope=? AND key=?", -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    const size_t size = found ? static_cast<size_t>(sqlite3_column_int64(statement, 1)) : 0;
    if (found) *out_outcome = static_cast<VjWorkflowIdempotencyResultOutcome>(
        sqlite3_column_int(statement, 0));
    sqlite3_finalize(statement);
    return found ? size : 0;
}

bool vj_workflow_state_store_load_idempotency_result(
    VjWorkflowStateStore* store, const char* scope, const char* key,
    VjWorkflowIdempotencyResultOutcome* out_outcome, uint8_t* out_payload,
    size_t payload_capacity) {
    if (store == nullptr || scope == nullptr || key == nullptr || out_outcome == nullptr ||
        (out_payload == nullptr && payload_capacity != 0)) return false;
    sqlite3_stmt* statement = nullptr;
    const bool prepared = sqlite3_prepare_v2(
        store->database, "SELECT outcome,payload FROM workflow_idempotency_results "
        "WHERE scope=? AND key=?", -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, scope) && bind_text(statement, 2, key);
    const bool found = prepared && sqlite3_step(statement) == SQLITE_ROW;
    if (!found) {
        sqlite3_finalize(statement);
        return false;
    }
    const int payload_size = sqlite3_column_bytes(statement, 1);
    const void* payload = sqlite3_column_blob(statement, 1);
    const bool valid = payload_size >= 0 && static_cast<size_t>(payload_size) <= payload_capacity &&
        (payload_size == 0 || (payload != nullptr && out_payload != nullptr));
    if (valid) {
        *out_outcome = static_cast<VjWorkflowIdempotencyResultOutcome>(
            sqlite3_column_int(statement, 0));
        if (payload_size != 0) std::memcpy(out_payload, payload, static_cast<size_t>(payload_size));
    }
    sqlite3_finalize(statement);
    return valid;
}

bool vj_workflow_state_store_upsert_timer_for_suspension(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t timer_id,
    uint64_t due_unix_ms, VjWorkflowOperationId operation_id, uint64_t suspension_id) {
    if (store == nullptr || instance_id == nullptr || operation_id == VJ_WORKFLOW_INVALID_ID ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    uint64_t generation = 0;
    if (!instance_generation(store, instance_id, &generation)) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    if (suspension_id == 0) {
        sqlite3_stmt* source = nullptr;
        const bool source_prepared = sqlite3_prepare_v2(
            store->database,
            "SELECT suspension_id FROM workflow_runtime_snapshots "
            "WHERE instance_id=? AND operation_id=?",
            -1, &source, nullptr) == SQLITE_OK && bind_text(source, 1, instance_id) &&
            sqlite3_bind_int64(source, 2, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK;
        if (source_prepared && sqlite3_step(source) == SQLITE_ROW) {
            suspension_id = static_cast<uint64_t>(sqlite3_column_int64(source, 0));
        }
        sqlite3_finalize(source);
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT INTO workflow_timers(instance_id,timer_id,due_unix_ms,operation_id,suspension_id) VALUES(?,?,?,?,?) "
                      "ON CONFLICT(instance_id,timer_id) DO UPDATE SET due_unix_ms=excluded.due_unix_ms,"
                      "operation_id=excluded.operation_id,suspension_id=excluded.suspension_id";
    const bool ok = sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) &&
        sqlite3_bind_int64(statement, 2, static_cast<sqlite3_int64>(timer_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(due_unix_ms)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(suspension_id)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    const bool audit_ok = ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED, operation_id);
    return execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK") && audit_ok;
}

bool vj_workflow_state_store_upsert_timer(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t timer_id,
    uint64_t due_unix_ms, VjWorkflowOperationId operation_id) {
    return vj_workflow_state_store_upsert_timer_for_suspension(
        store, instance_id, timer_id, due_unix_ms, operation_id, 0);
}

bool vj_workflow_state_store_claim_due_timer(
    VjWorkflowStateStore* store, uint64_t now_unix_ms, uint64_t lease_duration_ms,
    char* out_instance_id, size_t out_instance_id_capacity,
    VjWorkflowDurableTimer* out_timer) {
    if (store == nullptr || out_instance_id == nullptr || out_instance_id_capacity == 0 ||
        out_timer == nullptr || lease_duration_ms == 0 ||
        now_unix_ms > UINT64_MAX - lease_duration_ms ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    bool ok = execute(store->database,
                      ("DELETE FROM workflow_timer_claims WHERE lease_expires_unix_ms <= " +
                       std::to_string(now_unix_ms)).c_str());
    sqlite3_stmt* select = nullptr;
    const char* select_sql =
        "SELECT t.instance_id,t.timer_id,t.due_unix_ms,t.operation_id,t.suspension_id,i.generation "
        "FROM workflow_timers t JOIN workflow_instances i ON i.instance_id=t.instance_id "
        "WHERE t.due_unix_ms <= ? AND NOT EXISTS("
        "SELECT 1 FROM workflow_timer_claims c WHERE c.instance_id=t.instance_id AND c.timer_id=t.timer_id) "
        "AND NOT EXISTS(SELECT 1 FROM workflow_snapshot_claims sc "
        "WHERE sc.instance_id=t.instance_id AND sc.snapshot_kind=3) "
        "ORDER BY t.due_unix_ms,t.timer_id LIMIT 1";
    ok = ok && sqlite3_prepare_v2(store->database, select_sql, -1, &select, nullptr) == SQLITE_OK &&
         sqlite3_bind_int64(select, 1, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK;
    const bool found = ok && sqlite3_step(select) == SQLITE_ROW;
    if (!found) {
        sqlite3_finalize(select);
        execute(store->database, "ROLLBACK");
        return false;
    }
    const char* instance_id_text = reinterpret_cast<const char*>(sqlite3_column_text(select, 0));
    const std::string instance_id = instance_id_text == nullptr ? "" : instance_id_text;
    const uint64_t timer_id = static_cast<uint64_t>(sqlite3_column_int64(select, 1));
    const uint64_t due_unix_ms = static_cast<uint64_t>(sqlite3_column_int64(select, 2));
    const VjWorkflowOperationId operation_id =
        static_cast<VjWorkflowOperationId>(sqlite3_column_int64(select, 3));
    const uint64_t suspension_id = static_cast<uint64_t>(sqlite3_column_int64(select, 4));
    const uint64_t generation = static_cast<uint64_t>(sqlite3_column_int64(select, 5));
    sqlite3_finalize(select);
    if (instance_id.empty() || instance_id.size() + 1 > out_instance_id_capacity) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    sqlite3_stmt* insert = nullptr;
    const bool inserted = sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_timer_claims(instance_id,timer_id,lease_expires_unix_ms) VALUES(?,?,?)",
        -1, &insert, nullptr) == SQLITE_OK &&
        bind_text(insert, 1, instance_id.c_str()) &&
        sqlite3_bind_int64(insert, 2, static_cast<sqlite3_int64>(timer_id)) == SQLITE_OK &&
        sqlite3_bind_int64(insert, 3, static_cast<sqlite3_int64>(now_unix_ms + lease_duration_ms)) == SQLITE_OK &&
        sqlite3_step(insert) == SQLITE_DONE;
    const uint64_t claim_token = inserted ? static_cast<uint64_t>(sqlite3_last_insert_rowid(store->database)) : 0;
    sqlite3_finalize(insert);
    const bool audit_ok = inserted && append_audit_record(
        store, instance_id.c_str(), generation, VJ_WORKFLOW_AUDIT_TIMER_CLAIMED, operation_id);
    if (!audit_ok || !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    std::memcpy(out_instance_id, instance_id.c_str(), instance_id.size() + 1);
    *out_timer = VjWorkflowDurableTimer{timer_id, due_unix_ms, operation_id, claim_token, suspension_id};
    return true;
}

bool vj_workflow_state_store_claim_due_timer_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, uint64_t now_unix_ms,
    uint64_t lease_duration_ms, VjWorkflowDurableTimer* out_timer) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        lease_duration_ms == 0 || now_unix_ms > UINT64_MAX - lease_duration_ms ||
        out_timer == nullptr || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* expired = nullptr;
    const bool expired_ok = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timer_claims WHERE instance_id=? AND lease_expires_unix_ms<=?",
        -1, &expired, nullptr) == SQLITE_OK && bind_text(expired, 1, instance_id) &&
        sqlite3_bind_int64(expired, 2, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK &&
        sqlite3_step(expired) == SQLITE_DONE;
    sqlite3_finalize(expired);
    sqlite3_stmt* timer = nullptr;
    const bool prepared = expired_ok && sqlite3_prepare_v2(store->database,
        "SELECT timer_id,due_unix_ms,operation_id,suspension_id FROM workflow_timers WHERE instance_id=? "
        "AND due_unix_ms<=? AND NOT EXISTS(SELECT 1 FROM workflow_timer_claims c "
        "WHERE c.instance_id=workflow_timers.instance_id AND c.timer_id=workflow_timers.timer_id) "
        "AND NOT EXISTS(SELECT 1 FROM workflow_snapshot_claims sc "
        "WHERE sc.instance_id=workflow_timers.instance_id AND sc.snapshot_kind=3) "
        "ORDER BY due_unix_ms,timer_id LIMIT 1", -1, &timer, nullptr) == SQLITE_OK &&
        bind_text(timer, 1, instance_id) &&
        sqlite3_bind_int64(timer, 2, static_cast<sqlite3_int64>(now_unix_ms)) == SQLITE_OK;
    const bool found = prepared && sqlite3_step(timer) == SQLITE_ROW;
    const uint64_t timer_id = found ? static_cast<uint64_t>(sqlite3_column_int64(timer, 0)) : 0;
    const uint64_t due_unix_ms = found ? static_cast<uint64_t>(sqlite3_column_int64(timer, 1)) : 0;
    const VjWorkflowOperationId operation_id = found
        ? static_cast<VjWorkflowOperationId>(sqlite3_column_int64(timer, 2)) : VJ_WORKFLOW_INVALID_ID;
    const uint64_t suspension_id = found
        ? static_cast<uint64_t>(sqlite3_column_int64(timer, 3)) : 0;
    sqlite3_finalize(timer);
    sqlite3_stmt* claim = nullptr;
    const bool claimed = found && sqlite3_prepare_v2(store->database,
        "INSERT INTO workflow_timer_claims(instance_id,timer_id,lease_expires_unix_ms) VALUES(?,?,?)",
        -1, &claim, nullptr) == SQLITE_OK && bind_text(claim, 1, instance_id) &&
        sqlite3_bind_int64(claim, 2, static_cast<sqlite3_int64>(timer_id)) == SQLITE_OK &&
        sqlite3_bind_int64(claim, 3, static_cast<sqlite3_int64>(now_unix_ms + lease_duration_ms)) == SQLITE_OK &&
        sqlite3_step(claim) == SQLITE_DONE;
    sqlite3_finalize(claim);
    const uint64_t claim_token = claimed
        ? static_cast<uint64_t>(sqlite3_last_insert_rowid(store->database)) : 0;
    const bool committed = execute(store->database, claimed ? "COMMIT" : "ROLLBACK") && claimed;
    if (committed) *out_timer = VjWorkflowDurableTimer{
        timer_id, due_unix_ms, operation_id, claim_token, suspension_id};
    return committed;
}

bool vj_workflow_state_store_complete_timer_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer) {
    if (store == nullptr || instance_id == nullptr || timer == nullptr || timer->claim_token == 0 ||
        !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* delete_claim = nullptr;
    const bool claim_deleted = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timer_claims WHERE claim_token=? AND instance_id=? AND timer_id=?",
        -1, &delete_claim, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(delete_claim, 1, static_cast<sqlite3_int64>(timer->claim_token)) == SQLITE_OK &&
        bind_text(delete_claim, 2, instance_id) &&
        sqlite3_bind_int64(delete_claim, 3, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(delete_claim) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(delete_claim);
    sqlite3_stmt* delete_timer = nullptr;
    const bool timer_deleted = claim_deleted && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timers WHERE instance_id=? AND timer_id=?",
        -1, &delete_timer, nullptr) == SQLITE_OK &&
        bind_text(delete_timer, 1, instance_id) &&
        sqlite3_bind_int64(delete_timer, 2, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(delete_timer) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(delete_timer);
    uint64_t generation = 0;
    const bool audit_ok = timer_deleted && claim_deleted &&
        instance_generation(store, instance_id, &generation) && append_audit_record(
            store, instance_id, generation, VJ_WORKFLOW_AUDIT_TIMER_COMPLETED,
            timer->operation_id);
    if (!timer_deleted || !claim_deleted || !audit_ok || !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_complete_timer_claim_with_instance_status(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || timer == nullptr || timer->claim_token == 0 ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* delete_claim = nullptr;
    const bool claim_deleted = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timer_claims WHERE claim_token=? AND instance_id=? AND timer_id=?",
        -1, &delete_claim, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(delete_claim, 1, static_cast<sqlite3_int64>(timer->claim_token)) == SQLITE_OK &&
        bind_text(delete_claim, 2, instance_id) &&
        sqlite3_bind_int64(delete_claim, 3, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(delete_claim) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(delete_claim);
    sqlite3_stmt* delete_timer = nullptr;
    const bool timer_deleted = claim_deleted && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timers WHERE instance_id=? AND timer_id=?",
        -1, &delete_timer, nullptr) == SQLITE_OK &&
        bind_text(delete_timer, 1, instance_id) &&
        sqlite3_bind_int64(delete_timer, 2, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(delete_timer) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(delete_timer);
    sqlite3_stmt* delete_snapshot = nullptr;
    const bool snapshot_deleted = timer_deleted && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_runtime_snapshots WHERE instance_id=?", -1, &delete_snapshot, nullptr) == SQLITE_OK &&
        bind_text(delete_snapshot, 1, instance_id) && sqlite3_step(delete_snapshot) == SQLITE_DONE &&
        sqlite3_changes(store->database) == 1;
    sqlite3_finalize(delete_snapshot);
    sqlite3_stmt* update_instance = nullptr;
    const bool instance_updated = snapshot_deleted && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=?", -1, &update_instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(update_instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(update_instance, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        bind_text(update_instance, 3, instance_id) && sqlite3_step(update_instance) == SQLITE_DONE &&
        sqlite3_changes(store->database) == 1;
    sqlite3_finalize(update_instance);
    const bool audit_ok = instance_updated && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_TIMER_COMPLETED,
        timer->operation_id);
    if (!claim_deleted || !timer_deleted || !snapshot_deleted || !instance_updated || !audit_ok ||
        !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_complete_timer_claim_with_retry_status(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || timer == nullptr || timer->claim_token == 0 ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* claim = nullptr;
    const bool claim_ok = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timer_claims WHERE claim_token=? AND instance_id=? AND timer_id=?",
        -1, &claim, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim, 1, static_cast<sqlite3_int64>(timer->claim_token)) == SQLITE_OK &&
        bind_text(claim, 2, instance_id) && sqlite3_bind_int64(claim, 3, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(claim) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim);
    sqlite3_stmt* timer_statement = nullptr;
    const bool timer_ok = claim_ok && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timers WHERE instance_id=? AND timer_id=?", -1, &timer_statement, nullptr) == SQLITE_OK &&
        bind_text(timer_statement, 1, instance_id) && sqlite3_bind_int64(timer_statement, 2, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(timer_statement) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(timer_statement);
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_ok = timer_ok && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_retry_snapshots WHERE instance_id=?", -1, &snapshot, nullptr) == SQLITE_OK &&
        bind_text(snapshot, 1, instance_id) && sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* retry = nullptr;
    const bool retry_ok = snapshot_ok && sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_retries WHERE instance_id=?", -1, &retry, nullptr) == SQLITE_OK &&
        bind_text(retry, 1, instance_id) && sqlite3_step(retry) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(retry);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = retry_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=?", -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) && sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_RETRY_TIMER_COMPLETED,
        timer->operation_id);
    if (!claim_ok || !timer_ok || !snapshot_ok || !retry_ok || !audit_ok ||
        !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK"); return false;
    }
    return true;
}

bool vj_workflow_state_store_complete_event_timeout_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* timer, VjWorkflowRuntimeStatus status,
    uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        timer == nullptr || timer->claim_token == 0 || generation == 0 ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* claim = nullptr;
    const bool claim_deleted = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_timer_claims WHERE claim_token=? AND instance_id=? AND timer_id=?",
        -1, &claim, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim, 1, static_cast<sqlite3_int64>(timer->claim_token)) == SQLITE_OK &&
        bind_text(claim, 2, instance_id) &&
        sqlite3_bind_int64(claim, 3, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(claim) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim);
    sqlite3_stmt* timer_row = nullptr;
    const bool timer_deleted = claim_deleted && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_timers WHERE instance_id=? AND timer_id=? AND operation_id=? AND suspension_id=?",
        -1, &timer_row, nullptr) == SQLITE_OK && bind_text(timer_row, 1, instance_id) &&
        sqlite3_bind_int64(timer_row, 2, static_cast<sqlite3_int64>(timer->timer_id)) == SQLITE_OK &&
        sqlite3_bind_int64(timer_row, 3, static_cast<sqlite3_int64>(timer->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(timer_row, 4, static_cast<sqlite3_int64>(timer->suspension_id)) == SQLITE_OK &&
        sqlite3_step(timer_row) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(timer_row);

    std::string event_key;
    sqlite3_stmt* subscription_lookup = nullptr;
    const bool subscription_found = timer_deleted && sqlite3_prepare_v2(
        store->database,
        "SELECT event_key FROM workflow_event_subscriptions WHERE instance_id=? AND operation_id=? AND suspension_id=?",
        -1, &subscription_lookup, nullptr) == SQLITE_OK && bind_text(subscription_lookup, 1, instance_id) &&
        sqlite3_bind_int64(subscription_lookup, 2, static_cast<sqlite3_int64>(timer->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(subscription_lookup, 3, static_cast<sqlite3_int64>(timer->suspension_id)) == SQLITE_OK &&
        sqlite3_step(subscription_lookup) == SQLITE_ROW &&
        sqlite3_column_text(subscription_lookup, 0) != nullptr;
    if (subscription_found) {
        event_key = reinterpret_cast<const char*>(sqlite3_column_text(subscription_lookup, 0));
    }
    sqlite3_finalize(subscription_lookup);

    sqlite3_stmt* subscription = nullptr;
    const bool subscription_deleted = subscription_found && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_event_subscriptions WHERE instance_id=? AND event_key=? AND operation_id=? AND suspension_id=?",
        -1, &subscription, nullptr) == SQLITE_OK && bind_text(subscription, 1, instance_id) &&
        bind_text(subscription, 2, event_key.c_str()) &&
        sqlite3_bind_int64(subscription, 3, static_cast<sqlite3_int64>(timer->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(subscription, 4, static_cast<sqlite3_int64>(timer->suspension_id)) == SQLITE_OK &&
        sqlite3_step(subscription) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(subscription);
    sqlite3_stmt* events = nullptr;
    const bool events_deleted = subscription_deleted && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_events WHERE instance_id=? AND event_key=?",
        -1, &events, nullptr) == SQLITE_OK && bind_text(events, 1, instance_id) &&
        bind_text(events, 2, event_key.c_str()) && sqlite3_step(events) == SQLITE_DONE;
    sqlite3_finalize(events);
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_deleted = events_deleted && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_runtime_snapshots WHERE instance_id=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_updated = snapshot_deleted && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(generation - 1)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_updated && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_TIMER_COMPLETED,
        timer->operation_id);
    if (!claim_deleted || !timer_deleted || !subscription_deleted || !events_deleted ||
        !snapshot_deleted || !instance_updated || !audit_ok ||
        !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_reschedule_retry_timer_claim(
    VjWorkflowStateStore* store, const char* instance_id,
    const VjWorkflowDurableTimer* claimed_timer, uint64_t generation,
    const VjWorkflowDurableRetry* retry, const VjWorkflowRetrySnapshot* snapshot,
    uint64_t next_due_unix_ms) {
    const size_t payload_size = vj_workflow_retry_snapshot_serialized_size(snapshot);
    if (store == nullptr || instance_id == nullptr || claimed_timer == nullptr || retry == nullptr ||
        claimed_timer->claim_token == 0 || payload_size == 0 || retry->operation_id == VJ_WORKFLOW_INVALID_ID ||
        retry->attempt == 0 || retry->attempt >= retry->max_attempts ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    std::vector<uint8_t> payload(payload_size);
    if (!vj_workflow_retry_snapshot_serialize(snapshot, payload.data(), payload.size())) {
        execute(store->database, "ROLLBACK"); return false;
    }
    sqlite3_stmt* claim = nullptr;
    const bool claim_ok = sqlite3_prepare_v2(store->database,
        "DELETE FROM workflow_timer_claims WHERE claim_token=? AND instance_id=? AND timer_id=?",
        -1, &claim, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(claim, 1, static_cast<sqlite3_int64>(claimed_timer->claim_token)) == SQLITE_OK &&
        bind_text(claim, 2, instance_id) && sqlite3_bind_int64(claim, 3, static_cast<sqlite3_int64>(claimed_timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(claim) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(claim);
    sqlite3_stmt* timer = nullptr;
    const bool timer_ok = claim_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_timers SET due_unix_ms=?,operation_id=? WHERE instance_id=? AND timer_id=?",
        -1, &timer, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(timer, 1, static_cast<sqlite3_int64>(next_due_unix_ms)) == SQLITE_OK &&
        sqlite3_bind_int64(timer, 2, static_cast<sqlite3_int64>(retry->operation_id)) == SQLITE_OK &&
        bind_text(timer, 3, instance_id) && sqlite3_bind_int64(timer, 4, static_cast<sqlite3_int64>(claimed_timer->timer_id)) == SQLITE_OK &&
        sqlite3_step(timer) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(timer);
    sqlite3_stmt* retry_statement = nullptr;
    const bool retry_ok = timer_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_retries SET operation_id=?,attempt=?,max_attempts=?,due_unix_ms=? WHERE instance_id=?",
        -1, &retry_statement, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 1, static_cast<sqlite3_int64>(retry->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 2, static_cast<sqlite3_int64>(retry->attempt)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 3, static_cast<sqlite3_int64>(retry->max_attempts)) == SQLITE_OK &&
        sqlite3_bind_int64(retry_statement, 4, static_cast<sqlite3_int64>(next_due_unix_ms)) == SQLITE_OK &&
        bind_text(retry_statement, 5, instance_id) && sqlite3_step(retry_statement) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(retry_statement);
    sqlite3_stmt* retry_snapshot = nullptr;
    const bool snapshot_ok = retry_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_retry_snapshots SET generation=?,payload=? WHERE instance_id=?",
        -1, &retry_snapshot, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(retry_snapshot, 1, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_bind_blob(retry_snapshot, 2, payload.data(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) == SQLITE_OK &&
        bind_text(retry_snapshot, 3, instance_id) && sqlite3_step(retry_snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(retry_snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_ok = snapshot_ok && sqlite3_prepare_v2(store->database,
        "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=?", -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(VJ_WORKFLOW_RUNTIME_SUSPENDED)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) && sqlite3_step(instance) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_RETRY_TIMER_RESCHEDULED,
        retry->operation_id);
    if (!claim_ok || !timer_ok || !retry_ok || !snapshot_ok || !instance_ok || !audit_ok ||
        !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK"); return false;
    }
    return true;
}

bool vj_workflow_state_store_upsert_event_subscription(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    VjWorkflowOperationId operation_id, uint64_t suspension_id) {
    return vj_workflow_state_store_upsert_event_subscription_with_timer(
        store, instance_id, event_key, operation_id, suspension_id, 0, 0);
}

bool vj_workflow_state_store_upsert_event_subscription_with_timer(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    VjWorkflowOperationId operation_id, uint64_t suspension_id, uint64_t timer_id,
    uint64_t due_unix_ms) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        event_key == nullptr || event_key[0] == '\0' ||
        operation_id == VJ_WORKFLOW_INVALID_ID || suspension_id == 0 ||
        ((timer_id == 0) != (due_unix_ms == 0)) ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    uint64_t generation = 0;
    if (!instance_generation(store, instance_id, &generation)) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT INTO workflow_event_subscriptions(instance_id,event_key,operation_id,suspension_id,generation) "
        "VALUES(?,?,?,?,?) ON CONFLICT(instance_id,event_key) DO UPDATE SET "
        "operation_id=excluded.operation_id,suspension_id=excluded.suspension_id,generation=excluded.generation";
    const bool ok = sqlite3_prepare_v2(store->database, sql, -1, &statement, nullptr) == SQLITE_OK &&
        bind_text(statement, 1, instance_id) && bind_text(statement, 2, event_key) &&
        sqlite3_bind_int64(statement, 3, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 4, static_cast<sqlite3_int64>(suspension_id)) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    sqlite3_stmt* timer = nullptr;
    const bool timer_ok = ok && (timer_id == 0 ||
        (sqlite3_prepare_v2(
            store->database,
            "INSERT INTO workflow_timers(instance_id,timer_id,due_unix_ms,operation_id,suspension_id) "
            "VALUES(?,?,?,?,?) ON CONFLICT(instance_id,timer_id) DO UPDATE SET "
            "due_unix_ms=excluded.due_unix_ms,operation_id=excluded.operation_id,suspension_id=excluded.suspension_id",
            -1, &timer, nullptr) == SQLITE_OK &&
         bind_text(timer, 1, instance_id) &&
         sqlite3_bind_int64(timer, 2, static_cast<sqlite3_int64>(timer_id)) == SQLITE_OK &&
         sqlite3_bind_int64(timer, 3, static_cast<sqlite3_int64>(due_unix_ms)) == SQLITE_OK &&
         sqlite3_bind_int64(timer, 4, static_cast<sqlite3_int64>(operation_id)) == SQLITE_OK &&
         sqlite3_bind_int64(timer, 5, static_cast<sqlite3_int64>(suspension_id)) == SQLITE_OK &&
         sqlite3_step(timer) == SQLITE_DONE));
    sqlite3_finalize(timer);
    const bool subscription_audit_ok = ok && append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_EVENT_SUBSCRIPTION_SCHEDULED,
        operation_id);
    const bool timer_audit_ok = timer_ok && (timer_id == 0 || append_audit_record(
        store, instance_id, generation, VJ_WORKFLOW_AUDIT_TIMER_SCHEDULED, operation_id));
    if (!subscription_audit_ok || !timer_audit_ok ||
        !execute(store->database, subscription_audit_ok && timer_audit_ok ? "COMMIT" : "ROLLBACK")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_record_event(
    VjWorkflowStateStore* store, uint64_t event_id, const char* instance_id,
    const char* event_key,
    const uint8_t* payload, size_t payload_size) {
    if (store == nullptr || event_id == 0 || instance_id == nullptr || instance_id[0] == '\0' ||
        event_key == nullptr || event_key[0] == '\0' ||
        payload_size > static_cast<size_t>(INT_MAX) ||
        (payload_size != 0 && payload == nullptr) || !execute(store->database, "BEGIN IMMEDIATE")) {
        return false;
    }
    sqlite3_stmt* delivery = nullptr;
    const bool delivery_inserted = sqlite3_prepare_v2(
        store->database,
        "INSERT INTO workflow_event_delivery_ids(event_id,instance_id,event_key,payload,created_unix_ms) "
        "VALUES(?,?,?,?,?) ON CONFLICT(event_id) DO NOTHING",
        -1, &delivery, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(delivery, 1, static_cast<sqlite3_int64>(event_id)) == SQLITE_OK &&
        bind_text(delivery, 2, instance_id) && bind_text(delivery, 3, event_key) &&
        sqlite3_bind_blob(delivery, 4, payload, static_cast<int>(payload_size), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int64(delivery, 5, 0) == SQLITE_OK && sqlite3_step(delivery) == SQLITE_DONE;
    const int delivery_changes = delivery_inserted ? sqlite3_changes(store->database) : 0;
    sqlite3_finalize(delivery);
    if (!delivery_inserted) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    if (delivery_changes == 0) {
        sqlite3_stmt* duplicate = nullptr;
        const bool same_delivery = sqlite3_prepare_v2(
            store->database,
            "SELECT 1 FROM workflow_event_delivery_ids WHERE event_id=? AND instance_id=? "
            "AND event_key=? AND payload=?",
            -1, &duplicate, nullptr) == SQLITE_OK &&
            sqlite3_bind_int64(duplicate, 1, static_cast<sqlite3_int64>(event_id)) == SQLITE_OK &&
            bind_text(duplicate, 2, instance_id) && bind_text(duplicate, 3, event_key) &&
            sqlite3_bind_blob(duplicate, 4, payload, static_cast<int>(payload_size), SQLITE_TRANSIENT) == SQLITE_OK &&
            sqlite3_step(duplicate) == SQLITE_ROW;
        sqlite3_finalize(duplicate);
        if (!same_delivery || !execute(store->database, "COMMIT")) {
            execute(store->database, "ROLLBACK");
            return false;
        }
        return true;
    }
    sqlite3_stmt* statement = nullptr;
    const bool event_inserted = sqlite3_prepare_v2(
        store->database,
        "INSERT INTO workflow_events(event_id,instance_id,event_key,payload,created_unix_ms) VALUES(?,?,?,?,?)",
        -1, &statement, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 1, static_cast<sqlite3_int64>(event_id)) == SQLITE_OK &&
        bind_text(statement, 2, instance_id) && bind_text(statement, 3, event_key) &&
        sqlite3_bind_blob(statement, 4, payload, static_cast<int>(payload_size), SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_bind_int64(statement, 5, 0) == SQLITE_OK && sqlite3_step(statement) == SQLITE_DONE;
    sqlite3_finalize(statement);
    if (!event_inserted || !execute(store->database, "COMMIT")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}

bool vj_workflow_state_store_claim_event_for_instance(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    uint64_t now_unix_ms, uint64_t lease_duration_ms,
    VjWorkflowDurableEventClaim* out_claim) {
    if (store == nullptr || instance_id == nullptr || instance_id[0] == '\0' ||
        event_key == nullptr || event_key[0] == '\0' || out_claim == nullptr ||
        lease_duration_ms == 0 || now_unix_ms > UINT64_MAX - lease_duration_ms ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    const bool expired = execute(store->database,
        ("UPDATE workflow_events SET claim_token=NULL,lease_expires_unix_ms=NULL "
         "WHERE lease_expires_unix_ms IS NOT NULL AND lease_expires_unix_ms <= " +
         std::to_string(now_unix_ms)).c_str());
    sqlite3_stmt* select = nullptr;
    const bool prepared = expired && sqlite3_prepare_v2(
        store->database,
        "SELECT e.event_id,s.operation_id,s.suspension_id,s.generation,i.generation FROM workflow_events e "
        "JOIN workflow_event_subscriptions s ON s.instance_id=e.instance_id "
        "JOIN workflow_instances i ON i.instance_id=e.instance_id "
        "AND s.instance_id=? AND s.event_key=e.event_key "
        "WHERE e.instance_id=? AND e.event_key=? AND e.claim_token IS NULL "
        "ORDER BY e.event_id LIMIT 1",
        -1, &select, nullptr) == SQLITE_OK && bind_text(select, 1, instance_id) &&
        bind_text(select, 2, instance_id) && bind_text(select, 3, event_key);
    const bool found = prepared && sqlite3_step(select) == SQLITE_ROW &&
        sqlite3_column_int64(select, 3) == sqlite3_column_int64(select, 4);
    const uint64_t event_id = found ? static_cast<uint64_t>(sqlite3_column_int64(select, 0)) : 0;
    const VjWorkflowOperationId operation_id = found
        ? static_cast<VjWorkflowOperationId>(sqlite3_column_int64(select, 1))
        : VJ_WORKFLOW_INVALID_ID;
    const uint64_t suspension_id = found ? static_cast<uint64_t>(sqlite3_column_int64(select, 2)) : 0;
    sqlite3_finalize(select);
    sqlite3_stmt* sequence = nullptr;
    const bool sequence_ok = found && sqlite3_prepare_v2(
        store->database, "INSERT INTO workflow_event_claim_sequence DEFAULT VALUES", -1,
        &sequence, nullptr) == SQLITE_OK && sqlite3_step(sequence) == SQLITE_DONE;
    const uint64_t claim_token = sequence_ok
        ? static_cast<uint64_t>(sqlite3_last_insert_rowid(store->database)) : 0;
    sqlite3_finalize(sequence);
    sqlite3_stmt* update = nullptr;
    const bool updated = sequence_ok && sqlite3_prepare_v2(
        store->database,
        "UPDATE workflow_events SET claim_token=?,lease_expires_unix_ms=? WHERE event_id=? AND claim_token IS NULL",
        -1, &update, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(update, 1, static_cast<sqlite3_int64>(claim_token)) == SQLITE_OK &&
        sqlite3_bind_int64(update, 2, static_cast<sqlite3_int64>(now_unix_ms + lease_duration_ms)) == SQLITE_OK &&
        sqlite3_bind_int64(update, 3, static_cast<sqlite3_int64>(event_id)) == SQLITE_OK &&
        sqlite3_step(update) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(update);
    uint64_t generation = 0;
    const bool audit_ok = updated && instance_generation(store, instance_id, &generation) &&
        append_audit_record(store, instance_id, generation, VJ_WORKFLOW_AUDIT_EVENT_CLAIMED,
                            operation_id);
    if (!audit_ok || !execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    *out_claim = VjWorkflowDurableEventClaim{event_id, claim_token, operation_id, suspension_id};
    return true;
}

bool vj_workflow_state_store_complete_event_claim(
    VjWorkflowStateStore* store, const char* instance_id, const char* event_key,
    const VjWorkflowDurableEventClaim* claim, VjWorkflowRuntimeStatus status,
    uint64_t generation) {
    if (store == nullptr || instance_id == nullptr || event_key == nullptr || claim == nullptr ||
        claim->event_id == 0 || claim->claim_token == 0 || generation == 0 ||
        (status != VJ_WORKFLOW_RUNTIME_SUCCEEDED && status != VJ_WORKFLOW_RUNTIME_CANCELLED &&
         status != VJ_WORKFLOW_RUNTIME_FAILED) ||
        !execute(store->database, "BEGIN IMMEDIATE")) return false;
    sqlite3_stmt* event = nullptr;
    const bool deleted = sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_events WHERE event_id=? AND claim_token=? AND instance_id=? AND event_key=?",
        -1, &event, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(event, 1, static_cast<sqlite3_int64>(claim->event_id)) == SQLITE_OK &&
        sqlite3_bind_int64(event, 2, static_cast<sqlite3_int64>(claim->claim_token)) == SQLITE_OK &&
        bind_text(event, 3, instance_id) && bind_text(event, 4, event_key) &&
        sqlite3_step(event) == SQLITE_DONE &&
        sqlite3_changes(store->database) == 1;
    sqlite3_finalize(event);
    sqlite3_stmt* timer_claims = nullptr;
    const bool timer_claims_deleted = deleted && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_timer_claims WHERE instance_id=? AND timer_id IN "
        "(SELECT timer_id FROM workflow_timers WHERE instance_id=? AND operation_id=? AND suspension_id=?)",
        -1, &timer_claims, nullptr) == SQLITE_OK && bind_text(timer_claims, 1, instance_id) &&
        bind_text(timer_claims, 2, instance_id) &&
        sqlite3_bind_int64(timer_claims, 3, static_cast<sqlite3_int64>(claim->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(timer_claims, 4, static_cast<sqlite3_int64>(claim->suspension_id)) == SQLITE_OK &&
        sqlite3_step(timer_claims) == SQLITE_DONE;
    sqlite3_finalize(timer_claims);
    sqlite3_stmt* timers = nullptr;
    const bool timers_deleted = timer_claims_deleted && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_timers WHERE instance_id=? AND operation_id=? AND suspension_id=?",
        -1, &timers, nullptr) == SQLITE_OK && bind_text(timers, 1, instance_id) &&
        sqlite3_bind_int64(timers, 2, static_cast<sqlite3_int64>(claim->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(timers, 3, static_cast<sqlite3_int64>(claim->suspension_id)) == SQLITE_OK &&
        sqlite3_step(timers) == SQLITE_DONE;
    sqlite3_finalize(timers);
    sqlite3_stmt* subscription = nullptr;
    const bool subscription_deleted = timers_deleted && sqlite3_prepare_v2(
        store->database,
        "DELETE FROM workflow_event_subscriptions WHERE instance_id=? AND event_key=? AND operation_id=? AND suspension_id=?",
        -1, &subscription, nullptr) == SQLITE_OK && bind_text(subscription, 1, instance_id) &&
        bind_text(subscription, 2, event_key) &&
        sqlite3_bind_int64(subscription, 3, static_cast<sqlite3_int64>(claim->operation_id)) == SQLITE_OK &&
        sqlite3_bind_int64(subscription, 4, static_cast<sqlite3_int64>(claim->suspension_id)) == SQLITE_OK &&
        sqlite3_step(subscription) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(subscription);
    sqlite3_stmt* snapshot = nullptr;
    const bool snapshot_deleted = subscription_deleted && sqlite3_prepare_v2(
        store->database, "DELETE FROM workflow_runtime_snapshots WHERE instance_id=?",
        -1, &snapshot, nullptr) == SQLITE_OK && bind_text(snapshot, 1, instance_id) &&
        sqlite3_step(snapshot) == SQLITE_DONE && sqlite3_changes(store->database) == 1;
    sqlite3_finalize(snapshot);
    sqlite3_stmt* instance = nullptr;
    const bool instance_updated = snapshot_deleted && sqlite3_prepare_v2(
        store->database, "UPDATE workflow_instances SET status=?,generation=? WHERE instance_id=? AND generation=?",
        -1, &instance, nullptr) == SQLITE_OK &&
        sqlite3_bind_int(instance, 1, static_cast<int>(status)) == SQLITE_OK &&
        sqlite3_bind_int64(instance, 2, static_cast<sqlite3_int64>(generation)) == SQLITE_OK &&
        bind_text(instance, 3, instance_id) &&
        sqlite3_bind_int64(instance, 4, static_cast<sqlite3_int64>(generation - 1)) == SQLITE_OK &&
        sqlite3_step(instance) == SQLITE_DONE &&
        sqlite3_changes(store->database) == 1;
    sqlite3_finalize(instance);
    const bool audit_ok = instance_updated &&
        append_audit_record(store, instance_id, generation, VJ_WORKFLOW_AUDIT_EVENT_COMPLETED,
                            claim->operation_id);
    if (!audit_ok || !execute(store->database, audit_ok ? "COMMIT" : "ROLLBACK")) {
        execute(store->database, "ROLLBACK");
        return false;
    }
    return true;
}
// NOLINTEND(performance-no-int-to-ptr)
