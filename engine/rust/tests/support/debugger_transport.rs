use super::{Command, KillOnDrop, TemporaryPackage, Write};

#[test]
fn rust_debugger_attaches_pauses_and_detaches_without_terminating() {
    crate::isolate_test!(
        rust_debugger_attaches_pauses_and_detaches_without_terminating,
        check_rust_debugger_attaches_pauses_and_detaches_without_terminating
    );
}

fn check_rust_debugger_attaches_pauses_and_detaches_without_terminating() {
    use serde_json::{Value, json};
    use std::io::{BufRead, BufReader};
    use std::net::TcpStream;
    use std::process::Stdio;

    let package = TemporaryPackage::new(
        "import io from \"std.io\";\nfunc main() -> int {\n    mut count = 0\n    io.print(\"running\")\n    while count < 1000000 { count = count + 1 }\n    return 0\n}\n",
    );
    let process = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("debug")
        .arg(package.entry())
        .args(["--listen", "0"])
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    let mut child = KillOnDrop(Some(process));
    let process = child.0.as_mut().unwrap();
    let mut address = String::new();
    BufReader::new(process.stderr.take().unwrap())
        .read_line(&mut address)
        .unwrap();
    let endpoint = address
        .trim()
        .strip_prefix("VJ debug listening on ")
        .unwrap();
    assert!(endpoint.starts_with("127.0.0.1:"));
    let mut socket = TcpStream::connect(endpoint).unwrap();
    socket
        .set_read_timeout(Some(std::time::Duration::from_secs(5)))
        .unwrap();
    let mut replies = BufReader::new(socket.try_clone().unwrap());
    let read = |replies: &mut BufReader<TcpStream>| -> Value {
        let mut line = String::new();
        replies.read_line(&mut line).unwrap();
        serde_json::from_str(&line).unwrap_or_else(|_| panic!("missing debug response: {line:?}"))
    };
    let mut request = |replies: &mut BufReader<_>, command: &str, arguments: Value| {
        writeln!(
            socket,
            "{}",
            json!({"type":"request","seq":1,"command":command,"arguments":arguments})
        )
        .unwrap();
        let response = read(replies);
        assert_eq!(response["success"], true, "{response}");
        response["body"].clone()
    };
    request(&mut replies, "initialize", json!({}));
    request(&mut replies, "continue", json!({}));
    let mut line = String::new();
    BufReader::new(process.stdout.take().unwrap())
        .read_line(&mut line)
        .unwrap();
    assert_eq!(line.trim(), "running");
    request(&mut replies, "pause", json!({}));
    assert_eq!(read(&mut replies)["body"]["reason"], "pause");
    let stack = request(&mut replies, "stackTrace", json!({}));
    assert_eq!(stack["stackFrames"][0]["name"], "main");
    let locals = request(&mut replies, "variables", json!({"variablesReference":1}));
    assert_eq!(locals["variables"][0]["name"], "count");
    request(&mut replies, "disconnect", json!({}));
    assert!(process.wait().unwrap().success());
}

#[test]
fn rust_debugger_skips_false_conditional_breakpoints() {
    crate::isolate_test!(
        rust_debugger_skips_false_conditional_breakpoints,
        check_rust_debugger_skips_false_conditional_breakpoints
    );
}

fn check_rust_debugger_skips_false_conditional_breakpoints() {
    use serde_json::{Value, json};
    use std::io::{BufRead, BufReader};
    use std::process::Stdio;

    let package = TemporaryPackage::new(
        "func main() -> int {\n    mut count = 0\n    while count < 4 {\n        count = count + 1\n    }\n    return 0\n}\n",
    );
    let process = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("debug")
        .arg(package.entry())
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()
        .unwrap();
    let mut child = KillOnDrop(Some(process));
    let process = child.0.as_mut().unwrap();
    let mut input = process.stdin.take().unwrap();
    let mut replies = BufReader::new(process.stdout.take().unwrap());
    let read = |replies: &mut BufReader<_>| -> Value {
        let mut line = String::new();
        replies.read_line(&mut line).unwrap();
        serde_json::from_str(&line).unwrap_or_else(|_| panic!("missing debug response: {line:?}"))
    };
    let mut request = |replies: &mut BufReader<_>, command: &str, arguments: Value| {
        writeln!(
            input,
            "{}",
            json!({"type":"request","seq":1,"command":command,"arguments":arguments})
        )
        .unwrap();
        input.flush().unwrap();
        let response = read(replies);
        assert_eq!(response["success"], true, "{response}");
        response["body"].clone()
    };
    let points = request(
        &mut replies,
        "setBreakpoints",
        json!({
            "source":{"path":package.entry()},
            "breakpoints":[{"line":4,"condition":"count == 2"}]
        }),
    );
    assert_eq!(points["breakpoints"][0]["verified"], true);
    request(&mut replies, "continue", json!({}));
    assert_eq!(read(&mut replies)["body"]["reason"], "breakpoint");
    let locals = request(&mut replies, "variables", json!({"variablesReference":1}));
    assert_eq!(locals["variables"][0]["value"], "2");
    request(&mut replies, "continue", json!({}));
    assert!(process.wait().unwrap().success());
}
