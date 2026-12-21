//! Shared asynchronous owner for process-level host services.
//!
//! The interpreter remains the sole owner of VJ values and tasks. This Tokio
//! runtime owns service tasks and routes their owned events through one bounded
//! bridge back to the interpreter owner.

use std::net::SocketAddr;
use std::path::PathBuf;
use std::sync::atomic::{AtomicI64, Ordering};
use std::sync::mpsc as std_mpsc;
use std::sync::{Arc, Mutex};
use std::thread::{self, JoinHandle};
use std::time::Duration;
use std::{
    future::{Future, pending},
    pin::Pin,
};

use tokio::sync::mpsc;
use tokio::sync::{OwnedSemaphorePermit, Semaphore, watch};
use tokio::task::JoinSet;

use crate::execution::HostValue;
use crate::execution::{
    HostCallbackHandle, HostCallbackId, HostEvent, HostEventPoll, TaskId, WeakCancellationScope,
};
use crate::host_event_queue::{HostEventReceiver, HostEventSender, bounded};
use crate::http_runtime::{HttpDispatcher, HttpResponse};

const EVENT_CAPACITY: usize = 128;
const COMMAND_CAPACITY: usize = 128;
const MAX_SERVICE_TASKS: usize = 128;
const MAX_BCRYPT_PARALLELISM: usize = 4;
const MAX_BCRYPT_COST: u32 = 16;
const FILESYSTEM_WORKERS: usize = 2;
const HTTPS_WORKERS: usize = 16;
const FILESYSTEM_INPUT_BUDGET: usize = 128 * 1024 * 1024;
const RUNTIME_START_TIMEOUT: Duration = Duration::from_secs(5);

pub(crate) type ShutdownSignal = Pin<Box<dyn Future<Output = ()> + Send>>;

pub(crate) async fn install_shutdown_signal(standalone: bool) -> Result<Option<ShutdownSignal>, String> {
    if !standalone {
        return Ok(None);
    }

    #[cfg(unix)]
    {
        use tokio::signal::unix::{SignalKind, signal};

        let mut interrupt = signal(SignalKind::interrupt())
            .map_err(|error| format!("could not install SIGINT shutdown handler: {error}"))?;
        let mut terminate = signal(SignalKind::terminate())
            .map_err(|error| format!("could not install SIGTERM shutdown handler: {error}"))?;
        return Ok(Some(Box::pin(async move {
            tokio::select! {
                _ = interrupt.recv() => {},
                _ = terminate.recv() => {},
            }
        })));
    }

    #[cfg(windows)]
    {
        Err("standalone graceful signal shutdown is not implemented on Windows".to_owned())
    }

    #[cfg(not(any(unix, windows)))]
    {
        Err("standalone graceful signal shutdown is unsupported on this platform".to_owned())
    }
}

enum HostServiceCommand {
    QueryDatabaseSync {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        response: std_mpsc::SyncSender<Result<HostValue, String>>,
    },
    ServeHttp {
        address: SocketAddr,
        max_request_body_bytes: usize,
        callback: HostCallbackHandle,
        task: TaskId,
        dispatcher: HttpDispatcher,
    },
    ListenHttp {
        listener: std::net::TcpListener,
        body_limit: usize,
        callback: HostCallbackHandle,
        dispatcher: HttpDispatcher,
        control: Arc<crate::http_listener::HttpListener>,
    },
    WaitHttpEvent {
        event: tokio::sync::oneshot::Receiver<i64>,
        task: TaskId,
    },
    SendHttpFile {
        dispatcher: HttpDispatcher,
        token: i64,
        owner: Option<HostCallbackId>,
        file: HttpResponse,
        task: TaskId,
    },
    WaitHttpDrain {
        drain: crate::http_live_response::DrainHandle,
        task: TaskId,
    },
    OpenDatabase {
        url: String,
        token: i64,
        task: TaskId,
    },
    QueryDatabase {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    QueryDatabaseOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    ExecuteDatabaseBatchOrNull {
        token: i64,
        batch: Vec<(String, Vec<HostValue>)>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    ExecuteDatabase {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    ExecuteDatabaseOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    ExecuteDatabaseTransactionOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    CloseDatabase {
        token: i64,
        task: TaskId,
    },
    BeginDatabaseTransaction {
        database_token: i64,
        transaction_token: i64,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    QueryDatabaseTransaction {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    QueryDatabaseTransactionOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    ExecuteDatabaseTransaction {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    FinishDatabaseTransaction {
        token: i64,
        commit: bool,
        scope: WeakCancellationScope,
        task: TaskId,
    },
    Sleep {
        duration: Duration,
        task: TaskId,
    },
    BcryptVerify {
        password: String,
        hash: String,
        task: TaskId,
    },
    Filesystem {
        operation: crate::filesystem_runtime::AsyncOperation,
        path: String,
        contents: bytes::Bytes,
        cwd: PathBuf,
        scope: WeakCancellationScope,
        resources: Arc<Mutex<crate::filesystem_runtime::ScopedResources>>,
        _budget: OwnedSemaphorePermit,
        task: TaskId,
    },
    HttpsTransfer {
        metadata_path: String,
        options: bytes::Bytes,
        cwd: PathBuf,
        scope: WeakCancellationScope,
        _permit: OwnedSemaphorePermit,
        task: TaskId,
    },
}

/// Lazy process-wide Tokio owner and bounded event bridge for async services.
pub(crate) struct HostServiceRuntime {
    event_sender: HostEventSender<HostEvent>,
    event_receiver: HostEventReceiver<HostEvent>,
    commands: Option<mpsc::Sender<HostServiceCommand>>,
    command_receiver: Option<mpsc::Receiver<HostServiceCommand>>,
    sync_commands: Option<mpsc::Sender<HostServiceCommand>>,
    sync_command_receiver: Option<mpsc::Receiver<HostServiceCommand>>,
    thread: Option<JoinHandle<()>>,
    database_pools: crate::database_runtime::Pools,
    next_database_token: AtomicI64,
    next_transaction_token: AtomicI64,
    filesystem_resources: Arc<Mutex<crate::filesystem_runtime::ScopedResources>>,
    filesystem_input_budget: Arc<Semaphore>,
    https_transfer_permits: Arc<Semaphore>,
    standalone_shutdown: bool,
}

impl HostServiceRuntime {
    pub(crate) fn new(standalone_shutdown: bool) -> Result<Self, String> {
        let (event_sender, event_receiver) = bounded(EVENT_CAPACITY)
            .map_err(|error| format!("invalid host event queue capacity: {error:?}"))?;
        let (commands, command_receiver) = mpsc::channel(COMMAND_CAPACITY);
        let (sync_commands, sync_command_receiver) = mpsc::channel(16);
        Ok(Self {
            event_sender,
            event_receiver,
            commands: Some(commands),
            command_receiver: Some(command_receiver),
            sync_commands: Some(sync_commands),
            sync_command_receiver: Some(sync_command_receiver),
            thread: None,
            database_pools: crate::database_runtime::Pools::default(),
            next_database_token: AtomicI64::new(1),
            next_transaction_token: AtomicI64::new(1),
            filesystem_resources: Arc::new(Mutex::new(
                crate::filesystem_runtime::ScopedResources::default(),
            )),
            filesystem_input_budget: Arc::new(Semaphore::new(FILESYSTEM_INPUT_BUDGET)),
            https_transfer_permits: Arc::new(Semaphore::new(HTTPS_WORKERS)),
            standalone_shutdown,
        })
    }

    pub(crate) fn event_sender(&self) -> HostEventSender<HostEvent> {
        self.event_sender.clone()
    }

    pub(crate) fn poll_event(&self, timeout: Duration) -> HostEventPoll {
        let event = self.event_receiver.poll_host_event(timeout);
        self.prune_filesystem_scopes();
        event
    }

    pub(crate) fn submit_filesystem(
        &mut self,
        operation: crate::filesystem_runtime::AsyncOperation,
        path: String,
        contents: bytes::Bytes,
        cwd: PathBuf,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        let input_bytes = cwd
            .as_os_str()
            .len()
            .checked_add(path.len())
            .and_then(|size| size.checked_add(contents.len()))
            .ok_or_else(|| "filesystem request size overflowed".to_owned())?;
        if input_bytes > FILESYSTEM_INPUT_BUDGET {
            return Err("filesystem native input byte limit reached".to_owned());
        }
        let permit_count = u32::try_from(input_bytes.max(1))
            .map_err(|_| "filesystem request size exceeds the worker budget".to_owned())?;
        let budget = self
            .filesystem_input_budget
            .clone()
            .try_acquire_many_owned(permit_count)
            .map_err(|_| "filesystem native input byte limit reached".to_owned())?;
        self.submit_database(HostServiceCommand::Filesystem {
            operation,
            path,
            contents,
            cwd,
            scope,
            resources: self.filesystem_resources.clone(),
            _budget: budget,
            task,
        })
    }

    pub(crate) fn submit_https_transfer(
        &mut self,
        metadata_path: String,
        options: bytes::Bytes,
        cwd: PathBuf,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        if options.len() > crate::https_runtime::MAX_OPTIONS_BYTES {
            return Err("HTTPS transfer options exceed the input limit".to_owned());
        }
        let permit = self
            .https_transfer_permits
            .clone()
            .try_acquire_owned()
            .map_err(|_| "HTTPS transfer concurrency limit reached".to_owned())?;
        self.submit_database(HostServiceCommand::HttpsTransfer {
            metadata_path,
            options,
            cwd,
            scope,
            _permit: permit,
            task,
        })
    }

    pub(crate) fn run_filesystem_sync(
        &self,
        cwd: &std::path::Path,
        operation: crate::filesystem_runtime::AsyncOperation,
        raw_path: &str,
        contents: &[u8],
    ) -> Result<bool, String> {
        crate::filesystem_runtime::run_sync(
            cwd,
            operation,
            raw_path,
            contents,
            &self.filesystem_resources,
        )
    }

    fn prune_filesystem_scopes(&self) {
        crate::filesystem_runtime::prune_scopes(&self.filesystem_resources);
    }

    pub(crate) fn submit_http(
        &mut self,
        address: SocketAddr,
        max_request_body_bytes: usize,
        callback: HostCallbackHandle,
        task: TaskId,
        dispatcher: HttpDispatcher,
    ) -> Result<(), String> {
        self.start_runtime()?;
        self.commands
            .as_ref()
            .ok_or_else(|| "host service command channel is closed".to_owned())?
            .try_send(HostServiceCommand::ServeHttp {
                address,
                max_request_body_bytes,
                callback,
                task,
                dispatcher,
            })
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => {
                    "host service command queue is full".to_owned()
                }
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })
    }

    pub(crate) fn submit_http_listener(
        &mut self,
        listener: std::net::TcpListener,
        body_limit: usize,
        callback: HostCallbackHandle,
        dispatcher: HttpDispatcher,
        control: Arc<crate::http_listener::HttpListener>,
    ) -> Result<(), String> {
        self.start_runtime()?;
        self.commands.as_ref()
            .ok_or_else(|| "host service command channel is closed".to_owned())?
            .try_send(HostServiceCommand::ListenHttp { listener, body_limit, callback, dispatcher, control })
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => "host service command queue is full".to_owned(),
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })
    }

    pub(crate) fn submit_http_event(
        &mut self, listener: &crate::http_listener::HttpListener, task: TaskId,
    ) -> Result<(), String> {
        self.start_runtime()?;
        let permit = self.commands.as_ref().ok_or("host service command channel is closed")?
            .try_reserve()
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => "host service command queue is full".to_owned(),
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })?;
        let event = listener.next_event()?;
        permit.send(HostServiceCommand::WaitHttpEvent { event, task });
        Ok(())
    }

    pub(crate) fn submit_http_file(
        &mut self,
        dispatcher: HttpDispatcher,
        token: i64,
        owner: Option<HostCallbackId>,
        file: HttpResponse,
        task: TaskId,
    ) -> Result<(), String> {
        self.start_runtime()?;
        self.commands.as_ref().ok_or("host service command channel is closed")?
            .try_send(HostServiceCommand::SendHttpFile { dispatcher, token, owner, file, task })
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => "host service command queue is full".to_owned(),
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })
    }

    pub(crate) fn submit_http_drain(
        &mut self, drain: crate::http_live_response::DrainHandle, task: TaskId,
    ) -> Result<(), String> {
        self.start_runtime()?;
        self.commands.as_ref().ok_or("host service command channel is closed")?
            .try_send(HostServiceCommand::WaitHttpDrain { drain, task })
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => "host service command queue is full".to_owned(),
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })
    }

    pub(crate) fn submit_database_open(&mut self, url: String, task: TaskId) -> Result<(), String> {
        let token = self
            .next_database_token
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| "database capability ID space is exhausted".to_owned())?;
        self.submit_database(HostServiceCommand::OpenDatabase { url, token, task })
    }

    pub(crate) fn submit_database_query(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabase {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn observe_database_revision(&self, token: i64) -> Option<i64> {
        crate::database_runtime::observe_revision(&self.database_pools, token)
    }

    pub(crate) fn query_database_sync(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
    ) -> Result<HostValue, String> {
        self.start_runtime()?;
        let (response, result) = std_mpsc::sync_channel(1);
        self.sync_commands
            .as_ref()
            .ok_or_else(|| "host service synchronous command channel is closed".to_owned())?
            .try_send(HostServiceCommand::QueryDatabaseSync {
                token,
                sql,
                parameters,
                response,
            })
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => {
                    "host service synchronous command queue is full".to_owned()
                }
                mpsc::error::TrySendError::Closed(_) => {
                    "host service synchronous command channel is closed".to_owned()
                }
            })?;
        result.recv().map_err(|_| {
            "host service stopped before completing synchronous database query".to_owned()
        })?
    }

    pub(crate) fn submit_database_batch_or_null(
        &mut self,
        token: i64,
        batch: Vec<(String, Vec<HostValue>)>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseBatchOrNull {
            token,
            batch,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_query_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseOrNull {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_execute(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabase {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_execute_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseOrNull {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_close(&mut self, token: i64, task: TaskId) -> Result<(), String> {
        self.submit_database(HostServiceCommand::CloseDatabase { token, task })
    }

    pub(crate) fn submit_database_transaction_begin(
        &mut self,
        database_token: i64,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        let transaction_token = self
            .next_transaction_token
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| "database transaction capability ID space is exhausted".to_owned())?;
        self.submit_database(HostServiceCommand::BeginDatabaseTransaction {
            database_token,
            transaction_token,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_query(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseTransaction {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_execute(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseTransaction {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_query_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseTransactionOrNull {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_execute_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseTransactionOrNull {
            token,
            sql,
            parameters,
            scope,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_finish(
        &mut self,
        token: i64,
        commit: bool,
        scope: WeakCancellationScope,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::FinishDatabaseTransaction {
            token,
            commit,
            scope,
            task,
        })
    }

    pub(crate) fn submit_sleep(&mut self, duration: Duration, task: TaskId) -> Result<(), String> {
        self.submit_database(HostServiceCommand::Sleep { duration, task })
    }

    pub(crate) fn submit_bcrypt_verify(
        &mut self,
        password: String,
        hash: String,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::BcryptVerify {
            password,
            hash,
            task,
        })
    }

    fn submit_database(&mut self, command: HostServiceCommand) -> Result<(), String> {
        self.start_runtime()?;
        self.commands
            .as_ref()
            .ok_or_else(|| "host service command channel is closed".to_owned())?
            .try_send(command)
            .map_err(|error| match error {
                mpsc::error::TrySendError::Full(_) => {
                    "host service command queue is full".to_owned()
                }
                mpsc::error::TrySendError::Closed(_) => "host service runtime is closed".to_owned(),
            })
    }

    fn start_runtime(&mut self) -> Result<(), String> {
        if self.thread.is_some() {
            return Ok(());
        }
        let commands = self
            .command_receiver
            .take()
            .ok_or_else(|| "host service runtime cannot be restarted".to_owned())?;
        let sync_commands = self
            .sync_command_receiver
            .take()
            .ok_or_else(|| "host service synchronous runtime cannot be restarted".to_owned())?;
        let event_sender = self.event_sender.clone();
        let filesystem_resources = self.filesystem_resources.clone();
        let standalone_shutdown = self.standalone_shutdown;
        let pools = self.database_pools.clone();
        let (ready_tx, ready_rx) = std_mpsc::sync_channel(1);
        let thread = thread::Builder::new()
            .name("vj-host-services".to_owned())
            .spawn(move || {
                let runtime = match tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                {
                    Ok(runtime) => runtime,
                    Err(error) => {
                        let _ = ready_tx.send(Err(format!(
                            "could not create host service runtime: {error}"
                        )));
                        return;
                    }
                };
                let shutdown_signal =
                    match runtime.block_on(install_shutdown_signal(standalone_shutdown)) {
                        Ok(signal) => signal,
                        Err(error) => {
                            let _ = ready_tx.send(Err(error));
                            return;
                        }
                    };
                if ready_tx.send(Ok(())).is_ok() {
                    runtime.block_on(run_services(
                        commands,
                        sync_commands,
                        event_sender,
                        filesystem_resources,
                        shutdown_signal,
                        pools,
                    ));
                }
            })
            .map_err(|error| {
                "could not start host service runtime thread: ".to_owned() + &error.to_string()
            })?;

        match ready_rx.recv_timeout(RUNTIME_START_TIMEOUT) {
            Ok(Ok(())) => {
                self.thread = Some(thread);
                Ok(())
            }
            Ok(Err(error)) => {
                let _ = thread.join();
                self.commands.take();
                Err(error)
            }
            Err(std_mpsc::RecvTimeoutError::Timeout) => {
                self.commands.take();
                self.event_sender.close();
                drop(ready_rx);
                let _ = thread.join();
                Err("timed out while starting host service runtime".to_owned())
            }
            Err(std_mpsc::RecvTimeoutError::Disconnected) => {
                let _ = thread.join();
                self.commands.take();
                Err("host service runtime stopped during startup".to_owned())
            }
        }
    }
}

impl Drop for HostServiceRuntime {
    fn drop(&mut self) {
        self.event_sender.close();
        self.commands.take();
        self.sync_commands.take();
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

async fn run_services(
    mut commands: mpsc::Receiver<HostServiceCommand>,
    mut sync_commands: mpsc::Receiver<HostServiceCommand>,
    event_sender: HostEventSender<HostEvent>,
    filesystem_resources: Arc<Mutex<crate::filesystem_runtime::ScopedResources>>,
    shutdown_signal: Option<ShutdownSignal>,
    pools: crate::database_runtime::Pools,
) {
    let transactions = crate::database_runtime::Transactions::default();
    let transaction_admission_index = crate::database_runtime::TransactionAdmissionIndex::default();
    let bcrypt_workers = std::thread::available_parallelism()
        .map_or(1, usize::from)
        .clamp(1, MAX_BCRYPT_PARALLELISM);
    let bcrypt_permits = std::sync::Arc::new(Semaphore::new(bcrypt_workers));
    let filesystem_permits = std::sync::Arc::new(Semaphore::new(FILESYSTEM_WORKERS));
    let mut filesystem_maintenance = tokio::time::interval(Duration::from_millis(50));
    let mut database_transaction_maintenance = tokio::time::interval(Duration::from_millis(100));
    let mut servers = JoinSet::new();
    let mut shutdown = shutdown_signal.map(|signal| {
        let (sender, receiver) = watch::channel(false);
        tokio::spawn(async move {
            signal.await;
            let _ = sender.send(true);
        });
        receiver
    });
    let mut shutdown_requested = false;
    loop {
        tokio::select! {
            _ = async {
                match shutdown.as_mut() {
                    Some(receiver) => { let _ = receiver.changed().await; }
                    None => pending::<()>().await,
                }
            }, if shutdown.is_some() && !shutdown_requested => {
                shutdown_requested = true;
                // Stop HTTP listeners through their shutdown watch, but keep
                // service commands available while the VJ entry unwinds.
                // The entry may need to close databases or finish other
                // lifecycle work after its awaited serve task completes.
            }
            sync_command = sync_commands.recv(), if !sync_commands.is_closed() || !sync_commands.is_empty() => match sync_command {
                Some(HostServiceCommand::QueryDatabaseSync { token, sql, parameters, response }) => {
                    let outcome = crate::database_runtime::query_sync(&pools, token, sql, parameters).await;
                    let _ = response.send(outcome);
                }
                Some(_) => unreachable!("only synchronous database queries use the priority command channel"),
                None => {}
            },
            command = commands.recv(), if servers.len() < MAX_SERVICE_TASKS => match command {
                Some(HostServiceCommand::QueryDatabaseSync { .. }) => {
                    unreachable!("synchronous database query uses its priority command channel")
                }
                Some(HostServiceCommand::ServeHttp {
                    address,
                    max_request_body_bytes,
                    callback,
                    task,
                    dispatcher,
                }) => {
                    let event_sender = event_sender.clone();
                    let shutdown = shutdown.as_ref().map(watch::Receiver::clone);
                    servers.spawn(async move {
                        dispatcher
                            .run_server(address, max_request_body_bytes, callback, task, event_sender, shutdown)
                            .await;
                    });
                }
                Some(HostServiceCommand::ListenHttp { listener, body_limit, callback, dispatcher, control }) => {
                    let events = event_sender.clone();
                    let shutdown = shutdown.as_ref().map(watch::Receiver::clone);
                    servers.spawn(async move {
                        control.run(listener, body_limit, dispatcher, callback, events, shutdown).await;
                    });
                }
                Some(HostServiceCommand::WaitHttpEvent { event, task }) => {
                    let events = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = event.await.map(HostValue::Integer)
                            .map_err(|_| "HTTP event stream was dropped".to_owned());
                        let _ = events.send(HostEvent::TaskCompletion(crate::execution::HostTaskCompletion { task, outcome })).await;
                    });
                }
                Some(HostServiceCommand::SendHttpFile { dispatcher, token, owner, file, task }) => {
                    let events = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = dispatcher.send_live_file(token, owner, file).await;
                        let _ = events.send(HostEvent::TaskCompletion(crate::execution::HostTaskCompletion { task, outcome })).await;
                    });
                }
                Some(HostServiceCommand::WaitHttpDrain { drain, task }) => {
                    let events = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = drain.wait().await.map(|()| HostValue::Null);
                        let _ = events.send(HostEvent::TaskCompletion(crate::execution::HostTaskCompletion { task, outcome })).await;
                    });
                }
                Some(HostServiceCommand::OpenDatabase { url, token, task }) => {
                    let pools = pools.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::open(&pools, token, url).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::QueryDatabase { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_with_admission(
                            admission,
                            sql,
                            parameters,
                            Some(scope),
                        )
                        .await;
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::QueryDatabaseOrNull { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_or_null_with_admission(
                            admission, sql, parameters, scope,
                        )
                        .await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseBatchOrNull {
                    token,
                    batch,
                    scope,
                    task,
                }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_batch_with_admission(
                            admission, batch, scope,
                        )
                        .await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::ExecuteDatabase { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_with_admission(
                            admission,
                            sql,
                            parameters,
                            Some(scope),
                        )
                        .await;
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseOrNull { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_or_null_with_admission(
                            admission, sql, parameters, scope,
                        )
                        .await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseTransactionOrNull { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::indexed_transaction_admission(&transaction_admission_index, token);
                    let completion_admission = admission.as_ref().ok().cloned();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_transaction_or_null_with_admission(admission, &transactions, token, sql, parameters, Some(scope)).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::CloseDatabase { token, task }) => {
                    match crate::database_runtime::start_close(&pools, token).await {
                        Ok(database) => {
                            let transactions = transactions.clone();
                            let index = transaction_admission_index.clone();
                            let event_sender = event_sender.clone();
                            servers.spawn(async move {
                                let outcome = crate::database_runtime::close_admitted(database.clone(), &transactions).await;
                                crate::database_runtime::forget_database_transactions(&index, &database);
                                send_database_completion(event_sender, task, outcome).await;
                            });
                        }
                        Err(error) => {
                            send_database_completion(event_sender.clone(), task, Err(error)).await;
                        }
                    }
                }
                Some(HostServiceCommand::BeginDatabaseTransaction { database_token, transaction_token, scope, task }) => {
                    let admission = crate::database_runtime::admit_pool_operation(&pools, database_token).await;
                    let completion_admission = admission.as_ref().ok().cloned();
                    let database = admission.as_ref().ok().map(crate::database_runtime::PoolOperation::database);
                    let transactions = transactions.clone();
                    let index = transaction_admission_index.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::begin_with_admission(admission, &transactions, transaction_token, Some(scope)).await;
                        if outcome.is_ok() {
                            if let Some(database) = database {
                                crate::database_runtime::remember_transaction_database(&index, transaction_token, database);
                            }
                        }
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::QueryDatabaseTransaction { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::indexed_transaction_admission(&transaction_admission_index, token);
                    let completion_admission = admission.as_ref().ok().cloned();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_transaction_with_admission(admission, &transactions, token, sql, parameters, Some(scope)).await;
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::QueryDatabaseTransactionOrNull { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::indexed_transaction_admission(&transaction_admission_index, token);
                    let completion_admission = admission.as_ref().ok().cloned();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_transaction_or_null_with_admission(admission, &transactions, token, sql, parameters, Some(scope)).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseTransaction { token, sql, parameters, scope, task }) => {
                    let admission = crate::database_runtime::indexed_transaction_admission(&transaction_admission_index, token);
                    let completion_admission = admission.as_ref().ok().cloned();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_transaction_with_admission(admission, &transactions, token, sql, parameters, Some(scope)).await;
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::FinishDatabaseTransaction { token, commit, scope, task }) => {
                    let admission = crate::database_runtime::indexed_transaction_admission(&transaction_admission_index, token);
                    let completion_admission = admission.as_ref().ok().cloned();
                    let transactions = transactions.clone();
                    let index = transaction_admission_index.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::finish_transaction_with_admission(admission, &transactions, token, commit, Some(scope)).await;
                        crate::database_runtime::forget_transaction_database(&index, token);
                        send_database_completion(event_sender, task, outcome).await;
                        drop(completion_admission);
                    });
                }
                Some(HostServiceCommand::Sleep { duration, task }) => {
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        tokio::time::sleep(duration).await;
                        let _ = event_sender.send(HostEvent::TaskCompletion(
                            crate::execution::HostTaskCompletion {
                                task,
                                outcome: Ok(HostValue::Null),
                            },
                        )).await;
                    });
                }
                Some(HostServiceCommand::BcryptVerify { password, hash, task }) => {
                    let event_sender = event_sender.clone();
                    let permits = bcrypt_permits.clone();
                    servers.spawn(async move {
                        let outcome = verify_bcrypt_bounded(password, hash, permits).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::Filesystem {
                    operation,
                    path,
                    contents,
                    cwd,
                    scope,
                    resources,
                    _budget,
                    task,
                }) => {
                    let event_sender = event_sender.clone();
                    let permits = filesystem_permits.clone();
                    servers.spawn(async move {
                        let outcome = match permits.acquire_owned().await {
                            Ok(worker_permit) => tokio::task::spawn_blocking(move || {
                                let _budget = _budget;
                                let _worker_permit = worker_permit;
                                crate::filesystem_runtime::run_async(
                                    &cwd,
                                    &scope,
                                    operation,
                                    &path,
                                    &contents,
                                    &resources,
                                )
                            })
                            .await
                            .map_err(|error| format!("filesystem worker failed: {error}"))
                            .and_then(|outcome| outcome),
                            Err(_) => Err("filesystem worker pool is closed".to_owned()),
                        }
                        .map(HostValue::Boolean);
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::HttpsTransfer {
                    metadata_path,
                    options,
                    cwd,
                    scope,
                    _permit,
                    task,
                }) => {
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let _permit = _permit;
                        let outcome = Ok(HostValue::Boolean(
                            crate::https_runtime::run_transfer(
                                &cwd,
                                &scope,
                                &metadata_path,
                                &options,
                            )
                            .await,
                        ));
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                None => {
                    if shutdown_requested {
                        while servers.join_next().await.is_some() {}
                    } else {
                        servers.abort_all();
                        while servers.join_next().await.is_some() {}
                    }
                    crate::database_runtime::close_all(&pools, &transactions).await;
                    return;
                }
            },
            Some(_) = servers.join_next(), if !servers.is_empty() => {}
            _ = filesystem_maintenance.tick(), if filesystem_has_scoped_resources(&filesystem_resources) => {
                crate::filesystem_runtime::prune_scopes(&filesystem_resources);
            }
            _ = database_transaction_maintenance.tick() => {
                if let Err(error) = crate::database_runtime::rollback_unowned_transactions(&transactions).await {
                    eprintln!("{error}");
                }
                crate::database_runtime::prune_transaction_admission_index(&transaction_admission_index, &transactions).await;
            }
        }
    }
}

fn filesystem_has_scoped_resources(
    resources: &Mutex<crate::filesystem_runtime::ScopedResources>,
) -> bool {
    !resources
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
        .is_empty()
}

async fn verify_bcrypt_bounded(
    password: String,
    hash: String,
    permits: std::sync::Arc<Semaphore>,
) -> Result<HostValue, String> {
    use std::str::FromStr as _;

    let Ok(parts) = bcrypt::HashParts::from_str(&hash) else {
        return Ok(HostValue::Boolean(false));
    };
    if parts.get_cost() > MAX_BCRYPT_COST {
        return Ok(HostValue::Boolean(false));
    }
    let permit = permits
        .acquire_owned()
        .await
        .map_err(|_| "bcrypt worker pool is closed".to_owned())?;
    let result = tokio::task::spawn_blocking(move || {
        let _permit = permit;
        bcrypt::verify(password.as_bytes(), &hash).unwrap_or(false)
    })
    .await
    .map_err(|error| format!("bcrypt worker failed: {error}"))?;
    Ok(HostValue::Boolean(result))
}

async fn send_database_completion(
    event_sender: HostEventSender<HostEvent>,
    task: TaskId,
    outcome: Result<HostValue, String>,
) {
    let _ = event_sender
        .send(HostEvent::TaskCompletion(
            crate::execution::HostTaskCompletion { task, outcome },
        ))
        .await;
}

#[cfg(all(test, unix))]
mod tests {
    use super::install_shutdown_signal;
    use std::process::Command;
    use std::time::Duration;

    #[test]
    fn standalone_shutdown_observes_sigterm() {
        crate::isolated_test_process::run(
            "http-graceful-shutdown",
            "host_service_runtime::tests::standalone_shutdown_observes_sigterm",
            || {
                tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap()
                    .block_on(async {
                        let signal = install_shutdown_signal(true)
                            .await
                            .unwrap()
                            .expect("standalone mode installs a signal owner");
                        let waiter = tokio::spawn(signal);
                        tokio::task::yield_now().await;
                        let pid = std::process::id().to_string();
                        let status = Command::new("/bin/kill")
                            .args(["-TERM", pid.as_str()])
                            .status()
                            .expect("send SIGTERM to the isolated test process");
                        assert!(status.success());
                        tokio::time::timeout(Duration::from_secs(2), waiter)
                            .await
                            .expect("SIGTERM was not observed")
                            .unwrap();
                    });
            },
        );
    }
}
