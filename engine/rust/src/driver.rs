//! Product pipeline from an application entry source to checked execution.
//!
//! This is the single replacement path for source execution: package loading,
//! whole-graph static checking, typed CFG lowering, module initialization, and
//! entry invocation happen in that order. No user code runs before checking
//! and lowering have succeeded.

use crate::cfg_artifact::PortableCfgArtifact;
use crate::cfg_ir::CfgLoweringError;
use crate::checked_program::CheckedProgram;
use crate::compilation_identity::CompilationInputManifest;
use crate::execution::{HostFunctions, NoHostFunctions, RuntimeError, RuntimeValue};
use crate::module_graph::{CompilationSession, HostModuleSpec};
use crate::resolver::PackageResolver;
use crate::semantic::{PreludeSymbols, SemanticDiagnostic};
use crate::source_parser::VjSourceParser;
use crate::types::{BuiltinType, TypeKind};
use std::path::Path;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::Instant;
use std::{fs, io::Write};

static NEXT_ARTIFACT_TEMP: AtomicU64 = AtomicU64::new(0);
const STARTUP_TRACE_HARD_MAX_BYTES: u64 = 16 * 1024 * 1024;
const STARTUP_TRACE_HARD_MAX_EVENTS: u64 = 100_000;
// Keep room for the single truncation record so hitting a budget remains
// auditable. The reserve is part of the admission contract, not extra output.
const STARTUP_TRACE_TRUNCATION_RESERVE_BYTES: u64 = 512;

struct StartupTrace {
    file: Option<fs::File>,
    started: Option<Instant>,
    previous: Option<Instant>,
    max_bytes: u64,
    max_events: u64,
    bytes_written: u64,
    events_written: u64,
    truncated: bool,
    truncation_recorded: bool,
}

impl StartupTrace {
    fn from_environment() -> Self {
        let Some(path) = std::env::var_os("VJ_STARTUP_TRACE_FILE") else {
            return Self {
                file: None,
                started: None,
                previous: None,
                max_bytes: STARTUP_TRACE_HARD_MAX_BYTES,
                max_events: STARTUP_TRACE_HARD_MAX_EVENTS,
                bytes_written: 0,
                events_written: 0,
                truncated: false,
                truncation_recorded: false,
            };
        };
        let file = fs::OpenOptions::new()
            .create(true)
            .truncate(true)
            .write(true)
            .open(path)
            .ok();
        let enabled = file.is_some();
        let now = Instant::now();
        let bounded_limit = |name: &str, fallback: u64| {
            std::env::var(name)
                .ok()
                .and_then(|value| value.parse::<u64>().ok())
                .filter(|value| *value > 0)
                .map(|value| value.min(fallback))
                .unwrap_or(fallback)
        };
        Self {
            file,
            started: enabled.then_some(now),
            previous: enabled.then_some(now),
            max_bytes: bounded_limit("VJ_STARTUP_TRACE_MAX_BYTES", STARTUP_TRACE_HARD_MAX_BYTES),
            max_events: bounded_limit("VJ_STARTUP_TRACE_MAX_EVENTS", STARTUP_TRACE_HARD_MAX_EVENTS),
            bytes_written: 0,
            events_written: 0,
            truncated: false,
            truncation_recorded: false,
        }
    }

    fn is_enabled(&self) -> bool {
        self.file.is_some()
    }

    fn record(&mut self, phase: &str, details: &str) {
        if self.truncated {
            return;
        }
        let Some(file) = &mut self.file else {
            return;
        };
        let now = Instant::now();
        let started = self.started.unwrap_or(now);
        let previous = self.previous.unwrap_or(now);
        let elapsed_ms = now.duration_since(started).as_secs_f64() * 1000.0;
        let duration_ms = now.duration_since(previous).as_secs_f64() * 1000.0;
        self.previous = Some(now);
        let record = format!(
            "{{\"phase\":\"{phase}\",\"elapsed_ms\":{elapsed_ms:.6},\"duration_ms\":{duration_ms:.6}{details}}}\n"
        );
        let size = record.len() as u64;
        let remaining = self.max_bytes.saturating_sub(self.bytes_written);
        if self.events_written >= self.max_events
            || size.saturating_add(STARTUP_TRACE_TRUNCATION_RESERVE_BYTES) > remaining
        {
            if !self.truncation_recorded {
                let marker = format!(
                    "{{\"schema\":\"vj.startup.v1\",\"phase\":\"trace.truncated\",\"reason\":\"budget\",\"events_written\":{},\"bytes_written\":{},\"max_events\":{},\"max_bytes\":{}}}\n",
                    self.events_written, self.bytes_written, self.max_events, self.max_bytes
                );
                let marker_size = marker.len() as u64;
                if self.events_written < self.max_events
                    && marker_size <= self.max_bytes.saturating_sub(self.bytes_written)
                    && file.write_all(marker.as_bytes()).is_ok()
                {
                    self.bytes_written += marker_size;
                    self.events_written += 1;
                    self.truncation_recorded = true;
                    let _ = file.flush();
                }
            }
            self.truncated = true;
            return;
        }
        if file.write_all(record.as_bytes()).is_ok() {
            self.bytes_written += size;
            self.events_written += 1;
            let _ = file.flush();
        } else {
            self.truncated = true;
        }
    }
}

#[derive(Debug)]
pub enum RunFailure {
    Resolver(String),
    Frontend(Vec<crate::module_graph::FrontendFailure>),
    Semantic(Vec<SemanticDiagnostic>),
    Lowering(CfgLoweringError),
    MissingEntryFunction,
    EntryFunctionRequiresNoArguments,
    EntryFunctionResultUnsupported,
    AsyncEntryUnsupported,
    RuntimeValueEscapesInterpreter,
    Runtime(RuntimeError),
}

/// Load, fully check, lower, initialize, and invoke the application's `main`.
///
/// The resolver and host ABI are explicit inputs so callers cannot silently
/// fall back to process-global module lookup or fabricated host declarations.
pub fn run_entry(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
    host_modules: impl IntoIterator<Item = HostModuleSpec>,
    prelude: &PreludeSymbols,
    host: &mut dyn HostFunctions,
) -> Result<RuntimeValue, RunFailure> {
    run_entry_with_policy(
        entry_source,
        stdlib_root,
        host_modules,
        prelude,
        host,
        false,
        None,
        None,
    )
}

/// Product CLI entry point. Its process status is an `int` result, while
/// `void` means success. This is checked before lowering or initialization.
pub fn run_executable_entry(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
    host_modules: impl IntoIterator<Item = HostModuleSpec>,
    prelude: &PreludeSymbols,
    host: &mut dyn HostFunctions,
) -> Result<RuntimeValue, RunFailure> {
    run_entry_with_policy(
        entry_source,
        stdlib_root,
        host_modules,
        prelude,
        host,
        true,
        None,
        None,
    )
}

/// Product CLI entry point with the validated CFG artifact cache enabled.
/// Cache rejection or I/O failure falls back to complete source compilation.
pub fn run_executable_entry_cached(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
    host_modules: impl IntoIterator<Item = HostModuleSpec>,
    prelude: &PreludeSymbols,
    host: &mut dyn HostFunctions,
    cache_directory: impl AsRef<Path>,
) -> Result<RuntimeValue, RunFailure> {
    run_entry_with_policy(
        entry_source,
        stdlib_root,
        host_modules,
        prelude,
        host,
        true,
        Some(cache_directory.as_ref()),
        None,
    )
}

/// Run isolated HTTP execution owners against one checked source program.
pub fn run_http_worker_entry(
    entry_source: &Path,
    stdlib_root: &Path,
    worker_count: usize,
    guest_arguments: Vec<std::ffi::OsString>,
) -> Result<RuntimeValue, RunFailure> {
    if !(1..=4).contains(&worker_count) {
        return Err(RunFailure::Resolver("HTTP execution workers require a count from 1 to 4".to_owned()));
    }
    let mut host = crate::host::ProcessHost::with_guest_arguments(entry_source.as_os_str(), guest_arguments.clone())
        .map_err(RunFailure::Resolver)?;
    host.enable_standalone_shutdown();
    run_entry_with_policy(
        entry_source, stdlib_root, crate::host::modules(), &PreludeSymbols::default(),
        &mut host, true, None, Some((worker_count, guest_arguments)),
    )
}

/// Debug the checked source using the Rust interpreter and stdio protocol.
pub fn debug_executable_entry(
    entry_source: &Path,
    stdlib_root: &Path,
    listen: Option<u16>,
    guest_arguments: impl IntoIterator<Item = std::ffi::OsString>,
) -> Result<RuntimeValue, RunFailure> {
    let modules = crate::host::modules();
    let resolver = PackageResolver::load(entry_source, stdlib_root, modules)
        .map_err(RunFailure::Resolver)?;
    let mut host = crate::host::ProcessHost::with_guest_arguments(entry_source.as_os_str(), guest_arguments)
        .map_err(RunFailure::Resolver)?;
    host.debug_output = listen.is_none();
    host.enable_standalone_shutdown();
    if let Some(source) = resolver.entry_source() {
        host.configure_entry_source(source).map_err(RunFailure::Resolver)?;
    }
    let session = CompilationSession::load(entry_source, &VjSourceParser, &resolver)
        .map_err(RunFailure::Frontend)?;
    let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
        .map_err(RunFailure::Semantic)?;
    let entry = checked_entry(&checked, session.graph().entry(), true)?;
    let source_cfg = checked.lower_source_cfg().map_err(RunFailure::Lowering)?;
    let cfg = source_cfg.program();
    let mut interpreter = crate::execution::Interpreter::new(cfg, &mut host)
        .map_err(RunFailure::Runtime)?;
    let transport = crate::debugger::DebugTransport::open(listen)
        .map_err(|error| RunFailure::Resolver(format!("debug transport: {error}")))?;
    interpreter.enable_debugger(crate::debugger::Debugger::new(&checked, cfg, entry, transport));
    let result = interpreter.run_entry_to_completion(entry, Vec::new())
        .map_err(RunFailure::Runtime)?;
    validate_cfg_result(result)
}

fn run_entry_with_policy(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
    host_modules: impl IntoIterator<Item = HostModuleSpec>,
    prelude: &PreludeSymbols,
    host: &mut dyn HostFunctions,
    executable_entry: bool,
    cache_directory: Option<&Path>,
    http_workers: Option<(usize, Vec<std::ffi::OsString>)>,
) -> Result<RuntimeValue, RunFailure> {
    let mut startup_trace = StartupTrace::from_environment();
    let host_modules = host_modules.into_iter().collect::<Vec<_>>();
    let resolver = PackageResolver::load(entry_source.as_ref(), stdlib_root, host_modules.clone())
        .map_err(RunFailure::Resolver)?;
    startup_trace.record("package.resolve", "");
    if let Some(entry_source) = resolver.entry_source() {
        host.configure_entry_source(entry_source)
            .map_err(RunFailure::Resolver)?;
    }
    if let Some(cache_directory) = cache_directory {
        startup_trace.record("artifact.cache.begin", "");
        if let Some(result) = try_run_cached_entry(
            entry_source.as_ref(),
            &resolver,
            prelude,
            executable_entry,
            host,
            cache_directory,
            &mut startup_trace,
        ) {
            return result;
        }
        startup_trace.record("artifact.cache.fallback", "");
    } else {
        startup_trace.record("artifact.cache.disabled", "");
    }
    let session = CompilationSession::load(entry_source.as_ref(), &VjSourceParser, &resolver)
        .map_err(RunFailure::Frontend)?;
    #[cfg(feature = "execution-diagnostics")]
    if std::env::var_os("VJ_DIAGNOSTIC_MODULE_SOURCE_MAP").is_some() {
        for module in session.graph().modules() {
            let source = &module.syntax.source;
            let excerpt = if module.id.index() == 8 {
                source.get(1_440..1_600).unwrap_or("")
            } else {
                ""
            };
            eprintln!(
                "[VJ_DIAGNOSTIC_MODULE_SOURCE_MAP] id={} path={} excerpt={excerpt:?}",
                module.id.index(),
                module.path.display()
            );
            if module.id.index() == 8 {
                for (index, item) in module.syntax.items.iter().enumerate() {
                    let name = match &item.kind {
                        crate::syntax::ItemKind::Import(_) => "import".to_owned(),
                        crate::syntax::ItemKind::Function(function) => {
                            format!("function:{}", module.syntax.name_text(function.name))
                        }
                        crate::syntax::ItemKind::Variable(variable) => {
                            format!("variable:{}", module.syntax.name_text(variable.name))
                        }
                        crate::syntax::ItemKind::Struct(declaration) => {
                            format!("struct:{}", module.syntax.name_text(declaration.name))
                        }
                        crate::syntax::ItemKind::Enum(declaration) => {
                            format!("enum:{}", module.syntax.name_text(declaration.name))
                        }
                        crate::syntax::ItemKind::TypeAlias(declaration) => {
                            format!("alias:{}", module.syntax.name_text(declaration.name))
                        }
                        crate::syntax::ItemKind::Interface(declaration) => {
                            format!("interface:{}", module.syntax.name_text(declaration.name))
                        }
                        crate::syntax::ItemKind::Impl(_) => "impl".to_owned(),
                        crate::syntax::ItemKind::TopLevel(_) => "top-level".to_owned(),
                    };
                    eprintln!(
                        "[VJ_DIAGNOSTIC_MODULE_ITEM] module=8 index={index} start={} name={name}",
                        item.span.start
                    );
                }
            }
        }
    }
    if startup_trace.is_enabled() {
        let module_count = session.graph().modules().len();
        let source_bytes = session
            .graph()
            .modules()
            .iter()
            .map(|module| module.syntax.source.len())
            .sum::<usize>();
        let import_count = session
            .graph()
            .modules()
            .iter()
            .map(|module| module.imports.len())
            .sum::<usize>();
        startup_trace.record(
            "module.graph.load",
            &format!(
                ",\"module_count\":{module_count},\"source_bytes\":{source_bytes},\"import_count\":{import_count}"
            ),
        );
    } else {
        startup_trace.record("module.graph.load", "");
    }
    let checked = CheckedProgram::check(&session, prelude).map_err(RunFailure::Semantic)?;
    startup_trace.record("semantic.check", "");
    let entry = checked_entry(&checked, session.graph().entry(), executable_entry)?;
    let source_cfg = checked.lower_source_cfg().map_err(RunFailure::Lowering)?;
    let cfg = source_cfg.program();
    if startup_trace.is_enabled() {
        let function_count = cfg
            .modules
            .iter()
            .map(|module| {
                module.functions.len()
                    + module.closures.len()
                    + usize::from(module.initializer.is_some())
            })
            .sum::<usize>();
        let instruction_count = cfg
            .modules
            .iter()
            .flat_map(|module| {
                module
                    .functions
                    .iter()
                    .chain(&module.closures)
                    .chain(module.initializer.iter())
            })
            .flat_map(|function| &function.blocks)
            .map(|block| block.instructions.len())
            .sum::<usize>();
        startup_trace.record(
            "cfg.lower",
            &format!(
                ",\"function_count\":{function_count},\"instruction_count\":{instruction_count}"
            ),
        );
    } else {
        startup_trace.record("cfg.lower", "");
    }
    if let Some(cache_directory) = cache_directory {
        publish_compiled_artifact(
            cache_directory,
            entry_source.as_ref(),
            session.graph(),
            &resolver,
            prelude,
            &source_cfg,
            entry,
        );
    }
    trace_execution_path("source compilation");
    startup_trace.record("runtime.execute.enter", "");
    if let Some((count, guest_arguments)) = http_workers.filter(|_| cfg_uses_http_serve(cfg)) {
        let source = resolver.entry_source().unwrap_or(entry_source.as_ref());
        return execute_http_worker_group(
            cfg, entry, source, count, entry_source.as_ref(), &guest_arguments,
        ).map_err(RunFailure::Resolver);
    }
    execute_cfg_entry(cfg, entry, host, executable_entry)
}

fn checked_entry(
    checked: &CheckedProgram<'_>,
    entry_module: crate::module_graph::ModuleId,
    executable_entry: bool,
) -> Result<crate::semantic::DeclarationId, RunFailure> {

    let entry = checked.module_analysis().module_symbols[entry_module.index()]
        .declaration("main")
        .ok_or(RunFailure::MissingEntryFunction)?;
    let signature = checked
        .module_analysis()
        .function_signatures
        .get(entry)
        .ok_or(RunFailure::MissingEntryFunction)?;
    if signature.asynchronous && !executable_entry {
        return Err(RunFailure::AsyncEntryUnsupported);
    }
    if !signature.parameters.is_empty() {
        return Err(RunFailure::EntryFunctionRequiresNoArguments);
    }
    if executable_entry
        && !matches!(
            checked.module_analysis().types.get(signature.result),
            Ok(TypeKind::Builtin(BuiltinType::Void | BuiltinType::Int))
        )
    {
        return Err(RunFailure::EntryFunctionResultUnsupported);
    }
    Ok(entry)
}

pub fn build_executable(entry: &Path, stdlib: &Path, output: &Path) -> Result<(), RunFailure> {
    let prelude = PreludeSymbols::default();
    let resolver = PackageResolver::load(entry, stdlib, crate::host::modules())
        .map_err(RunFailure::Resolver)?;
    let session = CompilationSession::load(entry, &VjSourceParser, &resolver)
        .map_err(RunFailure::Frontend)?;
    let checked = CheckedProgram::check(&session, &prelude).map_err(RunFailure::Semantic)?;
    let entry = checked_entry(&checked, session.graph().entry(), true)?;
    let cfg = checked.lower_source_cfg().map_err(RunFailure::Lowering)?;
    let identity = CompilationInputManifest::from_graph_with_prelude(session.graph(), &resolver, &prelude)
        .map_err(|error| RunFailure::Resolver(format!("{error:?}")))?;
    let artifact = cfg.to_portable_artifact(identity, entry)
        .and_then(|artifact| artifact.encode())
        .map_err(|error| RunFailure::Resolver(format!("{error:?}")))?;
    fs::write(output, artifact).map_err(|error| RunFailure::Resolver(error.to_string()))
}

pub fn run_executable_artifact(path: &Path, host: &mut dyn HostFunctions) -> Result<RuntimeValue, RunFailure> {
    let path = fs::canonicalize(path).map_err(|error| RunFailure::Resolver(error.to_string()))?;
    host.configure_entry_source(&path).map_err(RunFailure::Resolver)?;
    let bytes = fs::read(path).map_err(|error| RunFailure::Resolver(error.to_string()))?;
    let artifact = PortableCfgArtifact::decode_executable(&bytes)
        .and_then(PortableCfgArtifact::restore)
        .map_err(|error| RunFailure::Resolver(format!("{error:?}")))?;
    execute_cfg_entry(&artifact.program(), artifact.entry_declaration(), host, true)
}

fn cfg_uses_http_serve(cfg: &crate::cfg_ir::TypedCfgProgram) -> bool {
    use crate::cfg_ir::CfgInstructionKind;
    use crate::module_graph::HostFunctionId;
    use crate::semantic::{ModuleBinding, ResolvedValue};

    let Some(serve) = cfg.host_modules.iter().find_map(|module| {
        if module.spec.key.name != "intrinsic.http" {
            return None;
        }
        module.spec.functions.iter().position(|function| function.name == "serveHttp")
            .map(|ordinal| HostFunctionId::new(module.id, ordinal))
    }) else {
        return false;
    };
    cfg.modules.iter().flat_map(|module| {
        module.functions.iter().chain(&module.closures).chain(module.initializer.iter())
    })
    .flat_map(|function| &function.blocks)
    .flat_map(|block| &block.instructions)
    .any(|instruction| matches!(
        instruction.kind,
        CfgInstructionKind::LoadResolved(ResolvedValue::Module(ModuleBinding::HostFunction(id)))
            if id == serve
    ))
}

fn execute_http_worker_group(
    cfg: &crate::cfg_ir::TypedCfgProgram,
    entry: crate::semantic::DeclarationId,
    source: &Path,
    count: usize,
    argv0: &Path,
    guest_arguments: &[std::ffi::OsString],
) -> Result<RuntimeValue, String> {
    use crate::http_runtime::{run_registered_http_workers, settle_registered_http_workers};
    use std::sync::{Arc, Mutex};

    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all().build().map_err(|error| error.to_string())?;
    let mut signal = runtime.block_on(crate::host_service_runtime::install_shutdown_signal(true))?
        .ok_or_else(|| "HTTP worker supervisor requires a shutdown signal owner".to_owned())?;
    let (register, mut registrations) = tokio::sync::mpsc::unbounded_channel();
    let (finished, mut exits) = tokio::sync::mpsc::unbounded_channel();
    struct WorkerExit(tokio::sync::mpsc::UnboundedSender<()>);
    impl Drop for WorkerExit {
        fn drop(&mut self) { let _ = self.0.send(()); }
    }
    let rate_limits = Arc::new(Mutex::new(crate::http_rate_limit::RateLimitTable::default()));
    #[cfg(feature = "solution-native-baseline")]
    let native_compilation = (count > 1)
        .then(|| crate::native_baseline::NativeHttpCompilation::new(cfg, entry))
        .transpose()
        .map_err(|error| format!("HTTP execution worker failed: {:?}", RunFailure::Runtime(error)))?;
    std::thread::scope(|scope| {
        let workers: Vec<_> = (0..count).map(|_| {
            let register = register.clone();
            let rate_limits = rate_limits.clone();
            let finished = finished.clone();
            #[cfg(feature = "solution-native-baseline")]
            let native_compilation = native_compilation.as_ref();
            scope.spawn(move || {
                let _exit = WorkerExit(finished);
                let mut host = crate::host::ProcessHost::with_guest_arguments(
                    argv0.as_os_str(), guest_arguments.iter().cloned(),
                )?;
                host.configure_entry_source(source)?;
                host.configure_http_execution_worker(register, rate_limits);
                #[cfg(feature = "solution-native-baseline")]
                let result = if let Some(compilation) = native_compilation {
                    compilation.run(&mut host).map_err(RunFailure::Runtime).and_then(validate_cfg_result)
                } else {
                    execute_cfg_entry(cfg, entry, &mut host, true)
                };
                #[cfg(not(feature = "solution-native-baseline"))]
                let result = execute_cfg_entry(cfg, entry, &mut host, true);
                match result {
                    Ok(RuntimeValue::Null | RuntimeValue::Integer(0)) => Ok(()),
                    Ok(value) => Err(format!("HTTP execution worker returned {value:?}")),
                    Err(error) => Err(format!("HTTP execution worker failed: {error:?}")),
                }
            })
        }).collect();
        drop(register);
        drop(finished);
        let startup = runtime.block_on(async {
            let mut ready = Vec::with_capacity(count);
            while ready.len() != count {
                tokio::select! {
                    entry = registrations.recv() => match entry {
                        Some(entry) => ready.push(entry),
                        None => break,
                    },
                    () = &mut signal => break,
                    _ = exits.recv() => break,
                }
            }
            registrations.close();
            if ready.len() != count {
                let error = "HTTP execution worker startup ended before all workers registered";
                while let Ok(entry) = registrations.try_recv() { ready.push(entry); }
                settle_registered_http_workers(ready, Err(error.to_owned())).await;
                return Err(error.to_owned());
            }
            let (stop, shutdown) = tokio::sync::watch::channel(false);
            let server = run_registered_http_workers(ready, Some(shutdown));
            tokio::pin!(server);
            tokio::select! {
                () = &mut server => {},
                () = &mut signal => {
                    let _ = stop.send(true);
                    server.await;
                }
                _ = exits.recv() => {
                    let _ = stop.send(true);
                    server.await;
                    return Err("HTTP execution worker exited before group shutdown".to_owned());
                }
            }
            Ok(())
        });
        for worker in workers {
            worker.join().map_err(|_| "HTTP execution worker panicked".to_owned())??;
        }
        startup?;
        Ok(RuntimeValue::Null)
    })
}

fn execute_cfg_entry(
    cfg: &crate::cfg_ir::TypedCfgProgram,
    entry: crate::semantic::DeclarationId,
    host: &mut dyn HostFunctions,
    complete_async_entry: bool,
) -> Result<RuntimeValue, RunFailure> {
    let result = crate::execution_backend::execute_entry(cfg, entry, host, complete_async_entry)
        .map_err(RunFailure::Runtime)?;
    validate_cfg_result(result)
}

fn validate_cfg_result(result: RuntimeValue) -> Result<RuntimeValue, RunFailure> {
    if runtime_value_contains_interpreter_owned_state(&result) {
        return Err(RunFailure::RuntimeValueEscapesInterpreter);
    }
    Ok(result)
}

fn publish_compiled_artifact(
    cache_directory: &Path,
    entry_source: &Path,
    graph: &crate::module_graph::ModuleGraph,
    resolver: &PackageResolver,
    prelude: &PreludeSymbols,
    cfg: &crate::checked_program::SourceCheckedCfg,
    entry: crate::semantic::DeclarationId,
) {
    let Ok(identity) = CompilationInputManifest::from_graph_with_prelude(graph, resolver, prelude)
    else {
        return;
    };
    if !identity.inputs_unchanged_with_prelude(resolver, prelude) {
        return;
    }
    let Ok(artifact) = cfg.to_portable_artifact(identity.clone(), entry) else {
        return;
    };
    let Ok(bytes) = artifact.encode() else {
        return;
    };
    if !identity.inputs_unchanged_with_prelude(resolver, prelude) {
        return;
    }
    let _ = publish_artifact(cache_directory, entry_source, &bytes);
}

fn try_run_cached_entry(
    entry_source: &Path,
    resolver: &PackageResolver,
    prelude: &PreludeSymbols,
    executable_entry: bool,
    host: &mut dyn HostFunctions,
    cache_directory: &Path,
    startup_trace: &mut StartupTrace,
) -> Option<Result<RuntimeValue, RunFailure>> {
    let cache_path = artifact_path(cache_directory, entry_source)?;
    let bytes = match fs::read(cache_path) {
        Ok(bytes) => bytes,
        Err(_) => {
            startup_trace.record("artifact.cache.read", ",\"accepted\":false");
            return None;
        }
    };
    startup_trace.record(
        "artifact.cache.read",
        &format!(",\"bytes\":{},\"accepted\":true", bytes.len()),
    );
    #[cfg(feature = "execution-diagnostics")]
    let decode_phase_started = Instant::now();
    #[cfg(feature = "execution-diagnostics")]
    let decoded = PortableCfgArtifact::decode_validated_with_phase_trace(
        &bytes,
        entry_source,
        resolver,
        prelude,
        &mut |phase, duration_ns| {
            startup_trace.record(
                phase,
                &format!(",\"phase_duration_ns\":{duration_ns}"),
            );
        },
    );
    #[cfg(not(feature = "execution-diagnostics"))]
    let decoded = PortableCfgArtifact::decode_validated(
        &bytes,
        entry_source,
        resolver,
        prelude,
    );
    let artifact = match decoded {
        Ok(artifact) => {
            #[cfg(feature = "execution-diagnostics")]
            startup_trace.record(
                "artifact.cache.decode_validate",
                &format!(
                    ",\"accepted\":true,\"total_phase_ns\":{}",
                    decode_phase_started.elapsed().as_nanos()
                ),
            );
            #[cfg(not(feature = "execution-diagnostics"))]
            startup_trace.record(
                "artifact.cache.decode_validate",
                ",\"accepted\":true",
            );
            artifact
        }
        Err(_) => {
            startup_trace.record(
                "artifact.cache.decode_validate",
                ",\"accepted\":false",
            );
            return None;
        }
    };
    let parts = match artifact.restore() {
        Ok(parts) => parts,
        Err(_) => {
            startup_trace.record("artifact.cache.restore", ",\"accepted\":false");
            return None;
        }
    };
    startup_trace.record("artifact.cache.restore", ",\"accepted\":true");
    let entry = parts.entry_declaration();
    let program = parts.program();
    if program.suspension_liveness_index().is_err() {
        startup_trace.record(
            "artifact.cache.async_liveness",
            ",\"accepted\":false",
        );
        return None;
    }
    startup_trace.record(
        "artifact.cache.async_liveness",
        ",\"accepted\":true",
    );
    let module = program.modules.get(entry.module.index())?;
    let function = module
        .functions
        .iter()
        .find(|function| function.declaration == Some(entry))?;
    if (function.asynchronous && !executable_entry) || !function.parameters.is_empty() {
        return None;
    }
    if executable_entry {
        let result = function.result?;
        if !matches!(
            program.types().get(result),
            Ok(TypeKind::Builtin(BuiltinType::Void | BuiltinType::Int))
        ) {
            return None;
        }
    }
    trace_execution_path("validated CFG artifact");
    startup_trace.record("runtime.execute.enter", ",\"path\":\"validated-cfg-artifact\"");
    Some(execute_cfg_entry(&program, entry, host, executable_entry))
}

fn trace_execution_path(path: &str) {
    if std::env::var_os("VJ_TRACE_COMPILATION").is_some_and(|value| value == "1") {
        eprintln!("vj: execution path: {path}");
    }
}

fn publish_artifact(
    cache_directory: &Path,
    entry_source: &Path,
    bytes: &[u8],
) -> std::io::Result<()> {
    let destination = artifact_path(cache_directory, entry_source)
        .ok_or_else(|| std::io::Error::other("entry source could not be canonicalized"))?;
    let parent = destination
        .parent()
        .ok_or_else(|| std::io::Error::other("artifact path has no parent directory"))?;
    fs::create_dir_all(parent)?;
    let serial = NEXT_ARTIFACT_TEMP.fetch_add(1, Ordering::Relaxed);
    let temporary = parent.join(format!(
        ".tmp-{}-{serial}-{}",
        std::process::id(),
        destination
            .file_name()
            .and_then(|name| name.to_str())
            .unwrap_or("artifact")
    ));
    let mut file = fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&temporary)?;
    let result = (|| {
        file.write_all(bytes)?;
        file.sync_all()?;
        match fs::rename(&temporary, &destination) {
            Ok(()) => Ok(()),
            Err(error) if destination.exists() => {
                fs::remove_file(&destination)?;
                fs::rename(&temporary, &destination).map_err(|_| error)
            }
            Err(error) => Err(error),
        }
    })();
    if result.is_err() {
        let _ = fs::remove_file(&temporary);
    }
    result
}

fn artifact_path(cache_directory: &Path, entry_source: &Path) -> Option<PathBuf> {
    let entry = fs::canonicalize(entry_source).ok()?;
    let mut hasher = blake3::Hasher::new();
    #[cfg(unix)]
    {
        use std::os::unix::ffi::OsStrExt;
        hasher.update(entry.as_os_str().as_bytes());
    }
    #[cfg(windows)]
    {
        use std::os::windows::ffi::OsStrExt;
        for unit in entry.as_os_str().encode_wide() {
            hasher.update(&unit.to_le_bytes());
        }
    }
    #[cfg(not(any(unix, windows)))]
    hasher.update(entry.to_string_lossy().as_bytes());
    let digest = hasher.finalize();
    let mut name = String::with_capacity(64 + 5);
    for byte in digest.as_bytes() {
        use std::fmt::Write as _;
        let _ = write!(name, "{byte:02x}");
    }
    name.push_str(".vjca");
    Some(cache_directory.join(name))
}

/// Resolve the default per-user cache directory for the ordinary CLI path.
pub fn default_artifact_cache_directory() -> Option<PathBuf> {
    if let Some(path) = artifact_cache_override(
        std::env::var_os("VJ_RUN_CACHE").as_deref(),
        std::env::var_os("VJ_RUN_CACHE_DIR").as_deref(),
        std::env::var_os("VJ_CACHE_DIR").as_deref(),
    ) {
        return path;
    }
    if let Some(path) = std::env::var_os("XDG_CACHE_HOME") {
        return Some(PathBuf::from(path).join("vj"));
    }
    #[cfg(target_os = "macos")]
    if let Some(home) = std::env::var_os("HOME") {
        return Some(PathBuf::from(home).join("Library/Caches/vj"));
    }
    if let Some(home) = std::env::var_os("HOME") {
        return Some(PathBuf::from(home).join(".cache/vj"));
    }
    std::env::var_os("LOCALAPPDATA").map(|path| PathBuf::from(path).join("vj"))
}

#[cfg(test)]
mod artifact_cache_policy_tests {
    use super::artifact_cache_override;
    use std::ffi::OsStr;

    #[test]
    fn explicit_run_cache_disable_takes_precedence_over_cache_paths() {
        crate::isolate_test!(
            explicit_run_cache_disable_takes_precedence_over_cache_paths,
            __isolated_body_explicit_run_cache_disable_takes_precedence_over_cache_paths
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_explicit_run_cache_disable_takes_precedence_over_cache_paths() {
        let path = artifact_cache_override(
            Some(OsStr::new("0")),
            Some(OsStr::new("run-cache")),
            Some(OsStr::new("legacy-cache")),
        );

        assert_eq!(path, Some(None));
    }

    #[test]
    fn run_cache_directory_precedes_legacy_cache_directory() {
        crate::isolate_test!(
            run_cache_directory_precedes_legacy_cache_directory,
            __isolated_body_run_cache_directory_precedes_legacy_cache_directory
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_run_cache_directory_precedes_legacy_cache_directory() {
        let path = artifact_cache_override(
            Some(OsStr::new("1")),
            Some(OsStr::new("run-cache")),
            Some(OsStr::new("legacy-cache")),
        );

        assert_eq!(path, Some(Some(std::path::PathBuf::from("run-cache"))));
    }
}

fn artifact_cache_override(
    run_cache: Option<&std::ffi::OsStr>,
    run_cache_directory: Option<&std::ffi::OsStr>,
    legacy_cache_directory: Option<&std::ffi::OsStr>,
) -> Option<Option<PathBuf>> {
    if run_cache.is_some_and(|value| value == "0") {
        return Some(None);
    }
    run_cache_directory
        .or(legacy_cache_directory)
        .map(|path| Some(PathBuf::from(path)))
}

fn runtime_value_contains_interpreter_owned_state(value: &RuntimeValue) -> bool {
    match value {
        RuntimeValue::Task(_) | RuntimeValue::Closure(_) | RuntimeValue::Cell(_) => true,
        RuntimeValue::Array(values) => values
            .iter()
            .any(runtime_value_contains_interpreter_owned_state),
        RuntimeValue::Enum {
            payload: values, ..
        } => values
            .iter()
            .any(runtime_value_contains_interpreter_owned_state),
        RuntimeValue::Object(properties) => properties
            .iter()
            .any(|(_, value)| runtime_value_contains_interpreter_owned_state(value)),
        RuntimeValue::Struct { fields, .. } => fields
            .iter()
            .any(|(_, value)| runtime_value_contains_interpreter_owned_state(value)),
        RuntimeValue::Null
        | RuntimeValue::Undefined
        | RuntimeValue::Boolean(_)
        | RuntimeValue::Integer(_)
        | RuntimeValue::Float(_)
        | RuntimeValue::String(_)
        | RuntimeValue::Bytes(_)
        | RuntimeValue::EnumConstructor { .. }
        | RuntimeValue::HttpRouteIndex(_)
        | RuntimeValue::Function(_)
        | RuntimeValue::HostCallable(_) => false,
    }
}

/// Hostless entry point for applications whose checked graph needs no host
/// operations. Host-dependent applications must use [`run_entry`].
pub fn run_hostless_entry(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
) -> Result<RuntimeValue, RunFailure> {
    run_entry(
        entry_source,
        stdlib_root,
        [],
        &PreludeSymbols::default(),
        &mut NoHostFunctions,
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::execution::{
        CancellationScope, HostCallContext, HostCallbackHandle, HostCallbackId,
        HostCallbackInvocation, HostEvent, HostEventPoll, HostFunctions, HostTaskCompletion,
        HostValue, RuntimeErrorKind, TaskId,
    };
    use crate::module_graph::{
        CompilationSession, HostFunctionSpec, HostModuleKey, HostModuleSpec,
    };
    use crate::resolver::PackageResolver;
    use crate::semantic::{ModuleBinding, ResolvedValue};
    use crate::source_parser::VjSourceParser;
    use crate::types::{
        BuiltinType, ExternalFunctionSignature, ExternalNominalType, ExternalType, TypeKind,
    };
    use std::fs;
    use std::io::{Read, Write};
    #[cfg(all(feature = "solution-native-baseline", unix))]
    use std::net::{TcpListener, TcpStream};
    use std::path::{Path, PathBuf};
    #[cfg(all(feature = "solution-native-baseline", unix))]
    use std::process::Command;
    use std::sync::Arc;
    use std::sync::atomic::{AtomicU64, Ordering};
    #[cfg(all(feature = "solution-native-baseline", unix))]
    use std::thread;
    #[cfg(all(feature = "solution-native-baseline", unix))]
    use std::time::Duration;

    struct TempPackage(PathBuf);

    impl TempPackage {
        fn new(source: &str) -> Self {
            static NEXT: AtomicU64 = AtomicU64::new(0);
            let path = std::env::temp_dir().join(format!(
                "vj-driver-{}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(path.join("stdlib")).unwrap();
            fs::write(
                path.join("vj.json"),
                r#"{"manifestVersion":1,"name":"driver-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
            )
            .unwrap();
            fs::write(path.join("main.vj"), source).unwrap();
            Self(path)
        }

        fn entry(&self) -> PathBuf {
            self.0.join("main.vj")
        }

        fn stdlib(&self) -> PathBuf {
            self.0.join("stdlib")
        }
    }

    impl Drop for TempPackage {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    struct VjBlogWorkspaceEntry(PathBuf);

    impl VjBlogWorkspaceEntry {
        fn new(source: &str) -> Self {
            let id = NEXT_ARTIFACT_TEMP.fetch_add(1, Ordering::Relaxed);
            let repository_root = Path::new(env!("CARGO_MANIFEST_DIR")).parent().unwrap().parent().unwrap();
            let path =
                std::env::temp_dir().join(format!("vj-blog-workspace-{}-{id}", std::process::id()));
            let app = path.join("app");
            let blog = path.join("vjblog");
            fs::create_dir_all(&app).unwrap();
            fs::create_dir_all(&blog).unwrap();
            fs::write(
                path.join("vj.json"),
                r#"{"manifestVersion":1,"workspace":{"members":["app","vjblog"]}}"#,
            )
            .unwrap();
            fs::write(
                app.join("vj.json"),
                r#"{"manifestVersion":1,"name":"native-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"vjblog":{"path":"../vjblog"}}}"#,
            )
            .unwrap();
            fs::write(
                blog.join("vj.json"),
                fs::read(repository_root.join("vjblog/vj.json")).unwrap(),
            )
            .unwrap();
            copy_test_tree(&repository_root.join("vjblog/src"), &blog.join("src"));
            let entry = app.join("main.vj");
            fs::write(&entry, source).unwrap();
            Self(path)
        }

        fn entry(&self) -> PathBuf {
            self.0.join("app/main.vj")
        }
    }

    fn copy_test_tree(source: &Path, destination: &Path) {
        fs::create_dir_all(destination).unwrap();
        for entry in fs::read_dir(source).unwrap() {
            let entry = entry.unwrap();
            let destination = destination.join(entry.file_name());
            if entry.file_type().unwrap().is_dir() {
                copy_test_tree(&entry.path(), &destination);
            } else {
                fs::copy(entry.path(), destination).unwrap();
            }
        }
    }

    impl Drop for VjBlogWorkspaceEntry {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    struct VjBlogTestStdlib(PathBuf);

    #[cfg(feature = "solution-native-baseline")]
    impl VjBlogTestStdlib {
        fn new() -> Self {
            static NEXT: AtomicU64 = AtomicU64::new(0);
            let source = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
            let path = std::env::temp_dir().join(format!(
                "vj-taxonomy-stdlib-{}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(&path).unwrap();
            for entry in fs::read_dir(&source).unwrap() {
                let entry = entry.unwrap();
                let file_type = entry.file_type().unwrap();
                if file_type.is_file() {
                    fs::copy(entry.path(), path.join(entry.file_name())).unwrap();
                }
            }
            fs::write(
                path.join("testTaxonomyRequest.vj"),
                r#"import { makeBytes, observeResponse } from "intrinsic.taxonomyTest"; import { Header, MultipartPart, Request, Response } from "std.http"; export func createRequest() -> Request { return Request { method: "GET", path: "/api/categories", query: "", headers: [Header { name: "accept", value: "application/json" }], body: "", bodyBytes: makeBytes(""), multipartParts: [MultipartPart { fieldName: "", fileName: null, contentType: null, text: null, bytes: makeBytes("") }], multipartError: null, remoteAddress: "127.0.0.1", isSecure: false }; } export func recordResponse(response: Response) -> int { return observeResponse(response); }"#,
            )
            .unwrap();
            Self(path)
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    impl Drop for VjBlogTestStdlib {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    fn vjblog_workspace_host_modules() -> Vec<HostModuleSpec> {
        let mut modules = crate::host::modules();
        let string_module = modules
            .iter_mut()
            .find(|module| module.key.name == "intrinsic.string")
            .expect("toolchain string host module exists");
        let string_functions = [
            HostFunctionSpec {
                name: "indexOfFrom".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::Int),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            },
            HostFunctionSpec {
                name: "allAsciiIn".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Bool),
                },
            },
            HostFunctionSpec {
                name: "concatParts".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Array(Box::new(ExternalType::Builtin(
                        BuiltinType::String,
                    )))],
                    result: ExternalType::Builtin(BuiltinType::String),
                },
            },
        ];
        for function in string_functions {
            if !string_module
                .functions
                .iter()
                .any(|existing| existing.name == function.name)
            {
                string_module.functions.push(function);
            }
        }
        let database_module = modules
            .iter_mut()
            .find(|module| module.key.name == "intrinsic.db")
            .expect("toolchain database host module exists");
        let database = ExternalType::Nominal(ExternalNominalType {
            module: "std.dbTypes".to_owned(),
            name: "Database".to_owned(),
        });
        let sql_value = ExternalType::Nominal(ExternalNominalType {
            module: "std.dbTypes".to_owned(),
            name: "SqlValue".to_owned(),
        });
        let parameters = ExternalType::Array(Box::new(sql_value.clone()));
        let rows = ExternalType::Array(Box::new(ExternalType::Array(Box::new(sql_value))));
        let database_functions = [
            HostFunctionSpec {
                name: "queryDatabaseSync".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        database.clone(),
                        ExternalType::Builtin(BuiltinType::String),
                        parameters,
                    ],
                    result: rows,
                },
            },
            HostFunctionSpec {
                name: "executeDatabaseBatchOrNull".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        database,
                        ExternalType::Array(Box::new(ExternalType::Builtin(BuiltinType::String))),
                        ExternalType::Array(Box::new(ExternalType::Array(Box::new(
                            ExternalType::Nominal(ExternalNominalType {
                                module: "std.dbTypes".to_owned(),
                                name: "SqlValue".to_owned(),
                            }),
                        )))),
                    ],
                    result: ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                        ExternalType::Builtin(BuiltinType::Int),
                    )))),
                },
            },
        ];
        for function in database_functions {
            if !database_module
                .functions
                .iter()
                .any(|existing| existing.name == function.name)
            {
                database_module.functions.push(function);
            }
        }
        modules
    }

    #[cfg(feature = "solution-native-baseline")]
    fn taxonomy_handler_test_host_module() -> HostModuleSpec {
        let response = ExternalType::Nominal(ExternalNominalType {
            module: "std.httpTypes".to_owned(),
            name: "Response".to_owned(),
        });
        HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.taxonomyTest".to_owned(),
                abi_version: 1,
            },
            nominal_types: vec![ExternalNominalType {
                module: "std.httpTypes".to_owned(),
                name: "Response".to_owned(),
            }],
            functions: vec![
                HostFunctionSpec {
                    name: "makeBytes".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Bytes),
                    },
                },
                HostFunctionSpec {
                    name: "observeResponse".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![response],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                },
            ],
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    struct TaxonomyHandlerHost {
        query: Option<(usize, usize)>,
        query_or_null: Option<(usize, usize)>,
        make_bytes: Option<(usize, usize)>,
        observe_response: Option<(usize, usize)>,
        route_module: Option<usize>,
        compile_routes: Option<usize>,
        resolve_route: Option<usize>,
        http_module: Option<usize>,
        serve_http: Option<usize>,
        callback: Option<HostCallbackHandle>,
        server_task: Option<TaskId>,
        callback_sent: bool,
        callback_count: usize,
        callback_limit: usize,
        callback_released: bool,
        server_completion_sent: bool,
        callback_response: Option<RuntimeValue>,
        suspend_database_queries: bool,
        pending_database_task: Option<TaskId>,
        database_query_completions: usize,
        route_methods: Vec<String>,
        route_patterns: Vec<String>,
        queries: Vec<String>,
        database_tokens: Vec<i64>,
        response_bodies: Vec<String>,
        response_statuses: Vec<i64>,
        request_path: String,
        standard: crate::host::ProcessHost,
    }

    #[cfg(feature = "solution-native-baseline")]
    impl Default for TaxonomyHandlerHost {
        fn default() -> Self {
            Self {
                query: None,
                query_or_null: None,
                make_bytes: None,
                observe_response: None,
                route_module: None,
                compile_routes: None,
                resolve_route: None,
                http_module: None,
                serve_http: None,
                callback: None,
                server_task: None,
                callback_sent: false,
                callback_count: 0,
                callback_limit: 1,
                callback_released: false,
                server_completion_sent: false,
                callback_response: None,
                suspend_database_queries: false,
                pending_database_task: None,
                database_query_completions: 0,
                route_methods: Vec::new(),
                route_patterns: Vec::new(),
                queries: Vec::new(),
                database_tokens: Vec::new(),
                response_bodies: Vec::new(),
                response_statuses: Vec::new(),
                request_path: "/api/categories".to_owned(),
                standard: crate::host::ProcessHost::default(),
            }
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    impl HostFunctions for TaxonomyHandlerHost {
        fn link(
            &mut self,
            modules: &[crate::module_graph::HostModule],
            types: &crate::types::TypeStore,
        ) -> Result<(), String> {
            let standard_specs = crate::host::modules();
            let mut standard_modules = Vec::new();
            for module in modules {
                match module.spec.key.name.as_str() {
                    "intrinsic.db" => {
                        self.query = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "queryDatabase")
                            .map(|ordinal| (module.id.index(), ordinal));
                        self.query_or_null = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "queryDatabaseOrNull")
                            .map(|ordinal| (module.id.index(), ordinal));
                    }
                    "intrinsic.taxonomyTest" => {
                        self.make_bytes = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "makeBytes")
                            .map(|ordinal| (module.id.index(), ordinal));
                        self.observe_response = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "observeResponse")
                            .map(|ordinal| (module.id.index(), ordinal));
                    }
                    "intrinsic.httpRouter" => {
                        self.route_module = Some(module.id.index());
                        self.compile_routes = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "compileRoutes");
                        self.resolve_route = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "resolveRoute");
                    }
                    "intrinsic.http" => {
                        self.http_module = Some(module.id.index());
                        self.serve_http = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "serveHttp");
                    }
                    _ => {}
                }
                if matches!(
                    module.spec.key.name.as_str(),
                    "intrinsic.db" | "intrinsic.taxonomyTest"
                ) {
                    continue;
                }
                let Some(standard_spec) = standard_specs
                    .iter()
                    .find(|spec| spec.key.name == module.spec.key.name)
                else {
                    return Err(format!(
                        "test host does not recognize host module '{}'",
                        module.spec.key.name
                    ));
                };
                standard_modules.push(crate::module_graph::HostModule {
                    id: module.id,
                    spec: standard_spec.clone(),
                });
            }
            self.standard.link(&standard_modules, types)?;
            if self.query.is_some()
                && self.route_module.is_some()
                && self.compile_routes.is_some()
                && self.resolve_route.is_some()
                && self.http_module.is_some()
                && self.serve_http.is_some()
            {
                Ok(())
            } else {
                Err("taxonomy-handler test host ABI is incomplete".to_owned())
            }
        }

        fn call(
            &mut self,
            function: ResolvedValue,
            arguments: &[RuntimeValue],
            tasks: &mut HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                return Err("unexpected taxonomy-handler host callable".to_owned());
            };
            let identity = (id.module().index(), id.ordinal());
            if Some(id.module().index()) == self.http_module
                && Some(id.ordinal()) == self.serve_http
            {
                let [
                    RuntimeValue::Struct { .. },
                    callback @ (RuntimeValue::Function(_) | RuntimeValue::Closure(_)),
                ] = arguments
                else {
                    return Err("serveHttp expects ServerConfig and a handler".to_owned());
                };
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create server task: {error:?}"))?;
                self.callback = Some(
                    tasks
                        .retain_callback(callback)
                        .map_err(|error| format!("could not retain request handler: {error:?}"))?,
                );
                self.server_task = Some(task);
                return Ok(RuntimeValue::Task(task));
            }
            if Some(identity) == self.make_bytes {
                let [RuntimeValue::String(value)] = arguments else {
                    return Err("makeBytes expects one String".to_owned());
                };
                return Ok(RuntimeValue::Bytes(bytes::Bytes::copy_from_slice(
                    value.as_bytes(),
                )));
            }
            if Some(identity) == self.observe_response {
                let [RuntimeValue::Struct { fields, .. }] = arguments else {
                    return Err("observeResponse expects one Response".to_owned());
                };
                let status = fields
                    .iter()
                    .find(|(name, _)| name == "status")
                    .and_then(|(_, value)| match value {
                        RuntimeValue::Integer(status) => Some(*status),
                        _ => None,
                    })
                    .ok_or_else(|| "Response status is missing".to_owned())?;
                let body = fields
                    .iter()
                    .find(|(name, _)| name == "body")
                    .and_then(|(_, value)| match value {
                        RuntimeValue::String(body) => Some(body.to_string()),
                        _ => None,
                    })
                    .ok_or_else(|| "Response body is missing".to_owned())?;
                self.response_statuses.push(status);
                self.response_bodies.push(body);
                return Ok(RuntimeValue::Integer(status));
            }
            if Some(identity) == self.query || Some(identity) == self.query_or_null {
                let [
                    RuntimeValue::Struct { fields, .. },
                    RuntimeValue::String(sql),
                    RuntimeValue::Array(_),
                ] = arguments
                else {
                    return Err("queryDatabase arguments are malformed".to_owned());
                };
                let token = fields
                    .iter()
                    .find(|(name, _)| name == "token")
                    .and_then(|(_, value)| match value {
                        RuntimeValue::Integer(token) => Some(*token),
                        _ => None,
                    })
                    .ok_or_else(|| "Database token is missing".to_owned())?;
                self.database_tokens.push(token);
                self.queries.push(sql.to_string());
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create query task: {error:?}"))?;
                if self.suspend_database_queries {
                    if self.pending_database_task.is_some() {
                        return Err("a database query is already awaiting completion".to_owned());
                    }
                    self.pending_database_task = Some(task);
                } else {
                    tasks
                        .settle_created_task(task, Ok(RuntimeValue::Array(Arc::new(Vec::new()))))
                        .map_err(|error| format!("could not settle query task: {error:?}"))?;
                }
                return Ok(RuntimeValue::Task(task));
            }
            if self.route_module == Some(id.module().index()) {
                let result = self.standard.call(
                    ResolvedValue::Module(ModuleBinding::HostFunction(id)),
                    arguments,
                    tasks,
                )?;
                if self.compile_routes == Some(id.ordinal())
                    && let [RuntimeValue::Array(methods), RuntimeValue::Array(patterns)] =
                        arguments
                    && methods.first().is_some_and(|method| {
                        !matches!(method, RuntimeValue::String(value) if value.as_ref() == "*")
                    })
                {
                    self.route_methods = methods
                        .iter()
                        .filter_map(|value| match value {
                            RuntimeValue::String(value) => Some(value.to_string()),
                            _ => None,
                        })
                        .collect();
                    self.route_patterns = patterns
                        .iter()
                        .filter_map(|value| match value {
                            RuntimeValue::String(value) => Some(value.to_string()),
                            _ => None,
                        })
                        .collect();
                }
                return Ok(result);
            }
            self.standard.call(function, arguments, tasks)
        }

        fn wait_for_event(
            &mut self,
            _timeout: std::time::Duration,
        ) -> Result<HostEventPoll, String> {
            if self.callback_count
                >= crate::native_baseline::NATIVE_BASELINE_PROMOTION_THRESHOLD as usize + 1
                && self.callback_count < self.callback_limit
            {
                crate::native_baseline::wait_for_catalog_workers_for_test();
            }
            if let Some(task) = self.pending_database_task.take() {
                self.database_query_completions += 1;
                return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                    HostTaskCompletion {
                        task,
                        outcome: Ok(HostValue::Array(Vec::new())),
                    },
                )));
            }
            if self.callback_response.is_some() && self.callback_count < self.callback_limit {
                self.callback_response = None;
            }
            if self.callback_count < self.callback_limit && self.callback_response.is_none() {
                self.callback_sent = true;
                self.callback_count += 1;
                return Ok(HostEventPoll::Event(HostEvent::Callback(
                    HostCallbackInvocation {
                        request: HostCallbackId(23),
                        callback: self
                            .callback
                            .ok_or_else(|| "serveHttp did not retain its handler".to_owned())?,
                        arguments: vec![HostValue::Struct {
                            nominal: ExternalNominalType {
                                module: "std.http".to_owned(),
                                name: "Request".to_owned(),
                            },
                            fields: vec![
                                ("method".to_owned(), HostValue::String(Arc::from("GET"))),
                                (
                                    "path".to_owned(),
                                    HostValue::String(Arc::from(self.request_path.as_str())),
                                ),
                                ("query".to_owned(), HostValue::String(Arc::from(""))),
                                ("headers".to_owned(), HostValue::Array(Vec::new())),
                                ("body".to_owned(), HostValue::String(Arc::from(""))),
                                (
                                    "bodyBytes".to_owned(),
                                    HostValue::Bytes(bytes::Bytes::new()),
                                ),
                                ("multipartParts".to_owned(), HostValue::Array(Vec::new())),
                                ("multipartError".to_owned(), HostValue::Null),
                                (
                                    "remoteAddress".to_owned(),
                                    HostValue::String(Arc::from("127.0.0.1")),
                                ),
                                ("isSecure".to_owned(), HostValue::Boolean(false)),
                            ],
                        }],
                    },
                )));
            }
            if self.callback_response.is_some() && !self.callback_released {
                self.callback_released = true;
                return Ok(HostEventPoll::Event(HostEvent::CallbackRelease(
                    self.callback
                        .ok_or_else(|| "serveHttp callback handle is missing".to_owned())?,
                )));
            }
            if self.callback_released && !self.server_completion_sent {
                self.server_completion_sent = true;
                return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                    HostTaskCompletion {
                        task: self
                            .server_task
                            .ok_or_else(|| "serveHttp did not create a server task".to_owned())?,
                        outcome: Ok(HostValue::Null),
                    },
                )));
            }
            Ok(HostEventPoll::TimedOut)
        }

        fn complete_callback(
            &mut self,
            request: HostCallbackId,
            outcome: Result<RuntimeValue, String>,
        ) -> Result<(), String> {
            if request != HostCallbackId(23) {
                return Err("unexpected taxonomy HTTP callback request ID".to_owned());
            }
            self.callback_response = Some(outcome?);
            Ok(())
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    struct NoCallVjBlogHost;

    #[cfg(feature = "solution-native-baseline")]
    impl HostFunctions for NoCallVjBlogHost {
        fn link(
            &mut self,
            _modules: &[crate::module_graph::HostModule],
            _types: &crate::types::TypeStore,
        ) -> Result<(), String> {
            Ok(())
        }

        fn call(
            &mut self,
            _function: ResolvedValue,
            _arguments: &[RuntimeValue],
            _tasks: &mut HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            Err("route-construction module must not call a host function".to_owned())
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    fn run_interpreter_and_native_entry(package: &TempPackage) -> (RuntimeValue, RuntimeValue) {
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let native =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, false)
                .expect("Cranelift entry succeeds");
        (interpreted, native)
    }

    #[cfg(feature = "solution-native-baseline")]
    fn run_interpreter_and_native_workspace_entry(
        entry_source: &Path,
    ) -> (RuntimeValue, RuntimeValue) {
        let stdlib = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let resolver = PackageResolver::load(entry_source, stdlib, vjblog_workspace_host_modules())
            .expect("workspace package graph resolves");
        let session = CompilationSession::load(entry_source, &VjSourceParser, &resolver)
            .expect("workspace package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("workspace checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("workspace entry exists");
        let cfg = checked.lower_typed_cfg().expect("workspace CFG lowers");

        let interpreted = {
            let mut host = NoCallVjBlogHost;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let native =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoCallVjBlogHost, false)
                .expect("Cranelift entry succeeds");
        (interpreted, native)
    }

    #[cfg(feature = "solution-native-baseline")]
    fn run_interpreter_and_native_workspace_entry_with_hosts(
        entry_source: &Path,
        stdlib_root: &Path,
        modules: Vec<HostModuleSpec>,
        interpreter_host: &mut dyn HostFunctions,
        native_host: &mut dyn HostFunctions,
    ) -> (RuntimeValue, RuntimeValue) {
        let (interpreted, native, _, _, _, _, _, _) =
            run_interpreter_and_native_workspace_entry_with_hosts_and_native_task_count(
                entry_source,
                stdlib_root,
                modules,
                interpreter_host,
                native_host,
            );
        (interpreted, native)
    }

    #[cfg(feature = "solution-native-baseline")]
    fn run_interpreter_and_native_workspace_entry_with_hosts_and_native_task_count(
        entry_source: &Path,
        stdlib_root: &Path,
        modules: Vec<HostModuleSpec>,
        interpreter_host: &mut dyn HostFunctions,
        native_host: &mut dyn HostFunctions,
    ) -> (
        RuntimeValue,
        RuntimeValue,
        usize,
        u64,
        bool,
        u64,
        bool,
        bool,
    ) {
        use crate::execution_backend::{ExecutionBackend, ExecutionSession};

        let resolver = PackageResolver::load(entry_source, stdlib_root, modules)
            .expect("workspace package graph resolves");
        let session = CompilationSession::load(entry_source, &VjSourceParser, &resolver)
            .expect("workspace package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("workspace checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("workspace entry exists");
        let cfg = checked.lower_typed_cfg().expect("workspace CFG lowers");

        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, interpreter_host)
                .expect("interpreter links host ABI");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_session = backend
            .create_session(&cfg, native_host)
            .expect("Cranelift session starts");
        let native = native_session
            .run_application(entry, true)
            .expect("Cranelift async entry completes");
        let native_task_entry_count = native_session.native_task_entry_count();
        #[cfg(feature = "execution-diagnostics")]
        let native_task_steps = native_session.native_task_step_count();
        #[cfg(not(feature = "execution-diagnostics"))]
        let native_task_steps = 0;
        #[cfg(not(feature = "execution-diagnostics"))]
        let _ = native_task_steps;
        #[cfg(feature = "execution-diagnostics")]
        let native_task_suspensions = native_session.native_task_suspension_count();
        #[cfg(not(feature = "execution-diagnostics"))]
        let native_task_suspensions = 0;
        #[cfg(not(feature = "execution-diagnostics"))]
        let _ = native_task_suspensions;
        let native_task_entries_have_live_owner =
            native_session.native_task_entries_have_live_owner();
        let owner = native_session
            .compilation_owner_for_test(entry)
            .expect("native session retains its compilation owner");
        drop(native_session);
        let owner_retired_after_session = owner.retired_for_test();
        let owner_rejects_dispatch_after_retirement =
            matches!(owner.ensure_declaration_compiled(&cfg, entry), Ok(None));
        (
            interpreted,
            native,
            native_task_entry_count,
            native_task_steps,
            native_task_entries_have_live_owner,
            native_task_suspensions,
            owner_retired_after_session,
            owner_rejects_dispatch_after_retirement,
        )
    }

    #[cfg(feature = "solution-native-baseline")]
    fn run_interpreter_and_native_entry_with_host(
        package: &TempPackage,
        host_modules: Vec<HostModuleSpec>,
        prelude: &PreludeSymbols,
        interpreter_host: &mut dyn HostFunctions,
        native_host: &mut dyn HostFunctions,
    ) -> (RuntimeValue, RuntimeValue) {
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), host_modules)
            .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, prelude).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, interpreter_host)
                .expect("interpreter links host ABI");
            interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let native = crate::execution_backend::execute_entry(&cfg, entry, native_host, false)
            .expect("Cranelift entry links host ABI and succeeds");
        (interpreted, native)
    }

    #[test]
    fn startup_trace_budget_is_hard_and_auditable() {
        crate::isolate_test!(
            startup_trace_budget_is_hard_and_auditable,
            __isolated_body_startup_trace_budget_is_hard_and_auditable
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_startup_trace_budget_is_hard_and_auditable() {
        // Startup diagnostics are process-wide output. Prove the owner itself
        // stops before the configured budget rather than relying on a worker
        // duration or an external cleanup job.
        let path = std::env::temp_dir().join(format!(
            "vj-startup-trace-budget-{}-{}.jsonl",
            std::process::id(),
            NEXT_ARTIFACT_TEMP.fetch_add(1, Ordering::Relaxed)
        ));
        let file = fs::OpenOptions::new()
            .create(true)
            .truncate(true)
            .write(true)
            .open(&path)
            .unwrap();
        let now = std::time::Instant::now();
        let mut trace = StartupTrace {
            file: Some(file),
            started: Some(now),
            previous: Some(now),
            max_bytes: 2048,
            max_events: 1000,
            bytes_written: 0,
            events_written: 0,
            truncated: false,
            truncation_recorded: false,
        };
        for index in 0..1000 {
            trace.record(
                &format!("long.running.phase.{index}"),
                ",\"detail\":\"bounded\"",
            );
        }
        drop(trace);
        let bytes = fs::read(&path).unwrap();
        assert!(
            bytes.len() <= 2048,
            "trace exceeded hard budget: {}",
            bytes.len()
        );
        let text = String::from_utf8(bytes).unwrap();
        assert!(text.contains("\"phase\":\"trace.truncated\""));
        assert_eq!(text.matches("trace.truncated").count(), 1);
        let _ = fs::remove_file(path);
    }

    #[test]
    fn runs_entry_only_after_whole_program_check_and_cfg_lowering() {
        crate::isolate_test!(
            runs_entry_only_after_whole_program_check_and_cfg_lowering,
            __isolated_body_runs_entry_only_after_whole_program_check_and_cfg_lowering
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_runs_entry_only_after_whole_program_check_and_cfg_lowering() {
        let package = TempPackage::new(
            "func main() -> int { return 6 * 7; } func unused() { missingName(); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::Semantic(_))));
    }

    #[test]
    fn executes_a_fully_checked_entry_through_the_product_pipeline() {
        crate::isolate_test!(
            executes_a_fully_checked_entry_through_the_product_pipeline,
            __isolated_body_executes_a_fully_checked_entry_through_the_product_pipeline
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executes_a_fully_checked_entry_through_the_product_pipeline() {
        let package = TempPackage::new("func main() -> int { return 6 * 7; }");
        let result = run_hostless_entry(package.entry(), package.stdlib()).unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_compound_integer_assignments_match_the_interpreter() {
        crate::isolate_test!(
            native_compound_integer_assignments_match_the_interpreter,
            __isolated_body_native_compound_integer_assignments_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_compound_integer_assignments_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { mut value = 8; value += 7; value -= 3; value *= 2; value /= 3; value %= 5; return value; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(3));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_compound_array_element_assignments_match_the_interpreter() {
        crate::isolate_test!(
            native_compound_array_element_assignments_match_the_interpreter,
            __isolated_body_native_compound_array_element_assignments_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_compound_array_element_assignments_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { mut values: [int] = [8]; values[0] += 7; values[0] -= 3; values[0] *= 2; values[0] /= 3; values[0] %= 5; return values[0]; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(3));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_compound_array_assignment_preserves_copied_value() {
        crate::isolate_test!(
            native_compound_array_assignment_preserves_copied_value,
            __isolated_body_native_compound_array_assignment_preserves_copied_value
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_compound_array_assignment_preserves_copied_value() {
        let package = TempPackage::new(
            "func main() -> int { mut values: [int] = [8]; let previous = values; values[0] += 7; return previous[0] * 100 + values[0]; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(815));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_compound_struct_field_assignments_match_the_interpreter() {
        crate::isolate_test!(
            native_compound_struct_field_assignments_match_the_interpreter,
            __isolated_body_native_compound_struct_field_assignments_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_prefix_increment_decrement_match_the_interpreter() {
        crate::isolate_test!(
            native_prefix_increment_decrement_match_the_interpreter,
            __isolated_body_native_prefix_increment_decrement_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_prefix_increment_decrement_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let mut value = 3; let after_increment = ++value; let after_decrement = --value; return after_increment * 10 + after_decrement; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(43));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_postfix_increment_decrement_match_the_interpreter() {
        crate::isolate_test!(
            native_postfix_increment_decrement_match_the_interpreter,
            __isolated_body_native_postfix_increment_decrement_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_postfix_increment_decrement_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let mut value = 3; let before_increment = value++; let before_decrement = value--; return before_increment * 10 + before_decrement; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(34));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_array_element_increment_decrement_match_the_interpreter() {
        crate::isolate_test!(
            native_array_element_increment_decrement_match_the_interpreter,
            __isolated_body_native_array_element_increment_decrement_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_array_element_increment_decrement_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let mut values: [int] = [3]; let beforeIncrement = values[0]++; let afterIncrement = ++values[0]; let beforeDecrement = values[0]--; let afterDecrement = --values[0]; return beforeIncrement * 1000 + afterIncrement * 100 + beforeDecrement * 10 + afterDecrement; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(3553));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_struct_field_increment_decrement_match_the_interpreter() {
        crate::isolate_test!(
            native_struct_field_increment_decrement_match_the_interpreter,
            __isolated_body_native_struct_field_increment_decrement_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_struct_field_increment_decrement_match_the_interpreter() {
        let package = TempPackage::new(
            "struct Box { value: int } func main() -> int { let mut box = Box { value: 3 }; let beforeIncrement = box.value++; let afterIncrement = ++box.value; let beforeDecrement = box.value--; let afterDecrement = --box.value; return beforeIncrement * 1000 + afterIncrement * 100 + beforeDecrement * 10 + afterDecrement; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(3553));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_projected_place_updates_preserve_copied_value() {
        crate::isolate_test!(
            native_nested_projected_place_updates_preserve_copied_value,
            __isolated_body_native_nested_projected_place_updates_preserve_copied_value
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_projected_place_updates_preserve_copied_value() {
        let package = TempPackage::new(
            "struct Leaf { value: int } struct Branch { leaves: [Leaf] } struct Root { branch: Branch } func main() -> int { let mut root = Root { branch: Branch { leaves: [Leaf { value: 3 }] } }; let snapshot = root; let chooseLeaf: func() -> int = () => { root = Root { branch: Branch { leaves: [Leaf { value: 8 }] } }; return 0; }; let oldValue = root.branch.leaves[chooseLeaf()].value++; root.branch.leaves[0].value += 4; let newValue = ++root.branch.leaves[0].value; let replaceRoot: func() -> int = () => { root = Root { branch: Branch { leaves: [Leaf { value: 20 }] } }; return 30; }; root.branch.leaves[0].value = replaceRoot(); return snapshot.branch.leaves[0].value * 100000 + oldValue * 1000 + newValue * 10 + root.branch.leaves[0].value; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(308170));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_float_increment_decrement_match_the_interpreter() {
        crate::isolate_test!(
            native_float_increment_decrement_match_the_interpreter,
            __isolated_body_native_float_increment_decrement_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_float_increment_decrement_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let mut value = 1.5; let old_increment = value++; let new_increment = ++value; let old_decrement = value--; let new_decrement = --value; if old_increment == 1.5 && new_increment == 3.5 && old_decrement == 3.5 && new_decrement == 1.5 && value == 1.5 { return 1; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_float_compound_assignments_match_the_interpreter() {
        crate::isolate_test!(
            native_float_compound_assignments_match_the_interpreter,
            __isolated_body_native_float_compound_assignments_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_float_compound_assignments_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let mut value = 2.0; value += 0.5; value -= 0.5; value *= 3.0; value /= 2.0; if value == 3.0 { return 1; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_float_comparisons_match_the_interpreter() {
        crate::isolate_test!(
            native_float_comparisons_match_the_interpreter,
            __isolated_body_native_float_comparisons_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_float_comparisons_match_the_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let a = 1.5; let b = 2.5; let nan = 0.0 / 0.0; if a == a && a != b && a < b && b > a && a <= a && b >= a && nan != nan && !(nan < a) && !(nan > a) && !(nan <= a) && !(nan >= a) { return 1; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_compound_struct_field_assignments_match_the_interpreter() {
        let package = TempPackage::new(
            "struct Box { value: int } func main() -> int { let mut box = Box { value: 20 }; box.value += 4; box.value -= 2; box.value *= 2; box.value /= 4; box.value %= 5; return box.value; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_generic_struct_field_updates_match_the_interpreter() {
        crate::isolate_test!(
            native_generic_struct_field_updates_match_the_interpreter,
            __isolated_body_native_generic_struct_field_updates_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_struct_field_indices_preserve_initializer_evaluation_order() {
        crate::isolate_test!(
            native_struct_field_indices_preserve_initializer_evaluation_order,
            __isolated_body_native_struct_field_indices_preserve_initializer_evaluation_order
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_struct_field_indices_preserve_initializer_evaluation_order() {
        let package = TempPackage::new(
            "struct Pair { first: int, second: int } var order: int = 0; func next(value: int) -> int { order = order * 10 + value; return value; } func main() -> int { let pair = Pair { second: next(2), first: next(1) }; return pair.first * 1000 + pair.second * 100 + order; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1221));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_generic_struct_field_updates_match_the_interpreter() {
        let package = TempPackage::new(
            "struct Box<T> { value: T } func main() -> int { let mut intBox: Box<int> = Box { value: 40 }; let stringBox: Box<string> = Box { value: \"keep\" }; intBox.value = 45; intBox.value -= 3; if stringBox.value == \"keep\" { return intBox.value; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(native, interpreted);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_shared_cell_struct_field_assignment_matches_the_interpreter() {
        crate::isolate_test!(
            native_shared_cell_struct_field_assignment_matches_the_interpreter,
            __isolated_body_native_shared_cell_struct_field_assignment_matches_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_shared_cell_struct_field_assignment_matches_the_interpreter() {
        let package = TempPackage::new(
            "struct CounterState { count: int } func main() -> int { let mut state = CounterState { count: 10 }; let update: func(int) -> int = (amount: int) => { state.count = state.count + amount; return state.count; }; let first = update(3); let second = update(4); return first * 100 + second; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1317));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_shared_cell_generic_struct_field_assignment_matches_the_interpreter() {
        crate::isolate_test!(
            native_shared_cell_generic_struct_field_assignment_matches_the_interpreter,
            __isolated_body_native_shared_cell_generic_struct_field_assignment_matches_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_shared_cell_generic_struct_field_assignment_matches_the_interpreter()
    {
        let package = TempPackage::new(
            "struct Box<T> { value: T } func main() -> int { let mut box: Box<int> = Box { value: 10 }; let update: func(int) -> int = (amount: int) => { box.value = box.value + amount; return box.value; }; let first = update(3); let second = update(4); return first * 100 + second; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1317));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_recursion_enforces_the_interpreter_activation_limit() {
        crate::isolate_test!(
            native_recursion_enforces_the_interpreter_activation_limit,
            __isolated_body_native_recursion_enforces_the_interpreter_activation_limit
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_recursion_enforces_the_interpreter_activation_limit() {
        let package = TempPackage::new(
            "func descend() -> int { return descend(); } func main() -> int { return descend(); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: crate::execution::RuntimeErrorKind::RecursionLimit,
                ..
            }))
        ));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_mutable_module_global_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_mutable_module_global_matches_interpreter_across_invocations,
            __isolated_body_native_mutable_module_global_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_mutable_module_global_matches_interpreter_across_invocations() {
        let package = TempPackage::new(
            "var counter: int = 40; func main() -> int { counter += 1; return counter; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        assert_eq!(
            interpreter_results,
            [RuntimeValue::Integer(41), RuntimeValue::Integer(42)]
        );
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_global_struct_field_place_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_global_struct_field_place_matches_interpreter_across_invocations,
            __isolated_body_native_global_struct_field_place_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_global_struct_field_place_matches_interpreter_across_invocations() {
        let package = TempPackage::new(
            "struct Counter { value: int } var counter: Counter = Counter { value: 40 }; func bump() -> int { counter.value += 1; return 1; } func main() -> int { counter.value += bump(); return counter.value; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        assert_eq!(
            interpreter_results,
            [RuntimeValue::Integer(42), RuntimeValue::Integer(44)]
        );
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_global_array_element_place_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_global_array_element_place_matches_interpreter_across_invocations,
            __isolated_body_native_global_array_element_place_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_global_array_element_place_matches_interpreter_across_invocations() {
        let source = include_str!(
            "../../../docs/plan/evidence/runtime-backend-validation/rust-global-array-place-arm64-20261126-r1/input.vj"
        );
        let package = TempPackage::new(source);
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        assert_eq!(
            interpreter_results,
            [RuntimeValue::Integer(42), RuntimeValue::Integer(44)]
        );
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_mutable_global_string_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_mutable_global_string_matches_interpreter_across_invocations,
            __isolated_body_native_mutable_global_string_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_mutable_global_string_matches_interpreter_across_invocations() {
        let source = include_str!(
            "../../../docs/plan/evidence/runtime-backend-validation/rust-global-string-storage-arm64-20261126-r1/input.vj"
        );
        let package = TempPackage::new(source);
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        let expected = [RuntimeValue::Integer(1), RuntimeValue::Integer(2)];
        assert_eq!(interpreter_results, expected);
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_mutable_global_bytes_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_mutable_global_bytes_matches_interpreter_across_invocations,
            __isolated_body_native_mutable_global_bytes_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_mutable_global_bytes_matches_interpreter_across_invocations() {
        fn bytes_module_spec() -> crate::module_graph::HostModuleSpec {
            crate::module_graph::HostModuleSpec {
                key: crate::module_graph::HostModuleKey {
                    name: "intrinsic.testBytes".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![
                    crate::module_graph::HostFunctionSpec {
                        name: "fromString".to_owned(),
                        signature: crate::types::ExternalFunctionSignature {
                            parameters: vec![crate::types::ExternalType::Builtin(
                                BuiltinType::String,
                            )],
                            result: crate::types::ExternalType::Builtin(BuiltinType::Bytes),
                        },
                    },
                    crate::module_graph::HostFunctionSpec {
                        name: "length".to_owned(),
                        signature: crate::types::ExternalFunctionSignature {
                            parameters: vec![crate::types::ExternalType::Builtin(
                                BuiltinType::Bytes,
                            )],
                            result: crate::types::ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                ],
            }
        }

        #[derive(Default)]
        struct BytesHost {
            module: Option<usize>,
        }

        impl HostFunctions for BytesHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                let expected = bytes_module_spec();
                self.module = modules
                    .iter()
                    .find(|module| module.spec == expected)
                    .map(|module| module.id.index());
                self.module
                    .map(|_| ())
                    .ok_or_else(|| "Bytes test host ABI is incomplete".to_owned())
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected Bytes test host callable".to_owned());
                };
                if Some(id.module().index()) != self.module {
                    return Err("unexpected Bytes test host module".to_owned());
                }
                match id.ordinal() {
                    0 => {
                        let [RuntimeValue::String(value)] = arguments else {
                            return Err("fromString expects one String".to_owned());
                        };
                        Ok(RuntimeValue::Bytes(bytes::Bytes::copy_from_slice(
                            value.as_bytes(),
                        )))
                    }
                    1 => {
                        let [RuntimeValue::Bytes(value)] = arguments else {
                            return Err("length expects one Bytes value".to_owned());
                        };
                        Ok(RuntimeValue::Integer(value.len() as i64))
                    }
                    _ => Err("unexpected Bytes test host function".to_owned()),
                }
            }
        }

        let source = include_str!(
            "../../../docs/plan/evidence/runtime-backend-validation/rust-global-bytes-storage-arm64-20261126-r1/input.vj"
        );
        let package = TempPackage::new(source);
        fs::write(
            package.stdlib().join("testBytes.vj"),
            "import { fromString as runtimeFromString, length as runtimeLength } from \"intrinsic.testBytes\"; export func makeBytes(value: string) -> Bytes { return runtimeFromString(value); } export func byteLength(value: Bytes) -> int { return runtimeLength(value); }",
        )
        .expect("test Bytes module is written");
        let mut host_modules = crate::host::modules();
        host_modules.push(bytes_module_spec());
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), host_modules)
            .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = BytesHost::default();
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = BytesHost::default();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        let expected = [RuntimeValue::Integer(1), RuntimeValue::Integer(2)];
        assert_eq!(interpreter_results, expected);
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_mutable_global_optional_string_matches_interpreter_across_invocations() {
        crate::isolate_test!(
            native_mutable_global_optional_string_matches_interpreter_across_invocations,
            __isolated_body_native_mutable_global_optional_string_matches_interpreter_across_invocations
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_mutable_global_optional_string_matches_interpreter_across_invocations()
     {
        let source = include_str!(
            "../../../docs/plan/evidence/runtime-backend-validation/rust-global-optional-string-arm64-20261126-r1/input.vj"
        );
        let package = TempPackage::new(source);
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreter_results = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            [
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("first interpreter call"),
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("second interpreter call"),
            ]
        };

        let native_results = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            [
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("first native call"),
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    false,
                )
                .expect("second native call"),
            ]
        };

        let expected = [RuntimeValue::Integer(1), RuntimeValue::Integer(2)];
        assert_eq!(interpreter_results, expected);
        assert_eq!(native_results, interpreter_results);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_recursion_error_matches_interpreter_and_session_recovers() {
        crate::isolate_test!(
            native_recursion_error_matches_interpreter_and_session_recovers,
            __isolated_body_native_recursion_error_matches_interpreter_and_session_recovers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_recursion_error_matches_interpreter_and_session_recovers() {
        let package = TempPackage::new(
            "func descend() -> int { return descend(); } func main() -> int { return descend(); } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("checked entry exists");
        let safe = symbols.declaration("safe").expect("safe function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let (interpreter_error, interpreter_safe) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let error = interpreter
                .run_entry(main, Vec::new())
                .expect_err("recursive entry exceeds the shared activation limit");
            let safe_result = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after recursion failure");
            (error.kind, safe_result)
        };

        let (native_error, native_safe) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect_err("native recursion exceeds the shared activation limit");
            let safe_result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after recursion failure");
            (error.kind, safe_result)
        };

        assert!(matches!(
            interpreter_error,
            RuntimeErrorKind::RecursionLimit
        ));
        assert!(matches!(native_error, RuntimeErrorKind::RecursionLimit));
        assert_eq!(interpreter_safe, RuntimeValue::Integer(7));
        assert_eq!(native_safe, interpreter_safe);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_defer_cleanup_matches_interpreter_for_scope_exit_return_and_loop_transfer() {
        crate::isolate_test!(
            native_defer_cleanup_matches_interpreter_for_scope_exit_return_and_loop_transfer,
            __isolated_body_native_defer_cleanup_matches_interpreter_for_scope_exit_return_and_loop_transfer
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_defer_cleanup_matches_interpreter_for_scope_exit_return_and_loop_transfer()
     {
        let package = TempPackage::new(
            "func scopeExitValue() -> int { let mut value = 0; { defer { value = value * 10 + 1; } defer { value = value * 10 + 2; } } return value; } func returnValueCleanup() -> int { let mut value = 7; defer { value = 99; } return value; } func loopCleanup() -> int { let mut counterValue = 0; let mut cleanupCount = 0; while counterValue < 4 { counterValue = counterValue + 1; { defer { cleanupCount = cleanupCount + 1; } if counterValue == 2 { continue; } if counterValue == 3 { break; } } } return cleanupCount * 10 + counterValue; } func main() -> int { return scopeExitValue() * 100 + returnValueCleanup() * 10 + loopCleanup(); }",
        );
        let mut interpreter_host = NoHostFunctions;
        let mut native_host = NoHostFunctions;
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            Vec::new(),
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, RuntimeValue::Integer(2203));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_language_throw_matches_interpreter_and_session_recovers() {
        crate::isolate_test!(
            native_language_throw_matches_interpreter_and_session_recovers,
            __isolated_body_native_language_throw_matches_interpreter_and_session_recovers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_language_throw_matches_interpreter_and_session_recovers() {
        let package = TempPackage::new(
            "func fail() -> int { throw \"expected failure\"; return 0; } func main() -> int { return fail(); } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("checked entry exists");
        let safe = symbols
            .declaration("safe")
            .expect("checked recovery function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let (interpreter_error, interpreter_safe) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let error = interpreter
                .run_entry(main, Vec::new())
                .expect_err("language throw fails the current entry");
            let safe_result = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after language failure");
            (error.kind, safe_result)
        };

        let (native_error, native_safe) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect_err("native language throw fails the current entry");
            let safe_result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after language failure");
            (error.kind, safe_result)
        };

        assert_eq!(interpreter_error, RuntimeErrorKind::LanguageThrow);
        assert_eq!(native_error, interpreter_error);
        assert_eq!(interpreter_safe, RuntimeValue::Integer(7));
        assert_eq!(native_safe, interpreter_safe);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_baseline_resolves_a_function_value_through_a_local_slot() {
        crate::isolate_test!(
            native_baseline_resolves_a_function_value_through_a_local_slot,
            __isolated_body_native_baseline_resolves_a_function_value_through_a_local_slot
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_baseline_propagates_callable_parameters_into_closure_captures() {
        crate::isolate_test!(
            native_baseline_propagates_callable_parameters_into_closure_captures,
            __isolated_body_native_baseline_propagates_callable_parameters_into_closure_captures
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_baseline_resolves_middleware_handler_call_targets() {
        crate::isolate_test!(
            native_baseline_resolves_middleware_handler_call_targets,
            __isolated_body_native_baseline_resolves_middleware_handler_call_targets
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_baseline_propagates_callable_parameters_into_closure_captures() {
        let package = TempPackage::new(
            "type Callback = func(int) -> int; func addOne(value: int) -> int { return value + 1; } func wrap(callback: Callback) -> Callback { return (value: int) => callback(value); } func main() -> int { let wrapped = wrap(addOne); return wrapped(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_call_forwards_callable_capture_from_returned_closure() {
        crate::isolate_test!(
            native_async_call_forwards_callable_capture_from_returned_closure,
            __isolated_body_native_async_call_forwards_callable_capture_from_returned_closure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_call_forwards_callable_capture_from_returned_closure() {
        let package = TempPackage::new(
            "type Handler = func(int) -> Task<int>; type Middleware = func(Handler) -> Handler; async func apply(next: Handler, value: int) -> int { return await next(value); } func wrap(next: Handler) -> Handler { return (value: int) => apply(next, value); } func apiPolicies() -> Middleware { return (next: Handler) => wrap(next); } async func add(value: int, offset: int) -> int { return value + offset; } func makeHandler(offset: int) -> Handler { return (value: int) => add(value, offset); } func compose(handler: Handler, middleware: [Middleware]) -> Handler { mut composed = handler; mut index = middleware.length; while index > 0 { index = index - 1; composed = middleware[index](composed); } return composed; } async func main() -> int { let middleware: [Middleware] = [apiPolicies()]; let handler = compose(makeHandler(10), middleware); return await handler(32); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, true)
                .expect("Cranelift async entry completes");
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_baseline_resolves_middleware_handler_call_targets() {
        let package = TempPackage::new(
            r#"
type Handler = func(int) -> int
type Middleware = func(Handler) -> Handler

func addOne(value: int) -> int { return value + 1; }

func handle(next: Handler, secured: Handler, value: int) -> int {
    return next(value)
}

func wrap(next: Handler, policy: Middleware) -> Handler {
    let secured = policy(next)
    return (value: int) => handle(next, secured, value)
}

func webIngress(policy: Middleware) -> Middleware {
    return (next: Handler) => wrap(next, policy)
}

func compose(handler: Handler, middleware: [Middleware]) -> Handler {
    mut composed = handler
    mut index = middleware.length
    while index > 0 {
        index = index - 1
        composed = middleware[index](composed)
    }
    return composed
}

func main() -> int {
    let middleware: [Middleware] = [webIngress((next: Handler) => next)]
    let handler = compose(addOne, middleware)
    return handler(41)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_real_vjblog_web_ingress_handler_parameter() {
        crate::isolate_test!(
            native_backend_dispatches_real_vjblog_web_ingress_handler_parameter,
            __isolated_body_native_backend_dispatches_real_vjblog_web_ingress_handler_parameter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_preserves_vjblog_policy_headers_through_repeated_aggregate_updates() {
        crate::isolate_test!(
            native_backend_preserves_vjblog_policy_headers_through_repeated_aggregate_updates,
            __isolated_body_native_backend_preserves_vjblog_policy_headers_through_repeated_aggregate_updates
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_preserves_vjblog_policy_headers_through_web_ingress() {
        crate::isolate_test!(
            native_backend_preserves_vjblog_policy_headers_through_web_ingress,
            __isolated_body_native_backend_preserves_vjblog_policy_headers_through_web_ingress
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_preserves_vjblog_policy_headers_through_web_ingress() {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import policies from "vjblog/src/api/httpPolicies"
import web from "vjblog/src/api/webIngress"
import { Handler, Header, Request, Response } from "std.http"
import bytes from "std.bytes"

async func next(request: Request) -> Response {
    return Response {
        status: 200,
        headers: [Header { name: "content-type", value: "application/json; charset=utf-8" }],
        body: "{}",
        filePath: "",
        removeFileAfterOpen: false,
    }
}

func makeRequest() -> Request {
    return Request {
        method: "GET",
        path: "/api/posts",
        query: "",
        headers: [
            Header { name: "host", value: "localhost" },
            Header { name: "x-request-id", value: "web-ingress-policy-root-test" },
        ],
        body: "",
        bodyBytes: bytes.fromString(""),
        multipartParts: [],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
}

async func main() -> int {
    let policy = policies.apiPolicies("development", "", "", 1000)
    let ingress = web.webIngress("", "", "", "", "", policy)
    let handler = ingress(next)
    mut requestIndex = 0
    mut securityHeaderCount = 0
    while requestIndex < 40 {
        let response = await handler(makeRequest())
        for header in response.headers {
            if header.name == "x-content-type-options" && header.value == "nosniff" {
                securityHeaderCount = securityHeaderCount + 1
            }
        }
        requestIndex = requestIndex + 1
    }
    return securityHeaderCount
}
"#,
        );
        let stdlib = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let modules = vjblog_workspace_host_modules();
        let mut interpreter_host = crate::host::ProcessHost::default();
        let mut native_host = crate::host::ProcessHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &stdlib,
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, RuntimeValue::Integer(40));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_preserves_vjblog_policy_headers_through_repeated_aggregate_updates()
     {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import policies from "vjblog/src/api/httpPolicies"
import { Handler, Header, Request, Response } from "std.http"
import bytes from "std.bytes"

async func next(request: Request) -> Response {
    return Response {
        status: 200,
        headers: [Header { name: "content-type", value: "application/json; charset=utf-8" }],
        body: "{}",
        filePath: "",
        removeFileAfterOpen: false,
    }
}

func makeRequest() -> Request {
    return Request {
        method: "GET",
        path: "/api/posts",
        query: "",
        headers: [
            Header { name: "host", value: "localhost" },
            Header { name: "x-request-id", value: "policy-root-test" },
        ],
        body: "",
        bodyBytes: bytes.fromString(""),
        multipartParts: [],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
}

async func main() -> int {
    let middleware = policies.apiPolicies("development", "", "", 1000)
    let handler = middleware(next)
    mut requestIndex = 0
    mut securityHeaderCount = 0
    while requestIndex < 40 {
        let response = await handler(makeRequest())
        for header in response.headers {
            if header.name == "x-content-type-options" && header.value == "nosniff" {
                securityHeaderCount = securityHeaderCount + 1
            }
        }
        requestIndex = requestIndex + 1
    }
    return securityHeaderCount
}
"#,
        );
        let stdlib = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let modules = vjblog_workspace_host_modules();
        let mut interpreter_host = crate::host::ProcessHost::default();
        let mut native_host = crate::host::ProcessHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &stdlib,
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, RuntimeValue::Integer(40));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_real_vjblog_web_ingress_handler_parameter() {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import web from "vjblog/src/api/webIngress"
import { Handler, Header, Request, Response } from "std.http"
import bytes from "std.bytes"

async func next(request: Request) -> Response {
    return Response {
        status: 207,
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: request.path,
        filePath: "",
        removeFileAfterOpen: false,
    }
}

func makeRequest(path: string) -> Request {
    return Request {
        method: "GET",
        path: path,
        query: "",
        headers: [],
        body: "",
        bodyBytes: bytes.fromString(""),
        multipartParts: [],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
}

async func main() -> int {
    let ingress = web.webIngress("", "", "", "", "", (next: Handler) => next)
    let handler = ingress(next)
    let nextResponse = await handler(makeRequest("/media/oss/image.png"))
    let securedResponse = await handler(makeRequest("/api/health"))
    return nextResponse.status + securedResponse.status
}
"#,
        );
        let stdlib = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let modules = vjblog_workspace_host_modules();
        let mut interpreter_host = crate::host::ProcessHost::default();
        let mut native_host = crate::host::ProcessHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &stdlib,
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, RuntimeValue::Integer(414));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_baseline_resolves_a_function_value_through_a_local_slot() {
        let package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { let operation = addOne; return operation(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);

        let merged_package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { let operation = true ? addOne : addOne; return operation(41); }",
        );
        let (merged_interpreted, merged_native) = run_interpreter_and_native_entry(&merged_package);
        assert_eq!(merged_interpreted, RuntimeValue::Integer(42));
        assert_eq!(merged_native, merged_interpreted);

        let multiple_targets = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func double(value: int) -> int { return value * 2; } func main() -> int { var operation = addOne; if true { operation = double; } return operation(21); }",
        );
        let (multiple_interpreted, multiple_native) =
            run_interpreter_and_native_entry(&multiple_targets);
        assert_eq!(multiple_interpreted, RuntimeValue::Integer(42));
        assert_eq!(multiple_native, multiple_interpreted);
    }

    struct AsyncEntryHost {
        pending: Option<TaskId>,
        outcome: Option<Result<HostValue, String>>,
        provides_events: bool,
        return_invalid_value: bool,
        observed_scope: Option<CancellationScope>,
        cancel_on_wait: bool,
    }

    impl HostFunctions for AsyncEntryHost {
        fn call(
            &mut self,
            _function: ResolvedValue,
            _arguments: &[RuntimeValue],
            tasks: &mut HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            self.observed_scope = tasks.cancellation_scope();
            let task = tasks
                .create_pending_task_for_call()
                .map_err(|error| format!("could not create host task: {:?}", error.kind))?;
            self.pending = Some(task);
            Ok(RuntimeValue::Task(task))
        }

        fn wait_for_event(
            &mut self,
            _timeout: std::time::Duration,
        ) -> Result<HostEventPoll, String> {
            if self.cancel_on_wait {
                self.observed_scope
                    .as_ref()
                    .ok_or_else(|| "async root has no cancellation scope".to_owned())?
                    .cancel();
                self.cancel_on_wait = false;
                return Ok(HostEventPoll::TimedOut);
            }
            if !self.provides_events {
                return Ok(HostEventPoll::Unavailable);
            }
            let task = self
                .pending
                .take()
                .ok_or_else(|| "no host task is waiting".to_owned())?;
            let outcome = if self.return_invalid_value {
                Ok(HostValue::String(Arc::from("wrong result type")))
            } else {
                self.outcome
                    .take()
                    .ok_or_else(|| "no host task outcome is queued".to_owned())?
            };
            Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                HostTaskCompletion { task, outcome },
            )))
        }
    }

    struct DelayedAsyncEntryHost {
        inner: AsyncEntryHost,
        wait_calls: usize,
    }

    impl HostFunctions for DelayedAsyncEntryHost {
        fn call(
            &mut self,
            function: ResolvedValue,
            arguments: &[RuntimeValue],
            tasks: &mut HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            self.inner.call(function, arguments, tasks)
        }

        fn wait_for_event(
            &mut self,
            timeout: std::time::Duration,
        ) -> Result<HostEventPoll, String> {
            self.wait_calls += 1;
            std::thread::sleep(std::time::Duration::from_millis(10));
            self.inner.wait_for_event(timeout)
        }
    }

    fn async_entry_prelude() -> PreludeSymbols {
        PreludeSymbols::from_functions([(
            "fetch",
            ExternalFunctionSignature {
                parameters: Vec::new(),
                result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
            },
        )])
        .unwrap()
    }

    #[test]
    fn async_entry_dispatches_host_callback_and_returns_async_result_to_host() {
        crate::isolate_test!(
            async_entry_dispatches_host_callback_and_returns_async_result_to_host,
            __isolated_body_async_entry_dispatches_host_callback_and_returns_async_result_to_host
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_async_entry_dispatches_host_callback_and_returns_async_result_to_host() {
        struct CallbackHost {
            callback: Option<HostCallbackHandle>,
            server_task: Option<TaskId>,
            delay_task: Option<TaskId>,
            callback_result: Option<RuntimeValue>,
            calls: usize,
            callback_sent: bool,
            callback_released: bool,
            completion_sent: bool,
        }

        impl HostFunctions for CallbackHost {
            fn call(
                &mut self,
                _function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                self.calls += 1;
                if self.calls == 1 {
                    let [callback @ RuntimeValue::Closure(_)] = arguments else {
                        return Err("serve requires one VJ closure".to_owned());
                    };
                    self.callback =
                        Some(tasks.retain_callback(callback).map_err(|error| {
                            format!("could not retain callback: {:?}", error.kind)
                        })?);
                } else if !arguments.is_empty() {
                    return Err("delay takes no arguments".to_owned());
                }
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create host task: {:?}", error.kind))?;
                if self.calls == 1 {
                    self.server_task = Some(task);
                } else {
                    self.delay_task = Some(task);
                }
                Ok(RuntimeValue::Task(task))
            }

            fn wait_for_event(
                &mut self,
                _timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                if !self.callback_sent {
                    self.callback_sent = true;
                    return Ok(HostEventPoll::Event(HostEvent::Callback(
                        HostCallbackInvocation {
                            request: HostCallbackId(7),
                            callback: self.callback.unwrap(),
                            arguments: vec![HostValue::Integer(41)],
                        },
                    )));
                }
                if let Some(task) = self.delay_task.take() {
                    return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                        HostTaskCompletion {
                            task,
                            outcome: Ok(HostValue::Integer(1)),
                        },
                    )));
                }
                if self.callback_result.is_some() && !self.callback_released {
                    self.callback_released = true;
                    return Ok(HostEventPoll::Event(HostEvent::CallbackRelease(
                        self.callback.unwrap(),
                    )));
                }
                if !self.completion_sent
                    && let Some(value) = self.callback_result.take()
                {
                    self.completion_sent = true;
                    return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                        HostTaskCompletion {
                            task: self.server_task.unwrap(),
                            outcome: match value {
                                RuntimeValue::Integer(value) => Ok(HostValue::Integer(value)),
                                _ => Err("callback result was not an integer".to_owned()),
                            },
                        },
                    )));
                }
                Ok(HostEventPoll::TimedOut)
            }

            fn complete_callback(
                &mut self,
                request: HostCallbackId,
                outcome: Result<RuntimeValue, String>,
            ) -> Result<(), String> {
                if request != HostCallbackId(7) {
                    return Err("unexpected callback request ID".to_owned());
                }
                self.callback_result = Some(outcome?);
                Ok(())
            }
        }

        let package = TempPackage::new(
            "async func delay() -> int { return await pause(); } async func answer(value: int) -> int { return value + await delay(); } async func main() -> int { return await serve((value: int) => answer(value)); }",
        );
        let prelude = PreludeSymbols::from_functions([
            (
                "serve",
                ExternalFunctionSignature {
                    parameters: vec![ExternalType::Function(
                        vec![ExternalType::Builtin(BuiltinType::Int)],
                        Box::new(ExternalType::Task(Box::new(ExternalType::Builtin(
                            BuiltinType::Int,
                        )))),
                    )],
                    result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
                },
            ),
            (
                "pause",
                ExternalFunctionSignature {
                    parameters: Vec::new(),
                    result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
                },
            ),
        ])
        .unwrap();
        let mut host = CallbackHost {
            callback: None,
            server_task: None,
            delay_task: None,
            callback_result: None,
            calls: 0,
            callback_sent: false,
            callback_released: false,
            completion_sent: false,
        };
        let result =
            run_executable_entry(package.entry(), package.stdlib(), [], &prelude, &mut host)
                .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
        assert!(host.completion_sent);
    }

    #[test]
    fn executable_async_entry_waits_for_and_returns_host_task_completion() {
        crate::isolate_test!(
            executable_async_entry_waits_for_and_returns_host_task_completion,
            __isolated_body_executable_async_entry_waits_for_and_returns_host_task_completion
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_waits_for_and_returns_host_task_completion() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
        assert!(
            host.observed_scope
                .as_ref()
                .is_some_and(|scope| !scope.is_cancelled())
        );
    }

    #[test]
    fn executable_async_entry_uses_validated_artifact_on_warm_run() {
        crate::isolate_test!(
            executable_async_entry_uses_validated_artifact_on_warm_run,
            __isolated_body_executable_async_entry_uses_validated_artifact_on_warm_run
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_uses_validated_artifact_on_warm_run() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let cache = package.0.join("cache");
        let run = || {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(42))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            run_executable_entry_cached(
                package.entry(),
                package.stdlib(),
                [],
                &async_entry_prelude(),
                &mut host,
                &cache,
            )
            .unwrap()
        };

        let cold = run();
        let warm = run();
        assert_eq!(cold, RuntimeValue::Integer(42));
        assert_eq!(warm, cold);
    }

    #[test]
    fn executable_async_entry_preserves_host_task_failure() {
        crate::isolate_test!(
            executable_async_entry_preserves_host_task_failure,
            __isolated_body_executable_async_entry_preserves_host_task_failure
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_preserves_host_task_failure() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Err("remote operation failed".to_owned())),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        );
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::HostFailure(message),
                ..
            })) if message == "remote operation failed"
        ));
    }

    #[test]
    fn executable_async_entry_rejects_mistyped_owned_host_event_values() {
        crate::isolate_test!(
            executable_async_entry_rejects_mistyped_owned_host_event_values,
            __isolated_body_executable_async_entry_rejects_mistyped_owned_host_event_values
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_rejects_mistyped_owned_host_event_values() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: true,
            return_invalid_value: true,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        );
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::TaskResultTypeMismatch,
                ..
            }))
        ));
    }

    #[test]
    fn executable_async_entry_observes_root_scope_cancellation_during_wait() {
        crate::isolate_test!(
            executable_async_entry_observes_root_scope_cancellation_during_wait,
            __isolated_body_executable_async_entry_observes_root_scope_cancellation_during_wait
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_observes_root_scope_cancellation_during_wait() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: true,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        );
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::Cancelled,
                ..
            }))
        ));
    }

    #[test]
    fn executable_async_entry_fails_when_no_host_event_source_exists() {
        crate::isolate_test!(
            executable_async_entry_fails_when_no_host_event_source_exists,
            __isolated_body_executable_async_entry_fails_when_no_host_event_source_exists
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_executable_async_entry_fails_when_no_host_event_source_exists() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: false,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        );
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::HostEventUnavailable,
                ..
            }))
        ));
    }

    #[test]
    fn lowers_stable_host_nominal_type_keys_to_current_session_declarations() {
        crate::isolate_test!(
            lowers_stable_host_nominal_type_keys_to_current_session_declarations,
            __isolated_body_lowers_stable_host_nominal_type_keys_to_current_session_declarations
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_lowers_stable_host_nominal_type_keys_to_current_session_declarations() {
        let package = TempPackage::new(
            "import { JsonValue } from \"std.jsonValue\"; import { parseValue } from \"std.json\"; func main() -> int { let value: JsonValue = parseValue(\"null\"); match value {\nJsonValue::Null => { return 42; }\nJsonValue::Array(_) => { return 0; }\n} }",
        );
        fs::write(
            package.stdlib().join("jsonValue.vj"),
            "export enum JsonValue { Null, Array([JsonValue]) }",
        )
        .unwrap();
        fs::write(
            package.stdlib().join("json.vj"),
            "import { parseJsonValue } from \"intrinsic.json\"; import { JsonValue } from \"std.jsonValue\"; export func parseValue(text: string) -> JsonValue { return parseJsonValue(text); }",
        )
        .unwrap();
        let host_modules = vec![HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.json".to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: vec![HostFunctionSpec {
                name: "parseJsonValue".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                    result: ExternalType::Nominal(ExternalNominalType {
                        module: "std.jsonValue".to_owned(),
                        name: "JsonValue".to_owned(),
                    }),
                },
            }],
        }];
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), host_modules.clone()).unwrap();
        let session =
            CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).unwrap();
        let host_id = session.graph().host_modules()[0].id;
        let host_type = checked.module_analysis().host_functions
            [&crate::module_graph::HostFunctionId::new(host_id, 0)];
        let TypeKind::Function { result, .. } =
            checked.module_analysis().types.get(host_type).unwrap()
        else {
            panic!("host function type must be callable");
        };
        let TypeKind::Nominal { declaration, .. } =
            checked.module_analysis().types.get(*result).unwrap()
        else {
            panic!("stable host type key must lower to the source nominal type");
        };
        let declaration_source = session.graph().module(declaration.module).unwrap();
        assert!(matches!(
            declaration_source.syntax.items[declaration.item_index].kind,
            crate::syntax::ItemKind::Enum(_)
        ));
        let key = ExternalNominalType {
            module: "std.jsonValue".to_owned(),
            name: "JsonValue".to_owned(),
        };
        let entry = checked.module_analysis().module_symbols[session.graph().entry().index()]
            .declaration("main")
            .unwrap();
        let identity = CompilationInputManifest::from_graph_with_prelude(
            session.graph(),
            &resolver,
            &PreludeSymbols::default(),
        )
        .unwrap();
        let artifact = checked
            .lower_typed_cfg()
            .unwrap()
            .to_portable_artifact(identity, entry)
            .unwrap();
        let decoded = crate::cfg_artifact::PortableCfgArtifact::decode_validated(
            &artifact.encode().unwrap(),
            package.entry().as_path(),
            &resolver,
            &PreludeSymbols::default(),
        )
        .unwrap();
        let restored = decoded.restore().unwrap();
        assert_eq!(
            restored
                .program()
                .types()
                .external_nominal_declaration(&key),
            Some(*declaration)
        );

        struct NominalHost {
            key: ExternalNominalType,
            declaration: Option<crate::semantic::DeclarationId>,
            expected_spec: HostModuleSpec,
        }

        impl HostFunctions for NominalHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() != 1 || modules[0].spec != self.expected_spec {
                    return Err("nominal JSON ABI mismatch".to_owned());
                }
                self.declaration = types.external_nominal_declaration(&self.key);
                self.declaration
                    .map(|_| ())
                    .ok_or_else(|| "nominal JSON type is not linked".to_owned())
            }

            fn call(
                &mut self,
                _function: ResolvedValue,
                _arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let declaration = tasks
                    .external_nominal_declaration(&self.key)
                    .ok_or_else(|| "nominal JSON type is unavailable in host call".to_owned())?;
                if Some(declaration) != self.declaration {
                    return Err("nominal JSON identity changed after link".to_owned());
                }
                Ok(RuntimeValue::Enum {
                    declaration,
                    variant: 0,
                    payload: Arc::from([]),
                })
            }
        }

        let mut nominal_host = NominalHost {
            key: key.clone(),
            declaration: None,
            expected_spec: host_modules[0].clone(),
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            host_modules.clone(),
            &PreludeSymbols::default(),
            &mut nominal_host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));

        let mut unresolved_host_modules = host_modules;
        let ExternalType::Nominal(key) =
            &mut unresolved_host_modules[0].functions[0].signature.result
        else {
            unreachable!();
        };
        key.module = "std.unimported".to_owned();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), unresolved_host_modules)
                .unwrap();
        let session =
            CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
        let Err(diagnostics) = CheckedProgram::check(&session, &PreludeSymbols::default()) else {
            panic!("an unimported stable host nominal key must be rejected");
        };
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| { diagnostic.message.contains("std.unimported.JsonValue") })
        );
    }

    #[test]
    fn repeated_discard_declarations_evaluate_initializers_without_bindings() {
        crate::isolate_test!(
            repeated_discard_declarations_evaluate_initializers_without_bindings,
            __isolated_body_repeated_discard_declarations_evaluate_initializers_without_bindings
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_repeated_discard_declarations_evaluate_initializers_without_bindings() {
        let package = TempPackage::new(
            "func main() -> int { let mut count: int = 0; let _ = count = count + 1; let _ = count = count + 1; return count; }",
        );
        let value = run_hostless_entry(package.entry(), package.stdlib()).unwrap();
        assert_eq!(value, RuntimeValue::Integer(2));
    }

    #[test]
    fn executes_exhaustive_enum_match_and_payload_bindings_through_product_driver() {
        crate::isolate_test!(executes_exhaustive_enum_match_and_payload_bindings_through_product_driver, __isolated_body_executes_exhaustive_enum_match_and_payload_bindings_through_product_driver);
    }

    #[allow(dead_code)]
    fn __isolated_body_executes_exhaustive_enum_match_and_payload_bindings_through_product_driver()
    {
        let package = TempPackage::new(
            "enum Answer { Number(int), Empty } func main() -> int { let answer = Answer::Number(42); match answer {\nAnswer::Number(value) => { return value; }\nAnswer::Empty => { return 0; }\n} }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert_eq!(result.unwrap(), RuntimeValue::Integer(42));

        fs::write(
            package.entry(),
            "enum Value { Empty, Number(int) } func main() -> int { let value = Value::Empty; match value { _ => { return 7; } } }",
        )
        .unwrap();
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert_eq!(result.unwrap(), RuntimeValue::Integer(7));

        fs::write(
            package.entry(),
            "enum Json { Null, Bool(bool), Array([Json]) } func main() -> int { let value = Json::Array([Json::Bool(true)]); match value { Json::Null => { return 0; }, Json::Bool(_) => { return 1; }, Json::Array(values) => { match values[0] { Json::Bool(flag) => { if (flag) { return 43; } else { return 2; } }, _ => { return 3; } } } } }",
        )
        .unwrap();
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert_eq!(result.unwrap(), RuntimeValue::Integer(43));
    }

    #[test]
    fn reports_a_missing_entry_function_without_running_initializers() {
        crate::isolate_test!(
            reports_a_missing_entry_function_without_running_initializers,
            __isolated_body_reports_a_missing_entry_function_without_running_initializers
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reports_a_missing_entry_function_without_running_initializers() {
        let package = TempPackage::new("let initialized: int = 1;");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::MissingEntryFunction)));
    }

    #[test]
    fn library_run_entry_rejects_async_entry_without_a_completion_owner() {
        crate::isolate_test!(
            library_run_entry_rejects_async_entry_without_a_completion_owner,
            __isolated_body_library_run_entry_rejects_async_entry_without_a_completion_owner
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_library_run_entry_rejects_async_entry_without_a_completion_owner() {
        let package = TempPackage::new("async func main() -> int { return 42; }");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::AsyncEntryUnsupported)));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_completes_async_entries_without_suspension() {
        crate::isolate_test!(
            native_backend_completes_async_entries_without_suspension,
            __isolated_body_native_backend_completes_async_entries_without_suspension
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_completes_async_entries_without_suspension() {
        let package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } async func main() -> int { return addOne(41); }",
        );
        let mut host = NoHostFunctions;
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &PreludeSymbols::default(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));

        let void_package = TempPackage::new("async func main() -> void { return; }");
        let void_result = run_executable_entry(
            void_package.entry(),
            void_package.stdlib(),
            [],
            &PreludeSymbols::default(),
            &mut NoHostFunctions,
        )
        .unwrap();
        assert_eq!(void_result, RuntimeValue::Null);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_creates_async_child_tasks_with_arguments() {
        crate::isolate_test!(
            native_backend_creates_async_child_tasks_with_arguments,
            __isolated_body_native_backend_creates_async_child_tasks_with_arguments
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_resumes_inline_async_child_chain() {
        crate::isolate_test!(
            native_backend_resumes_inline_async_child_chain,
            __isolated_body_native_backend_resumes_inline_async_child_chain
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_child_activation_stack_handles_deep_chain() {
        crate::isolate_test!(
            native_async_child_activation_stack_handles_deep_chain,
            __isolated_body_native_async_child_activation_stack_handles_deep_chain
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_task_completion_resumes_waiters_without_another_host_event() {
        crate::isolate_test!(
            native_task_completion_resumes_waiters_without_another_host_event,
            __isolated_body_native_task_completion_resumes_waiters_without_another_host_event
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_task_completion_resumes_waiters_without_another_host_event() {
        struct OneCompletionHost {
            task: Option<TaskId>,
            polls: usize,
        }

        impl HostFunctions for OneCompletionHost {
            fn call(
                &mut self,
                _function: ResolvedValue,
                _arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create host task: {:?}", error.kind))?;
                self.task = Some(task);
                Ok(RuntimeValue::Task(task))
            }

            fn wait_for_event(
                &mut self,
                _timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                self.polls += 1;
                if self.polls == 1 {
                    let task = self
                        .task
                        .take()
                        .ok_or_else(|| "the host task was not registered".to_owned())?;
                    return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                        HostTaskCompletion {
                            task,
                            outcome: Ok(HostValue::Integer(42)),
                        },
                    )));
                }
                Ok(HostEventPoll::Unavailable)
            }
        }

        let package = TempPackage::new(
            "async func child() -> int { return await fetch(); } async func main() -> int { return await child(); }",
        );
        let mut host = OneCompletionHost {
            task: None,
            polls: 0,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
        assert_eq!(host.polls, 1);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_resumes_inline_async_child_chain() {
        let package = TempPackage::new(
            "async func leaf(value: int) -> int { return value + await fetch(); } async func fourth(value: int) -> int { return await leaf(value) + 4; } async func third(value: int) -> int { return await fourth(value) + 3; } async func second(value: int) -> int { return await third(value) + 2; } async func main() -> int { return await second(1) + 1; }",
        );
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(53));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_child_activation_stack_handles_deep_chain() {
        let package = TempPackage::new(
            "async func recurse(value: int) -> int { if (value == 0) { return 0; } return await recurse(value - 1) + 1; } async func main() -> int { return await recurse(256); }",
        );
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: None,
            provides_events: false,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(256));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_creates_async_child_tasks_with_arguments() {
        let package = TempPackage::new(
            "async func child(value: int) -> int { return value + await fetch(); } async func main() -> int { return await child(1); }",
        );
        let mut host = AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(42))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let result = run_executable_entry(
            package.entry(),
            package.stdlib(),
            [],
            &async_entry_prelude(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(43));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_call_starts_child_before_parent_continues() {
        crate::isolate_test!(
            native_async_call_starts_child_before_parent_continues,
            __isolated_body_native_async_call_starts_child_before_parent_continues
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_call_starts_child_before_parent_continues() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            events: Vec<i64>,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let [RuntimeValue::Integer(value)] = arguments else {
                    return Err("audit host expected one integer event".to_owned());
                };
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) {
                    return Err("unexpected audit host function".to_owned());
                }
                self.events.push(*value);
                Ok(RuntimeValue::Integer(*value))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; async func child() -> int { let _ = record(1); return 5; } func makeTask() -> Task<int> { return child(); } async func main() -> int { let childTask = makeTask(); let _ = record(2); return await childTask; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();

        let mut interpreter_host = AuditHost::default();
        let mut native_host = AuditHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &package.entry(),
            &package.stdlib(),
            vec![audit_module_spec()],
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(5));
        assert_eq!(native, interpreted);
        assert_eq!(interpreter_host.events, vec![1, 2]);
        assert_eq!(native_host.events, interpreter_host.events);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_suspend_resume_and_error_match_interpreter_and_recover() {
        crate::isolate_test!(
            native_async_suspend_resume_and_error_match_interpreter_and_recover,
            __isolated_body_native_async_suspend_resume_and_error_match_interpreter_and_recover
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_suspend_resume_and_error_match_interpreter_and_recover() {
        let package = TempPackage::new(
            "async func child(value: int) -> int { return value + await fetch(); } async func main() -> int { return await child(1); } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("async entry exists");
        let safe = symbols.declaration("safe").expect("safe function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        #[derive(Clone, Copy)]
        enum FetchOutcome {
            Success,
            Failure,
        }

        let exercise = |outcome: FetchOutcome| {
            let new_host = || AsyncEntryHost {
                pending: None,
                outcome: Some(match outcome {
                    FetchOutcome::Success => Ok(HostValue::Integer(41)),
                    FetchOutcome::Failure => Err("fetch failed".to_owned()),
                }),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };

            let (interpreter_result, interpreter_recovered) = {
                let mut host = new_host();
                let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                    .expect("interpreter host/runtime starts");
                let result = interpreter.run_entry_to_completion(main, Vec::new());
                let recovered = interpreter
                    .run_entry(safe, Vec::new())
                    .expect("interpreter remains usable after async completion");
                (result, recovered)
            };

            let (native_result, native_recovered) = {
                let mut backend = crate::native_baseline::NativeBaselineBackend;
                let mut host = new_host();
                let mut native_session =
                    crate::execution_backend::ExecutionBackend::create_session(
                        &mut backend,
                        &cfg,
                        &mut host,
                    )
                    .expect("native host/runtime session starts");
                let result = crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    true,
                );
                let recovered = crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    safe,
                    false,
                )
                .expect("native session remains usable after async completion");
                (result, recovered)
            };
            (
                interpreter_result,
                interpreter_recovered,
                native_result,
                native_recovered,
            )
        };

        let (interpreter_success, interpreter_after_success, native_success, native_after_success) =
            exercise(FetchOutcome::Success);
        assert_eq!(interpreter_success.unwrap(), RuntimeValue::Integer(42));
        assert_eq!(native_success.unwrap(), RuntimeValue::Integer(42));
        assert_eq!(interpreter_after_success, RuntimeValue::Integer(7));
        assert_eq!(native_after_success, interpreter_after_success);

        let (interpreter_failure, interpreter_after_failure, native_failure, native_after_failure) =
            exercise(FetchOutcome::Failure);
        for error in [
            interpreter_failure.unwrap_err(),
            native_failure.unwrap_err(),
        ] {
            assert!(matches!(
                error.kind,
                RuntimeErrorKind::HostFailure(ref message) if message == "fetch failed"
            ));
        }
        assert_eq!(interpreter_after_failure, RuntimeValue::Integer(7));
        assert_eq!(native_after_failure, interpreter_after_failure);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_cancellation_matches_interpreter_and_recovers() {
        crate::isolate_test!(
            native_async_cancellation_matches_interpreter_and_recovers,
            __isolated_body_native_async_cancellation_matches_interpreter_and_recovers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_cancellation_matches_interpreter_and_recovers() {
        let package = TempPackage::new(
            "async func main() -> int { return await fetch(); } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("async entry exists");
        let safe = symbols.declaration("safe").expect("safe function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let (interpreter_error, interpreter_safe) = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(42))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: true,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter host/runtime starts");
            let error = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect_err("host wait cancels the suspended interpreter task");
            let safe_result = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after cancellation");
            (error.kind, safe_result)
        };

        let (native_error, native_safe) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(42))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: true,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native host/runtime session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect_err("host wait cancels the suspended native task");
            let safe_result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after cancellation");
            (error.kind, safe_result)
        };

        assert!(matches!(interpreter_error, RuntimeErrorKind::Cancelled));
        assert!(matches!(native_error, RuntimeErrorKind::Cancelled));
        assert_eq!(interpreter_safe, RuntimeValue::Integer(7));
        assert_eq!(native_safe, interpreter_safe);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_cancellation_restores_values_at_the_second_suspend_site() {
        crate::isolate_test!(
            native_async_cancellation_restores_values_at_the_second_suspend_site,
            __isolated_body_native_async_cancellation_restores_values_at_the_second_suspend_site
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_cancellation_restores_values_at_the_second_suspend_site() {
        struct CancelOnSecondWaitHost {
            pending: Option<TaskId>,
            scope: Option<CancellationScope>,
            waits: usize,
        }

        impl HostFunctions for CancelOnSecondWaitHost {
            fn call(
                &mut self,
                _function: ResolvedValue,
                _arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                self.scope = tasks.cancellation_scope();
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create host task: {:?}", error.kind))?;
                self.pending = Some(task);
                Ok(RuntimeValue::Task(task))
            }

            fn wait_for_event(
                &mut self,
                _timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                self.waits += 1;
                if self.waits == 2 {
                    self.scope
                        .as_ref()
                        .ok_or_else(|| "async root has no cancellation scope".to_owned())?
                        .cancel();
                    return Ok(HostEventPoll::TimedOut);
                }
                let task = self
                    .pending
                    .take()
                    .ok_or_else(|| "no host task is waiting".to_owned())?;
                Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                    HostTaskCompletion {
                        task,
                        outcome: Ok(HostValue::Integer(1)),
                    },
                )))
            }
        }

        let package = TempPackage::new(
            "struct CapturedValue { value: int } struct Captured { nested: CapturedValue, extra: int } async func main() -> int { let before = Captured { nested: CapturedValue { value: 10 }, extra: 2 }; let duringSecond = Captured { nested: CapturedValue { value: 20 }, extra: 3 }; let first = await fetch(); let beforeValue = before.nested.value + before.extra; let second = await fetch(); return beforeValue + duringSecond.nested.value + duringSecond.extra + first + second; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("async entry has checked CFG");
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
                .expect("scalar record layouts are available");
        let suspensions = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|liveness| {
                liveness.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(main)
            })
            .expect("async entry has liveness facts")
            .suspensions;
        let inline_records = crate::native_baseline::inline_record_values(
            &cfg,
            main_cfg,
            &frame_layouts,
            &suspensions,
        );
        let mut selected_locals = inline_records
            .locals
            .iter()
            .map(|(slot, root)| {
                let source_start = main_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .find(|instruction| {
                        instruction.result.is_some_and(|result| result.id == *root)
                            && matches!(
                                instruction.kind,
                                crate::cfg_ir::CfgInstructionKind::MakeStruct { .. }
                            )
                    })
                    .expect("selected local has a record constructor")
                    .source
                    .start;
                (*slot, source_start)
            })
            .collect::<Vec<_>>();
        selected_locals.sort_by_key(|(_, source_start)| *source_start);
        assert_eq!(selected_locals.len(), 2);
        let before_slot = selected_locals[0].0;
        let during_second_slot = selected_locals[1].0;
        assert_eq!(suspensions.len(), 2);
        assert!(suspensions[0].live_slots.contains(&before_slot));
        assert!(suspensions[0].live_slots.contains(&during_second_slot));
        assert!(!suspensions[1].live_slots.contains(&before_slot));
        assert!(suspensions[1].live_slots.contains(&during_second_slot));

        let interpreter_error = {
            let mut host = CancelOnSecondWaitHost {
                pending: None,
                scope: None,
                waits: 0,
            };
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let error = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect_err("second suspended await is cancelled");
            drop(interpreter);
            assert_eq!(host.waits, 2);
            error.kind
        };
        let native_error = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = CancelOnSecondWaitHost {
                pending: None,
                scope: None,
                waits: 0,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect_err("second suspended await is cancelled");
            drop(native_session);
            assert_eq!(host.waits, 2);
            error.kind
        };
        assert!(matches!(interpreter_error, RuntimeErrorKind::Cancelled));
        assert_eq!(native_error, interpreter_error);
    }

    #[test]
    fn rejects_task_handles_escaping_the_interpreter_lifetime() {
        crate::isolate_test!(
            rejects_task_handles_escaping_the_interpreter_lifetime,
            __isolated_body_rejects_task_handles_escaping_the_interpreter_lifetime
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_task_handles_escaping_the_interpreter_lifetime() {
        let package = TempPackage::new(
            "async func child() -> int { return 7; } func main() -> Task<int> { return child(); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(
            result,
            Err(RunFailure::RuntimeValueEscapesInterpreter)
        ));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_static_direct_call_uses_runtime_entry_resolution() {
        crate::isolate_test!(
            native_static_direct_call_uses_runtime_entry_resolution,
            __isolated_body_native_static_direct_call_uses_runtime_entry_resolution
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_static_direct_call_uses_runtime_entry_resolution() {
        let package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { return addOne(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert!(matches!(interpreted, RuntimeValue::Integer(42)));
        assert!(matches!(native, RuntimeValue::Integer(42)));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_returns_typed_task_from_synchronous_entry() {
        crate::isolated_test_process::run(
            "native_task_entry_result",
            "driver::tests::native_backend_returns_typed_task_from_synchronous_entry",
            || {
                let package = TempPackage::new(
                    "async func child() -> int { return 7; } func main() -> Task<int> { return child(); }",
                );
                let (interpreted, native) = run_interpreter_and_native_entry(&package);
                assert!(matches!(interpreted, RuntimeValue::Task(_)));
                assert!(matches!(native, RuntimeValue::Task(_)));
            },
        );
    }

    #[test]
    fn rejects_entry_arguments_until_the_cli_defines_argument_conversion() {
        crate::isolate_test!(
            rejects_entry_arguments_until_the_cli_defines_argument_conversion,
            __isolated_body_rejects_entry_arguments_until_the_cli_defines_argument_conversion
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_entry_arguments_until_the_cli_defines_argument_conversion() {
        let package = TempPackage::new("func main(value: int) -> int { return value; }");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(
            result,
            Err(RunFailure::EntryFunctionRequiresNoArguments)
        ));
    }

    #[test]
    fn rejects_unsupported_entry_result_types() {
        crate::isolate_test!(
            rejects_unsupported_entry_result_types,
            __isolated_body_rejects_unsupported_entry_result_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_unsupported_entry_result_types() {
        let package = TempPackage::new("func main() -> string { return \"not an exit status\"; }");
        assert!(matches!(
            run_executable_entry(
                package.entry(),
                package.stdlib(),
                [],
                &PreludeSymbols::default(),
                &mut NoHostFunctions,
            ),
            Err(RunFailure::EntryFunctionResultUnsupported)
        ));
    }

    fn math_host_module() -> HostModuleSpec {
        HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.math".to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: vec![HostFunctionSpec {
                name: "double".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            }],
        }
    }

    #[test]
    fn links_required_host_abi_before_running_a_checked_application() {
        crate::isolate_test!(
            links_required_host_abi_before_running_a_checked_application,
            __isolated_body_links_required_host_abi_before_running_a_checked_application
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_links_required_host_abi_before_running_a_checked_application() {
        struct MathHost {
            linked: bool,
            fail: bool,
        }

        impl HostFunctions for MathHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                let [module] = modules else {
                    return Err("expected exactly one host module".to_owned());
                };
                if module.spec != math_host_module() {
                    return Err("host ABI identity or signature mismatch".to_owned());
                }
                self.linked = true;
                Ok(())
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if self.fail {
                    return Err("math operation failed".to_owned());
                }
                if !self.linked
                    || !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("host function was called before ABI linking".to_owned());
                }
                let [RuntimeValue::Integer(value)] = arguments else {
                    return Err("unexpected host arguments".to_owned());
                };
                Ok(RuntimeValue::Integer(value * 2))
            }
        }

        let package = TempPackage::new(
            "import { doubleValue } from \"std.math\"; func main() -> int { return doubleValue(21); }",
        );
        fs::write(
            package.stdlib().join("math.vj"),
            "import { double } from \"intrinsic.math\"; export func doubleValue(value: int) -> int { return double(value); }",
        )
        .unwrap();
        let mut host = MathHost {
            linked: false,
            fail: false,
        };
        let result = run_entry(
            package.entry(),
            package.stdlib(),
            [math_host_module()],
            &PreludeSymbols::default(),
            &mut host,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
        assert!(host.linked);

        let mut failing_host = MathHost {
            linked: false,
            fail: true,
        };
        let failure = run_entry(
            package.entry(),
            package.stdlib(),
            [math_host_module()],
            &PreludeSymbols::default(),
            &mut failing_host,
        )
        .unwrap_err();
        assert!(matches!(
            failure,
            RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::HostFailure(message),
                ..
            }) if message == "math operation failed"
        ));
    }

    #[test]
    fn native_backend_preserves_boolean_values_across_host_calls() {
        crate::isolate_test!(
            native_backend_preserves_boolean_values_across_host_calls,
            __isolated_body_native_backend_preserves_boolean_values_across_host_calls
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_backend_preserves_boolean_values_across_host_calls() {
        fn bool_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.bool".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "invert".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Bool)],
                        result: ExternalType::Builtin(BuiltinType::Bool),
                    },
                }],
            }
        }
        let bool_module = bool_module_spec();
        struct BoolHost;
        impl HostFunctions for BoolHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == bool_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected Boolean host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("unexpected Boolean host function".to_owned());
                }
                let [RuntimeValue::Boolean(value)] = arguments else {
                    return Err("unexpected Boolean host arguments".to_owned());
                };
                Ok(RuntimeValue::Boolean(!value))
            }
        }

        let package = TempPackage::new(
            "import { invertValue } from \"std.bool\"; func main() -> int { if invertValue(false) { return 42; } return 0; }",
        );
        fs::write(
            package.stdlib().join("bool.vj"),
            "import { invert } from \"intrinsic.bool\"; export func invertValue(value: bool) -> bool { return invert(value); }",
        )
        .unwrap();
        let expected = RuntimeValue::Integer(42);
        #[cfg(feature = "solution-native-baseline")]
        {
            let mut interpreter_host = BoolHost;
            let mut native_host = BoolHost;
            let (interpreted, native) = run_interpreter_and_native_entry_with_host(
                &package,
                vec![bool_module],
                &PreludeSymbols::default(),
                &mut interpreter_host,
                &mut native_host,
            );
            assert_eq!(interpreted, expected);
            assert_eq!(native, interpreted);
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            let result = run_entry(
                package.entry(),
                package.stdlib(),
                [bool_module],
                &PreludeSymbols::default(),
                &mut BoolHost,
            )
            .unwrap();
            assert_eq!(result, expected);
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_matches_string_ordering_for_all_comparison_operators() {
        crate::isolate_test!(
            native_backend_matches_string_ordering_for_all_comparison_operators,
            __isolated_body_native_backend_matches_string_ordering_for_all_comparison_operators
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_matches_string_ordering_for_all_comparison_operators() {
        let package = TempPackage::new(
            r#"func main() -> int {
                if ("a" == "a") { } else { return 1; }
                if ("a" != "b") { } else { return 2; }
                if ("a" < "b") { } else { return 3; }
                if ("b" > "a") { } else { return 4; }
                if ("a" <= "a") { } else { return 5; }
                if ("a" <= "b") { } else { return 6; }
                if ("b" >= "b") { } else { return 7; }
                if ("b" >= "a") { } else { return 8; }
                if ("z" < "é") { } else { return 9; }
                if ("a" == "b") { return 10; }
                if ("a" != "a") { return 11; }
                if ("b" < "a") { return 12; }
                if ("a" > "b") { return 13; }
                if ("b" <= "a") { return 14; }
                if ("a" >= "b") { return 15; }
                return 42;
            }"#,
        );
        let mut interpreter_host = NoHostFunctions;
        let mut native_host = NoHostFunctions;
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            Vec::new(),
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_matches_nullable_nested_array_task_result() {
        crate::isolate_test!(
            native_backend_matches_nullable_nested_array_task_result,
            __isolated_body_native_backend_matches_nullable_nested_array_task_result
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_matches_nullable_nested_array_task_result() {
        fn module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.arrayQuery".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: ["query", "queryNull"]
                    .into_iter()
                    .map(|name| HostFunctionSpec {
                        name: name.to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: Vec::new(),
                            result: ExternalType::Task(Box::new(ExternalType::Optional(Box::new(
                                ExternalType::Array(Box::new(ExternalType::Array(Box::new(
                                    ExternalType::Builtin(BuiltinType::Int),
                                )))),
                            )))),
                        },
                    })
                    .collect(),
            }
        }

        struct ArrayQueryHost;
        impl HostFunctions for ArrayQueryHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == module_spec() {
                    Ok(())
                } else {
                    Err("unexpected nullable-array host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected nullable-array host call".to_owned());
                };
                if id.module().index() != 0 || id.ordinal() > 1 || !arguments.is_empty() {
                    return Err("unexpected nullable-array host call".to_owned());
                }
                let task = tasks
                    .create_pending_task_for_call()
                    .map_err(|error| format!("could not create query task: {error:?}"))?;
                let result = if id.ordinal() == 0 {
                    RuntimeValue::Array(Arc::new(vec![RuntimeValue::Array(Arc::new(vec![
                        RuntimeValue::Integer(7),
                        RuntimeValue::Integer(11),
                    ]))]))
                } else {
                    RuntimeValue::Null
                };
                tasks
                    .settle_created_task(task, Ok(result))
                    .map_err(|error| format!("could not settle query task: {error:?}"))?;
                Ok(RuntimeValue::Task(task))
            }
        }

        let package = TempPackage::new(
            r#"import { queryRows, queryNullRows } from "std.arrayQuery";
            async func main() -> int {
                let queried = await queryRows();
                let rows = queried ?? [];
                if rows.length != 1 { return 2; }
                if rows[0][1] != 11 { return 3; }
                let absent = await queryNullRows();
                if absent != null { return 4; }
                let empty = absent ?? [];
                if empty.length != 0 { return 5; }
                return 42;
            }"#,
        );
        fs::write(
            package.stdlib().join("arrayQuery.vj"),
            "import { query, queryNull } from \"intrinsic.arrayQuery\"; export func queryRows() -> Task<[[int]]?> { return query(); } export func queryNullRows() -> Task<[[int]]?> { return queryNull(); }",
        )
        .unwrap();
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), [module_spec()])
            .expect("nullable-array package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("nullable-array package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("nullable-array package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let mut interpreter_host = ArrayQueryHost;
        let mut native_host = ArrayQueryHost;
        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter links nullable-array ABI");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = crate::execution_backend::execute_entry(&cfg, entry, &mut native_host, true)
            .expect("Cranelift async entry completes");
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_defer_cleanup_runs_before_cancellation_settlement() {
        crate::isolate_test!(
            native_async_defer_cleanup_runs_before_cancellation_settlement,
            __isolated_body_native_async_defer_cleanup_runs_before_cancellation_settlement
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_defer_cleanup_runs_before_cancellation_settlement() {
        let package = TempPackage::new(
            "async func main() -> int { let cleanupValue = 73; defer { markCleanup(cleanupValue + 1); } defer { markCleanup(cleanupValue); } return await fetch(); } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let cleanup_prelude = PreludeSymbols::from_functions([
            (
                "fetch",
                ExternalFunctionSignature {
                    parameters: Vec::new(),
                    result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
                },
            ),
            (
                "markCleanup",
                ExternalFunctionSignature {
                    parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            ),
        ])
        .expect("cleanup prelude signatures are unique");
        let mark_cleanup = cleanup_prelude
            .binding("markCleanup")
            .expect("cleanup observer is in the prelude");
        let checked = CheckedProgram::check(&session, &cleanup_prelude)
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("async entry exists");
        let safe = symbols.declaration("safe").expect("safe function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        struct CleanupHost {
            inner: AsyncEntryHost,
            mark_cleanup: crate::semantic::PreludeBindingId,
            cleanup_values: Vec<i64>,
        }
        impl HostFunctions for CleanupHost {
            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if function == ResolvedValue::Prelude(self.mark_cleanup) {
                    let [RuntimeValue::Integer(value)] = arguments else {
                        return Err("markCleanup expects one integer".to_owned());
                    };
                    self.cleanup_values.push(*value);
                    return Ok(RuntimeValue::Integer(0));
                }
                self.inner.call(function, arguments, tasks)
            }

            fn wait_for_event(
                &mut self,
                timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                self.inner.wait_for_event(timeout)
            }
        }

        let (interpreter_error, interpreter_cleanup_values, interpreter_recovered) = {
            let mut host = CleanupHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(42))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: true,
                },
                mark_cleanup,
                cleanup_values: Vec::new(),
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter host/runtime starts");
            let error = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect_err("host wait cancels the suspended interpreter task");
            let recovered = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after cancellation");
            drop(interpreter);
            (error.kind, host.cleanup_values, recovered)
        };

        let (native_error, native_cleanup_values, native_recovered) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = CleanupHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(42))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: true,
                },
                mark_cleanup,
                cleanup_values: Vec::new(),
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native host/runtime session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect_err("host wait cancels the suspended native task");
            let cleanup = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after cancellation");
            drop(native_session);
            (error.kind, host.cleanup_values, cleanup)
        };

        assert!(matches!(interpreter_error, RuntimeErrorKind::Cancelled));
        assert!(matches!(native_error, RuntimeErrorKind::Cancelled));
        assert_eq!(interpreter_cleanup_values, vec![73, 74]);
        assert_eq!(native_cleanup_values, interpreter_cleanup_values);
        assert_eq!(interpreter_recovered, RuntimeValue::Integer(7));
        assert_eq!(native_recovered, interpreter_recovered);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_generic_enum_variant_infers_type_from_array_payload_like_cpp() {
        crate::isolate_test!(
            native_generic_enum_variant_infers_type_from_array_payload_like_cpp,
            __isolated_body_native_generic_enum_variant_infers_type_from_array_payload_like_cpp
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_generic_enum_variant_infers_type_from_array_payload_like_cpp() {
        let package = TempPackage::new(include_str!(
            "../../../tests/misc/testGenericEnumArrayPayloadInferenceContract.vj"
        ));
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(0));
        assert_eq!(native, interpreted);
    }

    #[test]
    fn native_backend_passes_string_literals_to_host_calls() {
        crate::isolate_test!(
            native_backend_passes_string_literals_to_host_calls,
            __isolated_body_native_backend_passes_string_literals_to_host_calls
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_backend_passes_string_literals_to_host_calls() {
        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "measure".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        struct TextHost;
        impl HostFunctions for TextHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == text_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected string host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("unexpected string host function".to_owned());
                }
                let [RuntimeValue::String(value)] = arguments else {
                    return Err("unexpected string host arguments".to_owned());
                };
                if value.as_ref() != "native-string-literal" {
                    return Err("native string literal was corrupted".to_owned());
                }
                Ok(RuntimeValue::Integer(value.len() as i64))
            }
        }

        let package = TempPackage::new(
            "import { measureText } from \"std.text\"; func main() -> int { return measureText(\"native-string-literal\"); }",
        );
        fs::write(
            package.stdlib().join("text.vj"),
            "import { measure } from \"intrinsic.text\"; export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        let expected = RuntimeValue::Integer("native-string-literal".len() as i64);
        #[cfg(feature = "solution-native-baseline")]
        {
            let mut interpreter_host = TextHost;
            let mut native_host = TextHost;
            let resolver =
                PackageResolver::load(package.entry(), package.stdlib(), vec![text_module_spec()])
                    .expect("package resolves");
            let compilation = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
                .expect("package graph loads");
            let checked = CheckedProgram::check(&compilation, &PreludeSymbols::default())
                .expect("package checks");
            let entry_module = compilation.graph().entry();
            let entry = checked.module_analysis().module_symbols[entry_module.index()]
                .declaration("main")
                .expect("checked entry exists");
            let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
            let interpreted = {
                let mut interpreter =
                    crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                        .expect("interpreter links host ABI");
                interpreter
                    .run_entry(entry, Vec::new())
                    .expect("interpreter entry succeeds")
            };
            let native = {
                let mut backend = crate::native_baseline::NativeBaselineBackend;
                let mut native_session =
                    crate::execution_backend::ExecutionBackend::create_session(
                        &mut backend,
                        &cfg,
                        &mut native_host,
                    )
                    .expect("native runtime session starts");
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    entry,
                    false,
                )
                .expect("native session executes the literal-backed host call")
            };
            assert_eq!(interpreted, expected);
            assert_eq!(native, interpreted);
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            let result = run_entry(
                package.entry(),
                package.stdlib(),
                [text_module_spec()],
                &PreludeSymbols::default(),
                &mut TextHost,
            )
            .unwrap();
            assert_eq!(result, expected);
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_preserves_five_host_arguments() {
        crate::isolate_test!(
            native_backend_preserves_five_host_arguments,
            __isolated_body_native_backend_preserves_five_host_arguments
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_preserves_five_host_arguments() {
        fn module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.mathProbe".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "sum".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int); 5],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        struct SumHost;
        impl HostFunctions for SumHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == module_spec() {
                    Ok(())
                } else {
                    Err("unexpected five-argument host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("unexpected five-argument host function".to_owned());
                }
                let [
                    RuntimeValue::Integer(a),
                    RuntimeValue::Integer(b),
                    RuntimeValue::Integer(c),
                    RuntimeValue::Integer(d),
                    RuntimeValue::Integer(e),
                ] = arguments
                else {
                    return Err("five-argument host values changed".to_owned());
                };
                Ok(RuntimeValue::Integer(a + b + c + d + e))
            }
        }

        let package = TempPackage::new(
            "import { sumFive } from \"std.mathProbe\"; func main() -> int { return sumFive(1, 2, 3, 4, 5); }",
        );
        fs::write(
            package.stdlib().join("mathProbe.vj"),
            "import { sum } from \"intrinsic.mathProbe\"; export func sumFive(a: int, b: int, c: int, d: int, e: int) -> int { return sum(a, b, c, d, e); }",
        )
        .unwrap();
        let mut interpreter_host = SumHost;
        let mut native_host = SumHost;
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            vec![module_spec()],
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(15));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_string_local_survives_host_safepoint_and_matches_interpreter() {
        crate::isolate_test!(
            native_string_local_survives_host_safepoint_and_matches_interpreter,
            __isolated_body_native_string_local_survives_host_safepoint_and_matches_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_string_local_survives_host_safepoint_and_matches_interpreter() {
        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![
                    HostFunctionSpec {
                        name: "visit".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                    HostFunctionSpec {
                        name: "measure".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                ],
            }
        }

        struct SafepointHost {
            next_ordinal: usize,
        }

        impl HostFunctions for SafepointHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == text_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected string safepoint host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected string safepoint host function".to_owned());
                };
                if id.module().index() != 0 || id.ordinal() != self.next_ordinal {
                    return Err("string safepoint host calls were out of order".to_owned());
                }
                self.next_ordinal += 1;
                match (id.ordinal(), arguments) {
                    (0, [RuntimeValue::Integer(1)]) => Ok(RuntimeValue::Integer(1)),
                    (1, [RuntimeValue::String(value)])
                        if value.as_ref() == "rooted-across-host-safepoint" =>
                    {
                        Ok(RuntimeValue::Integer(value.len() as i64))
                    }
                    _ => Err("unexpected string safepoint host arguments".to_owned()),
                }
            }
        }

        let package = TempPackage::new(
            "import { checkpoint, measureText } from \"std.text\"; func main() -> int { let message: string = \"rooted-across-host-safepoint\"; let marker = checkpoint(1); return measureText(message) + marker; }",
        );
        fs::write(
            package.stdlib().join("text.vj"),
            "import { visit, measure } from \"intrinsic.text\"; export func checkpoint(value: int) -> int { return visit(value); } export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        let source = "rooted-across-host-safepoint";
        let expected = RuntimeValue::Integer(source.len() as i64 + 1);
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            vec![text_module_spec()],
            &PreludeSymbols::default(),
            &mut SafepointHost { next_ordinal: 0 },
            &mut SafepointHost { next_ordinal: 0 },
        );
        assert_eq!(interpreted, expected);
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_matches_checked_unit_enum_variants() {
        crate::isolate_test!(
            native_backend_matches_checked_unit_enum_variants,
            __isolated_body_native_backend_matches_checked_unit_enum_variants
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_matches_checked_unit_enum_variants() {
        let package = TempPackage::new(
            "enum Theme { Dark, Light } func selected(theme: Theme) -> int { match theme { Theme::Dark => { return 8; }, Theme::Light => { return 13; } } } func main() -> int { return selected(Theme::Light); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(13));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_matches_checked_payload_enum_variants_and_float_fields() {
        crate::isolate_test!(
            native_backend_matches_checked_payload_enum_variants_and_float_fields,
            __isolated_body_native_backend_matches_checked_payload_enum_variants_and_float_fields
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_matches_checked_payload_enum_variants_and_float_fields() {
        let package = TempPackage::new(
            "enum Answer { Number(int, float), Empty } func selected() -> float { let answer = Answer::Number(42, 2.5); match answer {\nAnswer::Number(number, amount) => { if (number == 42) { return amount; } else { return 0.0; } }\nAnswer::Empty => { return 0.0; }\n} } func main() -> int { if (selected() == 2.5) { return 42; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_continuation_roots_heap_values_across_await() {
        crate::isolate_test!(
            native_async_continuation_roots_heap_values_across_await,
            __isolated_body_native_async_continuation_roots_heap_values_across_await
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_continuation_roots_heap_values_across_await() {
        let package = TempPackage::new(
            "struct Captured { value: string } async func main() -> int { let captured = Captured { value: \"alive\" }; let fetched = await fetch(); if (captured.value == \"alive\") { return 35 + fetched; } return 0; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(7))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let interpreted = {
            let mut interpreter_host = host();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native host/runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_inline_scalar_record_spills_fields_across_await() {
        crate::isolate_test!(
            native_async_inline_scalar_record_spills_fields_across_await,
            __isolated_body_native_async_inline_scalar_record_spills_fields_across_await
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_inline_scalar_record_spills_fields_across_await() {
        let package = TempPackage::new(
            "struct Captured { value: int } async func main() -> int { let captured = Captured { value: 35 }; let fetched = await fetch(); return captured.value + fetched; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("async entry has checked CFG");
        let main_liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|liveness| {
                liveness.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(main)
            })
            .expect("async entry has liveness facts");
        let index = cfg.suspension_liveness_index().expect("indexes suspensions");
        let clone = cfg.clone();
        let shared = clone.suspension_liveness_index().expect("shares suspensions");
        assert!(std::sync::Arc::ptr_eq(&index, &shared));
        for suspension in &main_liveness.suspensions {
            assert_eq!(
                index.get(&(main_liveness.function, suspension.block)),
                Some(suspension)
            );
        }
        let mut changed = clone;
        std::sync::Arc::make_mut(&mut changed.modules).clear();
        assert!(changed.suspension_liveness_index().unwrap().is_empty());
        assert!(!index.is_empty());
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
                .expect("async record has checked frame layout");
        let inline_records = crate::native_baseline::inline_record_values(
            &cfg,
            main_cfg,
            &frame_layouts,
            &main_liveness.suspensions,
        );
        assert_eq!(inline_records.locals.len(), 1);
        let captured_slot = *inline_records
            .locals
            .keys()
            .next()
            .expect("captured scalar record is selected for inline storage");
        assert!(
            main_liveness
                .suspensions
                .iter()
                .any(|suspension| { suspension.live_slots.contains(&captured_slot) })
        );
        let host = || AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(7))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let interpreted = {
            let mut interpreter_host = host();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native host/runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_inline_scalar_record_parameter_spills_across_await() {
        crate::isolate_test!(
            native_async_inline_scalar_record_parameter_spills_across_await,
            __isolated_body_native_async_inline_scalar_record_parameter_spills_across_await
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_inline_scalar_record_parameter_spills_across_await() {
        let package = TempPackage::new(
            "struct Captured { value: int, label: string } async func consume(captured: Captured) -> int { let fetched = await fetch(); if (captured.label == \"live\") { return captured.value + fetched; } return 0; } async func main() -> int { return await consume(Captured { value: 35, label: \"live\" }); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let consume = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("consume")
            .expect("async consumer exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let consume_cfg = cfg
            .function_by_declaration(consume)
            .expect("async consumer has checked CFG");
        let consume_liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|liveness| {
                liveness.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(consume)
            })
            .expect("async consumer has liveness facts");
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
                .expect("async parameter has checked frame layout");
        let inline_records = crate::native_baseline::inline_record_values(
            &cfg,
            consume_cfg,
            &frame_layouts,
            &consume_liveness.suspensions,
        );
        let parameter_slot = consume_cfg
            .slot_for_binding(consume_cfg.parameters[0].binding)
            .expect("record parameter has a local slot");
        assert!(inline_records.parameter_roots.contains_key(&parameter_slot));
        assert!(
            consume_liveness
                .suspensions
                .iter()
                .any(|suspension| suspension.live_slots.contains(&parameter_slot))
        );

        let host = || AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(7))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let interpreted = {
            let mut interpreter_host = host();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native host/runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_array_append_preserves_copied_array_snapshot() {
        crate::isolate_test!(
            native_array_append_preserves_copied_array_snapshot,
            __isolated_body_native_array_append_preserves_copied_array_snapshot
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_array_append_preserves_copied_array_snapshot() {
        let package = TempPackage::new(
            "func main() -> int { mut values: [int] = [1]; let snapshot = values; values.append(2); return snapshot.length * 10 + values.length; }",
        );
        let mut interpreter_host = NoHostFunctions;
        let mut native_host = NoHostFunctions;
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            Vec::new(),
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(12));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_owns_int_arrays_across_safepoints_and_matches_interpreter() {
        crate::isolate_test!(native_backend_owns_int_arrays_across_safepoints_and_matches_interpreter, __isolated_body_native_backend_owns_int_arrays_across_safepoints_and_matches_interpreter);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_owns_int_arrays_across_safepoints_and_matches_interpreter() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected service audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected service audit host call".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(1))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; func main() -> int { let items: [int] = [41]; record(1); return items[0] + 1; } func bad() -> int { let items: [int] = [7]; return items[-1]; } func safe() -> int { return 7; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("service-slice package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("service-slice package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("service-slice package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("service-slice entry exists");
        let bad = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("bad")
            .expect("invalid-index function exists");
        let safe = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("safe")
            .expect("recovery function exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("service-slice package lowers to checked CFG");

        let (
            interpreter_result,
            interpreter_index_error,
            interpreter_recovery,
            interpreter_effects,
        ) = {
            let mut host = AuditHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links service host ABI");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter executes array-index service slice");
            let index_error = interpreter
                .run_entry(bad, Vec::new())
                .expect_err("interpreter rejects a negative array index")
                .kind;
            let recovery = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after array-index failure");
            drop(interpreter);
            (result, index_error, recovery, host.calls)
        };
        assert_eq!(interpreter_result, RuntimeValue::Integer(42));
        assert!(matches!(
            interpreter_index_error,
            RuntimeErrorKind::InvalidIndex
        ));
        assert_eq!(interpreter_recovery, RuntimeValue::Integer(7));
        assert_eq!(interpreter_effects, 1);

        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_host = AuditHost::default();
        let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
            &mut backend,
            &cfg,
            &mut native_host,
        )
        .expect("native session links service host ABI");
        let native_result = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            main,
            false,
        )
        .expect("native backend executes [Int] construction and indexing");
        let native_index_error = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            bad,
            false,
        )
        .expect_err("native backend rejects a negative array index")
        .kind;
        let native_recovery = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            safe,
            false,
        )
        .expect("native session remains usable after array-index failure");
        drop(native_session);
        assert_eq!(native_result, interpreter_result);
        assert!(matches!(native_index_error, RuntimeErrorKind::InvalidIndex));
        assert_eq!(native_recovery, interpreter_recovery);
        assert_eq!(
            native_host.calls, interpreter_effects,
            "the successful call crosses the host safepoint once; failed/recovery calls add no host effects"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_inlines_closed_scalar_record_projection_across_safepoints() {
        crate::isolate_test!(native_backend_inlines_closed_scalar_record_projection_across_safepoints, __isolated_body_native_backend_inlines_closed_scalar_record_projection_across_safepoints);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_inlines_closed_scalar_record_projection_across_safepoints() {
        let package = TempPackage::new(
            "struct Pair { left: int, right: int } func main() -> int { let pair: Pair = Pair { left: 19, right: 23 }; let values = [1]; return pair.left + pair.right + values[0]; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(43));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_merges_inline_scalar_records_through_phi_edges() {
        crate::isolate_test!(
            native_backend_merges_inline_scalar_records_through_phi_edges,
            __isolated_body_native_backend_merges_inline_scalar_records_through_phi_edges
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_merges_inline_scalar_records_through_phi_edges() {
        let package = TempPackage::new(
            "struct Pair { left: int, right: int } func main() -> int { return (true ? Pair { left: 19, right: 1 } : Pair { left: 2, right: 3 }).left + (false ? Pair { left: 1, right: 4 } : Pair { left: 5, right: 23 }).right; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_keeps_mixed_phi_record_origins_owner_managed() {
        crate::isolate_test!(
            native_backend_keeps_mixed_phi_record_origins_owner_managed,
            __isolated_body_native_backend_keeps_mixed_phi_record_origins_owner_managed
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_keeps_mixed_phi_record_origins_owner_managed() {
        let package = TempPackage::new(
            "struct Pair { left: int, right: int } func observe(pair: Pair) -> int { return pair.left; } func main() -> int { let escapedTrue = Pair { left: 19, right: 1 }; let seenTrue = observe(escapedTrue); let trueJoin = true ? escapedTrue : Pair { left: 2, right: 3 }; let escapedFalse = Pair { left: 4, right: 5 }; let seenFalse = observe(escapedFalse); let falseJoin = false ? escapedFalse : Pair { left: 23, right: 7 }; return seenTrue + trueJoin.left + seenFalse + falseJoin.left; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layouts are available");
        let selected = crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        assert!(selected.values.is_empty());

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(65));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_copies_inline_scalar_records_between_locals() {
        crate::isolate_test!(
            native_backend_copies_inline_scalar_records_between_locals,
            __isolated_body_native_backend_copies_inline_scalar_records_between_locals
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_copies_inline_scalar_records_between_locals() {
        let package = TempPackage::new(
            "struct Pair { left: int, right: int } func main() -> int { let original = Pair { left: 19, right: 23 }; let copied = original; return copied.left + copied.right; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layouts are available");
        let selected = crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        assert_eq!(selected.locals.len(), 2);
        let roots = selected
            .locals
            .values()
            .copied()
            .collect::<std::collections::HashSet<_>>();
        assert_eq!(roots.len(), 1);
        assert!(selected.values.contains(roots.iter().next().unwrap()));

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_updates_inline_scalar_records_copy_on_write() {
        crate::isolate_test!(
            native_backend_updates_inline_scalar_records_copy_on_write,
            __isolated_body_native_backend_updates_inline_scalar_records_copy_on_write
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_updates_inline_scalar_records_copy_on_write() {
        let package = TempPackage::new(
            "struct Pair { left: int, right: int } func main() -> int { let original = Pair { left: 19, right: 23 }; let mut updated = original; updated.left = 20; return original.left + updated.left + updated.right; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layouts are available");
        let selected = crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        let updated_slots = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .filter_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::StructSet { slot, .. } => Some(*slot),
                _ => None,
            })
            .collect::<Vec<_>>();
        assert_eq!(updated_slots.len(), 1);
        assert!(selected.locals.contains_key(&updated_slots[0]));
        assert_eq!(selected.locals.len(), 2);

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(62));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_updates_copied_tagged_record_without_aliasing() {
        crate::isolate_test!(
            native_backend_updates_copied_tagged_record_without_aliasing,
            __isolated_body_native_backend_updates_copied_tagged_record_without_aliasing
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_updates_copied_tagged_record_without_aliasing() {
        let package = TempPackage::new(
            r#"struct Request { score: int, message: string? }
func main() -> int {
    let original = Request { score: 3, message: "kept" }
    let mut updated = original
    updated.message = null
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && (original.message ?? "") == "kept" && updated.message == null) {
        return original.score + 39
    }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("main exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("entry has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layout is available");
        let selection =
            crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        let updated_slot = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::StructSet { slot, .. } => Some(*slot),
                _ => None,
            })
            .expect("updated record field is assigned");
        let request_type = entry_cfg
            .locals
            .iter()
            .find(|local| local.slot == updated_slot)
            .map(|local| local.ty)
            .expect("updated local has a checked record type");
        let record_slots = entry_cfg
            .locals
            .iter()
            .filter(|local| local.ty == request_type)
            .map(|local| local.slot)
            .collect::<Vec<_>>();
        assert_eq!(record_slots.len(), 2);
        assert!(record_slots.contains(&updated_slot));
        assert!(
            record_slots
                .iter()
                .all(|slot| selection.locals.contains_key(slot)),
            "record_slots={record_slots:?}, updated_slot={updated_slot:?}, selected_locals={:?}, cfg_locals={:?}",
            selection.locals,
            entry_cfg
                .locals
                .iter()
                .map(|local| (local.slot, local.binding, local.ty))
                .collect::<Vec<_>>()
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_copied_record_preserves_array_value_semantics() {
        crate::isolate_test!(
            native_backend_copied_record_preserves_array_value_semantics,
            __isolated_body_native_backend_copied_record_preserves_array_value_semantics
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_copied_record_preserves_array_value_semantics() {
        let package = TempPackage::new(
            r#"struct Request { score: int, items: [int] }
func main() -> int {
    let mut items = [10]
    let original = Request { score: 3, items: items }
    let mut updated = original
    updated.score = 9
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    items[0] = 15
    if (churn == "") { return 1 }
    if (original.score != 3) { return 2 }
    if (updated.score != 9) { return 3 }
    if (items[0] != 15) { return 4 }
    if (original.items[0] != 10) { return 5 }
    if (updated.items[0] != 10) { return 6 }
    return 42
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("main exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("entry has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layout is available");
        let selection =
            crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        let record_type = entry_cfg
            .locals
            .iter()
            .find(|local| {
                entry_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        matches!(&instruction.kind, crate::cfg_ir::CfgInstructionKind::StructSet { slot, .. } if *slot == local.slot)
                    })
            })
            .map(|local| local.ty)
            .expect("updated record local exists");
        let record_slots = entry_cfg
            .locals
            .iter()
            .filter(|local| local.ty == record_type)
            .map(|local| local.slot)
            .collect::<Vec<_>>();
        assert_eq!(record_slots.len(), 2);
        assert!(
            record_slots
                .iter()
                .all(|slot| selection.locals.contains_key(slot)),
            "record locals were not both selected: {:?}",
            selection.locals
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_reference_record_replace_preserves_value_copy() {
        crate::isolate_test!(
            native_nested_reference_record_replace_preserves_value_copy,
            __isolated_body_native_nested_reference_record_replace_preserves_value_copy
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_reference_record_replace_preserves_value_copy() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
struct Envelope { status: int, request: Request }
struct Holder { envelope: Envelope }
func churn() -> string {
    mut index = 0
    mut text = ""
    while index < 2200 {
        text = text + "x"
        index = index + 1
    }
    return text
}
func main() -> int {
    var holder = Holder { envelope: Envelope { status: 12, request: Request { score: 10, label: "original" } } }
    let original = holder
    let replacement = Request { score: 20, label: churn() }
    holder.envelope.request = replacement
    let pressure = churn()
    if (pressure != "" && original.envelope.request.label == "original" && holder.envelope.request.label != "") {
        return original.envelope.status + original.envelope.request.score + holder.envelope.request.score
    }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layouts are available");
        let nested_updates = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .filter_map(|instruction| {
                let (
                    Some(result),
                    crate::cfg_ir::CfgInstructionKind::StructReplace {
                        receiver,
                        field_index,
                        field_type,
                        value,
                        ..
                    },
                ) = (instruction.result, &instruction.kind)
                else {
                    return None;
                };
                layouts
                    .record(receiver.ty)
                    .and_then(|layout| layout.fields.get(*field_index))
                    .is_some_and(|field| {
                        field.type_id == *field_type
                            && field.type_id == value.ty
                            && matches!(
                                field.shape,
                                crate::native_frame_layout::NativeFrameValueShape::Record(type_id)
                                    if type_id == value.ty
                                        && layouts.is_inline_word_record(type_id)
                            )
                    })
                    .then_some((result.id, value.id))
            })
            .collect::<Vec<_>>();
        assert_eq!(
            nested_updates.len(),
            2,
            "both projected record fields use typed updates"
        );
        let selected = crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        for (result, replacement) in nested_updates {
            assert!(
                selected.values.contains(&result),
                "nested update result {result:?} was not selected; selected={:?}",
                selected.values
            );
            assert!(
                selected.values.contains(&replacement),
                "nested replacement {replacement:?} was not selected; selected={:?}",
                selected.values
            );
        }

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let (native, native_value_collection_due) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                false,
            )
            .expect("Cranelift nested record update succeeds");
            (result, native_session.native_value_collection_due())
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
        assert!(
            !native_value_collection_due,
            "record reference fields remain rooted across collection pressure"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_updates_inline_reference_record_local() {
        crate::isolate_test!(
            native_backend_updates_inline_reference_record_local,
            __isolated_body_native_backend_updates_inline_reference_record_local
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_updates_inline_reference_record_local() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
func main() -> int {
    var state = Request { score: 10, label: "old" }
    state.label = "new"
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && state.label == "new") { return state.score + 32; }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record layouts are available");
        let selected = crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        let mutating_slots = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .filter_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::StructSet { slot, .. } => Some(*slot),
                _ => None,
            })
            .collect::<Vec<_>>();
        assert_eq!(mutating_slots.len(), 1);
        assert!(selected.locals.contains_key(&mutating_slots[0]));

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_keeps_nested_reference_records_in_typed_frames() {
        crate::isolate_test!(
            native_backend_keeps_nested_reference_records_in_typed_frames,
            __isolated_body_native_backend_keeps_nested_reference_records_in_typed_frames
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_keeps_nested_reference_records_in_typed_frames() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
struct Envelope { status: int, request: Request }
func inspect(request: Request) -> int {
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && request.label == "retained") { return request.score; }
    return 0
}
func main() -> int {
    let envelope = Envelope { status: 32, request: Request { score: 10, label: "retained" } }
    return inspect(envelope.request) + 32
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let inspect = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("inspect")
            .expect("inspect declaration exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("checked entry has a CFG");
        let inspect_cfg = cfg
            .function_by_declaration(inspect)
            .expect("inspect has a CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested record layouts are available");
        let parent = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::MakeStruct { declaration, .. }
                    if declaration.item_index
                        == checked.module_analysis().module_symbols[entry_module.index()]
                            .declaration("Envelope")
                            .expect("Envelope declaration exists")
                            .item_index =>
                {
                    instruction.result.map(|value| value.id)
                }
                _ => None,
            })
            .expect("parent record construction exists");
        let nested_projection = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::StructField { name, .. }
                    if name == "request" =>
                {
                    instruction.result.map(|value| value.id)
                }
                _ => None,
            })
            .expect("nested record projection exists");
        let direct_targets_for = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let direct_targets = std::collections::HashMap::from([
            (entry, direct_targets_for(entry_cfg)),
            (inspect, direct_targets_for(inspect_cfg)),
        ]);
        let frame_parameters = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &[entry_cfg, inspect_cfg],
            entry,
            &std::collections::HashSet::new(),
            &layouts,
            &direct_targets,
        );
        assert_eq!(
            frame_parameters.get(&inspect),
            Some(&std::collections::HashSet::from([0]))
        );
        let frame_call_uses = crate::native_baseline::native_frame_call_argument_uses(
            &cfg,
            entry_cfg,
            direct_targets
                .get(&entry)
                .expect("entry call targets exist"),
            &frame_parameters,
        );
        let selected = crate::native_baseline::inline_record_values_with_calls(
            &cfg,
            entry_cfg,
            &layouts,
            &[],
            &frame_call_uses,
        );
        assert!(selected.values.contains(&parent));
        assert!(selected.values.contains(&nested_projection));

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let (native, native_value_collection_due) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                false,
            )
            .expect("Cranelift entry succeeds");
            (result, native_session.native_value_collection_due())
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
        assert!(
            !native_value_collection_due,
            "callee allocation pressure must cross and service native-value sweep intervals"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_frame_layout_uses_checked_source_schema_without_a_constructor() {
        crate::isolate_test!(
            native_frame_layout_uses_checked_source_schema_without_a_constructor,
            __isolated_body_native_frame_layout_uses_checked_source_schema_without_a_constructor
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_frame_layout_uses_checked_source_schema_without_a_constructor() {
        let package = TempPackage::new(
            "struct Request { score: int, label: string } func read(request: Request) -> int { return request.score; } func main() -> int { return 0; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let read = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .expect("reader declaration exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let reader = cfg
            .function_by_declaration(read)
            .expect("reader CFG exists");
        let record_type = reader.parameters[0].ty;
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked source schema builds a native frame layout");
        let layout = layouts
            .record(record_type)
            .expect("layout comes from checked declaration without MakeStruct");
        assert_eq!(layout.fields.len(), 2);
        assert_eq!(layout.fields[0].name, "score");
        assert_eq!(
            layout.fields[0].shape,
            crate::native_frame_layout::NativeFrameValueShape::Scalar
        );
        assert_eq!(layout.fields[1].name, "label");
        assert_eq!(
            layout.fields[1].shape,
            crate::native_frame_layout::NativeFrameValueShape::Reference
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter() {
        crate::isolate_test!(native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter, __isolated_body_native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter()
     {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct StructAuditHost {
            calls: usize,
        }

        impl HostFunctions for StructAuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected nominal-struct audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected nominal-struct audit host call".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(0))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; struct Pair { left: int, right: int } struct Inner { left: int, right: int } struct Outer { inner: Inner, extra: int } func makePair() -> Pair { return Pair { left: 19, right: 23 }; } func makeOuter() -> Outer { return Outer { inner: Inner { left: 1, right: 2 }, extra: 3 }; } func nestedTotal(inner: Inner) -> int { return inner.left + inner.right; } func inspect(framePair: Pair, ownerPair: Pair) -> Pair { let left = framePair.left; return ownerPair; } func total(pair: Pair) -> int { return pair.left + pair.right; } func forward(pair: Pair) -> int { return total(pair); } func alternate(pair: Pair) -> int { return pair.left - pair.right; } func dynamicEntry() -> int { let mut selected: func(Pair) -> int = total; selected = alternate; return selected(Pair { left: 42, right: 20 }); } func main() -> int { let pair: Pair = Pair { right: 20, left: 22 }; let framePair: Pair = Pair { right: 20, left: 22 }; record(1); let returned: Pair = inspect(pair, pair); let callPair: Pair = makePair(); let outer: Outer = makeOuter(); return total(returned) + total(callPair) + forward(framePair) - 84 + nestedTotal(outer.inner) + outer.extra; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("nominal-struct package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("nominal-struct package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("nominal-struct package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("nominal-struct entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("nominal-struct package lowers to checked CFG");
        let total_declaration = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("total")
            .expect("nominal-struct callee exists");
        let make_pair_declaration = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("makePair")
            .expect("typed-frame return callee exists");
        let make_outer_declaration = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("makeOuter")
            .expect("nested typed-frame return callee exists");
        let nested_total_declaration = checked.module_analysis().module_symbols
            [entry_module.index()]
        .declaration("nestedTotal")
        .expect("nested typed-frame argument callee exists");
        let inspect_declaration = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("inspect")
            .expect("mixed-ownership nominal-struct callee exists");
        let forward_declaration = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("forward")
            .expect("frame-forwarding synchronous callee exists");
        let dynamic_entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("dynamicEntry")
            .expect("multi-target dynamic entry exists");
        let inspect_cfg = cfg
            .function_by_declaration(inspect_declaration)
            .expect("mixed-ownership callee has checked CFG");
        let forward_cfg = cfg
            .function_by_declaration(forward_declaration)
            .expect("frame-forwarding callee has checked CFG");
        let total_cfg = cfg
            .function_by_declaration(total_declaration)
            .expect("nominal-struct callee has checked CFG");
        let make_pair_cfg = cfg
            .function_by_declaration(make_pair_declaration)
            .expect("typed-frame return callee has checked CFG");
        let make_outer_cfg = cfg
            .function_by_declaration(make_outer_declaration)
            .expect("nested typed-frame return callee has checked CFG");
        let nested_total_cfg = cfg
            .function_by_declaration(nested_total_declaration)
            .expect("nested typed-frame argument callee has checked CFG");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("nominal-struct entry has checked CFG");
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
                .expect("nominal-struct parameter has a checked frame layout");
        let parameter_selection =
            crate::native_baseline::inline_record_values(&cfg, total_cfg, &frame_layouts, &[]);
        assert_eq!(parameter_selection.parameter_roots.len(), 1);
        let parameter_slot = total_cfg
            .slot_for_binding(total_cfg.parameters[0].binding)
            .expect("nominal-struct parameter has a local slot");
        assert_eq!(
            parameter_selection.locals.get(&parameter_slot),
            parameter_selection.parameter_roots.get(&parameter_slot)
        );
        let resolved_callees = |function: &crate::cfg_ir::TypedCfgFunction| {
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = resolved_callees(function);
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let forward_resolved_callees = resolved_callees(forward_cfg);
        let forward_callee = forward_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(|instruction| {
                if let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind {
                    Some(callee.id)
                } else {
                    None
                }
            })
            .expect("forward directly calls total");
        assert_eq!(
            forward_resolved_callees.get(&forward_callee),
            Some(&total_declaration)
        );
        let function_target_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_outer_declaration, direct_call_targets(make_outer_cfg)),
            (
                nested_total_declaration,
                direct_call_targets(nested_total_cfg),
            ),
            (inspect_declaration, direct_call_targets(inspect_cfg)),
            (total_declaration, direct_call_targets(total_cfg)),
            (forward_declaration, direct_call_targets(forward_cfg)),
            (make_pair_declaration, direct_call_targets(make_pair_cfg)),
        ]);
        let reachable = [
            main_cfg,
            inspect_cfg,
            total_cfg,
            forward_cfg,
            make_pair_cfg,
            make_outer_cfg,
            nested_total_cfg,
        ];
        let frame_parameter_indices = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &reachable,
            main,
            &std::collections::HashSet::new(),
            &frame_layouts,
            &function_target_facts,
        );
        assert_eq!(
            frame_parameter_indices.get(&total_declaration),
            Some(&std::collections::HashSet::from([0]))
        );
        assert_eq!(
            frame_parameter_indices.get(&forward_declaration),
            Some(&std::collections::HashSet::from([0]))
        );
        let frame_return_declarations = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &reachable,
            main,
            &std::collections::HashSet::new(),
            &frame_layouts,
            &function_target_facts,
            &frame_parameter_indices,
        );
        assert!(frame_return_declarations.contains(&make_pair_declaration));
        assert!(frame_return_declarations.contains(&make_outer_declaration));
        assert_eq!(
            frame_parameter_indices.get(&nested_total_declaration),
            Some(&std::collections::HashSet::from([0]))
        );
        let frame_calls = main_cfg
            .blocks
            .iter()
            .flat_map(|block| {
                block
                    .instructions
                    .iter()
                    .enumerate()
                    .filter_map(move |(index, instruction)| {
                        let crate::cfg_ir::CfgInstructionKind::Call { callee, arguments } =
                            &instruction.kind
                        else {
                            return None;
                        };
                        let argument = arguments.first()?.value;
                        (arguments.len() == 1 && argument.ty == total_cfg.parameters[0].ty)
                            .then_some((block.id, index, argument.id, callee.id))
                    })
            })
            .collect::<Vec<_>>();
        assert_eq!(
            frame_calls.len(),
            3,
            "main calls total for both owner records and the returned frame"
        );
        let main_resolved_callees = resolved_callees(main_cfg);
        let callable_targets = frame_calls
            .iter()
            .map(|(_, _, _, callee)| {
                (
                    *callee,
                    vec![
                        *main_resolved_callees
                            .get(callee)
                            .expect("main call resolves to a checked declaration"),
                    ],
                )
            })
            .collect::<std::collections::HashMap<_, _>>();
        let frame_call_argument_uses = crate::native_baseline::native_frame_call_argument_uses(
            &cfg,
            main_cfg,
            &callable_targets,
            &frame_parameter_indices,
        );
        let projection_only_selection =
            crate::native_baseline::inline_record_values(&cfg, main_cfg, &frame_layouts, &[]);
        assert!(
            frame_calls
                .iter()
                .all(|(_, _, argument, _)| !projection_only_selection.values.contains(argument))
        );
        let caller_selection = crate::native_baseline::inline_record_values_with_calls(
            &cfg,
            main_cfg,
            &frame_layouts,
            &[],
            &frame_call_argument_uses,
        );
        assert!(
            frame_call_argument_uses
                .iter()
                .any(|(_, _, argument)| caller_selection.values.contains(argument))
        );
        let inspect_parameter_indices = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &[inspect_cfg],
            main,
            &std::collections::HashSet::new(),
            &frame_layouts,
            &std::collections::HashMap::new(),
        );
        assert_eq!(
            inspect_parameter_indices.get(&inspect_declaration),
            Some(&std::collections::HashSet::from([0]))
        );
        let (mixed_call_block, mixed_call_index, mixed_call_argument, mixed_call_callee) = main_cfg
            .blocks
            .iter()
            .find_map(|block| {
                block
                    .instructions
                    .iter()
                    .enumerate()
                    .find_map(|(index, instruction)| {
                        let crate::cfg_ir::CfgInstructionKind::Call { callee, arguments } =
                            &instruction.kind
                        else {
                            return None;
                        };
                        (arguments.len() == 2
                            && arguments[0].value.ty == inspect_cfg.parameters[0].ty
                            && arguments[1].value.ty == inspect_cfg.parameters[1].ty)
                            .then_some((block.id, index, arguments[0].value.id, callee.id))
                    })
            })
            .expect("main passes one Pair through mixed frame and owner parameters");
        let mixed_callable_targets =
            std::collections::HashMap::from([(mixed_call_callee, vec![inspect_declaration])]);
        let mixed_frame_call_uses = crate::native_baseline::native_frame_call_argument_uses(
            &cfg,
            main_cfg,
            &mixed_callable_targets,
            &inspect_parameter_indices,
        );
        assert!(mixed_frame_call_uses.contains(&(
            mixed_call_block,
            mixed_call_index,
            mixed_call_argument
        )));
        let mixed_call_selection = crate::native_baseline::inline_record_values_with_calls(
            &cfg,
            main_cfg,
            &frame_layouts,
            &[],
            &mixed_frame_call_uses,
        );
        assert!(!mixed_call_selection.values.contains(&mixed_call_argument));

        let (interpreted, interpreter_calls) = {
            let mut host = StructAuditHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links nominal-struct host ABI");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter executes typed struct construction and field access");
            drop(interpreter);
            (result, host.calls)
        };
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_host = StructAuditHost::default();
        let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
            &mut backend,
            &cfg,
            &mut native_host,
        )
        .expect("native session links nominal-struct host ABI");
        let native = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            main,
            false,
        )
        .expect("Cranelift constructs, roots, passes, and reads the nominal struct");
        let dynamic_native = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            dynamic_entry,
            false,
        )
        .expect("native-code reuse keeps dynamic owner-handle ABI compatible");
        drop(native_session);

        assert_eq!(interpreted, RuntimeValue::Integer(48));
        assert_eq!(native, interpreted);
        assert_eq!(dynamic_native, RuntimeValue::Integer(22));
        assert_eq!(interpreter_calls, 1);
        assert_eq!(native_host.calls, interpreter_calls);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_owner_nested_record_materializes_for_typed_call() {
        crate::isolate_test!(
            native_async_owner_nested_record_materializes_for_typed_call,
            __isolated_body_native_async_owner_nested_record_materializes_for_typed_call
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_owner_nested_record_materializes_for_typed_call() {
        let package = TempPackage::new(
            "struct Inner { left: int, right: int } struct Outer { inner: Inner, extra: int } async func makeOuter() -> Outer { return Outer { inner: Inner { left: 19, right: 20 }, extra: 3 }; } func nestedTotal(inner: Inner) -> int { return inner.left + inner.right; } async func main() -> int { let outer = await makeOuter(); return nestedTotal(outer.inner) + outer.extra; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let nested_total_declaration = checked.module_analysis().module_symbols
            [entry_module.index()]
        .declaration("nestedTotal")
        .expect("nested typed-frame callee exists");
        let main_cfg = cfg
            .function_by_declaration(entry)
            .expect("async entry has checked CFG");
        let nested_total_cfg = cfg
            .function_by_declaration(nested_total_declaration)
            .expect("nested typed-frame callee has checked CFG");
        let frame_layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
                .expect("record frame layouts are available");
        let frame_parameter_indices = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &[nested_total_cfg],
            entry,
            &std::collections::HashSet::new(),
            &frame_layouts,
            &std::collections::HashMap::new(),
        );
        assert_eq!(
            frame_parameter_indices.get(&nested_total_declaration),
            Some(&std::collections::HashSet::from([0]))
        );
        let (call_block, call_index, call_argument, call_callee) = main_cfg
            .blocks
            .iter()
            .find_map(|block| {
                let resolved = block
                    .instructions
                    .iter()
                    .filter_map(|instruction| {
                        let (
                            Some(result),
                            crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                                ModuleBinding::Declaration(declaration),
                            )),
                        ) = (instruction.result, &instruction.kind)
                        else {
                            return None;
                        };
                        Some((result.id, *declaration))
                    })
                    .collect::<std::collections::HashMap<_, _>>();
                block
                    .instructions
                    .iter()
                    .enumerate()
                    .find_map(|(index, instruction)| {
                        let crate::cfg_ir::CfgInstructionKind::Call { callee, arguments } =
                            &instruction.kind
                        else {
                            return None;
                        };
                        (resolved.get(&callee.id) == Some(&nested_total_declaration)
                            && arguments.len() == 1)
                            .then(|| (block.id, index, arguments[0].value.id, callee.id))
                    })
            })
            .expect("main calls nestedTotal directly");
        let call_targets =
            std::collections::HashMap::from([(call_callee, vec![nested_total_declaration])]);
        let frame_call_uses = crate::native_baseline::native_frame_call_argument_uses(
            &cfg,
            main_cfg,
            &call_targets,
            &frame_parameter_indices,
        );
        assert!(frame_call_uses.contains(&(call_block, call_index, call_argument)));
        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_sync_activation_settles_before_resuming_synchronous_chain() {
        crate::isolate_test!(
            native_backend_sync_activation_settles_before_resuming_synchronous_chain,
            __isolated_body_native_backend_sync_activation_settles_before_resuming_synchronous_chain
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_sync_activation_settles_before_resuming_synchronous_chain() {
        let package = TempPackage::new(
            "var order: int = 0; async func child() -> int { order = order * 10 + 1; return 7; } func leaf() -> int { let spawned: Task<int> = child(); order = order * 10 + 2; return 40; } func parent() -> int { let value = leaf(); order = order * 10 + 3; return value + 2; } async func main() -> int { let value = parent(); return order * 1000 + value; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter completes the entry")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("Cranelift session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("Cranelift completes the entry")
        };

        assert_eq!(interpreted, RuntimeValue::Integer(123042));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_suspending_child_yields_to_synchronous_callers() {
        crate::isolate_test!(
            native_backend_suspending_child_yields_to_synchronous_callers,
            __isolated_body_native_backend_suspending_child_yields_to_synchronous_callers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_suspending_child_yields_to_synchronous_callers() {
        let package = TempPackage::new(
            "var order: int = 0; async func child() -> int { order = order * 10 + 1; let ready = await fetch(); order = order * 10 + 2; return ready; } func leaf() -> Task<int> { let spawned: Task<int> = child(); order = order * 10 + 3; return spawned; } func parent() -> Task<int> { let task = leaf(); order = order * 10 + 4; return task; } async func main() -> int { let task = parent(); order = order * 10 + 5; let value = await task; return order * 1000 + value; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let interpreted = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(42))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(42))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(13_452_042));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_sync_activation_chain_cancels_child_after_cleanup() {
        crate::isolate_test!(
            native_sync_activation_chain_cancels_child_after_cleanup,
            __isolated_body_native_sync_activation_chain_cancels_child_after_cleanup
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_sync_activation_chain_cancels_child_after_cleanup() {
        let package = TempPackage::new(
            "async func child() -> int { let cleanupValue = 73; defer { markCleanup(cleanupValue); } return await fetch(); } func leaf() -> Task<int> { return child(); } func parent() -> Task<int> { return leaf(); } async func main() -> int { let task = parent(); return await task; } func safe() -> int { return 7; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let cleanup_prelude = PreludeSymbols::from_functions([
            (
                "fetch",
                ExternalFunctionSignature {
                    parameters: Vec::new(),
                    result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
                },
            ),
            (
                "markCleanup",
                ExternalFunctionSignature {
                    parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            ),
        ])
        .expect("cleanup prelude signatures are unique");
        let mark_cleanup = cleanup_prelude
            .binding("markCleanup")
            .expect("cleanup observer is in the prelude");
        let checked = CheckedProgram::check(&session, &cleanup_prelude)
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("async entry exists");
        let safe = symbols
            .declaration("safe")
            .expect("recovery function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        struct CleanupHost {
            inner: AsyncEntryHost,
            mark_cleanup: crate::semantic::PreludeBindingId,
            cleanup_values: Vec<i64>,
        }
        impl HostFunctions for CleanupHost {
            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if function == ResolvedValue::Prelude(self.mark_cleanup) {
                    let [RuntimeValue::Integer(value)] = arguments else {
                        return Err("markCleanup expects one integer".to_owned());
                    };
                    self.cleanup_values.push(*value);
                    return Ok(RuntimeValue::Integer(0));
                }
                self.inner.call(function, arguments, tasks)
            }

            fn wait_for_event(
                &mut self,
                timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                self.inner.wait_for_event(timeout)
            }
        }

        let (interpreter_error, interpreter_cleanup, interpreter_recovery) = {
            let mut host = CleanupHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(42))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: true,
                },
                mark_cleanup,
                cleanup_values: Vec::new(),
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter host/runtime starts");
            let error = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect_err("host wait cancels the suspended child task");
            let recovery = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after child cancellation");
            drop(interpreter);
            (error.kind, host.cleanup_values, recovery)
        };

        let (native_error, native_cleanup, native_recovery) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = CleanupHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(42))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: true,
                },
                mark_cleanup,
                cleanup_values: Vec::new(),
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native host/runtime session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect_err("host wait cancels the suspended child task");
            let recovery = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after child cancellation");
            drop(native_session);
            (error.kind, host.cleanup_values, recovery)
        };

        assert!(matches!(interpreter_error, RuntimeErrorKind::Cancelled));
        assert!(matches!(native_error, RuntimeErrorKind::Cancelled));
        assert_eq!(interpreter_cleanup, vec![73]);
        assert_eq!(native_cleanup, interpreter_cleanup);
        assert_eq!(interpreter_recovery, RuntimeValue::Integer(7));
        assert_eq!(native_recovery, interpreter_recovery);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_sync_activation_uses_resolved_dynamic_async_target() {
        crate::isolate_test!(
            native_sync_activation_uses_resolved_dynamic_async_target,
            __isolated_body_native_sync_activation_uses_resolved_dynamic_async_target
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_sync_activation_uses_resolved_dynamic_async_target() {
        let package = TempPackage::new(
            "var order: int = 0; async func first(value: int) -> int { order = order * 10 + 1; return value; } async func second(value: int) -> int { order = order * 10 + 2; return value + 1; } func spawn(flag: bool) -> Task<int> { var operation = first; if flag { operation = second; } return operation(40); } func parent(flag: bool) -> Task<int> { return spawn(flag); } async func main() -> int { let task = parent(true); let value = await task; return order * 1000 + value; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(2_041));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_nested_projection_value_survives_suspend() {
        crate::isolate_test!(
            native_async_nested_projection_value_survives_suspend,
            __isolated_body_native_async_nested_projection_value_survives_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_nested_projection_value_survives_suspend() {
        let package = TempPackage::new(
            "struct Inner { left: int, right: int } struct Outer { inner: Inner, extra: int } async func main() -> int { let outer = Outer { inner: Inner { left: 19, right: 20 }, extra: 3 }; let inner = outer.inner; let ready = await fetch(); return inner.left + inner.right + ready; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(entry)
            .expect("async entry has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("record frame layouts are available");
        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(entry)
            })
            .expect("async entry has liveness facts");
        assert_eq!(liveness.suspensions.len(), 1);
        let selection = crate::native_baseline::inline_record_values(
            &cfg,
            main_cfg,
            &layouts,
            &liveness.suspensions,
        );
        let inline_projection_local = selection
            .locals
            .iter()
            .find_map(|(slot, root)| {
                main_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        instruction.result.is_some_and(|result| result.id == *root)
                            && matches!(
                                instruction.kind,
                                crate::cfg_ir::CfgInstructionKind::StructField { .. }
                            )
                    })
                    .then_some(*slot)
            })
            .expect("nested projection local uses an inline frame");
        assert!(
            liveness.suspensions[0]
                .live_slots
                .contains(&inline_projection_local)
        );

        let interpreted = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native async entry resumes with nested frame value")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_tagged_record_parameter_survives_suspend() {
        crate::isolate_test!(
            native_async_tagged_record_parameter_survives_suspend,
            __isolated_body_native_async_tagged_record_parameter_survives_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_tagged_record_parameter_survives_suspend() {
        let package = TempPackage::new(
            "struct Request { message: string? } async func read(request: Request) -> int { let ready = await fetch(); if (request.message ?? \"\") == \"kept\" { return ready + 39; } return 0; } async func main() -> int { let request = Request { message: \"kept\" }; return await read(request); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let read = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .expect("async projection function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let read_cfg = cfg
            .function_by_declaration(read)
            .expect("read has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request frame layout is available");
        let inline_selection =
            crate::native_baseline::inline_record_values(&cfg, read_cfg, &layouts, &[]);
        let request_slot = read_cfg
            .slot_for_binding(read_cfg.parameters[0].binding)
            .expect("request parameter has a local slot");
        assert!(inline_selection.parameter_roots.contains_key(&request_slot));
        let read_liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(read)
            })
            .expect("read has async liveness facts");
        assert_eq!(read_liveness.suspensions.len(), 1);

        let interpreted = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter completes tagged request projection after await")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native backend resumes tagged request projection after await")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_nested_tagged_record_parameter_survives_suspend() {
        crate::isolate_test!(
            native_async_nested_tagged_record_parameter_survives_suspend,
            __isolated_body_native_async_nested_tagged_record_parameter_survives_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_nested_tagged_record_parameter_survives_suspend() {
        let package = TempPackage::new(
            "struct Note { message: string? } struct Request { score: int, note: Note } async func read(request: Request) -> int { let ready = await fetch(); mut index = 0; mut latest: func(int) -> int = (amount: int) => amount; while index < 2200 { mut captured = index; let next: func(int) -> int = (amount: int) => { captured = captured + amount; return captured; }; latest = next; index = index + 1; } if (latest(0) == 2199 && (request.note.message ?? \"\") == \"kept\") { return ready + request.score; } return 0; } async func main() -> int { let note = Note { message: \"kept\" }; let request = Request { score: 39, note: note }; return await read(request); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let read = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .expect("async projection function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let read_cfg = cfg
            .function_by_declaration(read)
            .expect("read has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested request frame layout is available");
        let request_type = read_cfg.parameters[0].ty;
        assert!(layouts.is_flat_projection_frame_record(request_type));
        let inline_selection =
            crate::native_baseline::inline_record_values(&cfg, read_cfg, &layouts, &[]);
        let request_slot = read_cfg
            .slot_for_binding(read_cfg.parameters[0].binding)
            .expect("request parameter has a local slot");
        assert!(inline_selection.parameter_roots.contains_key(&request_slot));
        let read_liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(read)
            })
            .expect("read has async liveness facts");
        assert_eq!(read_liveness.suspensions.len(), 1);
        assert!(
            read_liveness.suspensions[0]
                .live_slots
                .contains(&request_slot)
        );

        let (interpreted, interpreter_collections, interpreter_wait_calls) = {
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            let result = interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter restores nested tagged request after await");
            let collections = interpreter.runtime_heap_gc_stats();
            drop(interpreter);
            (result, collections, host.wait_calls)
        };
        let (native, native_collections, native_wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native backend restores nested tagged request after await");
            let collections = native_session.runtime_heap_gc_stats();
            drop(native_session);
            (result, collections, host.wait_calls)
        };
        assert_eq!(interpreter_wait_calls, 1);
        assert_eq!(native_wait_calls, 1);
        assert!(interpreter_collections.0 > 0);
        assert!(interpreter_collections.1 > 0);
        assert!(native_collections.0 > 0);
        assert!(native_collections.1 > 0);
        eprintln!(
            "Nested tagged request GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_collections.0,
            interpreter_collections.1,
            native_collections.0,
            native_collections.1
        );
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_nested_tagged_local_record_survives_suspend() {
        crate::isolate_test!(
            native_async_nested_tagged_local_record_survives_suspend,
            __isolated_body_native_async_nested_tagged_local_record_survives_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_nested_tagged_local_record_survives_suspend() {
        let package = TempPackage::new(
            r#"
struct Note { message: string? }
struct Request { score: int, note: Note }

async func read() -> int {
    let note = Note { message: "kept" }
    let request = Request { score: 39, note: note }
    let ready = await fetch()
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    if (latest(0) == 2199 && (request.note.message ?? "") == "kept") {
        return ready + request.score
    }
    return 0
}

async func main() -> int { return await read() }
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let read = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .expect("async local-frame function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let read_cfg = cfg
            .function_by_declaration(read)
            .expect("read has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested request frame layout is available");
        let request_local = read_cfg
            .locals
            .iter()
            .find(|local| {
                layouts.record(local.ty).is_some_and(|layout| {
                    layout.fields.len() == 2
                        && layout.fields[0].name == "score"
                        && layout.fields[1].name == "note"
                })
            })
            .expect("read owns the constructed nested Request local");
        assert!(layouts.is_flat_projection_frame_record(request_local.ty));
        let inline_selection =
            crate::native_baseline::inline_record_values(&cfg, read_cfg, &layouts, &[]);
        assert!(inline_selection.locals.contains_key(&request_local.slot));
        let read_liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(read)
            })
            .expect("read has async liveness facts");
        assert_eq!(read_liveness.suspensions.len(), 1);
        assert!(
            read_liveness.suspensions[0]
                .live_slots
                .contains(&request_local.slot)
        );

        let (interpreted, interpreter_collections, interpreter_wait_calls) = {
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            let result = interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter restores nested tagged local after await");
            let collections = interpreter.runtime_heap_gc_stats();
            drop(interpreter);
            (result, collections, host.wait_calls)
        };
        let (native, native_collections, native_wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("Cranelift restores nested tagged local after await");
            let collections = native_session.runtime_heap_gc_stats();
            drop(native_session);
            (result, collections, host.wait_calls)
        };
        assert_eq!(interpreter_wait_calls, 1);
        assert_eq!(native_wait_calls, 1);
        assert!(interpreter_collections.0 > 0);
        assert!(interpreter_collections.1 > 0);
        assert!(native_collections.0 > 0);
        assert!(native_collections.1 > 0);
        eprintln!(
            "Nested tagged local GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_collections.0,
            interpreter_collections.1,
            native_collections.0,
            native_collections.1
        );
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_local_tagged_record_spills_across_suspend() {
        crate::isolate_test!(
            native_local_tagged_record_spills_across_suspend,
            __isolated_body_native_local_tagged_record_spills_across_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_local_tagged_record_spills_across_suspend() {
        let package = TempPackage::new(
            "struct Request { score: int, message: string? } async func main() -> int { let absent = Request { score: 20, message: null }; let present = Request { score: 21, message: \"kept\" }; let ready = await fetch(); mut index = 0; mut churn = \"\"; while index < 2200 { churn = churn + \"x\"; index = index + 1; } if (churn != \"\" && (absent.message ?? \"\") == \"\" && (present.message ?? \"\") == \"kept\") { return ready + 39; } return 0; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(entry)
            .expect("main has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request frame layout is available");
        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(entry)
            })
            .expect("main has async liveness facts");
        assert_eq!(liveness.suspensions.len(), 1);
        let selection = crate::native_baseline::inline_record_values(
            &cfg,
            main_cfg,
            &layouts,
            &liveness.suspensions,
        );
        let request_type = main_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(
                |instruction| match (&instruction.result, &instruction.kind) {
                    (Some(result), crate::cfg_ir::CfgInstructionKind::MakeStruct { .. })
                        if layouts.record(result.ty).is_some() =>
                    {
                        Some(result.ty)
                    }
                    _ => None,
                },
            )
            .expect("request type is constructed");
        let request_slots = main_cfg
            .locals
            .iter()
            .filter(|local| local.ty == request_type)
            .map(|local| local.slot)
            .collect::<Vec<_>>();
        assert_eq!(request_slots.len(), 2);
        for slot in request_slots {
            assert!(selection.locals.contains_key(&slot));
            assert!(liveness.suspensions[0].live_slots.contains(&slot));
        }

        let (interpreted, interpreter_waited) = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            let result = interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter resumes local tagged records");
            drop(interpreter);
            (result, host.pending.is_none() && host.outcome.is_none())
        };
        let (native, native_waited) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native async entry restores local tagged records");
            drop(native_session);
            (result, host.pending.is_none() && host.outcome.is_none())
        };
        assert!(interpreter_waited);
        assert!(native_waited);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_unique_local_tagged_record_updates_keep_frame_roots() {
        crate::isolate_test!(
            native_unique_local_tagged_record_updates_keep_frame_roots,
            __isolated_body_native_unique_local_tagged_record_updates_keep_frame_roots
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_unique_local_tagged_record_updates_keep_frame_roots() {
        let package = TempPackage::new(
            r#"struct Request { score: int, message: string? }
func main() -> int {
    var state = Request { score: 3, message: null }
    state.message = "discarded"
    state.message = null
    state.message = "kept"
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && (state.message ?? "") == "kept") { return state.score + 39; }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("entry has a checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request frame layout is available");
        let selection =
            crate::native_baseline::inline_record_values(&cfg, entry_cfg, &layouts, &[]);
        let request_type = entry_cfg
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(
                |instruction| match (&instruction.result, &instruction.kind) {
                    (Some(result), crate::cfg_ir::CfgInstructionKind::MakeStruct { .. })
                        if layouts.record(result.ty).is_some() =>
                    {
                        Some(result.ty)
                    }
                    _ => None,
                },
            )
            .expect("request type is constructed");
        let state_slot = entry_cfg
            .locals
            .iter()
            .find(|local| local.ty == request_type)
            .map(|local| local.slot)
            .expect("request local is declared");
        assert!(
            selection.locals.contains_key(&state_slot),
            "the uniquely owned tagged local is selected into its checked frame"
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_preserves_nominal_string_fields_across_host_safepoints() {
        crate::isolate_test!(
            native_backend_preserves_nominal_string_fields_across_host_safepoints,
            __isolated_body_native_backend_preserves_nominal_string_fields_across_host_safepoints
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_preserves_nominal_string_fields_across_host_safepoints() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "measure".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct StructStringHost {
            audit_module: Option<usize>,
            text_module: Option<usize>,
            calls: Vec<&'static str>,
        }

        impl HostFunctions for StructStringHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() != 2 {
                    return Err("expected audit and text host modules".to_owned());
                }
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.audit" if module.spec == audit_module_spec() => {
                            self.audit_module = Some(module.id.index());
                        }
                        "intrinsic.text" if module.spec == text_module_spec() => {
                            self.text_module = Some(module.id.index());
                        }
                        _ => return Err("unexpected nominal String host ABI".to_owned()),
                    }
                }
                if self.audit_module.is_some() && self.text_module.is_some() {
                    Ok(())
                } else {
                    Err("required nominal String host ABI is missing".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected nominal String host function".to_owned());
                };
                if Some(id.module().index()) == self.audit_module
                    && id.ordinal() == 0
                    && matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    self.calls.push("audit");
                    return Ok(RuntimeValue::Integer(0));
                }
                if Some(id.module().index()) == self.text_module && id.ordinal() == 0 {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("nominal String field was not passed as String".to_owned());
                    };
                    if value.as_ref() != "payload" {
                        return Err("nominal String field contents changed".to_owned());
                    }
                    self.calls.push("measure");
                    return Ok(RuntimeValue::Integer(value.len() as i64));
                }
                Err("unexpected nominal String host arguments".to_owned())
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; import { measureText } from \"std.text\"; struct Label { name: string, code: int } func readName(label: Label) -> string { return label.name; } func main() -> int { let label: Label = Label { code: 35, name: \"payload\" }; record(1); return label.code + measureText(readName(label)); }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();
        fs::write(
            package.stdlib().join("text.vj"),
            "import { measure } from \"intrinsic.text\"; export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        let modules = vec![audit_module_spec(), text_module_spec()];
        let mut interpreter_host = StructStringHost::default();
        let mut native_host = StructStringHost::default();
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            modules,
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
        assert_eq!(interpreter_host.calls, ["audit", "measure"]);
        assert_eq!(native_host.calls, interpreter_host.calls);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_constructs_and_indexes_nominal_struct_arrays() {
        crate::isolate_test!(
            native_backend_constructs_and_indexes_nominal_struct_arrays,
            __isolated_body_native_backend_constructs_and_indexes_nominal_struct_arrays
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_constructs_and_indexes_nominal_struct_arrays() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "measure".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct StructArrayHost {
            audit_module: Option<usize>,
            text_module: Option<usize>,
            calls: Vec<&'static str>,
        }

        impl HostFunctions for StructArrayHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() != 2 {
                    return Err("expected audit and text host modules".to_owned());
                }
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.audit" if module.spec == audit_module_spec() => {
                            self.audit_module = Some(module.id.index());
                        }
                        "intrinsic.text" if module.spec == text_module_spec() => {
                            self.text_module = Some(module.id.index());
                        }
                        _ => return Err("unexpected struct-array host ABI".to_owned()),
                    }
                }
                if self.audit_module.is_some() && self.text_module.is_some() {
                    Ok(())
                } else {
                    Err("required struct-array host ABI is missing".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected struct-array host function".to_owned());
                };
                if Some(id.module().index()) == self.audit_module
                    && id.ordinal() == 0
                    && matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    self.calls.push("audit");
                    return Ok(RuntimeValue::Integer(0));
                }
                if Some(id.module().index()) == self.text_module && id.ordinal() == 0 {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("indexed struct String field was not a String".to_owned());
                    };
                    if value.as_ref() != "payload" {
                        return Err("indexed struct String field contents changed".to_owned());
                    }
                    self.calls.push("measure");
                    return Ok(RuntimeValue::Integer(value.len() as i64));
                }
                Err("unexpected struct-array host arguments".to_owned())
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; import { measureText } from \"std.text\"; struct Label { name: string, code: int } func main() -> int { let labels: [Label] = [Label { code: 10, name: \"first\" }, Label { code: 35, name: \"payload\" }]; record(1); let selected = labels[1]; return selected.code + measureText(selected.name); }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();
        fs::write(
            package.stdlib().join("text.vj"),
            "import { measure } from \"intrinsic.text\"; export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        let modules = vec![audit_module_spec(), text_module_spec()];
        let mut interpreter_host = StructArrayHost::default();
        let mut native_host = StructArrayHost::default();
        let (interpreted, native) = run_interpreter_and_native_entry_with_host(
            &package,
            modules,
            &PreludeSymbols::default(),
            &mut interpreter_host,
            &mut native_host,
        );
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
        assert_eq!(interpreter_host.calls, ["audit", "measure"]);
        assert_eq!(native_host.calls, interpreter_host.calls);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_constructs_capturing_route_handler_fields_after_host_effects() {
        crate::isolate_test!(native_backend_constructs_capturing_route_handler_fields_after_host_effects, __isolated_body_native_backend_constructs_capturing_route_handler_fields_after_host_effects);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_constructs_capturing_route_handler_fields_after_host_effects()
    {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected Route audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected Route audit host call".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(0))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; struct Route { path: string, handler: (int) -> int } func main() -> int { record(1); let bias = 1; let routes: [Route] = [Route { path: \"/health\", handler: (value: int) => value + bias }]; return 0; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .unwrap();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("Route-shaped package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("Route-shaped package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("Route-shaped package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("Route-shaped entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("Route-shaped package lowers to checked CFG");

        let (interpreted, interpreter_calls) = {
            let mut host = AuditHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links the audit host ABI");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter executes the Route-shaped program");
            drop(interpreter);
            (result, host.calls)
        };
        assert_eq!(interpreted, RuntimeValue::Integer(0));
        assert_eq!(interpreter_calls, 1);

        let (native, native_calls) = {
            let mut host = AuditHost::default();
            let result = crate::execution_backend::execute_entry(&cfg, main, &mut host, false)
                .expect("Cranelift stores the captured handler in its Route value");
            (result, host.calls)
        };
        assert_eq!(native, interpreted);
        assert_eq!(native_calls, 1);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_stores_server_task_and_reaches_listener_boundary() {
        crate::isolate_test!(
            native_backend_stores_server_task_and_reaches_listener_boundary,
            __isolated_body_native_backend_stores_server_task_and_reaches_listener_boundary
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_stores_server_task_and_reaches_listener_boundary() {
        #[derive(Default)]
        struct RealRouteHost {
            effect_path: PathBuf,
            filesystem_module: Option<usize>,
            create_directory_ordinal: Option<usize>,
            string_module: Option<usize>,
            split_ordinal: Option<usize>,
            starts_with_ordinal: Option<usize>,
            route_index_module: Option<usize>,
            compile_routes_ordinal: Option<usize>,
            resolve_route_ordinal: Option<usize>,
            http_module: Option<usize>,
            serve_http_ordinal: Option<usize>,
            filesystem_calls: usize,
            compile_routes_calls: usize,
            call_order: Vec<&'static str>,
        }

        impl HostFunctions for RealRouteHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.fs" => {
                            self.filesystem_module = Some(module.id.index());
                            self.create_directory_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "createDirectory");
                        }
                        "intrinsic.httpRouter" => {
                            self.route_index_module = Some(module.id.index());
                            self.compile_routes_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "compileRoutes");
                            self.resolve_route_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "resolveRoute");
                        }
                        "intrinsic.string" => {
                            self.string_module = Some(module.id.index());
                            self.split_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "split");
                            self.starts_with_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "startsWith");
                        }
                        "intrinsic.http" => {
                            self.http_module = Some(module.id.index());
                            self.serve_http_ordinal = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "serveHttp");
                        }
                        _ => {}
                    }
                }
                if self.filesystem_module.is_some()
                    && self.create_directory_ordinal.is_some()
                    && self.route_index_module.is_some()
                    && self.compile_routes_ordinal.is_some()
                    && self.resolve_route_ordinal.is_some()
                    && self.string_module.is_some()
                    && self.split_ordinal.is_some()
                    && self.starts_with_ordinal.is_some()
                    && self.http_module.is_some()
                    && self.serve_http_ordinal.is_some()
                {
                    Ok(())
                } else {
                    Err("real Route call graph host ABI is incomplete".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected real Route host callable".to_owned());
                };
                if Some(id.module().index()) == self.filesystem_module
                    && Some(id.ordinal()) == self.create_directory_ordinal
                {
                    let [RuntimeValue::String(path)] = arguments else {
                        return Err("filesystem marker path was not a String".to_owned());
                    };
                    if path.as_ref() != "isolated-effect-marker" {
                        return Err("unexpected filesystem marker path".to_owned());
                    }
                    self.filesystem_calls += 1;
                    self.call_order.push("filesystem.createDirectory");
                    return std::fs::create_dir(&self.effect_path)
                        .map(|()| RuntimeValue::Boolean(true))
                        .map_err(|error| error.to_string());
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.split_ordinal
                {
                    let [RuntimeValue::String(value), RuntimeValue::String(delimiter)] = arguments
                    else {
                        return Err("std.string.split arguments are malformed".to_owned());
                    };
                    self.call_order.push("string.split");
                    return Ok(RuntimeValue::Array(Arc::new(
                        value
                            .split(delimiter.as_ref())
                            .map(|part| RuntimeValue::String(Arc::from(part)))
                            .collect(),
                    )));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.starts_with_ordinal
                {
                    let [RuntimeValue::String(value), RuntimeValue::String(prefix)] = arguments
                    else {
                        return Err("std.string.startsWith arguments are malformed".to_owned());
                    };
                    self.call_order.push("string.startsWith");
                    return Ok(RuntimeValue::Boolean(value.starts_with(prefix.as_ref())));
                }
                if Some(id.module().index()) == self.route_index_module
                    && Some(id.ordinal()) == self.compile_routes_ordinal
                {
                    let [RuntimeValue::Array(methods), RuntimeValue::Array(_patterns)] = arguments
                    else {
                        return Err(
                            "intrinsic.httpRouter.compileRoutes arguments are malformed".to_owned()
                        );
                    };
                    self.compile_routes_calls += 1;
                    self.call_order.push("httpRouter.compileRoutes");
                    return tasks
                        .external_struct_value(
                            &ExternalNominalType {
                                module: "std.httpRouterTypes".to_owned(),
                                name: "RouteIndex".to_owned(),
                            },
                            &[(
                                "routeCount".to_owned(),
                                RuntimeValue::Integer(methods.len() as i64),
                            )],
                        )
                        .map_err(|error| format!("{error:?}"));
                }
                if Some(id.module().index()) == self.route_index_module
                    && Some(id.ordinal()) == self.resolve_route_ordinal
                {
                    self.call_order.push("httpRouter.resolveRoute");
                    return Ok(RuntimeValue::Integer(-1));
                }
                if Some(id.module().index()) == self.http_module
                    && Some(id.ordinal()) == self.serve_http_ordinal
                {
                    self.call_order.push("http.serveHttp");
                    return Err("test stops before HTTP listener startup".to_owned());
                }
                Err("unexpected host call in real Route rejection fixture".to_owned())
            }
        }

        let package = TempPackage::new("");
        let effect_path = package.0.join("real-route-pre-effect-marker");
        let source = format!(
            r#"
import fs from "std.fs"
import {{ Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func routeHandler(request: Request, parameters: [PathParameter]) -> Response {{
    return Response {{ status: 200, headers: [], body: "ok", filePath: "", removeFileAfterOpen: false }}
}}

func main() -> int {{
    fs.createDirectory("isolated-effect-marker")
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/health",
        handler: routeHandler,
    }}]
    let serveTask = httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: 0, maxRequestBodyBytes: 1024 }},
        routes,
    )
    return 0
}}
"#,
        );
        fs::write(package.entry(), source).unwrap();
        let stdlib_root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../engine/vj/rust/std");
        let host_modules = crate::host::modules();
        let resolver = PackageResolver::load(package.entry(), &stdlib_root, host_modules)
            .expect("real standard-library Route graph resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("real Route call graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("real Route call graph type-checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("Route test entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("real Route call graph lowers to checked CFG");

        let mut native_host = RealRouteHost {
            effect_path: effect_path.clone(),
            ..RealRouteHost::default()
        };
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
            &mut backend,
            &cfg,
            &mut native_host,
        )
        .expect("native session links real standard-library and Route-index ABIs");
        let error = crate::execution_backend::ExecutionSession::run_application(
            &mut native_session,
            main,
            false,
        )
        .expect_err("test host stops before opening a real HTTP listener");
        drop(native_session);
        assert!(
            matches!(
                error.kind,
                RuntimeErrorKind::HostFailure(ref message)
                    if message == "test stops before HTTP listener startup"
            ),
            "unexpected native error: {error:?}; calls={:?}",
            native_host.call_order
        );
        assert_eq!(native_host.filesystem_calls, 1);
        assert_eq!(native_host.compile_routes_calls, 1);
        assert!(
            native_host.call_order.contains(&"httpRouter.compileRoutes")
                && native_host.call_order.contains(&"http.serveHttp")
        );
        assert!(effect_path.is_dir());

        let interpreter_effect_path = package.0.join("interpreter-route-effect-marker");
        let mut interpreter_host = RealRouteHost {
            effect_path: interpreter_effect_path.clone(),
            ..RealRouteHost::default()
        };
        let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
            .expect("interpreter links real standard-library and Route-index ABIs");
        let error = interpreter
            .run_entry(main, Vec::new())
            .expect_err("test host stops the real Route call graph before opening a listener");
        drop(interpreter);
        assert!(matches!(
            error.kind,
            RuntimeErrorKind::HostFailure(ref message)
                if message == "test stops before HTTP listener startup"
        ));
        assert_eq!(interpreter_host.filesystem_calls, 1);
        assert_eq!(interpreter_host.compile_routes_calls, 1);
        assert!(
            interpreter_host
                .call_order
                .contains(&"httpRouter.compileRoutes")
                && interpreter_host.call_order.contains(&"http.serveHttp")
        );
        assert!(interpreter_effect_path.is_dir());
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_direct_function_fields_in_nominal_structs() {
        crate::isolate_test!(
            native_backend_dispatches_direct_function_fields_in_nominal_structs,
            __isolated_body_native_backend_dispatches_direct_function_fields_in_nominal_structs
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_parameter_struct_fields_survive_gc_pressure() {
        crate::isolate_test!(
            native_parameter_struct_fields_survive_gc_pressure,
            __isolated_body_native_parameter_struct_fields_survive_gc_pressure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_inline_reference_record_roots_survive_gc_pressure() {
        crate::isolate_test!(
            native_inline_reference_record_roots_survive_gc_pressure,
            __isolated_body_native_inline_reference_record_roots_survive_gc_pressure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_inline_reference_record_roots_survive_gc_pressure() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
func main() -> int {
    let request = Request { score: 21, label: "x" }
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    let joined = request.label + "!"
    if (churn != "" && joined == "x!") { return request.score + request.score; }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("main exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(entry)
            .expect("main has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked record layout exists");
        let selection = crate::native_baseline::inline_record_values(&cfg, main_cfg, &layouts, &[]);
        let request_root = selection
            .locals
            .values()
            .find(|root| {
                main_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        instruction.result.is_some_and(|result| result.id == **root)
                            && matches!(
                                instruction.kind,
                                crate::cfg_ir::CfgInstructionKind::MakeStruct { .. }
                            )
                    })
            })
            .copied()
            .expect("reference-bearing local record is selected inline");
        assert!(selection.values.contains(&request_root));

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_optional_string_record_values_survive_gc_pressure() {
        crate::isolate_test!(
            native_optional_string_record_values_survive_gc_pressure,
            __isolated_body_native_optional_string_record_values_survive_gc_pressure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_optional_string_record_values_survive_gc_pressure() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string? }
func main() -> int {
    let absent = Request { score: 20, label: null }
    let request = Request { score: 21, label: "x" }
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && absent.label == null && request.label != null) {
        return request.score + request.score
    }
    return 0
}"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_inline_reference_record_spills_across_suspend() {
        crate::isolate_test!(
            native_inline_reference_record_spills_across_suspend,
            __isolated_body_native_inline_reference_record_spills_across_suspend
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_inline_reference_record_spills_across_suspend() {
        let package = TempPackage::new(
            "struct Request { score: int, label: string } async func main() -> int { let request = Request { score: 19, label: \"x\" }; let ready = await fetch(); let joined = request.label + \"!\"; if (joined == \"x!\") { return request.score + ready; } return 0; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(entry)
            .expect("async entry has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked record layout exists");
        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(entry)
            })
            .expect("async entry has liveness facts");
        assert_eq!(liveness.suspensions.len(), 1);
        let selection = crate::native_baseline::inline_record_values(
            &cfg,
            main_cfg,
            &layouts,
            &liveness.suspensions,
        );
        let request_slot = selection
            .locals
            .iter()
            .find_map(|(slot, root)| {
                main_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        instruction.result.is_some_and(|result| result.id == *root)
                            && matches!(
                                instruction.kind,
                                crate::cfg_ir::CfgInstructionKind::MakeStruct { .. }
                            )
                    })
                    .then_some(*slot)
            })
            .expect("reference-bearing record local uses an inline frame");
        assert!(liveness.suspensions[0].live_slots.contains(&request_slot));

        let interpreted = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native async entry restores the reference-bearing frame")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(22));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_nested_reference_record_spills_across_await() {
        crate::isolate_test!(
            native_async_nested_reference_record_spills_across_await,
            __isolated_body_native_async_nested_reference_record_spills_across_await
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_nested_reference_record_spills_across_await() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
struct Envelope { status: int, request: Request }
async func main() -> int {
    let envelope = Envelope { status: 2, request: Request { score: 19, label: "retained" } }
    let ready = await fetch()
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    let joined = envelope.request.label + "!"
    if (joined == "retained!" && churn != "") { return envelope.request.score + ready; }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_cfg = cfg
            .function_by_declaration(entry)
            .expect("async entry has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested checked layouts exist");
        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(entry)
            })
            .expect("async entry has liveness facts");
        assert_eq!(liveness.suspensions.len(), 1);
        let selection = crate::native_baseline::inline_record_values(
            &cfg,
            entry_cfg,
            &layouts,
            &liveness.suspensions,
        );
        let envelope_slot = selection
            .locals
            .iter()
            .find_map(|(slot, root)| {
                entry_cfg
                    .blocks
                    .iter()
                    .flat_map(|block| &block.instructions)
                    .any(|instruction| {
                        instruction.result.is_some_and(|result| result.id == *root)
                            && matches!(
                                instruction.kind,
                                crate::cfg_ir::CfgInstructionKind::MakeStruct { .. }
                            )
                            && layouts.record(entry_cfg.locals[slot.0].ty).is_some_and(|layout| {
                                layout.word_kinds.iter().filter(|kind| {
                                    **kind
                                        == crate::native_frame_layout::NativeFrameWordKind::Reference
                                }).count() == 1
                            })
                    })
                    .then_some(*slot)
            })
            .expect("nested reference-bearing local uses a typed frame");
        assert!(liveness.suspensions[0].live_slots.contains(&envelope_slot));

        let host = || AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(3))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let interpreted = {
            let mut interpreter_host = host();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("native async entry restores nested reference frame after allocation pressure")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(22));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_reference_record_parameter_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_reference_record_parameter_uses_checked_direct_call_frame,
            __isolated_body_native_reference_record_parameter_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_reference_record_parameter_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
func inspect(request: Request) -> int {
    if (request.label == "x") { return request.score; }
    return 0;
}
func makeRequest() -> Request {
    return Request { score: 40, label: "x" };
}
func main() -> int {
    return inspect(makeRequest()) + inspect(Request { score: 17, label: "x" }) + 2;
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let inspect = symbols.declaration("inspect").expect("inspect exists");
        let make_request = symbols
            .declaration("makeRequest")
            .expect("request factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let inspect_cfg = cfg
            .function_by_declaration(inspect)
            .expect("inspect has checked CFG");
        let make_request_cfg = cfg
            .function_by_declaration(make_request)
            .expect("request factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request has a checked frame layout");
        let resolved_callees = |function: &crate::cfg_ir::TypedCfgFunction| {
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = resolved_callees(function);
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let target_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (inspect, direct_call_targets(inspect_cfg)),
            (make_request, direct_call_targets(make_request_cfg)),
        ]);
        let reachable = [main_cfg, inspect_cfg, make_request_cfg];
        let frame_parameters = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &reachable,
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &target_facts,
        );
        assert_eq!(
            frame_parameters.get(&inspect),
            Some(&std::collections::HashSet::from([0]))
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(59));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_tagged_record_parameter_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_tagged_record_parameter_uses_checked_direct_call_frame,
            __isolated_body_native_tagged_record_parameter_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_tagged_record_parameter_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"struct Request { score: int, message: string? }
func inspect(request: Request) -> int {
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && (request.message ?? "") == "kept") { return request.score + 18; }
    if (churn != "" && request.message == null) { return request.score + 17; }
    return 0
}
func main() -> int {
    return inspect(Request { score: 3, message: "kept" })
        + inspect(Request { score: 4, message: null })
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let inspect = symbols.declaration("inspect").expect("inspect exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let inspect_cfg = cfg
            .function_by_declaration(inspect)
            .expect("inspect has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let callable_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (inspect, direct_call_targets(inspect_cfg)),
        ]);
        let frame_parameters = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &[main_cfg, inspect_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &callable_facts,
        );
        assert_eq!(
            frame_parameters.get(&inspect),
            Some(&std::collections::HashSet::from([0]))
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_callable_record_parameter_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_callable_record_parameter_uses_checked_direct_call_frame,
            __isolated_body_native_callable_record_parameter_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_callable_record_parameter_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }

func apply(handler: func(int) -> int, value: int) -> int {
    return handler(value)
}

func inspect(slot: HandlerSlot) -> int {
    mut index = 0
    let mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let churn: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = churn
        index = index + 1
    }
    return apply(slot.handler, 41)
}

func main() -> int {
    let bias = 4
    let slot = HandlerSlot { handler: (value: int) => value + bias }
    return inspect(slot)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("callable record-parameter workload checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let inspect = symbols.declaration("inspect").expect("inspect exists");
        let apply = symbols.declaration("apply").expect("apply exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let inspect_cfg = cfg
            .function_by_declaration(inspect)
            .expect("inspect has checked CFG");
        let apply_cfg = cfg
            .function_by_declaration(apply)
            .expect("apply has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("callable record has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let target_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (inspect, direct_call_targets(inspect_cfg)),
            (apply, direct_call_targets(apply_cfg)),
        ]);
        let reachable = [main_cfg, inspect_cfg, apply_cfg];
        let frame_parameters = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &reachable,
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &target_facts,
        );
        assert_eq!(
            frame_parameters.get(&inspect),
            Some(&std::collections::HashSet::from([0]))
        );
        let main_targets = target_facts
            .get(&main)
            .expect("main direct-call targets exist");
        let frame_call_uses = crate::native_baseline::native_frame_call_argument_uses(
            &cfg,
            main_cfg,
            main_targets,
            &frame_parameters,
        );
        let inspect_argument = main_cfg
            .blocks
            .iter()
            .flat_map(|block| {
                block
                    .instructions
                    .iter()
                    .enumerate()
                    .filter_map(move |(index, instruction)| {
                        let crate::cfg_ir::CfgInstructionKind::Call { callee, arguments } =
                            &instruction.kind
                        else {
                            return None;
                        };
                        (main_targets
                            .get(&callee.id)
                            .is_some_and(|targets| targets == &[inspect]))
                        .then(|| {
                            (
                                block.id,
                                index,
                                arguments.first().map(|argument| argument.value),
                            )
                        })
                    })
            })
            .find_map(|(block, index, argument)| argument.map(|argument| (block, index, argument)))
            .expect("main passes the local record to inspect");
        assert!(frame_call_uses.contains(&(
            inspect_argument.0,
            inspect_argument.1,
            inspect_argument.2.id
        )));
        let caller_selection = crate::native_baseline::inline_record_values_with_calls(
            &cfg,
            main_cfg,
            &layouts,
            &[],
            &frame_call_uses,
        );
        assert!(
            caller_selection.values.contains(&inspect_argument.2.id),
            "the caller selects the record argument for its checked frame ABI"
        );

        let (interpreted, interpreter_gc) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter executes callable parameter after collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        let (native, native_gc) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect("Cranelift executes callable parameter after collection");
            (result, native_session.runtime_heap_gc_stats())
        };
        eprintln!(
            "callable record parameter GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        assert_eq!(interpreted, RuntimeValue::Integer(45));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_owner_record_reference_fields_survive_gc_in_typed_call_frame() {
        crate::isolate_test!(
            native_owner_record_reference_fields_survive_gc_in_typed_call_frame,
            __isolated_body_native_owner_record_reference_fields_survive_gc_in_typed_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_owner_record_reference_fields_survive_gc_in_typed_call_frame() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
func inspect(request: Request) -> int {
    mut index = 0
    mut churn = ""
    while (index < 2200) {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && request.label == "kept") { return request.score + 2; }
    return 0;
}
func main() -> int {
    return inspect(Request { score: 40, label: "kept" });
}"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_reference_record_return_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_reference_record_return_uses_checked_direct_call_frame,
            __isolated_body_native_reference_record_return_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_reference_record_return_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"struct Response { code: int, message: string }
func makeResponse() -> Response {
    return Response { code: 40, message: "ok" };
}
func main() -> int {
    let response = makeResponse();
    if (response.message == "ok") { return response.code + 2; }
    return 0;
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let make_response = symbols
            .declaration("makeResponse")
            .expect("response factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let make_response_cfg = cfg
            .function_by_declaration(make_response)
            .expect("response factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("response has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let target_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_response, direct_call_targets(make_response_cfg)),
        ]);
        let reachable = [main_cfg, make_response_cfg];
        let returns = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &reachable,
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &target_facts,
            &std::collections::HashMap::new(),
        );
        assert!(returns.contains(&make_response));

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_tagged_record_return_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_tagged_record_return_uses_checked_direct_call_frame,
            __isolated_body_native_tagged_record_return_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_tagged_record_return_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"struct Request { score: int, message: string? }
func makeRequest() -> Request {
    return Request { score: 3, message: "kept" }
}
func makeAbsentRequest() -> Request {
    return Request { score: 4, message: null }
}
func main() -> int {
    let request = makeRequest()
    let absent = makeAbsentRequest()
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && (request.message ?? "") == "kept" && absent.message == null) {
        return request.score + absent.score + 35;
    }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let make_request = symbols
            .declaration("makeRequest")
            .expect("request factory exists");
        let make_absent_request = symbols
            .declaration("makeAbsentRequest")
            .expect("absent request factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let factory_cfg = cfg
            .function_by_declaration(make_request)
            .expect("factory has checked CFG");
        let absent_factory_cfg = cfg
            .function_by_declaration(make_absent_request)
            .expect("absent factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("request has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let callable_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_request, direct_call_targets(factory_cfg)),
            (make_absent_request, direct_call_targets(absent_factory_cfg)),
        ]);
        let frame_returns = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &[main_cfg, factory_cfg, absent_factory_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &callable_facts,
            &std::collections::HashMap::new(),
        );
        assert!(frame_returns.contains(&make_request));
        assert!(frame_returns.contains(&make_absent_request));

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_callable_record_return_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_callable_record_return_uses_checked_direct_call_frame,
            __isolated_body_native_callable_record_return_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_callable_record_return_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }

func makeSlot() -> HandlerSlot {
    let bias = 4
    return HandlerSlot { handler: (value: int) => value + bias }
}

func main() -> int {
    let slot = makeSlot()
    mut index = 0
    let mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let churn: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = churn
        index = index + 1
    }
    return slot.handler(41)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("callable record-return workload checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let make_slot = symbols.declaration("makeSlot").expect("factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let factory_cfg = cfg
            .function_by_declaration(make_slot)
            .expect("factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("callable record has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let callable_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_slot, direct_call_targets(factory_cfg)),
        ]);
        let frame_returns = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &[main_cfg, factory_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &callable_facts,
            &std::collections::HashMap::new(),
        );
        assert!(frame_returns.contains(&make_slot));

        let (interpreted, interpreter_gc) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter executes returned callable after collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        let (native, native_gc) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect("Cranelift executes returned callable after collection");
            (result, native_session.runtime_heap_gc_stats())
        };
        eprintln!(
            "callable record return GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        assert_eq!(interpreted, RuntimeValue::Integer(45));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_tagged_record_parameter_uses_owner_abi_fallback() {
        crate::isolate_test!(
            native_nested_tagged_record_parameter_uses_owner_abi_fallback,
            __isolated_body_native_nested_tagged_record_parameter_uses_owner_abi_fallback
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_tagged_record_parameter_uses_owner_abi_fallback() {
        let package = TempPackage::new(
            r#"
struct Request { message: string? }
struct Envelope { request: Request }

func apply(envelope: Envelope) -> int {
    if (envelope.request.message ?? "") == "ready" { return 42; }
    return 0
}

func main() -> int {
    let envelope = Envelope { request: Request { message: "ready" } }
    return apply(envelope)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_callable_record_parameter_uses_owner_abi_fallback() {
        crate::isolate_test!(
            native_callable_record_parameter_uses_owner_abi_fallback,
            __isolated_body_native_callable_record_parameter_uses_owner_abi_fallback
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_callable_record_parameter_uses_owner_abi_fallback() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: func(int) -> int }
struct Envelope { slot: HandlerSlot, marker: int }

func inspect(envelope: Envelope) -> int {
    return envelope.marker
}

func main() -> int {
    let bias = 40
    let envelope = Envelope {
        slot: HandlerSlot { handler: (value: int) => value + bias },
        marker: 42,
    }
    return inspect(envelope)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("callable record parameter workload checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let inspect = symbols.declaration("inspect").expect("inspect exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let inspect_cfg = cfg
            .function_by_declaration(inspect)
            .expect("inspect has checked CFG");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let target_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (inspect, direct_call_targets(inspect_cfg)),
        ]);
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("callable record layouts are checked");
        let frame_parameters = crate::native_baseline::native_frame_parameter_indices(
            &cfg,
            &[main_cfg, inspect_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &target_facts,
        );
        assert!(
            !frame_parameters.contains_key(&inspect),
            "a callable tagged field unsupported by owner materialization must retain the owner ABI"
        );

        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_callable_record_return_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_nested_callable_record_return_uses_checked_direct_call_frame,
            __isolated_body_native_nested_callable_record_return_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_callable_record_return_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }
struct Envelope { status: int, slot: HandlerSlot }

func makeEnvelope() -> Envelope {
    let bias = 4
    return Envelope {
        status: 1,
        slot: HandlerSlot { handler: (value: int) => value + bias }
    }
}

func main() -> int {
    let envelope = makeEnvelope()
    mut index = 0
    let mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let churn: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = churn
        index = index + 1
    }
    return envelope.slot.handler(41) + envelope.status - 1
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("nested callable return workload checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let make_envelope = symbols.declaration("makeEnvelope").expect("factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let factory_cfg = cfg
            .function_by_declaration(make_envelope)
            .expect("factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested callable result has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let callable_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_envelope, direct_call_targets(factory_cfg)),
        ]);
        let frame_returns = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &[main_cfg, factory_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &callable_facts,
            &std::collections::HashMap::new(),
        );
        assert!(frame_returns.contains(&make_envelope));

        let (interpreted, interpreter_gc) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let result = interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter invokes nested returned callable after collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        let (native, native_gc) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect("Cranelift invokes nested returned callable after collection");
            (result, native_session.runtime_heap_gc_stats())
        };
        eprintln!(
            "nested callable record return GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        assert_eq!(interpreted, RuntimeValue::Integer(45));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_nested_reference_record_return_uses_checked_direct_call_frame() {
        crate::isolate_test!(
            native_nested_reference_record_return_uses_checked_direct_call_frame,
            __isolated_body_native_nested_reference_record_return_uses_checked_direct_call_frame
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_nested_reference_record_return_uses_checked_direct_call_frame() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
struct Envelope { status: int, request: Request }
func makeEnvelope() -> Envelope {
    return Envelope { status: 32, request: Request { score: 10, label: "retained" } }
}
func main() -> int {
    let envelope = makeEnvelope()
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    if (churn != "" && envelope.request.label == "retained") {
        return envelope.request.score + envelope.status
    }
    return 0
}"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("main exists");
        let make_envelope = symbols
            .declaration("makeEnvelope")
            .expect("nested record factory exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let main_cfg = cfg
            .function_by_declaration(main)
            .expect("main has checked CFG");
        let factory_cfg = cfg
            .function_by_declaration(make_envelope)
            .expect("factory has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("nested result has a checked frame layout");
        let direct_call_targets = |function: &crate::cfg_ir::TypedCfgFunction| {
            let resolved = function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::Declaration(declaration),
                        )),
                    ) = (instruction.result, &instruction.kind)
                    else {
                        return None;
                    };
                    Some((result.id, *declaration))
                })
                .collect::<std::collections::HashMap<_, _>>();
            function
                .blocks
                .iter()
                .flat_map(|block| &block.instructions)
                .filter_map(|instruction| {
                    let crate::cfg_ir::CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    else {
                        return None;
                    };
                    resolved
                        .get(&callee.id)
                        .map(|declaration| (callee.id, vec![*declaration]))
                })
                .collect::<std::collections::HashMap<_, _>>()
        };
        let callable_facts = std::collections::HashMap::from([
            (main, direct_call_targets(main_cfg)),
            (make_envelope, direct_call_targets(factory_cfg)),
        ]);
        let frame_returns = crate::native_baseline::native_frame_return_declarations(
            &cfg,
            &[main_cfg, factory_cfg],
            main,
            &std::collections::HashSet::new(),
            &layouts,
            &callable_facts,
            &std::collections::HashMap::new(),
        );
        assert!(frame_returns.contains(&make_envelope));

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry(main, Vec::new())
                .expect("interpreter entry succeeds")
        };
        let (native, native_value_collection_due) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                false,
            )
            .expect("Cranelift returns and roots the nested frame");
            (result, native_session.native_value_collection_due())
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
        assert!(!native_value_collection_due);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_parameter_struct_fields_survive_gc_pressure() {
        let package = TempPackage::new(
            r#"struct Request { score: int, label: string }
func score(request: Request) -> int {
    let first = request.score
    let label = request.label
    let second = request.score
    mut index = 0
    mut churn = ""
    while index < 2200 {
        churn = churn + "x"
        index = index + 1
    }
    let joined = label + "!"
    if (joined == "x!") { return first + second; }
    return 0
}
func main() -> int {
    let request = Request { score: 21, label: "x" }
    return score(request)
}"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_direct_function_fields_in_nominal_structs() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func addOne(value: int) -> int { return value + 1; } func main() -> int { let route = HandlerSlot { handler: addOne }; return route.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_noncapturing_closure_fields_in_nominal_structs() {
        crate::isolate_test!(native_backend_dispatches_noncapturing_closure_fields_in_nominal_structs, __isolated_body_native_backend_dispatches_noncapturing_closure_fields_in_nominal_structs);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_noncapturing_closure_fields_in_nominal_structs() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func main() -> int { let route = HandlerSlot { handler: (value: int) => value + 1 }; return route.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_closure_field_assigned_after_struct_construction() {
        crate::isolate_test!(
            native_backend_dispatches_closure_field_assigned_after_struct_construction,
            __isolated_body_native_backend_dispatches_closure_field_assigned_after_struct_construction
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_closure_field_assigned_after_struct_construction()
    {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func addOne(value: int) -> int { return value + 1; } func main() -> int { var route = HandlerSlot { handler: addOne }; route.handler = (value: int) => value + 2; return route.handler(40); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_closure_after_nested_struct_field_replacement() {
        crate::isolate_test!(
            native_backend_dispatches_closure_after_nested_struct_field_replacement,
            __isolated_body_native_backend_dispatches_closure_after_nested_struct_field_replacement
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_closure_after_nested_struct_field_replacement() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } struct Route { slot: HandlerSlot } func addOne(value: int) -> int { return value + 1; } func main() -> int { var route = Route { slot: HandlerSlot { handler: addOne } }; route.slot.handler = (value: int) => value + 2; return route.slot.handler(40); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_capturing_closure_fields_in_nominal_structs() {
        crate::isolate_test!(
            native_backend_dispatches_capturing_closure_fields_in_nominal_structs,
            __isolated_body_native_backend_dispatches_capturing_closure_fields_in_nominal_structs
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_capturing_closure_fields_in_nominal_structs() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func main() -> int { let bias = 1; let slot = HandlerSlot { handler: (value: int) => value + bias }; return slot.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_inline_captured_callable_field_roots_allocation_pressure() {
        crate::isolate_test!(
            native_backend_inline_captured_callable_field_roots_allocation_pressure,
            __isolated_body_native_backend_inline_captured_callable_field_roots_allocation_pressure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_inline_captured_callable_field_roots_allocation_pressure() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }
func main() -> int {
    let bias = 1
    let slot = HandlerSlot { handler: (value: int) => value + bias }
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    return slot.handler(41)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("capturing callable and allocation-pressure program checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let function = cfg
            .modules
            .iter()
            .filter(|module| module.module == entry_module)
            .flat_map(|module| module.functions.iter())
            .find(|function| function.declaration == Some(entry))
            .expect("checked entry CFG exists");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked frame layouts build");
        let selection = crate::native_baseline::inline_record_values(&cfg, function, &layouts, &[]);
        let handler_record = function
            .blocks
            .iter()
            .flat_map(|block| &block.instructions)
            .find_map(
                |instruction| match (&instruction.result, &instruction.kind) {
                    (
                        Some(result),
                        crate::cfg_ir::CfgInstructionKind::MakeStruct { declaration, .. },
                    ) if layouts.record(result.ty).is_some_and(|layout| {
                        layout.declaration == *declaration
                            && layout.fields.iter().any(|field| {
                                matches!(
                                    cfg.types().get(field.type_id),
                                    Ok(crate::types::TypeKind::Function { .. })
                                )
                            })
                    }) =>
                    {
                        Some(result.id)
                    }
                    _ => None,
                },
            )
            .expect("captured handler record constructor exists");
        assert!(
            selection.values.contains(&handler_record)
                || selection
                    .locals
                    .values()
                    .any(|root| *root == handler_record),
            "captured handler record must use the checked typed-frame path"
        );

        let (interpreted, interpreter_gc) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let result = interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter executes callable field after collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        let (native, native_gc) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                false,
            )
            .expect("Cranelift executes callable field after collection");
            let gc = native_session.runtime_heap_gc_stats();
            (result, gc)
        };
        eprintln!(
            "callable record GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_updates_callable_record_field_after_inline_selection() {
        crate::isolate_test!(
            native_backend_updates_callable_record_field_after_inline_selection,
            __isolated_body_native_backend_updates_callable_record_field_after_inline_selection
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_updates_callable_record_field_after_inline_selection() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }
func main() -> int {
    let firstBias = 1
    let secondBias = 4
    let mut slot = HandlerSlot { handler: (value: int) => value + firstBias }
    slot.handler = (value: int) => value + secondBias
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    if (latest(0) == 2199) {
        return slot.handler(41)
    }
    return 0
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("callable record update and allocation-pressure program checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let function = cfg
            .modules
            .iter()
            .filter(|module| module.module == entry_module)
            .flat_map(|module| module.functions.iter())
            .find(|function| function.declaration == Some(entry))
            .expect("checked entry CFG exists");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked frame layouts build");
        let callable_local = function
            .locals
            .iter()
            .find(|local| {
                layouts.record(local.ty).is_some_and(|layout| {
                    layout.fields.len() == 1
                        && layout.fields[0].name == "handler"
                        && matches!(
                            cfg.types().get(layout.fields[0].type_id),
                            Ok(crate::types::TypeKind::Function { .. })
                        )
                })
            })
            .expect("entry owns the mutable callable record local");
        let has_callable_update = function.blocks.iter().any(|block| {
            block.instructions.iter().any(|instruction| {
                matches!(
                    instruction.kind,
                    crate::cfg_ir::CfgInstructionKind::StructSet {
                        slot,
                        ref name,
                        ..
                    } if slot == callable_local.slot && name == "handler"
                )
            })
        });
        assert!(
            has_callable_update,
            "checked CFG contains the callable update"
        );
        let selection = crate::native_baseline::inline_record_values(&cfg, function, &layouts, &[]);
        let cfg_operations = function
            .blocks
            .iter()
            .flat_map(|block| {
                block
                    .instructions
                    .iter()
                    .map(|instruction| format!("{:?}", instruction.kind))
            })
            .collect::<Vec<_>>();
        assert!(
            selection.locals.contains_key(&callable_local.slot),
            "callable field update stays in the checked typed-frame path; selection={selection:?}; local={callable_local:?}; operations={cfg_operations:?}"
        );

        let (interpreted, interpreter_gc) = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            let result = interpreter
                .run_entry(entry, Vec::new())
                .expect("interpreter runs updated callable after collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        let (native, native_gc) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = NoHostFunctions;
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                false,
            )
            .expect("Cranelift runs updated callable after collection");
            (result, native_session.runtime_heap_gc_stats())
        };
        eprintln!(
            "updated callable record GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        assert_eq!(interpreted, RuntimeValue::Integer(45));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_callable_record_survives_suspend_and_collection() {
        crate::isolate_test!(
            native_async_callable_record_survives_suspend_and_collection,
            __isolated_body_native_async_callable_record_survives_suspend_and_collection
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_callable_record_survives_suspend_and_collection() {
        let package = TempPackage::new(
            r#"
struct HandlerSlot { handler: (int) -> int }

async func read() -> int {
    let bias = 1
    let slot = HandlerSlot { handler: (value: int) => value + bias }
    let ready = await fetch()
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    if (latest(0) == 2199) {
        return ready + slot.handler(41)
    }
    return 0
}

async func main() -> int { return await read() }
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async callable-record and allocation-pressure program checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let read = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .expect("async callable-record function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let read_cfg = cfg
            .function_by_declaration(read)
            .expect("read has checked CFG");
        let layouts = crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&cfg)
            .expect("checked frame layouts build");
        let callable_local = read_cfg
            .locals
            .iter()
            .find(|local| {
                layouts.record(local.ty).is_some_and(|layout| {
                    layout.fields.len() == 1
                        && layout.fields[0].name == "handler"
                        && matches!(
                            cfg.types().get(layout.fields[0].type_id),
                            Ok(crate::types::TypeKind::Function { .. })
                        )
                })
            })
            .expect("read owns the captured callable record local");
        let selection = crate::native_baseline::inline_record_values(&cfg, read_cfg, &layouts, &[]);
        assert!(selection.locals.contains_key(&callable_local.slot));
        let liveness = crate::cfg_liveness::analyze_cfg_async_liveness(&cfg)
            .expect("async liveness computes")
            .into_iter()
            .find(|facts| {
                facts.function == crate::cfg_liveness::CfgFunctionIdentity::Declaration(read)
            })
            .expect("read has async liveness facts");
        assert_eq!(liveness.suspensions.len(), 1);
        assert!(
            liveness.suspensions[0]
                .live_slots
                .contains(&callable_local.slot)
        );

        let (interpreted, interpreter_gc, interpreter_wait_calls) = {
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter session starts");
            let result = interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter preserves callable field across collection");
            let gc = interpreter.runtime_heap_gc_stats();
            drop(interpreter);
            (result, gc, host.wait_calls)
        };
        let (native, native_gc, native_wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = DelayedAsyncEntryHost {
                inner: AsyncEntryHost {
                    pending: None,
                    outcome: Some(Ok(HostValue::Integer(3))),
                    provides_events: true,
                    return_invalid_value: false,
                    observed_scope: None,
                    cancel_on_wait: false,
                },
                wait_calls: 0,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                entry,
                true,
            )
            .expect("Cranelift restores callable field across collection");
            let gc = native_session.runtime_heap_gc_stats();
            drop(native_session);
            (result, gc, host.wait_calls)
        };
        assert_eq!(interpreter_wait_calls, 1);
        assert_eq!(native_wait_calls, 1);
        assert!(interpreter_gc.0 > 0 && interpreter_gc.1 > 0);
        assert!(native_gc.0 > 0 && native_gc.1 > 0);
        eprintln!(
            "async callable record GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_gc.0, interpreter_gc.1, native_gc.0, native_gc.1
        );
        assert_eq!(interpreted, RuntimeValue::Integer(45));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_capturing_closures_from_function_arrays() {
        crate::isolate_test!(
            native_backend_dispatches_capturing_closures_from_function_arrays,
            __isolated_body_native_backend_dispatches_capturing_closures_from_function_arrays
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_keeps_async_record_parameter_over_dynamic_call() {
        crate::isolate_test!(
            native_backend_keeps_async_record_parameter_over_dynamic_call,
            __isolated_body_native_backend_keeps_async_record_parameter_over_dynamic_call
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_keeps_async_record_parameter_over_dynamic_call() {
        use crate::execution_backend::{ExecutionBackend, ExecutionSession};

        let package = TempPackage::new(
            r#"
struct Request { path: string }
type Handler = func(Request) -> Task<int>

async func first(request: Request) -> int {
    if request.path == "/users/42" { return 40; }
    return 0;
}

async func second(request: Request) -> int {
    if request.path == "/users/42" { return 41; }
    return 0;
}

async func apply(next: Handler, request: Request) -> int {
    let originalPath = request.path
    let result = await next(request)
    if request.path == originalPath { return result + 2; }
    return 0;
}

async func main() -> int {
    let handlers: [Handler] = [first, second]
    let request = Request { path: "/users/42" }
    return await apply(handlers[0], request)
}
"#,
        );
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), [])
            .expect("dynamic record package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("dynamic record package loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("dynamic record package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("dynamic record package lowers");
        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut host = NoHostFunctions;
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_session = backend
                .create_session(&cfg, &mut host)
                .expect("Cranelift session starts");
            native_session
                .run_application(entry, true)
                .expect("Cranelift async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_compares_boolean_values_with_inequality() {
        crate::isolate_test!(
            native_backend_compares_boolean_values_with_inequality,
            __isolated_body_native_backend_compares_boolean_values_with_inequality
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_compares_boolean_values_with_inequality() {
        let package = TempPackage::new(
            "func main() -> int { let privateHex = true; let publicHex = false; if (privateHex != publicHex) { return 42; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_capturing_closures_from_function_arrays() {
        let package = TempPackage::new(
            "func main() -> int { let bias = 1; let handlers: [func(int) -> int] = [(value: int) => value + bias]; return handlers[0](41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_function_array_after_element_assignment() {
        crate::isolate_test!(
            native_backend_dispatches_function_array_after_element_assignment,
            __isolated_body_native_backend_dispatches_function_array_after_element_assignment
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_function_array_after_element_assignment() {
        let package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { var handlers: [func(int) -> int] = [addOne]; handlers[0] = (value: int) => value + 2; return handlers[0](40); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_function_array_after_nested_replacement() {
        crate::isolate_test!(
            native_backend_dispatches_function_array_after_nested_replacement,
            __isolated_body_native_backend_dispatches_function_array_after_nested_replacement
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_function_array_after_nested_replacement() {
        let package = TempPackage::new(
            "struct HandlerBag { handlers: [func(int) -> int] } func addOne(value: int) -> int { return value + 1; } func main() -> int { var bag = HandlerBag { handlers: [addOne] }; bag.handlers[0] = (value: int) => value + 2; return bag.handlers[0](40); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_invokes_closure_capturing_another_closure() {
        crate::isolate_test!(
            native_backend_invokes_closure_capturing_another_closure,
            __isolated_body_native_backend_invokes_closure_capturing_another_closure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_invokes_closure_capturing_another_closure() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func main() -> int { let bias = 1; let inner: func(int) -> int = (value: int) => value + bias; let slot = HandlerSlot { handler: (value: int) => inner(value) }; return slot.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_invokes_closure_capturing_named_function() {
        crate::isolate_test!(
            native_backend_invokes_closure_capturing_named_function,
            __isolated_body_native_backend_invokes_closure_capturing_named_function
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_invokes_closure_capturing_named_function() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> int } func addOne(value: int) -> int { return value + 1; } func main() -> int { let next: func(int) -> int = addOne; let slot = HandlerSlot { handler: (value: int) => next(value) }; return slot.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_route_closure_with_captured_database_value() {
        crate::isolate_test!(
            native_backend_dispatches_route_closure_with_captured_database_value,
            __isolated_body_native_backend_dispatches_route_closure_with_captured_database_value
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_route_closure_with_captured_database_value() {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import { Database } from "std.db"

struct Route { handler: (int) -> int }

func main() -> int {
    let database = Database { token: 23 }
    let routes: [Route] = [Route { handler: (value: int) => database.token + value }]
    return routes[0].handler(19)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_workspace_entry(&source.entry());
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_shared_cell_closure_mutations_match_the_interpreter() {
        crate::isolate_test!(
            native_shared_cell_closure_mutations_match_the_interpreter,
            __isolated_body_native_shared_cell_closure_mutations_match_the_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_closures_dispatch_with_captured_function_values() {
        crate::isolate_test!(
            native_dynamic_closures_dispatch_with_captured_function_values,
            __isolated_body_native_dynamic_closures_dispatch_with_captured_function_values
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_closures_dispatch_with_shared_cell_function_values() {
        crate::isolate_test!(
            native_dynamic_closures_dispatch_with_shared_cell_function_values,
            __isolated_body_native_dynamic_closures_dispatch_with_shared_cell_function_values
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_closures_dispatch_with_shared_cell_capturing_closure_values() {
        crate::isolate_test!(
            native_dynamic_closures_dispatch_with_shared_cell_capturing_closure_values,
            __isolated_body_native_dynamic_closures_dispatch_with_shared_cell_capturing_closure_values
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_call_dispatches_mixed_function_and_closure_targets() {
        crate::isolate_test!(
            native_dynamic_call_dispatches_mixed_function_and_closure_targets,
            __isolated_body_native_dynamic_call_dispatches_mixed_function_and_closure_targets
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_call_resolves_many_closure_targets_once() {
        crate::isolate_test!(
            native_dynamic_call_resolves_many_closure_targets_once,
            __isolated_body_native_dynamic_call_resolves_many_closure_targets_once
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_mutually_recursive_callable_targets_converge() {
        crate::isolate_test!(
            native_mutually_recursive_callable_targets_converge,
            __isolated_body_native_mutually_recursive_callable_targets_converge
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_mutually_recursive_callable_targets_converge() {
        let package = TempPackage::new(
            r#"
func even(value: int) -> int {
    if value == 0 { return 1; }
    let next: func(int) -> int = odd
    return next(value - 1)
}

func odd(value: int) -> int {
    if value == 0 { return 0; }
    let next: func(int) -> int = even
    return next(value - 1)
}

func main() -> int { return even(8); }
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_callable_parameters_dispatch_named_and_captured_targets() {
        crate::isolate_test!(
            native_dynamic_callable_parameters_dispatch_named_and_captured_targets,
            __isolated_body_native_dynamic_callable_parameters_dispatch_named_and_captured_targets
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_cross_module_typed_callable_parameter_dispatches_captured_closure() {
        crate::isolate_test!(
            native_cross_module_typed_callable_parameter_dispatches_captured_closure,
            __isolated_body_native_cross_module_typed_callable_parameter_dispatches_captured_closure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_cross_module_dynamic_any_callable_parameter_dispatches_captured_closure() {
        crate::isolate_test!(
            native_cross_module_dynamic_any_callable_parameter_dispatches_captured_closure,
            __isolated_body_native_cross_module_dynamic_any_callable_parameter_dispatches_captured_closure
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_any_callable_survives_unknown_callable_return() {
        crate::isolate_test!(
            native_dynamic_any_callable_survives_unknown_callable_return,
            __isolated_body_native_dynamic_any_callable_survives_unknown_callable_return
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_any_callable_parameters_reject_mixed_known_and_unknown_inputs() {
        crate::isolate_test!(
            native_any_callable_parameters_reject_mixed_known_and_unknown_inputs,
            __isolated_body_native_any_callable_parameters_reject_mixed_known_and_unknown_inputs
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_any_callable_narrowing_rejects_mismatched_signature() {
        crate::isolate_test!(
            native_any_callable_narrowing_rejects_mismatched_signature,
            __isolated_body_native_any_callable_narrowing_rejects_mismatched_signature
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_closures_dispatch_with_shared_cell_function_values() {
        let package = TempPackage::new(
            r#"
func increment(value: int) -> int { return value + 1; }
func decrement(value: int) -> int { return value - 1; }

func main() -> int {
    let mut transform: func(int) -> int = increment
    let first: func(int) -> int = (value: int) => transform(value) + 1
    let second: func(int) -> int = (value: int) => transform(value) + 2
    let mut selected: func(int) -> int = first
    selected = second
    transform = decrement
    return selected(20)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(21));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_closures_dispatch_with_shared_cell_capturing_closure_values()
    {
        let package = TempPackage::new(
            r#"
func main() -> int {
    let firstOffset: int = 1
    let increment: func(int) -> int = (value: int) => value + firstOffset
    let secondOffset: int = 2
    let replacement: func(int) -> int = (value: int) => value + secondOffset
    let mut transform: func(int) -> int = increment
    let first: func(int) -> int = (value: int) => transform(value) + 1
    let second: func(int) -> int = (value: int) => transform(value) + 2
    let mut selected: func(int) -> int = first
    selected = second
    transform = replacement
    return selected(20)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(24));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_call_dispatches_mixed_function_and_closure_targets() {
        let package = TempPackage::new(
            r#"
func increment(value: int) -> int { return value + 1; }

            func run(useCaptured: bool) -> int {
    let offset: int = 10
    let captured: func(int) -> int = (value: int) => value + offset
    let mut selected: func(int) -> int = increment
    if useCaptured {
        selected = captured
    }
    return selected(7)
}

func main() -> int {
    return run(true) * 100 + run(false)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1708));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_call_resolves_many_closure_targets_once() {
        let package = TempPackage::new(
            r#"
func addOne(value: int) -> int { return value + 1; }
func apply(operation: func(int) -> int, value: int) -> int {
    return operation(value)
}

func main() -> int {
    let first: func(int) -> int = (value: int) => value + 10
    let second: func(int) -> int = (value: int) => value + 20
    let third: func(int) -> int = (value: int) => value + 30
    return apply(first, 1) + apply(second, 2) + apply(third, 3) + apply(addOne, 4)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(71));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_callable_parameters_dispatch_named_and_captured_targets() {
        let package = TempPackage::new(
            r#"
func increment(value: int) -> int { return value + 1; }
func apply(operation: func(int) -> int, value: int) -> int {
    return operation(value)
}

func main() -> int {
    let offset: int = 10
    let captured: func(int) -> int = (value: int) => value + offset
    return apply(captured, 7) * 100 + apply(increment, 7)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1708));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_cross_module_typed_callable_parameter_dispatches_captured_closure() {
        let package = TempPackage::new(
            r#"
import { applyTyped } from "./callableParameterHelper"

func main() -> int {
    let offset: int = 7
    let callback: func(int) -> int = (value: int) => value + offset
    return applyTyped(callback, 5)
}
"#,
        );
        fs::write(
            package.0.join("callableParameterHelper.vj"),
            r#"
export func applyTyped(callback: func(int) -> int, value: int) -> int {
    return callback(value)
}
"#,
        )
        .unwrap();
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(12));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_cross_module_dynamic_any_callable_parameter_dispatches_captured_closure()
     {
        let package = TempPackage::new(
            r#"
import { applyDynamic } from "./callableParameterHelper"

func increment(value: int) -> int { return value + 1; }

func main() -> int {
    let offset: int = 7
    let callback: func(int) -> int = (value: int) => value + offset
    let dynamicCallback: any = callback
    let namedCallback: any = increment
    return applyDynamic(dynamicCallback, 6) * 100 + applyDynamic(namedCallback, 6)
}
"#,
        );
        fs::write(
            package.0.join("callableParameterHelper.vj"),
            r#"
export func applyDynamic(callback: any, value: int) -> int {
    return (callback as func(int) -> int)(value)
}
"#,
        )
        .unwrap();
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1307));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_any_callable_survives_unknown_callable_return() {
        let package = TempPackage::new(
            r#"
type Callback = func(int) -> int;
type DynamicForwarder = func(any) -> any;

func identityDynamic(value: any) -> any {
    return value;
}

func forwardDynamic(caller: DynamicForwarder, callback: any) -> any {
    return caller(callback);
}

func makeAdder(offset: int) -> Callback {
    return (value: int) => value + offset;
}

func main() -> int {
    let callback = makeAdder(7);
    let dynamic: any = callback;
    let escapedDynamic = forwardDynamic(identityDynamic, dynamic);
    let escaped: Callback = escapedDynamic as Callback;
    return escaped(5);
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(12));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_any_callable_parameters_reject_mixed_known_and_unknown_inputs() {
        let package = TempPackage::new(
            r#"
type Callback = func(int) -> int;

func identityDynamic(value: any) -> any {
    return value;
}

func main() -> int {
    let offset: int = 7;
    let callback: Callback = (value: int) => value + offset;
    let known: any = identityDynamic(callback);
    let mixed: any = identityDynamic(7);
    let narrowed: Callback = mixed as Callback;
    return narrowed(1);
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let error =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, false)
                .expect_err("mixed known and non-callable any inputs fail native preflight");
        let RuntimeErrorKind::NativeBackendCompile(message) = error.kind else {
            panic!("expected an explicit native preflight rejection");
        };
        assert!(
            message.contains("cannot resolve indirect callable targets through a local value"),
            "unexpected native rejection: {message}"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_any_callable_narrowing_rejects_mismatched_signature() {
        let package = TempPackage::new(
            r#"
type IntegerCallback = func(int) -> int;
type TextCallback = func(string) -> string;

func main() -> int {
    let callback: IntegerCallback = (value: int) => value + 1;
    let dynamic: any = callback;
    let mismatched: TextCallback = dynamic as TextCallback;
    let ignored: string = mismatched("value");
    return 0;
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let error =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, false)
                .expect_err("a known callable cannot be narrowed to a mismatched signature");
        let RuntimeErrorKind::NativeBackendCompile(message) = error.kind else {
            panic!("expected an explicit native preflight rejection");
        };
        assert!(
            message.contains(
                "native callable narrowing requires proven targets with matching checked signatures"
            ),
            "unexpected native rejection: {message}"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_closures_dispatch_with_captured_function_values() {
        let package = TempPackage::new(
            r#"
func increment(value: int) -> int { return value + 1; }

func main() -> int {
    let transform: func(int) -> int = increment
    let first: func(int) -> int = (value: int) => transform(value) + 1
    let second: func(int) -> int = (value: int) => transform(value) + 2
    let mut selected: func(int) -> int = first
    selected = second
    return selected(20)
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(23));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_shared_cell_closure_mutations_match_the_interpreter() {
        let package = TempPackage::new(
            r#"
func main() -> int {
    let mut counter: int = 1
    let add: func(int) -> int = (value: int) => {
        counter = counter + value
        return counter
    }
    let increment: func(int) -> int = add
    let observed = increment(2)
    return counter + observed
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(6));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_continuation_preserves_shared_cell_closure_state() {
        crate::isolate_test!(
            native_async_continuation_preserves_shared_cell_closure_state,
            __isolated_body_native_async_continuation_preserves_shared_cell_closure_state
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_preserves_shared_cell_capture_across_await() {
        crate::isolate_test!(
            native_async_lambda_preserves_shared_cell_capture_across_await,
            __isolated_body_native_async_lambda_preserves_shared_cell_capture_across_await
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_shared_cell_survives_collection_while_suspended() {
        crate::isolate_test!(
            native_async_lambda_shared_cell_survives_collection_while_suspended,
            __isolated_body_native_async_lambda_shared_cell_survives_collection_while_suspended
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_shared_cell_survives_collection_while_suspended() {
        let package = TempPackage::new(
            r#"
async func churn() -> int {
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    return index - 1
}
async func main() -> int {
    let mut counter: int = 1
    let increment: func(int) -> Task<int> = async (amount: int) => {
        counter = counter + amount
        let fetched = await fetch()
        counter = counter + fetched
        return counter
    }
    let pending = increment(1)
    let churned = churn()
    let result = await pending
    let churnResult = await churned
    return counter + result + churnResult
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async lambda and allocation churn check");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };

        let mut interpreter_host = host();
        let (interpreted, interpreter_collections) = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter retains suspended shared cell through collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        assert!(interpreter_collections.0 > 0);
        assert!(interpreter_collections.1 > 0);

        let (native, native_collections) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("Cranelift retains suspended shared cell through collection");
            let collections = native_session.runtime_heap_gc_stats();
            drop(native_session);
            assert_eq!(native_host.wait_calls, 1);
            (result, collections)
        };
        assert!(native_collections.0 > 0);
        assert!(native_collections.1 > 0);
        eprintln!(
            "runtime heap GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_collections.0,
            interpreter_collections.1,
            native_collections.0,
            native_collections.1
        );

        assert_eq!(interpreted, RuntimeValue::Integer(2217));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_shared_cell_cancellation_matches_interpreter_and_recovers() {
        crate::isolate_test!(
            native_async_lambda_shared_cell_cancellation_matches_interpreter_and_recovers,
            __isolated_body_native_async_lambda_shared_cell_cancel_recovery
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_preserves_by_value_callable_capture_across_task_abi() {
        crate::isolate_test!(
            native_async_lambda_preserves_by_value_callable_capture_across_task_abi,
            __isolated_body_native_async_lambda_preserves_by_value_callable_capture_across_task_abi
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_preserves_by_value_capturing_closure_handle() {
        crate::isolate_test!(
            native_async_lambda_preserves_by_value_capturing_closure_handle,
            __isolated_body_native_async_lambda_preserves_by_value_capturing_closure_handle
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_async_lambda_roots_by_value_callable_capture_during_collection() {
        crate::isolate_test!(
            native_async_lambda_roots_by_value_callable_capture_during_collection,
            __isolated_body_native_async_lambda_roots_by_value_callable_capture_during_collection
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_dynamic_async_closures_preserve_callable_capture_tags() {
        crate::isolate_test!(
            native_dynamic_async_closures_preserve_callable_capture_tags,
            __isolated_body_native_dynamic_async_closures_preserve_callable_capture_tags
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_preserves_by_value_callable_capture_across_task_abi() {
        let package = TempPackage::new(
            r#"
func addTen(value: int) -> int { return value + 10; }
async func main() -> int {
    let operation: func(int) -> int = addTen
    let run: func(int) -> Task<int> = async (value: int) => {
        let fetched = await fetch()
        return operation(value) + fetched
    }
    return await run(3)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async callable capture checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut interpreter_host = host();
        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter completes captured async callable")
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        let (native, wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let result = {
                let mut native_session =
                    crate::execution_backend::ExecutionBackend::create_session(
                        &mut backend,
                        &cfg,
                        &mut native_host,
                    )
                    .expect("native runtime session starts");
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    true,
                )
                .expect("native task ABI preserves callable capture")
            };
            (result, native_host.wait_calls)
        };
        assert_eq!(wait_calls, 1);
        assert_eq!(interpreted, RuntimeValue::Integer(20));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_preserves_by_value_capturing_closure_handle() {
        let package = TempPackage::new(
            r#"
async func main() -> int {
    let offset: int = 10
    let operation: func(int) -> int = (value: int) => value + offset
    let run: func(int) -> Task<int> = async (value: int) => {
        let fetched = await fetch()
        return operation(value) + fetched
    }
    return await run(3)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async closure-handle capture checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut interpreter_host = host();
        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter completes captured closure")
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_host = host();
        let native = {
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native task ABI preserves closure handle capture")
        };
        assert_eq!(native_host.wait_calls, 1);
        assert_eq!(interpreted, RuntimeValue::Integer(20));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_roots_by_value_callable_capture_during_collection() {
        let package = TempPackage::new(
            r#"
async func churn() -> int {
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    return index - 1
}
async func main() -> int {
    let offset: int = 10
    let operation: func(int) -> int = (value: int) => value + offset
    let run: func() -> Task<int> = async () => {
        let fetched = await fetch()
        return operation(3) + fetched
    }
    let pending = run()
    let churned = churn()
    let result = await pending
    let churnResult = await churned
    return result + churnResult
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("capturing async closure and allocation churn check");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut interpreter_host = host();
        let (interpreted, interpreter_collections) = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter preserves captured callable during collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        assert!(interpreter_collections.0 > 0);
        assert!(interpreter_collections.1 > 0);

        let (native, native_collections, wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("Cranelift preserves captured callable during collection");
            let collections = native_session.runtime_heap_gc_stats();
            drop(native_session);
            (result, collections, native_host.wait_calls)
        };
        assert_eq!(wait_calls, 1);
        assert!(native_collections.0 > 0);
        assert!(native_collections.1 > 0);
        eprintln!(
            "captured callable GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_collections.0,
            interpreter_collections.1,
            native_collections.0,
            native_collections.1
        );
        assert_eq!(interpreted, RuntimeValue::Integer(2219));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_roots_task_value_captured_by_async_closure_during_collection() {
        crate::isolate_test!(
            native_backend_roots_task_value_captured_by_async_closure_during_collection,
            __isolated_body_native_backend_roots_task_value_captured_by_async_closure_during_collection
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_roots_task_value_captured_by_async_closure_during_collection()
    {
        let package = TempPackage::new(
            r#"
async func completed() -> int { return 11; }
async func churn() -> int {
    mut index = 0
    mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let next: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = next
        index = index + 1
    }
    return index - 1
}
async func main() -> int {
    let retained: Task<int> = completed()
    let read: func() -> Task<int> = async () => {
        let fetched = await fetch()
        return (await retained) + fetched
    }
    let pending = read()
    let churned = churn()
    let result = await pending
    let churnResult = await churned
    return result + churnResult
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("Task capture and collection workload type checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };

        let mut interpreter_host = host();
        let (interpreted, interpreter_collections) = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter retains captured Task through collection");
            (result, interpreter.runtime_heap_gc_stats())
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        assert!(interpreter_collections.0 > 0);
        assert!(interpreter_collections.1 > 0);

        let (native, native_collections, wait_calls) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            let result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("Cranelift retains captured Task through collection");
            let collections = native_session.runtime_heap_gc_stats();
            drop(native_session);
            (result, collections, native_host.wait_calls)
        };
        assert_eq!(wait_calls, 1);
        assert!(native_collections.0 > 0);
        assert!(native_collections.1 > 0);
        eprintln!(
            "Task capture GC: interpreter collections={}, reclaimed={}, Cranelift collections={}, reclaimed={}",
            interpreter_collections.0,
            interpreter_collections.1,
            native_collections.0,
            native_collections.1
        );
        assert_eq!(interpreted, RuntimeValue::Integer(2217));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_dynamic_async_closures_preserve_callable_capture_tags() {
        let package = TempPackage::new(
            r#"
func addTen(value: int) -> int { return value + 10; }
async func main() -> int {
    let operation: func(int) -> int = addTen
    let first: func(int) -> Task<int> = async (value: int) => {
        let fetched = await fetch()
        return operation(value) + fetched
    }
    let second: func(int) -> Task<int> = async (value: int) => {
        let fetched = await fetch()
        return operation(value) + fetched + 1
    }
    let mut selected: func(int) -> Task<int> = first
    selected = second
    return await selected(3)
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("dynamic async callable captures check");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut interpreter_host = host();
        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter completes selected async closure")
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut native_host = host();
        let native = {
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native dynamic task ABI preserves callable capture tags")
        };
        assert_eq!(native_host.wait_calls, 1);
        assert_eq!(interpreted, RuntimeValue::Integer(21));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_preserves_shared_cell_capture_across_await() {
        let package = TempPackage::new(
            r#"
async func main() -> int {
    let mut counter: int = 1
    let increment: func(int) -> Task<int> = async (amount: int) => {
        counter = counter + amount
        let fetched = await fetch()
        counter = counter + fetched
        return counter
    }
    let result = await increment(1)
    return counter + result
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async lambda checks with Task result type");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut interpreter_host = host();
        let interpreted = {
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter async lambda completes")
        };
        assert_eq!(interpreter_host.wait_calls, 1);
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let result = {
                let mut native_session =
                    crate::execution_backend::ExecutionBackend::create_session(
                        &mut backend,
                        &cfg,
                        &mut native_host,
                    )
                    .expect("native runtime session starts");
                crate::execution_backend::ExecutionSession::run_application(
                    &mut native_session,
                    main,
                    true,
                )
                .expect("native async lambda completes")
            };
            assert_eq!(native_host.wait_calls, 1);
            result
        };
        assert_eq!(interpreted, RuntimeValue::Integer(18));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_lambda_shared_cell_cancel_recovery() {
        let package = TempPackage::new(
            r#"
async func main() -> int {
    let mut counter: int = 1
    let increment: func(int) -> Task<int> = async (amount: int) => {
        counter = counter + amount
        let fetched = await fetch()
        counter = counter + fetched
        return counter
    }
    return await increment(1)
}
func safe() -> int { return 7; }
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("async lambda checks with Task result type");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let main = symbols.declaration("main").expect("async entry exists");
        let safe = symbols
            .declaration("safe")
            .expect("recovery function exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

        let (interpreter_error, interpreter_safe) = {
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: true,
            };
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter host/runtime starts");
            let error = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect_err("host wait cancels the suspended async lambda");
            let safe_result = interpreter
                .run_entry(safe, Vec::new())
                .expect("interpreter remains usable after closure-task cancellation");
            (error.kind, safe_result)
        };

        let (native_error, native_safe) = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut host = AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(7))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: true,
            };
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut host,
            )
            .expect("native host/runtime session starts");
            let error = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect_err("host wait cancels the suspended native async lambda");
            let safe_result = crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                safe,
                false,
            )
            .expect("native session remains usable after closure-task cancellation");
            (error.kind, safe_result)
        };

        assert!(matches!(interpreter_error, RuntimeErrorKind::Cancelled));
        assert!(matches!(native_error, RuntimeErrorKind::Cancelled));
        assert_eq!(interpreter_safe, RuntimeValue::Integer(7));
        assert_eq!(native_safe, interpreter_safe);
    }

    #[cfg(all(feature = "solution-native-baseline", unix))]
    #[test]
    fn real_http_callback_matches_interpreter_and_native_on_the_same_checked_cfg() {
        crate::isolate_test!(
            real_http_callback_matches_interpreter_and_native_on_the_same_checked_cfg,
            __isolated_body_real_http_callback_matches_interpreter_and_native_on_the_same_checked_cfg
        );
    }

    #[cfg(all(feature = "solution-native-baseline", unix))]
    #[allow(dead_code)]
    fn __isolated_body_real_http_callback_matches_interpreter_and_native_on_the_same_checked_cfg() {
        fn request_test_shutdown() {
            let pid = std::process::id().to_string();
            let status = Command::new("/bin/kill")
                .args(["-TERM", pid.as_str()])
                .status();
            if !status.is_ok_and(|status| status.success()) {
                std::process::exit(1);
            }
        }

        struct LoopbackHost(crate::host::ProcessHost);

        impl HostFunctions for LoopbackHost {
            fn configure_entry_source(&mut self, entry_source: &Path) -> Result<(), String> {
                self.0.configure_entry_source(entry_source)
            }

            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                self.0.link(modules, types)
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                self.0.call(function, arguments, tasks)
            }

            fn wait_for_event(&mut self, timeout: Duration) -> Result<HostEventPoll, String> {
                self.0.wait_for_event(timeout)
            }

            fn complete_callback(
                &mut self,
                request: HostCallbackId,
                outcome: Result<RuntimeValue, String>,
            ) -> Result<(), String> {
                let completion = self.0.complete_callback(request, outcome);
                request_test_shutdown();
                completion
            }
        }

        fn send_request(port: u16) -> Result<String, String> {
            let response = (|| {
                let deadline = std::time::Instant::now() + Duration::from_secs(8);
                let mut stream = loop {
                    match TcpStream::connect_timeout(
                        &std::net::SocketAddr::new(
                            std::net::IpAddr::V4(std::net::Ipv4Addr::LOCALHOST),
                            port,
                        ),
                        Duration::from_millis(100),
                    ) {
                        Ok(stream) => break stream,
                        Err(error) if std::time::Instant::now() < deadline => {
                            let _ = error;
                            thread::sleep(Duration::from_millis(10));
                        }
                        Err(error) => {
                            return Err(format!("HTTP listener did not become ready: {error}"));
                        }
                    }
                };
                stream
                    .set_read_timeout(Some(Duration::from_secs(5)))
                    .map_err(|error| format!("set HTTP response timeout: {error}"))?;
                stream
                    .write_all(
                        b"GET /users/4%32 HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n",
                    )
                    .map_err(|error| format!("send HTTP request: {error}"))?;
                let mut response = Vec::new();
                stream
                    .read_to_end(&mut response)
                    .map_err(|error| format!("read HTTP response: {error}"))?;
                String::from_utf8(response)
                    .map_err(|error| format!("HTTP response was not UTF-8: {error}"))
            })();
            if response.is_err() {
                request_test_shutdown();
            }
            response
        }

        fn response_without_date(response: &str) -> String {
            let (headers, body) = response
                .split_once("\r\n\r\n")
                .expect("HTTP response contains header/body separator");
            let headers = headers
                .lines()
                .filter(|line| !line.to_ascii_lowercase().starts_with("date:"))
                .collect::<Vec<_>>()
                .join("\r\n");
            format!("{headers}\r\n\r\n{body}")
        }

        fn run_once(
            cfg: &crate::cfg_ir::TypedCfgProgram,
            entry: crate::semantic::DeclarationId,
            entry_path: &Path,
            port: u16,
            native: bool,
        ) -> Result<String, RuntimeError> {
            let mut process_host = crate::host::ProcessHost::default();
            process_host.enable_standalone_shutdown();
            let mut host = LoopbackHost(process_host);
            host.configure_entry_source(entry_path)
                .expect("configure HTTP host source context");
            let client = thread::spawn(move || send_request(port));
            let outcome = if native {
                let mut backend = crate::native_baseline::NativeBaselineBackend;
                let mut session = crate::execution_backend::ExecutionBackend::create_session(
                    &mut backend,
                    cfg,
                    &mut host,
                )?;
                crate::execution_backend::ExecutionSession::run_application(
                    &mut session,
                    entry,
                    true,
                )
            } else {
                let mut interpreter = crate::execution::Interpreter::new(cfg, &mut host)?;
                interpreter.run_entry_to_completion(entry, Vec::new())
            };
            drop(host);
            let response = client
                .join()
                .expect("HTTP client thread completes")
                .expect("HTTP request reaches the VJ callback and receives a response");
            outcome.map(|_| response)
        }

        let reservation = TcpListener::bind("127.0.0.1:0").expect("reserve loopback port");
        let port = reservation.local_addr().unwrap().port();
        let package = TempPackage::new(&format!(
            r#"
import {{ Header, Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import {{ sleep }} from "std.clock"
import db from "std.db"
import httpRouter from "std.httpRouter"

async func main() {{
    let database = await db.open("sqlite::memory:")
    let mut label: string = "captured="
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/users/:id",
        handler: async (request: Request, parameters: [PathParameter]) => {{
            label = label + "before:"
            let id = httpRouter.parameter(parameters, "id")
            let beforeAwait = label
            await sleep(25)
            label = label + "after:"
            return Response {{
                filePath: "",
                removeFileAfterOpen: false,
                status: 200,
                headers: [Header {{ name: "x-content-type-options", value: "nosniff" }}],
                body: beforeAwait + id + " " + label + " path=" + request.path,
            }}
        }},
    }}]
    await httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }},
        routes,
    )
    await db.close(database)
}}
"#
        ));
        let stdlib = Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
        let resolver = PackageResolver::load(package.entry(), stdlib, crate::host::modules())
            .expect("HTTP package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("HTTP package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("HTTP package type checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("HTTP entry exists");
        let cfg = checked.lower_typed_cfg().expect("HTTP checked CFG lowers");

        drop(reservation);
        let interpreted = run_once(&cfg, entry, &package.entry(), port, false)
            .expect("interpreter run completes after graceful HTTP shutdown");
        let native = run_once(&cfg, entry, &package.entry(), port, true)
            .expect("Cranelift run completes after graceful HTTP shutdown");
        for response in [&interpreted, &native] {
            assert!(response.starts_with("HTTP/1.1 200 OK\r\n"), "{response:?}");
            assert_eq!(
                response
                    .lines()
                    .filter(|line| line.eq_ignore_ascii_case("x-content-type-options: nosniff"))
                    .count(),
                1,
                "HTTP response preserves the callback security header: {response:?}"
            );
            assert_eq!(
                response.split_once("\r\n\r\n").unwrap().1,
                "captured=before:42 captured=before:after: path=/users/4%32"
            );
        }
        assert_eq!(
            response_without_date(&native),
            response_without_date(&interpreted),
            "same checked CFG produced different HTTP responses"
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_async_continuation_preserves_shared_cell_closure_state() {
        let package = TempPackage::new(
            r#"
async func main() -> int {
    let mut counter: int = 1
    let increment: func(int) -> int = (amount: int) => {
        counter = counter + amount
        return counter
    }
    let first = increment(1)
    let fetched = await fetch()
    return counter + first + fetched
}
"#,
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude())
            .expect("package checks with fetch task signature");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async entry exists");
        let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let host = || AsyncEntryHost {
            pending: None,
            outcome: Some(Ok(HostValue::Integer(7))),
            provides_events: true,
            return_invalid_value: false,
            observed_scope: None,
            cancel_on_wait: false,
        };
        let interpreted = {
            let mut interpreter_host = host();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut interpreter_host)
                .expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter async entry completes")
        };
        let native = {
            let mut backend = crate::native_baseline::NativeBaselineBackend;
            let mut native_host = host();
            let mut native_session = crate::execution_backend::ExecutionBackend::create_session(
                &mut backend,
                &cfg,
                &mut native_host,
            )
            .expect("native runtime session starts");
            crate::execution_backend::ExecutionSession::run_application(
                &mut native_session,
                main,
                true,
            )
            .expect("native async entry completes")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(11));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_noncapturing_closure_field_returns_and_awaits_an_int_task() {
        crate::isolate_test!(
            native_noncapturing_closure_field_returns_and_awaits_an_int_task,
            __isolated_body_native_noncapturing_closure_field_returns_and_awaits_an_int_task
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_noncapturing_closure_field_returns_and_awaits_an_int_task() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> Task<int> } async func later(value: int) -> int { return value + 1; } async func main() -> int { let slot = HandlerSlot { handler: (value: int) => later(value) }; let pending = slot.handler(41); return await pending; }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("async closure package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("async closure package lowers to checked CFG");

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter completes the closure-returned Task<int>")
        };
        let native =
            crate::execution_backend::execute_entry(&cfg, main, &mut NoHostFunctions, true)
                .expect("Cranelift closure dispatch and native Task<int> continuation succeed");
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_async_named_function_field_returning_int_task() {
        crate::isolate_test!(
            native_backend_dispatches_async_named_function_field_returning_int_task,
            __isolated_body_native_backend_dispatches_async_named_function_field_returning_int_task
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_async_named_function_field_returning_int_task() {
        let package = TempPackage::new(
            "struct HandlerSlot { handler: (int) -> Task<int> } async func later(value: int) -> int { return value + 1; } async func main() -> int { let slot = HandlerSlot { handler: later }; return await slot.handler(41); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("async function field package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("async function field package lowers to checked CFG");

        let interpreted = {
            let mut host = NoHostFunctions;
            let mut interpreter =
                crate::execution::Interpreter::new(&cfg, &mut host).expect("interpreter starts");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter completes the async function-field call")
        };
        let native =
            crate::execution_backend::execute_entry(&cfg, main, &mut NoHostFunctions, true)
                .expect("Cranelift dispatches the async function field and awaits its task");
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_resumes_string_task_result_from_async_function_field() {
        crate::isolate_test!(
            native_backend_resumes_string_task_result_from_async_function_field,
            __isolated_body_native_backend_resumes_string_task_result_from_async_function_field
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_resumes_string_task_result_from_async_function_field() {
        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "measure".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        struct TextHost;
        impl HostFunctions for TextHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == text_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected string host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("unexpected string host function".to_owned());
                }
                let [RuntimeValue::String(value)] = arguments else {
                    return Err("unexpected string host arguments".to_owned());
                };
                if value.as_ref() != "task-string-result" {
                    return Err("native task string result was corrupted".to_owned());
                }
                Ok(RuntimeValue::Integer(value.len() as i64))
            }
        }

        let package = TempPackage::new(
            "import { measureText } from \"std.text\"; struct HandlerSlot { handler: (int) -> Task<string> } async func later(value: int) -> string { return \"task-string-result\"; } async func main() -> int { let slot = HandlerSlot { handler: later }; let text = await slot.handler(41); return measureText(text); }",
        );
        fs::write(
            package.stdlib().join("text.vj"),
            "import { measure } from \"intrinsic.text\"; export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [text_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("async String handler package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("async String handler package lowers to checked CFG");

        let interpreted = {
            let mut host = TextHost;
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links text host");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter resumes with the async String result")
        };
        let native = {
            let mut host = TextHost;
            crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift resumes with the owner-validated String handle")
        };
        assert_eq!(
            interpreted,
            RuntimeValue::Integer("task-string-result".len() as i64)
        );
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_resumes_http_response_task_from_async_handler_field() {
        crate::isolate_test!(
            native_backend_resumes_http_response_task_from_async_handler_field,
            __isolated_body_native_backend_resumes_http_response_task_from_async_handler_field
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_resumes_http_response_task_from_async_handler_field() {
        fn text_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.text".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "measure".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        struct TextHost;
        impl HostFunctions for TextHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == text_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected response text host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(function, ResolvedValue::Module(ModuleBinding::HostFunction(id)) if id.module().index() == 0 && id.ordinal() == 0)
                {
                    return Err("unexpected response text host function".to_owned());
                }
                let [RuntimeValue::String(value)] = arguments else {
                    return Err("unexpected response text host arguments".to_owned());
                };
                if value.as_ref() != "task-response-body" {
                    return Err("native Response task result was corrupted".to_owned());
                }
                Ok(RuntimeValue::Integer(value.len() as i64))
            }
        }

        let package = TempPackage::new(
            "import { Header, Response } from \"std.httpTypes\"; import { measureText } from \"std.text\"; struct HandlerSlot { handler: (int) -> Task<Response> } async func later(value: int) -> Response { return Response { status: 200, headers: [Header { name: \"content-type\", value: \"text/plain\" }], body: \"task-response-body\", filePath: \"\", removeFileAfterOpen: false }; } async func main() -> int { let slot = HandlerSlot { handler: later }; let response = await slot.handler(41); return measureText(response.body); }",
        );
        fs::write(
            package.stdlib().join("text.vj"),
            "import { measure } from \"intrinsic.text\"; export func measureText(value: string) -> int { return measure(value); }",
        )
        .unwrap();
        fs::write(
            package.stdlib().join("httpTypes.vj"),
            include_str!("../../vj/rust/std/httpTypes.vj"),
        )
        .unwrap();
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [text_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("HTTP Response handler package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("HTTP Response handler package lowers to checked CFG");

        let interpreted = {
            let mut host = TextHost;
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links text host");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter resumes with the HTTP Response")
        };
        let native = {
            let mut host = TextHost;
            crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift resumes with the owner-validated HTTP Response handle")
        };
        assert_eq!(
            interpreted,
            RuntimeValue::Integer("task-response-body".len() as i64)
        );
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_passes_path_parameter_arrays_to_async_handler_fields() {
        crate::isolate_test!(
            native_backend_passes_path_parameter_arrays_to_async_handler_fields,
            __isolated_body_native_backend_passes_path_parameter_arrays_to_async_handler_fields
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_passes_path_parameter_arrays_to_async_handler_fields() {
        fn route_index_module_spec() -> HostModuleSpec {
            let route_index = ExternalType::Nominal(ExternalNominalType {
                module: "std.httpRouterTypes".to_owned(),
                name: "RouteIndex".to_owned(),
            });
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.httpRouter".to_owned(),
                    abi_version: 1,
                },
                nominal_types: vec![ExternalNominalType {
                    module: "std.httpRouterTypes".to_owned(),
                    name: "RouteIndex".to_owned(),
                }],
                functions: vec![
                    HostFunctionSpec {
                        name: "compileRoutes".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                ExternalType::Array(Box::new(ExternalType::Builtin(
                                    BuiltinType::String,
                                ))),
                                ExternalType::Array(Box::new(ExternalType::Builtin(
                                    BuiltinType::String,
                                ))),
                            ],
                            result: route_index.clone(),
                        },
                    },
                    HostFunctionSpec {
                        name: "matchRoute".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                route_index.clone(),
                                ExternalType::Builtin(BuiltinType::String),
                                ExternalType::Builtin(BuiltinType::String),
                            ],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                    HostFunctionSpec {
                        name: "resolveRoute".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                route_index,
                                ExternalType::Builtin(BuiltinType::String),
                                ExternalType::Builtin(BuiltinType::String),
                            ],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                ],
            }
        }

        #[derive(Default)]
        struct StringHost {
            module: Option<usize>,
            scalar_length: Option<usize>,
        }

        impl HostFunctions for StringHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    if module.spec.key.name == "intrinsic.string" {
                        self.module = Some(module.id.index());
                        self.scalar_length = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "scalarLength");
                    }
                }
                if self.module.is_some() && self.scalar_length.is_some() {
                    Ok(())
                } else {
                    Err("intrinsic.string scalarLength ABI is missing".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected PathParameter host callable".to_owned());
                };
                if Some(id.module().index()) != self.module
                    || Some(id.ordinal()) != self.scalar_length
                {
                    return Err("unexpected PathParameter host function".to_owned());
                }
                let [RuntimeValue::String(value)] = arguments else {
                    return Err("PathParameter value was not a String".to_owned());
                };
                if value.as_ref() != "42" {
                    return Err("PathParameter value was corrupted".to_owned());
                }
                Ok(RuntimeValue::Integer(value.chars().count() as i64))
            }
        }

        let package = TempPackage::new(
            "import { PathParameter } from \"std.httpRouter\"; import { scalarLen } from \"std.string\"; struct HandlerSlot { handler: ([PathParameter]) -> Task<int> } async func later(parameters: [PathParameter]) -> int { return scalarLen(parameters[0].value); } async func main() -> int { let slot = HandlerSlot { handler: later }; let parameters = [PathParameter { name: \"id\", value: \"42\" }]; return await slot.handler(parameters); }",
        );
        let stdlib_root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../engine/vj/rust/std");
        let mut host_modules = crate::host::modules();
        let string_module = host_modules
            .iter_mut()
            .find(|module| module.key.name == "intrinsic.string")
            .expect("toolchain string host module exists");
        for function in [
            HostFunctionSpec {
                name: "indexOfFrom".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::Int),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            },
            HostFunctionSpec {
                name: "allAsciiIn".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Bool),
                },
            },
            HostFunctionSpec {
                name: "concatParts".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Array(Box::new(ExternalType::Builtin(
                        BuiltinType::String,
                    )))],
                    result: ExternalType::Builtin(BuiltinType::String),
                },
            },
        ] {
            string_module.functions.push(function);
        }
        host_modules.push(route_index_module_spec());
        let resolver = PackageResolver::load(package.entry(), &stdlib_root, host_modules)
            .expect("actual std.httpRouter dependencies resolve");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("actual PathParameter package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("PathParameter handler package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("PathParameter handler package lowers to checked CFG");

        let interpreted = {
            let mut host = StringHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links standard string ABI");
            interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter receives the actual PathParameter array")
        };
        let native = {
            let mut host = StringHost::default();
            crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift passes and roots the PathParameter array handle")
        };
        assert_eq!(interpreted, RuntimeValue::Integer(2));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_passes_request_and_path_parameter_arrays_to_async_handler_fields() {
        crate::isolate_test!(native_backend_passes_request_and_path_parameter_arrays_to_async_handler_fields, __isolated_body_native_backend_passes_request_and_path_parameter_arrays_to_async_handler_fields);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_passes_request_and_path_parameter_arrays_to_async_handler_fields()
     {
        fn test_bytes_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.testBytes".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "fromString".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Bytes),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct RequestHost {
            string_module: Option<usize>,
            scalar_length: Option<usize>,
            bytes_module: Option<usize>,
            from_string: Option<usize>,
            measured_strings: Vec<String>,
        }

        impl HostFunctions for RequestHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.string" => {
                            self.string_module = Some(module.id.index());
                            self.scalar_length = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "scalarLength");
                        }
                        "intrinsic.testBytes" if module.spec == test_bytes_module_spec() => {
                            self.bytes_module = Some(module.id.index());
                            self.from_string = Some(0);
                        }
                        _ => {}
                    }
                }
                if self.string_module.is_some()
                    && self.scalar_length.is_some()
                    && self.bytes_module.is_some()
                    && self.from_string.is_some()
                {
                    Ok(())
                } else {
                    Err("Request test host ABI is incomplete".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected Request test host callable".to_owned());
                };
                if Some(id.module().index()) == self.bytes_module
                    && Some(id.ordinal()) == self.from_string
                {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("Bytes.fromString expects one String".to_owned());
                    };
                    return Ok(RuntimeValue::Bytes(bytes::Bytes::copy_from_slice(
                        value.as_bytes(),
                    )));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.scalar_length
                {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("scalarLength expects one String".to_owned());
                    };
                    self.measured_strings.push(value.to_string());
                    return Ok(RuntimeValue::Integer(value.chars().count() as i64));
                }
                Err("unexpected Request test host function".to_owned())
            }
        }

        let package = TempPackage::new(
            r#"
import { Header, MultipartPart, Request, Response } from "std.httpTypes"
import { PathParameter } from "std.httpRouter"
import { scalarLen } from "std.string"
import { makeBytes } from "std.testBytes"

struct HandlerSlot { handler: (Request, [PathParameter]) -> Task<int> }
struct ResponseHandlerSlot { handler: (Request, [PathParameter]) -> Task<Response> }

async func later(request: Request, parameters: [PathParameter]) -> int {
    return scalarLen(request.path) + scalarLen(parameters[0].value)
}

async func respond(request: Request, parameters: [PathParameter]) -> Response {
    return Response {
        status: scalarLen(request.path),
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: parameters[0].value,
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func main() -> int {
    let slot = HandlerSlot { handler: later }
    let request = Request {
        method: "GET",
        path: "/users/42",
        query: "",
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: "",
        bodyBytes: makeBytes(""),
        multipartParts: [MultipartPart {
            fieldName: "", fileName: null, contentType: null,
            text: null, bytes: makeBytes(""),
        }],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
    let parameters = [PathParameter { name: "id", value: "42" }]
    return await slot.handler(request, parameters)
}

async func responseMain() -> int {
    let slot = ResponseHandlerSlot { handler: respond }
    let request = Request {
        method: "GET",
        path: "/users/42",
        query: "",
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: "",
        bodyBytes: makeBytes(""),
        multipartParts: [MultipartPart {
            fieldName: "", fileName: null, contentType: null,
            text: null, bytes: makeBytes(""),
        }],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
    let parameters = [PathParameter { name: "id", value: "42" }]
    let response = await slot.handler(request, parameters)
    return response.status + scalarLen(response.body)
}
"#,
        );
        let stdlib_root = package.stdlib();
        for (name, contents) in [
            ("httpTypes.vj", include_str!("../../vj/rust/std/httpTypes.vj")),
            (
                "httpRouterTypes.vj",
                include_str!("../../vj/rust/std/httpRouterTypes.vj"),
            ),
            ("httpRouter.vj", include_str!("../../vj/rust/std/httpRouter.vj")),
            ("http.vj", include_str!("../../vj/rust/std/http.vj")),
            ("string.vj", include_str!("../../vj/rust/std/string.vj")),
            ("url.vj", include_str!("../../vj/rust/std/url.vj")),
        ] {
            fs::write(stdlib_root.join(name), contents).unwrap();
        }
        fs::write(
            stdlib_root.join("testBytes.vj"),
            "import { fromString } from \"intrinsic.testBytes\"; export func makeBytes(value: string) -> Bytes { return fromString(value); }",
        )
        .unwrap();
        let mut host_modules = crate::host::modules();
        host_modules.push(test_bytes_module_spec());
        let resolver = PackageResolver::load(package.entry(), &stdlib_root, host_modules)
            .expect("actual Request and Route dependencies resolve");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("Request handler package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("Request handler package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("async main exists");
        let response_main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("responseMain")
            .expect("Response entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("Request handler package lowers to checked CFG");

        let interpreted_int = {
            let mut host = RequestHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links Request host ABI");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter passes Request and PathParameter values");
            drop(interpreter);
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        let interpreted_response = {
            let mut host = RequestHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links Response host ABI");
            let result = interpreter
                .run_entry_to_completion(response_main, Vec::new())
                .expect("interpreter awaits the combined RouteHandler Response");
            drop(interpreter);
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        let native_int = {
            let mut host = RequestHost::default();
            let result = crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift passes owner-safe Request and PathParameter handles");
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        let native_response = {
            let mut host = RequestHost::default();
            let result =
                crate::execution_backend::execute_entry(&cfg, response_main, &mut host, true)
                    .expect("Cranelift resumes Task<Response> for combined RouteHandler args");
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        assert_eq!(interpreted_int, RuntimeValue::Integer(11));
        assert_eq!(native_int, interpreted_int);
        assert_eq!(interpreted_response, RuntimeValue::Integer(11));
        assert_eq!(native_response, interpreted_response);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_owns_string_arrays_across_host_split_append_and_index() {
        crate::isolate_test!(
            native_backend_owns_string_arrays_across_host_split_append_and_index,
            __isolated_body_native_backend_owns_string_arrays_across_host_split_append_and_index
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_generic_nested_array_index_matches_interpreter() {
        crate::isolate_test!(
            native_generic_nested_array_index_matches_interpreter,
            __isolated_body_native_generic_nested_array_index_matches_interpreter
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_generic_array_updates_preserve_copied_snapshot() {
        crate::isolate_test!(
            native_generic_array_updates_preserve_copied_snapshot,
            __isolated_body_native_generic_array_updates_preserve_copied_snapshot
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_generic_array_updates_preserve_copied_snapshot() {
        let package = TempPackage::new(
            "func main() -> int { let original: [[int]] = [[1], [2]]; mut changed = original; changed.append([3]); changed[0] = [4, 5]; if original.length == 2 && original[0][0] == 1 && changed.length == 3 && changed[0][1] == 5 && changed[2][0] == 3 { return 42; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_generic_nested_array_index_matches_interpreter() {
        let package = TempPackage::new(
            "func main() -> int { let rows: [[int]] = [[1, 2], [3, 4]]; mut row = rows[1]; row.append(5); if rows[1].length == 2 && row.length == 3 && row[2] == 5 { return 42; } return 0; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_owns_string_arrays_across_host_split_append_and_index() {
        fn string_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.testStrings".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![
                    HostFunctionSpec {
                        name: "splitParts".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                ExternalType::Builtin(BuiltinType::String),
                                ExternalType::Builtin(BuiltinType::String),
                            ],
                            result: ExternalType::Array(Box::new(ExternalType::Builtin(
                                BuiltinType::String,
                            ))),
                        },
                    },
                    HostFunctionSpec {
                        name: "scalarLength".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                ],
            }
        }

        #[derive(Default)]
        struct StringArrayHost {
            module: Option<usize>,
            split: Option<usize>,
            scalar_length: Option<usize>,
        }

        impl HostFunctions for StringArrayHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    if module.spec == string_module_spec() {
                        self.module = Some(module.id.index());
                        self.split = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "splitParts");
                        self.scalar_length = module
                            .spec
                            .functions
                            .iter()
                            .position(|function| function.name == "scalarLength");
                    }
                }
                if self.module.is_some() && self.split.is_some() && self.scalar_length.is_some() {
                    Ok(())
                } else {
                    Err("test string-array host ABI is incomplete".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected string-array host callable".to_owned());
                };
                if Some(id.module().index()) != self.module {
                    return Err("unexpected string-array host module".to_owned());
                }
                if Some(id.ordinal()) == self.split {
                    let [RuntimeValue::String(value), RuntimeValue::String(delimiter)] = arguments
                    else {
                        return Err("splitParts expects two Strings".to_owned());
                    };
                    return Ok(RuntimeValue::Array(Arc::new(
                        value
                            .split(delimiter.as_ref())
                            .map(|part| RuntimeValue::String(Arc::from(part)))
                            .collect(),
                    )));
                }
                if Some(id.ordinal()) == self.scalar_length {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("scalarLength expects one String".to_owned());
                    };
                    return Ok(RuntimeValue::Integer(value.chars().count() as i64));
                }
                Err("unexpected string-array host function".to_owned())
            }
        }

        let package = TempPackage::new(
            "import { split, scalarLen } from \"std.string\"; func main() -> int { let segments = split(\"/users/:id\", \"/\"); mut parameterNames: [string] = []; parameterNames.append(segments[2]); return parameterNames.length + scalarLen(parameterNames[0]); }",
        );
        fs::write(
            package.stdlib().join("string.vj"),
            "import { splitParts, scalarLength } from \"intrinsic.testStrings\"; export func split(value: string, delimiter: string) -> [string] { return splitParts(value, delimiter); } export func scalarLen(value: string) -> int { return scalarLength(value); }",
        )
        .unwrap();
        let (interpreted, native) = {
            let resolver =
                PackageResolver::load(package.entry(), package.stdlib(), [string_module_spec()])
                    .expect("package resolves");
            let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
                .expect("package graph loads");
            let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
                .expect("String-array package checks");
            let entry_module = session.graph().entry();
            let main = checked.module_analysis().module_symbols[entry_module.index()]
                .declaration("main")
                .expect("main exists");
            let cfg = checked
                .lower_typed_cfg()
                .expect("String-array package lowers to checked CFG");
            let interpreted = {
                let mut host = StringArrayHost::default();
                let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                    .expect("interpreter links string-array host");
                interpreter
                    .run_entry(main, Vec::new())
                    .expect("interpreter executes String-array operations")
            };
            let native = {
                let mut host = StringArrayHost::default();
                crate::execution_backend::execute_entry(&cfg, main, &mut host, false)
                    .expect("Cranelift executes String-array operations")
            };
            (interpreted, native)
        };
        assert_eq!(interpreted, RuntimeValue::Integer(4));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_constructs_full_vjblog_application_routes_with_login_captures() {
        crate::isolate_test!(
            native_backend_constructs_full_vjblog_application_routes_with_login_captures,
            __isolated_body_native_backend_constructs_full_vjblog_application_routes_with_login_captures
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_constructs_full_vjblog_application_routes_with_login_captures()
     {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import { Database } from "std.db"
import crypto from "std.crypto"
import strings from "std.string"
import web from "vjblog/src/api/webIngress"
import policies from "vjblog/src/api/httpPolicies"
import routes from "vjblog/src/api/applicationRoutes"
import { ApplicationServices } from "vjblog/src/api/applicationRoutes"
import { LoginConfig } from "vjblog/src/api/authLoginRoutes"
import { RuntimeSchema } from "vjblog/src/db/schemaTyped"
import { ServerConfig } from "std.http"
import { serveWithMiddleware } from "std.httpRouter"

async func main() -> int {
    let pair = crypto.ed25519KeypairHex()
    let separator = strings.indexOf(pair, "|")
    let publicHex = strings.substring(pair, 0, separator)
    let privateHex = strings.substring(pair, separator + 1, strings.len(pair))
    let verificationKey = crypto.loadVerificationKey(publicHex)
    let loginConfig = LoginConfig {
        signingKey: crypto.loadSigningKey(strings.substring(privateHex, 0, 64), publicHex),
        verificationKey: verificationKey,
        previousVerificationKey: verificationKey,
        issuer: "vjblog",
        audience: "vjblog-api",
        keyId: "default",
        previousKeyId: "",
        rotationStartedAt: 0,
        clockSkewSeconds: 30,
        accessTtlSeconds: 900,
        refreshTtlSeconds: 2592000,
    }
    let application = routes.applicationRoutes(
        ApplicationServices {
            database: Database { token: 23 },
            rootDir: "/tmp/vjblog-native-route-construction",
            environment: "test",
            loginConfig: loginConfig,
        },
        RuntimeSchema { ready: true, publicPosts: true, metadata: true, healthCount: true },
    )
    let policy = policies.apiPolicies("test", "", "", 1000)
    let ingress = web.webIngress("", "", "", "", "", policy)
    await serveWithMiddleware(
        ServerConfig { host: "127.0.0.1", port: 0, maxRequestBodyBytes: 4096 },
        application,
        [ingress],
    )
    return application.length
}
"#,
        );
        let modules = vjblog_workspace_host_modules();
        let mut interpreter_host = TaxonomyHandlerHost::default();
        let mut native_host = TaxonomyHandlerHost::default();
        interpreter_host.request_path = "/api/posts".to_owned();
        native_host.request_path = "/api/posts".to_owned();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std"),
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        let RuntimeValue::Integer(route_count) = interpreted else {
            panic!("application route constructor returns an integer count");
        };
        assert!(
            route_count > 20,
            "expected the complete application route table"
        );
        assert_eq!(native, RuntimeValue::Integer(route_count));
        for host in [&interpreter_host, &native_host] {
            assert!(host.callback_sent);
            assert!(host.callback_released);
            assert!(host.server_completion_sent);
            assert_eq!(host.database_tokens, [23, 23, 23]);
            let response = host
                .callback_response
                .as_ref()
                .expect("full application route callback completed");
            let RuntimeValue::Struct { fields, .. } = response else {
                panic!("full application route callback returns a Response struct");
            };
            assert!(
                fields.iter().any(|(name, value)| {
                    name == "status" && value == &RuntimeValue::Integer(200)
                })
            );
            assert!(fields.iter().any(|(name, value)| {
                name == "body"
                    && matches!(value, RuntimeValue::String(body) if body.contains("\"items\":[]"))
            }));
        }
        assert_eq!(interpreter_host.queries, native_host.queries);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_keeps_process_database_handle_across_async_startup_queries() {
        crate::isolate_test!(
            native_backend_keeps_process_database_handle_across_async_startup_queries,
            __isolated_body_native_backend_keeps_process_database_handle_across_async_startup_queries
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_keeps_process_database_handle_across_async_startup_queries() {
        let package = VjBlogWorkspaceEntry::new(
            r#"
import db from "std.db"

async func main() -> int {
    let database = await db.open("sqlite::memory:")
    let rows = await db.query(database, "SELECT 1", [])
    await db.close(database)
    return rows.length
}
"#,
        );
        let modules = crate::host::modules();
        let resolver = PackageResolver::load(
            package.entry(),
            Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std"),
            modules,
        )
        .expect("database startup module graph resolves");
        let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
            .expect("database startup module graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("database startup program checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("database startup entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("database startup CFG lowers");

        let interpreted = {
            let mut host = crate::host::ProcessHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links production database host");
            interpreter
                .run_entry_to_completion(entry, Vec::new())
                .expect("interpreter completes database startup awaits")
        };
        let native = crate::execution_backend::execute_entry(
            &cfg,
            entry,
            &mut crate::host::ProcessHost::default(),
            true,
        )
        .expect("Cranelift completes database startup awaits");

        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(all(feature = "solution-native-baseline", unix))]
    #[test]
    fn native_backend_serves_full_vjblog_application_through_process_host() {
        crate::isolate_test!(
            native_backend_serves_full_vjblog_application_through_process_host,
            __isolated_body_native_backend_serves_full_vjblog_application_through_process_host
        );
    }

    #[cfg(all(feature = "solution-native-baseline", unix))]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_serves_full_vjblog_application_through_process_host() {
        let listener = TcpListener::bind("127.0.0.1:0").expect("reserve loopback port");
        let port = listener.local_addr().unwrap().port();
        drop(listener);
        let source = VjBlogWorkspaceEntry::new("");
        let runtime_root = source.0.join("runtime");
        let database_dir = runtime_root.join("data");
        fs::create_dir_all(&database_dir).unwrap();
        for directory in ["content", "media/uploads", "media/derived"] {
            fs::create_dir_all(runtime_root.join(directory)).unwrap();
        }
        let fixture = Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .unwrap()
            .parent()
            .unwrap()
            .join("docs/plan/evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r16/inputs/vjblog.db");
        let database_path = database_dir.join("vjblog.db");
        let seed = fs::read(&fixture).expect("read immutable R16 database seed");
        let api_source = Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .unwrap()
            .parent()
            .unwrap()
            .join("vjblog/api.vj");
        let source_text =
            fs::read_to_string(&api_source).expect("read production VJBlog API entry");
        let runtime_setup = format!(
            "async func main() -> int {{\n    env.set(\"VJBLOG_ROOT\", \"{}\")\n    env.set(\"VJBLOG_HOST\", \"127.0.0.1\")\n    env.set(\"VJBLOG_PORT\", \"{port}\")\n    env.set(\"VJ_ENV\", \"development\")",
            runtime_root.display(),
        );
        let source_text = source_text.replacen("async func main() -> int {", &runtime_setup, 1);
        assert_ne!(source_text, fs::read_to_string(&api_source).unwrap());
        fs::write(source.entry(), source_text).unwrap();
        let resolver = PackageResolver::load(
            source.entry(),
            Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std"),
            crate::host::modules(),
        )
        .expect("full VJBlog ProcessHost module graph resolves");
        let session = CompilationSession::load(&source.entry(), &VjSourceParser, &resolver)
            .expect("full VJBlog ProcessHost module graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("full VJBlog ProcessHost program checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("full VJBlog ProcessHost entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("full VJBlog ProcessHost CFG lowers");
        for native in [false, true] {
            fs::write(&database_path, &seed).expect("restore private database seed");
            let client = std::thread::spawn(move || {
                struct ShutdownOnDrop(bool);
                impl Drop for ShutdownOnDrop {
                    fn drop(&mut self) {
                        if self.0 {
                            let _ = std::process::Command::new("kill")
                                .args(["-TERM", &std::process::id().to_string()])
                                .status();
                        }
                    }
                }
                let mut shutdown = ShutdownOnDrop(true);
                let address = format!("127.0.0.1:{port}");
                let startup_deadline = std::time::Instant::now() + Duration::from_secs(30);
                while std::time::Instant::now() < startup_deadline {
                    if let Ok(mut stream) = TcpStream::connect(&address) {
                        stream
                            .set_read_timeout(Some(Duration::from_secs(3)))
                            .unwrap();
                        stream
                            .write_all(
                                b"GET /health HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n",
                            )
                            .unwrap();
                        let mut responses = vec![String::new()];
                        stream.read_to_string(&mut responses[0]).unwrap();
                        for path in ["/api/posts", "/api/metadata"] {
                            let mut stream = TcpStream::connect(&address)
                                .expect("production HTTP listener accepts public-read requests");
                            stream
                                .set_read_timeout(Some(Duration::from_secs(3)))
                                .unwrap();
                            write!(
                                stream,
                                "GET {path} HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n"
                            )
                            .unwrap();
                            let mut response = String::new();
                            stream.read_to_string(&mut response).unwrap();
                            responses.push(response);
                        }
                        // The isolated process enabled ProcessHost's graceful
                        // SIGTERM listener before entering the checked program.
                        let signal = std::process::Command::new("kill")
                            .args(["-TERM", &std::process::id().to_string()])
                            .status()
                            .expect("send graceful shutdown signal");
                        assert!(signal.success(), "SIGTERM command failed");
                        shutdown.0 = false;
                        return responses;
                    }
                    std::thread::sleep(Duration::from_millis(20));
                }
                panic!("HTTP listener did not accept the health request within 30 seconds");
            });
            let mut host = crate::host::ProcessHost::default();
            host.enable_standalone_shutdown();
            host.configure_entry_source(&source.entry())
                .expect("production ProcessHost receives the entry source path");
            let result = if native {
                crate::execution_backend::execute_entry(&cfg, entry, &mut host, true)
                    .expect("Cranelift full VJBlog HTTP task completes cleanly")
            } else {
                let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                    .expect("interpreter links production VJBlog host");
                interpreter
                    .run_entry_to_completion(entry, Vec::new())
                    .expect("interpreter full VJBlog HTTP task completes cleanly")
            };
            let response = client.join().expect("HTTP client thread completes");
            assert_eq!(result, RuntimeValue::Integer(0));
            assert_eq!(response.len(), 3);
            for response in &response {
                assert!(response.starts_with("HTTP/1.1 200"), "{response}");
                assert!(
                    response.contains("content-type: application/json"),
                    "{response}"
                );
            }
            assert!(
                response[0].contains("\"schema_ready\":true"),
                "{}",
                response[0]
            );
            assert!(response[1].contains("\"items\":"), "{}", response[1]);
            assert!(response[2].contains("\"site_title\":"), "{}", response[2]);
            assert_eq!(fs::read(&database_path).unwrap(), seed);
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_owns_compiled_route_shaped_arrays_with_nested_string_arrays() {
        crate::isolate_test!(native_backend_owns_compiled_route_shaped_arrays_with_nested_string_arrays, __isolated_body_native_backend_owns_compiled_route_shaped_arrays_with_nested_string_arrays);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_owns_compiled_route_shaped_arrays_with_nested_string_arrays()
    {
        let package = TempPackage::new(
            "struct CompiledRoute { method: string, pattern: string, segments: [string], parameterSegmentIndices: [int], parameterNames: [string], exact: bool, handler: (int) -> int } func addOne(value: int) -> int { return value + 1; } func main() -> int { mut compiled: [CompiledRoute] = []; let route = CompiledRoute { method: \"GET\", pattern: \"/users/:id\", segments: [\"\", \"users\", \":id\"], parameterSegmentIndices: [2], parameterNames: [\"id\"], exact: false, handler: addOne }; compiled.append(route); let selected = compiled[0]; return selected.handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_propagates_handler_targets_through_compile_route_shaped_calls() {
        crate::isolate_test!(native_backend_propagates_handler_targets_through_compile_route_shaped_calls, __isolated_body_native_backend_propagates_handler_targets_through_compile_route_shaped_calls);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_propagates_handler_targets_through_compile_route_shaped_calls()
     {
        let package = TempPackage::new(
            "struct Route { pattern: string, handler: (int) -> int } struct CompiledRoute { pattern: string, segments: [string], parameterSegmentIndices: [int], parameterNames: [string], exact: bool, handler: (int) -> int } func compileRoute(route: Route) -> CompiledRoute { return CompiledRoute { pattern: route.pattern, segments: [\"\", \"users\", \":id\"], parameterSegmentIndices: [2], parameterNames: [\"id\"], exact: false, handler: route.handler }; } func addOne(value: int) -> int { return value + 1; } func subtractOne(value: int) -> int { return value - 1; } func main() -> int { let routes: [Route] = [Route { pattern: \"/users/:id\", handler: addOne }, Route { pattern: \"/other/:id\", handler: subtractOne }]; let compiledRoute = compileRoute(routes[0]); mut compiled: [CompiledRoute] = []; compiled.append(compiledRoute); return compiled[0].handler(41); }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(42));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_dispatches_indexed_async_route_array_handlers() {
        crate::isolate_test!(
            native_backend_dispatches_indexed_async_route_array_handlers,
            __isolated_body_native_backend_dispatches_indexed_async_route_array_handlers
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_dispatches_indexed_async_route_array_handlers() {
        fn route_index_module_spec() -> HostModuleSpec {
            let route_index = ExternalType::Nominal(ExternalNominalType {
                module: "std.httpRouterTypes".to_owned(),
                name: "RouteIndex".to_owned(),
            });
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.httpRouter".to_owned(),
                    abi_version: 1,
                },
                nominal_types: vec![ExternalNominalType {
                    module: "std.httpRouterTypes".to_owned(),
                    name: "RouteIndex".to_owned(),
                }],
                functions: vec![
                    HostFunctionSpec {
                        name: "compileRoutes".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                ExternalType::Array(Box::new(ExternalType::Builtin(
                                    BuiltinType::String,
                                ))),
                                ExternalType::Array(Box::new(ExternalType::Builtin(
                                    BuiltinType::String,
                                ))),
                            ],
                            result: route_index.clone(),
                        },
                    },
                    HostFunctionSpec {
                        name: "matchRoute".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                route_index.clone(),
                                ExternalType::Builtin(BuiltinType::String),
                                ExternalType::Builtin(BuiltinType::String),
                            ],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                    HostFunctionSpec {
                        name: "resolveRoute".to_owned(),
                        signature: ExternalFunctionSignature {
                            parameters: vec![
                                route_index,
                                ExternalType::Builtin(BuiltinType::String),
                                ExternalType::Builtin(BuiltinType::String),
                            ],
                            result: ExternalType::Builtin(BuiltinType::Int),
                        },
                    },
                ],
            }
        }

        fn test_bytes_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.testBytes".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "fromString".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                        result: ExternalType::Builtin(BuiltinType::Bytes),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct RouteHost {
            string_module: Option<usize>,
            scalar_length: Option<usize>,
            bytes_module: Option<usize>,
            measured_strings: Vec<String>,
        }

        impl HostFunctions for RouteHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.string" => {
                            self.string_module = Some(module.id.index());
                            self.scalar_length = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "scalarLength");
                        }
                        "intrinsic.testBytes" if module.spec == test_bytes_module_spec() => {
                            self.bytes_module = Some(module.id.index());
                        }
                        _ => {}
                    }
                }
                if self.string_module.is_some()
                    && self.scalar_length.is_some()
                    && self.bytes_module.is_some()
                {
                    Ok(())
                } else {
                    Err("indexed Route test host ABI is incomplete".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected indexed Route host callable".to_owned());
                };
                if Some(id.module().index()) == self.bytes_module && id.ordinal() == 0 {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("test Bytes constructor expects a String".to_owned());
                    };
                    return Ok(RuntimeValue::Bytes(bytes::Bytes::copy_from_slice(
                        value.as_bytes(),
                    )));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.scalar_length
                {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("scalarLength expects a String".to_owned());
                    };
                    self.measured_strings.push(value.to_string());
                    return Ok(RuntimeValue::Integer(value.chars().count() as i64));
                }
                Err("unexpected indexed Route host function".to_owned())
            }
        }

        let package = TempPackage::new(
            r#"
import { Header, MultipartPart, Request, Response } from "std.httpTypes"
import { PathParameter, Route } from "std.httpRouter"
import { scalarLen } from "std.string"
import { makeBytes } from "std.testBytes"

async func health(request: Request, parameters: [PathParameter]) -> Response {
    return Response {
        status: scalarLen(request.path),
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: "health",
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func user(request: Request, parameters: [PathParameter]) -> Response {
    return Response {
        status: scalarLen(request.path),
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: parameters[0].value,
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func main() -> int {
    mut routes: [Route] = []
    routes.append(Route { method: "GET", pattern: "/health", handler: health })
    routes.append(Route { method: "GET", pattern: "/users/:id", handler: user })
    let request = Request {
        method: "GET",
        path: "/users/42",
        query: "",
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: "",
        bodyBytes: makeBytes(""),
        multipartParts: [MultipartPart {
            fieldName: "", fileName: null, contentType: null,
            text: null, bytes: makeBytes(""),
        }],
        multipartError: null,
        remoteAddress: "127.0.0.1",
        isSecure: false,
    }
    let parameters = [PathParameter { name: "id", value: "42" }]
    let selectedIndex = 1
    let response = await routes[selectedIndex].handler(request, parameters)
    return response.status + scalarLen(response.body)
}
"#,
        );
        let stdlib_root = package.stdlib();
        for (name, contents) in [
            ("httpTypes.vj", include_str!("../../vj/rust/std/httpTypes.vj")),
            (
                "httpRouterTypes.vj",
                include_str!("../../vj/rust/std/httpRouterTypes.vj"),
            ),
            ("httpRouter.vj", include_str!("../../vj/rust/std/httpRouter.vj")),
            ("http.vj", include_str!("../../vj/rust/std/http.vj")),
            ("string.vj", include_str!("../../vj/rust/std/string.vj")),
            ("url.vj", include_str!("../../vj/rust/std/url.vj")),
        ] {
            fs::write(stdlib_root.join(name), contents).unwrap();
        }
        fs::write(
            stdlib_root.join("testBytes.vj"),
            "import { fromString } from \"intrinsic.testBytes\"; export func makeBytes(value: string) -> Bytes { return fromString(value); }",
        )
        .unwrap();
        let mut host_modules = crate::host::modules();
        let string_module = host_modules
            .iter_mut()
            .find(|module| module.key.name == "intrinsic.string")
            .expect("toolchain string host module exists");
        for function in [
            HostFunctionSpec {
                name: "indexOfFrom".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::Int),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Int),
                },
            },
            HostFunctionSpec {
                name: "allAsciiIn".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        ExternalType::Builtin(BuiltinType::String),
                        ExternalType::Builtin(BuiltinType::String),
                    ],
                    result: ExternalType::Builtin(BuiltinType::Bool),
                },
            },
            HostFunctionSpec {
                name: "concatParts".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Array(Box::new(ExternalType::Builtin(
                        BuiltinType::String,
                    )))],
                    result: ExternalType::Builtin(BuiltinType::String),
                },
            },
        ] {
            string_module.functions.push(function);
        }
        host_modules.push(route_index_module_spec());
        host_modules.push(test_bytes_module_spec());
        let resolver = PackageResolver::load(package.entry(), &stdlib_root, host_modules)
            .expect("actual Route and Request dependencies resolve");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("indexed Route package graph loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("indexed Route package checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("Route entry exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("indexed Route package lowers to checked CFG");

        let interpreted = {
            let mut host = RouteHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links Route host ABI");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter invokes the selected indexed Route handler");
            drop(interpreter);
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        let native = {
            let mut host = RouteHost::default();
            let result = crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift dispatches the statically analyzed Route handler set");
            assert_eq!(host.measured_strings, ["/users/42", "42"]);
            result
        };
        assert_eq!(interpreted, RuntimeValue::Integer(11));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_runs_public_http_router_callback_path() {
        crate::isolate_test!(
            native_backend_runs_public_http_router_callback_path,
            __isolated_body_native_backend_runs_public_http_router_callback_path
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_runs_public_http_router_callback_path() {
        #[derive(Default)]
        struct ServePathHost {
            string_module: Option<usize>,
            split: Option<usize>,
            starts_with: Option<usize>,
            scalar_length: Option<usize>,
            slice_scalars: Option<usize>,
            url_module: Option<usize>,
            decode_path_segment: Option<usize>,
            route_module: Option<usize>,
            compile_routes: Option<usize>,
            resolve_route: Option<usize>,
            http_module: Option<usize>,
            serve_http: Option<usize>,
            callback: Option<HostCallbackHandle>,
            server_task: Option<TaskId>,
            callback_sent: bool,
            callback_released: bool,
            server_completion_sent: bool,
            callback_response: Option<RuntimeValue>,
            scalar_inputs: Vec<String>,
        }

        impl HostFunctions for ServePathHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                for module in modules {
                    match module.spec.key.name.as_str() {
                        "intrinsic.string" => {
                            self.string_module = Some(module.id.index());
                            self.split = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "split");
                            self.starts_with = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "startsWith");
                            self.scalar_length = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "scalarLength");
                            self.slice_scalars = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "sliceScalars");
                        }
                        "intrinsic.httpRouter" => {
                            self.route_module = Some(module.id.index());
                            self.compile_routes = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "compileRoutes");
                            self.resolve_route = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "resolveRoute");
                        }
                        "intrinsic.url" => {
                            self.url_module = Some(module.id.index());
                            self.decode_path_segment = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "decodePathSegment");
                        }
                        "intrinsic.http" => {
                            self.http_module = Some(module.id.index());
                            self.serve_http = module
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == "serveHttp");
                        }
                        _ => {}
                    }
                }
                if self.string_module.is_some()
                    && self.split.is_some()
                    && self.starts_with.is_some()
                    && self.scalar_length.is_some()
                    && self.slice_scalars.is_some()
                    && self.url_module.is_some()
                    && self.decode_path_segment.is_some()
                    && self.route_module.is_some()
                    && self.compile_routes.is_some()
                    && self.resolve_route.is_some()
                    && self.http_module.is_some()
                    && self.serve_http.is_some()
                {
                    Ok(())
                } else {
                    Err(format!(
                        "serve-path test host ABI is incomplete (string={:?}, split={:?}, startsWith={:?}, scalarLength={:?}, sliceScalars={:?}, url={:?}, decodePathSegment={:?}, router={:?}, compileRoutes={:?}, resolveRoute={:?}, http={:?}, serveHttp={:?})",
                        self.string_module,
                        self.split,
                        self.starts_with,
                        self.scalar_length,
                        self.slice_scalars,
                        self.url_module,
                        self.decode_path_segment,
                        self.route_module,
                        self.compile_routes,
                        self.resolve_route,
                        self.http_module,
                        self.serve_http,
                    ))
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                let ResolvedValue::Module(ModuleBinding::HostFunction(id)) = function else {
                    return Err("unexpected serve-path host callable".to_owned());
                };
                if Some(id.module().index()) == self.url_module
                    && Some(id.ordinal()) == self.decode_path_segment
                {
                    let [RuntimeValue::String(segment)] = arguments else {
                        return Err("decodePathSegment expects one String".to_owned());
                    };
                    return Ok(crate::url_runtime::decode_path_segment(segment)
                        .map(|value| RuntimeValue::String(Arc::from(value)))
                        .unwrap_or(RuntimeValue::Null));
                }
                if Some(id.module().index()) == self.http_module
                    && Some(id.ordinal()) == self.serve_http
                {
                    let [
                        RuntimeValue::Struct { .. },
                        callback @ (RuntimeValue::Function(_) | RuntimeValue::Closure(_)),
                    ] = arguments
                    else {
                        return Err("serveHttp expects ServerConfig and a handler".to_owned());
                    };
                    let task = tasks.create_pending_task_for_call().map_err(|error| {
                        format!("could not create server task: {:?}", error.kind)
                    })?;
                    self.callback = Some(tasks.retain_callback(callback).map_err(|error| {
                        format!("could not retain request handler: {:?}", error.kind)
                    })?);
                    self.server_task = Some(task);
                    return Ok(RuntimeValue::Task(task));
                }
                if Some(id.module().index()) == self.route_module
                    && Some(id.ordinal()) == self.compile_routes
                {
                    let [RuntimeValue::Array(methods), RuntimeValue::Array(patterns)] = arguments
                    else {
                        return Err("compileRoutes expects two String arrays".to_owned());
                    };
                    if methods.len() != patterns.len() {
                        return Err("HTTP router method and pattern counts differ".to_owned());
                    }
                    let mut routes = Vec::with_capacity(methods.len());
                    for (method, pattern) in methods.iter().zip(patterns.iter()) {
                        let (RuntimeValue::String(method), RuntimeValue::String(pattern)) =
                            (method, pattern)
                        else {
                            return Err(
                                "HTTP router methods and patterns must be strings".to_owned()
                            );
                        };
                        routes.push(crate::http_route_index::HttpRoutePattern {
                            method: method.to_string(),
                            pattern: pattern.to_string(),
                        });
                    }
                    return tasks
                        .http_route_index_value(
                            &ExternalNominalType {
                                module: "std.httpRouterTypes".to_owned(),
                                name: "RouteIndex".to_owned(),
                            },
                            crate::http_route_index::HttpRouteIndex::new(&routes),
                        )
                        .map_err(|error| format!("{error:?}"));
                }
                if Some(id.module().index()) == self.route_module
                    && Some(id.ordinal()) == self.resolve_route
                {
                    let [
                        RuntimeValue::HttpRouteIndex(index),
                        RuntimeValue::String(method),
                        RuntimeValue::String(path),
                    ] = arguments
                    else {
                        return Err("resolveRoute arguments are malformed".to_owned());
                    };
                    if !tasks.owns_http_route_index(index) {
                        return Err(
                            "HTTP route index belongs to another execution owner".to_owned()
                        );
                    }
                    let result = index
                        .resolve(method, path)
                        .ok_or_else(|| "HTTP route index exceeds the VJ integer range".to_owned())?;
                    return Ok(RuntimeValue::Integer(result));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.split
                {
                    let [RuntimeValue::String(value), RuntimeValue::String(delimiter)] = arguments
                    else {
                        return Err("string.split expects two Strings".to_owned());
                    };
                    return Ok(RuntimeValue::Array(Arc::new(
                        value
                            .split(delimiter.as_ref())
                            .map(|part| RuntimeValue::String(Arc::from(part)))
                            .collect(),
                    )));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.starts_with
                {
                    let [RuntimeValue::String(value), RuntimeValue::String(prefix)] = arguments
                    else {
                        return Err("string.startsWith expects two Strings".to_owned());
                    };
                    return Ok(RuntimeValue::Boolean(value.starts_with(prefix.as_ref())));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.scalar_length
                {
                    let [RuntimeValue::String(value)] = arguments else {
                        return Err("string.scalarLength expects one String".to_owned());
                    };
                    self.scalar_inputs.push(value.to_string());
                    return Ok(RuntimeValue::Integer(value.chars().count() as i64));
                }
                if Some(id.module().index()) == self.string_module
                    && Some(id.ordinal()) == self.slice_scalars
                {
                    let [
                        RuntimeValue::String(value),
                        RuntimeValue::Integer(start),
                        RuntimeValue::Integer(end),
                    ] = arguments
                    else {
                        return Err("string.sliceScalars arguments are malformed".to_owned());
                    };
                    let start = usize::try_from(*start).map_err(|error| error.to_string())?;
                    let end = usize::try_from(*end).map_err(|error| error.to_string())?;
                    return Ok(RuntimeValue::String(Arc::from(
                        value
                            .chars()
                            .skip(start)
                            .take(end.saturating_sub(start))
                            .collect::<String>(),
                    )));
                }
                Err("unexpected HTTP callback-path host function".to_owned())
            }

            fn wait_for_event(
                &mut self,
                _timeout: std::time::Duration,
            ) -> Result<HostEventPoll, String> {
                if !self.callback_sent {
                    self.callback_sent = true;
                    return Ok(HostEventPoll::Event(HostEvent::Callback(
                        HostCallbackInvocation {
                            request: HostCallbackId(7),
                            callback: self
                                .callback
                                .ok_or_else(|| "serveHttp did not retain its handler".to_owned())?,
                            arguments: vec![HostValue::Struct {
                                nominal: ExternalNominalType {
                                    module: "std.http".to_owned(),
                                    name: "Request".to_owned(),
                                },
                                fields: vec![
                                    ("method".to_owned(), HostValue::String(Arc::from("GET"))),
                                    (
                                        "path".to_owned(),
                                        HostValue::String(Arc::from("/users/4%32")),
                                    ),
                                    ("query".to_owned(), HostValue::String(Arc::from(""))),
                                    ("headers".to_owned(), HostValue::Array(Vec::new())),
                                    ("body".to_owned(), HostValue::String(Arc::from(""))),
                                    (
                                        "bodyBytes".to_owned(),
                                        HostValue::Bytes(bytes::Bytes::new()),
                                    ),
                                    ("multipartParts".to_owned(), HostValue::Array(Vec::new())),
                                    ("multipartError".to_owned(), HostValue::Null),
                                    (
                                        "remoteAddress".to_owned(),
                                        HostValue::String(Arc::from("127.0.0.1")),
                                    ),
                                    ("isSecure".to_owned(), HostValue::Boolean(false)),
                                ],
                            }],
                        },
                    )));
                }
                if self.callback_response.is_some() && !self.callback_released {
                    self.callback_released = true;
                    return Ok(HostEventPoll::Event(HostEvent::CallbackRelease(
                        self.callback.unwrap(),
                    )));
                }
                if self.callback_released && !self.server_completion_sent {
                    self.server_completion_sent = true;
                    return Ok(HostEventPoll::Event(HostEvent::TaskCompletion(
                        HostTaskCompletion {
                            task: self.server_task.ok_or_else(|| {
                                "serveHttp did not create a server task".to_owned()
                            })?,
                            outcome: Ok(HostValue::Null),
                        },
                    )));
                }
                Ok(HostEventPoll::TimedOut)
            }

            fn complete_callback(
                &mut self,
                request: HostCallbackId,
                outcome: Result<RuntimeValue, String>,
            ) -> Result<(), String> {
                if request != HostCallbackId(7) {
                    return Err("unexpected HTTP callback request ID".to_owned());
                }
                self.callback_response = Some(outcome?);
                Ok(())
            }
        }

        let package = TempPackage::new(
            r#"
import { Header, Request, Response, ServerConfig } from "std.httpTypes"
import { Handler } from "std.http"
import { Middleware, PathParameter, Route, serveWithMiddleware } from "std.httpRouter"
import { scalarLen } from "std.string"

async func health(request: Request, parameters: [PathParameter]) -> Response {
    return Response {
        status: 200,
        headers: [Header { name: "content-type", value: "text/plain" }],
        body: "health",
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func selected(request: Request, parameters: [PathParameter]) -> Response {
    let pathLength = scalarLen(request.path)
    let parameterLength = scalarLen(parameters[0].value)
    return Response {
        status: pathLength + parameterLength,
        headers: [Header { name: "x-path-length", value: "9" }],
        body: parameters[0].value,
        filePath: "",
        removeFileAfterOpen: false,
    }
}

async func main() -> int {
    let routes: [Route] = [
        Route { method: "GET", pattern: "/health", handler: health },
        Route { method: "GET", pattern: "/users/:id", handler: selected },
    ]
    let middleware: [Middleware] = [(next: Handler) => next]
    await serveWithMiddleware(
        ServerConfig { host: "127.0.0.1", port: 0, maxRequestBodyBytes: 4096 },
        routes,
        middleware,
    )
    return 1
}
"#,
        );
        let stdlib_root = package.stdlib();
        for (name, contents) in [
            ("httpTypes.vj", include_str!("../../vj/rust/std/httpTypes.vj")),
            (
                "httpRouterTypes.vj",
                include_str!("../../vj/rust/std/httpRouterTypes.vj"),
            ),
            ("httpRouter.vj", include_str!("../../vj/rust/std/httpRouter.vj")),
            ("http.vj", include_str!("../../vj/rust/std/http.vj")),
            ("string.vj", include_str!("../../vj/rust/std/string.vj")),
            ("url.vj", include_str!("../../vj/rust/std/url.vj")),
        ] {
            fs::write(stdlib_root.join(name), contents).unwrap();
        }
        // This fixture uses the production stdlib and must consume its
        // canonical Host ABI unchanged. Appending duplicate declarations
        // makes linking fail before router behavior is tested.
        let host_modules = crate::host::modules();
        let resolver = PackageResolver::load(package.entry(), &stdlib_root, host_modules)
            .expect("actual std.httpRouter dependencies resolve");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("stdlib dispatch fixture loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
            .expect("stdlib dispatch fixture checks");
        let entry_module = session.graph().entry();
        let main = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("main exists");
        let cfg = checked
            .lower_typed_cfg()
            .expect("stdlib dispatch fixture lowers to checked CFG");

        let interpreted = {
            let mut host = ServePathHost::default();
            let mut interpreter = crate::execution::Interpreter::new(&cfg, &mut host)
                .expect("interpreter links route compile/dispatch host");
            let result = interpreter
                .run_entry_to_completion(main, Vec::new())
                .expect("interpreter serves one Request through the route callback");
            drop(interpreter);
            assert!(
                host.scalar_inputs.contains(&"/users/4%32".to_owned())
                    && host.scalar_inputs.contains(&"42".to_owned()),
                "the selected handler should observe the callback Request and decoded route parameter"
            );
            assert!(host.callback_released);
            assert!(host.server_completion_sent);
            let RuntimeValue::Struct { fields, .. } = host
                .callback_response
                .expect("host receives one callback response")
            else {
                panic!("HTTP callback result is a Response struct");
            };
            assert!(fields.iter().any(|(name, value)| {
                name == "body" && value == &RuntimeValue::String(Arc::from("42"))
            }));
            assert!(
                fields.iter().any(|(name, value)| {
                    name == "status" && value == &RuntimeValue::Integer(13)
                })
            );
            result
        };
        let native = {
            let mut host = ServePathHost::default();
            let result = crate::execution_backend::execute_entry(&cfg, main, &mut host, true)
                .expect("Cranelift serves one Request through the native route callback");
            assert!(
                host.scalar_inputs.contains(&"/users/4%32".to_owned())
                    && host.scalar_inputs.contains(&"42".to_owned()),
                "the selected native handler should observe the Request and decoded route parameter"
            );
            assert!(host.callback_released);
            assert!(host.server_completion_sent);
            let RuntimeValue::Struct { fields, .. } = host
                .callback_response
                .expect("native callback returns one Response")
            else {
                panic!("native HTTP callback result is a Response struct");
            };
            assert!(fields.iter().any(|(name, value)| {
                name == "body" && value == &RuntimeValue::String(Arc::from("42"))
            }));
            assert!(
                fields.iter().any(|(name, value)| {
                    name == "status" && value == &RuntimeValue::Integer(13)
                })
            );
            result
        };
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures() {
        crate::isolate_test!(native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures, __isolated_body_native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures()
     {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import { Database } from "std.db"
import taxonomy from "vjblog/src/api/publicTaxonomyRoutes"

func main() -> int {
    let database = Database { token: 23 }
    let routes = taxonomy.publicTaxonomyRoutes(database)
    return routes.length
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_workspace_entry(&source.entry());

        assert_eq!(interpreted, RuntimeValue::Integer(4));
        assert_eq!(native, interpreted);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_invokes_vjblog_taxonomy_handler_with_captured_database() {
        crate::isolate_test!(
            native_backend_invokes_vjblog_taxonomy_handler_with_captured_database,
            __isolated_body_native_backend_invokes_vjblog_taxonomy_handler_with_captured_database
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_invokes_vjblog_taxonomy_handler_with_captured_database() {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import { Database } from "std.db"
import taxonomy from "vjblog/src/api/publicTaxonomyRoutes"
import { createRequest, recordResponse } from "std.testTaxonomyRequest"

async func main() -> int {
    let route = taxonomy.publicCategoryRoute(Database { token: 23 })
    let response = await route.handler(createRequest(), [])
    return recordResponse(response)
}
"#,
        );
        let test_stdlib = VjBlogTestStdlib::new();
        let mut modules = vjblog_workspace_host_modules();
        modules.push(taxonomy_handler_test_host_module());
        let mut interpreter_host = TaxonomyHandlerHost::default();
        let mut native_host = TaxonomyHandlerHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &test_stdlib.0,
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, native);
        assert_eq!(interpreter_host.queries.len(), 2);
        assert_eq!(native_host.queries.len(), 2);
        assert_eq!(interpreter_host.database_tokens, [23, 23]);
        assert_eq!(
            native_host.database_tokens,
            interpreter_host.database_tokens
        );
        assert_eq!(interpreted, RuntimeValue::Integer(200));
        assert_eq!(native_host.response_statuses, [200]);
        assert_eq!(interpreter_host.response_statuses, [200]);
        assert_eq!(
            native_host.response_bodies,
            interpreter_host.response_bodies
        );
        assert!(native_host.response_bodies[0].contains("\"items\":[]"));
        assert!(interpreter_host.queries[0].contains("COUNT(DISTINCT categories.slug)"));
        assert_eq!(native_host.queries, interpreter_host.queries);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_serves_vjblog_taxonomy_route_through_http_callback() {
        crate::isolate_test!(
            native_backend_serves_vjblog_taxonomy_route_through_http_callback,
            __isolated_body_native_backend_serves_vjblog_taxonomy_route_through_http_callback
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_serves_vjblog_taxonomy_route_through_http_callback() {
        let source = VjBlogWorkspaceEntry::new(
            r#"
import { Database } from "std.db"
import taxonomy from "vjblog/src/api/publicTaxonomyRoutes"
import { ServerConfig } from "std.http"
import { serve } from "std.httpRouter"

async func main() -> int {
    let routes = taxonomy.publicTaxonomyRoutes(Database { token: 23 })
    await serve(ServerConfig { host: "127.0.0.1", port: 0, maxRequestBodyBytes: 4096 }, routes)
    return 1
}
"#,
        );
        let test_stdlib = VjBlogTestStdlib::new();
        let modules = vjblog_workspace_host_modules();
        let mut interpreter_host = TaxonomyHandlerHost::default();
        let mut native_host = TaxonomyHandlerHost::default();
        let (interpreted, native) = run_interpreter_and_native_workspace_entry_with_hosts(
            &source.entry(),
            &test_stdlib.0,
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
        for host in [&interpreter_host, &native_host] {
            assert_eq!(host.route_methods.len(), 4);
            assert_eq!(
                host.route_patterns.first().map(String::as_str),
                Some("/api/categories")
            );
            assert!(host.callback_sent);
            assert!(host.callback_released);
            assert!(host.server_completion_sent);
            assert_eq!(host.database_tokens, [23, 23]);
            let response = host
                .callback_response
                .as_ref()
                .expect("HTTP callback completed");
            let RuntimeValue::Struct { fields, .. } = response else {
                panic!("taxonomy HTTP callback returns a Response struct");
            };
            assert!(
                fields.iter().any(|(name, value)| {
                    name == "status" && value == &RuntimeValue::Integer(200)
                })
            );
            assert!(fields.iter().any(|(name, value)| {
                name == "body"
                    && matches!(value, RuntimeValue::String(body) if body.contains("\"items\":[]"))
            }));
        }
        assert_eq!(interpreter_host.queries, native_host.queries);
        assert_eq!(
            interpreter_host.database_tokens,
            native_host.database_tokens
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_serves_vjblog_posts_route_through_http_callback() {
        crate::isolate_test!(
            native_backend_serves_vjblog_posts_route_through_http_callback,
            __isolated_body_native_backend_serves_vjblog_posts_route_through_http_callback
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_serves_vjblog_posts_route_through_http_callback() {
        let source = VjBlogWorkspaceEntry::new("");
        let root_dir = source.0.join("vjblog").to_string_lossy().into_owned();
        let fixture = r#"
import { Database } from "std.db"
import publicRoutes from "vjblog/src/api/publicApplicationRoutes"
import web from "vjblog/src/api/webIngress"
import policies from "vjblog/src/api/httpPolicies"
import { ServerConfig } from "std.http"
import { serveWithMiddleware } from "std.httpRouter"

async func main() -> int {
    let routes = publicRoutes.publicApplicationRoutes(Database { token: 23 }, "__VJBLOG_TEST_ROOT__", "development", true)
    let policy = policies.apiPolicies("development", "", "", 1000)
    let ingress = web.webIngress("__VJBLOG_TEST_ROOT__", "__VJBLOG_TEST_ROOT__", "", "", "", policy)
    await serveWithMiddleware(
        ServerConfig { host: "127.0.0.1", port: 0, maxRequestBodyBytes: 4096 },
        routes,
        [ingress],
    )
    return routes.length
}
"#;
        fs::write(
            source.entry(),
            fixture.replace("__VJBLOG_TEST_ROOT__", &root_dir),
        )
        .unwrap();
        let modules = {
            let mut modules = vjblog_workspace_host_modules();
            modules.push(taxonomy_handler_test_host_module());
            modules
        };
        let mut interpreter_host = TaxonomyHandlerHost::default();
        let mut native_host = TaxonomyHandlerHost::default();
        interpreter_host.request_path = "/api/posts".to_owned();
        native_host.request_path = "/api/posts".to_owned();
        interpreter_host.callback_limit =
            crate::native_baseline::NATIVE_BASELINE_PROMOTION_THRESHOLD as usize + 2;
        native_host.callback_limit = interpreter_host.callback_limit;
        interpreter_host.suspend_database_queries = true;
        native_host.suspend_database_queries = true;
        let (
            interpreted,
            native,
            native_task_entries,
            native_task_steps,
            native_task_entries_have_live_owner,
            native_task_suspensions,
            owner_retired_after_session,
            owner_rejects_dispatch_after_retirement,
        ) = run_interpreter_and_native_workspace_entry_with_hosts_and_native_task_count(
            &source.entry(),
            &Path::new(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std"),
            modules,
            &mut interpreter_host,
            &mut native_host,
        );

        let RuntimeValue::Integer(route_count) = interpreted else {
            panic!("public route table count is an integer");
        };
        assert!(route_count > 4);
        assert_eq!(native, RuntimeValue::Integer(route_count));
        assert!(
            native_task_entries > 0,
            "catalog published native Task entries"
        );
        #[cfg(feature = "execution-diagnostics")]
        assert!(
            native_task_steps > 0,
            "at least one callback Task ran natively"
        );
        assert!(
            native_task_entries_have_live_owner,
            "every published Task entry is backed by its live JIT owner"
        );
        #[cfg(feature = "execution-diagnostics")]
        assert!(
            native_task_suspensions > 0,
            "a database Task suspends the native callback until a host completion event"
        );
        assert!(
            owner_retired_after_session,
            "session retirement closes the owner after callback completion"
        );
        assert!(
            owner_rejects_dispatch_after_retirement,
            "a retired owner cannot publish an entry after session close"
        );
        for host in [&interpreter_host, &native_host] {
            assert_eq!(
                host.database_query_completions,
                host.database_tokens.len(),
                "every database Task is resumed by its own host completion event"
            );
            assert!(host.route_patterns.contains(&"/api/posts".to_owned()));
            assert!(host.callback_sent);
            assert!(host.callback_released);
            assert!(host.server_completion_sent);
            assert_eq!(host.database_tokens.len(), host.callback_limit * 2);
            assert!(host.database_tokens.iter().all(|token| *token == 23));
            let response = host
                .callback_response
                .as_ref()
                .expect("public route callback completed");
            let RuntimeValue::Struct { fields, .. } = response else {
                panic!("public route callback returns a Response struct");
            };
            assert!(
                fields.iter().any(|(name, value)| {
                    name == "status" && value == &RuntimeValue::Integer(200)
                })
            );
            assert!(fields.iter().any(|(name, value)| {
                name == "body"
                    && matches!(value, RuntimeValue::String(body) if body.contains("\"items\":[]") && body.contains("\"page_size\":\"10\""))
            }));
            let headers = fields
                .iter()
                .find(|(name, _)| name == "headers")
                .and_then(|(_, value)| match value {
                    RuntimeValue::Array(headers) => Some(headers.as_slice()),
                    _ => None,
                })
                .expect("Response headers are an array");
            let nosniff_count = headers
                .iter()
                .filter(|header| {
                    let RuntimeValue::Struct { fields, .. } = header else {
                        return false;
                    };
                    fields.iter().any(|(name, value)| {
                        name == "name"
                            && value == &RuntimeValue::String(Arc::from("x-content-type-options"))
                    }) && fields.iter().any(|(name, value)| {
                        name == "value" && value == &RuntimeValue::String(Arc::from("nosniff"))
                    })
                })
                .count();
            assert_eq!(nosniff_count, 1, "API response has one nosniff header");
        }
        assert_eq!(interpreter_host.queries, native_host.queries);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_reclaims_transient_arrays_in_a_long_lived_session() {
        crate::isolate_test!(
            native_backend_reclaims_transient_arrays_in_a_long_lived_session,
            __isolated_body_native_backend_reclaims_transient_arrays_in_a_long_lived_session
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_backend_reclaims_transient_arrays_in_a_long_lived_session() {
        let package = TempPackage::new(
            "func main() -> int { mut iteration = 0; mut last = 0; while (iteration < 66000) { let values = [iteration]; last = values[0]; iteration = iteration + 1; } return last; }",
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);

        assert_eq!(interpreted, RuntimeValue::Integer(65_999));
        assert_eq!(native, interpreted);
    }

    #[test]
    fn rejects_missing_host_abi_before_entry_execution() {
        crate::isolate_test!(
            rejects_missing_host_abi_before_entry_execution,
            __isolated_body_rejects_missing_host_abi_before_entry_execution
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_missing_host_abi_before_entry_execution() {
        let package = TempPackage::new(
            "import { doubleValue } from \"std.math\"; func main() -> int { return doubleValue(21); }",
        );
        fs::write(
            package.stdlib().join("math.vj"),
            "import { double } from \"intrinsic.math\"; export func doubleValue(value: int) -> int { return double(value); }",
        )
        .unwrap();
        let mut host = NoHostFunctions;
        let result = run_entry(
            package.entry(),
            package.stdlib(),
            [math_host_module()],
            &PreludeSymbols::default(),
            &mut host,
        );
        assert!(matches!(
            result,
            Err(RunFailure::Runtime(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::HostLinkFailure(_),
                ..
            }))
        ));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_invalid_local_slot_before_lowering() {
        crate::isolate_test!(
            native_preflight_rejects_invalid_local_slot_before_lowering,
            __isolated_body_native_preflight_rejects_invalid_local_slot_before_lowering
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_invalid_local_slot_before_lowering() {
        let package = TempPackage::new("func main() -> int { let value = 7; return value; }");
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let module = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .find(|module| module.module == entry.module)
            .expect("entry module exists");
        let function = module
            .functions
            .iter_mut()
            .find(|function| function.declaration == Some(entry))
            .expect("entry function exists");
        let invalid_slot = crate::cfg_ir::LocalSlotId(function.local_count);
        let store = function
            .blocks
            .iter_mut()
            .flat_map(|block| &mut block.instructions)
            .find_map(|instruction| match &mut instruction.kind {
                crate::cfg_ir::CfgInstructionKind::StoreLocal { slot, .. } => Some(slot),
                _ => None,
            })
            .expect("entry stores its local value");
        *store = invalid_slot;

        let result =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, false);
        assert!(matches!(
            result,
            Err(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::NativeBackendCompile(message),
                ..
            }) if message.contains("invalid local slot")
        ));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_missing_parameter_slot_before_lowering() {
        crate::isolate_test!(
            native_preflight_rejects_missing_parameter_slot_before_lowering,
            __isolated_body_native_preflight_rejects_missing_parameter_slot_before_lowering
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_missing_parameter_slot_before_lowering() {
        let package = TempPackage::new(
            "func helper(value: int) -> int { return value; } func main() -> int { return helper(7); }",
        );
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let entry = symbols.declaration("main").expect("checked entry exists");
        let helper = symbols
            .declaration("helper")
            .expect("checked helper exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let helper_function = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .find(|module| module.module == helper.module)
            .and_then(|module| {
                module
                    .functions
                    .iter_mut()
                    .find(|function| function.declaration == Some(helper))
            })
            .expect("reachable helper exists");
        assert_eq!(helper_function.parameters.len(), 1);
        assert!(helper_function.local_count > 0);
        helper_function.locals.clear();

        let result =
            crate::execution_backend::execute_entry(&cfg, entry, &mut NoHostFunctions, false);
        assert!(matches!(
            result,
            Err(crate::execution::RuntimeError {
                kind: RuntimeErrorKind::NativeBackendCompile(message),
                ..
            }) if message.contains("invalid local slot")
        ));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_invalid_reachable_closure_identity_before_execution() {
        crate::isolate_test!(
            native_preflight_rejects_invalid_reachable_closure_identity_before_execution,
            __isolated_body_native_preflight_rejects_invalid_reachable_closure_identity_before_execution
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_invalid_reachable_closure_identity_before_execution()
     {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected audit host effect".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(1))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; func main() -> int { record(1); let callback: func(int) -> int = (value: int) => value + 1; return 2; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .expect("audit standard module writes");
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .expect("checked entry exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let entry_function = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .find(|module| module.module == entry.module)
            .and_then(|module| {
                module
                    .functions
                    .iter_mut()
                    .find(|function| function.declaration == Some(entry))
            })
            .expect("entry function exists");
        let closure_code = entry_function
            .blocks
            .iter_mut()
            .flat_map(|block| &mut block.instructions)
            .find_map(|instruction| match &mut instruction.kind {
                crate::cfg_ir::CfgInstructionKind::MakeClosure { code, .. } => Some(code),
                _ => None,
            })
            .expect("entry creates its callback closure");
        closure_code.span.start = usize::MAX;

        let mut host = AuditHost::default();
        let result = crate::execution_backend::execute_entry(&cfg, entry, &mut host, false);
        assert!(
            matches!(
                result,
                Err(crate::execution::RuntimeError {
                    kind: RuntimeErrorKind::NativeBackendCompile(ref message),
                    ..
                }) if message.contains("closure identity exceeds function-ID range")
            ),
            "unexpected execution result: {result:?}"
        );
        assert_eq!(host.calls, 0, "callable preflight precedes host effects");
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_invalid_template_span_before_execution() {
        crate::isolate_test!(
            native_preflight_rejects_invalid_template_span_before_execution,
            __isolated_body_native_preflight_rejects_invalid_template_span_before_execution
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_invalid_template_span_before_execution() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected audit host effect".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(1))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; func helper() -> string { return \"value\"; } func main() -> int { record(1); let value: string = helper(); return 1; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .expect("audit standard module writes");
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let entry = symbols.declaration("main").expect("checked entry exists");
        let helper = symbols
            .declaration("helper")
            .expect("checked helper exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let helper_function = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .find(|module| module.module == helper.module)
            .and_then(|module| {
                module
                    .functions
                    .iter_mut()
                    .find(|function| function.declaration == Some(helper))
            })
            .expect("reachable helper exists");
        let template_span = helper_function
            .blocks
            .iter_mut()
            .flat_map(|block| &mut block.instructions)
            .find_map(|instruction| match &instruction.kind {
                crate::cfg_ir::CfgInstructionKind::Literal(crate::cfg_ir::CfgLiteral::String(
                    _,
                )) => Some(instruction.source),
                _ => None,
            })
            .expect("helper has a string literal");
        let literal = helper_function
            .blocks
            .iter_mut()
            .flat_map(|block| &mut block.instructions)
            .find(|instruction| {
                matches!(
                    instruction.kind,
                    crate::cfg_ir::CfgInstructionKind::Literal(crate::cfg_ir::CfgLiteral::String(
                        _
                    ))
                )
            })
            .expect("helper has a string literal");
        literal.kind = crate::cfg_ir::CfgInstructionKind::Template(vec![
            crate::cfg_ir::CfgTemplatePart::Text(crate::syntax::Span { start: usize::MAX, end: template_span.end }),
        ]);

        let mut host = AuditHost::default();
        let result = crate::execution_backend::execute_entry(&cfg, entry, &mut host, false);
        assert!(
            matches!(
                result,
                Err(crate::execution::RuntimeError {
                    kind: RuntimeErrorKind::NativeBackendCompile(ref message),
                    ..
                }) if message.contains("native template has an unsupported checked part")
            ),
            "unexpected execution result: {result:?}"
        );
        assert_eq!(host.calls, 0, "preflight runs before application effects");
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_unsupported_array_iteration_before_execution() {
        crate::isolate_test!(
            native_preflight_rejects_unsupported_array_iteration_before_execution,
            __isolated_body_native_preflight_rejects_unsupported_array_iteration_before_execution
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_unsupported_array_iteration_before_execution() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected audit host effect".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(1))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; func main() -> int { record(1); for item in [1] { let observed = item; } return 1; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .expect("audit standard module writes");
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let entry = symbols.declaration("main").expect("checked entry exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let scalar_type = cfg
            .types()
            .builtin(BuiltinType::Int)
            .expect("integer type exists");
        let iterable = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .flat_map(|module| &mut module.functions)
            .flat_map(|function| &mut function.blocks)
            .find_map(|block| match &mut block.terminator {
                crate::cfg_ir::CfgTerminator::ForEachArray { iterable, .. } => Some(iterable),
                _ => None,
            })
            .expect("entry loop exists");
        iterable.ty = scalar_type;

        let mut host = AuditHost::default();
        let result = crate::execution_backend::execute_entry(&cfg, entry, &mut host, false);
        assert!(
            matches!(
                result,
                Err(crate::execution::RuntimeError {
                    kind: RuntimeErrorKind::NativeBackendCompile(ref message),
                    ..
                }) if message.contains("native array iteration requires an array")
            ),
            "unexpected execution result: {result:?}"
        );
        assert_eq!(host.calls, 0, "preflight runs before application effects");
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_preflight_rejects_invalid_branch_before_execution() {
        crate::isolate_test!(
            native_preflight_rejects_invalid_branch_before_execution,
            __isolated_body_native_preflight_rejects_invalid_branch_before_execution
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_preflight_rejects_invalid_branch_before_execution() {
        fn audit_module_spec() -> HostModuleSpec {
            HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.audit".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "writeEvent".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: vec![ExternalType::Builtin(BuiltinType::Int)],
                        result: ExternalType::Builtin(BuiltinType::Int),
                    },
                }],
            }
        }

        #[derive(Default)]
        struct AuditHost {
            calls: usize,
        }

        impl HostFunctions for AuditHost {
            fn link(
                &mut self,
                modules: &[crate::module_graph::HostModule],
                _types: &crate::types::TypeStore,
            ) -> Result<(), String> {
                if modules.len() == 1 && modules[0].spec == audit_module_spec() {
                    Ok(())
                } else {
                    Err("unexpected audit host ABI".to_owned())
                }
            }

            fn call(
                &mut self,
                function: ResolvedValue,
                arguments: &[RuntimeValue],
                _tasks: &mut HostCallContext<'_>,
            ) -> Result<RuntimeValue, String> {
                if !matches!(
                    function,
                    ResolvedValue::Module(ModuleBinding::HostFunction(id))
                        if id.module().index() == 0 && id.ordinal() == 0
                ) || !matches!(arguments, [RuntimeValue::Integer(1)])
                {
                    return Err("unexpected audit host effect".to_owned());
                }
                self.calls += 1;
                Ok(RuntimeValue::Integer(1))
            }
        }

        let package = TempPackage::new(
            "import { record } from \"std.audit\"; func main() -> int { record(1); if true { return 1; } return 0; }",
        );
        fs::write(
            package.stdlib().join("audit.vj"),
            "import { writeEvent } from \"intrinsic.audit\"; export func record(value: int) -> int { return writeEvent(value); }",
        )
        .expect("audit standard module writes");
        let resolver =
            PackageResolver::load(package.entry(), package.stdlib(), [audit_module_spec()])
                .expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver)
            .expect("package graph loads");
        let checked =
            CheckedProgram::check(&session, &PreludeSymbols::default()).expect("package checks");
        let entry_module = session.graph().entry();
        let symbols = &checked.module_analysis().module_symbols[entry_module.index()];
        let entry = symbols.declaration("main").expect("checked entry exists");
        let mut cfg = checked.lower_typed_cfg().expect("checked CFG lowers");
        let integer_type = cfg
            .types()
            .builtin(BuiltinType::Int)
            .expect("integer type exists");
        let condition = std::sync::Arc::make_mut(&mut cfg.modules)
            .iter_mut()
            .flat_map(|module| &mut module.functions)
            .flat_map(|function| &mut function.blocks)
            .find_map(|block| match &mut block.terminator {
                crate::cfg_ir::CfgTerminator::Branch { condition, .. } => Some(condition),
                _ => None,
            })
            .expect("entry branch exists");
        condition.ty = integer_type;

        let mut host = AuditHost::default();
        let result = crate::execution_backend::execute_entry(&cfg, entry, &mut host, false);
        assert!(
            matches!(
                result,
                Err(crate::execution::RuntimeError {
                    kind: RuntimeErrorKind::NativeBackendCompile(ref message),
                    ..
                }) if message.contains("native branch condition must have Bool type")
            ),
            "unexpected execution result: {result:?}"
        );
        assert_eq!(host.calls, 0, "preflight runs before application effects");
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_template_any_survives_runtime_collection() {
        crate::isolate_test!(native_template_any_survives_runtime_collection, __isolated_body_native_template_any_survives_runtime_collection);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_template_any_survives_runtime_collection() {
        let package = TempPackage::new(r#"
func main() -> int {
    let value: any = "kept"
    mut index = 0
    let mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let churn: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = churn
        index = index + 1
    }
    if `${value}` != "kept" { return 1 }
    return latest(1)
}
"#);
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), []).expect("package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver).expect("package loads");
        let checked = CheckedProgram::check(&session, &PreludeSymbols::default()).expect("program checks");
        let main = checked.module_analysis().module_symbols[session.graph().entry().index()]
            .declaration("main").expect("main exists");
        let cfg = checked.lower_typed_cfg().expect("program lowers");
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut host = NoHostFunctions;
        let mut native = crate::execution_backend::ExecutionBackend::create_session(&mut backend, &cfg, &mut host)
            .expect("native session starts");
        let result = crate::execution_backend::ExecutionSession::run_application(&mut native, main, false)
            .expect("native executes Any after collection");
        let (collections, reclaimed) = native.runtime_heap_gc_stats();
        assert!(collections > 0 && reclaimed > 0, "collections={collections}, reclaimed={reclaimed}");
        assert_eq!(result, RuntimeValue::Integer(2200));

        let package = TempPackage::new(r#"
async func main() -> int {
    let value: any = "kept"
    let ready = await fetch()
    mut index = 0
    let mut latest: func(int) -> int = (amount: int) => amount
    while index < 2200 {
        mut captured = index
        let churn: func(int) -> int = (amount: int) => {
            captured = captured + amount
            return captured
        }
        latest = churn
        index = index + 1
    }
    if `${value}` != "kept" { return 1 }
    return latest(1) + ready
}
"#);
        let resolver = PackageResolver::load(package.entry(), package.stdlib(), []).expect("async package resolves");
        let session = CompilationSession::load(package.entry(), &VjSourceParser, &resolver).expect("async package loads");
        let checked = CheckedProgram::check(&session, &async_entry_prelude()).expect("async program checks");
        let main = checked.module_analysis().module_symbols[session.graph().entry().index()]
            .declaration("main").expect("async main exists");
        let cfg = checked.lower_typed_cfg().expect("async program lowers");
        let mut backend = crate::native_baseline::NativeBaselineBackend;
        let mut host = DelayedAsyncEntryHost {
            inner: AsyncEntryHost {
                pending: None,
                outcome: Some(Ok(HostValue::Integer(3))),
                provides_events: true,
                return_invalid_value: false,
                observed_scope: None,
                cancel_on_wait: false,
            },
            wait_calls: 0,
        };
        let mut native = crate::execution_backend::ExecutionBackend::create_session(&mut backend, &cfg, &mut host)
            .expect("async native session starts");
        let result = crate::execution_backend::ExecutionSession::run_application(&mut native, main, true)
            .expect("native executes Any after await and collection");
        let (collections, reclaimed) = native.runtime_heap_gc_stats();
        assert!(collections > 0 && reclaimed > 0, "async collections={collections}, reclaimed={reclaimed}");
        assert_eq!(result, RuntimeValue::Integer(2203));
        drop(native);
        assert_eq!(host.wait_calls, 1);
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_optional_null_comparison_respects_operand_order() {
        crate::isolate_test!(
            native_optional_null_comparison_respects_operand_order,
            __isolated_body_native_optional_null_comparison_respects_operand_order
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_native_optional_null_comparison_respects_operand_order() {
        let package = TempPackage::new(
            r#"
struct Request { label: string? }
func main() -> int {
    let absent = Request { label: null }
    let present = Request { label: "value" }
    if (null == absent.label
        && absent.label == null
        && null != present.label
        && present.label != null
        && !(null == present.label)
        && !(present.label == null)
        && !(null != absent.label)
        && !(absent.label != null)) {
        return 1
    }
    return 0
}
"#,
        );
        let (interpreted, native) = run_interpreter_and_native_entry(&package);
        assert_eq!(interpreted, RuntimeValue::Integer(1));
        assert_eq!(native, interpreted);
    }
}
