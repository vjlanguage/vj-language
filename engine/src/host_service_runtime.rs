//! Shared asynchronous owner for process-level host services.
//!
//! The interpreter remains the sole owner of VJ values and tasks. This Tokio
//! runtime owns service tasks and routes their owned events through one bounded
//! bridge back to the interpreter owner.

use std::net::SocketAddr;
use std::sync::atomic::{AtomicI64, Ordering};
use std::sync::mpsc as std_mpsc;
use std::thread::{self, JoinHandle};
use std::time::Duration;

use tokio::sync::Semaphore;
use tokio::sync::mpsc;
use tokio::task::JoinSet;

use crate::execution::HostValue;
use crate::execution::{HostCallbackHandle, HostEvent, HostEventPoll, TaskId};
use crate::host_event_queue::{HostEventReceiver, HostEventSender, bounded};
use crate::http_runtime::HttpDispatcher;

const EVENT_CAPACITY: usize = 128;
const COMMAND_CAPACITY: usize = 128;
const MAX_SERVICE_TASKS: usize = 128;
const MAX_BCRYPT_PARALLELISM: usize = 4;
const MAX_BCRYPT_COST: u32 = 16;
const RUNTIME_START_TIMEOUT: Duration = Duration::from_secs(5);

enum HostServiceCommand {
    ServeHttp {
        address: SocketAddr,
        max_request_body_bytes: usize,
        callback: HostCallbackHandle,
        task: TaskId,
        dispatcher: HttpDispatcher,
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
        task: TaskId,
    },
    QueryDatabaseOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    ExecuteDatabase {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    ExecuteDatabaseOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    ExecuteDatabaseTransactionOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    CloseDatabase {
        token: i64,
        task: TaskId,
    },
    BeginDatabaseTransaction {
        database_token: i64,
        transaction_token: i64,
        task: TaskId,
    },
    QueryDatabaseTransaction {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    QueryDatabaseTransactionOrNull {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    ExecuteDatabaseTransaction {
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    },
    FinishDatabaseTransaction {
        token: i64,
        commit: bool,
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
}

/// Lazy process-wide Tokio owner and bounded event bridge for async services.
pub(crate) struct HostServiceRuntime {
    event_sender: HostEventSender<HostEvent>,
    event_receiver: HostEventReceiver<HostEvent>,
    commands: Option<mpsc::Sender<HostServiceCommand>>,
    command_receiver: Option<mpsc::Receiver<HostServiceCommand>>,
    thread: Option<JoinHandle<()>>,
    next_database_token: AtomicI64,
    next_transaction_token: AtomicI64,
}

impl HostServiceRuntime {
    pub(crate) fn new() -> Result<Self, String> {
        let (event_sender, event_receiver) = bounded(EVENT_CAPACITY)
            .map_err(|error| format!("invalid host event queue capacity: {error:?}"))?;
        let (commands, command_receiver) = mpsc::channel(COMMAND_CAPACITY);
        Ok(Self {
            event_sender,
            event_receiver,
            commands: Some(commands),
            command_receiver: Some(command_receiver),
            thread: None,
            next_database_token: AtomicI64::new(1),
            next_transaction_token: AtomicI64::new(1),
        })
    }

    pub(crate) fn event_sender(&self) -> HostEventSender<HostEvent> {
        self.event_sender.clone()
    }

    pub(crate) fn poll_event(&self, timeout: Duration) -> HostEventPoll {
        self.event_receiver.poll_host_event(timeout)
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
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabase {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_query_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseOrNull {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_execute(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabase {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_execute_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseOrNull {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_close(&mut self, token: i64, task: TaskId) -> Result<(), String> {
        self.submit_database(HostServiceCommand::CloseDatabase { token, task })
    }

    pub(crate) fn submit_database_transaction_begin(
        &mut self,
        database_token: i64,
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
            task,
        })
    }

    pub(crate) fn submit_database_transaction_query(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseTransaction {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_execute(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseTransaction {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_query_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::QueryDatabaseTransactionOrNull {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_execute_or_null(
        &mut self,
        token: i64,
        sql: String,
        parameters: Vec<HostValue>,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::ExecuteDatabaseTransactionOrNull {
            token,
            sql,
            parameters,
            task,
        })
    }

    pub(crate) fn submit_database_transaction_finish(
        &mut self,
        token: i64,
        commit: bool,
        task: TaskId,
    ) -> Result<(), String> {
        self.submit_database(HostServiceCommand::FinishDatabaseTransaction {
            token,
            commit,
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
        let event_sender = self.event_sender.clone();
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
                if ready_tx.send(Ok(())).is_ok() {
                    runtime.block_on(run_services(commands, event_sender));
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
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

async fn run_services(
    mut commands: mpsc::Receiver<HostServiceCommand>,
    event_sender: HostEventSender<HostEvent>,
) {
    let pools = crate::database_runtime::Pools::default();
    let transactions = crate::database_runtime::Transactions::default();
    let bcrypt_workers = std::thread::available_parallelism()
        .map_or(1, usize::from)
        .clamp(1, MAX_BCRYPT_PARALLELISM);
    let bcrypt_permits = std::sync::Arc::new(Semaphore::new(bcrypt_workers));
    let mut servers = JoinSet::new();
    loop {
        tokio::select! {
            command = commands.recv(), if servers.len() < MAX_SERVICE_TASKS => match command {
                Some(HostServiceCommand::ServeHttp {
                    address,
                    max_request_body_bytes,
                    callback,
                    task,
                    dispatcher,
                }) => {
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        dispatcher
                            .run_server(address, max_request_body_bytes, callback, task, event_sender)
                            .await;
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
                Some(HostServiceCommand::QueryDatabase { token, sql, parameters, task }) => {
                    let pools = pools.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query(&pools, token, sql, parameters).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::QueryDatabaseOrNull { token, sql, parameters, task }) => {
                    let pools = pools.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_or_null(&pools, token, sql, parameters).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                    });
                }
                Some(HostServiceCommand::ExecuteDatabase { token, sql, parameters, task }) => {
                    let pools = pools.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute(&pools, token, sql, parameters).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseOrNull { token, sql, parameters, task }) => {
                    let pools = pools.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_or_null(&pools, token, sql, parameters).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseTransactionOrNull { token, sql, parameters, task }) => {
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_transaction_or_null(&transactions, token, sql, parameters).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                    });
                }
                Some(HostServiceCommand::CloseDatabase { token, task }) => {
                    let pools = pools.clone();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::close(&pools, &transactions, token).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::BeginDatabaseTransaction { database_token, transaction_token, task }) => {
                    let pools = pools.clone();
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::begin(&pools, &transactions, database_token, transaction_token).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::QueryDatabaseTransaction { token, sql, parameters, task }) => {
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_transaction(&transactions, token, sql, parameters).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::QueryDatabaseTransactionOrNull { token, sql, parameters, task }) => {
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::query_transaction_or_null(&transactions, token, sql, parameters).await;
                        send_database_completion(event_sender, task, Ok(outcome)).await;
                    });
                }
                Some(HostServiceCommand::ExecuteDatabaseTransaction { token, sql, parameters, task }) => {
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::execute_transaction(&transactions, token, sql, parameters).await;
                        send_database_completion(event_sender, task, outcome).await;
                    });
                }
                Some(HostServiceCommand::FinishDatabaseTransaction { token, commit, task }) => {
                    let transactions = transactions.clone();
                    let event_sender = event_sender.clone();
                    servers.spawn(async move {
                        let outcome = crate::database_runtime::finish_transaction(&transactions, token, commit).await;
                        send_database_completion(event_sender, task, outcome).await;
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
                None => {
                    servers.abort_all();
                    while servers.join_next().await.is_some() {}
                    crate::database_runtime::close_all(&pools, &transactions).await;
                    return;
                }
            },
            Some(_) = servers.join_next(), if !servers.is_empty() => {}
        }
    }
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
