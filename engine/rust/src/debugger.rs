//! Line-oriented debug transport for the Rust interpreter.

use std::collections::{HashMap, HashSet};
use std::io::{self, BufRead, Write};
use std::path::{Path, PathBuf};
use std::sync::Arc;

use serde_json::{Value, json};

use crate::cfg_ir::{TypedCfgFunction, TypedCfgProgram};
use crate::checked_program::CheckedProgram;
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
    pub locals: Vec<(String, String)>,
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

pub(crate) struct Debugger {
    entry: DeclarationId,
    entry_span: Span,
    sources: HashMap<ModuleId, Source>,
    names: HashMap<LocalBindingId, String>,
    lines: HashMap<ModuleId, HashSet<usize>>,
    breakpoints: HashMap<ModuleId, HashSet<usize>>,
    resume: Resume,
    last: Option<(ModuleId, usize, usize)>,
}

impl Debugger {
    pub(crate) fn new(
        checked: &CheckedProgram<'_>,
        cfg: &TypedCfgProgram,
        entry: DeclarationId,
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
        if self.last.is_none() {
            if function.declaration != Some(self.entry) {
                return None;
            }
            self.last = Some((location.module, location.line, depth));
            return Some("entry");
        }
        if self.last.replace((location.module, location.line, depth))
            == Some((location.module, location.line, depth))
        {
            return None;
        }
        if self
            .breakpoints
            .get(&location.module)
            .is_some_and(|lines| lines.contains(&location.line))
        {
            return Some("breakpoint");
        }
        match self.resume {
            Resume::Continue => None,
            Resume::StepIn => Some("step"),
            Resume::Next(previous) if depth <= previous => Some("step"),
            Resume::StepOut(previous) if depth < previous => Some("step"),
            _ => None,
        }
    }

    pub(crate) fn interact(&mut self, reason: &str, frames: &[DebugFrame]) -> io::Result<bool> {
        if reason != "entry" {
            send(&json!({"type":"event", "event":"stopped",
                "body":{"reason":reason, "line":frames[0].location.line, "threadId":1}}))?;
        }
        let input = io::stdin();
        let mut input = input.lock();
        let mut line = String::new();
        loop {
            line.clear();
            if input.read_line(&mut line)? == 0 {
                return Ok(false);
            }
            let Ok(request) = serde_json::from_str::<Value>(&line) else {
                continue;
            };
            let command = request["command"].as_str().unwrap_or("");
            let args = &request["arguments"];
            let mut resume = false;
            let result = match command {
                "initialize" => Ok(json!({"supportsConfigurationDoneRequest":true,"runtime":"rust"})),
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
                        .map(|(name,value)|json!({"name":name,"value":value,"variablesReference":0}))
                        .collect::<Vec<_>>()}),
                    )
                }
                "evaluate" => {
                    let frame = frame_at(frames, &args["frameId"]).or_else(|| frames.first());
                    let name = args["expression"].as_str().unwrap_or("").trim();
                    frame
                        .and_then(|frame| frame.locals.iter().find(|(local, _)| local == name))
                        .map(|(_, value)| json!({"result":value,"variablesReference":0}))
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
                    respond(&request, Ok(json!({})))?;
                    return Ok(false);
                }
                _ => Err("Request is unavailable in the Rust debugger"),
            };
            respond(&request, result)?;
            if resume {
                return Ok(true);
            }
        }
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
                let simple = ["condition", "hitCondition", "logMessage"]
                    .into_iter()
                    .all(|key| breakpoint[key].as_str().is_none_or(str::is_empty));
                let verified = simple
                    && module
                        .and_then(|id| self.lines.get(&id))
                        .is_some_and(|lines| lines.contains(&line));
                if verified && let Some(id) = module {
                    self.breakpoints.entry(id).or_default().insert(line);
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

fn respond(request: &Value, result: Result<Value, &str>) -> io::Result<()> {
    let mut response = json!({"type":"response", "request_seq":request["seq"],
        "command":request["command"], "success":result.is_ok()});
    match result {
        Ok(body) => response["body"] = body,
        Err(error) => response["message"] = json!(error),
    }
    send(&response)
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
