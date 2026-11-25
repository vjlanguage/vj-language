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
                "vj-http-head-file-response-{}-{id}",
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
            r#"{"manifestVersion":1,"name":"http-head-file-response","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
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

fn receive_response(mut stream: TcpStream, method: &str) -> String {
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    let request =
        format!("{method} /download HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
    stream.write_all(request.as_bytes()).unwrap();
    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    String::from_utf8(response).unwrap()
}

#[test]
fn head_does_not_consume_a_file_response_before_get() {
    crate::isolate_test!(
        head_does_not_consume_a_file_response_before_get,
        __isolated_body_head_does_not_consume_a_file_response_before_get
    );
}

#[allow(dead_code)]
fn __isolated_body_head_does_not_consume_a_file_response_before_get() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);

    let package = TemporaryPackage::new("");
    let file_path = package.0.join("download.bin");
    let payload = b"file-response-payload";
    fs::write(&file_path, payload).unwrap();

    let source = r#"
import { Header, Request, Response, ServerConfig } from "std.http"
import { PathParameter, Route } from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func fileHandler(_request: Request, _parameters: [PathParameter]) -> Response {
    return Response {
        status: 200,
        headers: [Header { name: "content-type", value: "application/octet-stream" }],
        body: "",
        filePath: "FILE_PATH",
        removeFileAfterOpen: true,
    }
}

async func main() {
    let routes: [Route] = [
        Route { method: "HEAD", pattern: "/download", handler: fileHandler },
        Route { method: "GET", pattern: "/download", handler: fileHandler },
    ]
    await httpRouter.serve(
        ServerConfig { host: "127.0.0.1", port: PORT, maxRequestBodyBytes: 4096 },
        routes,
    )
}
"#;
    let source = source
        .replace(
            "FILE_PATH",
            &file_path
                .to_string_lossy()
                .replace('\\', "\\\\")
                .replace('"', "\\\""),
        )
        .replace("PORT", &port.to_string());
    fs::write(package.entry(), source).unwrap();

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
    let head_stream = loop {
        if let Some(status) = server.0.as_mut().unwrap().try_wait().unwrap() {
            let output = server.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ file-response server exited before accepting HEAD ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break stream,
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ file-response listener did not become ready: {error}"),
        }
    };
    let head_response = receive_response(head_stream, "HEAD");
    assert!(
        head_response.starts_with("HTTP/1.1 200 OK\r\n"),
        "{head_response}"
    );
    assert!(
        head_response
            .to_ascii_lowercase()
            .contains(&format!("\r\ncontent-length: {}\r\n", payload.len())),
        "{head_response}"
    );
    assert!(head_response.ends_with("\r\n\r\n"), "{head_response}");
    assert!(file_path.exists(), "HEAD removed the one-shot file");

    let get_stream = TcpStream::connect(("127.0.0.1", port)).unwrap();
    let get_response = receive_response(get_stream, "GET");
    assert!(
        get_response.starts_with("HTTP/1.1 200 OK\r\n"),
        "{get_response}"
    );
    assert!(
        get_response
            .to_ascii_lowercase()
            .contains(&format!("\r\ncontent-length: {}\r\n", payload.len()))
    );
    assert_eq!(
        get_response
            .split_once("\r\n\r\n")
            .expect("HTTP response must contain a header terminator")
            .1
            .as_bytes(),
        payload
    );
    assert!(!file_path.exists(), "GET did not honor removeFileAfterOpen");

    let mut child = server.0.take().unwrap();
    child.kill().unwrap();
    child.wait().unwrap();
}
