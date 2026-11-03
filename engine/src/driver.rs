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
    )
}

fn run_entry_with_policy(
    entry_source: impl AsRef<Path>,
    stdlib_root: impl AsRef<Path>,
    host_modules: impl IntoIterator<Item = HostModuleSpec>,
    prelude: &PreludeSymbols,
    host: &mut dyn HostFunctions,
    executable_entry: bool,
    cache_directory: Option<&Path>,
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
    if let Some(cache_directory) = cache_directory
        && let Some(result) = try_run_cached_entry(
            entry_source.as_ref(),
            &resolver,
            prelude,
            executable_entry,
            host,
            cache_directory,
        )
    {
        return result;
    }
    let session = CompilationSession::load(entry_source.as_ref(), &VjSourceParser, &resolver)
        .map_err(RunFailure::Frontend)?;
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
    let entry_module = session.graph().entry();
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
    let cfg = checked.lower_typed_cfg().map_err(RunFailure::Lowering)?;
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
            &cfg,
            entry,
        );
    }
    trace_execution_path("source compilation");
    startup_trace.record("runtime.execute.enter", "");
    execute_cfg_entry(&cfg, entry, host, executable_entry)
}

fn execute_cfg_entry(
    cfg: &crate::cfg_ir::TypedCfgProgram<'_>,
    entry: crate::semantic::DeclarationId,
    host: &mut dyn HostFunctions,
    complete_async_entry: bool,
) -> Result<RuntimeValue, RunFailure> {
    let result = crate::execution_backend::execute_entry(cfg, entry, host, complete_async_entry)
        .map_err(RunFailure::Runtime)?;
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
    cfg: &crate::cfg_ir::TypedCfgProgram<'_>,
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
) -> Option<Result<RuntimeValue, RunFailure>> {
    let cache_path = artifact_path(cache_directory, entry_source)?;
    let bytes = fs::read(cache_path).ok()?;
    let artifact =
        PortableCfgArtifact::decode_validated(&bytes, entry_source, resolver, prelude).ok()?;
    let parts = artifact.restore().ok()?;
    let entry = parts.entry_declaration();
    let program = parts.program();
    crate::cfg_liveness::analyze_cfg_async_liveness(&program).ok()?;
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
        let path = artifact_cache_override(
            Some(OsStr::new("0")),
            Some(OsStr::new("run-cache")),
            Some(OsStr::new("legacy-cache")),
        );

        assert_eq!(path, Some(None));
    }

    #[test]
    fn run_cache_directory_precedes_legacy_cache_directory() {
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
        | RuntimeValue::Boolean(_)
        | RuntimeValue::Integer(_)
        | RuntimeValue::Float(_)
        | RuntimeValue::String(_)
        | RuntimeValue::Bytes(_)
        | RuntimeValue::EnumConstructor { .. }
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
    use std::path::PathBuf;
    use std::sync::Arc;
    use std::sync::atomic::{AtomicU64, Ordering};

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

    #[test]
    fn startup_trace_budget_is_hard_and_auditable() {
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
        let package = TempPackage::new(
            "func main() -> int { return 6 * 7; } func unused() { missingName(); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::Semantic(_))));
    }

    #[test]
    fn executes_a_fully_checked_entry_through_the_product_pipeline() {
        let package = TempPackage::new("func main() -> int { return 6 * 7; }");
        let result = run_hostless_entry(package.entry(), package.stdlib()).unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_recursion_enforces_the_interpreter_activation_limit() {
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
    fn native_baseline_resolves_a_function_value_through_a_local_slot() {
        let package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { let operation = addOne; return operation(41); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib()).unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));

        let merged_package = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func main() -> int { let operation = true ? addOne : addOne; return operation(41); }",
        );
        let merged_result =
            run_hostless_entry(merged_package.entry(), merged_package.stdlib()).unwrap();
        assert_eq!(merged_result, RuntimeValue::Integer(42));

        let multiple_targets = TempPackage::new(
            "func addOne(value: int) -> int { return value + 1; } func double(value: int) -> int { return value * 2; } func main() -> int { var operation = addOne; if true { operation = double; } return operation(21); }",
        );
        let multiple_result =
            run_hostless_entry(multiple_targets.entry(), multiple_targets.stdlib()).unwrap();
        assert_eq!(multiple_result, RuntimeValue::Integer(42));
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
        let package = TempPackage::new(
            "func main() -> int { let mut count: int = 0; let _ = count = count + 1; let _ = count = count + 1; return count; }",
        );
        let value = run_hostless_entry(package.entry(), package.stdlib()).unwrap();
        assert_eq!(value, RuntimeValue::Integer(2));
    }

    #[test]
    fn executes_exhaustive_enum_match_and_payload_bindings_through_product_driver() {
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
        let package = TempPackage::new("let initialized: int = 1;");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::MissingEntryFunction)));
    }

    #[test]
    fn library_run_entry_rejects_async_entry_without_a_completion_owner() {
        let package = TempPackage::new("async func main() -> int { return 42; }");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(result, Err(RunFailure::AsyncEntryUnsupported)));
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_backend_completes_async_entries_without_suspension() {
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

    #[test]
    fn rejects_task_handles_escaping_the_interpreter_lifetime() {
        let package = TempPackage::new(
            "async func child() -> int { return 7; } func main() -> Task<int> { return child(); }",
        );
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(
            result,
            Err(RunFailure::RuntimeValueEscapesInterpreter)
        ));
    }

    #[test]
    fn rejects_entry_arguments_until_the_cli_defines_argument_conversion() {
        let package = TempPackage::new("func main(value: int) -> int { return value; }");
        let result = run_hostless_entry(package.entry(), package.stdlib());
        assert!(matches!(
            result,
            Err(RunFailure::EntryFunctionRequiresNoArguments)
        ));
    }

    #[test]
    fn rejects_unsupported_entry_result_types() {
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
        let result = run_entry(
            package.entry(),
            package.stdlib(),
            [bool_module],
            &PreludeSymbols::default(),
            &mut BoolHost,
        )
        .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
    }

    #[test]
    fn native_backend_passes_string_literals_to_host_calls() {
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
        let result = run_entry(
            package.entry(),
            package.stdlib(),
            [text_module_spec()],
            &PreludeSymbols::default(),
            &mut TextHost,
        )
        .unwrap();
        assert_eq!(
            result,
            RuntimeValue::Integer("native-string-literal".len() as i64)
        );
    }

    #[test]
    fn rejects_missing_host_abi_before_entry_execution() {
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
}
