#![cfg(unix)]

use std::fs;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicU64, Ordering};
use std::thread;
use std::time::{Duration, Instant};

#[path = "../src/isolated_test_process.rs"]
mod isolated_test_process;

static NEXT_MODULE_ID: AtomicU64 = AtomicU64::new(0);

struct ModuleRoot(PathBuf);

impl ModuleRoot {
    fn new() -> Self {
        let id = NEXT_MODULE_ID.fetch_add(1, Ordering::Relaxed);
        let path = std::env::temp_dir().join(format!(
            "vj-http-cli-graceful-shutdown-{}-{id}",
            std::process::id()
        ));
        fs::create_dir_all(path.join("tmp")).unwrap();
        Self(path)
    }

    fn package_entry(&self, source: &str) -> PathBuf {
        fs::write(
            self.0.join("vj.json"),
            r#"{"manifestVersion":1,"name":"shutdown-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
        )
        .unwrap();
        let entry = self.0.join("main.vj");
        fs::write(&entry, source).unwrap();
        entry
    }
}

impl Drop for ModuleRoot {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

struct ChildGuard(Option<Child>);

impl Drop for ChildGuard {
    fn drop(&mut self) {
        if let Some(mut child) = self.0.take() {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

fn wait_for_marker(path: &Path, child: &mut Child, timeout: Duration) {
    let deadline = Instant::now() + timeout;
    loop {
        if path.is_file() {
            return;
        }
        if let Some(status) = child.try_wait().unwrap() {
            let _ = child.wait();
            let mut stderr = String::new();
            child
                .stderr
                .take()
                .unwrap()
                .read_to_string(&mut stderr)
                .unwrap();
            panic!(
                "vj run exited before the handler marker ({status}): {}",
                stderr
            );
        }
        assert!(Instant::now() < deadline, "request handler did not start");
        thread::sleep(Duration::from_millis(10));
    }
}

#[test]
fn vj_run_sigterm_drains_an_active_http_request() {
    crate::isolate_test!(
        vj_run_sigterm_drains_an_active_http_request,
        __isolated_body_vj_run_sigterm_drains_an_active_http_request
    );
}

#[allow(dead_code)]
fn __isolated_body_vj_run_sigterm_drains_an_active_http_request() {
    let module = ModuleRoot::new();
    let marker = module.0.join("handler-started");
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);

    let entry = module.package_entry(&format!(
        r#"
import bytes from "std.bytes"
import clock from "std.clock"
import fs from "std.fs"
import {{ Header, Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func handle(_request: Request, _parameters: [PathParameter]) -> Response {{
    fs.writeBytesNew("{}", bytes.fromString("started"))
    await clock.sleep(1200)
    return Response {{ status: 200, headers: [Header {{ name: "content-type", value: "text/plain" }}], body: "drained", filePath: "", removeFileAfterOpen: false }}
}}

async func main() {{
    let routes: [Route] = [Route {{ method: "GET", pattern: "/drain", handler: handle }}]
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }}, routes)
}}
"#,
        marker.display()
    ));

    let mut command = Command::new(env!("CARGO_BIN_EXE_vj"));
    command
        .args(["run"])
        .arg(entry)
        .env_clear()
        .env("PATH", std::env::var_os("PATH").unwrap_or_default())
        .env("HOME", &module.0)
        .env("TMPDIR", module.0.join("tmp"))
        .env("VJ_CACHE_DIR", module.0.join("cache"))
        .stdout(Stdio::null())
        .stderr(Stdio::piped());
    let mut child = ChildGuard(Some(command.spawn().unwrap()));

    let deadline = Instant::now() + Duration::from_secs(10);
    let mut stream = loop {
        let process = child.0.as_mut().unwrap();
        if let Some(status) = process.try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "vj run exited before binding the listener ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break stream,
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("vj run listener did not become ready: {error}"),
        }
    };
    stream
        .set_read_timeout(Some(Duration::from_secs(6)))
        .unwrap();
    stream
        .write_all(b"GET /drain HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n")
        .unwrap();
    wait_for_marker(&marker, child.0.as_mut().unwrap(), Duration::from_secs(5));

    let pid = child.0.as_ref().unwrap().id().to_string();
    let signal = Command::new("/bin/kill")
        .args(["-TERM", &pid])
        .status()
        .unwrap();
    assert!(signal.success(), "failed to deliver SIGTERM to vj run");

    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    let response = String::from_utf8(response).unwrap();
    assert!(response.starts_with("HTTP/1.1 200 OK\r\n"), "{response:?}");
    assert!(response.ends_with("drained"), "{response:?}");

    let process = child.0.as_mut().unwrap();
    let exit_deadline = Instant::now() + Duration::from_secs(5);
    let status = loop {
        if let Some(status) = process.try_wait().unwrap() {
            break status;
        }
        assert!(
            Instant::now() < exit_deadline,
            "vj run did not exit after drain"
        );
        thread::sleep(Duration::from_millis(10));
    };
    assert!(status.success(), "vj run exited with {status}");
}
