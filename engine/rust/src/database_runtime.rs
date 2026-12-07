//! SQLite operations hosted on the shared process Tokio runtime.

use std::collections::HashMap;
use std::sync::{Arc, Mutex as StdMutex};
use std::time::Duration;

use sqlx::Transaction;
use sqlx::pool::PoolConnection;
use sqlx::sqlite::{
    Sqlite, SqliteConnectOptions, SqliteJournalMode, SqlitePool, SqlitePoolOptions, SqliteRow,
    SqliteSynchronous,
};
use sqlx::{AssertSqlSafe, Row, TypeInfo, ValueRef};
use tokio::sync::{Mutex, Notify, RwLock};

use crate::execution::{HostValue, WeakCancellationScope};
use crate::types::ExternalNominalType;

pub(crate) type Pools = Arc<RwLock<HashMap<i64, Arc<DatabasePool>>>>;

pub(crate) struct DatabasePool {
    pool: SqlitePool,
    lifecycle: StdMutex<DatabaseLifecycle>,
    idle: Notify,
}

#[derive(Default)]
struct DatabaseLifecycle {
    closing: bool,
    active_operations: usize,
    revision_observer: Option<revision_observer::Observer>,
}

struct OperationLease {
    database: Arc<DatabasePool>,
}

impl Drop for OperationLease {
    fn drop(&mut self) {
        let mut lifecycle = self
            .database
            .lifecycle
            .lock()
            .unwrap_or_else(|error| error.into_inner());
        lifecycle.active_operations -= 1;
        if lifecycle.closing && lifecycle.active_operations == 0 {
            self.database.idle.notify_one();
        }
    }
}

#[derive(Clone)]
pub(crate) struct PoolOperation {
    database: Arc<DatabasePool>,
    pool: SqlitePool,
    _lease: Arc<OperationLease>,
}

impl DatabasePool {
    fn admit(self: &Arc<Self>) -> Result<PoolOperation, String> {
        let mut lifecycle = self
            .lifecycle
            .lock()
            .unwrap_or_else(|error| error.into_inner());
        if lifecycle.closing {
            return Err("SQLite database admission is closed".to_owned());
        }
        lifecycle.active_operations += 1;
        drop(lifecycle);
        Ok(PoolOperation {
            database: self.clone(),
            pool: self.pool.clone(),
            _lease: Arc::new(OperationLease {
                database: self.clone(),
            }),
        })
    }

    fn is_closing(&self) -> bool {
        self.lifecycle
            .lock()
            .unwrap_or_else(|error| error.into_inner())
            .closing
    }

    fn begin_close(&self) {
        self.lifecycle
            .lock()
            .unwrap_or_else(|error| error.into_inner())
            .closing = true;
    }

    async fn wait_until_idle(&self) {
        loop {
            let notified = self.idle.notified();
            if self
                .lifecycle
                .lock()
                .unwrap_or_else(|error| error.into_inner())
                .active_operations
                == 0
            {
                return;
            }
            notified.await;
        }
    }
}

impl PoolOperation {
    pub(crate) fn database(&self) -> Arc<DatabasePool> {
        self.database.clone()
    }
}

pub(crate) struct TransactionEntry {
    database: Arc<DatabasePool>,
    transaction: Transaction<'static, Sqlite>,
    owner_scope: Option<WeakCancellationScope>,
}

pub(crate) type Transactions = Arc<Mutex<HashMap<i64, TransactionEntry>>>;
pub(crate) type TransactionAdmissionIndex = Arc<StdMutex<HashMap<i64, Arc<DatabasePool>>>>;

pub(crate) fn indexed_transaction_admission(
    index: &TransactionAdmissionIndex,
    token: i64,
) -> Result<PoolOperation, String> {
    let database = index
        .lock()
        .unwrap_or_else(|error| error.into_inner())
        .get(&token)
        .cloned()
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    database.admit()
}

pub(crate) fn remember_transaction_database(
    index: &TransactionAdmissionIndex,
    token: i64,
    database: Arc<DatabasePool>,
) {
    index
        .lock()
        .unwrap_or_else(|error| error.into_inner())
        .insert(token, database);
}

pub(crate) fn forget_transaction_database(index: &TransactionAdmissionIndex, token: i64) {
    index
        .lock()
        .unwrap_or_else(|error| error.into_inner())
        .remove(&token);
}

pub(crate) fn forget_database_transactions(
    index: &TransactionAdmissionIndex,
    database: &Arc<DatabasePool>,
) {
    index
        .lock()
        .unwrap_or_else(|error| error.into_inner())
        .retain(|_, owner| !Arc::ptr_eq(owner, database));
}

pub(crate) async fn prune_transaction_admission_index(
    index: &TransactionAdmissionIndex,
    transactions: &Transactions,
) {
    let live = transactions
        .lock()
        .await
        .keys()
        .copied()
        .collect::<std::collections::HashSet<_>>();
    index
        .lock()
        .unwrap_or_else(|error| error.into_inner())
        .retain(|token, _| live.contains(token));
}

// The Database capability is shared by concurrent HTTP handlers.  A pool
// smaller than the runtime's logical connection/worker capacity turns normal
// burst concurrency into host-level "no available connection" failures,
// bypassing the API's response-policy boundary. Keep this bound aligned with
// the native database handle capacity instead of hiding a smaller limit here.
const DEFAULT_SQLITE_MAX_CONNECTIONS: u32 = 8;
const SQLITE_BUSY_TIMEOUT_MILLISECONDS: u32 = 5_000;

// Each SQLx SQLite connection owns a thread. Keep the pool proportional to the
// per-process HTTP worker allocation while retaining two file connections for
// overlapping database work; in-memory databases remain single-connection.
fn sqlite_max_connections(filename: &str) -> u32 {
    if filename == ":memory:" {
        return 1;
    }
    std::env::var("VJ_HTTP_EXECUTION_WORKERS")
        .ok()
        .and_then(|value| value.parse::<u32>().ok())
        .filter(|workers| (1..=4).contains(workers))
        .map(|workers| workers.max(2))
        .unwrap_or(DEFAULT_SQLITE_MAX_CONNECTIONS)
}

pub(crate) async fn open(pools: &Pools, token: i64, url: String) -> Result<HostValue, String> {
    let filename = sqlite_filename(&url)?;
    let max_connections = sqlite_max_connections(&filename);
    let options = SqliteConnectOptions::new()
        .filename(filename)
        .create_if_missing(true)
        .journal_mode(SqliteJournalMode::Delete)
        .synchronous(SqliteSynchronous::Full)
        .foreign_keys(true)
        .busy_timeout(Duration::from_millis(u64::from(
            SQLITE_BUSY_TIMEOUT_MILLISECONDS,
        )));
    let pool = SqlitePoolOptions::new()
        .max_connections(max_connections)
        .test_before_acquire(false)
        .connect_with(options)
        .await
        .map_err(|error| format!("could not open SQLite database: {error}"))?;
    pools.write().await.insert(
        token,
        Arc::new(DatabasePool {
            pool,
            lifecycle: StdMutex::new(DatabaseLifecycle {
                revision_observer: revision_observer::Observer::open(filename),
                ..DatabaseLifecycle::default()
            }),
            idle: Notify::new(),
        }),
    );
    Ok(HostValue::Struct {
        nominal: database_key(),
        fields: vec![("token".to_owned(), HostValue::Integer(token))],
    })
}

pub(crate) fn observe_revision(pools: &Pools, token: i64) -> Option<i64> {
    let pools = pools.try_read().ok()?;
    let database = pools.get(&token)?;
    let mut lifecycle = database.lifecycle.try_lock().ok()?;
    if lifecycle.closing {
        return None;
    }
    lifecycle.revision_observer.as_mut()?.read()
}

#[allow(unsafe_code)]
mod revision_observer {
    use libsqlite3_sys as sqlite;
    use std::ffi::CString;
    use std::ptr;

    pub(super) struct Observer {
        connection: *mut sqlite::sqlite3,
        statement: *mut sqlite::sqlite3_stmt,
    }

    // The DatabaseLifecycle mutex owns every access. The handle never enters
    // the pool, and exclusive ownership can move between execution threads.
    unsafe impl Send for Observer {}

    impl Observer {
        pub(super) fn open(filename: &str) -> Option<Self> {
            if filename == ":memory:" {
                return None;
            }
            let filename = CString::new(filename).ok()?;
            let mut observer = Self {
                connection: ptr::null_mut(),
                statement: ptr::null_mut(),
            };
            // The observer opens read-only and SQLite's default busy timeout is zero.
            if unsafe {
                sqlite::sqlite3_open_v2(
                    filename.as_ptr(),
                    &mut observer.connection,
                    sqlite::SQLITE_OPEN_READONLY | sqlite::SQLITE_OPEN_NOMUTEX,
                    ptr::null(),
                )
            } != sqlite::SQLITE_OK
            {
                return None;
            }
            if unsafe {
                sqlite::sqlite3_prepare_v2(
                    observer.connection,
                    c"PRAGMA main.data_version".as_ptr(),
                    -1,
                    &mut observer.statement,
                    ptr::null_mut(),
                )
            } != sqlite::SQLITE_OK
            {
                return None;
            }
            Some(observer)
        }

        pub(super) fn read(&mut self) -> Option<i64> {
            let token = (unsafe { sqlite::sqlite3_step(self.statement) } == sqlite::SQLITE_ROW)
                .then(|| unsafe { sqlite::sqlite3_column_int64(self.statement, 0) });
            if unsafe { sqlite::sqlite3_reset(self.statement) } == sqlite::SQLITE_OK {
                token
            } else {
                None
            }
        }
    }

    impl Drop for Observer {
        fn drop(&mut self) {
            unsafe {
                sqlite::sqlite3_finalize(self.statement);
                sqlite::sqlite3_close(self.connection);
            }
        }
    }
}

fn sqlite_filename(url: &str) -> Result<&str, String> {
    let filename = url
        .strip_prefix("sqlite:")
        .ok_or_else(|| "Database URL must use the sqlite: scheme".to_owned())?;
    if filename.is_empty() || filename.contains('\0') {
        return Err("Database URL must name a nonempty SQLite database without NUL".to_owned());
    }
    Ok(filename)
}

#[cfg(test)]
pub(crate) async fn query(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    query_with_scope(pools, token, sql, parameters, None).await
}

pub(crate) async fn query_with_scope(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_pool_operation(pools, token).await;
    query_with_admission(admission, sql, parameters, scope).await
}

pub(crate) async fn query_with_admission(
    admission: Result<PoolOperation, String>,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let operation = admission?;
    let pool = &operation.pool;
    let connection = acquire_with_scope(pool, scope.as_ref(), "query").await?;
    let parameters = parameters
        .into_iter()
        .map(raw_query_parameter)
        .collect::<Result<Vec<_>, _>>()?;
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        return Err("SQLite query was cancelled before execution".to_owned());
    }
    let query_scope = scope.clone();
    tokio::spawn(async move {
        // Keep admission and connection ownership until SQLx finishes the queued command,
        // even if the request future stops awaiting its result.
        let _operation = operation;
        let mut query_connection = connection;
        let cancellation_scope = query_scope.clone();
        let outcome = query_connection
            .run_on_worker(move |handle| {
                Ok(sqlite_batch::query_with_request_lifecycle(
                    handle,
                    &sql,
                    &parameters,
                    query_scope.as_ref(),
                ))
            })
            .await;
        let (rows, reusable) = match outcome {
            Ok(outcome) => outcome,
            Err(error) => (Err(format!("SQLite query worker failed: {error}")), false),
        };
        if !reusable {
            let _ = query_connection.close().await;
        }
        if cancellation_scope
            .as_ref()
            .is_some_and(WeakCancellationScope::is_cancelled)
            && rows.is_err()
        {
            return Err("SQLite query was cancelled".to_owned());
        }
        rows
    })
    .await
    .map_err(|error| format!("SQLite query worker failed: {error}"))?
}

pub(crate) async fn query_sync(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    let (pool, _operation) = get_admitted_pool(pools, token).await?;
    let mut connection = pool
        .acquire()
        .await
        .map_err(|error| format!("SQLite synchronous query connection failed: {error}"))?;
    let mut busy_handler = None;
    if let Err(error) = clear_cancellation_handlers(&mut connection, &mut busy_handler).await {
        let _ = connection.close().await;
        return Err(error);
    }
    if let Err(error) = sqlx::query("PRAGMA query_only = ON")
        .execute(&mut *connection)
        .await
    {
        let _ = connection.close().await;
        return Err(format!(
            "SQLite could not enable read-only query mode: {error}"
        ));
    }
    if let Err(error) = set_request_sql_authorizer(&mut connection, true).await {
        let _ = connection.close().await;
        return Err(error);
    }

    let query_result = async {
        let mut statement = sqlx::query(AssertSqlSafe(&*sql));
        for parameter in parameters {
            statement = bind_parameter(statement, parameter)?;
        }
        statement_returns_rows(&mut connection, &sql).await?;
        let rows = statement
            .fetch_all(&mut *connection)
            .await
            .map_err(|error| format!("SQLite synchronous query failed: {error}"))?;
        rows_to_host_value(&rows)
    }
    .await;
    let authorization_reset = set_request_sql_authorizer(&mut connection, false).await;
    if let Err(error) = authorization_reset {
        let _ = connection.close().await;
        return Err(error);
    }
    let reset_result = sqlx::query("PRAGMA query_only = OFF")
        .execute(&mut *connection)
        .await
        .map_err(|error| format!("SQLite could not restore query mode: {error}"));
    if let Err(error) = reset_result {
        let _ = connection.close().await;
        return Err(error);
    }
    query_result
}

pub(crate) async fn execute_batch_or_null(
    pools: &Pools,
    token: i64,
    batch: Vec<(String, Vec<HostValue>)>,
    scope: WeakCancellationScope,
) -> HostValue {
    let admission = admit_pool_operation(pools, token).await;
    execute_batch_with_admission(admission, batch, scope).await
}

pub(crate) async fn execute_batch_with_admission(
    admission: Result<PoolOperation, String>,
    batch: Vec<(String, Vec<HostValue>)>,
    scope: WeakCancellationScope,
) -> HostValue {
    if scope.is_cancelled() || batch.is_empty() || batch.iter().any(|(sql, _)| sql.is_empty()) {
        return HostValue::Null;
    }
    let Ok(operation) = admission else {
        return HostValue::Null;
    };
    let pool = &operation.pool;
    let Ok(mut connection) = acquire_with_scope(&pool, Some(&scope), "batch execute").await else {
        return HostValue::Null;
    };
    let execution = {
        let Ok(mut handle) = connection.lock_handle().await else {
            return HostValue::Null;
        };
        // The raw SQLite guard owns the handle until every statement, rollback,
        // cancellation-handler reset, and authorizer reset is finished.
        sqlite_batch::execute(&mut handle, &batch, &scope)
    };
    if !execution.connection_reusable {
        let _ = connection.close().await;
    }
    if execution.committed {
        HostValue::Integer(0)
    } else {
        HostValue::Null
    }
}

#[allow(unsafe_code)]
mod sqlite_batch {
    use std::ffi::{CStr, CString, c_int, c_void};
    use std::ptr;
    use std::sync::Arc;

    use libsqlite3_sys as sqlite;

    use crate::execution::{HostValue, WeakCancellationScope};

    struct CancellationContext {
        scope: WeakCancellationScope,
        busy_sleep_milliseconds: std::sync::atomic::AtomicU64,
    }

    pub(super) struct Execution {
        pub committed: bool,
        pub connection_reusable: bool,
    }

    pub(super) fn execute(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        batch: &[(String, Vec<HostValue>)],
        scope: &WeakCancellationScope,
    ) -> Execution {
        let database = handle.as_raw_handle().as_ptr();
        if scope.is_cancelled() {
            return Execution {
                committed: false,
                connection_reusable: true,
            };
        }
        let mut context = Box::new(CancellationContext {
            scope: scope.clone(),
            busy_sleep_milliseconds: std::sync::atomic::AtomicU64::new(0),
        });
        let context_ptr = (&mut *context as *mut CancellationContext).cast::<c_void>();
        let mut cancellation_handlers =
            match SqliteCancellationHandlers::install(database, context_ptr) {
                Ok(handlers) => handlers,
                Err(()) => {
                    return Execution {
                        committed: false,
                        connection_reusable: false,
                    };
                }
            };
        if unsafe { exec(database, "BEGIN IMMEDIATE") }.is_err() {
            let handlers_cleared = cancellation_handlers.clear().is_ok();
            return Execution {
                committed: false,
                connection_reusable: handlers_cleared,
            };
        }
        let outcome = batch.iter().try_for_each(|(sql, parameters)| {
            if scope.is_cancelled() {
                return Err(());
            }
            if set_request_authorizer(handle, true, is_alter_table_statement(sql)).is_err() {
                return Err(());
            }
            unsafe { execute_statement(database, sql, parameters) }
        });
        if set_request_authorizer(handle, false, false).is_err() {
            let _ = cancellation_handlers.clear();
            let _ = unsafe { exec(database, "ROLLBACK") };
            return Execution {
                committed: false,
                connection_reusable: false,
            };
        }
        if outcome.is_err() || scope.is_cancelled() {
            let handlers_cleared = cancellation_handlers.clear().is_ok();
            let rolled_back = unsafe { exec(database, "ROLLBACK") }.is_ok();
            return Execution {
                committed: false,
                connection_reusable: handlers_cleared && rolled_back,
            };
        }
        if unsafe { exec(database, "COMMIT") }.is_ok() {
            let handlers_cleared = cancellation_handlers.clear().is_ok();
            Execution {
                committed: true,
                connection_reusable: handlers_cleared,
            }
        } else {
            let handlers_cleared = cancellation_handlers.clear().is_ok();
            let rolled_back = unsafe { exec(database, "ROLLBACK") }.is_ok();
            Execution {
                committed: false,
                connection_reusable: handlers_cleared && rolled_back,
            }
        }
    }

    struct SqliteCancellationHandlers {
        database: *mut sqlite::sqlite3,
        active: bool,
    }

    pub(super) struct SqliteBusyCancellationHandler {
        database: usize,
        _context: Arc<CancellationContext>,
        active: bool,
    }

    impl SqliteBusyCancellationHandler {
        pub(super) fn install(
            handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
            scope: WeakCancellationScope,
        ) -> Result<Self, ()> {
            let database = handle.as_raw_handle().as_ptr();
            let context = Arc::new(CancellationContext {
                scope,
                busy_sleep_milliseconds: std::sync::atomic::AtomicU64::new(0),
            });
            let context_ptr = Arc::as_ptr(&context).cast_mut().cast::<c_void>();
            let status = unsafe {
                sqlite::sqlite3_busy_handler(database, Some(cancellable_busy), context_ptr)
            };
            if status == sqlite::SQLITE_OK {
                let progress_context = context.clone();
                handle.set_progress_handler(1_000, move || !progress_context.scope.is_cancelled());
                Ok(Self {
                    database: database as usize,
                    _context: context,
                    active: true,
                })
            } else {
                Err(())
            }
        }

        pub(super) fn clear(
            &mut self,
            handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        ) -> Result<(), ()> {
            if !self.active {
                return Ok(());
            }
            if handle.as_raw_handle().as_ptr() as usize != self.database {
                return Err(());
            }
            let status = unsafe {
                sqlite::sqlite3_busy_timeout(
                    self.database as *mut sqlite::sqlite3,
                    super::SQLITE_BUSY_TIMEOUT_MILLISECONDS as c_int,
                )
            };
            if status == sqlite::SQLITE_OK {
                self.active = false;
                Ok(())
            } else {
                Err(())
            }
        }
    }

    pub(super) fn restore_busy_timeout(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
    ) -> Result<(), ()> {
        let status = unsafe {
            sqlite::sqlite3_busy_timeout(
                handle.as_raw_handle().as_ptr(),
                super::SQLITE_BUSY_TIMEOUT_MILLISECONDS as c_int,
            )
        };
        if status == sqlite::SQLITE_OK {
            Ok(())
        } else {
            Err(())
        }
    }

    pub(super) fn clear_cancellation_handlers(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        busy_handler: &mut Option<SqliteBusyCancellationHandler>,
    ) -> Result<(), String> {
        if let Some(handler) = busy_handler.as_mut() {
            handler
                .clear(handle)
                .map_err(|_| "SQLite could not restore its busy timeout".to_owned())?;
        } else {
            restore_busy_timeout(handle)
                .map_err(|_| "SQLite could not restore its busy timeout".to_owned())?;
        }
        handle.remove_progress_handler();
        *busy_handler = None;
        Ok(())
    }

    impl SqliteCancellationHandlers {
        fn install(database: *mut sqlite::sqlite3, context: *mut c_void) -> Result<Self, ()> {
            let status =
                unsafe { sqlite::sqlite3_busy_handler(database, Some(cancellable_busy), context) };
            if status != sqlite::SQLITE_OK {
                return Err(());
            }
            unsafe {
                sqlite::sqlite3_progress_handler(
                    database,
                    1_000,
                    Some(cancellable_progress),
                    context,
                );
            }
            Ok(Self {
                database,
                active: true,
            })
        }

        fn clear(&mut self) -> Result<(), ()> {
            if !self.active {
                return Ok(());
            }
            unsafe {
                sqlite::sqlite3_progress_handler(self.database, 0, None, ptr::null_mut());
            }
            let status = unsafe {
                sqlite::sqlite3_busy_timeout(
                    self.database,
                    super::SQLITE_BUSY_TIMEOUT_MILLISECONDS as c_int,
                )
            };
            if status == sqlite::SQLITE_OK {
                self.active = false;
                Ok(())
            } else {
                Err(())
            }
        }
    }

    impl Drop for SqliteCancellationHandlers {
        fn drop(&mut self) {
            let _ = self.clear();
        }
    }

    unsafe extern "C" fn cancellable_progress(context: *mut c_void) -> c_int {
        let context = unsafe { &*context.cast::<CancellationContext>() };
        if context.scope.is_cancelled() { 1 } else { 0 }
    }

    unsafe extern "C" fn cancellable_busy(context: *mut c_void, previous_calls: c_int) -> c_int {
        let context = unsafe { &*context.cast::<CancellationContext>() };
        if previous_calls == 0 {
            context
                .busy_sleep_milliseconds
                .store(0, std::sync::atomic::Ordering::Relaxed);
        }
        if context.scope.is_cancelled()
            || context
                .busy_sleep_milliseconds
                .load(std::sync::atomic::Ordering::Relaxed)
                >= u64::from(super::SQLITE_BUSY_TIMEOUT_MILLISECONDS)
        {
            return 0;
        }
        let remaining = u64::from(super::SQLITE_BUSY_TIMEOUT_MILLISECONDS)
            - context
                .busy_sleep_milliseconds
                .load(std::sync::atomic::Ordering::Relaxed);
        let delay = remaining.min(1 + u64::try_from(previous_calls.clamp(0, 9)).unwrap_or(0));
        let delay_milliseconds = c_int::try_from(delay).unwrap_or(c_int::MAX);
        let slept = unsafe { sqlite::sqlite3_sleep(delay_milliseconds) };
        context.busy_sleep_milliseconds.fetch_add(
            delay.max(u64::try_from(slept.max(0)).unwrap_or(0)),
            std::sync::atomic::Ordering::Relaxed,
        );
        if context.scope.is_cancelled() { 0 } else { 1 }
    }

    pub(super) fn set_request_authorizer(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        enabled: bool,
        allow_internal_quick_check: bool,
    ) -> Result<(), ()> {
        let mode = if !enabled {
            sqlx::sqlite::RequestAuthorizationMode::Disabled
        } else if allow_internal_quick_check {
            sqlx::sqlite::RequestAuthorizationMode::RestrictedAllowQuickCheck
        } else {
            sqlx::sqlite::RequestAuthorizationMode::Restricted
        };
        handle.set_request_authorization_mode(mode).map_err(|_| ())
    }

    pub(super) fn statement_returns_rows(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        sql: &str,
    ) -> Result<bool, ()> {
        if sql.is_empty() || sql.as_bytes().contains(&0) {
            return Err(());
        }
        let Ok(sql) = CString::new(sql) else {
            return Err(());
        };
        let database = handle.as_raw_handle().as_ptr();
        let mut statement = ptr::null_mut();
        let mut tail = ptr::null();
        let status = unsafe {
            sqlite::sqlite3_prepare_v3(database, sql.as_ptr(), -1, 0, &mut statement, &mut tail)
        };
        if status != sqlite::SQLITE_OK {
            if !statement.is_null() {
                unsafe {
                    sqlite::sqlite3_finalize(statement);
                }
            }
            return Ok(false);
        }
        if statement.is_null() {
            return Err(());
        }
        let returns_rows = unsafe { sqlite::sqlite3_column_count(statement) != 0 };
        let single_statement =
            !tail.is_null() && trailing_sql_is_trivia(unsafe { CStr::from_ptr(tail) }.to_bytes());
        let finalized = unsafe { sqlite::sqlite3_finalize(statement) };
        if finalized == sqlite::SQLITE_OK && single_statement {
            Ok(returns_rows)
        } else {
            Err(())
        }
    }

    pub(super) fn query_with_request_lifecycle(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        sql: &str,
        parameters: &[HostValue],
        scope: Option<&WeakCancellationScope>,
    ) -> (Result<HostValue, String>, bool) {
        let mut busy_handler = None;
        if let Err(error) = clear_cancellation_handlers(handle, &mut busy_handler) {
            return (Err(error), false);
        }
        if let Some(scope) = scope {
            match SqliteBusyCancellationHandler::install(handle, scope.clone()) {
                Ok(handler) => busy_handler = Some(handler),
                Err(()) => {
                    return match clear_cancellation_handlers(handle, &mut busy_handler) {
                        Ok(()) => (
                            Err("SQLite could not install its cancellation busy handler".to_owned()),
                            false,
                        ),
                        Err(error) => (Err(error), false),
                    };
                }
            }
        }
        if set_request_authorizer(handle, true, false).is_err() {
            return match clear_cancellation_handlers(handle, &mut busy_handler) {
                Ok(()) => (
                    Err("SQLite request SQL authorizer could not be updated".to_owned()),
                    false,
                ),
                Err(error) => (Err(error), false),
            };
        }
        let result = query(handle, sql, parameters, scope);
        let authorizer_reset = set_request_authorizer(handle, false, false);
        let cancellation_reset = clear_cancellation_handlers(handle, &mut busy_handler);
        if let Err(error) = cancellation_reset {
            return (Err(error), false);
        }
        if authorizer_reset.is_err() {
            return (
                Err("SQLite request SQL authorizer could not be updated".to_owned()),
                false,
            );
        }
        (result, true)
    }

    pub(super) fn query(
        handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>,
        sql: &str,
        parameters: &[HostValue],
        scope: Option<&WeakCancellationScope>,
    ) -> Result<HostValue, String> {
        let contract_error = "SQLite SQL must be nonempty, NUL-free, and contain one statement with valid trailing trivia";
        if sql.is_empty() || sql.as_bytes().contains(&0) {
            return Err(contract_error.to_owned());
        }
        handle
            .with_cached_statement(sql, |statement| {
                if !statement.prepare_single()? {
                    return Err(sqlx::Error::Protocol(contract_error.to_owned()));
                }
                let parameter_count = statement.parameter_count()?;
                if parameter_count != parameters.len() {
                    return Err(sqlx::Error::Protocol(format!(
                        "SQLite query expected {parameter_count} parameters but received {}",
                        parameters.len()
                    )));
                }
                for (index, value) in parameters.iter().enumerate() {
                    let value = match value {
                        HostValue::Null => sqlx::sqlite::CachedSqliteBindValue::Null,
                        HostValue::Boolean(value) => {
                            sqlx::sqlite::CachedSqliteBindValue::Integer(i64::from(*value))
                        }
                        HostValue::Integer(value) => {
                            sqlx::sqlite::CachedSqliteBindValue::Integer(*value)
                        }
                        HostValue::Float(value) if value.is_finite() => {
                            sqlx::sqlite::CachedSqliteBindValue::Real(*value)
                        }
                        HostValue::Float(_) => {
                            return Err(sqlx::Error::Protocol(
                                "SQLite parameters cannot contain non-finite floats".to_owned(),
                            ));
                        }
                        HostValue::String(value) => {
                            sqlx::sqlite::CachedSqliteBindValue::Text(value)
                        }
                        HostValue::Bytes(value) => sqlx::sqlite::CachedSqliteBindValue::Blob(value),
                        HostValue::Array(_)
                        | HostValue::Object(_)
                        | HostValue::Struct { .. }
                        | HostValue::Enum { .. } => {
                            return Err(sqlx::Error::Protocol(
                                "SQLite parameter has an invalid std.db.SqlValue payload"
                                    .to_owned(),
                            ));
                        }
                    };
                    statement.bind(index + 1, value)?;
                }
                let mut rows = Vec::new();
                while statement.step()? {
                    if scope.is_some_and(WeakCancellationScope::is_cancelled) {
                        return Err(sqlx::Error::Protocol(
                            "SQLite query was cancelled".to_owned(),
                        ));
                    }
                    let mut values = Vec::with_capacity(statement.column_count()?);
                    for index in 0..statement.column_count()? {
                        let value = match statement.column_value(index)? {
                            sqlx::sqlite::CachedSqliteColumnValue::Null => {
                                super::sql_value("Null", Vec::new())
                            }
                            sqlx::sqlite::CachedSqliteColumnValue::Integer(value) => {
                                super::sql_value("Integer", vec![HostValue::Integer(value)])
                            }
                            sqlx::sqlite::CachedSqliteColumnValue::Real(value) => {
                                super::sql_value("Float", vec![HostValue::Float(value)])
                            }
                            sqlx::sqlite::CachedSqliteColumnValue::Text(bytes) => {
                                let text = std::str::from_utf8(bytes).map_err(|error| {
                                    sqlx::Error::Protocol(format!(
                                        "SQLite result text is not valid UTF-8: {error}"
                                    ))
                                })?;
                                super::sql_value(
                                    "String",
                                    vec![HostValue::String(Arc::<str>::from(text))],
                                )
                            }
                            sqlx::sqlite::CachedSqliteColumnValue::Blob(_) => {
                                return Err(sqlx::Error::Protocol(
                                    "SQLite result column has unsupported type 'BLOB'".to_owned(),
                                ));
                            }
                            sqlx::sqlite::CachedSqliteColumnValue::Unknown => {
                                return Err(sqlx::Error::Protocol(
                                    "SQLite result column has unsupported type 'UNKNOWN'"
                                        .to_owned(),
                                ));
                            }
                        };
                        values.push(value);
                    }
                    rows.push(HostValue::Array(values));
                }
                Ok(HostValue::Array(rows))
            })
            .map_err(|error| format!("SQLite query failed: {error}"))
    }

    pub(super) fn execute_result_columns_require_query(
        sql: &str,
        has_result_columns: bool,
    ) -> bool {
        has_result_columns && !is_alter_table_statement(sql)
    }

    pub(super) fn is_alter_table_statement(sql: &str) -> bool {
        let bytes = sql.as_bytes();
        let Some((verb, next)) = next_sql_keyword(bytes, 0) else {
            return false;
        };
        if !verb.eq_ignore_ascii_case(b"ALTER") {
            return false;
        }
        next_sql_keyword(bytes, next)
            .is_some_and(|(object, _)| object.eq_ignore_ascii_case(b"TABLE"))
    }

    fn next_sql_keyword(bytes: &[u8], mut index: usize) -> Option<(&[u8], usize)> {
        loop {
            while bytes.get(index).is_some_and(u8::is_ascii_whitespace) {
                index += 1;
            }
            if bytes.get(index..index + 2) == Some(b"--") {
                index = bytes[index + 2..]
                    .iter()
                    .position(|byte| *byte == b'\n')
                    .map(|newline| index + 2 + newline + 1)?;
                continue;
            }
            if bytes.get(index..index + 2) == Some(b"/*") {
                index = bytes[index + 2..]
                    .windows(2)
                    .position(|pair| pair == b"*/")
                    .map(|end| index + 2 + end + 2)?;
                continue;
            }
            break;
        }
        let start = index;
        while bytes.get(index).is_some_and(u8::is_ascii_alphabetic) {
            index += 1;
        }
        (index > start).then_some((&bytes[start..index], index))
    }

    pub(super) fn total_changes(handle: &mut sqlx::sqlite::LockedSqliteHandle<'_>) -> i64 {
        let database = handle.as_raw_handle().as_ptr();
        unsafe { sqlite::sqlite3_total_changes64(database) }
    }

    unsafe fn execute_statement(
        database: *mut sqlite::sqlite3,
        sql: &str,
        parameters: &[HostValue],
    ) -> Result<(), ()> {
        let sql_cstring = CString::new(sql).map_err(|_| ())?;
        let expected_parameters = c_int::try_from(parameters.len()).map_err(|_| ())?;
        let mut statement = ptr::null_mut();
        let mut tail = ptr::null();
        let status = unsafe {
            sqlite::sqlite3_prepare_v3(
                database,
                sql_cstring.as_ptr(),
                -1,
                0,
                &mut statement,
                &mut tail,
            )
        };
        if status != sqlite::SQLITE_OK || statement.is_null() {
            if !statement.is_null() {
                unsafe {
                    sqlite::sqlite3_finalize(statement);
                }
            }
            return Err(());
        }
        let prepared = unsafe { CStr::from_ptr(tail) }.to_bytes();
        if !trailing_sql_is_trivia(prepared)
            || execute_result_columns_require_query(
                sql,
                unsafe { sqlite::sqlite3_column_count(statement) } != 0,
            )
            || unsafe { sqlite::sqlite3_bind_parameter_count(statement) } != expected_parameters
        {
            unsafe {
                sqlite::sqlite3_finalize(statement);
            }
            return Err(());
        }
        let bindings = parameters
            .iter()
            .enumerate()
            .try_for_each(|(index, value)| {
                let index = c_int::try_from(index + 1).map_err(|_| ())?;
                let value = sql_value(value)?;
                let status = unsafe { bind_value(statement, index, value) };
                (status == sqlite::SQLITE_OK).then_some(()).ok_or(())
            });
        if bindings.is_err() {
            unsafe {
                sqlite::sqlite3_finalize(statement);
            }
            return Err(());
        }
        let step = unsafe { sqlite::sqlite3_step(statement) };
        let finalized = unsafe { sqlite::sqlite3_finalize(statement) };
        if step == sqlite::SQLITE_DONE && finalized == sqlite::SQLITE_OK {
            Ok(())
        } else {
            Err(())
        }
    }

    fn trailing_sql_is_trivia(mut tail: &[u8]) -> bool {
        loop {
            let whitespace = tail
                .iter()
                .position(|byte| !byte.is_ascii_whitespace())
                .unwrap_or(tail.len());
            tail = &tail[whitespace..];
            if tail.is_empty() {
                return true;
            }
            if tail[0] == b';' {
                tail = &tail[1..];
                continue;
            }
            if tail.starts_with(b"--") {
                tail = match tail.iter().position(|byte| *byte == b'\n') {
                    Some(newline) => &tail[newline + 1..],
                    None => return true,
                };
                continue;
            }
            if tail.starts_with(b"/*") {
                tail = match tail[2..].windows(2).position(|pair| pair == b"*/") {
                    Some(end) => &tail[end + 4..],
                    None => return true,
                };
                continue;
            }
            return false;
        }
    }

    fn sql_value(value: &HostValue) -> Result<Option<&HostValue>, ()> {
        let HostValue::Enum {
            variant, payload, ..
        } = value
        else {
            return Ok(Some(value));
        };
        match (variant.as_str(), payload.as_slice()) {
            ("Null", []) => Ok(None),
            ("Bool" | "Integer" | "Float" | "String", [value]) => Ok(Some(value)),
            _ => Err(()),
        }
    }

    unsafe fn bind_value(
        statement: *mut sqlite::sqlite3_stmt,
        index: c_int,
        value: Option<&HostValue>,
    ) -> c_int {
        match value {
            None | Some(HostValue::Null) => unsafe { sqlite::sqlite3_bind_null(statement, index) },
            Some(HostValue::Boolean(value)) => unsafe {
                sqlite::sqlite3_bind_int(statement, index, i32::from(*value))
            },
            Some(HostValue::Integer(value)) => unsafe {
                sqlite::sqlite3_bind_int64(statement, index, *value)
            },
            Some(HostValue::Float(value)) if value.is_finite() => unsafe {
                sqlite::sqlite3_bind_double(statement, index, *value)
            },
            Some(HostValue::Float(_)) => sqlite::SQLITE_MISMATCH,
            Some(HostValue::String(value)) => {
                let Ok(length) = sqlite::sqlite3_uint64::try_from(value.len()) else {
                    return sqlite::SQLITE_TOOBIG;
                };
                unsafe {
                    sqlite::sqlite3_bind_text64(
                        statement,
                        index,
                        value.as_ptr().cast(),
                        length,
                        None,
                        sqlite::SQLITE_UTF8 as u8,
                    )
                }
            }
            Some(HostValue::Bytes(value)) => {
                let Ok(length) = sqlite::sqlite3_uint64::try_from(value.len()) else {
                    return sqlite::SQLITE_TOOBIG;
                };
                unsafe {
                    sqlite::sqlite3_bind_blob64(
                        statement,
                        index,
                        value.as_ptr().cast(),
                        length,
                        None,
                    )
                }
            }
            Some(HostValue::Array(_))
            | Some(HostValue::Object(_))
            | Some(HostValue::Struct { .. })
            | Some(HostValue::Enum { .. }) => sqlite::SQLITE_MISMATCH,
        }
    }

    unsafe fn exec(database: *mut sqlite::sqlite3, sql: &str) -> Result<(), ()> {
        let sql = CString::new(sql).map_err(|_| ())?;
        let status = unsafe {
            sqlite::sqlite3_exec(
                database,
                sql.as_ptr(),
                None,
                ptr::null_mut(),
                ptr::null_mut(),
            )
        };
        if status == sqlite::SQLITE_OK {
            Ok(())
        } else {
            Err(())
        }
    }
}

async fn set_request_sql_authorizer(
    connection: &mut sqlx::SqliteConnection,
    enabled: bool,
) -> Result<(), String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock the database handle: {error}"))?;
    sqlite_batch::set_request_authorizer(&mut handle, enabled, false)
        .map_err(|_| "SQLite request SQL authorizer could not be updated".to_owned())
}

async fn set_request_sql_authorizer_for_statement(
    connection: &mut sqlx::SqliteConnection,
    sql: &str,
) -> Result<(), String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock the database handle: {error}"))?;
    let allow_internal_quick_check = sqlite_batch::is_alter_table_statement(sql);
    sqlite_batch::set_request_authorizer(&mut handle, true, allow_internal_quick_check)
        .map_err(|_| "SQLite request SQL authorizer could not be updated".to_owned())
}

async fn install_cancellation_handlers(
    connection: &mut sqlx::SqliteConnection,
    scope: WeakCancellationScope,
) -> Result<sqlite_batch::SqliteBusyCancellationHandler, String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock its cancellation handler: {error}"))?;
    sqlite_batch::SqliteBusyCancellationHandler::install(&mut handle, scope)
        .map_err(|_| "SQLite could not install its cancellation busy handler".to_owned())
}

async fn clear_cancellation_handlers(
    connection: &mut sqlx::SqliteConnection,
    busy_handler: &mut Option<sqlite_batch::SqliteBusyCancellationHandler>,
) -> Result<(), String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock its cancellation handlers: {error}"))?;
    sqlite_batch::clear_cancellation_handlers(&mut handle, busy_handler)
}

#[cfg(test)]
mod tests {
    use super::*;

    use crate::cfg_ir::TypedCfgProgram;
    use crate::execution::{
        CancellationScope, HostCallContext, HostFunctions, Interpreter, RuntimeValue,
    };
    use crate::semantic::ResolvedValue;
    use crate::types::TypeStore;
    use std::path::PathBuf;
    use std::time::SystemTime;

    struct TemporaryDatabase(PathBuf);

    impl Drop for TemporaryDatabase {
        fn drop(&mut self) {
            let _ = std::fs::remove_file(&self.0);
            let _ = std::fs::remove_file(self.0.with_extension("sqlite-shm"));
            let _ = std::fs::remove_file(self.0.with_extension("sqlite-wal"));
        }
    }

    async fn sqlite_test_database(label: &str, with_row: bool) -> (TemporaryDatabase, Pools) {
        let database = TemporaryDatabase(std::env::temp_dir().join(format!(
            "vj-{label}-{}-{}.sqlite",
            std::process::id(),
            SystemTime::now()
                .duration_since(SystemTime::UNIX_EPOCH)
                .unwrap()
                .as_nanos(),
        )));
        let pools = Arc::new(RwLock::new(HashMap::new()));
        open(&pools, 1, format!("sqlite:{}", database.0.display()))
            .await
            .unwrap();
        execute(
            &pools,
            1,
            "CREATE TABLE values_table (value INTEGER)".to_owned(),
            Vec::new(),
        )
        .await
        .unwrap();
        if with_row {
            execute(
                &pools,
                1,
                "INSERT INTO values_table VALUES(7)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
        }
        (database, pools)
    }

    struct EmptyHost;

    impl HostFunctions for EmptyHost {
        fn call(
            &mut self,
            _function: ResolvedValue,
            _arguments: &[RuntimeValue],
            _tasks: &mut HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            unreachable!("the empty checked program cannot call the host")
        }
    }

    fn cancellation_scope() -> CancellationScope {
        let types = TypeStore::new().unwrap();
        let program = TypedCfgProgram::from_parts(
            Arc::new(types),
            Vec::new(),
            Vec::new(),
            Vec::new(),
            HashMap::new(),
            HashMap::new(),
        );
        let mut host = EmptyHost;
        Interpreter::new(&program, &mut host)
            .unwrap()
            .create_cancellation_scope()
    }

    #[test]
    fn cancelled_batch_interrupts_sql_and_rolls_back() {
        crate::isolate_test!(
            cancelled_batch_interrupts_sql_and_rolls_back,
            __isolated_body_cancelled_batch_interrupts_sql_and_rolls_back
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_batch_interrupts_sql_and_rolls_back() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-cancelled-sqlite-batch-{}-{}.sqlite",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, format!("sqlite:{}", database.0.display()))
                .await
                .unwrap();
            execute(
                &pools,
                1,
                "CREATE TABLE values_table (value INTEGER NOT NULL)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();

            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(10));
                cancellation.cancel();
            });
            let result = execute_batch_or_null(
                &pools,
                1,
                vec![(
                    "WITH RECURSIVE sequence(value) AS (VALUES(1) UNION ALL SELECT value + 1 FROM sequence WHERE value < 100000000) INSERT INTO values_table SELECT value FROM sequence".to_owned(),
                    Vec::new(),
                )],
                scope.downgrade(),
            )
            .await;
            cancellation_thread.join().unwrap();

            assert_eq!(result, HostValue::Null);
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_execute_interrupts_sql_without_committing_rows() {
        crate::isolate_test!(
            cancelled_execute_interrupts_sql_without_committing_rows,
            __isolated_body_cancelled_execute_interrupts_sql_without_committing_rows
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_execute_interrupts_sql_without_committing_rows() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("cancelled-single-execute", false).await;
            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(10));
                cancellation.cancel();
            });
            let result = execute_with_scope(
                &pools,
                1,
                "WITH RECURSIVE sequence(value) AS (VALUES(1) UNION ALL SELECT value + 1 FROM sequence WHERE value < 100000000) INSERT INTO values_table SELECT value FROM sequence".to_owned(),
                Vec::new(),
                Some(scope.downgrade()),
            )
            .await;
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_query_interrupts_sql_and_reuses_connection() {
        crate::isolate_test!(
            cancelled_query_interrupts_sql_and_reuses_connection,
            __isolated_body_cancelled_query_interrupts_sql_and_reuses_connection
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_query_interrupts_sql_and_reuses_connection() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("cancelled-single-query", false).await;
            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(10));
                cancellation.cancel();
            });
            let result = query_with_scope(
                &pools,
                1,
                "WITH RECURSIVE sequence(value) AS (VALUES(1) UNION ALL SELECT value + 1 FROM sequence WHERE value < 100000000) SELECT SUM(value) FROM sequence".to_owned(),
                Vec::new(),
                Some(scope.downgrade()),
            )
            .await;
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            let valid = query(&pools, 1, "SELECT 42".to_owned(), Vec::new())
                .await
                .unwrap();
            assert_eq!(valid, HostValue::Array(vec![HostValue::Array(vec![sql_value(
                "Integer",
                vec![HostValue::Integer(42)],
            )])]));
            get_pool(&pools, 1).await.unwrap().close().await;
        });
    }

    #[test]
    fn dropped_query_future_keeps_sqlite_connection_until_owner_command_finishes() {
        crate::isolate_test!(
            dropped_query_future_keeps_sqlite_connection_until_owner_command_finishes,
            __isolated_body_dropped_query_future_keeps_sqlite_connection_until_owner_command_finishes
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_dropped_query_future_keeps_sqlite_connection_until_owner_command_finishes() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned())
                .await
                .unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();

            let query_pools = pools.clone();
            let query_scope = scope.clone();
            let dropped_query = tokio::spawn(async move {
                query_with_scope(
                    &query_pools,
                    1,
                    "WITH RECURSIVE sequence(value) AS (VALUES(1) UNION ALL SELECT value + 1 FROM sequence WHERE value < 100000000) SELECT SUM(value) FROM sequence".to_owned(),
                    Vec::new(),
                    Some(query_scope.downgrade()),
                )
                .await
            });
            tokio::time::timeout(Duration::from_secs(2), async {
                while pool.size() != 1 || pool.num_idle() != 0 {
                    tokio::task::yield_now().await;
                }
            })
            .await
            .expect("query must acquire the only pooled connection");

            dropped_query.abort();
            assert!(dropped_query.await.unwrap_err().is_cancelled());
            assert_eq!(pool.num_idle(), 0, "in-flight owner work keeps its connection leased");

            scope.cancel();
            let recovered = query(&pools, 1, "SELECT 42".to_owned(), Vec::new())
                .await
                .unwrap();
            assert_eq!(
                recovered,
                HostValue::Array(vec![HostValue::Array(vec![sql_value(
                    "Integer",
                    vec![HostValue::Integer(42)],
                )])])
            );
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_write_interrupts_sqlite_busy_wait() {
        crate::isolate_test!(
            cancelled_write_interrupts_sqlite_busy_wait,
            __isolated_body_cancelled_write_interrupts_sqlite_busy_wait
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_write_interrupts_sqlite_busy_wait() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("cancelled-write-busy-wait", false).await;
            let pool = get_pool(&pools, 1).await.unwrap();
            let mut blocker = pool.acquire().await.unwrap();
            sqlx::query("BEGIN IMMEDIATE")
                .execute(&mut *blocker)
                .await
                .unwrap();

            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(25));
                cancellation.cancel();
            });
            let started = std::time::Instant::now();
            let result = execute_with_scope(
                &pools,
                1,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
                Some(scope.downgrade()),
            )
            .await;
            let elapsed = started.elapsed();
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            assert!(
                elapsed < Duration::from_millis(500),
                "SQLite busy wait lasted {elapsed:?}"
            );
            sqlx::query("ROLLBACK")
                .execute(&mut *blocker)
                .await
                .unwrap();
            drop(blocker);

            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_transaction_write_interrupts_sqlite_busy_wait_and_retires_transaction() {
        crate::isolate_test!(cancelled_transaction_write_interrupts_sqlite_busy_wait_and_retires_transaction, __isolated_body_cancelled_transaction_write_interrupts_sqlite_busy_wait_and_retires_transaction);
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_transaction_write_interrupts_sqlite_busy_wait_and_retires_transaction()
     {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("cancelled-transaction-busy-wait", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin(&pools, &transactions, 1, 2).await.unwrap();

            let pool = get_pool(&pools, 1).await.unwrap();
            let mut blocker = pool.acquire().await.unwrap();
            sqlx::query("BEGIN IMMEDIATE")
                .execute(&mut *blocker)
                .await
                .unwrap();

            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(25));
                cancellation.cancel();
            });
            let started = std::time::Instant::now();
            let result = execute_transaction_with_scope(
                &transactions,
                2,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
                Some(scope.downgrade()),
            )
            .await;
            let elapsed = started.elapsed();
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            assert!(
                elapsed < Duration::from_millis(500),
                "SQLite transaction busy wait lasted {elapsed:?}"
            );
            assert!(
                !transactions.lock().await.contains_key(&2),
                "a cancelled transaction must not remain usable"
            );
            sqlx::query("ROLLBACK")
                .execute(&mut *blocker)
                .await
                .unwrap();
            drop(blocker);

            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_transaction_query_interrupts_sqlite_busy_wait_and_retires_transaction() {
        crate::isolate_test!(cancelled_transaction_query_interrupts_sqlite_busy_wait_and_retires_transaction, __isolated_body_cancelled_transaction_query_interrupts_sqlite_busy_wait_and_retires_transaction);
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_transaction_query_interrupts_sqlite_busy_wait_and_retires_transaction()
     {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("cancelled-transaction-query-busy-wait", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin(&pools, &transactions, 1, 2).await.unwrap();

            let pool = get_pool(&pools, 1).await.unwrap();
            let mut blocker = pool.acquire().await.unwrap();
            sqlx::query("BEGIN EXCLUSIVE")
                .execute(&mut *blocker)
                .await
                .unwrap();

            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(25));
                cancellation.cancel();
            });
            let started = std::time::Instant::now();
            let result = query_transaction_with_scope(
                &transactions,
                2,
                "SELECT value FROM values_table".to_owned(),
                Vec::new(),
                Some(scope.downgrade()),
            )
            .await;
            let elapsed = started.elapsed();
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            assert!(
                elapsed < Duration::from_millis(500),
                "SQLite transaction query busy wait lasted {elapsed:?}"
            );
            assert!(
                !transactions.lock().await.contains_key(&2),
                "a cancelled transaction must not remain usable"
            );
            sqlx::query("ROLLBACK")
                .execute(&mut *blocker)
                .await
                .unwrap();
            drop(blocker);

            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_transaction_begin_does_not_publish_a_transaction() {
        crate::isolate_test!(
            cancelled_transaction_begin_does_not_publish_a_transaction,
            __isolated_body_cancelled_transaction_begin_does_not_publish_a_transaction
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_transaction_begin_does_not_publish_a_transaction() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();
            execute(
                &pools,
                1,
                "CREATE TABLE values_table (value INTEGER)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            let blocker = pool.acquire().await.unwrap();
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            let begin_scope = scope.clone();
            let task_pools = pools.clone();
            let task_transactions = transactions.clone();
            let begin_task = tokio::spawn(async move {
                begin_with_scope(
                    &task_pools,
                    &task_transactions,
                    1,
                    2,
                    Some(begin_scope.downgrade()),
                )
                .await
            });
            tokio::time::sleep(Duration::from_millis(25)).await;
            scope.cancel();
            let started = std::time::Instant::now();
            assert!(
                tokio::time::timeout(Duration::from_millis(500), begin_task)
                    .await
                    .unwrap()
                    .unwrap()
                    .is_err()
            );
            assert!(
                started.elapsed() < Duration::from_millis(500),
                "SQLite transaction begin remained blocked after cancellation"
            );
            assert!(transactions.lock().await.is_empty());
            drop(blocker);
            let recovered = pool.acquire().await.unwrap();
            drop(recovered);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_query_pool_acquisition_returns_before_connection_release() {
        crate::isolate_test!(
            cancelled_query_pool_acquisition_returns_before_connection_release,
            __isolated_body_cancelled_query_pool_acquisition_returns_before_connection_release
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_query_pool_acquisition_returns_before_connection_release() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();
            let blocker = pool.acquire().await.unwrap();
            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(25));
                cancellation.cancel();
            });
            let started = std::time::Instant::now();
            let result = tokio::time::timeout(
                Duration::from_millis(500),
                acquire_with_scope(&pool, Some(&scope.downgrade()), "test query"),
            )
            .await
            .expect("SQLite pool acquisition did not return after cancellation");
            let elapsed = started.elapsed();
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            assert!(
                elapsed < Duration::from_millis(500),
                "SQLite pool acquisition remained blocked after cancellation: {elapsed:?}"
            );
            drop(blocker);
            let recovered = pool.acquire().await.unwrap();
            drop(recovered);
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_owner_scope_rolls_back_a_published_transaction() {
        crate::isolate_test!(
            cancelled_owner_scope_rolls_back_a_published_transaction,
            __isolated_body_cancelled_owner_scope_rolls_back_a_published_transaction
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_owner_scope_rolls_back_a_published_transaction() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("cancelled-transaction-owner-scope", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin_with_scope(&pools, &transactions, 1, 2, Some(scope.downgrade()))
                .await
                .unwrap();
            execute_transaction(
                &transactions,
                2,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();

            scope.cancel();
            assert_eq!(
                rollback_unowned_transactions(&transactions).await.unwrap(),
                1
            );
            assert!(transactions.lock().await.is_empty());
            let rows = query(
                &pools,
                1,
                "SELECT COUNT(*) FROM values_table".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            assert_eq!(
                rows,
                HostValue::Array(vec![HostValue::Array(vec![sql_value(
                    "Integer",
                    vec![HostValue::Integer(0)],
                )])])
            );
            close(&pools, &transactions, 1).await.unwrap();
        });
    }

    #[test]
    fn dropped_owner_scope_rolls_back_a_published_transaction() {
        crate::isolate_test!(
            dropped_owner_scope_rolls_back_a_published_transaction,
            __isolated_body_dropped_owner_scope_rolls_back_a_published_transaction
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_dropped_owner_scope_rolls_back_a_published_transaction() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("dropped-transaction-owner-scope", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin_with_scope(&pools, &transactions, 1, 2, Some(scope.downgrade()))
                .await
                .unwrap();
            execute_transaction(
                &transactions,
                2,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();

            drop(scope);
            assert_eq!(
                rollback_unowned_transactions(&transactions).await.unwrap(),
                1
            );
            assert!(transactions.lock().await.is_empty());
            let rows = query(
                &pools,
                1,
                "SELECT COUNT(*) FROM values_table".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            assert_eq!(
                rows,
                HostValue::Array(vec![HostValue::Array(vec![sql_value(
                    "Integer",
                    vec![HostValue::Integer(0)],
                )])])
            );
            close(&pools, &transactions, 1).await.unwrap();
        });
    }

    #[test]
    fn cancelled_transaction_commit_interrupts_busy_wait_and_rolls_back() {
        crate::isolate_test!(
            cancelled_transaction_commit_interrupts_busy_wait_and_rolls_back,
            __isolated_body_cancelled_transaction_commit_interrupts_busy_wait_and_rolls_back
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_transaction_commit_interrupts_busy_wait_and_rolls_back() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("cancelled-transaction-commit-busy-wait", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin(&pools, &transactions, 1, 2).await.unwrap();
            execute_transaction(
                &transactions,
                2,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();

            let pool = get_pool(&pools, 1).await.unwrap();
            let mut reader = pool.acquire().await.unwrap();
            sqlx::query("BEGIN").execute(&mut *reader).await.unwrap();
            let _reader_snapshot: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&mut *reader)
                .await
                .unwrap();

            let cancellation = scope.clone();
            let cancellation_thread = std::thread::spawn(move || {
                std::thread::sleep(Duration::from_millis(25));
                cancellation.cancel();
            });
            let started = std::time::Instant::now();
            let result =
                finish_transaction_with_scope(&transactions, 2, true, Some(scope.downgrade()))
                    .await;
            let elapsed = started.elapsed();
            cancellation_thread.join().unwrap();

            assert!(result.is_err());
            assert!(
                elapsed < Duration::from_millis(500),
                "SQLite transaction commit busy wait lasted {elapsed:?}"
            );
            assert!(transactions.lock().await.is_empty());
            sqlx::query("ROLLBACK").execute(&mut *reader).await.unwrap();
            drop(reader);

            let rows = query(
                &pools,
                1,
                "SELECT COUNT(*) FROM values_table".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            assert_eq!(
                rows,
                HostValue::Array(vec![HostValue::Array(vec![sql_value(
                    "Integer",
                    vec![HostValue::Integer(0)],
                )])])
            );
            pool.close().await;
        });
    }

    #[test]
    fn cancelled_transaction_rollback_still_releases_transaction_state() {
        crate::isolate_test!(
            cancelled_transaction_rollback_still_releases_transaction_state,
            __isolated_body_cancelled_transaction_rollback_still_releases_transaction_state
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cancelled_transaction_rollback_still_releases_transaction_state() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("cancelled-transaction-rollback", false).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin(&pools, &transactions, 1, 2).await.unwrap();
            execute_transaction(
                &transactions,
                2,
                "INSERT INTO values_table VALUES(42)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            scope.cancel();

            assert!(
                finish_transaction_with_scope(&transactions, 2, false, Some(scope.downgrade()),)
                    .await
                    .is_err()
            );
            assert!(transactions.lock().await.is_empty());
            let rows = query(
                &pools,
                1,
                "SELECT COUNT(*) FROM values_table".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            assert_eq!(
                rows,
                HostValue::Array(vec![HostValue::Array(vec![sql_value(
                    "Integer",
                    vec![HostValue::Integer(0)],
                )])])
            );
            get_pool(&pools, 1).await.unwrap().close().await;
        });
    }

    #[test]
    fn abandoned_cancellation_handlers_are_cleared_before_pool_reuse() {
        crate::isolate_test!(
            abandoned_cancellation_handlers_are_cleared_before_pool_reuse,
            __isolated_body_abandoned_cancellation_handlers_are_cleared_before_pool_reuse
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_abandoned_cancellation_handlers_are_cleared_before_pool_reuse() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("abandoned-cancellation-handler", false).await;
            let pool = get_pool(&pools, 1).await.unwrap();
            let mut connection = pool.acquire().await.unwrap();
            let handler = install_cancellation_handlers(&mut connection, scope.downgrade())
                .await
                .unwrap();
            scope.cancel();
            drop(handler);
            drop(connection);

            let result =
                query_with_scope(&pools, 1, "SELECT 42".to_owned(), Vec::new(), None).await;
            assert!(result.is_ok());
            pool.close().await;
        });
    }

    #[test]
    fn batch_rejects_nonfinite_float_parameters_without_effects() {
        crate::isolate_test!(
            batch_rejects_nonfinite_float_parameters_without_effects,
            __isolated_body_batch_rejects_nonfinite_float_parameters_without_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_batch_rejects_nonfinite_float_parameters_without_effects() {
        let scope = cancellation_scope();
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-nonfinite-sqlite-batch-{}-{}.sqlite",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, format!("sqlite:{}", database.0.display()))
                .await
                .unwrap();
            execute(
                &pools,
                1,
                "CREATE TABLE values_table (value REAL)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();

            for value in [f64::NAN, f64::INFINITY, f64::NEG_INFINITY] {
                let result = execute_batch_or_null(
                    &pools,
                    1,
                    vec![(
                        "INSERT INTO values_table VALUES(?)".to_owned(),
                        vec![sql_value("Float", vec![HostValue::Float(value)])],
                    )],
                    scope.downgrade(),
                )
                .await;
                assert_eq!(result, HostValue::Null);
            }

            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn execute_and_transaction_report_zero_for_ddl_after_row_changes() {
        crate::isolate_test!(
            execute_and_transaction_report_zero_for_ddl_after_row_changes,
            __isolated_body_execute_and_transaction_report_zero_for_ddl_after_row_changes
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_execute_and_transaction_report_zero_for_ddl_after_row_changes() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-sqlite-ddl-row-count-{}-{}.sqlite",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let pools = Arc::new(RwLock::new(HashMap::new()));
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            open(&pools, 1, format!("sqlite:{}", database.0.display()))
                .await
                .unwrap();

            assert_eq!(
                execute(
                    &pools,
                    1,
                    "CREATE TABLE values_table (value INTEGER)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(0)
            );
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "INSERT INTO values_table VALUES(7)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(1)
            );
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "CREATE INDEX values_table_index ON values_table(value)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(0)
            );

            begin(&pools, &transactions, 1, 2).await.unwrap();
            assert_eq!(
                execute_transaction(
                    &transactions,
                    2,
                    "CREATE INDEX values_table_second_index ON values_table(value)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(0)
            );
            finish_transaction(&transactions, 2, true).await.unwrap();

            get_pool(&pools, 1).await.unwrap().close().await;
        });
    }

    #[test]
    fn execute_rejects_second_statement_before_effects() {
        crate::isolate_test!(
            execute_rejects_second_statement_before_effects,
            __isolated_body_execute_rejects_second_statement_before_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_execute_rejects_second_statement_before_effects() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("execute-single-statement", false).await;
            assert!(
                execute(
                    &pools,
                    1,
                    "INSERT INTO values_table VALUES(1); INSERT INTO values_table VALUES(2)"
                        .to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 0);
            pool.close().await;
        });
    }

    #[test]
    fn execute_rejects_sql_without_a_statement() {
        crate::isolate_test!(
            execute_rejects_sql_without_a_statement,
            __isolated_body_execute_rejects_sql_without_a_statement
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_execute_rejects_sql_without_a_statement() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("execute-no-statement", true).await;
            for sql in ["", "; -- comment only\n /* trailing comment */"] {
                assert!(
                    execute(&pools, 1, sql.to_owned(), Vec::new())
                        .await
                        .is_err()
                );
            }
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 1);
            pool.close().await;
        });
    }

    #[test]
    fn execute_rejects_nul_sql_before_effects() {
        crate::isolate_test!(
            execute_rejects_nul_sql_before_effects,
            __isolated_body_execute_rejects_nul_sql_before_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_execute_rejects_nul_sql_before_effects() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("execute-nul-sql", true).await;
            let sql = String::from("INSERT INTO values_table VALUES(9)\0");
            assert!(execute(&pools, 1, sql, Vec::new()).await.is_err());
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 1);
            pool.close().await;
        });
    }

    #[test]
    fn sqlite_open_applies_cpp_default_storage_policy_to_existing_database() {
        crate::isolate_test!(
            sqlite_open_applies_cpp_default_storage_policy_to_existing_database,
            __isolated_body_sqlite_open_applies_cpp_default_storage_policy_to_existing_database
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_open_applies_cpp_default_storage_policy_to_existing_database() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-sqlite-storage-policy-{}-{}.sqlite",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let url = format!("sqlite:{}", database.0.display());
            let seed_options = SqliteConnectOptions::new()
                .filename(&database.0)
                .create_if_missing(true);
            let seed = SqlitePoolOptions::new()
                .max_connections(1)
                .connect_with(seed_options)
                .await
                .unwrap();
            let seeded_mode: String = sqlx::query_scalar("PRAGMA journal_mode=WAL")
                .fetch_one(&seed)
                .await
                .unwrap();
            assert_eq!(seeded_mode.to_ascii_lowercase(), "wal");
            seed.close().await;

            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, url).await.unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();
            let mut first = pool.acquire().await.unwrap();
            let mut second = pool.acquire().await.unwrap();
            for connection in [&mut first, &mut second] {
                let journal_mode: String = sqlx::query_scalar("PRAGMA journal_mode")
                    .fetch_one(&mut **connection)
                    .await
                    .unwrap();
                let synchronous: i64 = sqlx::query_scalar("PRAGMA synchronous")
                    .fetch_one(&mut **connection)
                    .await
                    .unwrap();
                assert_eq!(journal_mode.to_ascii_lowercase(), "delete");
                assert_eq!(synchronous, 2);
            }
            drop(second);
            drop(first);
            close(&pools, &Arc::new(Mutex::new(HashMap::new())), 1)
                .await
                .unwrap();
        });
    }

    #[test]
    fn sqlite_open_keeps_memory_database_ephemeral_with_cpp_default_profile() {
        crate::isolate_test!(
            sqlite_open_keeps_memory_database_ephemeral_with_cpp_default_profile,
            __isolated_body_sqlite_open_keeps_memory_database_ephemeral_with_cpp_default_profile
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_open_keeps_memory_database_ephemeral_with_cpp_default_profile() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();
            let mut connection = pool.acquire().await.unwrap();
            let journal_mode: String = sqlx::query_scalar("PRAGMA journal_mode")
                .fetch_one(&mut *connection)
                .await
                .unwrap();
            let synchronous: i64 = sqlx::query_scalar("PRAGMA synchronous")
                .fetch_one(&mut *connection)
                .await
                .unwrap();
            assert_eq!(journal_mode.to_ascii_lowercase(), "memory");
            assert_eq!(synchronous, 2);
            drop(connection);
            close(&pools, &Arc::new(Mutex::new(HashMap::new())), 1)
                .await
                .unwrap();
        });
    }

    #[test]
    fn sqlite_close_waits_for_admitted_query_to_finish() {
        crate::isolate_test!(
            sqlite_close_waits_for_admitted_query_to_finish,
            __isolated_body_sqlite_close_waits_for_admitted_query_to_finish
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_close_waits_for_admitted_query_to_finish() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let database = pools.read().await.get(&1).unwrap().clone();
            let held_connection = database.pool.acquire().await.unwrap();
            let query_pools = pools.clone();
            let query = tokio::spawn(async move {
                super::query(&query_pools, 1, "SELECT 17".to_owned(), Vec::new()).await
            });

            for _ in 0..1000 {
                if database
                    .lifecycle
                    .lock()
                    .unwrap_or_else(|error| error.into_inner())
                    .active_operations
                    == 1
                {
                    break;
                }
                tokio::task::yield_now().await;
            }
            assert_eq!(
                database
                    .lifecycle
                    .lock()
                    .unwrap_or_else(|error| error.into_inner())
                    .active_operations,
                1,
                "the query must be admitted before close starts"
            );

            let close_pools = pools.clone();
            let close_transactions = transactions.clone();
            let close =
                tokio::spawn(async move { close(&close_pools, &close_transactions, 1).await });
            for _ in 0..1000 {
                if database.is_closing() {
                    break;
                }
                tokio::task::yield_now().await;
            }
            assert!(database.is_closing());
            assert!(!close.is_finished());

            drop(held_connection);
            let result = query.await.unwrap().unwrap();
            assert!(matches!(result, HostValue::Array { .. }));
            close.await.unwrap().unwrap();
            assert!(get_pool(&pools, 1).await.is_err());
        });
    }

    #[test]
    fn sqlite_close_preserves_operation_admitted_before_task_spawn() {
        crate::isolate_test!(
            sqlite_close_preserves_operation_admitted_before_task_spawn,
            __isolated_body_sqlite_close_preserves_operation_admitted_before_task_spawn
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_close_preserves_operation_admitted_before_task_spawn() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let database = pools.read().await.get(&1).unwrap().clone();
            let held_connection = database.pool.acquire().await.unwrap();

            // The service receiver reserves admission before spawning the
            // operation future, matching the C++ submit boundary.
            let admission = admit_pool_operation(&pools, 1).await;
            assert!(admission.is_ok());
            let completion_admission = admission.as_ref().ok().cloned();
            let close_pools = pools.clone();
            let close_transactions = transactions.clone();
            let close =
                tokio::spawn(async move { close(&close_pools, &close_transactions, 1).await });
            for _ in 0..1000 {
                if database.is_closing() {
                    break;
                }
                tokio::task::yield_now().await;
            }
            assert!(database.is_closing());
            assert!(!close.is_finished());

            let query = tokio::spawn(async move {
                query_with_admission(admission, "SELECT 23".to_owned(), Vec::new(), None).await
            });
            drop(held_connection);
            let result = query.await.unwrap().unwrap();
            assert!(matches!(result, HostValue::Array { .. }));
            assert!(!close.is_finished());
            drop(completion_admission);
            close.await.unwrap().unwrap();
        });
    }

    #[test]
    fn transaction_admission_index_does_not_wait_for_transaction_execution_lock() {
        crate::isolate_test!(transaction_admission_index_does_not_wait_for_transaction_execution_lock, __isolated_body_transaction_admission_index_does_not_wait_for_transaction_execution_lock);
    }

    #[allow(dead_code)]
    fn __isolated_body_transaction_admission_index_does_not_wait_for_transaction_execution_lock() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            let index = TransactionAdmissionIndex::default();
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let admission = admit_pool_operation(&pools, 1).await;
            let database = admission.as_ref().unwrap().database();
            begin_with_admission(admission, &transactions, 2, None)
                .await
                .unwrap();
            remember_transaction_database(&index, 2, database);

            let transaction_execution_lock = transactions.lock().await;
            let operation = indexed_transaction_admission(&index, 2).unwrap();
            drop(operation);
            drop(transaction_execution_lock);

            finish_transaction(&transactions, 2, false).await.unwrap();
            forget_transaction_database(&index, 2);
            close(&pools, &transactions, 1).await.unwrap();
        });
    }

    #[test]
    fn sqlite_close_rejects_transaction_begin_admitted_before_close_finishes() {
        crate::isolate_test!(
            sqlite_close_rejects_transaction_begin_admitted_before_close_finishes,
            __isolated_body_sqlite_close_rejects_transaction_begin_admitted_before_close_finishes
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_close_rejects_transaction_begin_admitted_before_close_finishes() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let pools = Arc::new(RwLock::new(HashMap::new()));
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            open(&pools, 1, "sqlite::memory:".to_owned()).await.unwrap();
            let database = pools.read().await.get(&1).unwrap().clone();
            let held_connection = database.pool.acquire().await.unwrap();
            let admission = admit_pool_operation(&pools, 1).await;
            let begin_transactions = transactions.clone();
            let begin = tokio::spawn(async move {
                begin_with_admission(admission, &begin_transactions, 2, None).await
            });

            for _ in 0..1000 {
                if database
                    .lifecycle
                    .lock()
                    .unwrap_or_else(|error| error.into_inner())
                    .active_operations
                    == 1
                {
                    break;
                }
                tokio::task::yield_now().await;
            }
            assert_eq!(
                database
                    .lifecycle
                    .lock()
                    .unwrap_or_else(|error| error.into_inner())
                    .active_operations,
                1,
                "transaction begin must reserve the database before waiting for a connection"
            );

            let close_pools = pools.clone();
            let close_transactions = transactions.clone();
            let close =
                tokio::spawn(async move { close(&close_pools, &close_transactions, 1).await });
            for _ in 0..1000 {
                if database.is_closing() {
                    break;
                }
                tokio::task::yield_now().await;
            }
            assert!(database.is_closing());
            assert!(!close.is_finished());

            drop(held_connection);
            assert!(begin.await.unwrap().is_err());
            close.await.unwrap().unwrap();
            assert!(transactions.lock().await.is_empty());
        });
    }

    #[test]
    fn sqlite_open_treats_query_suffix_as_filename_like_cpp() {
        crate::isolate_test!(
            sqlite_open_treats_query_suffix_as_filename_like_cpp,
            __isolated_body_sqlite_open_treats_query_suffix_as_filename_like_cpp
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_open_treats_query_suffix_as_filename_like_cpp() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-sqlite-url-contract-{}-{}.sqlite?mode=ro",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, format!("sqlite:{}", database.0.display()))
                .await
                .unwrap();
            assert!(database.0.exists());
            execute(
                &pools,
                1,
                "CREATE TABLE values_table (value INTEGER)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            close(&pools, &Arc::new(Mutex::new(HashMap::new())), 1)
                .await
                .unwrap();
        });
    }

    #[test]
    fn sqlite_enforces_foreign_keys_for_each_connection() {
        crate::isolate_test!(
            sqlite_enforces_foreign_keys_for_each_connection,
            __isolated_body_sqlite_enforces_foreign_keys_for_each_connection
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_enforces_foreign_keys_for_each_connection() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let database = TemporaryDatabase(std::env::temp_dir().join(format!(
                "vj-sqlite-foreign-keys-{}-{}.sqlite",
                std::process::id(),
                SystemTime::now()
                    .duration_since(SystemTime::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos(),
            )));
            let pools = Arc::new(RwLock::new(HashMap::new()));
            open(&pools, 1, format!("sqlite:{}", database.0.display()))
                .await
                .unwrap();
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "CREATE TABLE parents(id INTEGER PRIMARY KEY)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(0)
            );
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "CREATE TABLE children(parent_id INTEGER REFERENCES parents(id))".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(0)
            );
            assert!(
                execute(
                    &pools,
                    1,
                    "INSERT INTO children VALUES(99)".to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            let child_count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM children")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(child_count, 0);
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "INSERT INTO parents VALUES(99)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(1)
            );
            assert_eq!(
                execute(
                    &pools,
                    1,
                    "INSERT INTO children VALUES(99)".to_owned(),
                    Vec::new(),
                )
                .await
                .unwrap(),
                HostValue::Integer(1)
            );
            let child_count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM children")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(child_count, 1);
            pool.close().await;
        });
    }

    #[test]
    fn query_rejects_second_statement_before_effects() {
        crate::isolate_test!(
            query_rejects_second_statement_before_effects,
            __isolated_body_query_rejects_second_statement_before_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_rejects_second_statement_before_effects() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("query-single-statement", true).await;
            assert!(
                query(
                    &pools,
                    1,
                    "SELECT value FROM values_table; DELETE FROM values_table".to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 1);
            pool.close().await;
        });
    }

    #[test]
    fn query_rejects_invalid_utf8_text() {
        crate::isolate_test!(
            query_rejects_invalid_utf8_text,
            __isolated_body_query_rejects_invalid_utf8_text
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_rejects_invalid_utf8_text() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("query-invalid-utf8", false).await;
            assert!(
                query(
                    &pools,
                    1,
                    "SELECT CAST(X'80' AS TEXT)".to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            let valid: String = sqlx::query_scalar("SELECT 'valid'")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(valid, "valid");
            pool.close().await;
        });
    }

    #[test]
    fn query_cached_sqlite_row_decode_preserves_values_and_parameters() {
        crate::isolate_test!(
            query_cached_sqlite_row_decode_preserves_values_and_parameters,
            __isolated_body_query_cached_sqlite_row_decode_preserves_values_and_parameters
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_cached_sqlite_row_decode_preserves_values_and_parameters() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("cached-query-row-decode", false).await;
            assert!(
                query(&pools, 1, "SELECT ?, ?, ?, ?, ?".to_owned(), Vec::new(),)
                    .await
                    .is_err()
            );
            let rows = query(
                &pools,
                1,
                "SELECT ?, ?, ?, ?, ?".to_owned(),
                vec![
                    sql_value("Null", Vec::new()),
                    sql_value("Bool", vec![HostValue::Boolean(true)]),
                    sql_value("Integer", vec![HostValue::Integer(42)]),
                    sql_value("Float", vec![HostValue::Float(3.5)]),
                    sql_value("String", vec![HostValue::String(Arc::from("hello"))]),
                ],
            )
            .await
            .unwrap();
            assert_eq!(
                rows,
                HostValue::Array(vec![HostValue::Array(vec![
                    sql_value("Null", Vec::new()),
                    sql_value("Integer", vec![HostValue::Integer(1)]),
                    sql_value("Integer", vec![HostValue::Integer(42)]),
                    sql_value("Float", vec![HostValue::Float(3.5)]),
                    sql_value("String", vec![HostValue::String(Arc::from("hello"))]),
                ])])
            );
            let reused_rows = query(
                &pools,
                1,
                "SELECT ?, ?, ?, ?, ?".to_owned(),
                vec![
                    sql_value("Null", Vec::new()),
                    sql_value("Bool", vec![HostValue::Boolean(false)]),
                    sql_value("Integer", vec![HostValue::Integer(-19)]),
                    sql_value("Float", vec![HostValue::Float(-2.25)]),
                    sql_value("String", vec![HostValue::String(Arc::from("reused"))]),
                ],
            )
            .await
            .unwrap();
            assert_eq!(
                reused_rows,
                HostValue::Array(vec![HostValue::Array(vec![
                    sql_value("Null", Vec::new()),
                    sql_value("Integer", vec![HostValue::Integer(0)]),
                    sql_value("Integer", vec![HostValue::Integer(-19)]),
                    sql_value("Float", vec![HostValue::Float(-2.25)]),
                    sql_value("String", vec![HostValue::String(Arc::from("reused"))]),
                ])])
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            pool.close().await;
        });
    }

    #[test]
    fn request_authorizer_mode_changes_do_not_reprepare_cached_sql() {
        crate::isolate_test!(
            request_authorizer_mode_changes_do_not_reprepare_cached_sql,
            __isolated_body_request_authorizer_mode_changes_do_not_reprepare_cached_sql
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_request_authorizer_mode_changes_do_not_reprepare_cached_sql() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) = sqlite_test_database("authorizer-cache-reuse", false).await;
            let pool = get_pool(&pools, 1).await.unwrap();
            let mut connection = pool.acquire().await.unwrap();
            let mut handle = connection.lock_handle().await.unwrap();
            let restricted = sqlx::sqlite::RequestAuthorizationMode::Restricted;

            handle.set_request_authorization_mode(restricted).unwrap();
            handle
                .with_cached_statement("SELECT 7", |statement| {
                    assert!(statement.prepare_single()?);
                    assert!(statement.step()?);
                    assert!(matches!(
                        statement.column_value(0)?,
                        sqlx::sqlite::CachedSqliteColumnValue::Integer(7)
                    ));
                    Ok(())
                })
                .unwrap();
            handle
                .set_request_authorization_mode(sqlx::sqlite::RequestAuthorizationMode::Disabled)
                .unwrap();

            handle.set_request_authorization_mode(restricted).unwrap();
            handle
                .with_cached_statement("SELECT 7", |statement| {
                    assert!(statement.prepare_single()?);
                    assert_eq!(statement.reprepare_count()?, 0);
                    assert!(statement.step()?);
                    assert!(matches!(
                        statement.column_value(0)?,
                        sqlx::sqlite::CachedSqliteColumnValue::Integer(7)
                    ));
                    Ok(())
                })
                .unwrap();

            handle
                .set_request_authorization_mode(
                    sqlx::sqlite::RequestAuthorizationMode::RestrictedAllowQuickCheck,
                )
                .unwrap();
            handle
                .with_cached_statement("PRAGMA quick_check", |statement| {
                    assert!(statement.prepare_single()?);
                    assert!(statement.step()?);
                    Ok(())
                })
                .unwrap();
            handle.set_request_authorization_mode(restricted).unwrap();
            assert!(
                handle
                    .with_cached_statement("PRAGMA quick_check", |statement| {
                        statement.prepare_single()?;
                        Ok(())
                    })
                    .is_err()
            );

            handle
                .set_request_authorization_mode(sqlx::sqlite::RequestAuthorizationMode::Disabled)
                .unwrap();
            drop(handle);
            drop(connection);
            pool.close().await;
        });
    }

    #[test]
    fn query_sync_rejects_second_statement_before_effects() {
        crate::isolate_test!(
            query_sync_rejects_second_statement_before_effects,
            __isolated_body_query_sync_rejects_second_statement_before_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_query_sync_rejects_second_statement_before_effects() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("query-sync-single-statement", true).await;
            assert!(
                query_sync(
                    &pools,
                    1,
                    "SELECT value FROM values_table; DELETE FROM values_table".to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 1);
            pool.close().await;
        });
    }

    #[test]
    fn sqlite_statement_metadata_is_refreshed_after_schema_change() {
        crate::isolate_test!(
            sqlite_statement_metadata_is_refreshed_after_schema_change,
            __isolated_body_sqlite_statement_metadata_is_refreshed_after_schema_change
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sqlite_statement_metadata_is_refreshed_after_schema_change() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("single-statement-schema-refresh", true).await;
            let select = "SELECT value FROM values_table".to_owned();
            assert!(query(&pools, 1, select.clone(), Vec::new()).await.is_ok());
            assert_eq!(
                execute(&pools, 1, select.clone(), Vec::new())
                    .await
                    .unwrap_err(),
                "Row-producing SQL requires query"
            );

            let pool = get_pool(&pools, 1).await.unwrap();
            sqlx::query("DROP TABLE values_table")
                .execute(&pool)
                .await
                .unwrap();
            let table_count: i64 = sqlx::query_scalar(
                "SELECT COUNT(*) FROM sqlite_master WHERE name = 'values_table'",
            )
            .fetch_one(&pool)
            .await
            .unwrap();
            assert_eq!(table_count, 0);
            let error = execute(&pools, 1, select, Vec::new()).await.unwrap_err();
            assert!(
                !error.contains("Row-producing SQL requires query"),
                "result-column metadata must reflect the current schema: {error}"
            );

            let later_select = "SELECT value FROM later_table".to_owned();
            assert!(
                query(&pools, 1, later_select.clone(), Vec::new())
                    .await
                    .is_err()
            );
            execute(
                &pools,
                1,
                "CREATE TABLE later_table (value INTEGER)".to_owned(),
                Vec::new(),
            )
            .await
            .unwrap();
            assert!(query(&pools, 1, later_select, Vec::new()).await.is_ok());
            pool.close().await;
        });
    }

    #[test]
    fn transaction_query_rejects_second_statement_before_effects() {
        crate::isolate_test!(
            transaction_query_rejects_second_statement_before_effects,
            __isolated_body_transaction_query_rejects_second_statement_before_effects
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_transaction_query_rejects_second_statement_before_effects() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        runtime.block_on(async {
            let (_database, pools) =
                sqlite_test_database("transaction-query-single-statement", true).await;
            let transactions = Arc::new(Mutex::new(HashMap::new()));
            begin(&pools, &transactions, 1, 2).await.unwrap();
            assert!(
                query_transaction(
                    &transactions,
                    2,
                    "SELECT value FROM values_table; DELETE FROM values_table".to_owned(),
                    Vec::new(),
                )
                .await
                .is_err()
            );
            finish_transaction(&transactions, 2, true).await.unwrap();
            let pool = get_pool(&pools, 1).await.unwrap();
            let count: i64 = sqlx::query_scalar("SELECT COUNT(*) FROM values_table")
                .fetch_one(&pool)
                .await
                .unwrap();
            assert_eq!(count, 1);
            pool.close().await;
        });
    }
}

async fn statement_returns_rows(
    connection: &mut sqlx::SqliteConnection,
    sql: &str,
) -> Result<bool, String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock the database handle: {error}"))?;
    sqlite_batch::statement_returns_rows(&mut handle, sql).map_err(|_| {
        "SQLite SQL must be nonempty, NUL-free, and contain one statement with valid trailing trivia"
            .to_owned()
    })
}

async fn total_changes(connection: &mut sqlx::SqliteConnection) -> Result<i64, String> {
    let mut handle = connection
        .lock_handle()
        .await
        .map_err(|error| format!("SQLite could not lock the database handle: {error}"))?;
    Ok(sqlite_batch::total_changes(&mut handle))
}

fn rows_to_host_value(rows: &[SqliteRow]) -> Result<HostValue, String> {
    let rows = rows
        .iter()
        .map(|row| {
            (0..row.len())
                .map(|index| sqlite_value(row, index))
                .collect::<Result<Vec<_>, _>>()
        })
        .collect::<Result<Vec<_>, _>>()?;
    Ok(HostValue::Array(
        rows.into_iter().map(HostValue::Array).collect(),
    ))
}

pub(crate) async fn query_or_null_with_admission(
    admission: Result<PoolOperation, String>,
    sql: String,
    parameters: Vec<HostValue>,
    scope: WeakCancellationScope,
) -> HostValue {
    query_with_admission(admission, sql, parameters, Some(scope))
        .await
        .unwrap_or(HostValue::Null)
}

#[cfg(test)]
pub(crate) async fn execute(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    execute_with_scope(pools, token, sql, parameters, None).await
}

pub(crate) async fn execute_with_scope(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_pool_operation(pools, token).await;
    execute_with_admission(admission, sql, parameters, scope).await
}

pub(crate) async fn execute_with_admission(
    admission: Result<PoolOperation, String>,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let operation = admission?;
    let pool = &operation.pool;
    let mut statement = sqlx::query(AssertSqlSafe(&*sql));
    for parameter in parameters {
        statement = bind_parameter(statement, parameter)?;
    }
    let mut connection = acquire_with_scope(&pool, scope.as_ref(), "execute").await?;
    let mut busy_handler = None;
    if let Err(error) = clear_cancellation_handlers(&mut connection, &mut busy_handler).await {
        let _ = connection.close().await;
        return Err(error);
    }
    if let Some(scope) = &scope {
        if scope.is_cancelled() {
            return Err("SQLite execute was cancelled before execution".to_owned());
        }
        let handler = match install_cancellation_handlers(&mut connection, scope.clone()).await {
            Ok(handler) => handler,
            Err(error) => {
                let _ = connection.close().await;
                return Err(error);
            }
        };
        busy_handler = Some(handler);
    }
    let mut reusable = true;
    let execution_result = async {
        if let Err(error) = set_request_sql_authorizer_for_statement(&mut connection, &sql).await {
            reusable = false;
            return Err(error);
        }
        let has_result_columns = match statement_returns_rows(&mut connection, &sql).await {
            Ok(has_result_columns) => has_result_columns,
            Err(error) => {
                if set_request_sql_authorizer(&mut connection, false)
                    .await
                    .is_err()
                {
                    reusable = false;
                }
                return Err(error);
            }
        };
        if sqlite_batch::execute_result_columns_require_query(&sql, has_result_columns) {
            if set_request_sql_authorizer(&mut connection, false)
                .await
                .is_err()
            {
                reusable = false;
            }
            return Err("Row-producing SQL requires query".to_owned());
        }
        let changes_before = match total_changes(&mut connection).await {
            Ok(changes) => changes,
            Err(error) => {
                if set_request_sql_authorizer(&mut connection, false)
                    .await
                    .is_err()
                {
                    reusable = false;
                }
                return Err(error);
            }
        };
        let execution = statement
            .execute(&mut *connection)
            .await
            .map_err(|error| format!("SQLite execute failed: {error}"));
        let changes_after = total_changes(&mut connection).await;
        if let Err(error) = set_request_sql_authorizer(&mut connection, false).await {
            reusable = false;
            return Err(error);
        }
        let result = execution?;
        let changes_after = changes_after?;
        let affected_rows = if changes_after == changes_before {
            0
        } else {
            result.rows_affected()
        };
        let changes = i64::try_from(affected_rows)
            .map_err(|_| "SQLite affected-row count exceeds VJ int range".to_owned())?;
        Ok(HostValue::Integer(changes))
    }
    .await;
    if let Err(error) = clear_cancellation_handlers(&mut connection, &mut busy_handler).await {
        let _ = connection.close().await;
        return Err(error);
    }
    if let Some(scope) = &scope {
        if scope.is_cancelled() && execution_result.is_err() {
            if !reusable {
                let _ = connection.close().await;
            }
            return Err("SQLite execute was cancelled".to_owned());
        }
    }
    if !reusable {
        let _ = connection.close().await;
        return execution_result;
    }
    execution_result
}

pub(crate) async fn execute_or_null_with_admission(
    admission: Result<PoolOperation, String>,
    sql: String,
    parameters: Vec<HostValue>,
    scope: WeakCancellationScope,
) -> HostValue {
    execute_with_admission(admission, sql, parameters, Some(scope))
        .await
        .unwrap_or(HostValue::Null)
}

#[cfg(test)]
pub(crate) async fn begin(
    pools: &Pools,
    transactions: &Transactions,
    database_token: i64,
    transaction_token: i64,
) -> Result<HostValue, String> {
    begin_with_scope(pools, transactions, database_token, transaction_token, None).await
}

pub(crate) async fn begin_with_scope(
    pools: &Pools,
    transactions: &Transactions,
    database_token: i64,
    transaction_token: i64,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_pool_operation(pools, database_token).await;
    begin_with_admission(admission, transactions, transaction_token, scope).await
}

pub(crate) async fn begin_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    transaction_token: i64,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        return Err("SQLite transaction begin was cancelled".to_owned());
    }
    let operation = admission?;
    let pool = &operation.pool;
    let transaction = begin_pool_transaction(&pool, scope.as_ref()).await?;
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        transaction.rollback().await.map_err(|error| {
            format!("SQLite cancelled transaction begin rollback failed: {error}")
        })?;
        return Err("SQLite transaction begin was cancelled".to_owned());
    }
    let mut transactions = transactions.lock().await;
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        drop(transactions);
        transaction.rollback().await.map_err(|error| {
            format!("SQLite cancelled transaction begin rollback failed: {error}")
        })?;
        return Err("SQLite transaction begin was cancelled".to_owned());
    }
    if operation.database.is_closing() {
        drop(transactions);
        transaction
            .rollback()
            .await
            .map_err(|error| format!("SQLite transaction begin close rollback failed: {error}"))?;
        return Err("SQLite database admission is closed".to_owned());
    }
    transactions.insert(
        transaction_token,
        TransactionEntry {
            database: operation.database.clone(),
            transaction,
            owner_scope: scope,
        },
    );
    Ok(HostValue::Struct {
        nominal: transaction_key(),
        fields: vec![("token".to_owned(), HostValue::Integer(transaction_token))],
    })
}

#[cfg(test)]
pub(crate) async fn query_transaction(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    query_transaction_with_scope(transactions, token, sql, parameters, None).await
}

pub(crate) async fn query_transaction_with_scope(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_transaction_operation(transactions, token).await;
    query_transaction_with_admission(admission, transactions, token, sql, parameters, scope).await
}

pub(crate) async fn query_transaction_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let _operation = admission?;
    let mut transactions = transactions.lock().await;
    let (result, cleanup_failed) = {
        let entry = transactions
            .get_mut(&token)
            .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
        let transaction = &mut entry.transaction;
        let mut busy_handler = None;
        let install_result = match scope.as_ref() {
            Some(scope) if scope.is_cancelled() => {
                Err("SQLite transaction query was cancelled".to_owned())
            }
            Some(scope) => {
                match install_cancellation_handlers(&mut **transaction, scope.clone()).await {
                    Ok(handler) => {
                        busy_handler = Some(handler);
                        Ok(())
                    }
                    Err(error) => Err(error),
                }
            }
            None => Ok(()),
        };
        let operation_result = if let Err(error) = install_result {
            Err(error)
        } else {
            async {
                let mut statement = sqlx::query(AssertSqlSafe(&*sql));
                for parameter in parameters {
                    statement = bind_parameter(statement, parameter)?;
                }
                set_request_sql_authorizer(&mut **transaction, true).await?;
                if let Err(error) = statement_returns_rows(&mut **transaction, &sql).await {
                    set_request_sql_authorizer(&mut **transaction, false).await?;
                    return Err(error);
                }
                let query_result = statement
                    .fetch_all(&mut **transaction)
                    .await
                    .map_err(|error| format!("SQLite transaction query failed: {error}"));
                set_request_sql_authorizer(&mut **transaction, false).await?;
                let rows = query_result?;
                let rows = rows
                    .iter()
                    .map(|row| {
                        (0..row.len())
                            .map(|index| sqlite_value(row, index))
                            .collect::<Result<Vec<_>, _>>()
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                Ok(HostValue::Array(
                    rows.into_iter().map(HostValue::Array).collect(),
                ))
            }
            .await
        };
        let cleanup_result =
            clear_cancellation_handlers(&mut **transaction, &mut busy_handler).await;
        (operation_result, cleanup_result.is_err())
    };
    let cancelled = scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled);
    let retired = if cancelled || cleanup_failed {
        transactions.remove(&token)
    } else {
        None
    };
    drop(transactions);
    if let Some(entry) = retired {
        let _ = entry.transaction.rollback().await;
        return Err(if cancelled {
            "SQLite transaction query was cancelled".to_owned()
        } else {
            "SQLite transaction query cleanup failed".to_owned()
        });
    }
    if cleanup_failed {
        return Err("SQLite transaction query cleanup failed".to_owned());
    }
    result
}

pub(crate) async fn query_transaction_or_null_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> HostValue {
    query_transaction_with_admission(admission, transactions, token, sql, parameters, scope)
        .await
        .unwrap_or(HostValue::Null)
}

#[cfg(test)]
pub(crate) async fn execute_transaction(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    execute_transaction_with_scope(transactions, token, sql, parameters, None).await
}

pub(crate) async fn execute_transaction_with_scope(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_transaction_operation(transactions, token).await;
    execute_transaction_with_admission(admission, transactions, token, sql, parameters, scope).await
}

pub(crate) async fn execute_transaction_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let _operation = admission?;
    let mut transactions = transactions.lock().await;
    let (result, cleanup_failed) = {
        let entry = transactions
            .get_mut(&token)
            .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
        let transaction = &mut entry.transaction;
        let mut busy_handler = None;
        let install_result = match scope.as_ref() {
            Some(scope) if scope.is_cancelled() => {
                Err("SQLite transaction execute was cancelled".to_owned())
            }
            Some(scope) => {
                match install_cancellation_handlers(&mut **transaction, scope.clone()).await {
                    Ok(handler) => {
                        busy_handler = Some(handler);
                        Ok(())
                    }
                    Err(error) => Err(error),
                }
            }
            None => Ok(()),
        };
        let operation_result = if let Err(error) = install_result {
            Err(error)
        } else {
            async {
                let mut statement = sqlx::query(AssertSqlSafe(&*sql));
                for parameter in parameters {
                    statement = bind_parameter(statement, parameter)?;
                }
                set_request_sql_authorizer_for_statement(&mut **transaction, &sql).await?;
                let has_result_columns =
                    match statement_returns_rows(&mut **transaction, &sql).await {
                        Ok(has_result_columns) => has_result_columns,
                        Err(error) => {
                            set_request_sql_authorizer(&mut **transaction, false).await?;
                            return Err(error);
                        }
                    };
                if sqlite_batch::execute_result_columns_require_query(&sql, has_result_columns) {
                    set_request_sql_authorizer(&mut **transaction, false).await?;
                    return Err("Row-producing SQL requires query".to_owned());
                }
                let changes_before = match total_changes(&mut **transaction).await {
                    Ok(changes) => changes,
                    Err(error) => {
                        set_request_sql_authorizer(&mut **transaction, false).await?;
                        return Err(error);
                    }
                };
                let execution = statement
                    .execute(&mut **transaction)
                    .await
                    .map_err(|error| format!("SQLite transaction execute failed: {error}"));
                let changes_after = total_changes(&mut **transaction).await;
                set_request_sql_authorizer(&mut **transaction, false).await?;
                let result = execution?;
                let changes_after = changes_after?;
                let affected_rows = if changes_after == changes_before {
                    0
                } else {
                    result.rows_affected()
                };
                let changes = i64::try_from(affected_rows)
                    .map_err(|_| "SQLite affected-row count exceeds VJ int range".to_owned())?;
                Ok(HostValue::Integer(changes))
            }
            .await
        };
        let cleanup_result =
            clear_cancellation_handlers(&mut **transaction, &mut busy_handler).await;
        (operation_result, cleanup_result.is_err())
    };
    let cancelled = scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled);
    let retired = if cancelled || cleanup_failed {
        transactions.remove(&token)
    } else {
        None
    };
    drop(transactions);
    if let Some(entry) = retired {
        let _ = entry.transaction.rollback().await;
        return Err(if cancelled {
            "SQLite transaction execute was cancelled".to_owned()
        } else {
            "SQLite transaction execute cleanup failed".to_owned()
        });
    }
    if cleanup_failed {
        return Err("SQLite transaction execute cleanup failed".to_owned());
    }
    result
}

pub(crate) async fn execute_transaction_or_null_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
    scope: Option<WeakCancellationScope>,
) -> HostValue {
    execute_transaction_with_admission(admission, transactions, token, sql, parameters, scope)
        .await
        .unwrap_or(HostValue::Null)
}

#[cfg(test)]
pub(crate) async fn finish_transaction(
    transactions: &Transactions,
    token: i64,
    commit: bool,
) -> Result<HostValue, String> {
    finish_transaction_with_scope(transactions, token, commit, None).await
}

pub(crate) async fn finish_transaction_with_scope(
    transactions: &Transactions,
    token: i64,
    commit: bool,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let admission = admit_transaction_operation(transactions, token).await;
    finish_transaction_with_admission(admission, transactions, token, commit, scope).await
}

pub(crate) async fn finish_transaction_with_admission(
    admission: Result<PoolOperation, String>,
    transactions: &Transactions,
    token: i64,
    commit: bool,
    scope: Option<WeakCancellationScope>,
) -> Result<HostValue, String> {
    let _operation = admission?;
    let entry = transactions
        .lock()
        .await
        .remove(&token)
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    let mut transaction = entry.transaction;
    if !commit {
        transaction
            .rollback()
            .await
            .map_err(|error| format!("SQLite transaction rollback failed: {error}"))?;
        if scope
            .as_ref()
            .is_some_and(WeakCancellationScope::is_cancelled)
        {
            return Err("SQLite transaction rollback task was cancelled".to_owned());
        }
        return Ok(HostValue::Null);
    }
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        transaction.rollback().await.map_err(|error| {
            format!("SQLite cancelled transaction commit rollback failed: {error}")
        })?;
        return Err("SQLite transaction commit was cancelled".to_owned());
    }
    let mut busy_handler = None;
    if let Some(scope) = scope.as_ref() {
        match install_cancellation_handlers(&mut *transaction, scope.clone()).await {
            Ok(handler) => busy_handler = Some(handler),
            Err(error) => {
                let _ = transaction.rollback().await;
                return Err(error);
            }
        }
    }
    let result = transaction
        .commit()
        .await
        .map_err(|error| format!("SQLite transaction commit failed: {error}"));
    drop(busy_handler);
    if scope
        .as_ref()
        .is_some_and(WeakCancellationScope::is_cancelled)
    {
        return Err("SQLite transaction commit was cancelled".to_owned());
    }
    result?;
    Ok(HostValue::Null)
}

pub(crate) async fn close(
    pools: &Pools,
    transactions: &Transactions,
    token: i64,
) -> Result<HostValue, String> {
    let database = start_close(pools, token).await?;
    close_admitted(database, transactions).await
}

pub(crate) async fn start_close(pools: &Pools, token: i64) -> Result<Arc<DatabasePool>, String> {
    let database = pools
        .write()
        .await
        .remove(&token)
        .ok_or_else(|| "SQLite database capability is stale or invalid".to_owned())?;
    database.begin_close();
    Ok(database)
}

pub(crate) async fn close_admitted(
    database: Arc<DatabasePool>,
    transactions: &Transactions,
) -> Result<HostValue, String> {
    tokio::time::timeout(Duration::from_secs(5), database.wait_until_idle())
        .await
        .map_err(|_| "timed out waiting for SQLite operations to finish".to_owned())?;
    let open_transactions = {
        let mut transactions = transactions.lock().await;
        let tokens = transactions
            .iter()
            .filter_map(|(tx_token, entry)| {
                Arc::ptr_eq(&entry.database, &database).then_some(*tx_token)
            })
            .collect::<Vec<_>>();
        tokens
            .into_iter()
            .filter_map(|tx_token| {
                transactions
                    .remove(&tx_token)
                    .map(|entry| entry.transaction)
            })
            .collect::<Vec<_>>()
    };
    for transaction in open_transactions {
        transaction
            .rollback()
            .await
            .map_err(|error| format!("SQLite transaction rollback during close failed: {error}"))?;
    }
    tokio::time::timeout(Duration::from_secs(5), database.pool.close())
        .await
        .map_err(|_| "timed out waiting for SQLite pool users to finish".to_owned())?;
    Ok(HostValue::Null)
}

pub(crate) async fn close_all(pools: &Pools, transactions: &Transactions) {
    let remaining = std::mem::take(&mut *pools.write().await);
    for database in remaining.values() {
        database.begin_close();
    }
    let open_transactions = std::mem::take(&mut *transactions.lock().await);
    for (_, entry) in open_transactions {
        let _ = entry.transaction.rollback().await;
    }
    for (_, database) in remaining {
        database.wait_until_idle().await;
        let _ = tokio::time::timeout(Duration::from_secs(5), database.pool.close()).await;
    }
}

pub(crate) async fn rollback_unowned_transactions(
    transactions: &Transactions,
) -> Result<usize, String> {
    let retired = {
        let mut transactions = transactions.lock().await;
        let tokens = transactions
            .iter()
            .filter_map(|(token, entry)| {
                entry
                    .owner_scope
                    .as_ref()
                    .is_some_and(|scope| !scope.is_alive() || scope.is_cancelled())
                    .then_some(*token)
            })
            .collect::<Vec<_>>();
        tokens
            .into_iter()
            .filter_map(|token| transactions.remove(&token))
            .collect::<Vec<_>>()
    };
    let retired_count = retired.len();
    let mut first_error = None;
    for entry in retired {
        if let Err(error) = entry.transaction.rollback().await {
            first_error.get_or_insert_with(|| {
                format!("SQLite orphaned transaction rollback failed: {error}")
            });
        }
    }
    first_error.map_or(Ok(retired_count), Err)
}

async fn get_pool(pools: &Pools, token: i64) -> Result<SqlitePool, String> {
    pools
        .read()
        .await
        .get(&token)
        .map(|database| database.pool.clone())
        .ok_or_else(|| "SQLite database capability is stale or invalid".to_owned())
}

async fn get_admitted_pool(
    pools: &Pools,
    token: i64,
) -> Result<(SqlitePool, PoolOperation), String> {
    let operation = admit_pool_operation(pools, token).await?;
    Ok((operation.pool.clone(), operation))
}

pub(crate) async fn admit_pool_operation(
    pools: &Pools,
    token: i64,
) -> Result<PoolOperation, String> {
    let pools = pools.read().await;
    let database = pools
        .get(&token)
        .ok_or_else(|| "SQLite database capability is stale or invalid".to_owned())?;
    database.admit()
}

pub(crate) async fn admit_transaction_operation(
    transactions: &Transactions,
    token: i64,
) -> Result<PoolOperation, String> {
    let transactions = transactions.lock().await;
    let entry = transactions
        .get(&token)
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    entry.database.admit()
}

async fn acquire_with_scope(
    pool: &SqlitePool,
    scope: Option<&WeakCancellationScope>,
    operation: &str,
) -> Result<PoolConnection<Sqlite>, String> {
    let acquire_error = |error| format!("SQLite {operation} connection failed: {error}");
    let Some(scope) = scope else {
        return pool.acquire().await.map_err(acquire_error);
    };
    if !scope.is_alive() || scope.is_cancelled() {
        return Err(format!(
            "SQLite {operation} was cancelled while waiting for a connection"
        ));
    }
    let mut acquire = Box::pin(pool.acquire());
    loop {
        tokio::select! {
            result = &mut acquire => {
                let connection = result.map_err(acquire_error)?;
                if !scope.is_alive() || scope.is_cancelled() {
                    drop(connection);
                    return Err(format!("SQLite {operation} was cancelled while waiting for a connection"));
                }
                return Ok(connection);
            }
            _ = tokio::time::sleep(Duration::from_millis(25)) => {
                if !scope.is_alive() || scope.is_cancelled() {
                    return Err(format!("SQLite {operation} was cancelled while waiting for a connection"));
                }
            }
        }
    }
}

async fn begin_pool_transaction(
    pool: &SqlitePool,
    scope: Option<&WeakCancellationScope>,
) -> Result<Transaction<'static, Sqlite>, String> {
    let Some(scope) = scope else {
        return pool
            .begin()
            .await
            .map_err(|error| format!("SQLite transaction begin failed: {error}"));
    };
    if !scope.is_alive() || scope.is_cancelled() {
        return Err(
            "SQLite transaction begin was cancelled while waiting for a connection".to_owned(),
        );
    }
    let mut begin = Box::pin(pool.begin());
    loop {
        tokio::select! {
            result = &mut begin => {
                let transaction = result
                    .map_err(|error| format!("SQLite transaction begin failed: {error}"))?;
                if !scope.is_alive() || scope.is_cancelled() {
                    transaction.rollback().await.map_err(|error| {
                        format!("SQLite cancelled transaction begin rollback failed: {error}")
                    })?;
                    return Err("SQLite transaction begin was cancelled while waiting for a connection".to_owned());
                }
                return Ok(transaction);
            }
            _ = tokio::time::sleep(Duration::from_millis(25)) => {
                if !scope.is_alive() || scope.is_cancelled() {
                    return Err("SQLite transaction begin was cancelled while waiting for a connection".to_owned());
                }
            }
        }
    }
}

fn sqlite_value(row: &SqliteRow, index: usize) -> Result<HostValue, String> {
    let value = row.try_get_raw(index).map_err(|error| error.to_string())?;
    if value.is_null() {
        return Ok(sql_value("Null", Vec::new()));
    }
    // SQLite is dynamically typed. Query expressions such as COUNT, COALESCE,
    // and CASE may not have a useful declared column type, so decode from the
    // current row value's storage class instead of statement column metadata.
    let (variant, payload) = match value.type_info().name() {
        "INTEGER" => (
            "Integer",
            HostValue::Integer(row.try_get(index).map_err(|error| error.to_string())?),
        ),
        "REAL" => (
            "Float",
            HostValue::Float(row.try_get(index).map_err(|error| error.to_string())?),
        ),
        "TEXT" => (
            "String",
            HostValue::String(Arc::from(
                row.try_get::<String, _>(index)
                    .map_err(|error| error.to_string())?,
            )),
        ),
        name => {
            return Err(format!(
                "SQLite result column has unsupported type '{name}'"
            ));
        }
    };
    Ok(sql_value(variant, vec![payload]))
}

fn bind_parameter<'q>(
    query: sqlx::query::Query<'q, sqlx::Sqlite, sqlx::sqlite::SqliteArguments>,
    value: HostValue,
) -> Result<sqlx::query::Query<'q, sqlx::Sqlite, sqlx::sqlite::SqliteArguments>, String> {
    let HostValue::Enum {
        nominal,
        variant,
        payload,
    } = value
    else {
        return Err("SQLite parameter must use std.db.SqlValue".to_owned());
    };
    if nominal.module != "std.db" || nominal.name != "SqlValue" {
        return Err("SQLite parameter has the wrong nominal type".to_owned());
    }
    match (variant.as_str(), payload.as_slice()) {
        ("Null", []) => Ok(query.bind(Option::<i64>::None)),
        ("Bool", [HostValue::Boolean(value)]) => Ok(query.bind(i64::from(*value))),
        ("Integer", [HostValue::Integer(value)]) => Ok(query.bind(*value)),
        ("Float", [HostValue::Float(value)]) if value.is_finite() => Ok(query.bind(*value)),
        ("Float", [HostValue::Float(_)]) => {
            Err("SQLite parameters cannot contain non-finite floats".to_owned())
        }
        ("String", [HostValue::String(value)]) => Ok(query.bind(value.to_string())),
        _ => Err("SQLite parameter has an invalid std.db.SqlValue payload".to_owned()),
    }
}

fn raw_query_parameter(value: HostValue) -> Result<HostValue, String> {
    let HostValue::Enum {
        nominal,
        variant,
        payload,
    } = value
    else {
        return Err("SQLite parameter must use std.db.SqlValue".to_owned());
    };
    if nominal.module != "std.db" || nominal.name != "SqlValue" {
        return Err("SQLite parameter has the wrong nominal type".to_owned());
    }
    match (variant.as_str(), payload.as_slice()) {
        ("Null", []) => Ok(HostValue::Null),
        ("Bool", [HostValue::Boolean(value)]) => Ok(HostValue::Boolean(*value)),
        ("Integer", [HostValue::Integer(value)]) => Ok(HostValue::Integer(*value)),
        ("Float", [HostValue::Float(value)]) if value.is_finite() => Ok(HostValue::Float(*value)),
        ("Float", [HostValue::Float(_)]) => {
            Err("SQLite parameters cannot contain non-finite floats".to_owned())
        }
        ("String", [HostValue::String(value)]) => Ok(HostValue::String(Arc::clone(value))),
        _ => Err("SQLite parameter has an invalid std.db.SqlValue payload".to_owned()),
    }
}

fn sql_value(variant: &str, payload: Vec<HostValue>) -> HostValue {
    HostValue::Enum {
        nominal: ExternalNominalType {
            module: "std.db".to_owned(),
            name: "SqlValue".to_owned(),
        },
        variant: variant.to_owned(),
        payload,
    }
}

fn database_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.db".to_owned(),
        name: "Database".to_owned(),
    }
}

fn transaction_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.db".to_owned(),
        name: "Transaction".to_owned(),
    }
}
