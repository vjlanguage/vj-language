use std::net::SocketAddr;
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::Duration;

use tokio::net::TcpListener;
use tokio::sync::watch;
use tokio::time::Instant;

use crate::execution::{HostCallbackHandle, HostEvent, HostTaskCompletion, HostValue, TaskId};
use crate::host_event_queue::HostEventSender;
use crate::http_runtime::{HttpConnections, HttpDispatcher, accept_tracked_connections};
use crate::types::ExternalNominalType;

#[derive(Clone, Copy)]
enum Close {
    Graceful,
    Deadline(Instant),
}

#[derive(Clone, Copy)]
pub(crate) enum ShutdownResult {
    Drained,
    DeadlineExceeded,
}

impl ShutdownResult {
    fn variant(self) -> &'static str {
        match self {
            Self::Drained => "Drained",
            Self::DeadlineExceeded => "DeadlineExceeded",
        }
    }
}

type Outcome = Result<ShutdownResult, String>;

#[derive(Default)]
struct Observers {
    outcome: Option<Outcome>,
    tasks: Vec<TaskId>,
}

pub(crate) struct HttpListener {
    address: SocketAddr,
    close: watch::Sender<Option<Close>>,
    observers: Mutex<Observers>,
    connections: Arc<HttpConnections>,
}

impl HttpListener {
    pub(crate) fn new(address: SocketAddr) -> Self {
        Self {
            address,
            close: watch::channel(None).0,
            observers: Mutex::new(Observers::default()),
            connections: Arc::new(HttpConnections::default()),
        }
    }

    fn observers(&self) -> MutexGuard<'_, Observers> {
        self.observers
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner)
    }

    pub(crate) fn address(&self) -> Option<SocketAddr> {
        let observers = self.observers();
        (observers.outcome.is_none() && self.close.borrow().is_none()).then_some(self.address)
    }

    pub(crate) fn close(&self, timeout: Option<Duration>) -> Result<(), String> {
        let request = match timeout {
            None => Close::Graceful,
            Some(timeout) => {
                Close::Deadline(Instant::now().checked_add(timeout).ok_or_else(|| {
                    "HTTP shutdown deadline is outside the timer range".to_owned()
                })?)
            }
        };
        self.close.send_if_modified(|current| {
            if current.is_some() {
                return false;
            }
            *current = Some(request);
            true
        });
        Ok(())
    }

    pub(crate) fn next_event(&self) -> Result<tokio::sync::oneshot::Receiver<i64>, String> {
        self.connections.next_event()
    }

    pub(crate) fn configure_timeout(&self, key: i64, milliseconds: i64) -> Result<bool, String> {
        if self.address().is_none() {
            return Ok(false);
        }
        self.connections.configure_timeout(key, milliseconds)
    }

    pub(crate) fn socket_read(&self, id: i64) -> Result<bytes::Bytes, String> {
        self.connections.read(id)
    }

    pub(crate) fn socket_write(&self, id: i64, bytes: bytes::Bytes, finish: bool) -> Result<bool, String> {
        self.connections.write(id, bytes, finish)
    }

    pub(crate) fn socket_control(&self, id: i64, key: i64, value: i64) -> Result<i64, String> {
        self.connections.control(id, key, value)
    }

    pub(crate) fn disconnect(&self, target: i64) -> bool {
        if self.observers().outcome.is_some() {
            return false;
        }
        self.connections.disconnect(target);
        true
    }

    pub(crate) fn observe(&self, task: TaskId) -> Option<Result<HostValue, String>> {
        let mut observers = self.observers();
        if let Some(outcome) = &observers.outcome {
            return Some(shutdown_value(outcome.clone()));
        }
        observers.tasks.push(task);
        None
    }

    pub(crate) async fn run(
        &self,
        listener: std::net::TcpListener,
        body_limit: usize,
        dispatcher: HttpDispatcher,
        callback: HostCallbackHandle,
        events: HostEventSender<HostEvent>,
        shutdown: Option<watch::Receiver<bool>>,
    ) {
        let result = match TcpListener::from_std(listener) {
            Ok(listener) => {
                self.serve(listener, body_limit, dispatcher, callback, shutdown)
                    .await
            }
            Err(error) => Err(format!("could not attach HTTP listener: {error}")),
        };
        self.connections.finish_events();
        let tasks = {
            let mut observers = self.observers();
            observers.outcome = Some(result.clone());
            std::mem::take(&mut observers.tasks)
        };
        for task in tasks {
            let _ = events
                .send(HostEvent::TaskCompletion(HostTaskCompletion {
                    task,
                    outcome: shutdown_value(result.clone()),
                }))
                .await;
        }
        let _ = events.send(HostEvent::CallbackRelease(callback)).await;
    }

    async fn serve(
        &self,
        listener: TcpListener,
        body_limit: usize,
        dispatcher: HttpDispatcher,
        callback: HostCallbackHandle,
        mut shutdown: Option<watch::Receiver<bool>>,
    ) -> Outcome {
        let (stop, stopped) = watch::channel(false);
        let workers = [(dispatcher, callback)];
        let serving =
            accept_tracked_connections(listener, &workers, body_limit, Some(stopped), Some(&self.connections));
        tokio::pin!(serving);
        let mut close = self.close.subscribe();
        let request = tokio::select! {
            result = &mut serving => return result.map(|()| ShutdownResult::Drained),
            request = close.wait_for(Option::is_some) => {
                request.expect("listener owns its close sender")
                    .expect("close watch yielded a request")
            },
            _ = async {
                if let Some(shutdown) = &mut shutdown {
                    let _ = shutdown.wait_for(|requested| *requested).await;
                } else {
                    std::future::pending::<()>().await;
                }
            } => Close::Graceful,
        };
        let _ = stop.send(true);
        match request {
            Close::Graceful => serving.await.map(|()| ShutdownResult::Drained),
            Close::Deadline(deadline) => match tokio::time::timeout_at(deadline, serving).await {
                Ok(result) => result.map(|()| ShutdownResult::Drained),
                Err(_) => Ok(ShutdownResult::DeadlineExceeded),
            },
        }
    }
}

fn shutdown_value(result: Outcome) -> Result<HostValue, String> {
    result.map(|result| HostValue::Enum {
        nominal: ExternalNominalType {
            module: "std.http".to_owned(),
            name: "ShutdownResult".to_owned(),
        },
        variant: result.variant().to_owned(),
        payload: Vec::new(),
    })
}
