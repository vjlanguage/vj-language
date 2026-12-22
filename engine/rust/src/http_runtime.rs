//! HTTP/1 transport tasks hosted by the process-wide host-service runtime.
//!
//! Socket and protocol state stays in this module. The interpreter retains
//! ownership of VJ values, callbacks, and tasks; only owned request DTOs and
//! completion events cross the bounded host event bridge.

use std::collections::{HashMap, VecDeque};
use std::io;
use std::net::SocketAddr;
use std::pin::Pin;
use std::task::{Context, Poll};
use std::time::Duration;
use std::sync::atomic::{AtomicU64, AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, MutexGuard};

use bytes::Bytes;
use http_body_util::BodyExt;
use hyper::body::{Body, Frame, Incoming, SizeHint};
use hyper::server::conn::http1;
use hyper::service::service_fn;
use hyper::{Request, Response, StatusCode};
use hyper_util::rt::{TokioIo, TokioTimer};
use tokio::io::{AsyncRead, AsyncReadExt, AsyncWrite, AsyncWriteExt, ReadBuf};
use tokio::net::{TcpListener, TcpStream};
use tokio::sync::{Notify, mpsc, oneshot, watch};

use crate::execution::{
    HostCallbackHandle, HostCallbackId, HostCallbackInvocation, HostEvent, HostTaskCompletion,
    HostValue, TaskId,
};
use crate::host_event_queue::HostEventSender;

pub use crate::http_response_builder::HttpResponse;
use crate::http_response_builder::{HttpBody, build_live_file_response, build_response, full_body};

use crate::http_live_response::{HttpReply, LiveResponse, ReplySender};

enum PendingResponse {
    Buffered(ReplySender),
    Live { response: LiveResponse, is_head: bool },
}

struct PendingRequest {
    response: PendingResponse,
    body: RequestBody,
    trailers: Arc<[String]>,
}

enum RequestBody {
    Unread(Bytes),
    Chunks,
    Collected,
}

struct PendingRequestGuard<'a> {
    pending: &'a Mutex<HashMap<HostCallbackId, PendingRequest>>,
    key: Option<HostCallbackId>,
}

impl Drop for PendingRequestGuard<'_> {
    fn drop(&mut self) {
        if let Some(key) = self.key {
            lock_recover(self.pending).remove(&key);
        }
    }
}

/// Thread-safe request/reply bridge shared by HTTP connections and ProcessHost.
#[derive(Clone)]
pub(crate) struct HttpDispatcher {
    sender: HostEventSender<HostEvent>,
    pending: Arc<Mutex<HashMap<HostCallbackId, PendingRequest>>>,
    request_capabilities: bool,
    live_responses: bool,
    next_request: Arc<AtomicU64>,
}

impl HttpDispatcher {
    pub(crate) fn new(sender: HostEventSender<HostEvent>) -> Self {
        Self {
            sender,
            pending: Arc::new(Mutex::new(HashMap::new())),
            request_capabilities: false,
            live_responses: false,
            next_request: Arc::new(AtomicU64::new(1)),
        }
    }

    pub(crate) fn with_request_capabilities(mut self, present: bool) -> Self {
        self.request_capabilities = present;
        self
    }

    pub(crate) fn with_live_responses(mut self, live: bool) -> Self {
        self.live_responses = live;
        self
    }

    pub(crate) fn live_response<T>(
        &self,
        token: i64,
        caller: Option<HostCallbackId>,
        operation: impl FnOnce(&mut LiveResponse, bool) -> T,
    ) -> Result<T, String> {
        let key = request_key_from_token(token, caller)?;
        let mut pending = lock_recover(&self.pending);
        let request = pending.get_mut(&key).ok_or("HTTP response is no longer active")?;
        let PendingResponse::Live { response, is_head } = &mut request.response else {
            return Err("HTTP response handle is not a live exchange".to_owned());
        };
        Ok(operation(response, *is_head))
    }

    pub(crate) async fn send_live_file(
        &self,
        token: i64,
        owner: Option<HostCallbackId>,
        file: HttpResponse,
    ) -> Result<HostValue, String> {
        let is_head = self.live_response(token, owner, |response, is_head| {
            response.accepts_reply().then_some(is_head)
        })?.ok_or("HTTP file transfer requires an uncommitted response")?;
        let removal_path = file.remove_file_after_open.then(|| file.file_path.clone());
        let mut response = match build_live_file_response(file, is_head).await {
            Ok(response) => response,
            Err(error) => {
                let status = match error.kind() {
                    io::ErrorKind::NotFound => 404,
                    io::ErrorKind::InvalidInput => 400,
                    _ => 500,
                };
                return Ok(file_transfer_result(1, status, &error.to_string(), false));
            }
        };
        let response_status = response.status().as_u16();
        let status = i64::from(response_status);
        let suppressed = crate::http_response_body::for_response(response_status, is_head, 0).suppress_body;
        let length: u64 = response.headers().get(hyper::header::CONTENT_LENGTH)
            .and_then(|value| value.to_str().ok())
            .and_then(|value| value.parse().ok())
            .unwrap_or(0);
        let (complete, completion) = oneshot::channel();
        response.extensions_mut().insert(FileCompletion {
            length: if suppressed { 0 } else { length },
            sender: Arc::new(Mutex::new(Some(complete))),
        });
        let published = self.live_response(token, owner, |live, _| {
            if !live.accepts_reply() {
                return Ok(false);
            }
            if let Some(path) = removal_path.filter(|_| !suppressed) {
                std::fs::remove_file(path)?;
            }
            Ok::<_, io::Error>(live.publish(response, LiveResponse::Finished))
        });
        match published {
            Ok(Ok(true)) => {}
            Ok(Err(error)) => return Ok(file_transfer_result(1, 500, &error.to_string(), false)),
            _ => return Ok(file_transfer_result(2, status, "", false)),
        }
        match completion.await {
            Ok(Ok(())) => Ok(file_transfer_result(0, status, "", true)),
            Ok(Err(error)) => Ok(file_transfer_result(1, 500, &error, true)),
            Err(_) => Ok(file_transfer_result(2, status, "", true)),
        }
    }

    pub(crate) fn read_request_body(
        &self,
        token: i64,
        caller: Option<HostCallbackId>,
        collect: bool,
    ) -> Result<Bytes, String> {
        if token == 0 {
            return Ok(Bytes::new());
        }
        let key = request_key_from_token(token, caller)?;
        let mut pending = lock_recover(&self.pending);
        let request = pending.get_mut(&key)
            .ok_or_else(|| "HTTP request body is no longer active".to_owned())?;
        match (&mut request.body, collect) {
            (RequestBody::Unread(bytes), collect) => {
                let result = std::mem::take(bytes);
                request.body = if collect { RequestBody::Collected } else { RequestBody::Chunks };
                Ok(result)
            }
            (RequestBody::Chunks, false) => Ok(Bytes::new()),
            (RequestBody::Chunks, true) => Err("HTTP request body is already being read as chunks".to_owned()),
            (RequestBody::Collected, true) => Err("HTTP request body can only be collected once".to_owned()),
            (RequestBody::Collected, false) => Err("HTTP request body was collected".to_owned()),
        }
    }

    pub(crate) fn request_trailers(
        &self, token: i64, caller: Option<HostCallbackId>,
    ) -> Result<Arc<[String]>, String> {
        if token == 0 {
            return Ok(Arc::from([]));
        }
        let key = request_key_from_token(token, caller)?;
        let pending = lock_recover(&self.pending);
        pending.get(&key)
            .map(|request| Arc::clone(&request.trailers))
            .ok_or_else(|| "HTTP request trailers are no longer active".to_owned())
    }

    pub(crate) fn complete_callback(
        &self,
        request: HostCallbackId,
        outcome: Result<HttpResponse, String>,
    ) -> Result<(), String> {
        self.complete_handler(request, outcome.map(Some))
    }

    pub(crate) fn complete_handler(
        &self,
        request: HostCallbackId,
        outcome: Result<Option<HttpResponse>, String>,
    ) -> Result<(), String> {
        if let Some(pending) = lock_recover(&self.pending).remove(&request) {
            // The connection may have gone away before the callback settled.
            match pending.response {
                PendingResponse::Buffered(reply) => {
                    let _ = reply.send(outcome.and_then(|response| {
                        response.map(HttpReply::Buffered)
                            .ok_or_else(|| "HTTP handler returned no response".to_owned())
                    }));
                }
                PendingResponse::Live { response, .. } => {
                    let error = outcome.err().unwrap_or_else(|| "live HTTP handler returned without ending its response".to_owned());
                    response.abort(error);
                }
            }
        }
        Ok(())
    }

    pub(crate) async fn run_server(
        &self,
        address: SocketAddr,
        max_request_body_bytes: usize,
        callback: HostCallbackHandle,
        task: TaskId,
        event_sender: HostEventSender<HostEvent>,
        shutdown: Option<watch::Receiver<bool>>,
    ) {
        run_registered_http_workers(
            vec![HttpWorkerRegistration {
                address,
                max_request_body_bytes,
                dispatcher: self.clone(),
                callback,
                task,
                event_sender,
            }],
            shutdown,
        )
        .await;
    }

    async fn enqueue_request(
        &self,
        callback: HostCallbackHandle,
        mut fields: Vec<(String, HostValue)>,
        body: Bytes,
        trailers: Arc<[String]>,
        is_head: bool,
    ) -> Result<(PendingRequestGuard<'_>, oneshot::Receiver<Result<HttpReply, String>>), String> {
        let request = self
            .next_request
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1).filter(|next| *next <= i64::MAX as u64)
            })
            .map(HostCallbackId)
            .map_err(|_| "HTTP callback request ID space is exhausted".to_owned())?;
        let (reply_tx, reply_rx) = oneshot::channel();
        if self.request_capabilities {
            fields.push(("bodyStreamToken".to_owned(), HostValue::Integer(request.0 as i64)));
            fields.push(("nodeRequest".to_owned(), HostValue::Null));
        }
        let mut arguments = vec![HostValue::Struct { nominal: request_key(), fields }];
        let response = if self.live_responses {
            arguments.push(HostValue::Struct {
                nominal: crate::types::ExternalNominalType { module: "std.http".to_owned(), name: "ResponseHandle".to_owned() },
                fields: vec![("token".to_owned(), HostValue::Integer(request.0 as i64))],
            });
            PendingResponse::Live { response: LiveResponse::Waiting(reply_tx), is_head }
        } else {
            PendingResponse::Buffered(reply_tx)
        };
        lock_recover(&self.pending).insert(request, PendingRequest {
            response,
            body: RequestBody::Unread(body),
            trailers,
        });
        let guard = PendingRequestGuard { pending: &self.pending, key: Some(request) };
        let event = HostEvent::Callback(HostCallbackInvocation {
            request,
            callback,
            arguments,
        });
        // The shared bounded queue applies backpressure across every host service.
        if self.sender.send(event).await.is_err() {
            return Err("VJ host event queue is closed".to_owned());
        }
        Ok((guard, reply_rx))
    }

    async fn handle_request(
        &self,
        request: Request<Incoming>,
        callback: HostCallbackHandle,
        peer: SocketAddr,
        max_request_body_bytes: usize,
    ) -> Result<Response<HttpBody>, io::Error> {
        let request_target = match crate::http_request_target::parse(request.uri()) {
            Ok(target) => target,
            Err(_) => {
                return Ok(Response::builder()
                    .status(StatusCode::BAD_REQUEST)
                    .header(hyper::header::CONNECTION, "close")
                    .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
                    .body(full_body(Bytes::from_static(b"invalid request target")))
                    .expect("static request-target error response is valid"));
            }
        };
        if crate::http_request_framing::validate(request.headers()).is_err() {
            return Ok(Response::builder()
                .status(StatusCode::BAD_REQUEST)
                .header(hyper::header::CONNECTION, "close")
                .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
                .body(full_body(Bytes::from_static(b"invalid request framing")))
                .expect("static framing error response is valid"));
        }
        let is_head = request.method() == hyper::Method::HEAD;
        if !crate::http_content_encoding::supports_request_content_encoding(request.headers()) {
            return build_response(
                HttpResponse {
                    status: StatusCode::UNSUPPORTED_MEDIA_TYPE.as_u16(),
                    headers: vec![
                        ("accept-encoding".to_owned(), "identity".to_owned()),
                        ("connection".to_owned(), "close".to_owned()),
                        (
                            "content-type".to_owned(),
                            "text/plain; charset=utf-8".to_owned(),
                        ),
                    ],
                    body: "unsupported content encoding".to_owned(),
                    file_path: String::new(),
                    remove_file_after_open: false,
                },
                is_head,
            )
            .await;
        }
        let (parts, mut body) = request.into_parts();
        let body_limit = crate::http_request_limits::effective_limit(max_request_body_bytes);
        if body.size_hint().exact().is_some_and(|length| length > body_limit as u64) {
            return Ok(request_body_too_large());
        }
        let mut body_bytes = Vec::new();
        let mut trailers = Vec::new();
        while let Some(frame) = body.frame().await {
            let frame = frame.map_err(io::Error::other)?;
            match frame.into_data() {
                Ok(data) => {
                    if data.len() > body_limit - body_bytes.len() {
                        return Ok(request_body_too_large());
                    }
                    body_bytes.try_reserve(data.len()).map_err(io::Error::other)?;
                    body_bytes.extend_from_slice(&data);
                }
                Err(frame) => {
                    if let Ok(fields) = frame.into_trailers() {
                        for (name, value) in &fields {
                            trailers.push(name.as_str().to_owned());
                            trailers.push(crate::http_text::decode_latin1(value.as_bytes()));
                        }
                    }
                }
            }
        }
        let content_type_selection =
            crate::http_request_headers::select_content_type(&parts.headers);
        let duplicate_content_type = matches!(
            content_type_selection,
            crate::http_request_headers::ContentTypeSelection::Duplicate
        );
        let content_type = match content_type_selection {
            crate::http_request_headers::ContentTypeSelection::Single(value) => {
                crate::http_text::decode_latin1(value.as_bytes())
            }
            crate::http_request_headers::ContentTypeSelection::Missing
            | crate::http_request_headers::ContentTypeSelection::Duplicate => String::new(),
        };
        let is_multipart = crate::http_request_headers::is_multipart_form_data(&content_type);
        let raw_body = Bytes::from(body_bytes);
        let body = crate::http_text::request_body_text(&raw_body, is_multipart);
        let (multipart_parts, multipart_error) = if duplicate_content_type {
            (
                Vec::new(),
                HostValue::String(Arc::from("Duplicate request Content-Type")),
            )
        } else if is_multipart {
            let (parts, error_code) = match crate::multipart_runtime::parse(
                &content_type,
                raw_body.clone(),
                max_request_body_bytes,
                body_limit,
            )
            .await
            {
                Ok(parts) => (parts, HostValue::Null),
                Err(error) => (
                    Vec::new(),
                    HostValue::String(Arc::from(multipart_error_code(error))),
                ),
            };
            (
                parts
                    .into_iter()
                    .map(|part| HostValue::Struct {
                        nominal: multipart_part_key(),
                        fields: vec![
                            (
                                "fieldName".to_owned(),
                                HostValue::String(Arc::from(part.field_name)),
                            ),
                            (
                                "fileName".to_owned(),
                                part.file_name.map_or(HostValue::Null, |value| {
                                    HostValue::String(Arc::from(value))
                                }),
                            ),
                            (
                                "contentType".to_owned(),
                                part.content_type.map_or(HostValue::Null, |value| {
                                    HostValue::String(Arc::from(value))
                                }),
                            ),
                            (
                                "text".to_owned(),
                                part.text.map_or(HostValue::Null, |value| {
                                    HostValue::String(Arc::from(value))
                                }),
                            ),
                            ("bytes".to_owned(), HostValue::Bytes(part.bytes)),
                        ],
                    })
                    .collect(),
                error_code,
            )
        } else {
            (Vec::new(), HostValue::Null)
        };
        let mut header_names = parts
            .headers
            .keys()
            .map(|name| name.as_str().to_owned())
            .collect::<Vec<_>>();
        header_names.sort_unstable();
        let mut header_pairs = Vec::with_capacity(parts.headers.len());
        for name in header_names {
            header_pairs.extend(parts.headers.get_all(name.as_str()).iter().map(|value| {
                (
                    name.clone(),
                    if name == "host" {
                        request_target
                            .effective_authority
                            .as_deref()
                            .map(str::to_owned)
                            .unwrap_or_else(|| crate::http_text::decode_latin1(value.as_bytes()))
                    } else {
                        crate::http_text::decode_latin1(value.as_bytes())
                    },
                )
            }));
        }
        let raw_headers = header_pairs
            .iter()
            .flat_map(|(name, value)| [name.clone(), value.clone()])
            .map(|value| HostValue::String(Arc::from(value)))
            .collect::<Vec<_>>();
        let headers = header_pairs
            .into_iter()
            .map(|(name, value)| HostValue::Struct {
                nominal: header_key(),
                fields: vec![
                    ("name".to_owned(), HostValue::String(Arc::from(name))),
                    ("value".to_owned(), HostValue::String(Arc::from(value))),
                ],
            })
            .collect::<Vec<_>>();
        let trailers: Arc<[String]> = trailers.into();
        let fields = vec![
                (
                    "method".to_owned(),
                    HostValue::String(Arc::from(parts.method.as_str())),
                ),
                (
                    "path".to_owned(),
                    HostValue::String(Arc::from(request_target.path)),
                ),
                (
                    "query".to_owned(),
                    HostValue::String(Arc::from(request_target.query)),
                ),
                ("headers".to_owned(), HostValue::Array(headers)),
                ("body".to_owned(), HostValue::String(Arc::from(body))),
                ("bodyBytes".to_owned(), HostValue::Bytes(raw_body.clone())),
                (
                    "multipartParts".to_owned(),
                    HostValue::Array(multipart_parts),
                ),
                ("multipartError".to_owned(), multipart_error),
                (
                    "remoteAddress".to_owned(),
                    HostValue::String(Arc::from(peer.ip().to_string())),
                ),
                ("isSecure".to_owned(), HostValue::Boolean(false)),
                (
                    "url".to_owned(),
                    HostValue::String(Arc::from(parts.uri.to_string())),
                ),
                ("rawHeaders".to_owned(), HostValue::Array(raw_headers)),
                ("rawTrailers".to_owned(), HostValue::Array(trailers.iter()
                    .map(|value| HostValue::String(Arc::from(value.as_str()))).collect())),
                (
                    "httpVersion".to_owned(),
                    HostValue::String(Arc::from(match parts.version {
                        hyper::Version::HTTP_10 => "1.0",
                        hyper::Version::HTTP_11 => "1.1",
                        _ => "1.1",
                    })),
                ),
                (
                    "httpVersionMajor".to_owned(),
                    HostValue::Integer(match parts.version {
                        hyper::Version::HTTP_10 => 1,
                        _ => 1,
                    }),
                ),
                (
                    "httpVersionMinor".to_owned(),
                    HostValue::Integer(match parts.version {
                        hyper::Version::HTTP_10 => 0,
                        _ => 1,
                    }),
                ),
        ];
        let (mut pending, reply) = self
            .enqueue_request(callback, fields, raw_body, trailers, is_head)
            .await
            .map_err(io::Error::other)?;
        match reply.await {
            Ok(Ok(HttpReply::Live(response))) => {
                // The callback still owns the exchange after the head has been returned.
                pending.key = None;
                Ok(response)
            }
            Ok(Ok(HttpReply::Buffered(response))) => match build_response(response, is_head).await {
                Ok(response) => Ok(response),
                Err(_) => {
                    eprintln!(
                        "VJ HTTP response construction failed; returning internal error response"
                    );
                    Ok(internal_error_response(is_head).await)
                }
            },
            Ok(Err(error)) => {
                eprintln!("VJ HTTP request handler failed: {error}");
                Ok(internal_error_response(is_head).await)
            }
            Err(_) => Ok(internal_error_response(is_head).await),
        }
    }
}

/// A registration transfers transport handles only. The callback and service
/// task remain rooted by the execution owner that issued the registration.
pub(crate) struct HttpWorkerRegistration {
    pub(crate) address: SocketAddr,
    pub(crate) max_request_body_bytes: usize,
    pub(crate) dispatcher: HttpDispatcher,
    pub(crate) callback: HostCallbackHandle,
    pub(crate) task: TaskId,
    pub(crate) event_sender: HostEventSender<HostEvent>,
}

pub(crate) async fn run_registered_http_workers(
    workers: Vec<HttpWorkerRegistration>,
    shutdown: Option<watch::Receiver<bool>>,
) {
    let Some(first) = workers.first() else { return };
    let address = first.address;
    let body_limit = first.max_request_body_bytes;
    let outcome = if workers
        .iter()
        .any(|worker| worker.address != address || worker.max_request_body_bytes != body_limit)
    {
        Err("HTTP execution workers disagree on the checked listener configuration".to_owned())
    } else {
        match TcpListener::bind(address).await {
            Ok(listener) => {
                if std::env::var_os("VJ_API_STARTUP_TRACE").is_some() {
                    eprintln!(
                        "[VJ_HTTP_STARTUP] phase=listener_ready elapsed_ms={}",
                        crate::host::process_monotonic_milliseconds()
                    );
                }
                let routes: Vec<_> = workers
                    .iter()
                    .map(|worker| (worker.dispatcher.clone(), worker.callback))
                    .collect();
                accept_connections_until_shutdown(listener, &routes, body_limit, shutdown)
                    .await
                    .map(|()| HostValue::Null)
            }
            Err(error) => Err(format!(
                "could not bind HTTP listener at {address}: {error}"
            )),
        }
    };
    settle_registered_http_workers(workers, outcome).await;
}

pub(crate) async fn settle_registered_http_workers(
    workers: Vec<HttpWorkerRegistration>,
    outcome: Result<HostValue, String>,
) {
    for worker in workers {
        let _ = worker
            .event_sender
            .send(HostEvent::TaskCompletion(HostTaskCompletion {
                task: worker.task,
                outcome: outcome.clone(),
            }))
            .await;
        let _ = worker
            .event_sender
            .send(HostEvent::CallbackRelease(worker.callback))
            .await;
    }
}

async fn accept_connections(
    listener: TcpListener,
    dispatcher: HttpDispatcher,
    callback: HostCallbackHandle,
    max_request_body_bytes: usize,
) -> Result<(), String> {
    accept_connections_until_shutdown(
        listener,
        &[(dispatcher, callback)],
        max_request_body_bytes,
        None,
    )
    .await
}

#[derive(Default)]
pub(crate) struct HttpConnections {
    next_id: AtomicU64,
    header_timeout_ms: AtomicU64,
    socket_timeout_ms: AtomicU64,
    timeout_listener: std::sync::atomic::AtomicBool,
    sockets: Mutex<HashMap<u64, TrackedSocket>>,
    events: Mutex<ConnectionEvents>,
    closed_sockets: Mutex<HashMap<u64, (ClosedSocket, VecDeque<Bytes>)>>,
}

struct TrackedSocket {
    local: SocketAddr,
    peer: SocketAddr,
    active: Arc<AtomicUsize>,
    disconnect: watch::Sender<bool>,
    graceful_close: watch::Sender<bool>,
    io: Arc<Mutex<SocketIo>>,
    socket: Option<socket2::Socket>,
}

struct SocketIo {
    opening: bool,
    parse_http: bool,
    http_serving: bool,
    capture: bool,
    input: VecDeque<Bytes>,
    output: mpsc::UnboundedSender<(Bytes, bool)>,
    queued: usize,
    ending: bool,
    finished: bool,
    changed: Arc<Notify>,
    paused: bool,
    read_waker: Option<std::task::Waker>,
    timeout: Option<u64>,
    activity: tokio::time::Instant,
    timeout_notified: bool,
    timeout_listener: bool,
    activity_changed: Arc<Notify>,
    received: i64,
    written: i64,
    reset: bool,
    peer_ended: bool,
    close_after_write: bool,
}

#[derive(Clone, Copy)]
struct ClosedSocket {
    timeout: i64,
    received: i64,
    written: i64,
    reset: bool,
    ending: bool,
    finished: bool,
}

impl SocketIo {
    fn snapshot(&self) -> ClosedSocket {
        ClosedSocket {
            timeout: self.timeout.map_or(-1, |milliseconds| milliseconds as i64),
            received: self.received,
            written: self.written,
            reset: self.reset,
            ending: self.ending || self.close_after_write,
            finished: self.finished,
        }
    }

    fn activity(&mut self) {
        self.activity = tokio::time::Instant::now();
        self.timeout_notified = false;
        self.activity_changed.notify_one();
    }

    fn wake_reader(&mut self) {
        if let Some(waker) = self.read_waker.take() {
            waker.wake();
        }
        self.changed.notify_one();
    }
}

impl ClosedSocket {
    fn control(self, key: i64) -> Option<i64> {
        Some(match key {
            8 => self.timeout,
            9 => self.received,
            10 => self.written,
            22 => i64::from(self.ending),
            23 => i64::from(self.finished),
            24 => i64::from(self.reset),
            _ => return None,
        })
    }
}

const SOCKET_HIGH_WATER: usize = 64 * 1024;

fn socket_address_byte(address: SocketAddr, text: bool, index: i64) -> i64 {
    let ip = address.ip();
    if text {
        return address_byte(ip.to_string().as_bytes(), index);
    }
    match ip {
        std::net::IpAddr::V4(ip) => address_byte(&ip.octets(), index),
        std::net::IpAddr::V6(ip) => address_byte(&ip.octets(), index),
    }
}

fn address_byte(address: &[u8], index: i64) -> i64 {
    if index == -1 {
        return address.len() as i64;
    }
    usize::try_from(index).ok().and_then(|index| address.get(index))
        .map_or(0, |byte| i64::from(*byte))
}

#[derive(Default)]
struct ConnectionEvents {
    subscribed: bool,
    closed: bool,
    pending: VecDeque<i64>,
    waiter: Option<oneshot::Sender<i64>>,
}

impl ConnectionEvents {
    fn publish(&mut self, id: u64, kind: i64) {
        if self.closed || !self.subscribed {
            return;
        }
        let event = ((id as i64) << 3) | kind;
        if let Some(waiter) = self.waiter.take() {
            if waiter.send(event).is_ok() {
                return;
            }
        }
        self.pending.push_back(event);
    }
}

impl HttpConnections {
    pub(crate) fn configure_timeout(&self, key: i64, milliseconds: i64) -> Result<bool, String> {
        let milliseconds = u64::try_from(milliseconds)
            .map_err(|_| "Server timeout must be nonnegative".to_owned())?;
        match key {
            2 => {
                self.header_timeout_ms.store(milliseconds, Ordering::Relaxed);
                Ok(true)
            }
            0 => {
                self.socket_timeout_ms.store(milliseconds, Ordering::Relaxed);
                Ok(true)
            }
            5 => {
                self.timeout_listener.store(milliseconds != 0, Ordering::Relaxed);
                Ok(true)
            }
            1 | 3 | 4 | 6 => Ok(false),
            _ => Err("Unknown HTTP server timeout option".to_owned()),
        }
    }

    fn header_timeout(&self) -> Option<Duration> {
        let milliseconds = self.header_timeout_ms.load(Ordering::Relaxed);
        let duration = Duration::from_millis(milliseconds);
        (milliseconds != 0 && tokio::time::Instant::now().checked_add(duration).is_some())
            .then_some(duration)
    }

    fn register(self: &Arc<Self>, local: SocketAddr, peer: SocketAddr, socket: Option<socket2::Socket>) -> ConnectionLease {
        let id = self.next_id.fetch_add(1, Ordering::Relaxed) + 1;
        let active = Arc::new(AtomicUsize::new(0));
        let (disconnect, disconnected) = watch::channel(false);
        let (graceful_close, graceful_closing) = watch::channel(false);
        let mut sockets = self.sockets.lock().unwrap();
        let mut events = self.events.lock().unwrap();
        let (output, writes) = mpsc::unbounded_channel();
        let io = Arc::new(Mutex::new(SocketIo {
            opening: events.subscribed,
            parse_http: true,
            http_serving: false,
            capture: false,
            input: VecDeque::new(),
            output,
            queued: 0,
            ending: false,
            finished: false,
            changed: Arc::new(Notify::new()),
            paused: false,
            read_waker: None,
            timeout: Some(self.socket_timeout_ms.load(Ordering::Relaxed)).filter(|ms| *ms != 0),
            activity: tokio::time::Instant::now(),
            timeout_notified: false,
            timeout_listener: false,
            activity_changed: Arc::new(Notify::new()),
            received: 0,
            written: 0,
            reset: false,
            peer_ended: false,
            close_after_write: false,
        }));
        sockets.insert(id, TrackedSocket { local, peer, active: active.clone(), disconnect: disconnect.clone(), graceful_close: graceful_close.clone(), io: io.clone(), socket });
        events.publish(id, 1);
        ConnectionLease { id, connections: self.clone(), active, disconnected, disconnect, graceful_close, graceful_closing, io, writes: Some(writes) }
    }

    pub(crate) fn next_event(&self) -> Result<oneshot::Receiver<i64>, String> {
        let mut events = self.events.lock().unwrap();
        if events.waiter.as_ref().is_some_and(|waiter| !waiter.is_closed()) {
            return Err("HTTP server already has an event consumer".to_owned());
        }
        events.subscribed = true;
        let (send, receive) = oneshot::channel();
        if let Some(event) = events.pending.pop_front().or_else(|| events.closed.then_some(0)) {
            let _ = send.send(event);
        } else {
            events.waiter = Some(send);
        }
        Ok(receive)
    }

    fn emit(&self, id: u64, kind: i64) {
        self.events.lock().unwrap().publish(id, kind);
    }

    pub(crate) fn finish_events(&self) {
        // A shutdown deadline aborts the connection tasks before their leases drop.
        let mut sockets = self.sockets.lock().unwrap();
        for (id, socket) in sockets.drain() {
            self.record_close(id, &socket.io);
        }
        let mut events = self.events.lock().unwrap();
        events.closed = true;
        if let Some(waiter) = events.waiter.take() {
            let _ = waiter.send(0);
        }
    }

    fn record_close(&self, id: u64, socket: &Mutex<SocketIo>) {
        let mut socket = socket.lock().unwrap();
        let mut events = self.events.lock().unwrap();
        if events.subscribed && !events.closed {
            let stats = socket.snapshot();
            let input = std::mem::take(&mut socket.input);
            self.closed_sockets.lock().unwrap().insert(id, (stats, input));
            events.publish(id, 3);
        }
    }

    pub(crate) fn control(&self, id: i64, key: i64, value: i64) -> Result<i64, String> {
        let Ok(id) = u64::try_from(id) else { return Ok(i64::from(key == 0)) };
        let sockets = self.sockets.lock().unwrap();
        if key == 19 {
            if let Some(socket) = sockets.get(&id) {
                socket.io.lock().unwrap().input.clear();
            }
            return Ok(i64::from(self.closed_sockets.lock().unwrap().remove(&id).is_some()));
        }
        let Some(socket) = sockets.get(&id) else {
            let closed = self.closed_sockets.lock().unwrap();
            return Ok(closed.get(&id).and_then(|(stats, _)| stats.control(key)).unwrap_or(i64::from(key == 0)));
        };
        match key {
            0 => Ok(0),
            1 => {
                let timeout = u64::try_from(value).map_err(|_| "Socket timeout must be nonnegative")?;
                let mut io = socket.io.lock().unwrap();
                io.timeout = Some(timeout);
                io.activity();
                Ok(1)
            }
            2 => Ok(i64::from(socket.socket.as_ref().is_some_and(|socket| socket.set_tcp_nodelay(value != 0).is_ok()))),
            3 => Ok(i64::from(socket.socket.as_ref().is_some_and(|socket| {
                let enabled = value >= 0;
                socket.set_keepalive(enabled).is_ok() && (value < 1000 || {
                    let time = Duration::from_secs((value as u64 / 1000).min(i32::MAX as u64));
                    let keepalive = socket2::TcpKeepalive::new().with_time(time);
                    #[cfg(any(target_os = "linux", target_os = "macos"))]
                    let keepalive = keepalive.with_interval(Duration::from_secs(1)).with_retries(10);
                    socket.set_tcp_keepalive(&keepalive).is_ok()
                })
            }))),
            8..=10 | 22..=24 => Ok(socket.io.lock().unwrap().snapshot().control(key).unwrap()),
            11 => {
                socket.io.lock().unwrap().timeout_listener = value != 0;
                Ok(1)
            }
            12 => {
                let mut io = socket.io.lock().unwrap();
                io.paused = value != 0;
                io.wake_reader();
                Ok(1)
            }
            13 => Ok(i64::from(socket.io.lock().unwrap().paused)),
            17 => {
                let handle = socket.socket.as_ref().ok_or("Socket is unavailable")?;
                handle.set_linger(Some(Duration::ZERO)).map_err(|error| error.to_string())?;
                socket.disconnect.send_replace(true);
                Ok(1)
            }
            18 => {
                let mut io = socket.io.lock().unwrap();
                io.close_after_write = true;
                if io.queued == 0 {
                    if io.http_serving {
                        socket.graceful_close.send_replace(true);
                    } else {
                        socket.disconnect.send_replace(true);
                    }
                }
                Ok(1)
            }
            4 => Ok(i64::from(socket.peer.port())),
            5 => Ok(i64::from(socket.local.port())),
            6 | 15 => Ok(socket_address_byte(socket.peer, key == 15, value)),
            7 | 16 => Ok(socket_address_byte(socket.local, key == 16, value)),
            14 => Ok(socket.io.lock().unwrap().queued as i64),
            21 => {
                let io = socket.io.lock().unwrap();
                Ok(i64::from(!io.ending && !io.close_after_write && io.queued >= SOCKET_HIGH_WATER))
            }
            20 | 25 => {
                let mut io = socket.io.lock().unwrap();
                io.capture = value != 0;
                if key == 25 {
                    io.opening = false;
                }
                io.changed.notify_one();
                Ok(1)
            }
            26 => {
                let mut io = socket.io.lock().unwrap();
                io.parse_http = value != 0;
                io.wake_reader();
                Ok(1)
            }
            _ => Err(format!("socket control {key} is unavailable in the Rust HTTP transport")),
        }
    }

    pub(crate) fn read(&self, id: i64) -> Result<Bytes, String> {
        let id = u64::try_from(id).map_err(|_| "Socket data event has no pending input")?;
        let sockets = self.sockets.lock().unwrap();
        let input = if let Some(socket) = sockets.get(&id) {
            let mut io = socket.io.lock().unwrap();
            let input = io.input.pop_front();
            io.wake_reader();
            input
        } else {
            self.closed_sockets.lock().unwrap().get_mut(&id)
                .and_then(|(_, input)| input.pop_front())
        };
        input.ok_or_else(|| "Socket data event has no pending input".to_owned())
    }

    pub(crate) fn write(&self, id: i64, bytes: Bytes, finish: bool) -> Result<bool, String> {
        let sockets = self.sockets.lock().unwrap();
        let Some(socket) = u64::try_from(id).ok().and_then(|id| sockets.get(&id)) else {
            return Ok(false);
        };
        let mut io = socket.io.lock().unwrap();
        if io.ending || io.close_after_write {
            return Ok(false);
        }
        if bytes.is_empty() && !finish {
            return Ok(io.queued < SOCKET_HIGH_WATER);
        }
        if bytes.len() > i32::MAX as usize {
            return Err("Socket write exceeds transport capacity".to_owned());
        }
        let queued = io.queued.checked_add(bytes.len()).ok_or("Socket write exceeds transport capacity")?;
        if io.output.send((bytes, finish)).is_err() {
            return Ok(false);
        }
        io.queued = queued;
        io.ending = finish;
        Ok(queued < SOCKET_HIGH_WATER)
    }

    pub(crate) fn disconnect(&self, target: i64) {
        for (&id, socket) in self.sockets.lock().unwrap().iter() {
            if target == -1 || u64::try_from(target) == Ok(id)
                || (target == 0 && socket.active.load(Ordering::Acquire) == 0
                    && socket.io.lock().unwrap().queued == 0)
            {
                socket.disconnect.send_replace(true);
            }
        }
    }
}

struct ConnectionLease {
    id: u64,
    connections: Arc<HttpConnections>,
    active: Arc<AtomicUsize>,
    disconnected: watch::Receiver<bool>,
    disconnect: watch::Sender<bool>,
    graceful_close: watch::Sender<bool>,
    graceful_closing: watch::Receiver<bool>,
    io: Arc<Mutex<SocketIo>>,
    writes: Option<mpsc::UnboundedReceiver<(Bytes, bool)>>,
}

impl ConnectionLease {
    fn record_reset(&self, error: &io::Error) {
        if error.kind() == io::ErrorKind::ConnectionReset {
            self.io.lock().unwrap().reset = true;
        }
    }

    async fn open(&mut self) -> bool {
        let changed = self.io.lock().unwrap().changed.clone();
        loop {
            {
                let mut io = self.io.lock().unwrap();
                if !io.opening {
                    io.http_serving = io.parse_http;
                    return io.http_serving;
                }
            }
            changed.notified().await;
        }
    }

    async fn serve_raw(&mut self, stream: &mut TcpStream) -> io::Result<()> {
        let (mut reader, mut writer) = stream.split();
        let changed = self.io.lock().unwrap().changed.clone();
        let mut buffer = [0; 8192];
        let read = async {
            loop {
                if { let io = self.io.lock().unwrap(); io.paused || !io.input.is_empty() } {
                    changed.notified().await;
                    continue;
                }
                let count = tokio::select! {
                    biased;
                    _ = changed.notified() => continue,
                    result = reader.read(&mut buffer) => result?,
                };
                if count == 0 {
                    self.connections.emit(self.id, 4);
                    return Ok::<(), io::Error>(());
                }
                let mut io = self.io.lock().unwrap();
                io.received += count as i64;
                io.activity();
                if io.capture {
                    io.input.push_back(Bytes::copy_from_slice(&buffer[..count]));
                    self.connections.emit(self.id, 5);
                }
            }
        };
        let mut writes = self.writes.take().expect("raw socket owns output queue");
        let write = pump_socket_output(
            &mut writer, &mut writes, &self.io, &self.disconnect, &self.connections, self.id,
        );
        tokio::try_join!(read, write).map(|_| ())
    }
}

async fn pump_socket_output(
    writer: &mut (impl AsyncWrite + Unpin),
    writes: &mut mpsc::UnboundedReceiver<(Bytes, bool)>,
    io: &Mutex<SocketIo>,
    close: &watch::Sender<bool>,
    connections: &HttpConnections,
    id: u64,
) -> io::Result<()> {
    while let Some((bytes, finish)) = writes.recv().await {
        writer.write_all(&bytes).await?;
        if finish {
            writer.shutdown().await?;
        }
        let mut io = io.lock().unwrap();
        let pressured = io.queued >= SOCKET_HIGH_WATER;
        io.queued -= bytes.len();
        io.written += bytes.len() as i64;
        io.activity();
        if pressured && io.queued < SOCKET_HIGH_WATER && !io.ending {
            connections.emit(id, 6);
        }
        if finish {
            io.finished = true;
            connections.emit(id, 7);
        }
        if io.close_after_write && io.queued == 0 {
            close.send_replace(true);
        }
        if finish {
            break;
        }
    }
    Ok(())
}

impl Drop for ConnectionLease {
    fn drop(&mut self) {
        let mut sockets = self.connections.sockets.lock().unwrap();
        if sockets.remove(&self.id).is_some() {
            self.connections.record_close(self.id, &self.io);
        }
    }
}

async fn socket_timeout(tracked: Option<(u64, Arc<HttpConnections>, Arc<Mutex<SocketIo>>)>) {
    let Some((id, connections, io)) = tracked else { return std::future::pending().await };
    let changed = io.lock().unwrap().activity_changed.clone();
    loop {
        let notified = changed.notified();
        let deadline = {
            let io = io.lock().unwrap();
            io.timeout.filter(|ms| *ms != 0 && !io.timeout_notified)
                .and_then(|ms| io.activity.checked_add(Duration::from_millis(ms)))
        };
        let Some(deadline) = deadline else {
            notified.await;
            continue;
        };
        tokio::select! {
            biased;
            _ = notified => continue,
            _ = tokio::time::sleep_until(deadline) => {}
        }
        let mut io = io.lock().unwrap();
        if io.timeout.filter(|ms| *ms != 0)
            .and_then(|ms| io.activity.checked_add(Duration::from_millis(ms))) != Some(deadline)
        {
            continue;
        }
        io.timeout_notified = true;
        if io.timeout_listener || connections.timeout_listener.load(Ordering::Relaxed) {
            connections.emit(id, 2);
        } else {
            return;
        }
    }
}

struct SocketStream<'a> {
    stream: &'a mut TcpStream,
    tracked: Option<(u64, Arc<HttpConnections>, Arc<Mutex<SocketIo>>)>,
}

impl<'a> SocketStream<'a> {
    fn new(stream: &'a mut TcpStream, lease: Option<&ConnectionLease>) -> Self {
        Self {
            stream,
            tracked: lease.map(|lease| (lease.id, lease.connections.clone(), lease.io.clone())),
        }
    }

    fn wrote(&self, result: &Poll<io::Result<usize>>) {
        if let Some((_, _, io)) = &self.tracked {
            let mut io = io.lock().unwrap();
            match result {
                Poll::Ready(Ok(count)) if *count != 0 => {
                    io.written += *count as i64;
                    io.activity();
                }
                Poll::Ready(Err(error)) => {
                    io.reset |= error.kind() == io::ErrorKind::ConnectionReset;
                }
                _ => {}
            }
        }
    }
}

impl AsyncRead for SocketStream<'_> {
    fn poll_read(mut self: Pin<&mut Self>, cx: &mut Context<'_>, buffer: &mut ReadBuf<'_>) -> Poll<io::Result<()>> {
        let parse_http = if let Some((_, _, io)) = &self.tracked {
            let mut io = io.lock().unwrap();
            if io.paused || !io.input.is_empty() {
                io.read_waker = Some(cx.waker().clone());
                return Poll::Pending;
            }
            io.parse_http
        } else {
            true
        };
        let mut scratch;
        let mut raw_buffer;
        let (result, bytes) = if parse_http {
            let old_len = buffer.filled().len();
            let result = Pin::new(&mut *self.stream).poll_read(cx, buffer);
            (result, &buffer.filled()[old_len..])
        } else {
            scratch = [std::mem::MaybeUninit::uninit(); 8192];
            raw_buffer = ReadBuf::uninit(&mut scratch);
            let result = Pin::new(&mut *self.stream).poll_read(cx, &mut raw_buffer);
            (result, raw_buffer.filled())
        };
        if let Some((id, connections, io)) = &self.tracked {
            let mut io = io.lock().unwrap();
            match &result {
                Poll::Ready(Ok(())) => {
                    if !bytes.is_empty() {
                        io.received += bytes.len() as i64;
                        io.activity();
                        if io.capture {
                            io.input.push_back(Bytes::copy_from_slice(bytes));
                            connections.emit(*id, 5);
                        }
                        if !parse_http {
                            cx.waker().wake_by_ref();
                            return Poll::Pending;
                        }
                    } else if !io.peer_ended {
                        io.peer_ended = true;
                        connections.emit(*id, 4);
                    }
                }
                Poll::Ready(Err(error)) => {
                    io.reset |= error.kind() == io::ErrorKind::ConnectionReset;
                }
                Poll::Pending => {}
            }
        }
        result
    }
}

impl AsyncWrite for SocketStream<'_> {
    fn poll_write(mut self: Pin<&mut Self>, cx: &mut Context<'_>, data: &[u8]) -> Poll<io::Result<usize>> {
        let result = Pin::new(&mut *self.stream).poll_write(cx, data);
        self.wrote(&result);
        result
    }

    fn poll_write_vectored(mut self: Pin<&mut Self>, cx: &mut Context<'_>, buffers: &[io::IoSlice<'_>]) -> Poll<io::Result<usize>> {
        let result = Pin::new(&mut *self.stream).poll_write_vectored(cx, buffers);
        self.wrote(&result);
        result
    }

    fn is_write_vectored(&self) -> bool { self.stream.is_write_vectored() }

    fn poll_flush(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<io::Result<()>> {
        Pin::new(&mut *self.stream).poll_flush(cx)
    }

    fn poll_shutdown(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<io::Result<()>> {
        Pin::new(&mut *self.stream).poll_shutdown(cx)
    }
}

struct ActiveHttpRequest(Arc<AtomicUsize>);

impl ActiveHttpRequest {
    fn new(active: Arc<AtomicUsize>) -> Self {
        active.fetch_add(1, Ordering::AcqRel);
        Self(active)
    }
}

impl Drop for ActiveHttpRequest {
    fn drop(&mut self) {
        self.0.fetch_sub(1, Ordering::AcqRel);
    }
}

fn file_transfer_result(status: i64, http_status: i64, error: &str, headers_sent: bool) -> HostValue {
    HostValue::Struct {
        nominal: crate::types::ExternalNominalType {
            module: "std.http".to_owned(),
            name: "TransferResult".to_owned(),
        },
        fields: vec![
            ("status".to_owned(), HostValue::Integer(status)),
            ("httpStatus".to_owned(), HostValue::Integer(http_status)),
            ("error".to_owned(), HostValue::String(Arc::from(error))),
            ("headersSent".to_owned(), HostValue::Boolean(headers_sent)),
        ],
    }
}

type FileCompletionSender = oneshot::Sender<Result<(), String>>;

#[derive(Clone)]
struct FileCompletion {
    length: u64,
    sender: Arc<Mutex<Option<FileCompletionSender>>>,
}

// Hyper only flushes its underlying IO after it drains its encoded write
// queue. The last body poll transfers ownership of the receipt to that IO;
// failed writes or a dropped connection discard the receipt as an abort.
#[derive(Clone, Default)]
struct FileFlushQueue(Arc<Mutex<Vec<FileCompletionSender>>>);

impl FileFlushQueue {
    fn track(&self, response: &mut Response<HttpBody>) {
        let Some(completion) = response.extensions_mut().remove::<FileCompletion>() else {
            return;
        };
        let Some(sender) = lock_recover(&completion.sender).take() else {
            return;
        };
        if completion.length == 0 {
            lock_recover(&self.0).push(sender);
            return;
        }
        let body = std::mem::replace(response.body_mut(), full_body(Bytes::new()));
        *response.body_mut() = track_file_body(body, completion.length, sender, self.clone());
    }
}

fn track_file_body(
    body: HttpBody,
    length: u64,
    complete: FileCompletionSender,
    flushes: FileFlushQueue,
) -> HttpBody {
    let frames = futures_util::stream::unfold(
        (body, length, Some(complete), flushes),
        |(mut body, mut remaining, mut complete, flushes)| async move {
            let frame = body.frame().await?;
            match &frame {
                Ok(frame) => {
                    remaining -= frame.data_ref().map_or(0, |data| data.len() as u64);
                    if remaining == 0 && let Some(complete) = complete.take() {
                        lock_recover(&flushes.0).push(complete);
                    }
                }
                Err(error) => {
                    if let Some(complete) = complete.take() {
                        let _ = complete.send(Err(error.to_string()));
                    }
                }
            }
            Some((frame, (body, remaining, complete, flushes)))
        },
    );
    http_body_util::StreamBody::new(frames).boxed()
}

struct FileFlushIo<T> {
    inner: T,
    flushes: FileFlushQueue,
}

impl<T: AsyncRead + Unpin> AsyncRead for FileFlushIo<T> {
    fn poll_read(
        mut self: Pin<&mut Self>,
        cx: &mut Context<'_>,
        buf: &mut ReadBuf<'_>,
    ) -> Poll<io::Result<()>> {
        Pin::new(&mut self.inner).poll_read(cx, buf)
    }
}

impl<T: AsyncWrite + Unpin> AsyncWrite for FileFlushIo<T> {
    fn poll_write(mut self: Pin<&mut Self>, cx: &mut Context<'_>, buf: &[u8]) -> Poll<io::Result<usize>> {
        Pin::new(&mut self.inner).poll_write(cx, buf)
    }

    fn poll_write_vectored(
        mut self: Pin<&mut Self>,
        cx: &mut Context<'_>,
        bufs: &[io::IoSlice<'_>],
    ) -> Poll<io::Result<usize>> {
        Pin::new(&mut self.inner).poll_write_vectored(cx, bufs)
    }

    fn is_write_vectored(&self) -> bool {
        self.inner.is_write_vectored()
    }

    fn poll_flush(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<io::Result<()>> {
        let result = Pin::new(&mut self.inner).poll_flush(cx);
        if matches!(result, Poll::Ready(Ok(()))) {
            for receipt in lock_recover(&self.flushes.0).drain(..) {
                let _ = receipt.send(Ok(()));
            }
        }
        result
    }

    fn poll_shutdown(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<io::Result<()>> {
        Pin::new(&mut self.inner).poll_shutdown(cx)
    }
}

impl<T> Drop for FileFlushIo<T> {
    fn drop(&mut self) {
        lock_recover(&self.flushes.0).clear();
    }
}

struct TrackedHttpBody {
    body: HttpBody,
    _request: ActiveHttpRequest,
}

impl Body for TrackedHttpBody {
    type Data = Bytes;
    type Error = io::Error;

    fn poll_frame(
        mut self: Pin<&mut Self>,
        context: &mut Context<'_>,
    ) -> Poll<Option<Result<Frame<Self::Data>, Self::Error>>> {
        Pin::new(&mut self.body).poll_frame(context)
    }

    fn is_end_stream(&self) -> bool {
        self.body.is_end_stream()
    }

    fn size_hint(&self) -> SizeHint {
        self.body.size_hint()
    }
}

pub(crate) async fn accept_connections_until_shutdown(
    listener: TcpListener,
    workers: &[(HttpDispatcher, HostCallbackHandle)],
    max_request_body_bytes: usize,
    shutdown: Option<watch::Receiver<bool>>,
) -> Result<(), String> {
    accept_tracked_connections(listener, workers, max_request_body_bytes, shutdown, None).await
}

pub(crate) async fn accept_tracked_connections(
    listener: TcpListener,
    workers: &[(HttpDispatcher, HostCallbackHandle)],
    max_request_body_bytes: usize,
    mut shutdown: Option<watch::Receiver<bool>>,
    tracked: Option<&Arc<HttpConnections>>,
) -> Result<(), String> {
    if workers.is_empty() {
        return Err("HTTP listener requires at least one execution worker".to_owned());
    }
    let mut next_worker = 0;
    let mut connections = tokio::task::JoinSet::new();
    let (connection_shutdown, connection_shutdown_receiver) = watch::channel(false);
    loop {
        if shutdown.as_ref().is_some_and(|receiver| *receiver.borrow()) {
            drop(listener);
            let _ = connection_shutdown.send(true);
            while connections.join_next().await.is_some() {}
            return Ok(());
        }
        tokio::select! {
            _ = async {
                if let Some(receiver) = shutdown.as_mut() {
                    let _ = receiver.changed().await;
                } else {
                    std::future::pending::<()>().await;
                }
            }, if shutdown.is_some() => {
                drop(listener);
                let _ = connection_shutdown.send(true);
                while connections.join_next().await.is_some() {}
                return Ok(());
            }
            accepted = listener.accept() => match accepted {
                Ok((stream, peer)) => {
                    let (dispatcher, callback) = workers[next_worker].clone();
                    next_worker = (next_worker + 1) % workers.len();
                    let mut shutdown = connection_shutdown_receiver.clone();
                    let mut lease = tracked.and_then(|tracked| {
                        stream.local_addr().ok().map(|local| tracked.register(local, peer, socket2::SockRef::from(&stream).try_clone().ok()))
                    });
                    let header_timeout = tracked.and_then(|tracked| tracked.header_timeout());
                    connections.spawn(async move {
                        let mut stream = stream;
                        let tracked_socket = lease.as_ref().map(|lease| (lease.id, lease.connections.clone(), lease.io.clone()));
                        let mut idle_timeout = Box::pin(socket_timeout(tracked_socket));
                        if let Some(lease) = &mut lease {
                            let mut disconnected = lease.disconnected.clone();
                            let parse_http = tokio::select! {
                                biased;
                                _ = disconnected.wait_for(|stopped| *stopped) => return,
                                _ = shutdown.wait_for(|stopped| *stopped) => return,
                                _ = &mut idle_timeout => return,
                                mode = lease.open() => mode,
                            };
                            if !parse_http {
                                tokio::select! {
                                    biased;
                                    _ = disconnected.wait_for(|stopped| *stopped) => {},
                                    _ = shutdown.wait_for(|stopped| *stopped) => {},
                                    _ = &mut idle_timeout => {},
                                    result = lease.serve_raw(&mut stream) => {
                                        if let Err(error) = result {
                                            lease.record_reset(&error);
                                            eprintln!("VJ raw socket error: {error}");
                                        }
                                    }
                                }
                                return;
                            }
                        }
                        let output = lease.as_mut().and_then(|lease| {
                            let socket = socket2::SockRef::from(&stream).try_clone().ok()?;
                            let writer = TcpStream::from_std(socket.into()).ok()?;
                            Some((writer, lease.writes.take()?, lease.io.clone(), lease.graceful_close.clone(),
                                lease.connections.clone(), lease.id))
                        });
                        let mut socket_output = Box::pin(async move {
                            if let Some((mut writer, mut writes, io, disconnect, connections, id)) = output {
                                pump_socket_output(&mut writer, &mut writes, &io, &disconnect, &connections, id).await?;
                            }
                            std::future::pending::<io::Result<()>>().await
                        });
                        let active = lease.as_ref().map(|lease| lease.active.clone());
                        let flushes = FileFlushQueue::default();
                        let io = TokioIo::new(FileFlushIo {
                            inner: SocketStream::new(&mut stream, lease.as_ref()),
                            flushes: flushes.clone(),
                        });
                        let service = service_fn(move |request| {
                            let dispatcher = dispatcher.clone();
                            let flushes = flushes.clone();
                            let active = active.clone().map(ActiveHttpRequest::new);
                            async move {
                                let mut response = dispatcher.handle_request(request, callback, peer, max_request_body_bytes).await?;
                                flushes.track(&mut response);
                                Ok::<_, io::Error>(match active {
                                    Some(request) => response.map(|body| TrackedHttpBody {
                                        body,
                                        _request: request,
                                    }.boxed()),
                                    None => response,
                                })
                            }
                        });
                        let mut builder = http1::Builder::new();
                        if let Some(timeout) = header_timeout {
                            builder.timer(TokioTimer::new()).header_read_timeout(timeout);
                        }
                        let mut connection = Box::pin(builder.serve_connection(io, service));
                        let mut draining = false;
                        let mut graceful_closing = lease.as_ref().map(|lease| lease.graceful_closing.clone());
                        let result = loop {
                            tokio::select! {
                                biased;
                                _ = async {
                                    if let Some(lease) = &mut lease {
                                        let _ = lease.disconnected.wait_for(|requested| *requested).await;
                                    } else {
                                        std::future::pending::<()>().await;
                                    }
                                } => break Ok(()),
                                _ = async {
                                    tokio::select! {
                                        _ = shutdown.wait_for(|requested| *requested) => {}
                                        _ = async {
                                            if let Some(closing) = &mut graceful_closing {
                                                let _ = closing.wait_for(|requested| *requested).await;
                                            } else {
                                                std::future::pending::<()>().await;
                                            }
                                        } => {}
                                    }
                                }, if !draining => {
                                    connection.as_mut().graceful_shutdown();
                                    draining = true;
                                }
                                _ = &mut idle_timeout => break Ok(()),
                                result = &mut socket_output => {
                                    if let (Some(lease), Err(error)) = (&lease, result) {
                                        lease.record_reset(&error);
                                    }
                                    break Ok(());
                                }
                                result = &mut connection => break result,
                            }
                        };
                        drop(connection);
                        if let Err(error) = result {
                            if error.is_timeout() {
                                let _ = stream.write_all(
                                    b"HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n",
                                ).await;
                            } else {
                                eprintln!("VJ HTTP connection error: {error}");
                            }
                        }
                    });
                }
                Err(error) => {
                    let _ = connection_shutdown.send(true);
                    while connections.join_next().await.is_some() {}
                    return Err(format!("HTTP accept failed: {error}"));
                }
            },
            Some(_) = connections.join_next(), if !connections.is_empty() => {}
        }
    }
}

fn request_body_too_large() -> Response<HttpBody> {
    let mut response = text_response(StatusCode::PAYLOAD_TOO_LARGE, "request body too large");
    response.headers_mut().insert(hyper::header::CONNECTION, hyper::header::HeaderValue::from_static("close"));
    response
}

fn text_response(status: StatusCode, body: &str) -> Response<HttpBody> {
    Response::builder()
        .status(status)
        .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
        .body(full_body(Bytes::copy_from_slice(body.as_bytes())))
        .expect("static response is valid")
}

async fn internal_error_response(is_head: bool) -> Response<HttpBody> {
    build_response(
        HttpResponse {
            status: StatusCode::INTERNAL_SERVER_ERROR.as_u16(),
            headers: vec![("content-type".to_owned(), "application/json".to_owned())],
            body: "{\"error\":\"internal_error\"}".to_owned(),
            file_path: String::new(),
            remove_file_after_open: false,
        },
        is_head,
    )
    .await
    .expect("static internal error response is valid")
}

fn request_key_from_token(
    token: i64, caller: Option<HostCallbackId>,
) -> Result<HostCallbackId, String> {
    caller.filter(|request| i64::try_from(request.0) == Ok(token))
        .ok_or_else(|| "HTTP request body stream does not belong to the active callback".to_owned())
}

fn lock_recover<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

fn request_key() -> crate::types::ExternalNominalType {
    crate::types::ExternalNominalType {
        module: "std.http".to_owned(),
        name: "Request".to_owned(),
    }
}

fn header_key() -> crate::types::ExternalNominalType {
    crate::types::ExternalNominalType {
        module: "std.http".to_owned(),
        name: "Header".to_owned(),
    }
}

fn multipart_part_key() -> crate::types::ExternalNominalType {
    crate::types::ExternalNominalType {
        module: "std.http".to_owned(),
        name: "MultipartPart".to_owned(),
    }
}

fn multipart_error_code(error: crate::multipart_runtime::MultipartError) -> &'static str {
    use crate::multipart_runtime::MultipartError;
    match error {
        MultipartError::InvalidContentType => "invalid_content_type",
        MultipartError::Malformed => "malformed",
        MultipartError::TooManyParts => "too_many_parts",
        MultipartError::TooManyFiles => "too_many_files",
        MultipartError::TooManyFields => "too_many_fields",
        MultipartError::FieldTooLarge => "field_too_large",
        MultipartError::FileTooLarge => "file_too_large",
        MultipartError::BodyTooLarge => "body_too_large",
    }
}

#[cfg(test)]
mod tests {
    use super::{HttpDispatcher, HttpResponse, accept_connections};
    use crate::execution::{HostCallbackHandle, HostEvent, HostValue};
    use crate::host_event_queue::{Receive, bounded};
    #[cfg(unix)]
    use std::fs;
    #[cfg(unix)]
    use std::os::unix::fs::symlink;
    #[cfg(unix)]
    use std::path::PathBuf;
    use std::sync::Arc;
    use std::time::Duration;
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    use tokio::net::{TcpListener, TcpStream};
    use tokio::sync::watch;

    #[test]
    fn socket_control_sets_options_on_the_accepted_tcp_socket() {
        let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
        let local = listener.local_addr().unwrap();
        let _client = std::net::TcpStream::connect(local).unwrap();
        let (accepted, peer) = listener.accept().unwrap();
        let socket = socket2::SockRef::from(&accepted);
        let connections = Arc::new(super::HttpConnections::default());
        let lease = connections.register(local, peer, Some(socket.try_clone().unwrap()));

        let id = lease.id as i64;
        for enabled in [false, true] {
            assert_eq!(connections.control(id, 2, i64::from(enabled)).unwrap(), 1);
            assert_eq!(socket.tcp_nodelay().unwrap(), enabled);
        }
        for (delay, enabled) in [(1000, true), (-1, false)] {
            assert_eq!(connections.control(id, 3, delay).unwrap(), 1);
            assert_eq!(socket.keepalive().unwrap(), enabled);
        }
    }

    #[test]
    fn live_file_completion_follows_http_flush_and_reports_read_failure() {
        use super::{FileCompletion, FileFlushIo, FileFlushQueue, build_live_file_response, lock_recover};
        use std::sync::Mutex;

        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all().build().unwrap();
        runtime.block_on(async {
            tokio::time::timeout(Duration::from_secs(5), async {
                let path = std::env::temp_dir().join(format!("vj-live-file-flush-{}", std::process::id()));
                let payload = vec![b'v'; 8192];
                for (abort, truncate) in [(false, false), (true, false), (false, true)] {
                    tokio::fs::write(&path, &payload).await.unwrap();
                    let mut response = build_live_file_response(HttpResponse {
                        status: 200,
                        headers: vec![],
                        body: String::new(),
                        file_path: path.to_string_lossy().into_owned(),
                        remove_file_after_open: false,
                    }, false).await.unwrap();
                    if truncate {
                        tokio::fs::write(&path, b"").await.unwrap();
                    }
                    let (sender, mut receipt) = tokio::sync::oneshot::channel();
                    response.extensions_mut().insert(FileCompletion {
                        length: payload.len() as u64,
                        sender: Arc::new(Mutex::new(Some(sender))),
                    });
                    let (mut client, server) = tokio::io::duplex(128);
                    let queue = FileFlushQueue::default();
                    let response = Mutex::new(Some(response));
                    let service_queue = queue.clone();
                    let service = hyper::service::service_fn(move |_| {
                        let mut response = lock_recover(&response).take().unwrap();
                        service_queue.track(&mut response);
                        std::future::ready(Ok::<_, std::io::Error>(response))
                    });
                    let server = tokio::spawn(hyper::server::conn::http1::Builder::new().serve_connection(
                        hyper_util::rt::TokioIo::new(FileFlushIo {
                            inner: server,
                            flushes: queue.clone(),
                        }),
                        service,
                    ));
                    client.write_all(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n").await.unwrap();
                    if truncate {
                        assert!(receipt.await.unwrap().unwrap_err().contains("opened length"));
                        assert!(server.await.unwrap().is_err());
                        continue;
                    }
                    // The whole file fits in one body frame, but the output
                    // channel cannot accept that frame until the client reads.
                    while lock_recover(&queue.0).is_empty() {
                        tokio::task::yield_now().await;
                    }
                    assert!(matches!(receipt.try_recv(), Err(tokio::sync::oneshot::error::TryRecvError::Empty)));
                    if abort {
                        drop(client);
                        assert!(receipt.await.is_err());
                        assert!(server.await.unwrap().is_err());
                    } else {
                        let mut bytes = Vec::new();
                        client.read_to_end(&mut bytes).await.unwrap();
                        assert!(bytes.ends_with(&payload));
                        assert_eq!(receipt.await.unwrap(), Ok(()));
                        server.await.unwrap().unwrap();
                    }
                }
                tokio::fs::remove_file(path).await.unwrap();
            }).await.unwrap();
        });
    }

    #[test]
    fn request_body_capability_delivers_tcp_body_and_trailers_once() {
        let runtime = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();
        runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
            let dispatcher = HttpDispatcher::new(sender).with_request_capabilities(true);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener, dispatcher.clone(), HostCallbackHandle(7), 1024,
            ));
            let mut client = TcpStream::connect(address).await.unwrap();
            client.write_all(concat!(
                "POST /body HTTP/1.1\r\nHost: localhost\r\n",
                "Transfer-Encoding: chunked\r\nTrailer: X-Result\r\nConnection: close\r\n\r\n",
                "2\r\nvj\r\n3\r\n123\r\n0\r\nX-Result: first\r\nX-Result: second\r\n\r\n"
            ).as_bytes()).await.unwrap();
            let event = tokio::task::spawn_blocking(move || receiver.receive_timeout(Duration::from_secs(2)))
                .await.unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) = event else {
                panic!("request did not reach the callback");
            };
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("callback did not receive a request");
            };
            let token = invocation.request.0 as i64;
            assert!(fields.iter().any(|(name, value)|
                name == "bodyStreamToken" && matches!(value, HostValue::Integer(id) if *id == token)));
            assert!(fields.iter().any(|(name, value)| name == "nodeRequest" && matches!(value, HostValue::Null)));
            let owner = Some(invocation.request);
            assert!(dispatcher.read_request_body(token, None, false).is_err());
            assert_eq!(dispatcher.read_request_body(token, owner, false).unwrap(), "vj123");
            assert!(dispatcher.read_request_body(token, owner, false).unwrap().is_empty());
            assert!(dispatcher.read_request_body(token, owner, true).is_err());
            assert_eq!(&*dispatcher.request_trailers(token, owner).unwrap(), ["x-result", "first", "x-result", "second"]);
            dispatcher.complete_callback(invocation.request, Ok(HttpResponse {
                status: 200, headers: Vec::new(), body: "ok".to_owned(),
                file_path: String::new(), remove_file_after_open: false,
            })).unwrap();
            assert!(dispatcher.read_request_body(token, owner, false).is_err());
            let mut response = String::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_string(&mut response))
                .await.unwrap().unwrap();
            assert!(response.starts_with("HTTP/1.1 200 OK\r\n"));
            server.abort();
        });
    }

    #[test]
    fn standalone_shutdown_drains_an_active_http_callback() {
        crate::isolated_test_process::run(
            "http-graceful-shutdown",
            "http_runtime::tests::standalone_shutdown_drains_an_active_http_callback",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (first_sender, first_receiver) = bounded::<HostEvent>(4).unwrap();
                    let (second_sender, second_receiver) = bounded::<HostEvent>(4).unwrap();
                    let dispatchers = [
                        HttpDispatcher::new(first_sender),
                        HttpDispatcher::new(second_sender),
                    ];
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let (shutdown_sender, shutdown_receiver) = watch::channel(false);
                    let workers = [
                        (dispatchers[0].clone(), HostCallbackHandle(73)),
                        (dispatchers[1].clone(), HostCallbackHandle(89)),
                    ];
                    let mut server = tokio::spawn(async move {
                        super::accept_connections_until_shutdown(
                            listener,
                            &workers,
                            1024,
                            Some(shutdown_receiver),
                        )
                        .await
                    });

                    let mut clients = Vec::new();
                    let mut requests = Vec::new();
                    let mut receivers = Vec::new();
                    for (receiver, handle) in [(first_receiver, 73), (second_receiver, 89)] {
                        let mut client = TcpStream::connect(address).await.unwrap();
                        client
                            .write_all(b"GET /drain HTTP/1.1\r\nHost: example.test\r\n\r\n")
                            .await
                            .unwrap();
                        let (event, receiver) = tokio::task::spawn_blocking(move || {
                            let event = receiver.receive_timeout(Duration::from_secs(2));
                            (event, receiver)
                        })
                        .await
                        .unwrap();
                        let Receive::Event(HostEvent::Callback(invocation)) = event else {
                            panic!("HTTP request did not reach its own callback queue");
                        };
                        assert_eq!(invocation.callback, HostCallbackHandle(handle));
                        receivers.push(receiver);
                        clients.push(client);
                        requests.push(invocation.request);
                    }

                    shutdown_sender.send(true).unwrap();
                    assert!(
                        tokio::time::timeout(Duration::from_millis(50), &mut server)
                            .await
                            .is_err(),
                        "server completed before the in-flight callback response was released"
                    );

                    for ((dispatcher, request), mut client) in
                        dispatchers.iter().zip(requests).zip(clients)
                    {
                        dispatcher
                            .complete_callback(
                                request,
                                Ok(HttpResponse {
                                    status: 200,
                                    headers: vec![(
                                        "content-type".to_owned(),
                                        "text/plain".to_owned(),
                                    )],
                                    body: "drained".to_owned(),
                                    file_path: String::new(),
                                    remove_file_after_open: false,
                                }),
                            )
                            .unwrap();
                        let mut response = Vec::new();
                        tokio::time::timeout(
                            Duration::from_secs(2),
                            client.read_to_end(&mut response),
                        )
                        .await
                        .expect("client response timed out")
                        .unwrap();
                        assert!(String::from_utf8_lossy(&response).ends_with("drained"));
                    }
                    tokio::time::timeout(Duration::from_secs(2), &mut server)
                        .await
                        .expect("server did not finish after the response drained")
                        .unwrap()
                        .unwrap();
                });
            },
        );
    }

    #[test]
    fn socket_request_uses_text_decoder_and_callback_response_path() {
        crate::isolated_test_process::run(
            "http-runtime-socket-request-uses-text-decoder-and-callback-response-path",
            "http_runtime::tests::socket_request_uses_text_decoder_and_callback_response_path",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher.clone(),
                HostCallbackHandle(41),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            let mut request = b"POST /decode HTTP/1.1\r\nHost: example.test\r\nContent-Length: 4\r\nConnection: close\r\n\r\n".to_vec();
            request.extend_from_slice(b"\xef\xbb\xbf\xff");
            client.write_all(&request).await.unwrap();

            let event = tokio::task::spawn_blocking(move || {
                receiver.receive_timeout(Duration::from_secs(2))
            })
            .await
            .unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) = event else {
                panic!("HTTP listener did not enqueue one callback request");
            };
            assert_eq!(invocation.callback, HostCallbackHandle(41));
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("HTTP callback did not receive a request struct");
            };
            let body = fields
                .iter()
                .find(|(name, _)| name == "body")
                .map(|(_, value)| value)
                .unwrap();
            assert!(matches!(body, HostValue::String(value) if value.as_ref() == "\u{fffd}"));
            let raw_body = fields
                .iter()
                .find(|(name, _)| name == "bodyBytes")
                .map(|(_, value)| value)
                .unwrap();
            assert!(matches!(raw_body, HostValue::Bytes(value) if value.as_ref() == b"\xef\xbb\xbf\xff"));

            dispatcher
                .complete_callback(
                    invocation.request,
                    Ok(HttpResponse {
                        status: 200,
                        headers: Vec::new(),
                        body: "ok".to_owned(),
                        file_path: String::new(),
                        remove_file_after_open: false,
                    }),
                )
                .unwrap();
            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .unwrap()
                .unwrap();
            let response = String::from_utf8(response).unwrap();
            assert!(response.starts_with("HTTP/1.1 200 OK\r\n"));
            assert!(response.ends_with("\r\n\r\nok"));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_absolute_form_uses_uri_path_query_and_authority() {
        crate::isolated_test_process::run(
            "http-runtime-socket-absolute-form-uses-uri-path-query-and-authority",
            "http_runtime::tests::socket_absolute_form_uses_uri_path_query_and_authority",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
                    let dispatcher = HttpDispatcher::new(sender);
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let server = tokio::spawn(accept_connections(
                        listener,
                        dispatcher.clone(),
                        HostCallbackHandle(42),
                        1024,
                    ));

                    let mut client = TcpStream::connect(address).await.unwrap();
                    client
                        .write_all(
                            b"GET http://origin.example.test/absolute?q=1 HTTP/1.1\r\nHost: other.example.test\r\nConnection: close\r\n\r\n",
                        )
                        .await
                        .unwrap();

                    let event = tokio::task::spawn_blocking(move || {
                        receiver.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(invocation)) = event else {
                        panic!("absolute-form request did not reach the HTTP callback");
                    };
                    let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                        panic!("HTTP callback did not receive a request struct");
                    };
                    let path = fields
                        .iter()
                        .find(|(name, _)| name == "path")
                        .map(|(_, value)| value)
                        .unwrap();
                    assert!(matches!(path, HostValue::String(value) if value.as_ref() == "/absolute"));
                    let query = fields
                        .iter()
                        .find(|(name, _)| name == "query")
                        .map(|(_, value)| value)
                        .unwrap();
                    assert!(matches!(query, HostValue::String(value) if value.as_ref() == "q=1"));
                    let headers = fields
                        .iter()
                        .find(|(name, _)| name == "headers")
                        .map(|(_, value)| value)
                        .unwrap();
                    let HostValue::Array(headers) = headers else {
                        panic!("HTTP headers were not an array");
                    };
                    let host_matches = headers.iter().any(|header| {
                        let HostValue::Struct { fields, .. } = header else { return false };
                        let name = fields.iter().find(|(name, _)| name == "name").map(|(_, value)| value);
                        let value = fields.iter().find(|(name, _)| name == "value").map(|(_, value)| value);
                        matches!((name, value), (Some(HostValue::String(name)), Some(HostValue::String(value))) if name.as_ref() == "host" && value.as_ref() == "origin.example.test")
                    });
                    assert!(host_matches);

                    dispatcher
                        .complete_callback(
                            invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: Vec::new(),
                                body: "ok".to_owned(),
                                file_path: String::new(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();
                    let mut response = Vec::new();
                    tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                        .await
                        .unwrap()
                        .unwrap();
                    assert!(String::from_utf8_lossy(&response).starts_with("HTTP/1.1 200"));
                    server.abort();
                });
            },
        );
    }

    #[test]
    fn invalid_callback_response_returns_500_without_stopping_listener() {
        crate::isolated_test_process::run(
            "http-runtime-invalid-callback-response-returns-500-without-stopping-listener",
            "http_runtime::tests::invalid_callback_response_returns_500_without_stopping_listener",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
                    let receiver = Arc::new(receiver);
                    let dispatcher = HttpDispatcher::new(sender);
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let server = tokio::spawn(accept_connections(
                        listener,
                        dispatcher.clone(),
                        HostCallbackHandle(45),
                        1024,
                    ));

                    let mut invalid_client = TcpStream::connect(address).await.unwrap();
                    invalid_client
                        .write_all(
                            b"GET /bad HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                        )
                        .await
                        .unwrap();
                    let receiver_for_blocking = Arc::clone(&receiver);
                    let event = tokio::task::spawn_blocking(move || {
                        receiver_for_blocking.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(invalid_invocation)) = event else {
                        panic!("HTTP listener did not enqueue the invalid-response request");
                    };
                    dispatcher
                        .complete_callback(
                            invalid_invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: vec![
                                    ("content-type".to_owned(), "text/plain".to_owned()),
                                    ("Content-Type".to_owned(), "application/json".to_owned()),
                                ],
                                body: "bad".to_owned(),
                                file_path: String::new(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();
                    let mut invalid_response = Vec::new();
                    tokio::time::timeout(
                        Duration::from_secs(2),
                        invalid_client.read_to_end(&mut invalid_response),
                    )
                    .await
                    .unwrap()
                    .unwrap();
                    let invalid_response = String::from_utf8(invalid_response).unwrap();
                    assert!(
                        invalid_response.starts_with("HTTP/1.1 500 Internal Server Error\r\n"),
                        "{invalid_response:?}"
                    );
                    assert!(invalid_response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"));

                    let mut valid_client = TcpStream::connect(address).await.unwrap();
                    valid_client
                .write_all(b"GET /good HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n")
                .await
                .unwrap();
                    let receiver_for_blocking = Arc::clone(&receiver);
                    let event = tokio::task::spawn_blocking(move || {
                        receiver_for_blocking.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(valid_invocation)) = event else {
                        panic!("HTTP listener stopped after an invalid response");
                    };
                    dispatcher
                        .complete_callback(
                            valid_invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: Vec::new(),
                                body: "ok".to_owned(),
                                file_path: String::new(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();
                    let mut valid_response = Vec::new();
                    tokio::time::timeout(
                        Duration::from_secs(2),
                        valid_client.read_to_end(&mut valid_response),
                    )
                    .await
                    .unwrap()
                    .unwrap();
                    let valid_response = String::from_utf8(valid_response).unwrap();
                    assert!(valid_response.starts_with("HTTP/1.1 200 OK\r\n"));
                    assert!(valid_response.ends_with("\r\n\r\nok"));

                    server.abort();
                    let _ = server.await;
                });
            },
        );
    }

    #[test]
    #[cfg(unix)]
    fn response_file_inspection_failure_returns_500_and_keeps_listener_alive() {
        crate::isolated_test_process::run(
            "http-response-file-loop",
            "http_runtime::tests::response_file_inspection_failure_returns_500_and_keeps_listener_alive",
            || {
                let path = std::env::temp_dir()
                    .join(format!("vj-http-response-file-loop-{}", std::process::id()));
                symlink(&path, &path).unwrap();
                struct SymlinkCleanup(PathBuf);
                impl Drop for SymlinkCleanup {
                    fn drop(&mut self) {
                        let _ = fs::remove_file(&self.0);
                    }
                }
                let _cleanup = SymlinkCleanup(path.clone());

                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
                    let receiver = Arc::new(receiver);
                    let dispatcher = HttpDispatcher::new(sender);
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let server = tokio::spawn(accept_connections(
                        listener,
                        dispatcher.clone(),
                        HostCallbackHandle(78),
                        1024,
                    ));

                    let mut invalid_client = TcpStream::connect(address).await.unwrap();
                    invalid_client
                        .write_all(
                            b"GET /loop HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                        )
                        .await
                        .unwrap();
                    let receiver_for_request = Arc::clone(&receiver);
                    let event = tokio::task::spawn_blocking(move || {
                        receiver_for_request.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(invocation)) = event else {
                        panic!("HTTP listener did not enqueue the response-file request");
                    };
                    dispatcher
                        .complete_callback(
                            invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: Vec::new(),
                                body: String::new(),
                                file_path: path.to_string_lossy().into_owned(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();

                    let mut invalid_response = Vec::new();
                    tokio::time::timeout(
                        Duration::from_secs(2),
                        invalid_client.read_to_end(&mut invalid_response),
                    )
                    .await
                    .expect("response-file error response timed out")
                    .unwrap();
                    let invalid_response = String::from_utf8(invalid_response).unwrap();
                    assert!(
                        invalid_response.starts_with("HTTP/1.1 500 Internal Server Error\r\n"),
                        "{invalid_response:?}"
                    );
                    assert!(
                        invalid_response
                            .to_ascii_lowercase()
                            .contains("content-type: application/json\r\n"),
                        "{invalid_response:?}"
                    );
                    assert!(
                        invalid_response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"),
                        "{invalid_response:?}"
                    );
                    assert!(!invalid_response.contains(path.to_string_lossy().as_ref()));
                    assert!(path.symlink_metadata().is_ok(), "the response path was removed");

                    let mut valid_client = TcpStream::connect(address).await.unwrap();
                    valid_client
                        .write_all(
                            b"GET /valid HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                        )
                        .await
                        .unwrap();
                    let receiver_for_valid = Arc::clone(&receiver);
                    let event = tokio::task::spawn_blocking(move || {
                        receiver_for_valid.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(invocation)) = event else {
                        panic!("HTTP listener stopped after a response-file error");
                    };
                    dispatcher
                        .complete_callback(
                            invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: Vec::new(),
                                body: "ok".to_owned(),
                                file_path: String::new(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();
                    let mut valid_response = Vec::new();
                    tokio::time::timeout(
                        Duration::from_secs(2),
                        valid_client.read_to_end(&mut valid_response),
                    )
                    .await
                    .expect("subsequent valid response timed out")
                    .unwrap();
                    let valid_response = String::from_utf8(valid_response).unwrap();
                    assert!(valid_response.starts_with("HTTP/1.1 200 OK\r\n"));
                    assert!(valid_response.ends_with("\r\n\r\nok"));

                    server.abort();
                    let _ = server.await;
                });
            },
        );
    }

    #[test]
    fn file_response_content_length_matches_body_on_live_listener() {
        crate::isolated_test_process::run(
            "http-runtime-file-response-content-length",
            "http_runtime::tests::file_response_content_length_matches_body_on_live_listener",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = std::env::temp_dir().join(format!(
                        "vj-http-runtime-file-response-{}.txt",
                        std::process::id()
                    ));
                    let payload = b"live listener file representation";
                    std::fs::write(&path, payload).unwrap();
                    struct FileCleanup(std::path::PathBuf);
                    impl Drop for FileCleanup {
                        fn drop(&mut self) {
                            let _ = std::fs::remove_file(&self.0);
                        }
                    }
                    let _cleanup = FileCleanup(path.clone());

                    let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
                    let dispatcher = HttpDispatcher::new(sender);
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let server = tokio::spawn(accept_connections(
                        listener,
                        dispatcher.clone(),
                        HostCallbackHandle(91),
                        1024,
                    ));

                    let mut client = TcpStream::connect(address).await.unwrap();
                    client
                        .write_all(
                            b"GET /file HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                        )
                        .await
                        .unwrap();
                    let invocation = tokio::task::spawn_blocking(move || {
                        receiver.receive_timeout(Duration::from_secs(2))
                    })
                    .await
                    .unwrap();
                    let Receive::Event(HostEvent::Callback(invocation)) = invocation else {
                        panic!("HTTP listener did not enqueue the file-response callback");
                    };
                    assert_eq!(invocation.callback, HostCallbackHandle(91));
                    dispatcher
                        .complete_callback(
                            invocation.request,
                            Ok(HttpResponse {
                                status: 200,
                                headers: vec![("content-type".to_owned(), "text/plain".to_owned())],
                                body: String::new(),
                                file_path: path.to_string_lossy().into_owned(),
                                remove_file_after_open: false,
                            }),
                        )
                        .unwrap();

                    let mut response = Vec::new();
                    tokio::time::timeout(
                        Duration::from_secs(2),
                        client.read_to_end(&mut response),
                    )
                    .await
                    .expect("file response timed out")
                    .unwrap();
                    let response = String::from_utf8(response).unwrap();
                    let (headers, body) = response
                        .split_once("\r\n\r\n")
                        .expect("HTTP response has no header terminator");
                    assert!(headers.starts_with("HTTP/1.1 200 OK\r\n"));
                    assert!(headers.to_ascii_lowercase().contains(&format!(
                        "\r\ncontent-length: {}\r\n",
                        payload.len()
                    )));
                    assert!(!headers.to_ascii_lowercase().contains("\r\ntransfer-encoding:"));
                    assert_eq!(body.as_bytes(), payload);

                    server.abort();
                    let _ = server.await;
                });
            },
        );
    }

    #[test]
    fn rejected_callback_returns_generic_json_500() {
        crate::isolated_test_process::run(
            "http-runtime-rejected-callback-returns-generic-json-500",
            "http_runtime::tests::rejected_callback_returns_generic_json_500",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (sender, receiver) = bounded::<HostEvent>(1).unwrap();
                    let dispatcher = HttpDispatcher::new(sender);
                    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
                    let address = listener.local_addr().unwrap();
                    let server = tokio::spawn(accept_connections(
                        listener,
                        dispatcher.clone(),
                        HostCallbackHandle(46),
                        1024,
                    ));

                    let mut client = TcpStream::connect(address).await.unwrap();
                    client
                .write_all(
                    b"GET /failure HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                )
                .await
                .unwrap();
                    let Receive::Event(HostEvent::Callback(invocation)) =
                        tokio::task::spawn_blocking(move || {
                            receiver.receive_timeout(Duration::from_secs(2))
                        })
                        .await
                        .unwrap()
                    else {
                        panic!("HTTP listener did not enqueue the failed callback request");
                    };
                    dispatcher
                        .complete_callback(
                            invocation.request,
                            Err("private handler diagnostic".to_owned()),
                        )
                        .unwrap();

                    let mut response = Vec::new();
                    tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                        .await
                        .unwrap()
                        .unwrap();
                    let response = String::from_utf8(response).unwrap();
                    assert!(response.starts_with("HTTP/1.1 500 Internal Server Error\r\n"));
                    assert!(
                        response
                            .to_ascii_lowercase()
                            .contains("content-type: application/json\r\n")
                    );
                    assert!(response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"));
                    assert!(!response.contains("private handler diagnostic"));

                    server.abort();
                    let _ = server.await;
                });
            },
        );
    }

    #[test]
    fn socket_ipv6_remote_address_uses_canonical_text() {
        crate::isolated_test_process::run(
            "http-runtime-socket-ipv6-remote-address-uses-canonical-text",
            "http_runtime::tests::socket_ipv6_remote_address_uses_canonical_text",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(1).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("[::1]:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher.clone(),
                HostCallbackHandle(47),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            client
                .write_all(
                    b"GET /remote-address HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                )
                .await
                .unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) =
                tokio::task::spawn_blocking(move || {
                    receiver.receive_timeout(Duration::from_secs(2))
                })
                .await
                .unwrap()
            else {
                panic!("HTTP listener did not enqueue the IPv6 request");
            };
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("HTTP callback did not receive a request struct");
            };
            assert!(matches!(
                fields.iter().find(|(name, _)| name == "remoteAddress"),
                Some((_, HostValue::String(value))) if value.as_ref() == "::1"
            ));
            dispatcher
                .complete_callback(
                    invocation.request,
                    Ok(HttpResponse {
                        status: 200,
                        headers: Vec::new(),
                        body: "ok".to_owned(),
                        file_path: String::new(),
                        remove_file_after_open: false,
                    }),
                )
                .unwrap();

            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .unwrap()
                .unwrap();
            assert!(String::from_utf8(response)
                .unwrap()
                .starts_with("HTTP/1.1 200 OK\r\n"));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_ipv4_remote_address_uses_dotted_text() {
        crate::isolated_test_process::run(
            "http-runtime-socket-ipv4-remote-address-uses-dotted-text",
            "http_runtime::tests::socket_ipv4_remote_address_uses_dotted_text",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(1).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher.clone(),
                HostCallbackHandle(48),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            client
                .write_all(
                    b"GET /remote-address HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n",
                )
                .await
                .unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) =
                tokio::task::spawn_blocking(move || receiver.receive_timeout(Duration::from_secs(2)))
                    .await
                    .unwrap()
            else {
                panic!("HTTP listener did not enqueue the IPv4 request");
            };
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("HTTP callback did not receive a request struct");
            };
            assert!(matches!(
                fields.iter().find(|(name, _)| name == "remoteAddress"),
                Some((_, HostValue::String(value))) if value.as_ref() == "127.0.0.1"
            ));
            dispatcher
                .complete_callback(
                    invocation.request,
                    Ok(HttpResponse {
                        status: 200,
                        headers: Vec::new(),
                        body: "ok".to_owned(),
                        file_path: String::new(),
                        remove_file_after_open: false,
                    }),
                )
                .unwrap();

            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .unwrap()
                .unwrap();
            assert!(String::from_utf8(response)
                .unwrap()
                .starts_with("HTTP/1.1 200 OK\r\n"));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_request_headers_have_stable_order_across_distinct_names() {
        crate::isolated_test_process::run(
            "http-runtime-socket-request-headers-have-stable-order-across-distinct-names",
            "http_runtime::tests::socket_request_headers_have_stable_order_across_distinct_names",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(1).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher.clone(),
                HostCallbackHandle(49),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            client
                .write_all(
                    b"GET /headers HTTP/1.1\r\nHost: example.test\r\nX-Zeta: first\r\nX-Alpha: middle\r\nX-Zeta: second\r\nConnection: close\r\n\r\n",
                )
                .await
                .unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) =
                tokio::task::spawn_blocking(move || receiver.receive_timeout(Duration::from_secs(2)))
                    .await
                    .unwrap()
            else {
                panic!("HTTP listener did not enqueue the request");
            };
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("HTTP callback did not receive a request struct");
            };
            let Some((_, HostValue::Array(headers))) =
                fields.iter().find(|(name, _)| name == "headers")
            else {
                panic!("HTTP callback request did not include headers");
            };
            let custom_headers = headers
                .iter()
                .filter_map(|header| {
                    let HostValue::Struct { fields, .. } = header else {
                        panic!("request header was not a struct");
                    };
                    let name = fields.iter().find_map(|(field, value)| {
                        (field == "name").then_some(value)
                    });
                    let value = fields.iter().find_map(|(field, value)| {
                        (field == "value").then_some(value)
                    });
                    let (Some(HostValue::String(name)), Some(HostValue::String(value))) =
                        (name, value)
                    else {
                        panic!("request header name or value was not text");
                    };
                    name.starts_with("x-").then(|| (name.to_string(), value.to_string()))
                })
                .collect::<Vec<_>>();
            assert_eq!(
                custom_headers,
                vec![
                    ("x-alpha".to_owned(), "middle".to_owned()),
                    ("x-zeta".to_owned(), "first".to_owned()),
                    ("x-zeta".to_owned(), "second".to_owned()),
                ]
            );
            dispatcher
                .complete_callback(
                    invocation.request,
                    Ok(HttpResponse {
                        status: 200,
                        headers: Vec::new(),
                        body: "ok".to_owned(),
                        file_path: String::new(),
                        remove_file_after_open: false,
                    }),
                )
                .unwrap();

            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .unwrap()
                .unwrap();
            assert!(String::from_utf8(response)
                .unwrap()
                .starts_with("HTTP/1.1 200 OK\r\n"));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_invalid_host_authority_is_rejected_before_callback() {
        crate::isolated_test_process::run(
            "http-runtime-socket-invalid-host-authority-is-rejected-before-callback",
            "http_runtime::tests::socket_invalid_host_authority_is_rejected_before_callback",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher,
                HostCallbackHandle(43),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            client
                .write_all(
                    b"GET /should-not-dispatch HTTP/1.1\r\nHost: example.test:bad\r\nConnection: close\r\n\r\n",
                )
                .await
                .unwrap();
            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .expect("invalid Host response must close the connection")
                .unwrap();
            let response = String::from_utf8(response).unwrap();
            assert!(response.starts_with("HTTP/1.1 400 Bad Request\r\n"));
            assert!(response.ends_with("\r\n\r\ninvalid request framing"));

            let event = tokio::task::spawn_blocking(move || {
                receiver.receive_timeout(Duration::from_millis(100))
            })
            .await
            .unwrap();
            assert!(matches!(event, Receive::TimedOut));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_unsupported_content_encoding_is_rejected_before_callback() {
        crate::isolated_test_process::run(
            "http-runtime-socket-unsupported-content-encoding-is-rejected-before-callback",
            "http_runtime::tests::socket_unsupported_content_encoding_is_rejected_before_callback",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher,
                HostCallbackHandle(44),
                1024,
            ));

            let mut client = TcpStream::connect(address).await.unwrap();
            client
                .write_all(
                    b"POST /decode HTTP/1.1\r\nHost: example.test\r\ncOnTeNt-EnCoDiNg: GZip\r\nContent-Length: 4\r\n\r\ndata",
                )
                .await
                .unwrap();
            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .expect("unsupported content coding must close the connection")
                .unwrap();
            let response = String::from_utf8(response).unwrap();
            assert!(response.starts_with("HTTP/1.1 415 Unsupported Media Type\r\n"));
            assert!(response.contains("accept-encoding: identity\r\n"));
            assert!(response.contains("content-type: text/plain; charset=utf-8\r\n"));
            assert!(response.contains("connection: close\r\n"));
            assert!(response.contains("content-length: 28\r\n"));
            assert!(response.ends_with("\r\n\r\nunsupported content encoding"));

            let event = tokio::task::spawn_blocking(move || {
                receiver.receive_timeout(Duration::from_millis(100))
            })
            .await
            .unwrap();
            assert!(matches!(event, Receive::TimedOut));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }

    #[test]
    fn socket_multipart_request_preserves_decoded_text_and_part_bytes() {
        crate::isolated_test_process::run(
            "http-runtime-socket-multipart-request-preserves-decoded-text-and-part-bytes",
            "http_runtime::tests::socket_multipart_request_preserves_decoded_text_and_part_bytes",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
            let (sender, receiver) = bounded::<HostEvent>(4).unwrap();
            let dispatcher = HttpDispatcher::new(sender);
            let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
            let address = listener.local_addr().unwrap();
            let server = tokio::spawn(accept_connections(
                listener,
                dispatcher.clone(),
                HostCallbackHandle(42),
                1024,
            ));

            let mut body = b"--VjBoundary\r\nContent-Disposition: form-data; name=caption\r\nContent-Type: text/plain; charset=utf-8\r\n\r\n".to_vec();
            body.extend_from_slice(b"\xef\xbb\xbf\xff");
            body.extend_from_slice(b"\r\n--VjBoundary\r\nContent-Disposition: form-data; name=upload; filename=\"dir/file.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n");
            body.extend_from_slice(&[0, 0xff]);
            body.extend_from_slice(b"\r\n--VjBoundary--\r\n");

            let mut client = TcpStream::connect(address).await.unwrap();
            let mut request = format!(
                "POST /upload HTTP/1.1\r\nHost: example.test\r\nContent-Type: multipart/form-data; boundary=VjBoundary\r\nContent-Length: {}\r\nConnection: close\r\n\r\n",
                body.len()
            )
            .into_bytes();
            request.extend_from_slice(&body);
            client.write_all(&request).await.unwrap();

            let event = tokio::task::spawn_blocking(move || {
                receiver.receive_timeout(Duration::from_secs(2))
            })
            .await
            .unwrap();
            let Receive::Event(HostEvent::Callback(invocation)) = event else {
                panic!("HTTP listener did not enqueue the multipart callback request");
            };
            assert_eq!(invocation.callback, HostCallbackHandle(42));
            let [HostValue::Struct { fields, .. }] = invocation.arguments.as_slice() else {
                panic!("HTTP callback did not receive a request struct");
            };
            let value = |name: &str| {
                fields
                    .iter()
                    .find(|(field, _)| field == name)
                    .map(|(_, value)| value)
                    .unwrap()
            };
            assert!(matches!(value("body"), HostValue::String(text) if text.is_empty()));
            assert!(matches!(value("bodyBytes"), HostValue::Bytes(bytes) if bytes.as_ref() == body));
            assert!(
                matches!(value("multipartError"), HostValue::Null),
                "multipart parser rejected the request: {:?}",
                value("multipartError")
            );
            let HostValue::Array(parts) = value("multipartParts") else {
                panic!("multipartParts was not an array");
            };
            assert_eq!(parts.len(), 2);
            let HostValue::Struct { fields: text_fields, .. } = &parts[0] else {
                panic!("text multipart part was not a struct");
            };
            let text_value = |name: &str| {
                text_fields
                    .iter()
                    .find(|(field, _)| field == name)
                    .map(|(_, value)| value)
                    .unwrap()
            };
            assert!(matches!(text_value("fieldName"), HostValue::String(value) if value.as_ref() == "caption"));
            assert!(matches!(text_value("contentType"), HostValue::String(value) if value.as_ref() == "text/plain; charset=utf-8"));
            assert!(matches!(text_value("text"), HostValue::String(value) if value.as_ref() == "\u{fffd}"));
            assert!(matches!(text_value("bytes"), HostValue::Bytes(value) if value.as_ref() == b"\xef\xbb\xbf\xff"));
            let HostValue::Struct { fields: file_fields, .. } = &parts[1] else {
                panic!("file multipart part was not a struct");
            };
            let file_value = |name: &str| {
                file_fields
                    .iter()
                    .find(|(field, _)| field == name)
                    .map(|(_, value)| value)
                    .unwrap()
            };
            assert!(matches!(file_value("fieldName"), HostValue::String(value) if value.as_ref() == "upload"));
            assert!(matches!(file_value("fileName"), HostValue::String(value) if value.as_ref() == "file.bin"));
            assert!(matches!(file_value("contentType"), HostValue::String(value) if value.as_ref() == "application/octet-stream"));
            assert!(matches!(file_value("text"), HostValue::Null));
            assert!(matches!(file_value("bytes"), HostValue::Bytes(value) if value.as_ref() == [0, 0xff]));

            dispatcher
                .complete_callback(
                    invocation.request,
                    Ok(HttpResponse {
                        status: 200,
                        headers: Vec::new(),
                        body: "ok".to_owned(),
                        file_path: String::new(),
                        remove_file_after_open: false,
                    }),
                )
                .unwrap();
            let mut response = Vec::new();
            tokio::time::timeout(Duration::from_secs(2), client.read_to_end(&mut response))
                .await
                .unwrap()
                .unwrap();
            let response = String::from_utf8(response).unwrap();
            assert!(response.starts_with("HTTP/1.1 200 OK\r\n"));
            assert!(response.ends_with("\r\n\r\nok"));

            server.abort();
            let _ = server.await;
        });
            },
        );
    }
}
