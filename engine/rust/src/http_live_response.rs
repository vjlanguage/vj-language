use std::io;
use std::sync::Arc;
use std::sync::atomic::{AtomicUsize, Ordering};

use bytes::Bytes;
use http_body_util::{BodyExt, StreamBody};
use hyper::body::Frame;
use hyper::header::{CONTENT_LENGTH, HeaderValue};
use hyper::{Response, StatusCode};
use tokio::sync::{mpsc, oneshot, watch};

use crate::http_response_builder::{HttpBody, HttpResponse, full_body};

pub(crate) enum HttpReply {
    Buffered(HttpResponse),
    Live(Response<HttpBody>),
}

pub(crate) type ReplySender = oneshot::Sender<Result<HttpReply, String>>;
type DataSender = mpsc::UnboundedSender<Result<Frame<Bytes>, io::Error>>;

const HIGH_WATER_BYTES: usize = 64 * 1024;

#[derive(Clone)]
pub(crate) struct DrainHandle {
    queued: Arc<AtomicUsize>,
    drained: watch::Receiver<()>,
}

impl DrainHandle {
    fn writable(&self) -> bool {
        self.queued.load(Ordering::Acquire) < HIGH_WATER_BYTES
    }

    pub(crate) async fn wait(mut self) -> Result<(), String> {
        let queued = Arc::clone(&self.queued);
        self.drained
            .wait_for(|_| queued.load(Ordering::Acquire) < HIGH_WATER_BYTES)
            .await
            .map_err(|_| "live response closed before it drained".to_owned())?;
        Ok(())
    }
}

pub(crate) struct LiveWriter {
    frames: DataSender,
    drain: DrainHandle,
    remaining: Option<u64>,
}

impl LiveWriter {
    fn push(&mut self, bytes: Bytes) -> Result<bool, ()> {
        let length = bytes.len();
        if self
            .remaining
            .is_some_and(|remaining| length as u64 > remaining)
        {
            return Err(());
        }
        if length != 0 {
            self.drain.queued.fetch_add(length, Ordering::AcqRel);
            if self.frames.send(Ok(Frame::data(bytes))).is_err() {
                self.drain.queued.fetch_sub(length, Ordering::AcqRel);
                return Err(());
            }
            if let Some(remaining) = &mut self.remaining {
                *remaining -= length as u64;
            }
        }
        Ok(self.drain.writable())
    }
}

pub(crate) enum LiveResponse {
    Waiting(ReplySender),
    Streaming(Option<LiveWriter>),
    Finished,
}

impl LiveResponse {
    pub(crate) fn accepts_reply(&self) -> bool {
        matches!(self, Self::Waiting(reply) if !reply.is_closed())
    }

    pub(crate) fn headers_sent(&self) -> bool {
        !matches!(self, Self::Waiting(_))
    }

    pub(crate) fn send(
        &mut self,
        status: u16,
        headers: &[(String, String)],
        bytes: Bytes,
        is_head: bool,
    ) -> bool {
        let length = bytes.len() as u64;
        let Ok(response) = prepare(status, headers, full_body(bytes), Some(length), is_head) else {
            return false;
        };
        self.publish(response, Self::Finished)
    }

    pub(crate) fn write_head(
        &mut self,
        status: u16,
        headers: &[(String, String)],
        is_head: bool,
    ) -> bool {
        let (frames, receiver) = mpsc::unbounded_channel::<Result<Frame<Bytes>, io::Error>>();
        let (progress, drained) = watch::channel(());
        let queued = Arc::new(AtomicUsize::new(0));
        let drain = DrainHandle {
            queued: Arc::clone(&queued),
            drained,
        };
        let frames_read = futures_util::stream::unfold(
            (receiver, queued, progress),
            |(mut receiver, queued, progress)| async {
                let frame = receiver.recv().await?;
                if let Ok(frame) = &frame
                    && let Some(bytes) = frame.data_ref()
                {
                    let previous = queued.fetch_sub(bytes.len(), Ordering::AcqRel);
                    if previous >= HIGH_WATER_BYTES && previous - bytes.len() < HIGH_WATER_BYTES {
                        progress.send_replace(());
                    }
                }
                Some((frame, (receiver, queued, progress)))
            },
        );
        let Ok(response) = prepare(
            status,
            headers,
            StreamBody::new(frames_read).boxed(),
            None,
            is_head,
        ) else {
            return false;
        };
        let suppressed = crate::http_response_body::for_response(status, is_head, 0).suppress_body;
        let remaining = response
            .headers()
            .get(CONTENT_LENGTH)
            .and_then(|value| value.to_str().ok())
            .and_then(|value| value.parse().ok());
        self.publish(
            response,
            Self::Streaming((!suppressed).then_some(LiveWriter {
                frames,
                drain,
                remaining,
            })),
        )
    }

    pub(crate) fn publish(&mut self, response: Response<HttpBody>, next: Self) -> bool {
        if !matches!(self, Self::Waiting(_)) {
            return false;
        }
        let Self::Waiting(reply) = std::mem::replace(self, next) else {
            unreachable!("waiting state was checked");
        };
        if reply.send(Ok(HttpReply::Live(response))).is_ok() {
            true
        } else {
            *self = Self::Finished;
            false
        }
    }

    pub(crate) fn write(&mut self, bytes: Bytes, is_head: bool) -> bool {
        if matches!(self, Self::Waiting(_)) && !self.write_head(200, &[], is_head) {
            return false;
        }
        match self {
            Self::Streaming(Some(writer)) => writer.push(bytes).unwrap_or(false),
            Self::Streaming(None) => true,
            _ => false,
        }
    }

    pub(crate) fn drain_handle(&self) -> Option<DrainHandle> {
        match self {
            Self::Streaming(Some(writer)) if !writer.drain.writable() => Some(writer.drain.clone()),
            _ => None,
        }
    }

    pub(crate) fn end(&mut self, bytes: Bytes, is_head: bool) -> bool {
        if matches!(self, Self::Waiting(_)) {
            return self.send(200, &[], bytes, is_head);
        }
        match std::mem::replace(self, Self::Finished) {
            Self::Streaming(Some(mut writer)) => {
                if writer
                    .remaining
                    .is_some_and(|remaining| remaining != bytes.len() as u64)
                {
                    let _ = writer.frames.send(Err(io::Error::other(
                        "HTTP response ended at the wrong content length",
                    )));
                    return false;
                }
                writer.push(bytes).is_ok()
            }
            Self::Streaming(None) => true,
            _ => false,
        }
    }

    pub(crate) fn abort(self, error: String) {
        match self {
            Self::Waiting(reply) => {
                let _ = reply.send(Err(error));
            }
            Self::Streaming(Some(writer)) => {
                let _ = writer.frames.send(Err(io::Error::other(error)));
            }
            _ => {}
        }
    }
}

fn prepare(
    status: u16,
    headers: &[(String, String)],
    body: HttpBody,
    length: Option<u64>,
    is_head: bool,
) -> Result<Response<HttpBody>, io::Error> {
    if !(200..=599).contains(&status) {
        return Err(io::Error::other("invalid final HTTP response status"));
    }
    let mut declared = None;
    let mut application = Vec::with_capacity(headers.len());
    for (name, value) in headers {
        if name.eq_ignore_ascii_case("content-length") {
            let parsed = value.parse::<u64>().map_err(io::Error::other)?;
            if declared.replace(parsed).is_some() {
                return Err(io::Error::other("duplicate HTTP response content length"));
            }
        } else {
            application.push((name.clone(), value.clone()));
        }
    }
    let headers = crate::http_response_headers::validate(&application)?;
    if !is_head
        && let (Some(declared), Some(length)) = (declared, length)
        && declared != length
    {
        return Err(io::Error::other(
            "HTTP response body differs from its declared length",
        ));
    }
    let representation_length = declared.or(length);
    let policy = crate::http_response_body::for_response(
        status,
        is_head,
        representation_length.unwrap_or(0),
    );
    let body = if policy.suppress_body {
        full_body(Bytes::new())
    } else {
        body
    };
    let mut response = Response::builder()
        .status(StatusCode::from_u16(status).map_err(io::Error::other)?)
        .body(body)
        .map_err(io::Error::other)?;
    for (name, value) in headers {
        response.headers_mut().append(name, value);
    }
    let content_length = if policy.suppress_body {
        if status == 205 {
            Some(0)
        } else if status == 204 || status == 304 {
            None
        } else {
            representation_length
        }
    } else {
        representation_length
    };
    if let Some(length) = content_length {
        response.headers_mut().insert(
            CONTENT_LENGTH,
            HeaderValue::from_str(&length.to_string()).map_err(io::Error::other)?,
        );
    }
    Ok(response)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn drain_waits_for_the_consumer_and_length_errors_do_not_truncate() {
        tokio::runtime::Builder::new_current_thread()
            .enable_time()
            .build()
            .unwrap()
            .block_on(async {
                let (send, receive) = oneshot::channel();
                let mut live = LiveResponse::Waiting(send);
                assert!(live.write_head(200, &[], false));
                let payload = Bytes::from(vec![b'x'; HIGH_WATER_BYTES]);
                assert!(!live.write(payload.clone(), false));
                let drain = live.drain_handle().expect("payload filled the write queue");
                let Ok(HttpReply::Live(mut response)) = receive.await.unwrap() else {
                    panic!("live response head was not published");
                };
                let mut wait = tokio::spawn(drain.wait());
                assert!(
                    tokio::time::timeout(std::time::Duration::from_millis(10), &mut wait)
                        .await
                        .is_err()
                );
                let frame = response.body_mut().frame().await.unwrap().unwrap();
                assert_eq!(frame.into_data().unwrap(), payload);
                assert!(wait.await.unwrap().is_ok());
                assert!(live.end(Bytes::new(), false));
                assert!(
                    response
                        .into_body()
                        .collect()
                        .await
                        .unwrap()
                        .to_bytes()
                        .is_empty()
                );

                let (send, receive) = oneshot::channel();
                let mut live = LiveResponse::Waiting(send);
                assert!(live.write_head(
                    200,
                    &[("content-length".to_owned(), "3".to_owned())],
                    false
                ));
                assert!(!live.write(Bytes::from_static(b"abcd"), false));
                assert!(live.write(Bytes::from_static(b"a"), false));
                assert!(!live.end(Bytes::from_static(b"b"), false));
                let Ok(HttpReply::Live(response)) = receive.await.unwrap() else {
                    panic!("live response head was not published");
                };
                assert!(response.into_body().collect().await.is_err());
            });
    }
}
