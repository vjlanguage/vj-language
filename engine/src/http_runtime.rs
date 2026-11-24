//! HTTP/1 transport tasks hosted by the process-wide host-service runtime.
//!
//! Socket and protocol state stays in this module. The interpreter retains
//! ownership of VJ values, callbacks, and tasks; only owned request DTOs and
//! completion events cross the bounded host event bridge.

use std::collections::HashMap;
use std::io;
use std::net::SocketAddr;
use std::path::Path;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex, MutexGuard};

use bytes::{Bytes, BytesMut};
use futures_util::TryStreamExt;
use http_body_util::{BodyExt, Full, StreamBody, combinators::BoxBody};
use hyper::body::{Frame, Incoming};
use hyper::server::conn::http1;
use hyper::service::service_fn;
use hyper::{Request, Response, StatusCode};
use hyper_util::rt::TokioIo;
use tokio::io::AsyncReadExt;
use tokio::net::TcpListener;
use tokio::sync::oneshot;

use crate::execution::{
    HostCallbackHandle, HostCallbackId, HostCallbackInvocation, HostEvent, HostTaskCompletion,
    HostValue, TaskId,
};
use crate::host_event_queue::HostEventSender;

#[derive(Clone, Debug)]
pub struct HttpResponse {
    pub status: u16,
    pub headers: Vec<(String, String)>,
    pub body: String,
    pub file_path: String,
    pub remove_file_after_open: bool,
}

type HttpBody = BoxBody<Bytes, io::Error>;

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
    ) -> Result<Response<HttpBody>, io::Error> {
        if crate::http_request_framing::validate(request.headers()).is_err() {
            return Ok(Response::builder()
                .status(StatusCode::BAD_REQUEST)
                .header(hyper::header::CONNECTION, "close")
                .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
                .body(full_body(Bytes::from_static(b"invalid request framing")))
                .expect("static framing error response is valid"));
        }
        let (parts, mut body) = request.into_parts();
        let mut body_bytes = BytesMut::new();
        while let Some(frame) = body.frame().await {
            let frame = frame.map_err(io::Error::other)?;
            if let Ok(data) = frame.into_data() {
                if body_bytes.len().saturating_add(data.len())
                    > crate::http_request_limits::effective_limit(max_request_body_bytes)
                {
                    return Ok(text_response(
                        StatusCode::PAYLOAD_TOO_LARGE,
                        "request body too large",
                    ));
                }
                body_bytes.extend_from_slice(&data);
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
        let raw_body = body_bytes.freeze();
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
                crate::multipart_runtime::MAX_PART_BYTES,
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
            .map(|(name, value)| HostValue::Struct {
                nominal: header_key(),
                fields: vec![
                    (
                        "name".to_owned(),
                        HostValue::String(Arc::from(name.as_str())),
                    ),
                    (
                        "value".to_owned(),
                        HostValue::String(Arc::from(crate::http_text::decode_latin1(
                            value.as_bytes(),
                        ))),
                    ),
                ],
            })
            .collect::<Vec<_>>();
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
            Ok(Ok(response)) => build_response(response).await,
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

async fn build_response(mut response: HttpResponse) -> Result<Response<HttpBody>, io::Error> {
    // Validate the caller-owned response before opening or removing a file.
    // The native transport follows the same order so rejected responses have
    // no file-system side effects in either backend.
    if !(200..=599).contains(&response.status) {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "HTTP final response status is outside 200..599",
        ));
    }
    let mut status = StatusCode::from_u16(response.status)
        .map_err(|error| io::Error::new(io::ErrorKind::InvalidInput, error))?;
    let mut headers = crate::http_response_headers::validate(&response.headers)?;
    let body = if response.file_path.is_empty() {
        full_body(Bytes::from(response.body))
    } else {
        if !response.body.is_empty() || response.file_path.contains('\0') {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "HTTP file response requires a valid file path and empty text body",
            ));
        }
        match open_response_file(&response.file_path, response.remove_file_after_open).await? {
            Some(file) => {
                let chunks = futures_util::stream::try_unfold(file, |mut file| async move {
                    let mut buffer = vec![0; 64 * 1024];
                    let read = file.read(&mut buffer).await?;
                    if read == 0 {
                        return Ok(None);
                    }
                    buffer.truncate(read);
                    Ok(Some((Bytes::from(buffer), file)))
                })
                .map_ok(Frame::data);
                StreamBody::new(chunks).boxed()
            }
            None => {
                response.status = 404;
                status = StatusCode::NOT_FOUND;
                response.headers = vec![(
                    "content-type".to_owned(),
                    "text/plain; charset=utf-8".to_owned(),
                )];
                headers = crate::http_response_headers::validate(&response.headers)?;
                full_body(Bytes::from_static(b"not found"))
            }
        }
    };
    let mut result = Response::builder()
        .status(status)
        .body(body)
        .map_err(io::Error::other)?;
    for (name, value) in headers {
        result.headers_mut().append(name, value);
    }
    Ok(result)
}

async fn open_response_file(
    path: &str,
    remove_file_after_open: bool,
) -> Result<Option<tokio::fs::File>, io::Error> {
    let file = match tokio::fs::File::open(path).await {
        Ok(file) => file,
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::PermissionDenied
            ) =>
        {
            return Ok(None);
        }
        Err(error) => return Err(error),
    };
    if !file.metadata().await?.is_file() {
        return Ok(None);
    }
    if remove_file_after_open {
        tokio::fs::remove_file(Path::new(path))
            .await
            .map_err(|error| {
                io::Error::new(
                    error.kind(),
                    format!("HTTP temporary file could not be removed after opening: {error}"),
                )
            })?;
    }
    Ok(Some(file))
}

fn full_body(bytes: Bytes) -> HttpBody {
    Full::new(bytes).map_err(|never| match never {}).boxed()
}

fn text_response(status: StatusCode, body: &str) -> Response<HttpBody> {
    Response::builder()
        .status(status)
        .header(hyper::header::CONTENT_TYPE, "text/plain; charset=utf-8")
        .body(full_body(Bytes::copy_from_slice(body.as_bytes())))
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
    use super::*;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_FILE: AtomicU64 = AtomicU64::new(0);

    struct TemporaryFile(PathBuf);

    impl Drop for TemporaryFile {
        fn drop(&mut self) {
            let _ = std::fs::remove_file(&self.0);
        }
    }

    #[tokio::test]
    async fn file_response_streams_opened_file_before_removing_its_path() {
        let path = std::env::temp_dir().join(format!(
            "vj-http-response-{}-{}.txt",
            std::process::id(),
            NEXT_FILE.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::write(&path, b"temporary response").unwrap();
        let _cleanup = TemporaryFile(path.clone());

        let response = build_response(
            HttpResponse {
                status: 200,
                headers: Vec::new(),
                body: String::new(),
                file_path: path.to_string_lossy().into_owned(),
                remove_file_after_open: true,
            },
        )
        .await
        .unwrap();
        assert!(!path.exists());
        let body = response.into_body().collect().await.unwrap().to_bytes();
        assert_eq!(&body[..], b"temporary response");
    }

    #[tokio::test]
    async fn rejected_response_headers_do_not_remove_file_responses() {
        let path = std::env::temp_dir().join(format!(
            "vj-http-response-invalid-header-{}-{}.txt",
            std::process::id(),
            NEXT_FILE.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::write(&path, b"temporary response").unwrap();
        let _cleanup = TemporaryFile(path.clone());

        let result = build_response(
            HttpResponse {
                status: 200,
                headers: vec![("transfer-encoding".to_owned(), "chunked".to_owned())],
                body: String::new(),
                file_path: path.to_string_lossy().into_owned(),
                remove_file_after_open: true,
            },
        )
        .await;

        let error = match result {
            Ok(_) => panic!("transfer-encoding must be rejected before file removal"),
            Err(error) => error,
        };
        assert_eq!(error.kind(), io::ErrorKind::InvalidInput);
        assert!(path.exists());
    }

    #[tokio::test]
    async fn missing_file_response_uses_not_found_status_and_headers() {
        let path = std::env::temp_dir().join(format!(
            "vj-http-response-missing-file-{}-{}",
            std::process::id(),
            NEXT_FILE.fetch_add(1, Ordering::Relaxed)
        ));
        assert!(!path.exists());

        let response = build_response(
            HttpResponse {
                status: 200,
                headers: Vec::new(),
                body: String::new(),
                file_path: path.to_string_lossy().into_owned(),
                remove_file_after_open: false,
            },
        )
        .await
        .unwrap();

        assert_eq!(response.status(), StatusCode::NOT_FOUND);
        assert_eq!(
            response.headers().get(hyper::header::CONTENT_TYPE).unwrap(),
            "text/plain; charset=utf-8"
        );
        let body = response.into_body().collect().await.unwrap().to_bytes();
        assert_eq!(&body[..], b"not found");
    }
}
