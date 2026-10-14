//! HTTP/1 transport tasks hosted by the process-wide host-service runtime.
//!
//! Socket and protocol state stays in this module. The interpreter retains
//! ownership of VJ values, callbacks, and tasks; only owned request DTOs and
//! completion events cross the bounded host event bridge.

use std::collections::HashMap;
use std::io;
use std::net::SocketAddr;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex, MutexGuard};

use bytes::{Bytes, BytesMut};
use http_body_util::{BodyExt, Full};
use hyper::body::Incoming;
use hyper::header::{HeaderName, HeaderValue};
use hyper::server::conn::http1;
use hyper::service::service_fn;
use hyper::{Request, Response, StatusCode};
use hyper_util::rt::TokioIo;
use tokio::net::TcpListener;
use tokio::sync::oneshot;

use crate::execution::{
    HostCallbackHandle, HostCallbackId, HostCallbackInvocation, HostEvent, HostTaskCompletion,
    HostValue, TaskId,
};
use crate::host_event_queue::HostEventSender;

const MAX_REQUEST_BODY_BYTES: usize = 64 << 20;
const MAX_MULTIPART_PART_BYTES: usize = 10 << 20;

#[derive(Clone, Debug)]
pub struct HttpResponse {
    pub status: u16,
    pub headers: Vec<(String, String)>,
    pub body: String,
}

type ReplySender = oneshot::Sender<Result<HttpResponse, String>>;

/// Thread-safe request/reply bridge shared by HTTP connections and ProcessHost.
#[derive(Clone)]
pub(crate) struct HttpDispatcher {
    sender: HostEventSender<HostEvent>,
    replies: Arc<Mutex<HashMap<HostCallbackId, ReplySender>>>,
    next_request: Arc<AtomicU64>,
}

impl HttpDispatcher {
    pub(crate) fn new(sender: HostEventSender<HostEvent>) -> Self {
        Self {
            sender,
            replies: Arc::new(Mutex::new(HashMap::new())),
            next_request: Arc::new(AtomicU64::new(1)),
        }
    }

    pub(crate) fn complete_callback(
        &self,
        request: HostCallbackId,
        outcome: Result<HttpResponse, String>,
    ) -> Result<(), String> {
        let reply = lock_recover(&self.replies)
            .remove(&request)
            .ok_or_else(|| "HTTP callback request is no longer active".to_owned())?;
        reply
            .send(outcome)
            .map_err(|_| "HTTP client stopped waiting for its response".to_owned())
    }

    pub(crate) async fn run_server(
        &self,
        address: SocketAddr,
        max_request_body_bytes: usize,
        callback: HostCallbackHandle,
        task: TaskId,
        event_sender: HostEventSender<HostEvent>,
    ) {
        let outcome = match TcpListener::bind(address).await {
            Ok(listener) => {
                if std::env::var_os("VJ_API_STARTUP_TRACE").is_some() {
                    eprintln!(
                        "[VJ_HTTP_STARTUP] phase=listener_ready elapsed_ms={}",
                        crate::host::process_monotonic_milliseconds()
                    );
                }
                accept_connections(listener, self.clone(), callback, max_request_body_bytes)
                    .await
                    .map(|()| HostValue::Null)
            }
            Err(error) => Err(format!(
                "could not bind HTTP listener at {address}: {error}"
            )),
        };
        let _ = event_sender
            .send(HostEvent::TaskCompletion(HostTaskCompletion {
                task,
                outcome,
            }))
            .await;
        let _ = event_sender
            .send(HostEvent::CallbackRelease(callback))
            .await;
    }

    async fn enqueue_request(
        &self,
        callback: HostCallbackHandle,
        arguments: Vec<HostValue>,
    ) -> Result<oneshot::Receiver<Result<HttpResponse, String>>, String> {
        let request = self
            .next_request
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map(HostCallbackId)
            .map_err(|_| "HTTP callback request ID space is exhausted".to_owned())?;
        let (reply_tx, reply_rx) = oneshot::channel();
        lock_recover(&self.replies).insert(request, reply_tx);
        let event = HostEvent::Callback(HostCallbackInvocation {
            request,
            callback,
            arguments,
        });
        // The shared bounded queue applies backpressure across every host service.
        if self.sender.send(event).await.is_err() {
            lock_recover(&self.replies).remove(&request);
            return Err("VJ host event queue is closed".to_owned());
        }
        Ok(reply_rx)
    }

    async fn handle_request(
        &self,
        request: Request<Incoming>,
        callback: HostCallbackHandle,
        peer: SocketAddr,
        max_request_body_bytes: usize,
    ) -> Result<Response<Full<Bytes>>, io::Error> {
        let (parts, mut body) = request.into_parts();
        let mut body_bytes = BytesMut::new();
        while let Some(frame) = body.frame().await {
            let frame = frame.map_err(io::Error::other)?;
            if let Ok(data) = frame.into_data() {
                if body_bytes.len().saturating_add(data.len())
                    > max_request_body_bytes.min(MAX_REQUEST_BODY_BYTES)
                {
                    return Ok(text_response(
                        StatusCode::PAYLOAD_TOO_LARGE,
                        "request body too large",
                    ));
                }
                body_bytes.extend_from_slice(&data);
            }
        }
        let content_type = parts
            .headers
            .get(hyper::header::CONTENT_TYPE)
            .and_then(|value| value.to_str().ok())
            .unwrap_or("");
        let is_multipart = content_type
            .get(.."multipart/form-data".len())
            .is_some_and(|prefix| prefix.eq_ignore_ascii_case("multipart/form-data"));
        let raw_body = body_bytes.freeze();
        let body = if is_multipart {
            String::new()
        } else {
            String::from_utf8(raw_body.to_vec()).unwrap_or_default()
        };
        let (multipart_parts, multipart_error) = if is_multipart {
            let (parts, error_code) = match crate::multipart_runtime::parse(
                content_type,
                raw_body.clone(),
                max_request_body_bytes,
                MAX_MULTIPART_PART_BYTES,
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
        let headers = parts
            .headers
            .iter()
            .map(|(name, value)| {
                Ok(HostValue::Struct {
                    nominal: header_key(),
                    fields: vec![
                        (
                            "name".to_owned(),
                            HostValue::String(Arc::from(name.as_str())),
                        ),
                        (
                            "value".to_owned(),
                            HostValue::String(Arc::from(value.to_str().map_err(io::Error::other)?)),
                        ),
                    ],
                })
            })
            .collect::<Result<Vec<_>, io::Error>>()?;
        let request_value = HostValue::Struct {
            nominal: request_key(),
            fields: vec![
                (
                    "method".to_owned(),
                    HostValue::String(Arc::from(parts.method.as_str())),
                ),
                (
                    "path".to_owned(),
                    HostValue::String(Arc::from(parts.uri.path())),
                ),
                (
                    "query".to_owned(),
                    HostValue::String(Arc::from(parts.uri.query().unwrap_or(""))),
                ),
                ("headers".to_owned(), HostValue::Array(headers)),
                ("body".to_owned(), HostValue::String(Arc::from(body))),
                ("bodyBytes".to_owned(), HostValue::Bytes(raw_body)),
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
            ],
        };
        let reply = self
            .enqueue_request(callback, vec![request_value])
            .await
            .map_err(io::Error::other)?;
        match reply.await {
            Ok(Ok(response)) => build_response(response),
            Ok(Err(error)) => {
                eprintln!("VJ HTTP request handler failed: {error}");
                Ok(text_response(
                    StatusCode::INTERNAL_SERVER_ERROR,
                    "request handler failed",
                ))
            }
            Err(_) => Ok(text_response(
                StatusCode::INTERNAL_SERVER_ERROR,
                "request handler failed",
            )),
        }
    }
}

async fn accept_connections(
    listener: TcpListener,
    dispatcher: HttpDispatcher,
    callback: HostCallbackHandle,
    max_request_body_bytes: usize,
) -> Result<(), String> {
    let mut connections = tokio::task::JoinSet::new();
    loop {
        tokio::select! {
            accepted = listener.accept() => match accepted {
                Ok((stream, peer)) => {
                    let dispatcher = dispatcher.clone();
                    connections.spawn(async move {
                        let io = TokioIo::new(stream);
                        let service = service_fn(move |request| {
                            let dispatcher = dispatcher.clone();
                            async move { dispatcher.handle_request(request, callback, peer, max_request_body_bytes).await }
                        });
                        if let Err(error) = http1::Builder::new().serve_connection(io, service).await {
                            eprintln!("VJ HTTP connection error: {error}");
                        }
                    });
                }
                Err(error) => {
                    while connections.join_next().await.is_some() {}
                    return Err(format!("HTTP accept failed: {error}"));
                }
            },
            Some(_) = connections.join_next(), if !connections.is_empty() => {}
        }
    }
}

fn build_response(response: HttpResponse) -> Result<Response<Full<Bytes>>, io::Error> {
    let status = StatusCode::from_u16(response.status)
        .map_err(|error| io::Error::new(io::ErrorKind::InvalidInput, error))?;
    let mut result = Response::builder()
        .status(status)
        .body(Full::new(Bytes::from(response.body)))
        .map_err(io::Error::other)?;
    for (name, value) in response.headers {
        let name = HeaderName::from_bytes(name.as_bytes()).map_err(io::Error::other)?;
        let value = HeaderValue::from_str(&value).map_err(io::Error::other)?;
        result.headers_mut().append(name, value);
    }
    Ok(result)
}

fn text_response(status: StatusCode, body: &str) -> Response<Full<Bytes>> {
    Response::builder()
        .status(status)
        .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
        .body(Full::new(Bytes::copy_from_slice(body.as_bytes())))
        .expect("static response is valid")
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
        MultipartError::InvalidUtf8Field => "invalid_utf8_field",
        MultipartError::TooManyParts => "too_many_parts",
        MultipartError::TooManyFiles => "too_many_files",
        MultipartError::TooManyFields => "too_many_fields",
        MultipartError::FieldTooLarge => "field_too_large",
        MultipartError::FileTooLarge => "file_too_large",
        MultipartError::BodyTooLarge => "body_too_large",
    }
}
