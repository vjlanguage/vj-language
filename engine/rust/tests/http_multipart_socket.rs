use std::fs;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicU64, Ordering};
use std::thread;
use std::time::{Duration, Instant};

#[path = "../src/isolated_test_process.rs"]
mod isolated_test_process;

static NEXT_PACKAGE_ID: AtomicU64 = AtomicU64::new(0);

struct TemporaryPackage(std::path::PathBuf);

impl TemporaryPackage {
    fn new(source: &str) -> Self {
        let root = loop {
            let id = NEXT_PACKAGE_ID.fetch_add(1, Ordering::Relaxed);
            let root = std::env::temp_dir().join(format!(
                "vj-http-multipart-socket-{}-{id}",
                std::process::id()
            ));
            match fs::create_dir(&root) {
                Ok(()) => break root,
                Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => continue,
                Err(error) => panic!("failed to create isolated VJ package: {error}"),
            }
        };
        fs::write(
            root.join("vj.json"),
            r#"{"manifestVersion":1,"name":"http-multipart-socket","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
        )
        .unwrap();
        fs::write(root.join("main.vj"), source).unwrap();
        Self(root)
    }

    fn entry(&self) -> std::path::PathBuf {
        self.0.join("main.vj")
    }
}

impl Drop for TemporaryPackage {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

struct KillOnDrop(Option<Child>);

impl Drop for KillOnDrop {
    fn drop(&mut self) {
        if let Some(mut child) = self.0.take() {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

#[test]
fn real_vj_callback_receives_multipart_text_and_binary_contract() {
    crate::isolate_test!(
        real_vj_callback_receives_multipart_text_and_binary_contract,
        __isolated_body_real_vj_callback_receives_multipart_text_and_binary_contract
    );
}

#[allow(dead_code)]
fn __isolated_body_real_vj_callback_receives_multipart_text_and_binary_contract() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);

    let source = r#"
import bytes from "std.bytes"
import { Header, Request, Response, ServerConfig } from "std.http"
import { PathParameter, Route } from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func handle(request: Request, _parameters: [PathParameter]) -> Response {
    if request.multipartError != null || request.body != "" || request.multipartParts.length != 2 {
        return Response {
            status: 400,
            headers: [],
            body: "request-shape",
            filePath: "",
            removeFileAfterOpen: false,
        }
    }
    let textPart = request.multipartParts[0]
    let filePart = request.multipartParts[1]
    let textByte0: int = bytes.at(textPart.bytes, 0) ?? -1
    let textByte1: int = bytes.at(textPart.bytes, 1) ?? -1
    let textByte2: int = bytes.at(textPart.bytes, 2) ?? -1
    let textByte3: int = bytes.at(textPart.bytes, 3) ?? -1
    let fileByte0: int = bytes.at(filePart.bytes, 0) ?? -1
    let fileByte1: int = bytes.at(filePart.bytes, 1) ?? -1
    let valid = bytes.len(request.bodyBytes) == BODY_LENGTH &&
        textPart.fieldName == "caption" && (textPart.text ?? "") == "�" &&
        (textPart.contentType ?? "") == "text/plain; charset=utf-8" &&
        bytes.len(textPart.bytes) == 4 && textByte0 == 239 && textByte1 == 187 &&
        textByte2 == 191 && textByte3 == 255 &&
        filePart.fieldName == "upload" && (filePart.fileName ?? "") == "file.bin" &&
        filePart.text == null && (filePart.contentType ?? "") == "application/octet-stream" &&
        bytes.len(filePart.bytes) == 2 && fileByte0 == 0 && fileByte1 == 255
    mut body = "multipart-mismatch"
    if valid { body = "multipart-ok"; }
    return Response {
        status: 200,
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: body,
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func main() {
    let routes: [Route] = [Route { method: "POST", pattern: "/upload", handler: handle }]
    await httpRouter.serve(
        ServerConfig { host: "127.0.0.1", port: PORT, maxRequestBodyBytes: 4096 },
        routes,
    )
}
"#;

    let mut body = b"--VjBoundary\r\nContent-Disposition: form-data; name=caption\r\nContent-Type: text/plain; charset=utf-8\r\n\r\n".to_vec();
    body.extend_from_slice(b"\xef\xbb\xbf\xff");
    body.extend_from_slice(b"\r\n--VjBoundary\r\nContent-Disposition: form-data; name=upload; filename=\"dir/file.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n");
    body.extend_from_slice(&[0, 0xff]);
    body.extend_from_slice(b"\r\n--VjBoundary--\r\n");
    let source = source
        .replace("BODY_LENGTH", &body.len().to_string())
        .replace("PORT", &port.to_string());
    let package = TemporaryPackage::new(&source);

    let mut server = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(Stdio::null())
            .stderr(Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    let mut stream = loop {
        if let Some(status) = server.0.as_mut().unwrap().try_wait().unwrap() {
            let output = server.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ multipart server exited before accepting the request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break stream,
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ multipart listener did not become ready: {error}"),
        }
    };
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    let mut request = format!(
        "POST /upload HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: multipart/form-data; boundary=VjBoundary\r\nContent-Length: {}\r\n\r\n",
        body.len()
    )
    .into_bytes();
    request.extend_from_slice(&body);
    stream.write_all(&request).unwrap();

    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    let response = String::from_utf8(response).unwrap();
    let mut child = server.0.take().unwrap();
    child.kill().unwrap();
    let output = child.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n") && response.ends_with("multipart-ok"),
        "{response}; server stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn configured_request_limit_accepts_file_larger_than_ten_mib() {
    crate::isolate_test!(
        configured_request_limit_accepts_file_larger_than_ten_mib,
        __isolated_body_configured_request_limit_accepts_file_larger_than_ten_mib
    );
}

#[allow(dead_code)]
fn __isolated_body_configured_request_limit_accepts_file_larger_than_ten_mib() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let source = r#"
import bytes from "std.bytes"
import { Header, Request, Response, ServerConfig } from "std.http"
import { PathParameter, Route } from "std.httpRouter"
import httpRouter from "std.httpRouter"
async func handle(request: Request, _parameters: [PathParameter]) -> Response {
    mut body = "multipart-mismatch"
    if request.multipartError == null && request.multipartParts.length == 1 {
        let payload = request.multipartParts[0].bytes
        if bytes.len(payload) == 10485761 && (bytes.at(payload, 0) ?? -1) == 0 && (bytes.at(payload, 5242880) ?? -1) == 255 && (bytes.at(payload, 10485760) ?? -1) == 122 { body = "multipart-ok"; }
    }
    return Response { status: 200, headers: [], body: body, filePath: "", removeFileAfterOpen: false }
}
async func main() {
    let routes: [Route] = [Route { method: "POST", pattern: "/upload", handler: handle }]
    await httpRouter.serve(ServerConfig { host: "127.0.0.1", port: PORT, maxRequestBodyBytes: 12582912 }, routes)
}
"#.replace("PORT", &port.to_string());
    let package = TemporaryPackage::new(&source);
    let mut server = KillOnDrop(Some(Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("run").arg(package.entry()).env("VJ_CACHE_DIR", package.0.join("cache"))
        .stdout(Stdio::null()).stderr(Stdio::piped()).spawn().unwrap()));
    let deadline = Instant::now() + Duration::from_secs(10);
    let mut stream = loop {
        if let Some(status) = server.0.as_mut().unwrap().try_wait().unwrap() {
            let output = server.0.take().unwrap().wait_with_output().unwrap();
            panic!("VJ multipart server exited ({status}): {}", String::from_utf8_lossy(&output.stderr));
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break stream,
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ multipart listener did not become ready: {error}"),
        }
    };
    stream.set_read_timeout(Some(Duration::from_secs(15))).unwrap();
    let mut body = b"--VjBoundary\r\nContent-Disposition: form-data; name=file; filename=file.bin\r\n\r\n".to_vec();
    body.resize(body.len() + 10 * 1024 * 1024 + 1, b'x');
    let payload_start = body.len() - (10 * 1024 * 1024 + 1);
    body[payload_start] = 0;
    body[payload_start + 5242880] = 255;
    body[payload_start + 10485760] = 122;
    body.extend_from_slice(b"\r\n--VjBoundary--\r\n");
    write!(stream, "POST /upload HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: multipart/form-data; boundary=VjBoundary\r\nContent-Length: {}\r\n\r\n", body.len()).unwrap();
    stream.write_all(&body).unwrap();
    let mut response = String::new();
    stream.read_to_string(&mut response).unwrap();
    assert!(response.starts_with("HTTP/1.1 200 OK\r\n") && response.ends_with("multipart-ok"), "{response}");
}
