//! Build validated HTTP responses before they cross the transport boundary.

use std::io;

use bytes::Bytes;
use futures_util::TryStreamExt;
use http_body_util::{BodyExt, Full, StreamBody, combinators::BoxBody};
use hyper::body::Frame;
use hyper::header::{CONTENT_LENGTH, CONTENT_RANGE, HeaderValue};
use hyper::{Response, StatusCode};
use tokio::io::{AsyncReadExt, AsyncSeekExt};

use crate::http_response_file::open_response_file;

#[derive(Clone, Debug)]
pub struct HttpResponse {
    pub status: u16,
    pub headers: Vec<(String, String)>,
    pub body: String,
    pub file_path: String,
    pub remove_file_after_open: bool,
}

pub(crate) type HttpBody = BoxBody<Bytes, io::Error>;

pub(crate) async fn build_response(
    response: HttpResponse,
    is_head: bool,
) -> Result<Response<HttpBody>, io::Error> {
    build(response, is_head, false).await
}

pub(crate) async fn build_live_file_response(
    response: HttpResponse,
    is_head: bool,
) -> Result<Response<HttpBody>, io::Error> {
    if response.file_path.is_empty() {
        return Err(io::Error::new(io::ErrorKind::InvalidInput, "HTTP file path is empty"));
    }
    build(response, is_head, true).await
}

async fn build(
    mut response: HttpResponse,
    is_head: bool,
    live_file: bool,
) -> Result<Response<HttpBody>, io::Error> {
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
    let mut declared_length = None;
    if live_file {
        let mut application_headers = Vec::with_capacity(response.headers.len());
        for (name, value) in std::mem::take(&mut response.headers) {
            if name.eq_ignore_ascii_case("content-length") {
                let length = decimal_length(value.trim_matches([' ', '\t']))
                    .ok_or_else(|| io::Error::other("invalid HTTP file content length"))?;
                if declared_length.replace(length).is_some() {
                    return Err(io::Error::other("duplicate HTTP file content length"));
                }
            } else {
                application_headers.push((name, value));
            }
        }
        response.headers = application_headers;
    }
    let mut headers = crate::http_response_headers::validate(&response.headers)?;
    let mut representation_length = content_length_for(response.body.len())?;
    let mut file_representation_length = None;
    let response_content_suppressed =
        crate::http_response_body::for_response(status.as_u16(), is_head, 0).suppress_body;
    let body = if response.file_path.is_empty() {
        full_body(Bytes::from(response.body))
    } else {
        if !response.body.is_empty() || response.file_path.contains('\0') {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "HTTP file response requires a valid file path and empty text body",
            ));
        }
        // A response that sends no content must not consume a one-shot file.
        match open_response_file(
            &response.file_path,
            !live_file && response.remove_file_after_open && !response_content_suppressed,
        )
        .await?
        {
            Some((mut file, length)) => {
                let length = if live_file && status == StatusCode::PARTIAL_CONTENT {
                    let range = headers.iter().find(|(name, _)| *name == CONTENT_RANGE)
                        .and_then(|(_, value)| value.to_str().ok())
                        .and_then(|value| file_range(value, length))
                        .ok_or_else(|| io::Error::other("invalid HTTP file content range"))?;
                    file.seek(io::SeekFrom::Start(range.0)).await?;
                    range.1
                } else {
                    length
                };
                if declared_length.is_some_and(|declared| declared != length) {
                    return Err(io::Error::other("HTTP file size does not match Content-Length"));
                }
                representation_length = length;
                file_representation_length = Some(length);
                let chunks = futures_util::stream::try_unfold(
                    (file, length),
                    |(mut file, remaining)| async move {
                        if remaining == 0 {
                            return Ok(None);
                        }
                        let mut buffer = vec![0; remaining.min(64 * 1024) as usize];
                        let read = file.read(&mut buffer).await?;
                        if read == 0 {
                            return Err(io::Error::new(
                                io::ErrorKind::UnexpectedEof,
                                "HTTP response file ended before its opened length",
                            ));
                        }
                        buffer.truncate(read);
                        Ok(Some((Bytes::from(buffer), (file, remaining - read as u64))))
                    },
                )
                .map_ok(Frame::data);
                StreamBody::new(chunks).boxed()
            }
            None if live_file => {
                return Err(io::Error::new(io::ErrorKind::NotFound, "HTTP file not found"));
            }
            None => {
                status = StatusCode::NOT_FOUND;
                response.headers = vec![(
                    "content-type".to_owned(),
                    "text/plain; charset=utf-8".to_owned(),
                )];
                headers = crate::http_response_headers::validate(&response.headers)?;
                let not_found = Bytes::from_static(b"not found");
                representation_length = content_length_for(not_found.len())?;
                full_body(not_found)
            }
        }
    };
    let policy =
        crate::http_response_body::for_response(status.as_u16(), is_head, representation_length);
    let content_length = if policy.suppress_body {
        policy.content_length
    } else {
        file_representation_length.or(policy.content_length)
    };
    if let Some(length) = content_length {
        let value = HeaderValue::from_str(&length.to_string()).map_err(io::Error::other)?;
        headers.push((CONTENT_LENGTH, value));
    }
    let body = if policy.suppress_body {
        full_body(Bytes::new())
    } else {
        body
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

fn file_range(value: &str, actual_length: u64) -> Option<(u64, u64)> {
    let value = value.trim_matches([' ', '\t']);
    if !value.get(..6)?.eq_ignore_ascii_case("bytes ") {
        return None;
    }
    let (bounds, length) = value[6..].split_once('/')?;
    let (start, end) = bounds.split_once('-')?;
    let start = decimal_length(start)?;
    let end = decimal_length(end)?;
    if decimal_length(length)? != actual_length || start > end || end >= actual_length {
        return None;
    }
    Some((start, end - start + 1))
}

fn decimal_length(value: &str) -> Option<u64> {
    if !value.bytes().all(|byte| byte.is_ascii_digit()) {
        return None;
    }
    value.parse().ok()
}

fn content_length_for(length: usize) -> Result<u64, io::Error> {
    u64::try_from(length).map_err(|_| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            "HTTP response representation length exceeds Content-Length range",
        )
    })
}

pub(crate) fn full_body(bytes: Bytes) -> HttpBody {
    Full::new(bytes).map_err(|never| match never {}).boxed()
}

#[cfg(test)]
mod tests {
    use super::{HttpResponse, build_response};
    use bytes::Bytes;
    use http_body_util::BodyExt;
    use hyper::body::Incoming;
    use hyper::header::{CONTENT_LENGTH, CONTENT_TYPE};
    use hyper::server::conn::http1;
    use hyper::service::service_fn;
    use hyper::{Method, Request, StatusCode};
    use hyper_util::rt::TokioIo;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};
    use std::{fs, io};
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    use tokio::net::{TcpListener, TcpStream};

    static NEXT_FILE: AtomicU64 = AtomicU64::new(0);

    struct TemporaryFile(PathBuf);

    impl Drop for TemporaryFile {
        fn drop(&mut self) {
            let _ = fs::remove_file(&self.0);
        }
    }

    fn temporary_file(label: &str) -> PathBuf {
        std::env::temp_dir().join(format!(
            "vj-http-response-builder-{label}-{}-{}",
            std::process::id(),
            NEXT_FILE.fetch_add(1, Ordering::Relaxed)
        ))
    }

    fn file_response(path: &std::path::Path, remove_file_after_open: bool) -> HttpResponse {
        HttpResponse {
            status: 200,
            headers: Vec::new(),
            body: String::new(),
            file_path: path.to_string_lossy().into_owned(),
            remove_file_after_open,
        }
    }

    fn text_response(status: u16, body: &str) -> HttpResponse {
        HttpResponse {
            status,
            headers: Vec::new(),
            body: body.to_owned(),
            file_path: String::new(),
            remove_file_after_open: false,
        }
    }

    async fn wire_response(response: HttpResponse, method: Method) -> (String, usize) {
        let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        let server = tokio::spawn(async move {
            let (stream, _) = listener.accept().await.unwrap();
            let service = service_fn(move |request: Request<Incoming>| {
                let response = response.clone();
                async move { build_response(response, request.method() == Method::HEAD).await }
            });
            http1::Builder::new()
                .serve_connection(TokioIo::new(stream), service)
                .await
                .unwrap();
        });

        let mut stream = TcpStream::connect(address).await.unwrap();
        let request = format!(
            "{} / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n",
            method.as_str()
        );
        stream.write_all(request.as_bytes()).await.unwrap();
        let mut bytes = Vec::new();
        stream.read_to_end(&mut bytes).await.unwrap();
        server.await.unwrap();

        let header_end = bytes
            .windows(4)
            .position(|window| window == b"\r\n\r\n")
            .expect("HTTP response must contain a header terminator");
        let headers = String::from_utf8(bytes[..header_end].to_vec())
            .unwrap()
            .to_ascii_lowercase();
        let body_length = bytes.len() - header_end - 4;
        (headers, body_length)
    }

    #[tokio::test]
    async fn live_file_response_prepares_a_validated_range_before_cleanup() {
        crate::isolate_async_test!(
            live_file_response_prepares_a_validated_range_before_cleanup,
            check_live_file_range
        );
    }

    async fn check_live_file_range() {
        let path = temporary_file("live-range");
        fs::write(&path, b"abcdef").unwrap();
        let _cleanup = TemporaryFile(path.clone());
        let mut file = file_response(&path, true);
        file.status = 206;
        file.headers = vec![
            ("content-range".to_owned(), "bytes 2-4/6".to_owned()),
            ("content-length".to_owned(), " 3 ".to_owned()),
        ];
        let response = super::build_live_file_response(file.clone(), false).await.unwrap();
        assert_eq!(response.headers()[CONTENT_LENGTH], "3");
        assert_eq!(response.into_body().collect().await.unwrap().to_bytes(), "cde");
        assert!(path.exists());

        file.headers[1].1 = "4".to_owned();
        assert!(super::build_live_file_response(file, false).await.is_err());
        assert!(path.exists());
    }

    #[test]
    fn file_response_streams_opened_file_before_removing_its_path() {
        crate::isolated_test_process::run(
            "http-response-builder-file_response_streams_opened_file_before_removing_its_path",
            "http_response_builder::tests::file_response_streams_opened_file_before_removing_its_path",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("remove-after-open");
                    fs::write(&path, b"temporary response").unwrap();
                    let _cleanup = TemporaryFile(path.clone());

                    let response = build_response(file_response(&path, true), false)
                        .await
                        .unwrap();
                    assert!(!path.exists());
                    let body = response.into_body().collect().await.unwrap().to_bytes();
                    assert_eq!(&body[..], b"temporary response");
                });
            },
        );
    }

    #[test]
    fn file_response_stream_is_bounded_by_opened_representation_length() {
        crate::isolated_test_process::run(
            "http-response-builder-file_response_stream_is_bounded_by_opened_representation_length",
            "http_response_builder::tests::file_response_stream_is_bounded_by_opened_representation_length",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("opened-length");
                    let original = b"opened representation";
                    fs::write(&path, original).unwrap();
                    let _cleanup = TemporaryFile(path.clone());

                    let response = build_response(file_response(&path, false), false)
                        .await
                        .unwrap();
                    assert_eq!(
                        response.headers()[CONTENT_LENGTH],
                        original.len().to_string()
                    );
                    let mut file = fs::OpenOptions::new().append(true).open(&path).unwrap();
                    io::Write::write_all(&mut file, b" appended after open").unwrap();

                    let body = response.into_body().collect().await.unwrap().to_bytes();
                    assert_eq!(&body[..], original);
                });
            },
        );
    }

    #[test]
    fn file_response_stream_reports_early_eof_after_truncation() {
        crate::isolated_test_process::run(
            "http-response-builder-file_response_stream_reports_early_eof_after_truncation",
            "http_response_builder::tests::file_response_stream_reports_early_eof_after_truncation",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("opened-length-truncated");
                    fs::write(&path, b"opened representation").unwrap();
                    let _cleanup = TemporaryFile(path.clone());

                    let response = build_response(file_response(&path, false), false)
                        .await
                        .unwrap();
                    fs::write(&path, b"").unwrap();

                    let error = match response.into_body().collect().await {
                        Ok(_) => panic!("a truncated response file must not complete normally"),
                        Err(error) => error,
                    };
                    assert_eq!(error.kind(), io::ErrorKind::UnexpectedEof);
                });
            },
        );
    }

    #[test]
    fn file_get_wire_response_uses_known_length_framing() {
        crate::isolated_test_process::run(
            "http-response-builder-file_get_wire_response_uses_known_length_framing",
            "http_response_builder::tests::file_get_wire_response_uses_known_length_framing",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("known-length-wire");
                    let payload = b"known response representation";
                    fs::write(&path, payload).unwrap();
                    let _cleanup = TemporaryFile(path.clone());

                    let (headers, body_length) =
                        wire_response(file_response(&path, false), Method::GET).await;

                    assert!(headers.starts_with("http/1.1 200"));
                    assert!(
                        headers.contains(&format!("\r\ncontent-length: {}\r\n", payload.len()))
                    );
                    assert!(!headers.contains("\r\ntransfer-encoding: chunked\r\n"));
                    assert_eq!(body_length, payload.len());
                });
            },
        );
    }

    #[test]
    fn rejected_response_headers_do_not_remove_file_responses() {
        crate::isolated_test_process::run(
            "http-response-builder-rejected_response_headers_do_not_remove_file_responses",
            "http_response_builder::tests::rejected_response_headers_do_not_remove_file_responses",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("invalid-header");
                    fs::write(&path, b"temporary response").unwrap();
                    let _cleanup = TemporaryFile(path.clone());
                    let mut response = file_response(&path, true);
                    response
                        .headers
                        .push(("transfer-encoding".into(), "chunked".into()));

                    let error = match build_response(response, false).await {
                        Ok(_) => panic!("transfer-encoding must be rejected before file removal"),
                        Err(error) => error,
                    };
                    assert_eq!(error.kind(), io::ErrorKind::InvalidInput);
                    assert!(path.exists());
                });
            },
        );
    }

    #[test]
    fn head_file_response_reports_open_file_length_without_body() {
        crate::isolated_test_process::run(
            "http-response-builder-head_file_response_reports_open_file_length_without_body",
            "http_response_builder::tests::head_file_response_reports_open_file_length_without_body",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("head-file");
                    let payload = b"known file representation";
                    fs::write(&path, payload).unwrap();
                    let _cleanup = TemporaryFile(path.clone());

                    let response = build_response(file_response(&path, false), true)
                        .await
                        .unwrap();
                    assert_eq!(
                        response.headers()[CONTENT_LENGTH],
                        payload.len().to_string()
                    );
                    assert!(
                        response
                            .into_body()
                            .collect()
                            .await
                            .unwrap()
                            .to_bytes()
                            .is_empty()
                    );
                });
            },
        );
    }

    #[test]
    fn head_text_response_reports_representation_length_without_body() {
        crate::isolated_test_process::run(
            "http-response-builder-head_text_response_reports_representation_length_without_body",
            "http_response_builder::tests::head_text_response_reports_representation_length_without_body",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let response = build_response(text_response(200, "雪"), true)
                        .await
                        .unwrap();
                    assert_eq!(response.headers()[CONTENT_LENGTH], "3");
                    assert!(
                        response
                            .into_body()
                            .collect()
                            .await
                            .unwrap()
                            .to_bytes()
                            .is_empty()
                    );
                });
            },
        );
    }

    #[test]
    fn reset_content_response_has_zero_length_and_no_body() {
        crate::isolated_test_process::run(
            "http-response-builder-reset_content_response_has_zero_length_and_no_body",
            "http_response_builder::tests::reset_content_response_has_zero_length_and_no_body",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let response = build_response(text_response(205, "ignored"), false)
                        .await
                        .unwrap();
                    assert_eq!(response.headers()[CONTENT_LENGTH], "0");
                    assert!(
                        response
                            .into_body()
                            .collect()
                            .await
                            .unwrap()
                            .to_bytes()
                            .is_empty()
                    );
                });
            },
        );
    }

    #[test]
    fn bodyless_statuses_do_not_consume_one_shot_file_responses() {
        crate::isolated_test_process::run(
            "http-response-builder-bodyless_statuses_do_not_consume_one_shot_file_responses",
            "http_response_builder::tests::bodyless_statuses_do_not_consume_one_shot_file_responses",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    for status in [204, 205, 304] {
                        let path = temporary_file(&format!("bodyless-{status}"));
                        fs::write(&path, b"temporary response").unwrap();
                        let _cleanup = TemporaryFile(path.clone());
                        let mut response = file_response(&path, true);
                        response.status = status;

                        let response = build_response(response, false).await.unwrap();

                        assert_eq!(response.status().as_u16(), status);
                        assert!(path.exists(), "status {status} consumed its one-shot file");
                        let body = response.into_body().collect().await.unwrap().to_bytes();
                        assert!(body.is_empty(), "status {status} sent response content");
                        assert!(path.exists(), "status {status} consumed its one-shot file");
                    }
                });
            },
        );
    }

    #[test]
    fn head_wire_response_has_representation_length_and_no_content() {
        crate::isolated_test_process::run(
            "http-response-builder-head_wire_response_has_representation_length_and_no_content",
            "http_response_builder::tests::head_wire_response_has_representation_length_and_no_content",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (headers, body_length) =
                        wire_response(text_response(200, "雪"), Method::HEAD).await;

                    assert!(headers.starts_with("http/1.1 200"));
                    assert!(headers.contains("\r\ndate: "));
                    assert!(!headers.contains("\r\nuwebsockets:"));
                    assert!(headers.contains("\r\ncontent-length: 3\r\n"));
                    assert_eq!(body_length, 0);
                });
            },
        );
    }

    #[test]
    fn reset_content_wire_response_has_no_content() {
        crate::isolated_test_process::run(
            "http-response-builder-reset_content_wire_response_has_no_content",
            "http_response_builder::tests::reset_content_wire_response_has_no_content",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let (headers, body_length) =
                        wire_response(text_response(205, "must not be sent"), Method::POST).await;

                    assert!(headers.starts_with("http/1.1 205"));
                    assert!(headers.contains("\r\ncontent-length: 0\r\n"));
                    assert_eq!(body_length, 0);
                });
            },
        );
    }

    #[test]
    fn head_missing_file_reports_not_found_representation_length_without_body() {
        crate::isolated_test_process::run(
            "http-response-builder-head_missing_file_reports_not_found_representation_length_without_body",
            "http_response_builder::tests::head_missing_file_reports_not_found_representation_length_without_body",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("head-missing-file");
                    let response = build_response(file_response(&path, false), true)
                        .await
                        .unwrap();

                    assert_eq!(response.status(), StatusCode::NOT_FOUND);
                    assert_eq!(response.headers()[CONTENT_LENGTH], "9");
                    assert!(
                        response
                            .into_body()
                            .collect()
                            .await
                            .unwrap()
                            .to_bytes()
                            .is_empty()
                    );
                });
            },
        );
    }

    #[test]
    fn missing_file_response_uses_not_found_status_and_headers() {
        crate::isolated_test_process::run(
            "http-response-builder-missing_file_response_uses_not_found_status_and_headers",
            "http_response_builder::tests::missing_file_response_uses_not_found_status_and_headers",
            || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .unwrap();
                runtime.block_on(async {
                    let path = temporary_file("missing-file");
                    assert!(!path.exists());

                    let response = build_response(file_response(&path, false), false)
                        .await
                        .unwrap();
                    assert_eq!(response.status(), StatusCode::NOT_FOUND);
                    assert_eq!(
                        response.headers()[CONTENT_TYPE],
                        "text/plain; charset=utf-8"
                    );
                    let body = response.into_body().collect().await.unwrap().to_bytes();
                    assert_eq!(body, Bytes::from_static(b"not found"));
                });
            },
        );
    }
}
