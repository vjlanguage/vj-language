//! HTTPS transfers used by the standard library host intrinsic.

use std::fs::{self, File, OpenOptions};
use std::io::{self, Cursor};
use std::path::{Path, PathBuf};
use std::sync::OnceLock;
use std::time::{Duration, SystemTime, UNIX_EPOCH};

use bytes::Bytes;
use futures_util::stream;
use reqwest::header::{HeaderMap, HeaderName, HeaderValue};
use reqwest::{Client, Method, Url};
use serde::Deserialize;
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::time::sleep;

use crate::execution::WeakCancellationScope;

pub(crate) const MAX_OPTIONS_BYTES: usize = 64 * 1024;
const MAX_TRANSFER_BYTES: u64 = 4 * 1024 * 1024 * 1024;
const MAX_HEADER_BYTES: usize = 64 * 1024;
const REQUEST_TIMEOUT: Duration = Duration::from_secs(24);
const CONNECT_TIMEOUT: Duration = Duration::from_secs(4);
const LARGE_UPLOAD_THRESHOLD_BYTES: u64 = 128 * 1024 * 1024;
const LARGE_UPLOAD_TIMEOUT: Duration = Duration::from_secs(1800);
const DEADLINE_EXTRA_SECONDS: u64 = 6;
const STREAM_CHUNK_BYTES: usize = 64 * 1024;
const FORBIDDEN_REQUEST_HEADERS: [&str; 5] = [
    "content-length",
    "transfer-encoding",
    "host",
    "connection",
    "proxy-authorization",
];

static CLIENT: OnceLock<Result<Client, String>> = OnceLock::new();

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct TransferOptions {
    method: String,
    url: String,
    headers: Vec<TransferHeader>,
    request_body_path: String,
    response_body_path: String,
    max_body_bytes: u64,
    deadline_unix_seconds: u64,
}

#[derive(Deserialize)]
struct TransferHeader {
    name: String,
    value: String,
}

pub(crate) async fn run_transfer(
    cwd: &Path,
    scope: &WeakCancellationScope,
    metadata_path: &str,
    options_bytes: &[u8],
) -> bool {
    let client = match client() {
        Ok(client) => client,
        Err(_) => return false,
    };
    run_transfer_inner(cwd, scope, metadata_path, options_bytes, &client)
        .await
        .unwrap_or(false)
}

async fn run_transfer_inner(
    cwd: &Path,
    scope: &WeakCancellationScope,
    metadata_path: &str,
    options_bytes: &[u8],
    client: &Client,
) -> Result<bool, String> {
    if options_bytes.is_empty()
        || options_bytes.len() > MAX_OPTIONS_BYTES
        || !absolute_path(metadata_path)
        || cancelled(scope)
    {
        return Ok(false);
    }
    let options: TransferOptions = match serde_json::from_slice(options_bytes) {
        Ok(options) => options,
        Err(_) => return Ok(false),
    };
    if !allowed_method(&options.method)
        || options.max_body_bytes > MAX_TRANSFER_BYTES
        || !valid_url(&options.url)
        || ((!options.request_body_path.is_empty())
            && matches!(options.method.as_str(), "GET" | "HEAD"))
    {
        return Ok(false);
    }

    let metadata_path = resolve_absolute_path(cwd, metadata_path)?;
    let request_path = resolve_optional_path(cwd, &options.request_body_path)?;
    let response_path = resolve_optional_path(cwd, &options.response_body_path)?;
    if same_path(&metadata_path, response_path.as_deref())
        || same_path(&metadata_path, request_path.as_deref())
        || same_path_optional(request_path.as_deref(), response_path.as_deref())
    {
        return Ok(false);
    }

    let request_file = match request_path.as_deref() {
        Some(path) => match open_regular_file(path, false) {
            Ok(file) => Some(file),
            Err(_) => return Ok(false),
        },
        None => None,
    };
    let request_size = match request_file.as_ref() {
        Some(file) => match file.metadata() {
            Ok(metadata) if metadata.len() <= MAX_TRANSFER_BYTES => metadata.len(),
            _ => return Ok(false),
        },
        None => 0,
    };
    let timeout = if request_size > LARGE_UPLOAD_THRESHOLD_BYTES {
        LARGE_UPLOAD_TIMEOUT
    } else {
        REQUEST_TIMEOUT
    };
    if !valid_deadline(options.deadline_unix_seconds, timeout) {
        return Ok(false);
    }
    let response_file = match response_path.as_deref() {
        Some(path) => match open_regular_file(path, true) {
            Ok(file) => Some(file),
            Err(_) => return Ok(false),
        },
        None => None,
    };
    let metadata_file = match open_regular_file(&metadata_path, true) {
        Ok(file) => file,
        Err(_) => return Ok(false),
    };
    if aliases(request_file.as_ref(), response_file.as_ref())
        || aliases(request_file.as_ref(), Some(&metadata_file))
        || aliases(response_file.as_ref(), Some(&metadata_file))
    {
        return Ok(false);
    }
    for file in response_file.iter().chain(std::iter::once(&metadata_file)) {
        if restrict_private_and_truncate(file).is_err() {
            return Ok(false);
        }
    }
    let mut response_file = response_file.map(tokio::fs::File::from_std);
    let metadata_file = tokio::fs::File::from_std(metadata_file);

    let mut headers = HeaderMap::new();
    for header in options.headers {
        let Ok(name) = HeaderName::from_bytes(header.name.as_bytes()) else {
            return Ok(false);
        };
        if FORBIDDEN_REQUEST_HEADERS.contains(&name.as_str()) {
            return Ok(false);
        }
        let Ok(value) = HeaderValue::from_bytes(header.value.as_bytes()) else {
            return Ok(false);
        };
        headers.append(name, value);
    }
    if request_file.is_some() {
        let Ok(value) = HeaderValue::from_str(&request_size.to_string()) else {
            return Ok(false);
        };
        headers.insert(reqwest::header::CONTENT_LENGTH, value);
    }

    let method = Method::from_bytes(options.method.as_bytes()).map_err(|_| "invalid method")?;
    let url = Url::parse(&options.url).map_err(|_| "invalid URL")?;
    let mut request = client.request(method, url).headers(headers).timeout(timeout);
    if let Some(file) = request_file {
        let file = tokio::fs::File::from_std(file);
        request = request.body(reqwest::Body::wrap_stream(file_stream(file, request_size)));
    }
    let request = match request.build() {
        Ok(request) => request,
        Err(_) => return Ok(false),
    };
    let mut response = tokio::select! {
        result = client.execute(request) => match result {
            Ok(response) => response,
            Err(error) => return Err(format!("HTTPS request failed: {error:?}")),
        },
        _ = wait_for_cancellation(scope) => return Ok(false),
    };
    if cancelled(scope) || !valid_response_headers(response.headers()) {
        return Ok(false);
    }

    let status = response.status().as_u16();
    let header_values = normalized_response_headers(response.headers());
    let mut bytes_written = 0_u64;
    if let Some(file) = response_file.as_mut() {
        loop {
            let chunk = tokio::select! {
                result = response.chunk() => match result {
                    Ok(Some(chunk)) => chunk,
                    Ok(None) => break,
                    Err(error) => return Err(format!("read HTTPS response body: {error}")),
                },
                _ = wait_for_cancellation(scope) => return Ok(false),
            };
            let Some(next_size) = bytes_written.checked_add(chunk.len() as u64) else {
                return Ok(false);
            };
            if next_size > options.max_body_bytes {
                return Ok(false);
            }
            if file.write_all(&chunk).await.is_err() {
                return Ok(false);
            }
            bytes_written = next_size;
        }
        if file.flush().await.is_err() {
            return Ok(false);
        }
    } else {
        loop {
            let chunk = tokio::select! {
                result = response.chunk() => match result {
                    Ok(Some(chunk)) => chunk,
                    Ok(None) => break,
                    Err(error) => return Err(format!("read HTTPS response body: {error}")),
                },
                _ = wait_for_cancellation(scope) => return Ok(false),
            };
            let Some(next_size) = bytes_written.checked_add(chunk.len() as u64) else {
                return Ok(false);
            };
            if next_size > options.max_body_bytes {
                return Ok(false);
            }
            bytes_written = next_size;
        }
    }
    if cancelled(scope) {
        return Ok(false);
    }
    let metadata = serde_json::json!({
        "status": status.to_string(),
        "headers": header_values,
    });
    let encoded =
        serde_json::to_vec(&metadata).map_err(|_| "could not encode response metadata")?;
    let mut output = metadata_file;
    if output.write_all(&encoded).await.is_err() || output.flush().await.is_err() {
        return Ok(false);
    }
    Ok(true)
}

fn client() -> Result<Client, String> {
    CLIENT
        .get_or_init(|| build_client(std::env::var_os("SSL_CERT_FILE").map(PathBuf::from)))
        .clone()
}

fn build_client(certificate_file: Option<PathBuf>) -> Result<Client, String> {
    let mut builder = Client::builder()
        .https_only(true)
        .redirect(reqwest::redirect::Policy::none())
        .connect_timeout(CONNECT_TIMEOUT)
        .http1_max_headers(1024)
        .http2_max_header_list_size(MAX_HEADER_BYTES as u32);
    if let Some(path) = certificate_file {
        let pem = fs::read(path).map_err(|error| format!("read HTTPS trust file: {error}"))?;
        let mut reader = Cursor::new(pem);
        let certificates = rustls_pemfile::certs(&mut reader)
            .collect::<Result<Vec<_>, _>>()
            .map_err(|error| format!("parse HTTPS trust file: {error}"))?;
        if certificates.is_empty() {
            return Err("HTTPS trust file contains no certificates".to_owned());
        }
        let certificates = certificates
            .into_iter()
            .map(|certificate| reqwest::Certificate::from_der(certificate.as_ref()))
            .collect::<Result<Vec<_>, _>>()
            .map_err(|error| format!("load HTTPS trust certificate: {error}"))?;
        builder = builder.tls_certs_merge(certificates);
    }
    builder
        .build()
        .map_err(|error| format!("configure HTTPS client: {error}"))
}

fn file_stream(
    file: tokio::fs::File,
    size: u64,
) -> impl futures_util::Stream<Item = Result<Bytes, io::Error>> + Send + 'static {
    stream::try_unfold((file, size), |(mut file, remaining)| async move {
        if remaining == 0 {
            return Ok(None);
        }
        let mut buffer = vec![0; remaining.min(STREAM_CHUNK_BYTES as u64) as usize];
        let count = file.read(&mut buffer).await?;
        if count == 0 {
            return Err(io::Error::new(
                io::ErrorKind::UnexpectedEof,
                "HTTPS request body changed during transfer",
            ));
        }
        buffer.truncate(count);
        Ok(Some((
            Bytes::from(buffer),
            (file, remaining - count as u64),
        )))
    })
}

async fn wait_for_cancellation(scope: &WeakCancellationScope) {
    while !cancelled(scope) {
        sleep(Duration::from_millis(20)).await;
    }
}

fn cancelled(scope: &WeakCancellationScope) -> bool {
    !scope.is_alive() || scope.is_cancelled()
}

fn valid_deadline(deadline: u64, timeout: Duration) -> bool {
    if deadline == 0 {
        return true;
    }
    let Ok(now) = SystemTime::now().duration_since(UNIX_EPOCH) else {
        return false;
    };
    deadline > now.as_secs().saturating_add(timeout.as_secs() + DEADLINE_EXTRA_SECONDS)
}

fn valid_url(value: &str) -> bool {
    if value.bytes().any(|byte| byte.is_ascii_whitespace()) {
        return false;
    }
    Url::parse(value).is_ok_and(|url| {
        url.scheme() == "https" && url.username().is_empty() && url.password().is_none()
    })
}

fn allowed_method(method: &str) -> bool {
    matches!(
        method,
        "GET" | "HEAD" | "PUT" | "POST" | "PATCH" | "DELETE" | "OPTIONS"
    )
}

fn valid_response_headers(headers: &HeaderMap) -> bool {
    let total = headers.iter().fold(0_usize, |total, (name, value)| {
        total
            .saturating_add(name.as_str().len())
            .saturating_add(value.as_bytes().len())
            .saturating_add(4)
    });
    total <= MAX_HEADER_BYTES
}

fn normalized_response_headers(headers: &HeaderMap) -> std::collections::BTreeMap<String, String> {
    let mut normalized = std::collections::BTreeMap::new();
    for name in headers.keys() {
        let values = headers
            .get_all(name)
            .iter()
            .filter_map(|value| std::str::from_utf8(value.as_bytes()).ok())
            .map(|value| value.trim_matches([' ', '\t']))
            .filter(|value| {
                value
                    .bytes()
                    .all(|byte| (byte >= 32 || byte == b'\t') && byte != 127)
            })
            .collect::<Vec<_>>();
        if !values.is_empty() {
            normalized.insert(name.as_str().to_ascii_lowercase(), values.join(", "));
        }
    }
    normalized
}

fn absolute_path(path: &str) -> bool {
    !path.is_empty() && !path.contains('\0') && Path::new(path).is_absolute()
}

fn resolve_absolute_path(cwd: &Path, raw: &str) -> Result<PathBuf, String> {
    if !absolute_path(raw) {
        return Err("HTTPS paths must be absolute".to_owned());
    }
    crate::filesystem_runtime::resolve_path(cwd, raw).map_err(|error| error.to_string())
}

fn resolve_optional_path(cwd: &Path, raw: &str) -> Result<Option<PathBuf>, String> {
    if raw.is_empty() {
        return Ok(None);
    }
    resolve_absolute_path(cwd, raw).map(Some)
}

fn same_path(path: &Path, other: Option<&Path>) -> bool {
    other.is_some_and(|other| path == other)
}

fn same_path_optional(left: Option<&Path>, right: Option<&Path>) -> bool {
    match (left, right) {
        (Some(left), Some(right)) => left == right,
        _ => false,
    }
}

#[cfg(unix)]
fn open_regular_file(path: &Path, writable: bool) -> io::Result<File> {
    use std::os::unix::fs::OpenOptionsExt;

    let file = OpenOptions::new()
        .read(!writable)
        .write(writable)
        .custom_flags(libc::O_CLOEXEC | libc::O_NOFOLLOW | libc::O_NONBLOCK)
        .open(path)?;
    if !file.metadata()?.file_type().is_file() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "HTTPS transfer path is not a regular file",
        ));
    }
    Ok(file)
}

#[cfg(not(unix))]
fn open_regular_file(path: &Path, writable: bool) -> io::Result<File> {
    let file = OpenOptions::new()
        .read(!writable)
        .write(writable)
        .open(path)?;
    if !file.metadata()?.file_type().is_file() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "HTTPS transfer path is not a regular file",
        ));
    }
    Ok(file)
}

#[cfg(unix)]
fn restrict_private_and_truncate(file: &File) -> io::Result<()> {
    use std::os::unix::fs::PermissionsExt;

    file.set_permissions(fs::Permissions::from_mode(0o600))?;
    file.set_len(0)
}

#[cfg(not(unix))]
fn restrict_private_and_truncate(file: &File) -> io::Result<()> {
    file.set_len(0)
}

#[cfg(unix)]
fn aliases(left: Option<&File>, right: Option<&File>) -> bool {
    use std::os::unix::fs::MetadataExt;

    match (
        left.and_then(|file| file.metadata().ok()),
        right.and_then(|file| file.metadata().ok()),
    ) {
        (Some(left), Some(right)) => left.dev() == right.dev() && left.ino() == right.ino(),
        _ => false,
    }
}

#[cfg(not(unix))]
fn aliases(_left: Option<&File>, _right: Option<&File>) -> bool {
    false
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::process::{Child, Command, Stdio};

    #[test]
    fn transfer_rejects_non_https_and_credential_urls_in_isolated_process() {
        crate::isolate_test!(
            transfer_rejects_non_https_and_credential_urls_in_isolated_process,
            run_url_contract_assertions
        );
    }

    fn run_url_contract_assertions() {
        assert!(valid_url("https://example.invalid/path"));
        assert!(!valid_url("http://example.invalid/path"));
        assert!(!valid_url("https://user:password@example.invalid/path"));
        assert!(!valid_url("https://example.invalid/white space"));
        assert!(valid_deadline(0, REQUEST_TIMEOUT));
    }

    #[tokio::test]
    async fn transfer_uses_verified_tls_and_writes_the_response_contract() {
        crate::isolate_async_test!(
            transfer_uses_verified_tls_and_writes_the_response_contract,
            run_local_tls_transfer
        );
    }

    async fn run_local_tls_transfer() {
        let scratch = PathBuf::from(std::env::var_os("TMPDIR").expect("isolated TMPDIR"));
        let fixture = scratch.join("https-transfer");
        fs::create_dir(&fixture).expect("create isolated TLS fixture");
        let certificate = fixture.join("server.crt");
        let key = fixture.join("server.key");
        let generated = Command::new("openssl")
            .args(["req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout"])
            .arg(&key)
            .arg("-out")
            .arg(&certificate)
            .args([
                "-days",
                "1",
                "-subj",
                "/CN=127.0.0.1",
                "-addext",
                "subjectAltName=IP:127.0.0.1",
                "-addext",
                "extendedKeyUsage=serverAuth",
            ])
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .status()
            .expect("run OpenSSL certificate generator");
        assert!(generated.success(), "OpenSSL certificate generation failed");
        fs::write(
            fixture.join("tls"),
            b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 17\r\nConnection: close\r\n\r\nvj-libuv-tls-body",
        )
        .expect("write local HTTPS response");

        let listener = std::net::TcpListener::bind("127.0.0.1:0").expect("reserve local port");
        let port = listener.local_addr().expect("local port address").port();
        drop(listener);
        let mut server = Command::new("openssl")
            .args(["s_server", "-quiet", "-tls1_2", "-accept"])
            .arg(port.to_string())
            .arg("-cert")
            .arg(&certificate)
            .arg("-key")
            .arg(&key)
            .arg("-HTTP")
            .current_dir(&fixture)
            .stdin(Stdio::null())
            .stdout(Stdio::null())
            .stderr(Stdio::piped())
            .spawn()
            .expect("start isolated OpenSSL HTTPS server");
        sleep(Duration::from_millis(250)).await;
        if server
            .try_wait()
            .expect("check local HTTPS server")
            .is_some()
        {
            let output = server
                .wait_with_output()
                .expect("read local HTTPS server startup error");
            panic!(
                "local HTTPS server exited before the request: {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        let _server = ChildGuard(server);

        let response_body = fixture.join("response-body");
        let response_metadata = fixture.join("response-metadata");
        fs::write(&response_body, b"old response").expect("precreate response file");
        fs::write(&response_metadata, b"old metadata").expect("precreate metadata file");
        let options = serde_json::json!({
            "method": "GET",
            "url": format!("https://127.0.0.1:{port}/tls"),
            "headers": [],
            "requestBodyPath": "",
            "responseBodyPath": response_body,
            "maxBodyBytes": 4_294_967_296_u64,
            "deadlineUnixSeconds": 0,
        });
        let options = serde_json::to_vec(&options).expect("encode HTTPS request options");
        let default_client = build_client(None).expect("build default TLS-verifying client");
        let scope = crate::execution::CancellationScope::isolated_test_root();
        assert!(
            run_transfer_inner(
                &fixture,
                &scope.downgrade(),
                response_metadata.to_str().expect("metadata path UTF-8"),
                &options,
                &default_client,
            )
            .await
            .is_err(),
            "an untrusted self-signed server certificate must be rejected"
        );
        let client = build_client(Some(certificate)).expect("trust isolated self-signed root");
        let result = run_transfer_inner(
            &fixture,
            &scope.downgrade(),
            response_metadata.to_str().expect("metadata path UTF-8"),
            &options,
            &client,
        )
        .await
        .expect("run local HTTPS transfer");
        assert!(result, "verified local HTTPS transfer should succeed");
        assert_eq!(
            fs::read(response_body).expect("read response file"),
            b"vj-libuv-tls-body"
        );
        let metadata: serde_json::Value =
            serde_json::from_slice(&fs::read(response_metadata).expect("read response metadata"))
                .expect("parse response metadata JSON");
        assert_eq!(metadata["status"], "200");
        assert_eq!(metadata["headers"]["content-type"], "text/plain");
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            assert_eq!(
                fs::metadata(fixture.join("response-body"))
                    .expect("stat response file")
                    .permissions()
                    .mode()
                    & 0o777,
                0o600
            );
            assert_eq!(
                fs::metadata(fixture.join("response-metadata"))
                    .expect("stat metadata file")
                    .permissions()
                    .mode()
                    & 0o777,
                0o600
            );
        }
    }

    struct ChildGuard(Child);

    impl Drop for ChildGuard {
        fn drop(&mut self) {
            if self.0.try_wait().ok().flatten().is_none() {
                let _ = self.0.kill();
                let _ = self.0.wait();
            }
        }
    }
}
