//! Line-oriented debug transport for the Rust interpreter.

use std::collections::{HashMap, HashSet};
use std::io::{self, BufRead, BufReader, Write};
use std::net::{Ipv4Addr, Shutdown, TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::mpsc;

use serde_json::{Value, json};

use crate::cfg_ir::{TypedCfgFunction, TypedCfgProgram};
use crate::checked_program::CheckedProgram;
use crate::debug_condition::Condition;
use crate::execution::{RuntimeValue, display_value};
use crate::module_graph::ModuleId;
use crate::semantic::{DeclarationId, LocalBindingId};
use crate::syntax::Span;

#[derive(Clone, Copy, PartialEq, Eq)]
pub(crate) struct Location {
    module: ModuleId,
    line: usize,
    column: usize,
}

pub(crate) struct DebugFrame {
    pub location: Location,
    pub name: String,
    pub locals: Vec<(String, RuntimeValue)>,
}

enum Resume {
    Continue,
    StepIn,
    Next(usize),
    StepOut(usize),
}

struct Source {
    path: PathBuf,
    text: Arc<str>,
    line_starts: Vec<usize>,
}

pub(crate) struct DebugTransport {
    requests: mpsc::Receiver<Value>,
    socket: Option<TcpStream>,
}

impl DebugTransport {
    pub(crate) fn open(listen: Option<u16>) -> io::Result<Self> {
        let socket = if let Some(port) = listen {
            let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, port))?;
            eprintln!("VJ debug listening on {}", listener.local_addr()?);
            Some(listener.accept()?.0)
        } else {
            None
        };
        let input: Box<dyn BufRead + Send> = match &socket {
            Some(socket) => Box::new(BufReader::new(socket.try_clone()?)),
            None => Box::new(BufReader::new(io::stdin())),
        };
        let (sender, requests) = mpsc::sync_channel(32);
        std::thread::Builder::new()
            .name("vj-debug-input".into())
            .spawn(move || {
                for line in input.lines().map_while(Result::ok) {
                    if let Ok(request) = serde_json::from_str::<Value>(&line)
                        && sender.send(request).is_err()
                    {
                        break;
                    }
                }
            })?;
        Ok(Self { requests, socket })
    }

    fn send(&mut self, value: &Value) -> io::Result<()> {
        match &mut self.socket {
            Some(socket) => writeln!(socket, "{value}"),
            None => send(value),
        }
    }
}

impl Drop for DebugTransport {
    fn drop(&mut self) {
        if let Some(socket) = &self.socket {
            let _ = socket.shutdown(Shutdown::Both);
        }
    }
}

pub(crate) struct Debugger {
    transport: Option<DebugTransport>,
    terminate: bool,
    entry: DeclarationId,
    entry_span: Span,
    sources: HashMap<ModuleId, Source>,
    names: HashMap<LocalBindingId, String>,
    lines: HashMap<ModuleId, HashSet<usize>>,
    breakpoints: HashMap<ModuleId, HashMap<usize, Option<Condition>>>,
    resume: Resume,
    last: Option<(ModuleId, usize, usize)>,
}

impl Debugger {
    pub(crate) fn new(
        checked: &CheckedProgram<'_>,
        cfg: &TypedCfgProgram,
        entry: DeclarationId,
        transport: DebugTransport,
    ) -> Self {
        let mut sources = HashMap::new();
        let mut names = HashMap::new();
        for module in checked.graph().modules() {
            let path = module
                .path
                .canonicalize()
                .unwrap_or_else(|_| module.path.clone());
            for (span, binding) in &checked.module_analysis().value_names[module.id.index()].locals
            {
                if let Some(name) = module.syntax.source.get(span.start..span.end) {
                    names.insert(*binding, name.to_owned());
                }
            }
            let text = Arc::clone(&module.syntax.source);
            let line_starts = std::iter::once(0)
                .chain(
                    text.bytes()
                        .enumerate()
                        .filter_map(|(index, byte)| (byte == b'\n').then_some(index + 1)),
                )
                .collect();
            sources.insert(
                module.id,
                Source {
                    path,
                    text,
                    line_starts,
                },
            );
        }
        let mut session = Self {
            transport: Some(transport),
            terminate: false,
            entry,
            entry_span: checked.graph().modules()[entry.module.index()].syntax.items
                [entry.item_index]
                .span,
            sources,
            names,
            lines: HashMap::new(),
            breakpoints: HashMap::new(),
            resume: Resume::Continue,
            last: None,
        };
        for module in cfg.modules.iter() {
            for function in module.functions.iter().chain(&module.closures) {
                for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
                    if let Some(location) =
                        session.location(function.module, instruction.source.start)
                    {
                        session
                            .lines
                            .entry(function.module)
                            .or_default()
                            .insert(location.line);
                    }
                }
            }
        }
        session
    }

    pub(crate) fn location(&self, module: ModuleId, offset: usize) -> Option<Location> {
        let source = self.sources.get(&module)?;
        let line = source.line_starts.partition_point(|start| *start <= offset);
        let prefix = source.text.get(source.line_starts[line - 1]..offset)?;
        Some(Location {
            module,
            line,
            column: 1 + prefix.encode_utf16().count(),
        })
    }

    pub(crate) fn empty_entry_span(&self, function: &TypedCfgFunction) -> Option<Span> {
        (self.last.is_none() && function.declaration == Some(self.entry)).then_some(self.entry_span)
    }

    pub(crate) fn name(&self, binding: LocalBindingId) -> Option<&str> {
        self.names.get(&binding).map(String::as_str)
    }

    pub(crate) fn stop_reason(
        &mut self,
        function: &TypedCfgFunction,
        location: Location,
        depth: usize,
    ) -> Option<&'static str> {
        if self.transport.is_none() {
            return None;
        }
        if self.last.is_none() {
            if function.declaration != Some(self.entry) {
                return None;
            }
            self.last = Some((location.module, location.line, depth));
            return Some("entry");
        }
        loop {
            let transport = self.transport.as_mut().unwrap();
            let request = match transport.requests.try_recv() {
                Ok(request) => request,
                Err(mpsc::TryRecvError::Empty) => break,
                Err(mpsc::TryRecvError::Disconnected) if transport.socket.is_some() => {
                    self.transport = None;
                    return None;
                }
                Err(mpsc::TryRecvError::Disconnected) => return Some("closed"),
            };
            let command = request["command"].as_str().unwrap_or("");
            let attached = transport.socket.is_some();
            let result = match command {
                "initialize" => Ok(initialize()),
                "pause" | "terminate" | "disconnect" | "setExceptionBreakpoints" => Ok(json!({})),
                "setBreakpoints" => Ok(self.set_breakpoints(&request["arguments"])),
                _ => Err("Request requires a stopped Rust debugger"),
            };
            if self.respond(&request, result).is_err() {
                if attached {
                    self.transport = None;
                    return None;
                }
                return Some("closed");
            }
            match command {
                "pause" => {
                    self.last = Some((location.module, location.line, depth));
                    return Some("pause");
                }
                "disconnect" if attached => {
                    self.transport = None;
                    return None;
                }
                "disconnect" | "terminate" => {
                    self.terminate = true;
                    return Some("closed");
                }
                _ => {}
            }
        }
        if self.last.replace((location.module, location.line, depth))
            == Some((location.module, location.line, depth))
        {
            return None;
        }
        if self
            .breakpoints
            .get(&location.module)
            .is_some_and(|lines| lines.contains_key(&location.line))
        {
            return Some("breakpoint");
        }
        self.step_reason(depth)
    }

    fn step_reason(&self, depth: usize) -> Option<&'static str> {
        match self.resume {
            Resume::Continue => None,
            Resume::StepIn => Some("step"),
            Resume::Next(previous) if depth <= previous => Some("step"),
            Resume::StepOut(previous) if depth < previous => Some("step"),
            _ => None,
        }
    }

    pub(crate) fn interact(&mut self, mut reason: &str, frames: &[DebugFrame]) -> io::Result<bool> {
        if self.terminate || reason == "closed" {
            return Ok(false);
        }
        let attached = self.transport.as_ref().unwrap().socket.is_some();
        if reason == "breakpoint" {
            let frame = &frames[0];
            if let Some(condition) = self
                .breakpoints
                .get(&frame.location.module)
                .and_then(|lines| lines.get(&frame.location.line))
                .and_then(Option::as_ref)
            {
                let matches = match condition.matches(&frame.locals) {
                    Ok(matches) => matches,
                    Err(error) => {
                        let sent = self.transport.as_mut().unwrap().send(&json!({
                            "type":"event", "event":"output", "body":{"category":"stderr",
                                "output":format!("Breakpoint condition error: {error}\n")}
                        }));
                        if self.detach_if_broken(attached, sent)? {
                            return Ok(true);
                        }
                        false
                    }
                };
                if !matches {
                    let Some(step) = self.step_reason(frames.len()) else {
                        return Ok(true);
                    };
                    reason = step;
                }
            }
        }
        if reason != "entry" {
            let sent = self
                .transport
                .as_mut()
                .unwrap()
                .send(&json!({"type":"event", "event":"stopped",
                "body":{"reason":reason, "line":frames[0].location.line, "threadId":1}}));
            if self.detach_if_broken(attached, sent)? {
                return Ok(true);
            }
        }
        loop {
            let Ok(request) = self.transport.as_ref().unwrap().requests.recv() else {
                if attached {
                    self.transport = None;
                }
                return Ok(attached);
            };
            let command = request["command"].as_str().unwrap_or("");
            let args = &request["arguments"];
            let mut resume = false;
            let result = match command {
                "initialize" => Ok(initialize()),
                "pause" => Ok(json!({})),
                "setBreakpoints" => Ok(self.set_breakpoints(args)),
                "setExceptionBreakpoints" => Ok(json!({})),
                "stackTrace" => Ok(
                    json!({"stackFrames": frames.iter().enumerate().map(|(index, frame)| {
                    let path = &self.sources[&frame.location.module].path;
                    json!({"id":index+1,"name":frame.name,
                        "source":{"name":path.file_name().and_then(|name| name.to_str()),"path":path},
                        "line":frame.location.line,"column":frame.location.column})
                }).collect::<Vec<_>>(),"totalFrames":frames.len()}),
                ),
                "scopes" => Ok(json!({"scopes": [{"name":"Locals", "expensive":false,
                    "variablesReference": args["frameId"]}]})),
                "variables" => {
                    let frame = frame_at(frames, &args["variablesReference"]);
                    Ok(
                        json!({"variables":frame.into_iter().flat_map(|frame| &frame.locals)
                        .map(|(name,value)|json!({"name":name,"value":display_value(value),"variablesReference":0}))
                        .collect::<Vec<_>>()}),
                    )
                }
                "evaluate" => {
                    let frame = frame_at(frames, &args["frameId"]).or_else(|| frames.first());
                    let name = args["expression"].as_str().unwrap_or("").trim();
                    frame
                        .and_then(|frame| frame.locals.iter().find(|(local, _)| local == name))
                        .map(|(_, value)| json!({"result":display_value(value),"variablesReference":0}))
                        .ok_or("Only visible local variables can be evaluated")
                }
                "continue" | "next" | "stepIn" | "stepOut" => {
                    let depth = frames.len();
                    self.resume = match command {
                        "next" => Resume::Next(depth),
                        "stepIn" => Resume::StepIn,
                        "stepOut" => Resume::StepOut(depth),
                        _ => Resume::Continue,
                    };
                    resume = true;
                    Ok(json!({"allThreadsContinued":true}))
                }
                "terminate" | "disconnect" => {
                    let sent = self.respond(&request, Ok(json!({})));
                    if attached && command == "disconnect" {
                        self.transport = None;
                        return Ok(true);
                    }
                    sent?;
                    return Ok(false);
                }
                _ => Err("Request is unavailable in the Rust debugger"),
            };
            let sent = self.respond(&request, result);
            if self.detach_if_broken(attached, sent)? {
                return Ok(true);
            }
            if resume {
                return Ok(true);
            }
        }
    }

    fn detach_if_broken(&mut self, attached: bool, sent: io::Result<()>) -> io::Result<bool> {
        if attached && sent.is_err() {
            self.transport = None;
            return Ok(true);
        }
        sent.map(|()| false)
    }

    fn respond(&mut self, request: &Value, result: Result<Value, &str>) -> io::Result<()> {
        let mut response = json!({"type":"response", "request_seq":request["seq"],
            "command":request["command"], "success":result.is_ok()});
        match result {
            Ok(body) => response["body"] = body,
            Err(error) => response["message"] = json!(error),
        }
        self.transport.as_mut().unwrap().send(&response)
    }

    fn set_breakpoints(&mut self, args: &Value) -> Value {
        let path = Path::new(args["source"]["path"].as_str().unwrap_or(""));
        let canonical = path.canonicalize().unwrap_or_else(|_| path.to_path_buf());
        let module = self
            .sources
            .iter()
            .find(|(_, source)| source.path == canonical)
            .map(|(id, _)| *id);
        if let Some(id) = module {
            self.breakpoints.remove(&id);
        }
        let breakpoints = args["breakpoints"]
            .as_array()
            .into_iter()
            .flatten()
            .map(|breakpoint| {
                let line = breakpoint["line"].as_u64().unwrap_or(0) as usize;
                let supported = ["hitCondition", "logMessage"]
                    .into_iter()
                    .all(|key| breakpoint[key].as_str().is_none_or(str::is_empty));
                let condition = breakpoint["condition"]
                    .as_str()
                    .filter(|text| !text.trim().is_empty())
                    .map(Condition::parse)
                    .transpose();
                if let Err(error) = &condition {
                    return json!({"line":line,"verified":false,"message":error});
                }
                let verified = supported
                    && module
                        .and_then(|id| self.lines.get(&id))
                        .is_some_and(|lines| lines.contains(&line));
                if verified && let Some(id) = module {
                    self.breakpoints
                        .entry(id)
                        .or_default()
                        .insert(line, condition.unwrap());
                }
                json!({"line":line,"verified":verified})
            })
            .collect::<Vec<_>>();
        json!({"breakpoints":breakpoints})
    }
}

fn frame_at<'a>(frames: &'a [DebugFrame], id: &Value) -> Option<&'a DebugFrame> {
    frames.get(usize::try_from(id.as_u64()?).ok()?.checked_sub(1)?)
}

fn initialize() -> Value {
    json!({"supportsConfigurationDoneRequest":true,"supportsConditionalBreakpoints":true,"runtime":"rust"})
}

fn send(message: &Value) -> io::Result<()> {
    let mut output = io::stdout().lock();
    writeln!(output, "{message}")?;
    output.flush()
}

pub(crate) fn program_output(text: &str, stream: usize) -> io::Result<()> {
    send(
        &json!({"type":"event", "event":"output", "body":{"output":text,
        "category":if stream == 0 {"stdout"} else {"stderr"}}}),
    )
}
