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
                "vj-http-request-body-limit-head-{}-{id}",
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
            r#"{"manifestVersion":1,"name":"http-request-body-limit-head","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
        )
        .unwrap();
        fs::write(root.join("main.vj"), source).unwrap();
        Self(root)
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

fn receive_oversized_response(port: u16, method: &str) -> String {
    let mut stream = TcpStream::connect(("127.0.0.1", port)).unwrap();
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    write!(
        stream,
        "{method} /oversized HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\nConnection: close\r\n\r\nabc"
    )
    .unwrap();
    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    String::from_utf8(response).unwrap()
}

#[test]
fn oversized_head_has_get_representation_length_without_a_wire_body() {
    crate::isolate_test!(
        oversized_head_has_get_representation_length_without_a_wire_body,
        __isolated_body_oversized_head_has_get_representation_length_without_a_wire_body
    );
}

#[allow(dead_code)]
fn __isolated_body_oversized_head_has_get_representation_length_without_a_wire_body() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);

    let package = TemporaryPackage::new(
        r#"
import { Request, Response, ServerConfig } from "std.http"
import { PathParameter, Route } from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func handler(_request: Request, _parameters: [PathParameter]) -> Response {
    return Response { status: 200, headers: [], body: "handler invoked", filePath: "", removeFileAfterOpen: false }
}

async func main() {
    let routes: [Route] = [
        Route { method: "HEAD", pattern: "/oversized", handler: handler },
        Route { method: "GET", pattern: "/oversized", handler: handler },
    ]
    await httpRouter.serve(
        ServerConfig { host: "127.0.0.1", port: PORT, maxRequestBodyBytes: 1 },
        routes,
    )
}
"#
        .replace("PORT", &port.to_string())
        .as_str(),
    );
    let entry = package.0.join("main.vj");
    let mut server = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&entry)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(Stdio::null())
            .stderr(Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    loop {
        if let Some(status) = server.0.as_mut().unwrap().try_wait().unwrap() {
            let output = server.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ server exited before accepting requests ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => {
                drop(stream);
                break;
            }
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ HTTP listener did not become ready: {error}"),
        }
    }

    let head = receive_oversized_response(port, "HEAD");
    let get = receive_oversized_response(port, "GET");
    let (get_headers, get_body) = get
        .split_once("\r\n\r\n")
        .expect("GET response must contain a header terminator");
    assert!(
        get_headers.starts_with("HTTP/1.1 413 Payload Too Large\r\n"),
        "{get}"
    );
    assert_eq!(get_body, "request body too large", "{get}");

    let (head_headers, head_body) = head
        .split_once("\r\n\r\n")
        .expect("HEAD response must contain a header terminator");
    assert!(
        head_headers.starts_with("HTTP/1.1 413 Payload Too Large\r\n"),
        "{head}"
    );
    assert!(
        head_headers
            .to_ascii_lowercase()
            .contains(&format!("\r\ncontent-length: {}\r\n", get_body.len())),
        "HEAD must report the GET representation length: {head}"
    );
    assert!(head_body.is_empty(), "HEAD sent a response body: {head}");

    let mut child = server.0.take().unwrap();
    child.kill().unwrap();
    child.wait().unwrap();
}
