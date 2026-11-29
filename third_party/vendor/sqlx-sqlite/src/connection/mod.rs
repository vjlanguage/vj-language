use std::cmp::Ordering;
use std::ffi::CStr;
use std::fmt::Write;
use std::fmt::{self, Debug, Formatter};
use std::future::Future;
use std::os::raw::{c_char, c_int, c_void};
use std::panic::catch_unwind;
use std::ptr;
use std::ptr::NonNull;
use std::sync::atomic::{AtomicU8, Ordering as AtomicOrdering};

use futures_intrusive::sync::MutexGuard;
use libsqlite3_sys::{
    sqlite3, sqlite3_commit_hook, sqlite3_progress_handler, sqlite3_rollback_hook,
    sqlite3_set_authorizer, sqlite3_update_hook, SQLITE_ATTACH, SQLITE_DELETE, SQLITE_DETACH,
    SQLITE_DENY, SQLITE_OK, SQLITE_PRAGMA, SQLITE_SAVEPOINT, SQLITE_TRANSACTION, SQLITE_INSERT,
    SQLITE_STMTSTATUS_REPREPARE, SQLITE_UPDATE, sqlite3_stmt_status,
};
#[cfg(feature = "preupdate-hook")]
pub use preupdate_hook::*;

pub(crate) use handle::ConnectionHandle;
use sqlx_core::common::StatementCache;
pub(crate) use sqlx_core::connection::*;
use sqlx_core::error::Error;
use sqlx_core::executor::Executor;
use sqlx_core::sql_str::{AssertSqlSafe, SqlSafeStr};
use sqlx_core::transaction::Transaction;

use crate::connection::establish::EstablishParams;
use crate::connection::worker::ConnectionWorker;
use crate::options::OptimizeOnClose;
use crate::statement::{StatementHandle, VirtualStatement};
use crate::{Sqlite, SqliteConnectOptions, SqliteError};

pub(crate) mod collation;
pub(crate) mod describe;
pub(crate) mod establish;
pub(crate) mod execute;
mod executor;
mod explain;
mod handle;
pub(crate) mod intmap;
#[cfg(feature = "preupdate-hook")]
mod preupdate_hook;

#[cfg(feature = "deserialize")]
pub(crate) mod deserialize;

mod worker;

/// A connection to an open [Sqlite] database.
///
/// Because SQLite is an in-process database accessed by blocking API calls, SQLx uses a background
/// thread and communicates with it via channels to allow non-blocking access to the database.
///
/// Dropping this struct will signal the worker thread to quit and close the database, though
/// if an error occurs there is no way to pass it back to the user this way.
///
/// You can explicitly call [`.close()`][Self::close] to ensure the database is closed successfully
/// or get an error otherwise.
pub struct SqliteConnection {
    optimize_on_close: OptimizeOnClose,
    pub(crate) worker: ConnectionWorker,
    pub(crate) row_channel_size: usize,
}

pub struct LockedSqliteHandle<'a> {
    pub(crate) guard: LockedConnectionState<'a>,
}

pub(crate) enum LockedConnectionState<'a> {
    Worker(MutexGuard<'a, ConnectionState>),
    Borrowed(&'a mut ConnectionState),
}

impl std::ops::Deref for LockedConnectionState<'_> {
    type Target = ConnectionState;

    fn deref(&self) -> &Self::Target {
        match self {
            Self::Worker(state) => state,
            Self::Borrowed(state) => state,
        }
    }
}

impl std::ops::DerefMut for LockedConnectionState<'_> {
    fn deref_mut(&mut self) -> &mut Self::Target {
        match self {
            Self::Worker(state) => state,
            Self::Borrowed(state) => state,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RequestAuthorizationMode {
    Disabled = 0,
    Restricted = 1,
    RestrictedAllowQuickCheck = 2,
}

pub enum CachedSqliteBindValue<'a> {
    Null,
    Integer(i64),
    Real(f64),
    Text(&'a str),
    Blob(&'a [u8]),
}

pub enum CachedSqliteColumnValue<'a> {
    Null,
    Integer(i64),
    Real(f64),
    Text(&'a [u8]),
    Blob(&'a [u8]),
    Unknown,
}

pub struct CachedSqliteStatement<'a> {
    statement: &'a mut VirtualStatement,
    connection: &'a mut ConnectionHandle,
    reset: bool,
}

impl CachedSqliteStatement<'_> {
    #[doc(hidden)]
    pub fn reprepare_count(&mut self) -> Result<i32, Error> {
        let statement = self.current_statement()?;
        Ok(unsafe { sqlite3_stmt_status(statement.as_ptr(), SQLITE_STMTSTATUS_REPREPARE, 0) })
    }

    pub fn prepare_single(&mut self) -> Result<bool, Error> {
        let first = self.statement.prepare_next(self.connection)?;
        if first.is_none() {
            return Ok(false);
        }

        if self.statement.prepare_next(self.connection)?.is_some() {
            return Ok(false);
        }
        self.statement.select_first();
        Ok(true)
    }

    pub fn parameter_count(&mut self) -> Result<usize, Error> {
        Ok(self.current_statement()?.bind_parameter_count())
    }

    pub fn column_count(&mut self) -> Result<usize, Error> {
        Ok(self.current_statement()?.column_count())
    }

    pub fn bind(
        &mut self,
        index: usize,
        value: CachedSqliteBindValue<'_>,
    ) -> Result<(), Error> {
        let statement = self.current_statement()?;
        if index == 0 {
            return Err(err_protocol!("SQLite bind indexes are one-based"));
        }

        let status = match value {
            CachedSqliteBindValue::Null => statement.bind_null(index),
            CachedSqliteBindValue::Integer(value) => statement.bind_int64(index, value),
            CachedSqliteBindValue::Real(value) => statement.bind_double(index, value),
            CachedSqliteBindValue::Text(value) => statement.bind_text(index, value),
            CachedSqliteBindValue::Blob(value) => statement.bind_blob(index, value),
        };

        if status == libsqlite3_sys::SQLITE_OK {
            Ok(())
        } else {
            Err(statement.last_error().into())
        }
    }

    pub fn step(&mut self) -> Result<bool, Error> {
        self.current_statement()?.step().map_err(Into::into)
    }

    pub fn column_value(
        &mut self,
        index: usize,
    ) -> Result<CachedSqliteColumnValue<'_>, Error> {
        let statement = self.current_statement()?;
        if index >= statement.column_count() {
            return Err(err_protocol!("SQLite column index is out of range"));
        }

        Ok(match statement.column_type(index) {
            libsqlite3_sys::SQLITE_NULL => CachedSqliteColumnValue::Null,
            libsqlite3_sys::SQLITE_INTEGER => {
                CachedSqliteColumnValue::Integer(statement.column_int64(index))
            }
            libsqlite3_sys::SQLITE_FLOAT => {
                CachedSqliteColumnValue::Real(statement.column_double(index))
            }
            libsqlite3_sys::SQLITE_TEXT => {
                CachedSqliteColumnValue::Text(statement.column_blob(index))
            }
            libsqlite3_sys::SQLITE_BLOB => {
                CachedSqliteColumnValue::Blob(statement.column_blob(index))
            }
            _ => CachedSqliteColumnValue::Unknown,
        })
    }

    fn current_statement(&mut self) -> Result<&mut StatementHandle, Error> {
        self.statement
            .current()
            .map(|prepared| prepared.handle)
            .ok_or_else(|| err_protocol!("SQLite statement has not been prepared"))
    }

    fn reset(&mut self) -> Result<(), Error> {
        let result = self.statement.reset();
        if result.is_ok() {
            self.reset = true;
        }
        result
    }
}

impl Drop for CachedSqliteStatement<'_> {
    fn drop(&mut self) {
        if !self.reset {
            let _ = self.statement.reset();
        }
    }
}

/// Represents a callback handler that will be shared with the underlying sqlite3 connection.
pub(crate) struct Handler(NonNull<dyn FnMut() -> bool + Send + 'static>);
unsafe impl Send for Handler {}

#[derive(Debug, PartialEq, Eq, Clone)]
pub enum SqliteOperation {
    Insert,
    Update,
    Delete,
    Unknown(i32),
}

impl From<i32> for SqliteOperation {
    fn from(value: i32) -> Self {
        match value {
            SQLITE_INSERT => SqliteOperation::Insert,
            SQLITE_UPDATE => SqliteOperation::Update,
            SQLITE_DELETE => SqliteOperation::Delete,
            code => SqliteOperation::Unknown(code),
        }
    }
}

pub struct UpdateHookResult<'a> {
    pub operation: SqliteOperation,
    pub database: &'a str,
    pub table: &'a str,
    pub rowid: i64,
}

pub(crate) struct UpdateHookHandler(NonNull<dyn FnMut(UpdateHookResult) + Send + 'static>);
unsafe impl Send for UpdateHookHandler {}

pub(crate) struct CommitHookHandler(NonNull<dyn FnMut() -> bool + Send + 'static>);
unsafe impl Send for CommitHookHandler {}

pub(crate) struct RollbackHookHandler(NonNull<dyn FnMut() + Send + 'static>);
unsafe impl Send for RollbackHookHandler {}

pub(crate) struct ConnectionState {
    pub(crate) handle: ConnectionHandle,

    pub(crate) request_authorization_mode: Box<AtomicU8>,
    pub(crate) request_authorizer_installed: bool,

    pub(crate) statements: Statements,

    log_settings: LogSettings,

    /// Stores the progress handler set on the current connection. If the handler returns `false`,
    /// the query is interrupted.
    progress_handler_callback: Option<Handler>,

    update_hook_callback: Option<UpdateHookHandler>,
    #[cfg(feature = "preupdate-hook")]
    preupdate_hook_callback: Option<preupdate_hook::PreupdateHookHandler>,

    commit_hook_callback: Option<CommitHookHandler>,

    rollback_hook_callback: Option<RollbackHookHandler>,
}

impl ConnectionState {
    /// Drops the `progress_handler_callback` if it exists.
    pub(crate) fn remove_progress_handler(&mut self) {
        if let Some(mut handler) = self.progress_handler_callback.take() {
            unsafe {
                sqlite3_progress_handler(self.handle.as_ptr(), 0, None, ptr::null_mut());
                let _ = { Box::from_raw(handler.0.as_mut()) };
            }
        }
    }

    pub(crate) fn remove_update_hook(&mut self) {
        if let Some(mut handler) = self.update_hook_callback.take() {
            unsafe {
                sqlite3_update_hook(self.handle.as_ptr(), None, ptr::null_mut());
                let _ = { Box::from_raw(handler.0.as_mut()) };
            }
        }
    }

    #[cfg(feature = "preupdate-hook")]
    pub(crate) fn remove_preupdate_hook(&mut self) {
        if let Some(mut handler) = self.preupdate_hook_callback.take() {
            unsafe {
                libsqlite3_sys::sqlite3_preupdate_hook(self.handle.as_ptr(), None, ptr::null_mut());
                let _ = { Box::from_raw(handler.0.as_mut()) };
            }
        }
    }

    pub(crate) fn remove_commit_hook(&mut self) {
        if let Some(mut handler) = self.commit_hook_callback.take() {
            unsafe {
                sqlite3_commit_hook(self.handle.as_ptr(), None, ptr::null_mut());
                let _ = { Box::from_raw(handler.0.as_mut()) };
            }
        }
    }

    pub(crate) fn remove_rollback_hook(&mut self) {
        if let Some(mut handler) = self.rollback_hook_callback.take() {
            unsafe {
                sqlite3_rollback_hook(self.handle.as_ptr(), None, ptr::null_mut());
                let _ = { Box::from_raw(handler.0.as_mut()) };
            }
        }
    }
}

pub(crate) struct Statements {
    // cache of semi-persistent statements
    cached: StatementCache<VirtualStatement>,
    // most recent non-persistent statement
    temp: Option<VirtualStatement>,
}

impl SqliteConnection {
    pub(crate) async fn establish(options: &SqliteConnectOptions) -> Result<Self, Error> {
        let params = EstablishParams::from_options(options)?;
        let worker = ConnectionWorker::establish(params).await?;
        Ok(Self {
            optimize_on_close: options.optimize_on_close.clone(),
            worker,
            row_channel_size: options.row_channel_size,
        })
    }

    /// Lock the SQLite database handle out from the worker thread so direct SQLite API calls can
    /// be made safely.
    ///
    /// Returns an error if the worker thread crashed.
    pub async fn lock_handle(&mut self) -> Result<LockedSqliteHandle<'_>, Error> {
        let guard = self.worker.unlock_db().await?;

        Ok(LockedSqliteHandle {
            guard: LockedConnectionState::Worker(guard),
        })
    }

    /// Runs a synchronous SQLite operation on the connection's owning worker thread.
    ///
    /// Unlike [`lock_handle`](Self::lock_handle), this keeps the SQLite handle on
    /// its owner thread while allowing SQLx-managed connection state to be used.
    pub async fn run_on_worker<T, F>(&mut self, operation: F) -> Result<T, Error>
    where
        T: Send + 'static,
        F: for<'a> FnOnce(&mut LockedSqliteHandle<'a>) -> Result<T, Error> + Send + 'static,
    {
        self.worker.run_on_worker(operation).await
    }
}

impl Debug for SqliteConnection {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        f.debug_struct("SqliteConnection")
            .field("row_channel_size", &self.row_channel_size)
            .field("cached_statements_size", &self.cached_statements_size())
            .finish()
    }
}

impl Connection for SqliteConnection {
    type Database = Sqlite;

    type Options = SqliteConnectOptions;

    async fn close(mut self) -> Result<(), Error> {
        if let OptimizeOnClose::Enabled { analysis_limit } = self.optimize_on_close {
            let mut pragma_string = String::new();
            if let Some(limit) = analysis_limit {
                write!(pragma_string, "PRAGMA analysis_limit = {limit}; ").ok();
            }
            pragma_string.push_str("PRAGMA optimize;");
            self.execute(AssertSqlSafe(pragma_string)).await?;
        }
        let shutdown = self.worker.shutdown();
        // Drop the statement worker, which should
        // cover all references to the connection handle outside of the worker thread
        drop(self);
        // Ensure the worker thread has terminated
        shutdown.await
    }

    async fn close_hard(self) -> Result<(), Error> {
        drop(self);
        Ok(())
    }

    /// Ensure the background worker thread is alive and accepting commands.
    fn ping(&mut self) -> impl Future<Output = Result<(), Error>> + Send + '_ {
        self.worker.ping()
    }

    fn begin(
        &mut self,
    ) -> impl Future<Output = Result<Transaction<'_, Self::Database>, Error>> + Send + '_ {
        Transaction::begin(self, None)
    }

    fn begin_with(
        &mut self,
        statement: impl SqlSafeStr,
    ) -> impl Future<Output = Result<Transaction<'_, Self::Database>, Error>> + Send + '_
    where
        Self: Sized,
    {
        Transaction::begin(self, Some(statement.into_sql_str()))
    }

    fn cached_statements_size(&self) -> usize {
        self.worker.shared.get_cached_statements_size()
    }

    fn clear_cached_statements(&mut self) -> impl Future<Output = Result<(), Error>> + Send + '_ {
        self.worker.clear_cache()
    }

    #[inline]
    fn shrink_buffers(&mut self) {
        // No-op.
    }

    #[doc(hidden)]
    async fn flush(&mut self) -> Result<(), Error> {
        // For SQLite, FLUSH does effectively nothing...
        // Well, we could use this to ensure that the command channel has been cleared,
        // but it would only develop a backlog if a lot of queries are executed and then cancelled
        // partway through, and then this would only make that situation worse.
        Ok(())
    }

    #[doc(hidden)]
    fn should_flush(&self) -> bool {
        false
    }
}

/// Implements a C binding to a progress callback. The function returns `0` if the
/// user-provided callback returns `true`, and `1` otherwise to signal an interrupt.
extern "C" fn progress_callback<F>(callback: *mut c_void) -> c_int
where
    F: FnMut() -> bool,
{
    unsafe {
        let r = catch_unwind(|| {
            let callback: *mut F = callback.cast::<F>();
            (*callback)()
        });
        c_int::from(!r.unwrap_or_default())
    }
}

extern "C" fn update_hook<F>(
    callback: *mut c_void,
    op_code: c_int,
    database: *const c_char,
    table: *const c_char,
    rowid: i64,
) where
    F: FnMut(UpdateHookResult),
{
    unsafe {
        let _ = catch_unwind(|| {
            let callback: *mut F = callback.cast::<F>();
            let operation: SqliteOperation = op_code.into();
            let database = CStr::from_ptr(database).to_str().unwrap_or_default();
            let table = CStr::from_ptr(table).to_str().unwrap_or_default();
            (*callback)(UpdateHookResult {
                operation,
                database,
                table,
                rowid,
            })
        });
    }
}

extern "C" fn commit_hook<F>(callback: *mut c_void) -> c_int
where
    F: FnMut() -> bool,
{
    unsafe {
        let r = catch_unwind(|| {
            let callback: *mut F = callback.cast::<F>();
            (*callback)()
        });
        c_int::from(!r.unwrap_or_default())
    }
}

extern "C" fn rollback_hook<F>(callback: *mut c_void)
where
    F: FnMut(),
{
    unsafe {
        let _ = catch_unwind(|| {
            let callback: *mut F = callback.cast::<F>();
            (*callback)()
        });
    }
}

impl LockedSqliteHandle<'_> {
    /// Changes the request-SQL policy without replacing SQLite's authorizer callback.
    /// SQLite expires all prepared statements whenever an installed authorizer is replaced.
    pub fn set_request_authorization_mode(
        &mut self,
        mode: RequestAuthorizationMode,
    ) -> Result<(), Error> {
        if mode != RequestAuthorizationMode::Disabled && !self.guard.request_authorizer_installed {
            let context = (&*self.guard.request_authorization_mode as *const AtomicU8)
                .cast_mut()
                .cast::<std::ffi::c_void>();
            let status = unsafe {
                sqlite3_set_authorizer(
                    self.guard.handle.as_ptr(),
                    Some(request_authorizer),
                    context,
                )
            };
            if status != SQLITE_OK {
                return Err(self.guard.handle.expect_error().into());
            }
            self.guard.request_authorizer_installed = true;
        }

        self.guard
            .request_authorization_mode
            .store(mode as u8, AtomicOrdering::Release);
        Ok(())
    }

    /// Runs an operation against the connection's persistent statement cache.
    ///
    /// The statement remains owned by SQLx and is reset with its bindings cleared
    /// before this method returns, including when the operation returns an error.
    /// Request SQL uses a separate cache-key namespace so it is only reused after
    /// being prepared under the caller's current SQLite authorizer.
    pub fn with_cached_statement<T>(
        &mut self,
        query: &str,
        operation: impl FnOnce(&mut CachedSqliteStatement<'_>) -> Result<T, Error>,
    ) -> Result<T, Error> {
        if query.as_bytes().contains(&0) {
            return Err(err_protocol!("query contains nul bytes"));
        }
        let ConnectionState {
            handle,
            statements,
            request_authorization_mode,
            ..
        } = &mut *self.guard;
        let mode = request_authorization_mode.load(AtomicOrdering::Acquire);
        let statement = statements.get_request(query, mode)?;
        let mut statement = CachedSqliteStatement {
            statement,
            connection: handle,
            reset: false,
        };
        let result = operation(&mut statement);
        let reset = statement.reset();

        match (result, reset) {
            (Ok(value), Ok(())) => Ok(value),
            (Err(error), _) => Err(error),
            (Ok(_), Err(error)) => Err(error),
        }
    }

    /// Returns the underlying sqlite3* connection handle.
    ///
    /// As long as this `LockedSqliteHandle` exists, it is guaranteed that the background thread
    /// is not making FFI calls on this database handle or any of its statements.
    ///
    /// ### Note: The `sqlite3` type is semver-exempt.
    /// This API exposes the `sqlite3` type from `libsqlite3-sys` crate for type safety.
    /// However, we reserve the right to upgrade `libsqlite3-sys` as necessary.
    ///
    /// Thus, if you are making direct calls via `libsqlite3-sys` you should pin the version
    /// of SQLx that you're using, and upgrade it and `libsqlite3-sys` manually as new
    /// versions are released.
    ///
    /// See [the driver root docs][crate] for details.
    pub fn as_raw_handle(&mut self) -> NonNull<sqlite3> {
        self.guard.handle.as_non_null_ptr()
    }

    /// Apply a collation to the open database.
    ///
    /// See [`SqliteConnectOptions::collation()`] for details.
    pub fn create_collation(
        &mut self,
        name: &str,
        compare: impl Fn(&str, &str) -> Ordering + Send + Sync + 'static,
    ) -> Result<(), Error> {
        collation::create_collation(&mut self.guard.handle, name, compare)
    }

    /// Sets a progress handler that is invoked periodically during long running calls. If the progress callback
    /// returns `false`, then the operation is interrupted.
    ///
    /// `num_ops` is the approximate number of [virtual machine instructions](https://www.sqlite.org/opcode.html)
    /// that are evaluated between successive invocations of the callback. If `num_ops` is less than one then the
    /// progress handler is disabled.
    ///
    /// Only a single progress handler may be defined at one time per database connection; setting a new progress
    /// handler cancels the old one.
    ///
    /// The progress handler callback must not do anything that will modify the database connection that invoked
    /// the progress handler. Note that sqlite3_prepare_v2() and sqlite3_step() both modify their database connections
    /// in this context.
    pub fn set_progress_handler<F>(&mut self, num_ops: i32, callback: F)
    where
        F: FnMut() -> bool + Send + 'static,
    {
        unsafe {
            let callback_boxed = Box::new(callback);
            // SAFETY: `Box::into_raw()` always returns a non-null pointer.
            let callback = NonNull::new_unchecked(Box::into_raw(callback_boxed));
            let handler = callback.as_ptr() as *mut _;
            self.guard.remove_progress_handler();
            self.guard.progress_handler_callback = Some(Handler(callback));

            sqlite3_progress_handler(
                self.as_raw_handle().as_mut(),
                num_ops,
                Some(progress_callback::<F>),
                handler,
            );
        }
    }

    pub fn set_update_hook<F>(&mut self, callback: F)
    where
        F: FnMut(UpdateHookResult) + Send + 'static,
    {
        unsafe {
            let callback_boxed = Box::new(callback);
            // SAFETY: `Box::into_raw()` always returns a non-null pointer.
            let callback = NonNull::new_unchecked(Box::into_raw(callback_boxed));
            let handler = callback.as_ptr() as *mut _;
            self.guard.remove_update_hook();
            self.guard.update_hook_callback = Some(UpdateHookHandler(callback));

            sqlite3_update_hook(
                self.as_raw_handle().as_mut(),
                Some(update_hook::<F>),
                handler,
            );
        }
    }

    /// Registers a hook that is invoked prior to each `INSERT`, `UPDATE`, and `DELETE` operation on a database table.
    /// At most one preupdate hook may be registered at a time on a single database connection.
    ///
    /// The preupdate hook only fires for changes to real database tables;
    /// it is not invoked for changes to virtual tables or to system tables like sqlite_sequence or sqlite_stat1.
    ///
    /// See https://sqlite.org/c3ref/preupdate_count.html
    #[cfg(feature = "preupdate-hook")]
    pub fn set_preupdate_hook<F>(&mut self, callback: F)
    where
        F: FnMut(PreupdateHookResult) + Send + 'static,
    {
        unsafe {
            let callback_boxed = Box::new(callback);
            // SAFETY: `Box::into_raw()` always returns a non-null pointer.
            let callback = NonNull::new_unchecked(Box::into_raw(callback_boxed));
            let handler = callback.as_ptr() as *mut _;
            self.guard.remove_preupdate_hook();
            self.guard.preupdate_hook_callback = Some(PreupdateHookHandler(callback));

            libsqlite3_sys::sqlite3_preupdate_hook(
                self.as_raw_handle().as_mut(),
                Some(preupdate_hook::<F>),
                handler,
            );
        }
    }

    /// Sets a commit hook that is invoked whenever a transaction is committed. If the commit hook callback
    /// returns `false`, then the operation is turned into a ROLLBACK.
    ///
    /// Only a single commit hook may be defined at one time per database connection; setting a new commit hook
    /// overrides the old one.
    ///
    /// The commit hook callback must not do anything that will modify the database connection that invoked
    /// the commit hook. Note that sqlite3_prepare_v2() and sqlite3_step() both modify their database connections
    /// in this context.
    ///
    /// See https://www.sqlite.org/c3ref/commit_hook.html
    pub fn set_commit_hook<F>(&mut self, callback: F)
    where
        F: FnMut() -> bool + Send + 'static,
    {
        unsafe {
            let callback_boxed = Box::new(callback);
            // SAFETY: `Box::into_raw()` always returns a non-null pointer.
            let callback = NonNull::new_unchecked(Box::into_raw(callback_boxed));
            let handler = callback.as_ptr() as *mut _;
            self.guard.remove_commit_hook();
            self.guard.commit_hook_callback = Some(CommitHookHandler(callback));

            sqlite3_commit_hook(
                self.as_raw_handle().as_mut(),
                Some(commit_hook::<F>),
                handler,
            );
        }
    }

    /// Sets a rollback hook that is invoked whenever a transaction rollback occurs. The rollback callback is not
    /// invoked if a transaction is automatically rolled back because the database connection is closed.
    ///
    /// See https://www.sqlite.org/c3ref/commit_hook.html
    pub fn set_rollback_hook<F>(&mut self, callback: F)
    where
        F: FnMut() + Send + 'static,
    {
        unsafe {
            let callback_boxed = Box::new(callback);
            // SAFETY: `Box::into_raw()` always returns a non-null pointer.
            let callback = NonNull::new_unchecked(Box::into_raw(callback_boxed));
            let handler = callback.as_ptr() as *mut _;
            self.guard.remove_rollback_hook();
            self.guard.rollback_hook_callback = Some(RollbackHookHandler(callback));

            sqlite3_rollback_hook(
                self.as_raw_handle().as_mut(),
                Some(rollback_hook::<F>),
                handler,
            );
        }
    }

    /// Removes the progress handler on a database connection. The method does nothing if no handler was set.
    pub fn remove_progress_handler(&mut self) {
        self.guard.remove_progress_handler();
    }

    pub fn remove_update_hook(&mut self) {
        self.guard.remove_update_hook();
    }

    #[cfg(feature = "preupdate-hook")]
    pub fn remove_preupdate_hook(&mut self) {
        self.guard.remove_preupdate_hook();
    }

    pub fn remove_commit_hook(&mut self) {
        self.guard.remove_commit_hook();
    }

    pub fn remove_rollback_hook(&mut self) {
        self.guard.remove_rollback_hook();
    }

    pub fn last_error(&mut self) -> Option<SqliteError> {
        self.guard.handle.last_error()
    }
}

impl Drop for ConnectionState {
    fn drop(&mut self) {
        // explicitly drop statements before the connection handle is dropped
        self.statements.clear();
        self.remove_progress_handler();
        self.remove_update_hook();
        self.remove_commit_hook();
        self.remove_rollback_hook();
    }
}

unsafe extern "C" fn request_authorizer(
    context: *mut std::ffi::c_void,
    action: std::ffi::c_int,
    first: *const std::ffi::c_char,
    _second: *const std::ffi::c_char,
    _database: *const std::ffi::c_char,
    _trigger: *const std::ffi::c_char,
) -> std::ffi::c_int {
    if context.is_null() {
        return SQLITE_DENY;
    }
    let mode = unsafe { (&*context.cast::<AtomicU8>()).load(AtomicOrdering::Acquire) };
    if mode == RequestAuthorizationMode::Disabled as u8 {
        return SQLITE_OK;
    }
    let allow_quick_check = mode == RequestAuthorizationMode::RestrictedAllowQuickCheck as u8
        && action == SQLITE_PRAGMA
        && !first.is_null()
        && unsafe { std::ffi::CStr::from_ptr(first) }
            .to_bytes()
            .eq_ignore_ascii_case(b"quick_check");
    if matches!(action, SQLITE_TRANSACTION | SQLITE_SAVEPOINT | SQLITE_ATTACH | SQLITE_DETACH)
        || (action == SQLITE_PRAGMA && !allow_quick_check)
    {
        SQLITE_DENY
    } else {
        SQLITE_OK
    }
}

impl Statements {
    fn new(capacity: usize) -> Self {
        Statements {
            cached: StatementCache::new(capacity),
            temp: None,
        }
    }

    fn get(
        &mut self,
        query: &str,
        persistent: bool,
        authorization_mode: u8,
    ) -> Result<&mut VirtualStatement, Error> {
        if authorization_mode == RequestAuthorizationMode::Disabled as u8 {
            return self.get_with_key(query, query, persistent);
        }
        self.get_request(query, authorization_mode)
    }

    fn get_request(&mut self, query: &str, authorization_mode: u8) -> Result<&mut VirtualStatement, Error> {
        let mut cache_key = String::with_capacity(query.len() + 24);
        cache_key.push_str(if authorization_mode == RequestAuthorizationMode::RestrictedAllowQuickCheck as u8 {
            "\0vj-request-sql-quick-check\0"
        } else {
            "\0vj-request-sql-restricted\0"
        });
        cache_key.push_str(query);
        self.get_with_key(query, &cache_key, true)
    }

    fn get_with_key(
        &mut self,
        query: &str,
        cache_key: &str,
        persistent: bool,
    ) -> Result<&mut VirtualStatement, Error> {
        if !persistent || !self.cached.is_enabled() {
            return Ok(self.temp.insert(VirtualStatement::new(query, false)?));
        }

        let exists = self.cached.contains_key(cache_key);

        if !exists {
            let statement = VirtualStatement::new(query, true)?;
            self.cached.insert(cache_key, statement);
        }

        let statement = self.cached.get_mut(cache_key).unwrap();

        if exists {
            // as this statement has been executed before, we reset before continuing
            statement.reset()?;
        }

        Ok(statement)
    }

    fn len(&self) -> usize {
        self.cached.len()
    }

    fn clear(&mut self) {
        self.cached.clear();
        self.temp = None;
    }
}
