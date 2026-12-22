use std::fs;
use std::io::{Read, Write};
use std::net::{TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicU64, Ordering};
use std::thread;
use std::time::{Duration, Instant};

#[path = "../src/isolated_test_process.rs"]
mod isolated_test_process;

static NEXT_PACKAGE_ID: AtomicU64 = AtomicU64::new(0);

struct TemporaryPackage(PathBuf);
struct TemporaryWorkspaceSource(PathBuf, PathBuf);

struct KillOnDrop(Option<std::process::Child>);

impl Drop for KillOnDrop {
    fn drop(&mut self) {
        if let Some(mut child) = self.0.take() {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

impl TemporaryPackage {
    fn new(source: &str) -> Self {
        let root = loop {
            let id = NEXT_PACKAGE_ID.fetch_add(1, Ordering::Relaxed);
            let root =
                std::env::temp_dir().join(format!("vj-cli-process-{}-{id}", std::process::id()));
            match fs::create_dir(&root) {
                Ok(()) => break root,
                Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => continue,
                Err(error) => panic!("failed to create isolated CLI package: {error}"),
            }
        };
        let package = Self(root);
        fs::write(
            package.0.join("vj.json"),
            r#"{"manifestVersion":1,"name":"cli-process-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
        )
        .unwrap();
        fs::write(package.0.join("main.vj"), source).unwrap();
        package
    }

    fn entry(&self) -> PathBuf {
        self.0.join("main.vj")
    }
}

impl TemporaryWorkspaceSource {
    fn new(source: &str) -> Self {
        let repository_root = Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .unwrap()
            .parent()
            .unwrap();
        let tests_root = repository_root.join("vjblog/tests");
        let root = loop {
            let id = NEXT_PACKAGE_ID.fetch_add(1, Ordering::Relaxed);
            let root = tests_root.join(format!(".vj-cli-workspace-{}-{id}", std::process::id()));
            match fs::create_dir(&root) {
                Ok(()) => break root,
                Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => continue,
                Err(error) => panic!("failed to create isolated VJBlog workspace: {error}"),
            }
        };
        let workspace_source = Self(root.join("main.vj"), root);
        fs::write(&workspace_source.0, source).unwrap();
        workspace_source
    }
}

impl Drop for TemporaryWorkspaceSource {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.1).unwrap();
    }
}

impl Drop for TemporaryPackage {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

fn run_package(package: &TemporaryPackage) -> Command {
    let mut command = Command::new(env!("CARGO_BIN_EXE_vj"));
    command
        .args(["run"])
        .arg(package.entry())
        .env("VJ_CACHE_DIR", package.0.join("cache"));
    command
}

#[test]
fn split_with_empty_delimiter_returns_unicode_scalars() {
    crate::isolate_test!(
        split_with_empty_delimiter_returns_unicode_scalars,
        __isolated_body_split_with_empty_delimiter_returns_unicode_scalars
    );
}

#[allow(dead_code)]
fn __isolated_body_split_with_empty_delimiter_returns_unicode_scalars() {
    let package = TemporaryPackage::new(
        r#"
import strings from "std.string"
func main() -> int {
    let parts = strings.split("a你😀", "")
    if parts.length != 3 || parts[0] != "a" || parts[1] != "你" || parts[2] != "😀" { return 1; }
    if strings.split("", "").length != 0 { return 2; }
    return 0
}
"#,
    );
    let output = run_package(&package).output().unwrap();
    assert_eq!(
        output.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn template_literals_render_and_reject_invalid_input() {
    crate::isolate_test!(
        template_literals_render_and_reject_invalid_input,
        __isolated_body_template_literals_render_and_reject_invalid_input
    );
}

#[allow(dead_code)]
fn __isolated_body_template_literals_render_and_reject_invalid_input() {
    let package = TemporaryPackage::new(
        r#"
import io from "std.io"
func main() -> int {
    let name = "VJ"
    io.print(`hello ${name} ${1 + 2}`)
    io.print(`line\nnext`)
    io.print(`literal \${name} and \`tick\``)
    io.print(`outer ${`inner ${name}`}`)
    io.print(`\u4f60\u{1f600}\x21 ${name}`)
    io.print(`first
second`)
    return 0
}
"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, "hello VJ 3\nline\nnext\nliteral ${name} and `tick`\nouter inner VJ\n你😀! VJ\nfirst\nsecond\n".as_bytes());

    for source in [
        "func main() -> int { let x = `open",
        "func main() -> int { let x = `${1` }",
    ] {
        let package = TemporaryPackage::new(source);
        let result = run_package(&package).output().unwrap();
        assert!(!result.status.success());
        assert!(String::from_utf8_lossy(&result.stderr).contains("unterminated template"));
    }
    for source in [
        r"func main() -> int { let x = `\u12xz`; return 0; }",
        r"func main() -> int { let x = `\u{110000}`; return 0; }",
    ] {
        let package = TemporaryPackage::new(source);
        let result = run_package(&package).output().unwrap();
        assert!(!result.status.success());
        assert!(String::from_utf8_lossy(&result.stderr).contains("invalid template escape"));
    }
}

#[test]
fn http_worker_setting_keeps_non_http_entry_single() {
    crate::isolate_test!(
        http_worker_setting_keeps_non_http_entry_single,
        __isolated_body_http_worker_setting_keeps_non_http_entry_single
    );
}

#[allow(dead_code)]
fn __isolated_body_http_worker_setting_keeps_non_http_entry_single() {
    let package = TemporaryPackage::new(
        r#"
import clock from "std.clock"
import io from "std.io"
async func main() -> int {
    await clock.sleep(1)
    io.print("completed once")
    return 7
}
"#,
    );
    let result = run_package(&package)
        .env("VJ_HTTP_EXECUTION_WORKERS", "2")
        .output()
        .unwrap();
    assert_eq!(result.status.code(), Some(7), "{:?}", result.stderr);
    assert_eq!(result.stdout, b"completed once\n");
}

#[test]
fn process_host_exposes_cpp_checked_component_gc_contract() {
    crate::isolate_test!(
        process_host_exposes_cpp_checked_component_gc_contract,
        __isolated_body_process_host_exposes_cpp_checked_component_gc_contract
    );
}

#[allow(dead_code)]
fn __isolated_body_process_host_exposes_cpp_checked_component_gc_contract() {
    let package = TemporaryPackage::new(
        r#"
import { metric, exportReport } from "std.gc"

func main() -> int {
    for id in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21] {
        if metric(id) != 0 { return 1; }
    }
    if metric(0) != -1 || metric(22) != -1 { return 2; }
    if exportReport() != "{\"schema\":\"vj.gc.diagnostic.v1\",\"heapBytes\":0,\"peakHeapBytes\":0,\"liveObjects\":0,\"totalAllocatedBytes\":0,\"totalFreedBytes\":0,\"objectsAllocated\":0,\"objectsFreed\":0,\"gcCycles\":0,\"totalGcTimeUs\":0,\"lastGcTimeUs\":0,\"incrementalSteps\":0,\"incrementalCycles\":0,\"totalIncrementalTimeUs\":0,\"isCollecting\":false,\"allocationRateBytesPerSec\":0,\"rootCount\":0,\"rootStackCount\":0,\"rootGlobalCount\":0,\"rootTempCount\":0,\"rootReturnedCount\":0,\"finalizersInvoked\":0}" { return 3; }
    return 0
}
"#,
    );
    let package_root = package.0.clone();
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    drop(package);
    assert!(
        !package_root.exists(),
        "the module-owned package and cache must be removed"
    );
}

#[cfg(any())]
struct RejectingHostLink {
    link_called: bool,
    call_count: usize,
}

#[cfg(any())]
impl vj_engine::execution::HostFunctions for RejectingHostLink {
    fn link(
        &mut self,
        _modules: &[vj_engine::module_graph::HostModule],
        _types: &vj_engine::types::TypeStore,
    ) -> Result<(), String> {
        self.link_called = true;
        Err("test host rejected the declared ABI".to_owned())
    }

    fn call(
        &mut self,
        _function: vj_engine::semantic::ResolvedValue,
        _arguments: &[vj_engine::execution::RuntimeValue],
        _tasks: &mut vj_engine::execution::HostCallContext<'_>,
    ) -> Result<vj_engine::execution::RuntimeValue, String> {
        self.call_count += 1;
        Ok(vj_engine::execution::RuntimeValue::Null)
    }
}

#[cfg(any())]
#[test]
fn cpp_backends_validate_host_links_before_backend_execution() {
    crate::isolate_test!(
        cpp_backends_validate_host_links_before_backend_execution,
        __isolated_body_cpp_backends_validate_host_links_before_backend_execution
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_backends_validate_host_links_before_backend_execution() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; func main() -> int { io.print(\"must-not-run\"); return 42; }",
    );
    let mut host = RejectingHostLink {
        link_called: false,
        call_count: 0,
    };
    let result = vj_engine::driver::run_executable_entry(
        package.entry(),
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../engine/vj/rust/std"),
        vj_engine::host::modules(),
        &vj_engine::semantic::PreludeSymbols::default(),
        &mut host,
    );

    assert!(matches!(
        result,
        Err(vj_engine::driver::RunFailure::Runtime(
            vj_engine::execution::RuntimeError {
                kind: vj_engine::execution::RuntimeErrorKind::HostLinkFailure(message),
                ..
            }
        )) if message == "test host rejected the declared ABI"
    ));
    assert!(host.link_called);
    assert_eq!(host.call_count, 0);
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_runs_checked_scalar_cfg_through_ordinary_cli() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_runs_checked_scalar_cfg_through_ordinary_cli,
        __isolated_body_cpp_typed_slot_interpreter_runs_checked_scalar_cfg_through_ordinary_cli
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_runs_checked_scalar_cfg_through_ordinary_cli() {
    let package = TemporaryPackage::new(
        "func main() -> int { let start = 40; if start < 41 { return start + 2; } return 1; }",
    );
    let build_info = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("build-info")
        .output()
        .unwrap();
    assert!(build_info.status.success());
    assert!(
        String::from_utf8_lossy(&build_info.stdout)
            .contains("\"executionSolution\":\"cpp-typed-slot-interpreter\"")
    );

    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_runs_direct_calls_with_live_caller_values() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_runs_direct_calls_with_live_caller_values,
        __isolated_body_cpp_typed_slot_interpreter_runs_direct_calls_with_live_caller_values
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_runs_direct_calls_with_live_caller_values() {
    let package = TemporaryPackage::new(
        "func add(left: int, right: int) -> int { return left + right; }\
         func double(value: int) -> int { return value * 2; }\
         func choose(flag: bool, yes: int, no: int) -> int {\
             if flag { return yes; } return no;\
         }\
         func main() -> int { let live = 40; return add(live, choose(true, double(1), 0)); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_calls_checked_host_functions() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_calls_checked_host_functions,
        __isolated_body_cpp_typed_slot_interpreter_calls_checked_host_functions
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_calls_checked_host_functions() {
    let package = TemporaryPackage::new(
        "import clock from \"std.clock\";\
         func main() -> int { if clock.now() < 0 { return 0; } return 42; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_roots_dynamic_string_host_results_between_calls() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_roots_dynamic_string_host_results_between_calls,
        __isolated_body_cpp_typed_slot_interpreter_roots_dynamic_string_host_results_between_calls
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_roots_dynamic_string_host_results_between_calls() {
    let package = TemporaryPackage::new(
        "import strings from \"std.string\";\
         func normalize(value: string) -> string { return strings.toUpper(value); }\
         func main() -> int { let upper = normalize(\"vj runtime\"); if strings.startsWith(upper, \"VJ\") { return 42; } return 0; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_passes_managed_json_values_between_host_calls() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_passes_managed_json_values_between_host_calls,
        __isolated_body_cpp_typed_slot_interpreter_passes_managed_json_values_between_host_calls
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_passes_managed_json_values_between_host_calls() {
    let package = TemporaryPackage::new(
        r#"import { parse, stringify } from "std.json";
           import strings from "std.string";
           func main() -> int {
               let objectText = stringify(parse("{\"items\":[1,2,3]}"));
               let numberText = stringify(parse("42"));
               let nullText = stringify(parse("null"));
               if strings.startsWith(objectText, "{") &&
                  strings.startsWith(numberText, "4") &&
                  strings.startsWith(nullText, "n") { return 42; }
               return 0;
           }"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_runs_module_initializers_and_global_loads() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_runs_module_initializers_and_global_loads,
        __isolated_body_cpp_typed_slot_interpreter_runs_module_initializers_and_global_loads
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_runs_module_initializers_and_global_loads() {
    let package = TemporaryPackage::new(
        "var seed: int = 40; var computed: int = calculate();\
         func calculate() -> int { return seed + 2; }\
         func main() -> int { return computed; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_initializes_imported_modules_before_importers() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_initializes_imported_modules_before_importers,
        __isolated_body_cpp_typed_slot_interpreter_initializes_imported_modules_before_importers
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_initializes_imported_modules_before_importers() {
    let package = TemporaryPackage::new(
        "import { seed } from \"./seed.vj\";\
         var derived: int = seed + 2;\
         func main() -> int { return derived; }",
    );
    fs::write(package.0.join("seed.vj"), "export let seed: int = 40;").unwrap();

    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_roots_string_globals_across_initializer_host_calls() {
    crate::isolate_test!(cpp_typed_slot_interpreter_roots_string_globals_across_initializer_host_calls, __isolated_body_cpp_typed_slot_interpreter_roots_string_globals_across_initializer_host_calls);
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_roots_string_globals_across_initializer_host_calls() {
    let package = TemporaryPackage::new(
        "import strings from \"std.string\";\
         let seed: string = \"vj runtime\";\
         let transformed: string = strings.toUpper(seed);\
         func main() -> int { if strings.startsWith(transformed, \"VJ\") { return 42; } return 0; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_runs_recursive_calls_on_owned_frames() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_runs_recursive_calls_on_owned_frames,
        __isolated_body_cpp_typed_slot_interpreter_runs_recursive_calls_on_owned_frames
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_runs_recursive_calls_on_owned_frames() {
    let package = TemporaryPackage::new(
        "func factorial(value: int) -> int {\
            if value < 2 { return 1; }\
            return value * factorial(value - 1);\
         }\
         func main() -> int { return factorial(5); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(120),
        "stdout: {}\nstderr: {}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_rejects_recursion_past_owned_frame_limit() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_rejects_recursion_past_owned_frame_limit,
        __isolated_body_cpp_typed_slot_interpreter_rejects_recursion_past_owned_frame_limit
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_rejects_recursion_past_owned_frame_limit() {
    let package = TemporaryPackage::new(
        "func descend(value: int) -> int { return descend(value + 1); }\
         func main() -> int { return descend(0); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("typed-slot program exceeded its activation depth limit")
    );
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_rejects_dynamic_calls_at_backend_boundary() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_rejects_dynamic_calls_at_backend_boundary,
        __isolated_body_cpp_typed_slot_interpreter_rejects_dynamic_calls_at_backend_boundary
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_rejects_dynamic_calls_at_backend_boundary() {
    let package = TemporaryPackage::new(
        "func identity(value: int) -> int { return value; }\
         func main() -> int { let callable = identity; return callable(42); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("statically resolved direct or host calls")
    );
}

#[cfg(any())]
#[test]
fn cpp_typed_slot_interpreter_rejects_unsupported_cfg_without_fallback() {
    crate::isolate_test!(
        cpp_typed_slot_interpreter_rejects_unsupported_cfg_without_fallback,
        __isolated_body_cpp_typed_slot_interpreter_rejects_unsupported_cfg_without_fallback
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_typed_slot_interpreter_rejects_unsupported_cfg_without_fallback() {
    let package =
        TemporaryPackage::new("func main() -> int { let values = [42]; return values[0]; }");
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("C++ scalar backend"));
}

#[cfg(any())]
#[test]
fn cpp_native_baseline_runs_checked_scalar_cfg_through_ordinary_cli() {
    crate::isolate_test!(
        cpp_native_baseline_runs_checked_scalar_cfg_through_ordinary_cli,
        __isolated_body_cpp_native_baseline_runs_checked_scalar_cfg_through_ordinary_cli
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_native_baseline_runs_checked_scalar_cfg_through_ordinary_cli() {
    let package = TemporaryPackage::new("func main() -> int { return 19 * 2 + 4; }");
    let build_info = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("build-info")
        .output()
        .unwrap();
    assert!(build_info.status.success());
    assert!(
        String::from_utf8_lossy(&build_info.stdout)
            .contains("\"executionSolution\":\"cpp-native-baseline\"")
    );

    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(42));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_native_baseline_rejects_unsupported_locals_without_fallback() {
    crate::isolate_test!(
        cpp_native_baseline_rejects_unsupported_locals_without_fallback,
        __isolated_body_cpp_native_baseline_rejects_unsupported_locals_without_fallback
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_native_baseline_rejects_unsupported_locals_without_fallback() {
    let package = TemporaryPackage::new("func main() -> int { let value = 40; return value + 2; }");
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("unsupported opcode"),
        "stderr: {}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
}

#[cfg(any())]
#[test]
fn cpp_tiered_jit_runs_ordinary_cli_with_interpreter_first_tier() {
    crate::isolate_test!(
        cpp_tiered_jit_runs_ordinary_cli_with_interpreter_first_tier,
        __isolated_body_cpp_tiered_jit_runs_ordinary_cli_with_interpreter_first_tier
    );
}

#[cfg(any())]
#[allow(dead_code)]
fn __isolated_body_cpp_tiered_jit_runs_ordinary_cli_with_interpreter_first_tier() {
    let package = TemporaryPackage::new("func main() -> int { return 40 + 2; }");
    let build_info = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("build-info")
        .output()
        .unwrap();
    assert!(build_info.status.success());
    assert!(
        String::from_utf8_lossy(&build_info.stdout)
            .contains("\"executionSolution\":\"cpp-tiered-jit\"")
    );

    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(42));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_command_checks_executes_writes_and_returns_status() {
    crate::isolate_test!(
        ordinary_run_command_checks_executes_writes_and_returns_status,
        __isolated_body_ordinary_run_command_checks_executes_writes_and_returns_status
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_command_checks_executes_writes_and_returns_status() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; func main() -> int { io.print(\"ready\"); return 7; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(7));
    assert_eq!(result.stdout, b"ready\n");
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_runs_a_fully_checked_program_through_ordinary_cli() {
    crate::isolate_test!(
        native_baseline_runs_a_fully_checked_program_through_ordinary_cli,
        __isolated_body_native_baseline_runs_a_fully_checked_program_through_ordinary_cli
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_runs_a_fully_checked_program_through_ordinary_cli() {
    let package = TemporaryPackage::new(
        "func scale(value: int) -> int { return value * 7; } func sum(value: int) -> int { if value <= 0 { return 0; } return value + sum(value - 1); } func main() -> int { var answer = sum(3) + 0x1_0; answer = scale(answer); return answer; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(154));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_calls_a_function_value_stored_in_a_local_through_ordinary_cli() {
    crate::isolate_test!(native_baseline_calls_a_function_value_stored_in_a_local_through_ordinary_cli, __isolated_body_native_baseline_calls_a_function_value_stored_in_a_local_through_ordinary_cli);
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_calls_a_function_value_stored_in_a_local_through_ordinary_cli() {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } func main() -> int { let operation = addOne; let selected = true ? operation : operation; return selected(41); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(42));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_dispatches_between_checked_local_function_targets_through_ordinary_cli() {
    crate::isolate_test!(native_baseline_dispatches_between_checked_local_function_targets_through_ordinary_cli, __isolated_body_native_baseline_dispatches_between_checked_local_function_targets_through_ordinary_cli);
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_dispatches_between_checked_local_function_targets_through_ordinary_cli()
 {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } func double(value: int) -> int { return value * 2; } func main() -> int { var operation = addOne; if true { operation = double; } return operation(21); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stderr: {}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_passes_a_checked_function_value_through_a_parameter() {
    crate::isolate_test!(
        native_baseline_passes_a_checked_function_value_through_a_parameter,
        __isolated_body_native_baseline_passes_a_checked_function_value_through_a_parameter
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_passes_a_checked_function_value_through_a_parameter() {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } func apply(operation: (int) -> int, value: int) -> int { return operation(value); } func main() -> int { return apply(addOne, 41); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stderr: {}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_dispatches_higher_order_targets_through_function_parameters() {
    crate::isolate_test!(
        native_baseline_dispatches_higher_order_targets_through_function_parameters,
        __isolated_body_native_baseline_dispatches_higher_order_targets_through_function_parameters
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_dispatches_higher_order_targets_through_function_parameters() {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } func apply(operation: (int) -> int, value: int) -> int { return operation(value); } func applyPlusOne(operation: (int) -> int, value: int) -> int { return operation(value) + 1; } func main() -> int { var runner = apply; if true { runner = applyPlusOne; } return runner(addOne, 40); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stderr: {}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_does_not_include_callable_targets_from_unreachable_callers() {
    crate::isolate_test!(
        native_baseline_does_not_include_callable_targets_from_unreachable_callers,
        __isolated_body_native_baseline_does_not_include_callable_targets_from_unreachable_callers
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_does_not_include_callable_targets_from_unreachable_callers() {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } func apply(operation: (int) -> int, value: int) -> int { return operation(value); } func unsupported(value: int) -> int { let message = \"not native\"; return value; } func unreachable() -> int { return apply(unsupported, 41); } func main() -> int { return apply(addOne, 41); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "stderr: {}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_runs_a_void_entry_through_ordinary_cli() {
    crate::isolate_test!(
        native_baseline_runs_a_void_entry_through_ordinary_cli,
        __isolated_body_native_baseline_runs_a_void_entry_through_ordinary_cli
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_runs_a_void_entry_through_ordinary_cli() {
    let package = TemporaryPackage::new("func main() { }");
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(0));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_baseline_completes_a_no_suspension_async_entry_through_ordinary_cli() {
    crate::isolate_test!(
        native_baseline_completes_a_no_suspension_async_entry_through_ordinary_cli,
        __isolated_body_native_baseline_completes_a_no_suspension_async_entry_through_ordinary_cli
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_completes_a_no_suspension_async_entry_through_ordinary_cli() {
    let package = TemporaryPackage::new(
        "func addOne(value: int) -> int { return value + 1; } async func main() -> int { return addOne(41); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(42));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_entry_directory_tracks_source_when_working_directory_differs() {
    crate::isolate_test!(
        ordinary_run_entry_directory_tracks_source_when_working_directory_differs,
        __isolated_body_ordinary_run_entry_directory_tracks_source_when_working_directory_differs
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_entry_directory_tracks_source_when_working_directory_differs() {
    let package = TemporaryPackage::new(
        "import fs from \"std.fs\"; import io from \"std.io\"; func main() -> int { let entry = fs.entryDirectory(); let cwd = fs.currentDirectory(); let source = fs.metadata(entry + \"/main.vj\"); if !source.isFile || source.isDirectory || source.length <= 0 || source.modifiedUnixSeconds == null { return 1; } if !fs.exists(entry + \"/main.vj\") || fs.exists(entry + \"/missing-entry-file\") || !fs.isDirectory(entry) || fs.isFile(entry) || fs.isFile(entry + \"/missing-entry-file\") { return 2; } let resolved = fs.absolutePath(\"main.vj\"); if fs.canonicalize(resolved) != resolved { return 3; } let created = entry + \"/created-directory\"; if !fs.createDirectory(created) || !fs.isDirectory(created) || !fs.createDirectory(created) { return 4; } io.print(entry); io.print(cwd); io.print(resolved); return 0; }",
    );
    let working_directory = TemporaryPackage::new("func main() {} ");
    let expected_entry = fs::canonicalize(&package.0).unwrap();
    let expected_working = fs::canonicalize(&working_directory.0).unwrap();
    let expected_source = expected_working.join("main.vj");

    let expected = format!(
        "{}\n{}\n{}\n",
        expected_entry.display(),
        expected_working.display(),
        expected_source.display()
    );
    for _ in 0..2 {
        let result = run_package(&package)
            .current_dir(&working_directory.0)
            .output()
            .unwrap();
        assert_eq!(
            result.status.code(),
            Some(0),
            "{}",
            String::from_utf8_lossy(&result.stderr)
        );
        assert_eq!(result.stdout, expected.as_bytes());
        assert!(result.stderr.is_empty());
    }
}

#[test]
fn ordinary_run_separates_wall_clock_monotonic_time_and_utc_dates() {
    crate::isolate_test!(
        ordinary_run_separates_wall_clock_monotonic_time_and_utc_dates,
        __isolated_body_ordinary_run_separates_wall_clock_monotonic_time_and_utc_dates
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_separates_wall_clock_monotonic_time_and_utc_dates() {
    let package = TemporaryPackage::new(
        r#"import io from "std.io";
import clock from "std.clock";
import datetime from "std.datetime";
async func main() -> int {
    if datetime.formatUtc(0, "%Y-%m-%d %H:%M:%S") != "1970-01-01 00:00:00" { return 1; }
    let parsed: int? = datetime.parseUtc("1970-01-01 00:00:00", "%Y-%m-%d %H:%M:%S");
    if parsed == null { return 2; }
    if (parsed ?? -1) != 0 { return 2; }
    if datetime.parseUtc("2026-02-30", "%Y-%m-%d") != null { return 3; }
    if clock.now() < 1500000000 || clock.unixTimeMilliseconds() < 1500000000000 { return 4; }
    let before = clock.monotonicTimeMilliseconds();
    await clock.sleep(25);
    let elapsed = clock.monotonicTimeMilliseconds() - before;
    if elapsed < 15 { return 5; }
    io.print("clock-ok");
    return 0;
}"#,
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"clock-ok\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_renders_gfm_without_raw_html_or_unsafe_url_schemes() {
    crate::isolate_test!(
        ordinary_run_renders_gfm_without_raw_html_or_unsafe_url_schemes,
        __isolated_body_ordinary_run_renders_gfm_without_raw_html_or_unsafe_url_schemes
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_renders_gfm_without_raw_html_or_unsafe_url_schemes() {
    let package = TemporaryPackage::new(
        r##"import io from "std.io";
import markdown from "std.markdown";
func main() {
    io.print(markdown.renderHtml("# Heading\n\none\ntwo\n\n~~gone~~\n\n<script>alert(1)</script>\n\n[x](javascript:alert(1))\n\n| Name | Value |\n| --- | --- |\n| VJ | 1 |\n\n- [x] done"));
}"##,
    );

    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    let rendered = String::from_utf8(result.stdout).unwrap();
    assert!(rendered.contains("<h1>Heading</h1>"), "{rendered:?}");
    assert!(rendered.contains("<p>one\ntwo</p>"), "{rendered:?}");
    assert!(rendered.contains("<del>gone</del>"), "{rendered:?}");
    assert!(rendered.contains("<table>"), "{rendered:?}");
    assert!(rendered.contains("type=\"checkbox\""), "{rendered:?}");
    assert!(!rendered.contains("<script>"), "{rendered:?}");
    assert!(rendered.contains("raw HTML omitted"), "{rendered:?}");
    assert!(!rendered.contains("href=\"javascript:"), "{rendered:?}");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_renders_vjblog_markdown_with_the_node_html_contract() {
    crate::isolate_test!(
        ordinary_run_renders_vjblog_markdown_with_the_node_html_contract,
        __isolated_body_ordinary_run_renders_vjblog_markdown_with_the_node_html_contract
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_renders_vjblog_markdown_with_the_node_html_contract() {
    let source = r###"import io from "std.io";
import blogMarkdown from "vjblog/src/services/replacementMarkdown";
func main() {
    let body = "## HÉllo World!\n\nA\nB\n\n- [ ] todo\n- [x] done\n\n[external](https://example.test/?a=1&b=2 \"title\")\n\n![alt](https://example.test/a.png \"image\")\n\n[clip](/media/uploads/clip.mp4)\n";
    io.print(blogMarkdown.renderBodyHtml(body));
}"###;
    let workspace_source = TemporaryWorkspaceSource::new(source);

    let result = Command::new(env!("CARGO_BIN_EXE_vj"))
        .args(["run"])
        .arg(&workspace_source.0)
        .env("VJ_CACHE_DIR", workspace_source.1.join("cache"))
        .output()
        .unwrap();
    let expected = "<h2 id=\"hllo-world\">HÉllo World!</h2><p>A<br>\nB</p><ul><li><input type=\"checkbox\" disabled> todo</li><li><input type=\"checkbox\" disabled checked> done</li></ul><p><a href=\"https://example.test/?a=1&amp;amp;b=2\" title=\"title\" target=\"_blank\" rel=\"noreferrer\">external</a></p><p><img src=\"https://example.test/a.png\" alt=\"alt\" title=\"image\" loading=\"lazy\" decoding=\"async\" referrerpolicy=\"no-referrer\"></p><p><video controls preload=\"metadata\" src=\"/media/uploads/clip.mp4\" title=\"clip\"></video></p>\n";
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, expected.as_bytes());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_computes_binary_hmac_sha256_through_crypto_module() {
    crate::isolate_test!(
        ordinary_run_computes_binary_hmac_sha256_through_crypto_module,
        __isolated_body_ordinary_run_computes_binary_hmac_sha256_through_crypto_module
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_computes_binary_hmac_sha256_through_crypto_module() {
    let package = TemporaryPackage::new(
        r#"import bytes from "std.bytes";
import crypto from "std.crypto";
import io from "std.io";
import strings from "std.string";

func main() -> int {
    let tag = crypto.hmacSha256(bytes.fromString("Jefe"), bytes.fromString("what do ya want for nothing?"));
    if bytes.len(tag) != 32 { return 1; }
    io.print(strings.fromInt(bytes.at(tag, 0) ?? -1));
    io.print(strings.fromInt(bytes.at(tag, 31) ?? -1));
    return 0;
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"91\n67\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_computes_empty_binary_hmac_through_crypto_module() {
    crate::isolate_test!(
        ordinary_run_computes_empty_binary_hmac_through_crypto_module,
        __isolated_body_ordinary_run_computes_empty_binary_hmac_through_crypto_module
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_computes_empty_binary_hmac_through_crypto_module() {
    let package = TemporaryPackage::new(
        r#"import bytes from "std.bytes";
import crypto from "std.crypto";
import io from "std.io";
import strings from "std.string";

func main() -> int {
    let empty = bytes.fromString("");
    let tag = crypto.hmacSha256(empty, empty);
    if bytes.len(tag) != 32 { return 1; }
    io.print(strings.fromInt(bytes.at(tag, 0) ?? -1));
    io.print(strings.fromInt(bytes.at(tag, 31) ?? -1));
    return 0;
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"182\n173\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_uses_validated_ed25519_capabilities_and_secure_crypto_primitives() {
    crate::isolate_test!(ordinary_run_uses_validated_ed25519_capabilities_and_secure_crypto_primitives, __isolated_body_ordinary_run_uses_validated_ed25519_capabilities_and_secure_crypto_primitives);
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_validated_ed25519_capabilities_and_secure_crypto_primitives() {
    let package = TemporaryPackage::new(
        r#"import crypto from "std.crypto";
import io from "std.io";
import strings from "std.string";

func main() -> int {
    let seed = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
    let publicKey = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
    let signingKey = crypto.loadSigningKey(seed, publicKey);
    let verifyingKey = crypto.loadVerificationKey(publicKey);
    let signature = crypto.signEd25519(signingKey, "");
    if signature != "5VZDAMNgrHKQhuLMgG6CioSHfx645dl02HPgZSJJAVVfuIIVkKM7rMYeOXAc-bRr0lv18FlbviRlUUFDjnoQCw" { return 1; }
    if !crypto.verifyEd25519(verifyingKey, "", signature) { return 2; }
    if crypto.verifyEd25519(verifyingKey, "wrong", signature) { return 3; }
    if crypto.verifyEd25519(verifyingKey, "", "not-a-signature") { return 3; }
    if crypto.sha256Hex("abc") != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" { return 4; }
    if crypto.base64UrlEncode("hello") != "aGVsbG8" { return 5; }
    let decoded: string? = crypto.base64UrlDecode("aGVsbG8");
    if decoded == null || (decoded ?? "") != "hello" || crypto.base64UrlDecode("aGVsbG8=") != null { return 6; }
    if strings.len(crypto.randomToken(32)) != 43 { return 7; }
    let id = crypto.uuid();
    if strings.len(id) != 36 || strings.substring(id, 14, 15) != "4" { return 8; }
    let variant = strings.substring(id, 19, 20);
    if variant != "8" && variant != "9" && variant != "a" && variant != "b" { return 9; }
    io.print("crypto-ok");
    return 0;
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"crypto-ok\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_verifies_bcrypt_on_the_bounded_async_host_pool() {
    crate::isolate_test!(
        ordinary_run_verifies_bcrypt_on_the_bounded_async_host_pool,
        __isolated_body_ordinary_run_verifies_bcrypt_on_the_bounded_async_host_pool
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_verifies_bcrypt_on_the_bounded_async_host_pool() {
    let hash = bcrypt::hash("secret password", 4).unwrap();
    let high_cost_hash = hash.replacen("$04$", "$17$", 1);
    let source = format!(
        r#"import crypto from "std.crypto";
import io from "std.io";
import clock from "std.clock";

async func main() -> int {{
    let correct = crypto.bcryptVerify("secret password", "{hash}");
    let unrelated = clock.sleep(1);
    await unrelated;
    if !await correct {{ return 1; }}
    if await crypto.bcryptVerify("wrong", "{hash}") {{ return 2; }}
    if await crypto.bcryptVerify("secret password", "malformed") {{ return 3; }}
    if await crypto.bcryptVerify("secret password", "{high_cost_hash}") {{ return 4; }}
    io.print("bcrypt-ok");
    return 0;
}}"#
    );
    let package = TemporaryPackage::new(&source);
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"bcrypt-ok\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_rejects_mismatched_ed25519_seed_and_public_key() {
    crate::isolate_test!(
        ordinary_run_rejects_mismatched_ed25519_seed_and_public_key,
        __isolated_body_ordinary_run_rejects_mismatched_ed25519_seed_and_public_key
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_mismatched_ed25519_seed_and_public_key() {
    let package = TemporaryPackage::new(
        r#"import crypto from "std.crypto";

func main() {
    let key = crypto.loadSigningKey(
        "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
        "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511b",
    );
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("Ed25519 private seed and public key do not match")
    );
}

#[test]
fn ordinary_run_rejects_unregistered_crypto_key_capabilities() {
    crate::isolate_test!(
        ordinary_run_rejects_unregistered_crypto_key_capabilities,
        __isolated_body_ordinary_run_rejects_unregistered_crypto_key_capabilities
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_unregistered_crypto_key_capabilities() {
    let package = TemporaryPackage::new(
        r#"import crypto from "std.crypto";
import { SigningKey } from "std.crypto";
func main() {
    let forged = SigningKey { token: 1 };
    crypto.signEd25519(forged, "message");
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    let stderr = String::from_utf8_lossy(&result.stderr);
    assert!(
        stderr.contains("Ed25519 signing capability is invalid"),
        "{stderr}"
    );
}

#[test]
fn ordinary_run_uses_explicit_utf8_byte_and_scalar_string_operations() {
    crate::isolate_test!(
        ordinary_run_uses_explicit_utf8_byte_and_scalar_string_operations,
        __isolated_body_ordinary_run_uses_explicit_utf8_byte_and_scalar_string_operations
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_explicit_utf8_byte_and_scalar_string_operations() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import string from \"std.string\"; func main() -> int { let value = \"aé🙂b\"; if string.byteLen(value) != 8 || string.scalarLen(value) != 4 || string.indexOf(value, \"🙂\") != 2 || string.substring(value, 1, 3) != \"é🙂\" { return 1; } io.print(string.substring(value, 1, 3)); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(0));
    assert_eq!(result.stdout, "é🙂\n".as_bytes());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_parses_url_query_pairs_with_node_search_params_semantics() {
    crate::isolate_test!(
        ordinary_run_parses_url_query_pairs_with_node_search_params_semantics,
        __isolated_body_ordinary_run_parses_url_query_pairs_with_node_search_params_semantics
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_parses_url_query_pairs_with_node_search_params_semantics() {
    let package = TemporaryPackage::new(
        r#"import io from "std.io"; import url from "std.url"; import strings from "std.string";
func main() {
    let parameters = url.parseQuery("?q=one+two&q=%E4%B8%AD%E6%96%87&empty=&bare&bad=%ZZ&invalid=%FF");
    let values = url.getAll(parameters, "q");
    io.print(strings.concat("count=", strings.fromInt(values.length)));
    io.print(strings.concat("first=", url.first(parameters, "q")));
    io.print(strings.concat("second=", values[1]));
    io.print(strings.concat("empty-count=", strings.fromInt(url.getAll(parameters, "empty").length)));
    io.print(strings.concat("empty=", url.first(parameters, "empty")));
    io.print(strings.concat("bare-count=", strings.fromInt(url.getAll(parameters, "bare").length)));
    io.print(strings.concat("bad=", url.first(parameters, "bad")));
    io.print(strings.concat("invalid=", url.first(parameters, "invalid")));
    io.print(strings.concat("missing-count=", strings.fromInt(url.getAll(parameters, "missing").length)));
}"#,
    );
    let result = run_package(&package).output().unwrap();
    assert!(
        result.status.success(),
        "stdout: {:?}; stderr: {:?}",
        String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(
        String::from_utf8(result.stdout).unwrap(),
        "count=2\nfirst=one two\nsecond=中文\nempty-count=1\nempty=\nbare-count=1\nbad=%ZZ\ninvalid=�\nmissing-count=0\n"
    );
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_preserves_string_search_replacement_and_split_semantics() {
    crate::isolate_test!(
        ordinary_run_preserves_string_search_replacement_and_split_semantics,
        __isolated_body_ordinary_run_preserves_string_search_replacement_and_split_semantics
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_preserves_string_search_replacement_and_split_semantics() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import string from \"std.string\"; func main() -> int { let value = string.trim(\"  Straße  \" ); if string.toUpper(value) != \"STRASSE\" || !string.contains(value, \"aße\") || !string.startsWith(value, \"Stra\") || !string.endsWith(value, \"ße\") || string.replace(value, \"ß\", \"ss\") != \"Strasse\" { return 1; } mut joined = \"\"; for part in string.split(\"a,,b\", \",\") { joined = joined + \"[\" + part + \"]\"; } if joined != \"[a][][b]\" { return 2; } io.print(joined); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(0));
    assert_eq!(result.stdout, b"[a][][b]\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_uses_owned_environment_snapshot_and_preserves_missing_values() {
    crate::isolate_test!(
        ordinary_run_uses_owned_environment_snapshot_and_preserves_missing_values,
        __isolated_body_ordinary_run_uses_owned_environment_snapshot_and_preserves_missing_values
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_owned_environment_snapshot_and_preserves_missing_values() {
    let package = TemporaryPackage::new(
        r#"import io from "std.io"
import env from "std.env"

func main() -> int {
    let name = "VJ_ENGINE_ENVIRONMENT_BOUNDARY_TEST"
    if env.get(name) != "inherited" { return 1; }
    if env.get(name + "_MISSING") != "" { return 2; }
    if (env.lookup(name + "_MISSING") ?? "not-missing") != "not-missing" { return 3; }
    env.set(name, "")
    let emptyValue = env.get(name)
    if emptyValue != "" || (env.lookup(name) ?? "not-empty") != "" { return 4; }
    if !env.remove(name) { return 5; }
    if env.remove(name) { return 6; }
    if env.get(name) != "" || (env.lookup(name) ?? "not-missing") != "not-missing" { return 7; }
    io.print("environment boundary ok")
    return 0
}"#,
    );
    let mut command = run_package(&package);
    command.env("VJ_ENGINE_ENVIRONMENT_BOUNDARY_TEST", "inherited");
    command.env("VJ_TRACE_COMPILATION", "1");
    let mut run = || command.output().unwrap();

    let cold = run();
    let warm = run();
    for result in [&cold, &warm] {
        assert_eq!(
            result.status.code(),
            Some(0),
            "stderr: {}",
            String::from_utf8_lossy(&result.stderr)
        );
        assert_eq!(result.stdout, b"environment boundary ok\n");
    }
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn ordinary_run_rejects_invalid_environment_names() {
    crate::isolate_test!(
        ordinary_run_rejects_invalid_environment_names,
        __isolated_body_ordinary_run_rejects_invalid_environment_names
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_invalid_environment_names() {
    let package = TemporaryPackage::new(
        r#"import { get } from "std.env"
func main() {
    let _ = get("INVALID=NAME")
}"#,
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("environment name"));
}

#[test]
fn ordinary_run_rejects_string_scalar_ranges_outside_the_value() {
    crate::isolate_test!(
        ordinary_run_rejects_string_scalar_ranges_outside_the_value,
        __isolated_body_ordinary_run_rejects_string_scalar_ranges_outside_the_value
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_string_scalar_ranges_outside_the_value() {
    let package = TemporaryPackage::new(
        "import string from \"std.string\"; func main() -> int { let value = string.substring(\"é\", 0, 2); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("string scalar range is out of bounds")
    );
}

#[test]
fn ordinary_run_appends_to_mutable_arrays_with_copy_on_write_value_semantics() {
    crate::isolate_test!(
        ordinary_run_appends_to_mutable_arrays_with_copy_on_write_value_semantics,
        __isolated_body_ordinary_run_appends_to_mutable_arrays_with_copy_on_write_value_semantics
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_appends_to_mutable_arrays_with_copy_on_write_value_semantics() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values: [int] = []; values.append(1); let snapshot = values; values.append(2); if values.length != 2 || snapshot.length != 1 { return 1; } return values[1] + snapshot[0]; }",
    );
    let mut command = run_package(&package);
    command.env("VJ_TRACE_COMPILATION", "1");
    let mut run = || command.output().unwrap();

    let cold = run();
    assert_eq!(cold.status.code(), Some(3));
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), Some(3));
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));

    for result in [cold, warm] {
        assert!(result.stdout.is_empty());
    }
}

#[test]
fn ordinary_run_updates_array_elements_with_copy_on_write_value_semantics() {
    crate::isolate_test!(
        ordinary_run_updates_array_elements_with_copy_on_write_value_semantics,
        __isolated_body_ordinary_run_updates_array_elements_with_copy_on_write_value_semantics
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_updates_array_elements_with_copy_on_write_value_semantics() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values = [1, 2]; let snapshot = values; values[1] = 9; if values[1] != 9 || snapshot[1] != 2 { return 1; } return values[1] + snapshot[1]; }",
    );
    let mut command = run_package(&package);
    command.env("VJ_TRACE_COMPILATION", "1");
    let mut run = || command.output().unwrap();

    let cold = run();
    assert_eq!(cold.status.code(), Some(11));
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), Some(11));
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));

    assert!(cold.stdout.is_empty());
    assert!(warm.stdout.is_empty());
}

#[test]
fn ordinary_run_updates_arrays_through_a_shared_mutable_closure_cell() {
    crate::isolate_test!(
        ordinary_run_updates_arrays_through_a_shared_mutable_closure_cell,
        __isolated_body_ordinary_run_updates_arrays_through_a_shared_mutable_closure_cell
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_updates_arrays_through_a_shared_mutable_closure_cell() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values = [4]; let snapshot = values; let setValue: func(int) -> int = (value: int) => { values[0] = value; return values[0]; }; let assigned = setValue(7); return assigned + snapshot[0]; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(11));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_rejects_array_element_assignment_to_an_immutable_binding() {
    crate::isolate_test!(
        ordinary_run_rejects_array_element_assignment_to_an_immutable_binding,
        __isolated_body_ordinary_run_rejects_array_element_assignment_to_an_immutable_binding
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_array_element_assignment_to_an_immutable_binding() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; func main() -> int { let values = [1]; values[0] = 2; io.print(\"should not print\"); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("array element assignment requires a mutable local binding")
    );
}

#[test]
fn ordinary_run_rejects_array_element_assignment_with_a_mismatched_type() {
    crate::isolate_test!(
        ordinary_run_rejects_array_element_assignment_with_a_mismatched_type,
        __isolated_body_ordinary_run_rejects_array_element_assignment_with_a_mismatched_type
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_array_element_assignment_with_a_mismatched_type() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values = [1]; values[0] = \"wrong type\"; return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("expression type is not assignable to the expected type")
    );
}

#[test]
fn ordinary_run_reports_out_of_bounds_array_element_assignment() {
    crate::isolate_test!(
        ordinary_run_reports_out_of_bounds_array_element_assignment,
        __isolated_body_ordinary_run_reports_out_of_bounds_array_element_assignment
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_reports_out_of_bounds_array_element_assignment() {
    let package =
        TemporaryPackage::new("func main() -> int { mut values = [1]; values[1] = 2; return 0; }");

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("InvalidIndex"));
}

#[test]
fn ordinary_run_rejects_array_append_with_a_mismatched_element_type() {
    crate::isolate_test!(
        ordinary_run_rejects_array_append_with_a_mismatched_element_type,
        __isolated_body_ordinary_run_rejects_array_append_with_a_mismatched_element_type
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_array_append_with_a_mismatched_element_type() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values: [int] = []; values.append(\"wrong type\"); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("expression type is not assignable to the expected type")
    );
}

#[test]
fn ordinary_run_rejects_array_append_to_an_immutable_binding_before_execution() {
    crate::isolate_test!(
        ordinary_run_rejects_array_append_to_an_immutable_binding_before_execution,
        __isolated_body_ordinary_run_rejects_array_append_to_an_immutable_binding_before_execution
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_array_append_to_an_immutable_binding_before_execution() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; func main() -> int { let values = [1]; values.append(2); io.print(\"should not print\"); return 0; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    assert!(
        String::from_utf8_lossy(&result.stderr)
            .contains("array append requires a mutable local binding")
    );
}

#[test]
fn ordinary_run_appends_through_a_shared_mutable_closure_cell() {
    crate::isolate_test!(
        ordinary_run_appends_through_a_shared_mutable_closure_cell,
        __isolated_body_ordinary_run_appends_through_a_shared_mutable_closure_cell
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_appends_through_a_shared_mutable_closure_cell() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values = [4]; let appendValue: func(int) -> void = (value: int) => { values.append(value); }; appendValue(5); return values[1]; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(5));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_array_iteration_keeps_its_snapshot_while_the_binding_changes() {
    crate::isolate_test!(
        ordinary_run_array_iteration_keeps_its_snapshot_while_the_binding_changes,
        __isolated_body_ordinary_run_array_iteration_keeps_its_snapshot_while_the_binding_changes
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_array_iteration_keeps_its_snapshot_while_the_binding_changes() {
    let package = TemporaryPackage::new(
        "func main() -> int { mut values = [1]; mut total = 0; for item in values { total = total + item; values.append(item + 1); } if values.length != 2 { return 1; } return total + values[1]; }",
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(3));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_completes_an_async_entry_on_cold_and_cached_paths() {
    crate::isolate_test!(
        ordinary_run_completes_an_async_entry_on_cold_and_cached_paths,
        __isolated_body_ordinary_run_completes_an_async_entry_on_cold_and_cached_paths
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_completes_an_async_entry_on_cold_and_cached_paths() {
    let package = TemporaryPackage::new(
        "async func value() -> int { return 42; } async func main() -> int { return await value(); }",
    );
    let cache = package.0.join("cache");
    let run = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .env("VJ_TRACE_COMPILATION", "1")
            .output()
            .unwrap()
    };

    let cold = run();
    assert_eq!(cold.status.code(), Some(42));
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), cold.status.code());
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn ordinary_run_closes_a_settled_task_through_the_standard_library() {
    crate::isolate_test!(
        ordinary_run_closes_a_settled_task_through_the_standard_library,
        __isolated_body_ordinary_run_closes_a_settled_task_through_the_standard_library
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_closes_a_settled_task_through_the_standard_library() {
    let package = TemporaryPackage::new(
        r#"import task from "std.task";
async func value() -> int { return 42; }
async func main() -> int {
    let pending: Task<int> = value();
    let observed: int = await pending;
    if !task.close(pending) { return 1; }
    if !task.close(pending) { return 2; }
    return observed;
}"#,
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_executes_generic_struct_values_on_cold_and_cached_paths() {
    crate::isolate_test!(
        ordinary_run_executes_generic_struct_values_on_cold_and_cached_paths,
        __isolated_body_ordinary_run_executes_generic_struct_values_on_cold_and_cached_paths
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_executes_generic_struct_values_on_cold_and_cached_paths() {
    let package = TemporaryPackage::new(
        "struct Box<T> { value: T } func main() -> int { let boxed: Box<int> = Box { value: 42 }; return boxed.value; }",
    );
    let cache = package.0.join("cache");
    let run = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .env("VJ_TRACE_COMPILATION", "1")
            .output()
            .unwrap()
    };

    let cold = run();
    assert_eq!(cold.status.code(), Some(42));
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), Some(42));
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn ordinary_run_uses_validated_cfg_artifact_and_invalidates_it_on_source_change() {
    crate::isolate_test!(ordinary_run_uses_validated_cfg_artifact_and_invalidates_it_on_source_change, __isolated_body_ordinary_run_uses_validated_cfg_artifact_and_invalidates_it_on_source_change);
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_validated_cfg_artifact_and_invalidates_it_on_source_change() {
    let package =
        TemporaryPackage::new("import io from \"std.io\"; func main() { io.print(\"ready\"); }");
    let cache = package.0.join("cache");
    let run = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .env("VJ_TRACE_COMPILATION", "1")
            .output()
            .unwrap()
    };

    let cold = run();
    assert_eq!(cold.status.code(), Some(0));
    assert_eq!(cold.stdout, b"ready\n");
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), Some(0));
    assert_eq!(warm.stdout, b"ready\n");
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));

    fs::write(
        package.entry(),
        "import io from \"std.io\"; func main() { io.print(\"changed\"); }",
    )
    .unwrap();
    let changed = run();
    assert_eq!(changed.status.code(), Some(0));
    assert_eq!(changed.stdout, b"changed\n");
    assert!(String::from_utf8_lossy(&changed.stderr).contains("source compilation"));

    let artifact = fs::read_dir(&cache)
        .unwrap()
        .next()
        .unwrap()
        .unwrap()
        .path();
    fs::write(artifact, b"truncated artifact").unwrap();
    let corrupt = run();
    assert_eq!(corrupt.status.code(), Some(0));
    assert_eq!(corrupt.stdout, b"changed\n");
    assert!(String::from_utf8_lossy(&corrupt.stderr).contains("source compilation"));
}

#[test]
fn cached_cfg_recreates_process_local_enum_globals_and_closures() {
    crate::isolate_test!(
        cached_cfg_recreates_process_local_enum_globals_and_closures,
        __isolated_body_cached_cfg_recreates_process_local_enum_globals_and_closures
    );
}

#[allow(dead_code)]
fn __isolated_body_cached_cfg_recreates_process_local_enum_globals_and_closures() {
    let package = TemporaryPackage::new(
        r#"
let seed: int = 40;
enum JsonValue { Integer(int), Array([JsonValue]), Empty }
func make(root: int) -> (int) -> int { return (delta: int) => delta + root; }
func main() -> int {
    let add = make(seed);
    let value = JsonValue::Array([JsonValue::Integer(add(2))]);
    match value {
        JsonValue::Integer(number) => { return number; }
        JsonValue::Array(items) => {
            match items[0] {
                JsonValue::Integer(number) => { return number; }
                _ => { return 1; }
            }
        }
        JsonValue::Empty => { return 0; }
    }
}
"#,
    );
    let cache = package.0.join("cache");
    let run = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .env("VJ_TRACE_COMPILATION", "1")
            .output()
            .unwrap()
    };

    let cold = run();
    assert_eq!(
        cold.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&cold.stderr)
    );
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(warm.status.code(), Some(42));
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn concurrent_first_runs_never_observe_a_partial_artifact() {
    crate::isolate_test!(
        concurrent_first_runs_never_observe_a_partial_artifact,
        __isolated_body_concurrent_first_runs_never_observe_a_partial_artifact
    );
}

#[allow(dead_code)]
fn __isolated_body_concurrent_first_runs_never_observe_a_partial_artifact() {
    let package =
        TemporaryPackage::new("import io from \"std.io\"; func main() { io.print(\"parallel\"); }");
    let cache = package.0.join("cache");
    let launch = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .stdout(std::process::Stdio::piped())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap()
    };
    let first = launch();
    let second = launch();
    for result in [
        first.wait_with_output().unwrap(),
        second.wait_with_output().unwrap(),
    ] {
        assert_eq!(result.status.code(), Some(0));
        assert_eq!(result.stdout, b"parallel\n");
    }

    let warm = Command::new(env!("CARGO_BIN_EXE_vj"))
        .args(["run"])
        .arg(package.entry())
        .env("VJ_CACHE_DIR", &cache)
        .env("VJ_TRACE_COMPILATION", "1")
        .output()
        .unwrap();
    assert_eq!(warm.status.code(), Some(0));
    assert_eq!(warm.stdout, b"parallel\n");
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn ordinary_run_rejects_an_invalid_uncalled_function_before_output() {
    crate::isolate_test!(
        ordinary_run_rejects_an_invalid_uncalled_function_before_output,
        __isolated_body_ordinary_run_rejects_an_invalid_uncalled_function_before_output
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_an_invalid_uncalled_function_before_output() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; func main() { io.print(\"should not run\"); } func unused() -> int { return true; }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    assert!(String::from_utf8_lossy(&result.stderr).contains("TypeMismatch"));
}

#[test]
fn ordinary_run_round_trips_nested_json_without_reordering_object_keys() {
    crate::isolate_test!(
        ordinary_run_round_trips_nested_json_without_reordering_object_keys,
        __isolated_body_ordinary_run_round_trips_nested_json_without_reordering_object_keys
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_round_trips_nested_json_without_reordering_object_keys() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import json from \"std.json\"; func main() { let source: string = \"{\\\"z\\\":1,\\\"a\\\":[true,null]}\"; if (json.isValid(source)) { io.print(json.stringify(json.parse(source))); } }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(0));
    assert_eq!(result.stdout, b"{\"z\":1,\"a\":[true,null]}\n");
    assert!(result.stderr.is_empty());
}

const BINARY_FILESYSTEM_PROGRAM: &str = r#"
import bytes from "std.bytes"
import fs from "std.fs"

func main() -> int {
    let payload = bytes.fromString("ABCD")
    if bytes.len(payload) != 4 || bytes.at(payload, 1) == null || bytes.at(payload, -1) != null { return 1; }
    if !bytes.startsWith(payload, bytes.fromString("AB")) || !bytes.contains(payload, bytes.fromString("BC")) || !bytes.containsAsciiIgnoreCase(payload, "bc") { return 2; }
    let middle = bytes.slice(payload, 1, 3)
    if bytes.len(middle) != 2 || bytes.at(middle, 0) == null { return 3; }
    let path = fs.entryDirectory() + "/payload.bin"
    if !fs.writeBytes(path, payload) || fs.metadata(path).length != 4 { return 4; }
    if fs.readText(path) != "ABCD" { return 5; }
    let base = fs.entryDirectory()
    if fs.readText(fs.canonicalize(base + "/link/../marker")) != "target" { return 8; }
    if fs.absolutePath("link/../marker") != fs.absolutePath("marker") { return 9; }
    let exclusivePath = fs.entryDirectory() + "/exclusive.bin"
    if !fs.writeBytesNew(exclusivePath, payload) || fs.writeBytesNew(exclusivePath, bytes.fromString("X")) { return 6; }
    if fs.metadata(exclusivePath).length != 4 || !fs.removeFile(exclusivePath) || !fs.removeFile(exclusivePath) { return 7; }
    return 0
}
"#;

#[test]
#[cfg(feature = "solution-specialized-interpreter")]
fn ordinary_run_uses_binary_byte_operations_and_filesystem_write() {
    crate::isolate_test!(
        ordinary_run_uses_binary_byte_operations_and_filesystem_write,
        __isolated_body_ordinary_run_uses_binary_byte_operations_and_filesystem_write
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_binary_byte_operations_and_filesystem_write() {
    let package = TemporaryPackage::new(BINARY_FILESYSTEM_PROGRAM);
    fs::create_dir_all(package.0.join("real/deep")).unwrap();
    fs::write(package.0.join("real/marker"), b"target").unwrap();
    fs::write(package.0.join("marker"), b"lexical").unwrap();
    std::os::unix::fs::symlink(package.0.join("real/deep"), package.0.join("link")).unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(fs::read(package.0.join("payload.bin")).unwrap(), b"ABCD");
    assert!(!package.0.join("exclusive.bin").exists());
}

#[test]
#[cfg(feature = "solution-native-baseline")]
fn native_baseline_runs_binary_filesystem_workload() {
    crate::isolate_test!(
        native_baseline_runs_binary_filesystem_workload,
        __isolated_body_native_baseline_runs_binary_filesystem_workload
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_runs_binary_filesystem_workload() {
    let package = TemporaryPackage::new(BINARY_FILESYSTEM_PROGRAM);
    fs::create_dir_all(package.0.join("real/deep")).unwrap();
    fs::write(package.0.join("real/marker"), b"target").unwrap();
    fs::write(package.0.join("marker"), b"lexical").unwrap();
    std::os::unix::fs::symlink(package.0.join("real/deep"), package.0.join("link")).unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(fs::read(package.0.join("payload.bin")).unwrap(), b"ABCD");
    assert!(!package.0.join("exclusive.bin").exists());
}

#[test]
#[cfg(feature = "solution-native-baseline")]
fn native_baseline_resumes_optional_int_task_result() {
    crate::isolate_test!(
        native_baseline_resumes_optional_int_task_result,
        __isolated_body_native_baseline_resumes_optional_int_task_result
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_resumes_optional_int_task_result() {
    let package = TemporaryPackage::new(
        r#"
import bytes from "std.bytes"

async func firstByte(payload: Bytes) -> int? {
    return bytes.at(payload, 0)
}

async func main() -> int {
    let present: int? = await firstByte(bytes.fromString("Z"))
    let missing: int? = await firstByte(bytes.fromString(""))
    if present == null || missing != null { return 1; }
    return 0
}
"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
#[cfg(feature = "solution-native-baseline")]
fn native_baseline_coalesces_optional_int_results() {
    crate::isolate_test!(
        native_baseline_coalesces_optional_int_results,
        __isolated_body_native_baseline_coalesces_optional_int_results
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_coalesces_optional_int_results() {
    let package = TemporaryPackage::new(
        r#"
import bytes from "std.bytes"
import fs from "std.fs"

func fallback() -> int {
    let path = fs.entryDirectory() + "/fallback.txt"
    if fs.writeBytesNew(path, bytes.fromString("ran")) { return 41; }
    return 42
}

func main() -> int {
    let present: int? = bytes.at(bytes.fromString("Z"), 0)
    let missing: int? = bytes.at(bytes.fromString(""), 0)
    if (present ?? fallback()) != 90 { return 1; }
    if (missing ?? fallback()) != 41 { return 2; }
    return 0
}
"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"");
    assert_eq!(fs::read(package.0.join("fallback.txt")).unwrap(), b"ran");
}

#[test]
#[cfg(feature = "solution-specialized-interpreter")]
fn interpreter_coalesces_optional_int_results_lazily() {
    crate::isolate_test!(
        interpreter_coalesces_optional_int_results_lazily,
        __isolated_body_interpreter_coalesces_optional_int_results_lazily
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[allow(dead_code)]
fn __isolated_body_interpreter_coalesces_optional_int_results_lazily() {
    let package = TemporaryPackage::new(
        r#"
import bytes from "std.bytes"
import fs from "std.fs"

func fallback() -> int {
    let path = fs.entryDirectory() + "/fallback.txt"
    if fs.writeBytesNew(path, bytes.fromString("ran")) { return 41; }
    return 42
}

func main() -> int {
    let present: int? = bytes.at(bytes.fromString("Z"), 0)
    let missing: int? = bytes.at(bytes.fromString(""), 0)
    if (present ?? fallback()) != 90 { return 1; }
    if (missing ?? fallback()) != 41 { return 2; }
    return 0
}
"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert_eq!(result.stdout, b"");
    assert_eq!(fs::read(package.0.join("fallback.txt")).unwrap(), b"ran");
}

#[test]
#[cfg(unix)]
fn ordinary_run_uses_isolated_async_filesystem_scope_resources() {
    crate::isolate_test!(
        ordinary_run_uses_isolated_async_filesystem_scope_resources,
        __isolated_body_ordinary_run_uses_isolated_async_filesystem_scope_resources
    );
}

#[cfg(unix)]
#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_isolated_async_filesystem_scope_resources() {
    let package = TemporaryPackage::new(
        r#"
import bytes from "std.bytes"
import fs from "std.fs"

async func main() -> int {
    let base = fs.entryDirectory()
    let path = base + "/scoped.bin"
    let payload = bytes.fromString("committed")
    if !await fs.writeBytesNewAsync(path, payload) { return 1; }
    if await fs.writeBytesNewAsync(path, bytes.fromString("duplicate")) { return 2; }
    if !await fs.commitFileAsync(path) { return 3; }
    if !await fs.existsAsync(path) || fs.readText(path) != "committed" { return 4; }
    let lockPath = base + "/scope.lock"
    if !await fs.tryLockAsync(lockPath) { return 5; }
    if !await fs.unlockAsync(lockPath) { return 6; }
    if await fs.unlockAsync(lockPath) { return 7; }
    if !await fs.writePrivateBytesAsync(path, bytes.fromString("private")) { return 8; }
    if fs.readText(path) != "private" { return 9; }
    return 0
}
"#,
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
    let private_path = package.0.join("scoped.bin");
    assert_eq!(fs::read(&private_path).unwrap(), b"private");
    use std::os::unix::fs::PermissionsExt as _;
    assert_eq!(
        fs::metadata(private_path).unwrap().permissions().mode() & 0o777,
        0o600
    );
    assert!(package.0.join("scope.lock").is_file());
}

#[test]
#[cfg(feature = "solution-native-baseline")]
fn native_baseline_stores_server_task_and_serves_route() {
    crate::isolate_test!(
        native_baseline_stores_server_task_and_serves_route,
        __isolated_body_native_baseline_stores_server_task_and_serves_route
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_baseline_stores_server_task_and_serves_route() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let marker_path = package.0.clone();
    let marker = marker_path.join("route-task-local-marker");
    let source = format!(
        r#"
import fs from "std.fs"
import {{ Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func routeHandler(request: Request, _parameters: [PathParameter]) -> Response {{
    return Response {{ status: 200, headers: [], body: "ok", filePath: "", removeFileAfterOpen: false }}
}}

async func main() -> void {{
    fs.createDirectory("{marker}")
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/health",
        handler: routeHandler,
    }}]
    let serveTask = httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }},
        routes,
    )
    await serveTask
}}
"#,
        marker = marker.display(),
        port = port,
    );
    fs::write(marker_path.join("main.vj"), source).unwrap();
    fs::write(
        marker_path.join("vj.json"),
        r#"{"manifestVersion":1,"name":"native-stored-server-task","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
    )
    .unwrap();

    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(marker_path.join("main.vj"))
            .env("VJ_CACHE_DIR", marker_path.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "native server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /health"),
            Err(error) if Instant::now() < deadline => {
                let _ = error;
                thread::sleep(Duration::from_millis(10));
            }
            Err(error) => {
                let mut process = child.0.take().unwrap();
                process.kill().unwrap();
                let output = process.wait_with_output().unwrap();
                panic!(
                    "native server listener did not become ready: {error}; stderr: {}",
                    String::from_utf8_lossy(&output.stderr)
                );
            }
        }
    };
    assert!(marker.is_dir());

    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n") && response.ends_with("ok"),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn ordinary_run_serves_one_dynamic_http_request_through_vj_router() {
    crate::isolate_test!(
        ordinary_run_serves_one_dynamic_http_request_through_vj_router,
        __isolated_body_ordinary_run_serves_one_dynamic_http_request_through_vj_router
    );
}

#[test]
fn ordinary_run_serves_request_through_capturing_async_route_closure() {
    crate::isolate_test!(
        ordinary_run_serves_request_through_capturing_async_route_closure,
        __isolated_body_ordinary_run_serves_request_through_capturing_async_route_closure
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_one_dynamic_http_request_through_vj_router() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new(&format!(
        r#"
import {{ Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func respond(request: Request, parameters: [PathParameter]) -> Response {{
    let id = httpRouter.parameter(parameters, "id")
    return Response {{
        filePath: "",
        removeFileAfterOpen: false,
        status: 200,
        headers: [],
        body: "id=" + id + " path=" + request.path,
    }}
}}

async func main() {{
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/users/:id",
        handler: respond,
    }}]
    await httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }},
        routes,
    )
}}
"#
    ));
    let cache = package.0.join("cache");
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", cache)
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /users/4%32"),
            Err(error) if Instant::now() < deadline => {
                let _ = error;
                thread::sleep(Duration::from_millis(10));
            }
            Err(error) => {
                let mut process = child.0.take().unwrap();
                process.kill().unwrap();
                let output = process.wait_with_output().unwrap();
                panic!(
                    "VJ HTTP listener did not become ready: {error}; server stderr: {}",
                    String::from_utf8_lossy(&output.stderr)
                );
            }
        }
    };

    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n") && response.ends_with("id=42 path=/users/4%32"),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_request_through_capturing_async_route_closure() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new(&format!(
        r#"
import {{ Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func main() {{
    let label: string = "captured="
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/users/:id",
        handler: async (request: Request, parameters: [PathParameter]) => {{
            let id = httpRouter.parameter(parameters, "id")
            return Response {{
                filePath: "",
                removeFileAfterOpen: false,
                status: 200,
                headers: [],
                body: label + id + " path=" + request.path,
            }}
        }},
    }}]
    await httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }},
        routes,
    )
}}
"#
    ));
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /users/4%32"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ HTTP listener did not become ready: {error}"),
        }
    };

    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response.ends_with("captured=42 path=/users/4%32"),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn ordinary_run_rejects_request_target_fragment_before_route_effects() {
    crate::isolate_test!(
        ordinary_run_rejects_request_target_fragment_before_route_effects,
        __isolated_body_ordinary_run_rejects_request_target_fragment_before_route_effects
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_request_target_fragment_before_route_effects() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let effect_path = package.0.join("fragment-callback-effect");
    let source = format!(
        r#"
import bytes from "std.bytes"
import fs from "std.fs"
import {{ Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func routeHandler(_request: Request, _parameters: [PathParameter]) -> Response {{
    fs.writeBytes("{}", bytes.fromString("called"))
    return Response {{
        filePath: "",
        removeFileAfterOpen: false,
        status: 200,
        headers: [],
        body: "called",
    }}
}}

async func main() {{
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/users/:id",
        handler: routeHandler,
    }}]
    await httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1024 }},
        routes,
    )
}}
"#,
        effect_path.display(),
        port
    );
    fs::write(package.entry(), source).unwrap();
    let cache = package.0.join("cache");
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", cache)
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /users/4#fragment"),
            Err(error) if Instant::now() < deadline => {
                let _ = error;
                thread::sleep(Duration::from_millis(10));
            }
            Err(error) => {
                let mut process = child.0.take().unwrap();
                process.kill().unwrap();
                let output = process.wait_with_output().unwrap();
                panic!(
                    "VJ HTTP listener did not become ready: {error}; server stderr: {}",
                    String::from_utf8_lossy(&output.stderr)
                );
            }
        }
    };

    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "fragment-bearing request target was not rejected: {response:?}; server stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
    assert!(
        !effect_path.exists(),
        "route callback effects ran for a fragment-bearing request target"
    );
}

#[test]
fn ordinary_run_serves_an_http_request_through_the_vj_handler() {
    crate::isolate_test!(
        ordinary_run_serves_an_http_request_through_the_vj_handler,
        __isolated_body_ordinary_run_serves_an_http_request_through_the_vj_handler
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_an_http_request_through_the_vj_handler() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new(&format!(
        r#"
import {{ Header, Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func respond(request: Request, prefix: string) -> Response {{
    mut secure = "false"
    if request.isSecure {{ secure = "true"; }}
    return Response {{
        filePath: "",
        removeFileAfterOpen: false,
        status: 200,
        headers: [Header {{ name: "content-type", value: "text/plain" }}],
        body: prefix + " " + request.method + " " + request.path + "?" + request.query + " peer=" + request.remoteAddress + " secure=" + secure,
    }}
}}

async func respondWithId(request: Request, parameters: [PathParameter]) -> Response {{
    let id = httpRouter.parameter(parameters, "id")
    if id == "" {{ return Response {{ filePath: "", removeFileAfterOpen: false, status: 500, headers: [], body: "missing route parameter" }}; }}
    return Response {{
        filePath: "",
        removeFileAfterOpen: false,
        status: 200,
        headers: [Header {{ name: "content-type", value: "text/plain" }}],
        body: "item " + id + " " + request.path,
    }}
}}

async func main() {{
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/health",
        handler: (request: Request, _parameters: [PathParameter]) => respond(request, "ready"),
    }}, Route {{
        method: "GET",
        pattern: "/items/:id",
        handler: (request: Request, parameters: [PathParameter]) => respondWithId(request, parameters),
    }}, Route {{
        method: "GET",
        pattern: "/items/latest",
        handler: (request: Request, _parameters: [PathParameter]) => respond(request, "latest"),
    }}, Route {{
        method: "GET",
        pattern: "/a/:id/:tail",
        handler: (request: Request, _parameters: [PathParameter]) => respond(request, "first-overlap"),
    }}, Route {{
        method: "GET",
        pattern: "/:section/b/c",
        handler: (request: Request, _parameters: [PathParameter]) => respond(request, "second-overlap"),
    }}]
    await httpRouter.serve(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1048576 }},
        routes,
    )
}}
"#
    ));
    let cache = package.0.join("cache");
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", cache)
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(5);
    let health_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /health?ready=1"),
            Err(error) if Instant::now() < deadline => {
                let _ = error;
                thread::sleep(Duration::from_millis(10));
            }
            Err(error) => {
                let mut process = child.0.take().unwrap();
                process.kill().unwrap();
                let output = process.wait_with_output().unwrap();
                panic!(
                    "VJ HTTP listener did not become ready: {error}; server stderr: {}",
                    String::from_utf8_lossy(&output.stderr)
                );
            }
        }
    };
    let dynamic_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /items/42",
    );
    let encoded_dynamic_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /items/hello%20world%2Fok+plus",
    );
    let malformed_dynamic_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /items/%FF",
    );
    let literal_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /items/latest",
    );
    let ambiguous_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /a/b/c",
    );
    let missing_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /missing",
    );

    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        health_response.starts_with("HTTP/1.1 200 OK\r\n"),
        "{health_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        health_response
            .to_ascii_lowercase()
            .contains("content-type: text/plain"),
        "{health_response:?}"
    );
    assert!(
        health_response.ends_with("ready GET /health?ready=1 peer=127.0.0.1 secure=false"),
        "{health_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        dynamic_response.starts_with("HTTP/1.1 200 OK\r\n")
            && dynamic_response.ends_with("item 42 /items/42"),
        "{dynamic_response:?}"
    );
    assert!(
        encoded_dynamic_response.starts_with("HTTP/1.1 200 OK\r\n")
            && encoded_dynamic_response
                .ends_with("item hello world/ok+plus /items/hello%20world%2Fok+plus"),
        "{encoded_dynamic_response:?}"
    );
    assert!(
        malformed_dynamic_response.starts_with("HTTP/1.1 400 Bad Request\r\n")
            && malformed_dynamic_response.ends_with("bad request"),
        "{malformed_dynamic_response:?}"
    );
    assert!(
        literal_response.starts_with("HTTP/1.1 200 OK\r\n")
            && literal_response.ends_with("latest GET /items/latest? peer=127.0.0.1 secure=false"),
        "{literal_response:?}"
    );
    assert!(
        ambiguous_response.starts_with("HTTP/1.1 200 OK\r\n")
            && ambiguous_response
                .ends_with("first-overlap GET /a/b/c? peer=127.0.0.1 secure=false"),
        "{ambiguous_response:?}"
    );
    assert!(
        missing_response.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_response:?}"
    );
    assert!(
        missing_response.ends_with("not found"),
        "{missing_response:?}"
    );
}

#[test]
fn ordinary_run_delivers_bounded_binary_multipart_fields_to_vj() {
    crate::isolate_test!(
        ordinary_run_delivers_bounded_binary_multipart_fields_to_vj,
        __isolated_body_ordinary_run_delivers_bounded_binary_multipart_fields_to_vj
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_delivers_bounded_binary_multipart_fields_to_vj() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new(&format!(
        r#"
import {{ Header, Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

func acceptsBytes(value: Bytes) -> bool {{ return true; }}
async func handle(request: Request, _parameters: [PathParameter]) -> Response {{
    if request.multipartError != null {{
        return Response {{ status: 400, headers: [], body: request.multipartError ?? "" }}
    }}
    let part = request.multipartParts[1]
    let ok = part.fieldName == "upload" && part.fileName != null && part.text == null && acceptsBytes(part.bytes)
    mut result = "bad"
    if ok {{ result = "binary-ok"; }}
    return Response {{ status: 200, headers: [Header {{ name: "content-type", value: "text/plain" }}], body: result }}
}}
async func main() {{
    let routes: [Route] = [Route {{ method: "POST", pattern: "/upload", handler: handle }}]
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1048576 }}, routes)
}}
"#
    ));
    let mut child = KillOnDrop(Some(
        run_package(&package)
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let mut stream = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP server exited before accepting binary request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break stream,
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ HTTP listener did not become ready: {error}"),
        }
    };
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    let mut request = b"POST /upload HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: multipart/form-data; boundary=VjBoundary\r\n".to_vec();
    let body_prefix = b"--VjBoundary\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\nLogo\r\n--VjBoundary\r\nContent-Disposition: form-data; name=\"upload\"; filename=\"asset.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n";
    let body_suffix = b"\r\n--VjBoundary--\r\n";
    let binary = [0, 0xff, 0x80, 0x41];
    let body_length = body_prefix.len() + binary.len() + body_suffix.len();
    request.extend_from_slice(format!("Content-Length: {body_length}\r\n\r\n").as_bytes());
    request.extend_from_slice(body_prefix);
    request.extend_from_slice(&binary);
    request.extend_from_slice(body_suffix);
    stream.write_all(&request).unwrap();
    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    let response = String::from_utf8(response).unwrap();
    let mut malformed = TcpStream::connect(("127.0.0.1", port)).unwrap();
    malformed
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    malformed
        .write_all(b"POST /upload HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: multipart/form-data; boundary=VjBoundary\r\nContent-Length: 13\r\n\r\nnot multipart")
        .unwrap();
    let mut malformed_response = Vec::new();
    malformed.read_to_end(&mut malformed_response).unwrap();
    let malformed_response = String::from_utf8(malformed_response).unwrap();
    let mut oversized = TcpStream::connect(("127.0.0.1", port)).unwrap();
    oversized
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    oversized
        .write_all(b"POST /upload HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: application/octet-stream\r\nContent-Length: 1048577\r\n\r\n")
        .unwrap();
    oversized.write_all(&vec![0; 1048577]).unwrap();
    let mut oversized_response = Vec::new();
    oversized.read_to_end(&mut oversized_response).unwrap();
    let oversized_response = String::from_utf8(oversized_response).unwrap();
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n"),
        "{response}; stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
    assert!(
        response.ends_with("binary-ok"),
        "{response}; stderr: {}",
        String::from_utf8_lossy(&output.stderr)
    );
    assert!(
        malformed_response.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{malformed_response}"
    );
    assert!(
        malformed_response.ends_with("malformed"),
        "{malformed_response}"
    );
    assert!(
        oversized_response.starts_with("HTTP/1.1 413 Payload Too Large\r\n"),
        "{oversized_response}"
    );
}

#[test]
fn ordinary_run_composes_http_middleware_around_routes_and_not_found() {
    crate::isolate_test!(
        ordinary_run_composes_http_middleware_around_routes_and_not_found,
        __isolated_body_ordinary_run_composes_http_middleware_around_routes_and_not_found
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_composes_http_middleware_around_routes_and_not_found() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new(&format!(
        r#"
import {{ Handler, Request, Response, ServerConfig }} from "std.http"
import {{ Middleware, PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func health(_request: Request) -> Response {{
    return Response {{ filePath: "", removeFileAfterOpen: false, status: 200, headers: [], body: "ok" }}
}}

async func outerRequest(next: Handler, request: Request) -> Response {{
    let response = await next(request)
    return Response {{ filePath: response.filePath, removeFileAfterOpen: response.removeFileAfterOpen, status: response.status, headers: response.headers, body: "outer(" + response.body + ")" }}
}}

async func innerRequest(next: Handler, request: Request) -> Response {{
    let response = await next(request)
    return Response {{ filePath: response.filePath, removeFileAfterOpen: response.removeFileAfterOpen, status: response.status, headers: response.headers, body: "inner(" + response.body + ")" }}
}}

func outer(next: Handler) -> Handler {{
    return (request: Request) => outerRequest(next, request)
}}

func inner(next: Handler) -> Handler {{
    return (request: Request) => innerRequest(next, request)
}}

async func main() {{
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/health",
        handler: (request: Request, _parameters: [PathParameter]) => health(request),
    }}]
    let middleware: [Middleware] = [outer, inner]
    await httpRouter.serveWithMiddleware(
        ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1048576 }},
        routes,
        middleware,
    )
}}
"#
    ));
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let health_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ middleware server exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /health"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ middleware listener did not become ready: {error}"),
        }
    };
    let missing_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /missing",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        health_response.starts_with("HTTP/1.1 200 OK\r\n")
            && health_response.ends_with("outer(inner(ok))"),
        "{health_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        missing_response.starts_with("HTTP/1.1 404 Not Found\r\n")
            && missing_response.ends_with("outer(inner(not found))"),
        "{missing_response:?}"
    );
}

#[test]
fn ordinary_run_completes_http_handler_after_async_sqlite_query() {
    crate::isolate_test!(
        ordinary_run_completes_http_handler_after_async_sqlite_query,
        __isolated_body_ordinary_run_completes_http_handler_after_async_sqlite_query
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_completes_http_handler_after_async_sqlite_query() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("http.sqlite");
    let source = format!(
        r#"
import {{ Database, SqlValue }} from "std.db"
import db from "std.db"
import {{ Header, Request, Response, ServerConfig }} from "std.http"
import {{ PathParameter, Route }} from "std.httpRouter"
import httpRouter from "std.httpRouter"

async func getGreeting(database: Database, _request: Request) -> Response {{
    let rows = await db.query(database, "SELECT greeting FROM greetings WHERE id = ?", [SqlValue::Integer(1)])
    mut greeting = "missing"
    if rows.length > 0 {{
        match rows[0][0] {{
            SqlValue::String(value) => {{ greeting = value; }}
            _ => {{ greeting = "wrong database type"; }}
        }}
    }}
    return Response {{
        status: 200,
        headers: [Header {{ name: "content-type", value: "text/plain; charset=utf-8" }}],
        body: greeting,
    }}
}}

async func main() {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE greetings (id INTEGER PRIMARY KEY, greeting TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO greetings (id, greeting) VALUES (1, 'hello from sqlite')", [])
    let routes: [Route] = [Route {{
        method: "GET",
        pattern: "/greeting",
        handler: (request: Request, _parameters: [PathParameter]) => getGreeting(database, request),
    }}]
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, routes)
}}
"#,
        database_path.display(),
        port
    );
    fs::write(package.entry(), source).unwrap();
    let mut child = KillOnDrop(Some(
        run_package(&package)
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJ HTTP/SQLite process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /greeting"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJ HTTP/SQLite listener did not become ready: {error}"),
        }
    };
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response
                .to_ascii_lowercase()
                .contains("content-type: text/plain; charset=utf-8")
            && response.ends_with("hello from sqlite"),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json,
        __isolated_body_ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("vjblog.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database, SqlValue }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import taxonomy from "vjblog/src/api/publicTaxonomyRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_discussion (post_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE)", [])
    let _ = await db.execute(database, "CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE, description TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_tags (tag_id INTEGER NOT NULL, post_id INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_categories (category_id INTEGER NOT NULL, post_id INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO posts(id, status, published_at) VALUES (1, 'published', NULL), (2, 'scheduled', '2000-01-01 00:00:00'), (3, 'draft', NULL), (4, 'scheduled', '2999-01-01 00:00:00')", [])
    let _ = await db.execute(database, "INSERT INTO tags VALUES (10, 'beta', 'beta'), (11, 'Alpha', 'alpha'), (12, 'Hidden', 'hidden')", [])
    let _ = await db.execute(database, "INSERT INTO categories VALUES (20, 'News', 'news', 'Public category'), (21, 'Hidden', 'hidden', 'Private category')", [])
    let _ = await db.execute(database, "INSERT INTO post_tags VALUES (10, 1), (10, 2), (10, 3), (10, 4), (11, 1), (12, 3)", [])
    let _ = await db.execute(database, "INSERT INTO post_categories VALUES (20, 1), (20, 2), (21, 3)", [])
    let routes = taxonomy.publicTaxonomyRoutes(database)
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, routes)
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut command = Command::new(env!("CARGO_BIN_EXE_vj"));
    command
        .args(["run"])
        .arg(&workspace_source.0)
        .env("VJ_CACHE_DIR", package.0.join("cache"));
    let mut child = KillOnDrop(Some(
        command
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public tag route exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/tags"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public tag route did not become ready: {error}"),
        }
    };
    let category_response = loop {
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/categories"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public category route did not accept a request: {error}"),
        }
    };
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let expected = r#"{"items":[{"id":"11","name":"Alpha","slug":"alpha","description":"","public_post_count":"1"},{"id":"10","name":"beta","slug":"beta","description":"","public_post_count":"2"}],"page":"1","page_size":"10","total_items":"2","total_pages":"1"}"#;
    let expected_categories = r#"{"items":[{"id":"20","name":"News","slug":"news","description":"Public category","public_post_count":"2"}],"page":"1","page_size":"10","total_items":"1","total_pages":"1"}"#;
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && response.ends_with(expected),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        category_response.starts_with("HTTP/1.1 200 OK\r\n")
            && category_response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && category_response.ends_with(expected_categories),
        "{category_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_serves_vjblog_login_with_node_equivalent_contract_and_token() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_login_with_node_equivalent_contract_and_token,
        __isolated_body_ordinary_run_serves_vjblog_login_with_node_equivalent_contract_and_token
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_login_with_node_equivalent_contract_and_token() {
    use base64::Engine as _;
    use base64::engine::general_purpose::URL_SAFE_NO_PAD;

    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("auth.sqlite");
    let password_hash = bcrypt::hash("correct-horse", 4).unwrap();
    let seed = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
    let public_key = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
    let source = format!(
        r#"
import db from "std.db"
import {{ Database, SqlValue }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import crypto from "std.crypto"
import {{ LoginConfig }} from "vjblog/src/api/authLoginRoutes"
import auth from "vjblog/src/api/authLoginRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, role TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '', bio TEXT NOT NULL DEFAULT '', website_url TEXT NOT NULL DEFAULT '', github_url TEXT NOT NULL DEFAULT '', x_url TEXT NOT NULL DEFAULT '', avatar_media_id INTEGER NOT NULL DEFAULT 0, is_active INTEGER NOT NULL DEFAULT 1, auth_version INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE login_ip_failures (address TEXT PRIMARY KEY, failures INTEGER NOT NULL, expires_at INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE refresh_tokens (id INTEGER PRIMARY KEY, token_hash TEXT NOT NULL UNIQUE, family_id TEXT NOT NULL, user_id INTEGER NOT NULL, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, expires_at TEXT NOT NULL, used_at TEXT NOT NULL DEFAULT '', revoked_at TEXT NOT NULL DEFAULT '', replaced_by_hash TEXT NOT NULL DEFAULT '', created_ip TEXT NOT NULL DEFAULT '', user_agent TEXT NOT NULL DEFAULT '')", [])
    let _ = await db.execute(database, "INSERT INTO users (id, username, password_hash, role, display_name, auth_version) VALUES (1, 'admin', ?, 'admin', 'Site Admin', 2)", [SqlValue::String("{}")])
    let config = LoginConfig {{
        signingKey: crypto.loadSigningKey("{}", "{}"),
        verificationKey: crypto.loadVerificationKey("{}"),
        previousVerificationKey: crypto.loadVerificationKey("{}"),
        issuer: "vjblog",
        audience: "vjblog-api",
        keyId: "default",
        previousKeyId: "",
        rotationStartedAt: 0,
        clockSkewSeconds: 30,
        accessTtlSeconds: 900,
        refreshTtlSeconds: 2592000,
    }}
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, auth.authLoginRoutes(database, config, "test", "http://127.0.0.1"))
}}
"#,
        database_path.display(),
        password_hash,
        seed,
        public_key,
        public_key,
        public_key,
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));

    let deadline = Instant::now() + Duration::from_secs(10);
    let mut request = |method: &str,
                       path: &str,
                       content_type: &str,
                       extra_headers: &str,
                       body: &str| {
        let raw = format!(
            "{method} {path} HTTP/1.1\r\nHost: localhost\r\nContent-Type: {content_type}\r\n{extra_headers}Content-Length: {}\r\nConnection: close\r\n\r\n{body}",
            body.len()
        );
        loop {
            if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
                let output = child.0.take().unwrap().wait_with_output().unwrap();
                panic!(
                    "VJBlog login route exited before accepting a request ({status}): {}",
                    String::from_utf8_lossy(&output.stderr)
                );
            }
            match TcpStream::connect(("127.0.0.1", port)) {
                Ok(mut stream) => {
                    stream
                        .set_read_timeout(Some(Duration::from_secs(5)))
                        .unwrap();
                    stream.write_all(raw.as_bytes()).unwrap();
                    let mut response = Vec::new();
                    stream.read_to_end(&mut response).unwrap();
                    return String::from_utf8(response).unwrap();
                }
                Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
                Err(error) => panic!("VJBlog login route did not become ready: {error}"),
            }
        }
    };

    let login_body = |password: &str| format!(r#"{{"username":"admin","password":"{password}"}}"#);
    let malformed = request(
        "POST",
        "/api/auth/login",
        "text/plain",
        "",
        &login_body("correct-horse"),
    );
    assert!(
        malformed.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{malformed:?}"
    );
    assert!(
        malformed.ends_with(
            r#"{"error":"invalid_request","message":"JSON username and password are required."}"#
        ),
        "{malformed:?}"
    );

    let invalid = request(
        "POST",
        "/api/auth/login",
        "application/json",
        "",
        &login_body("wrong"),
    );
    assert!(
        invalid.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{invalid:?}"
    );
    assert!(
        invalid.ends_with(
            r#"{"error":"invalid_credentials","message":"Invalid username or password."}"#
        ),
        "{invalid:?}"
    );

    let success = request(
        "POST",
        "/api/auth/login",
        "application/json",
        "",
        &login_body("correct-horse"),
    );
    assert!(success.starts_with("HTTP/1.1 200 OK\r\n"), "{success:?}");
    assert!(
        success
            .to_ascii_lowercase()
            .contains("content-type: application/json; charset=utf-8"),
        "{success:?}"
    );
    let body = success.split_once("\r\n\r\n").unwrap().1;
    let payload: serde_json::Value = serde_json::from_str(body).unwrap();
    assert_eq!(
        payload["user"],
        serde_json::json!({
            "id": "1",
            "username": "admin",
            "role": "admin",
            "display_name": "Site Admin",
            "bio": "",
            "website_url": "",
            "github_url": "",
            "x_url": "",
            "avatar_media_id": "0",
            "is_active": "1",
        })
    );
    let token = payload["access_token"].as_str().unwrap();
    let mut parts = token.split('.');
    let header = serde_json::from_slice::<serde_json::Value>(
        &URL_SAFE_NO_PAD.decode(parts.next().unwrap()).unwrap(),
    )
    .unwrap();
    let claims = serde_json::from_slice::<serde_json::Value>(
        &URL_SAFE_NO_PAD.decode(parts.next().unwrap()).unwrap(),
    )
    .unwrap();
    let signature = URL_SAFE_NO_PAD.decode(parts.next().unwrap()).unwrap();
    assert!(parts.next().is_none());
    assert_eq!(header["alg"], "EdDSA");
    assert_eq!(header["typ"], "JWT");
    assert_eq!(header["kid"], "default");
    let public_bytes = [
        0xd7, 0x5a, 0x98, 0x01, 0x82, 0xb1, 0x0a, 0xb7, 0xd5, 0x4b, 0xfe, 0xd3, 0xc9, 0x64, 0x07,
        0x3a, 0x0e, 0xe1, 0x72, 0xf3, 0xda, 0xa6, 0x23, 0x25, 0xaf, 0x02, 0x1a, 0x68, 0xf7, 0x07,
        0x51, 0x1a,
    ];
    let encoded_header = token.split('.').next().unwrap();
    let encoded_claims = token.split('.').nth(1).unwrap();
    ring::signature::UnparsedPublicKey::new(&ring::signature::ED25519, public_bytes)
        .verify(
            format!("{encoded_header}.{encoded_claims}").as_bytes(),
            &signature,
        )
        .unwrap();
    assert_eq!(claims["iss"], "vjblog");
    assert_eq!(claims["aud"], "vjblog-api");
    assert_eq!(claims["sub"], "1");
    assert_eq!(claims["role"], "admin");
    assert_eq!(claims["ver"], 2);
    assert_eq!(claims["typ"], "access");
    assert!(claims["exp"].as_i64().unwrap() > claims["iat"].as_i64().unwrap());
    let refresh_token = payload["refresh_token"].as_str().unwrap();
    assert_eq!(refresh_token.len(), 63);

    let authenticated = request(
        "GET",
        "/api/auth/session",
        "application/json",
        &format!("Authorization: Bearer {token}\r\n"),
        "",
    );
    assert!(
        authenticated.starts_with("HTTP/1.1 200 OK\r\n"),
        "{authenticated:?}"
    );
    let session_payload: serde_json::Value =
        serde_json::from_str(authenticated.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        session_payload,
        serde_json::json!({"user": payload["user"]})
    );

    let refresh_body = format!(r#"{{"refresh_token":"{refresh_token}"}}"#);
    let rotated = request(
        "POST",
        "/api/auth/refresh",
        "application/json",
        "",
        &refresh_body,
    );
    assert!(rotated.starts_with("HTTP/1.1 200 OK\r\n"), "{rotated:?}");
    let rotated_payload: serde_json::Value =
        serde_json::from_str(rotated.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_ne!(rotated_payload["refresh_token"], refresh_token);
    let replayed = request(
        "POST",
        "/api/auth/refresh",
        "application/json",
        "",
        &refresh_body,
    );
    assert!(
        replayed.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{replayed:?}"
    );
    assert!(
        replayed
            .ends_with(r#"{"error":"refresh_invalid","message":"The refresh token is invalid."}"#),
        "{replayed:?}"
    );

    let second_login = request(
        "POST",
        "/api/auth/login",
        "application/json",
        "",
        &login_body("correct-horse"),
    );
    assert!(
        second_login.starts_with("HTTP/1.1 200 OK\r\n"),
        "{second_login:?}"
    );
    let second_payload: serde_json::Value =
        serde_json::from_str(second_login.split_once("\r\n\r\n").unwrap().1).unwrap();
    let logout_body =
        serde_json::json!({"refresh_token": second_payload["refresh_token"]}).to_string();
    let logged_out = request(
        "POST",
        "/api/auth/logout",
        "application/json",
        "",
        &logout_body,
    );
    assert!(
        logged_out.starts_with("HTTP/1.1 200 OK\r\n") && logged_out.ends_with(r#"{"ok":true}"#),
        "{logged_out:?}"
    );
    let refresh_after_logout = request(
        "POST",
        "/api/auth/refresh",
        "application/json",
        "",
        &logout_body,
    );
    assert!(
        refresh_after_logout.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{refresh_after_logout:?}"
    );

    let mut server_process = child.0.take().unwrap();
    server_process.kill().unwrap();
    let _ = server_process.wait().unwrap();
    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .unwrap();
    let pool = runtime
        .block_on(sqlx::SqlitePool::connect(&format!(
            "sqlite://{}",
            database_path.display()
        )))
        .unwrap();
    let stored_hash: String = runtime
        .block_on(
            sqlx::query_scalar(
                "SELECT token_hash FROM refresh_tokens WHERE user_id = 1 AND token_hash = ?",
            )
            .bind({
                let digest = ring::digest::digest(&ring::digest::SHA256, refresh_token.as_bytes());
                digest
                    .as_ref()
                    .iter()
                    .map(|byte| format!("{byte:02x}"))
                    .collect::<String>()
            })
            .fetch_one(&pool),
        )
        .unwrap();
    let stored_rows: i64 = runtime
        .block_on(
            sqlx::query_scalar("SELECT COUNT(*) FROM refresh_tokens WHERE user_id = 1")
                .fetch_one(&pool),
        )
        .unwrap();
    let used_rows: i64 = runtime
        .block_on(
            sqlx::query_scalar(
                "SELECT COUNT(*) FROM refresh_tokens WHERE user_id = 1 AND used_at != ''",
            )
            .fetch_one(&pool),
        )
        .unwrap();
    let revoked_rows: i64 = runtime
        .block_on(
            sqlx::query_scalar(
                "SELECT COUNT(*) FROM refresh_tokens WHERE user_id = 1 AND revoked_at != ''",
            )
            .fetch_one(&pool),
        )
        .unwrap();
    let digest = ring::digest::digest(&ring::digest::SHA256, refresh_token.as_bytes());
    let expected_hash = digest
        .as_ref()
        .iter()
        .map(|byte| format!("{byte:02x}"))
        .collect::<String>();
    assert_eq!(stored_hash, expected_hash);
    assert_eq!(
        stored_rows, 3,
        "invalid credentials must not issue rows; two logins and one rotation issue three rows"
    );
    assert_eq!(
        used_rows, 1,
        "rotation consumes exactly the presented token"
    );
    assert_eq!(
        revoked_rows, 3,
        "replay revokes the first family and logout revokes the second"
    );
    assert_ne!(stored_hash, refresh_token);
    runtime.block_on(pool.close());
}

#[test]
fn ordinary_run_composes_vjblog_public_and_auth_routes_under_one_router() {
    crate::isolate_test!(
        ordinary_run_composes_vjblog_public_and_auth_routes_under_one_router,
        __isolated_body_ordinary_run_composes_vjblog_public_and_auth_routes_under_one_router
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_composes_vjblog_public_and_auth_routes_under_one_router() {
    let password_hash = bcrypt::hash("correct-horse", 4).unwrap();
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("public-routes.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import crypto from "std.crypto"
import {{ LoginConfig }} from "vjblog/src/api/authLoginRoutes"
import application from "vjblog/src/api/applicationRoutes"
import {{ ApplicationServices }} from "vjblog/src/api/applicationRoutes"
import {{ RuntimeSchema }} from "vjblog/src/db/schemaTyped"

async func main() -> int {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, role TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '', bio TEXT NOT NULL DEFAULT '', website_url TEXT NOT NULL DEFAULT '', github_url TEXT NOT NULL DEFAULT '', x_url TEXT NOT NULL DEFAULT '', avatar_media_id INTEGER NOT NULL DEFAULT 0, is_active INTEGER NOT NULL DEFAULT 1, auth_version INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, original_name TEXT NOT NULL, mime_type TEXT NOT NULL, size_bytes INTEGER NOT NULL, alt_text TEXT NOT NULL, caption TEXT NOT NULL DEFAULT '', intrinsic_width INTEGER, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)", [])
    let _ = await db.execute(database, "CREATE TABLE media_storage (media_id INTEGER PRIMARY KEY, provider TEXT NOT NULL, object_key TEXT NOT NULL, UNIQUE(provider, object_key))", [])
    let _ = await db.execute(database, "CREATE TABLE media_plugin_settings (id INTEGER PRIMARY KEY, local_enabled INTEGER NOT NULL, oss_enabled INTEGER NOT NULL, default_provider TEXT NOT NULL, oss_upload_prefix TEXT NOT NULL DEFAULT '')", [])
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, updated_at TEXT NOT NULL, body_source TEXT NOT NULL, body_html TEXT NOT NULL, cover_media_id INTEGER, seo_title TEXT NOT NULL, seo_description TEXT NOT NULL, author_id INTEGER, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_reviews (post_id INTEGER PRIMARY KEY, post_version TEXT NOT NULL, state TEXT NOT NULL, actor TEXT NOT NULL, changed_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)", [])
    let _ = await db.execute(database, "CREATE TABLE admin_list_preferences (user_id INTEGER NOT NULL, collection TEXT NOT NULL, page_size INTEGER NOT NULL, PRIMARY KEY(user_id, collection))", [])
    let _ = await db.execute(database, "CREATE TABLE post_discussion (post_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, body_source TEXT NOT NULL, body_html TEXT NOT NULL, status TEXT NOT NULL, show_in_nav INTEGER NOT NULL, nav_order INTEGER NOT NULL, nav_label TEXT NOT NULL, cover_media_id INTEGER, seo_title TEXT NOT NULL, seo_description TEXT NOT NULL, created_at TEXT NOT NULL, updated_at TEXT NOT NULL, is_private INTEGER NOT NULL DEFAULT 0, nav_parent_id INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE)", [])
    let _ = await db.execute(database, "CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE, description TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_tags (tag_id INTEGER NOT NULL, post_id INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_categories (category_id INTEGER NOT NULL, post_id INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)", [])
    let _ = await db.execute(database, "CREATE TABLE refresh_tokens (id INTEGER PRIMARY KEY, token_hash TEXT NOT NULL UNIQUE, family_id TEXT NOT NULL, user_id INTEGER NOT NULL, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, expires_at TEXT NOT NULL, used_at TEXT NOT NULL DEFAULT '', revoked_at TEXT NOT NULL DEFAULT '', replaced_by_hash TEXT NOT NULL DEFAULT '', created_ip TEXT NOT NULL DEFAULT '', user_agent TEXT NOT NULL DEFAULT '')", [])
    let _ = await db.execute(database, "CREATE TABLE post_revisions (id INTEGER PRIMARY KEY, post_id INTEGER NOT NULL, title TEXT NOT NULL DEFAULT '', slug TEXT NOT NULL DEFAULT '', excerpt TEXT NOT NULL DEFAULT '', body_source TEXT NOT NULL DEFAULT '', body_html TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT 'draft', cover_media_id INTEGER NOT NULL DEFAULT 0, seo_title TEXT NOT NULL DEFAULT '', seo_description TEXT NOT NULL DEFAULT '', published_at TEXT NOT NULL DEFAULT '', category_ids_csv TEXT NOT NULL DEFAULT '', tag_ids_csv TEXT NOT NULL DEFAULT '', editor_user_id INTEGER NOT NULL DEFAULT 0, editor_username TEXT NOT NULL DEFAULT '', editor_display_name TEXT NOT NULL DEFAULT '', previous_status TEXT, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)", [])
    let _ = await db.execute(database, "CREATE TABLE page_revisions (id INTEGER PRIMARY KEY, page_id INTEGER NOT NULL, title TEXT NOT NULL DEFAULT '', slug TEXT NOT NULL DEFAULT '', excerpt TEXT NOT NULL DEFAULT '', body_source TEXT NOT NULL DEFAULT '', body_html TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT 'draft', show_in_nav INTEGER NOT NULL DEFAULT 0, nav_order INTEGER NOT NULL DEFAULT 0, nav_label TEXT NOT NULL DEFAULT '', cover_media_id INTEGER NOT NULL DEFAULT 0, seo_title TEXT NOT NULL DEFAULT '', seo_description TEXT NOT NULL DEFAULT '', editor_user_id INTEGER NOT NULL DEFAULT 0, editor_username TEXT NOT NULL DEFAULT '', editor_display_name TEXT NOT NULL DEFAULT '', previous_status TEXT, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE login_ip_failures (address TEXT PRIMARY KEY, failures INTEGER NOT NULL, expires_at INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media_upload_history (id INTEGER PRIMARY KEY, original_name TEXT NOT NULL, provider TEXT NOT NULL, outcome TEXT NOT NULL, media_id INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE working_copies (content TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE markdown_templates (body_source TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO users (id, username, password_hash, role, display_name, auth_version) VALUES (1, 'admin', '{}', 'admin', 'Site Admin', 2), (3, 'writer', '', 'editor', 'Writer', 0)", [])
    let _ = await db.execute(database, "INSERT INTO media (id, storage_path, original_name, mime_type, size_bytes, alt_text, created_at) VALUES (8, 'media/logo.png', 'logo.png', 'image/png', 23, 'site logo', '2026-01-01 00:00:00')", [])
    let _ = await db.execute(database, "INSERT INTO media_plugin_settings VALUES (1, 1, 0, 'local', '')", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'Public', 'public', '', 'published', NULL, '2026-01-01 00:00:00', '2026-01-01 00:00:00', 'source', '<p>public</p>', NULL, '', '', 3, 0), (4, 'Post', 'post', 'Excerpt', 'draft', NULL, '2026-02-01 00:00:00', '2026-02-02 00:00:00', 'source', '<p>body</p>', 8, 'SEO title', 'SEO description', 3, 0)", [])
    let _ = await db.execute(database, "INSERT INTO pages (id, title, slug, excerpt, body_source, body_html, status, show_in_nav, nav_order, nav_label, cover_media_id, seo_title, seo_description, created_at, updated_at) VALUES (5, 'About', 'about', 'About excerpt', 'page source', '<p>about</p>', 'published', 1, 2, 'About', 8, 'About SEO', 'About description', '2026-01-01 00:00:00', '2026-02-01 00:00:00')", [])
    let _ = await db.execute(database, "INSERT INTO tags VALUES (10, 'beta', 'beta'), (11, 'Alpha', 'alpha')", [])
    let _ = await db.execute(database, "INSERT INTO categories VALUES (20, 'News', 'news', 'Public category')", [])
    let _ = await db.execute(database, "INSERT INTO post_tags VALUES (10, 1), (10, 2), (11, 1)", [])
    let _ = await db.execute(database, "INSERT INTO post_categories VALUES (20, 1)", [])
    let _ = await db.execute(database, "INSERT INTO site_settings (key, value) VALUES ('site_title', 'Test site'), ('site_logo_media_id', '8')", [])
    let loginConfig = LoginConfig {{
        signingKey: crypto.loadSigningKey("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60", "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"),
        verificationKey: crypto.loadVerificationKey("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"),
        previousVerificationKey: crypto.loadVerificationKey("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"),
        issuer: "vjblog", audience: "vjblog-api", keyId: "default", previousKeyId: "",
        rotationStartedAt: 0, clockSkewSeconds: 30, accessTtlSeconds: 900, refreshTtlSeconds: 2592000,
    }}
    let services = ApplicationServices {{ database: database, rootDir: "{}", environment: "test", loginConfig: loginConfig, publicOrigin: "" }}
    let schema = RuntimeSchema {{ ready: true, publicPosts: true, scheduledPostCounts: true, metadata: true, healthCount: true }}
    let routes = application.applicationRoutes(services, schema)
    if routes.length < 42 {{ return 91; }}
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, routes)
    return 0
}}
"#,
        database_path.display(),
        password_hash,
        package.0.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let tag_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public application exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/tags"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public application did not become ready: {error}"),
        }
    };
    let category_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/categories",
    );
    let not_found_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /not-a-public-route",
    );
    let auth_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/auth/session",
    );
    let admin_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/v1/admin/posts",
    );
    let login_body = r#"{"username":"admin","password":"correct-horse"}"#;
    let login_request = format!(
        "POST /api/auth/login HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{login_body}",
        login_body.len()
    );
    let login_response = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        &login_request,
    );
    assert!(
        login_response.starts_with("HTTP/1.1 200 OK\r\n"),
        "{login_response:?}"
    );
    let login_payload: serde_json::Value =
        serde_json::from_str(login_response.split_once("\r\n\r\n").unwrap().1).unwrap();
    let access_token = login_payload["access_token"].as_str().unwrap();
    let admin_request = |path: &str| {
        send_http_exchange(
            TcpStream::connect(("127.0.0.1", port)).unwrap(),
            &format!(
                "GET {path} HTTP/1.1\r\nHost: localhost\r\nAuthorization: Bearer {access_token}\r\nConnection: close\r\n\r\n"
            ),
        )
    };
    let mutation_request = |method: &str, path: &str, body: &str| {
        send_http_exchange(
            TcpStream::connect(("127.0.0.1", port)).unwrap(),
            &format!(
                "{method} {path} HTTP/1.1\r\nHost: localhost\r\nAuthorization: Bearer {access_token}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{body}",
                body.len()
            ),
        )
    };
    let multipart_request = |method: &str, path: &str, boundary: &str, body: &[u8]| {
        let mut request = format!(
            "{method} {path} HTTP/1.1\r\nHost: localhost\r\nAuthorization: Bearer {access_token}\r\nContent-Type: multipart/form-data; boundary={boundary}\r\nContent-Length: {}\r\nConnection: close\r\n\r\n",
            body.len()
        ).into_bytes();
        request.extend_from_slice(body);
        let request = String::from_utf8(request).unwrap();
        send_http_exchange(TcpStream::connect(("127.0.0.1", port)).unwrap(), &request)
    };
    let unauthorized_media_upload = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        "POST /api/v1/admin/media HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}",
    );
    let upload_boundary = "VJMEDIAINTEGRATIONBOUNDARY";
    let upload_body = format!(
        "--{upload_boundary}\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\n  uploaded image  \r\n--{upload_boundary}\r\nContent-Disposition: form-data; name=\"file\"; filename=\".sample.png\"\r\nContent-Type: image/png\r\n\r\nPNGDATA-vj-integration\r\n--{upload_boundary}--\r\n"
    ).into_bytes();
    let uploaded_media =
        multipart_request("POST", "/api/v1/admin/media", upload_boundary, &upload_body);
    let uploaded_media_second =
        multipart_request("POST", "/api/v1/admin/media", upload_boundary, &upload_body);
    let malformed_multipart = multipart_request(
        "POST",
        "/api/v1/admin/media",
        upload_boundary,
        b"not a multipart body",
    );
    let invalid_signature_body = format!(
        "--{upload_boundary}\r\nContent-Disposition: form-data; name=\"file\"; filename=\"invalid.png\"\r\nContent-Type: image/png\r\n\r\ninvalid image data\r\n--{upload_boundary}--\r\n"
    ).into_bytes();
    let invalid_signature = multipart_request(
        "POST",
        "/api/v1/admin/media",
        upload_boundary,
        &invalid_signature_body,
    );
    let missing_media_before_body =
        mutation_request("PATCH", "/api/v1/admin/media/99999", "not-json");
    if !uploaded_media.starts_with("HTTP/1.1 201 Created\r\n") {
        let mut process = child.0.take().unwrap();
        let _ = process.kill();
        let output = process.wait_with_output().unwrap();
        panic!("{uploaded_media:?}; server stderr: {}", String::from_utf8_lossy(&output.stderr));
    }
    assert!(
        uploaded_media_second.starts_with("HTTP/1.1 201 Created\r\n"),
        "{uploaded_media_second:?}"
    );
    assert!(
        malformed_multipart.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{malformed_multipart:?}"
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(
            malformed_multipart.split_once("\r\n\r\n").unwrap().1
        )
        .unwrap(),
        serde_json::json!({"error":"invalid_request","message":"Multipart form data is invalid."})
    );
    assert!(
        invalid_signature.starts_with("HTTP/1.1 415 Unsupported Media Type\r\n"),
        "{invalid_signature:?}"
    );
    assert!(
        missing_media_before_body.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_media_before_body:?}"
    );
    assert!(
        unauthorized_media_upload.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{unauthorized_media_upload:?}"
    );
    let first_upload_body: serde_json::Value =
        serde_json::from_str(uploaded_media.split_once("\r\n\r\n").unwrap().1).unwrap();
    let second_upload_body: serde_json::Value =
        serde_json::from_str(uploaded_media_second.split_once("\r\n\r\n").unwrap().1).unwrap();
    let first_media_id = first_upload_body["media"][0]["id"].as_str().unwrap();
    let second_media_id = second_upload_body["media"][0]["id"].as_str().unwrap();
    let metadata_update = mutation_request(
        "PATCH",
        &format!("/api/v1/admin/media/{first_media_id}"),
        r#"{"alt_text":"updated alt"}"#,
    );
    let replacement_boundary = "VJMEDIAREPLACEMENTBOUNDARY";
    let replacement_body = format!(
        "--{replacement_boundary}\r\nContent-Disposition: form-data; name=\"alt_text\"\r\n\r\n  replacement alt  \r\n--{replacement_boundary}\r\nContent-Disposition: form-data; name=\"replacement_file\"; filename=\"replacement.png\"\r\nContent-Type: image/png\r\n\r\nPNGDATA-replaced-bytes\r\n--{replacement_boundary}--\r\n"
    ).into_bytes();
    let replacement_update = multipart_request(
        "PATCH",
        &format!("/api/v1/admin/media/{first_media_id}"),
        replacement_boundary,
        &replacement_body,
    );
    let bulk_update = mutation_request(
        "POST",
        "/api/v1/admin/media/bulk",
        &format!(
            r#"{{"operation":"update_alt_text","ids":[{second_media_id}],"alt_text":"bulk alt"}}"#
        ),
    );
    assert!(
        metadata_update.starts_with("HTTP/1.1 200 OK\r\n"),
        "{metadata_update:?}"
    );
    assert!(
        replacement_update.starts_with("HTTP/1.1 200 OK\r\n"),
        "{replacement_update:?}"
    );
    assert!(
        bulk_update.starts_with("HTTP/1.1 200 OK\r\n"),
        "{bulk_update:?}"
    );
    let first_created: serde_json::Value =
        serde_json::from_str(uploaded_media.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(first_created["media"][0]["id"], first_media_id);
    assert_eq!(first_created["media"][0]["original_name"], "sample.png");
    assert_eq!(first_created["media"][0]["mime_type"], "image/png");
    assert_eq!(first_created["media"][0]["size_bytes"], "22");
    assert_eq!(first_created["media"][0]["alt_text"], "uploaded image");
    assert_ne!(
        first_created["media"][0]["storage_path"], second_upload_body["media"][0]["storage_path"],
        "independent uploads use unique storage paths"
    );
    let replaced_media_body: serde_json::Value =
        serde_json::from_str(replacement_update.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(replaced_media_body["media"]["alt_text"], "replacement alt");
    assert_eq!(replaced_media_body["media"]["size_bytes"], "22");
    let first_storage_path = replaced_media_body["media"]["storage_path"]
        .as_str()
        .unwrap();
    let first_file = package.0.join(first_storage_path.trim_start_matches('/'));
    assert_eq!(fs::read(&first_file).unwrap(), b"PNGDATA-replaced-bytes");
    let direct_delete = mutation_request(
        "DELETE",
        &format!("/api/v1/admin/media/{first_media_id}"),
        "",
    );
    let bulk_delete = mutation_request(
        "POST",
        "/api/v1/admin/media/bulk",
        &format!(r#"{{"operation":"delete","ids":[{second_media_id}]}}"#),
    );
    if !direct_delete.starts_with("HTTP/1.1 200 OK\r\n") {
        let mut process = child.0.take().unwrap();
        let _ = process.kill();
        let output = process.wait_with_output().unwrap();
        panic!("{direct_delete:?}; server stderr: {}", String::from_utf8_lossy(&output.stderr));
    }
    assert!(
        bulk_delete.starts_with("HTTP/1.1 200 OK\r\n"),
        "{bulk_delete:?}"
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(direct_delete.split_once("\r\n\r\n").unwrap().1)
            .unwrap(),
        serde_json::json!({"ok":true,"id":first_media_id})
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(bulk_update.split_once("\r\n\r\n").unwrap().1)
            .unwrap()["updated"],
        "1"
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(bulk_delete.split_once("\r\n\r\n").unwrap().1)
            .unwrap()["deleted"],
        "1"
    );
    assert!(
        !first_file.exists(),
        "direct delete removes the stored file"
    );
    let admin_posts = admin_request("/api/v1/admin/posts");
    let admin_post = admin_request("/api/v1/admin/posts/4");
    let admin_pages = admin_request("/api/v1/admin/pages");
    let admin_page = admin_request("/api/v1/admin/pages/5");
    let admin_categories = admin_request("/api/v1/admin/categories");
    let admin_tags = admin_request("/api/v1/admin/tags");
    let admin_media = admin_request("/api/v1/admin/media");
    let admin_settings = admin_request("/api/v1/admin/settings");
    let admin_preview = admin_request("/api/v1/admin/media/8/preview");
    let rejected_settings_theme = mutation_request(
        "PATCH",
        "/api/v1/admin/settings",
        r#"{"site_title":"Site","public_theme":"unknown"}"#,
    );
    let rejected_settings_media = mutation_request(
        "PATCH",
        "/api/v1/admin/settings",
        r#"{"site_title":"Site","public_theme":"default","site_logo_media_id":"999"}"#,
    );
    let saved_settings = mutation_request(
        "PATCH",
        "/api/v1/admin/settings",
        r#"{"site_title":"  VJ Press  ","site_tagline":"Tagline","site_description":"Description","site_footer_text":"Footer","site_about_url":"/about","site_github_url":"https://github.com/vj","site_x_url":"@vj","site_logo_media_id":"8","site_favicon_media_id":"0","public_theme":"classic","author_display_name":"Editor","author_bio":"Bio","author_website_url":"https://example.test","author_github_url":"https://github.com/editor","author_x_url":"@editor","author_avatar_media_id":"8"}"#,
    );
    let unauthorized_body = r#"{"name":"No auth"}"#;
    let unauthorized_taxonomy_create = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        &format!(
            "POST /api/v1/admin/categories HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{unauthorized_body}",
            unauthorized_body.len()
        ),
    );
    let created_category = mutation_request(
        "POST",
        "/api/v1/admin/categories",
        r#"{"name":"Dev Ops","description":"operations"}"#,
    );
    let created_tag = mutation_request("POST", "/api/v1/admin/tags", r#"{"name":"Rust"}"#);
    let duplicate_taxonomy = mutation_request(
        "POST",
        "/api/v1/admin/categories",
        r#"{"name":"Different","slug":"dev-ops"}"#,
    );
    let failed_taxonomy_insert = mutation_request(
        "POST",
        "/api/v1/admin/categories",
        r#"{"name":"News","slug":"news-copy"}"#,
    );
    let missing_taxonomy_before_body =
        mutation_request("PATCH", "/api/v1/admin/tags/99999", "not-json");
    let invalid_taxonomy_body = mutation_request("POST", "/api/v1/admin/tags", r#"{"name":"   "}"#);
    let created_page = mutation_request(
        "POST",
        "/api/v1/admin/pages",
        r###"{"title":"  New page  ","slug":"new-page","excerpt":"Excerpt","body_source":"## HÉllo World!\n\nA\nB","status":"published","show_in_nav":"1","nav_order":"4","nav_label":"About us","cover_media_id":"0","seo_title":"SEO","seo_description":"Description"}"###,
    );
    let duplicate_page = mutation_request(
        "POST",
        "/api/v1/admin/pages",
        r#"{"title":"Duplicate","slug":"new-page"}"#,
    );
    let updated_page = mutation_request(
        "PATCH",
        "/api/v1/admin/pages/5",
        r#"{"title":"Updated About","slug":"updated-about","excerpt":"Updated excerpt","body_source":"Body line 1\nBody line 2","status":"draft","show_in_nav":"1","nav_order":"7","nav_label":"Updated","cover_media_id":"8","seo_title":"Updated SEO","seo_description":"Updated description"}"#,
    );
    let missing_page_before_body =
        mutation_request("PATCH", "/api/v1/admin/pages/99999", "not-json");
    let unauthorized_page = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        "POST /api/v1/admin/pages HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}",
    );
    if !created_page.starts_with("HTTP/1.1 201 Created\r\n") {
        let mut process = child.0.take().unwrap();
        let _ = process.kill();
        let output = process.wait_with_output().unwrap();
        panic!("{created_page:?}; server stderr: {}", String::from_utf8_lossy(&output.stderr));
    }
    assert!(
        duplicate_page.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{duplicate_page:?}"
    );
    assert!(
        updated_page.starts_with("HTTP/1.1 200 OK\r\n"),
        "{updated_page:?}"
    );
    assert!(
        missing_page_before_body.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_page_before_body:?}"
    );
    assert!(
        unauthorized_page.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{unauthorized_page:?}"
    );
    let created_page_body: serde_json::Value =
        serde_json::from_str(created_page.split_once("\r\n\r\n").unwrap().1).unwrap();
    let updated_page_body: serde_json::Value =
        serde_json::from_str(updated_page.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        created_page_body["page"]["id"],
        "6"
    );
    assert_eq!(created_page_body["page"]["slug"], "new-page");
    assert_eq!(created_page_body["page"]["status"], "published");
    assert!(created_page_body["page"]["updated_at"].as_str().is_some_and(|value| !value.is_empty()));
    assert_eq!(updated_page_body["page"]["id"], "5");
    assert_eq!(updated_page_body["page"]["slug"], "updated-about");
    assert_eq!(updated_page_body["page"]["status"], "draft");
    assert!(updated_page_body["page"]["updated_at"].as_str().is_some_and(|value| !value.is_empty()));
    let created_page_id = created_page_body["page"]["id"].as_str().unwrap();
    let trashed_page = mutation_request(
        "POST",
        &format!("/api/v1/admin/pages/{created_page_id}/trash"),
        &format!(r#"{{"expected_updated_at":"{}"}}"#, created_page_body["page"]["updated_at"].as_str().unwrap()),
    );
    let missing_deleted_page = mutation_request(
        "DELETE",
        &format!("/api/v1/admin/pages/{created_page_id}"),
        r#"{"expected_updated_at":"stale"}"#,
    );
    let created_post = mutation_request(
        "POST",
        "/api/v1/admin/posts",
        r###"{"title":"Hello & Good?","excerpt":" ","body_source":"# Intro\n\nA **bold** [link](https://example.test) ![alt](image.png)\n\n<!--more-->\nIgnore this","status":"published","published_at":"2026-09-28T10:00:00Z","cover_media_id":"8","category_ids":[20],"tag_ids":[11],"seo_title":"SEO"}"###,
    );
    let duplicate_post = mutation_request(
        "POST",
        "/api/v1/admin/posts",
        r#"{"title":"Duplicate","slug":"post","status":"draft"}"#,
    );
    let invalid_post_cover = mutation_request(
        "POST",
        "/api/v1/admin/posts",
        r#"{"title":"Invalid cover","slug":"invalid-cover","cover_media_id":"999"}"#,
    );
    let invalid_scheduled_post = mutation_request(
        "POST",
        "/api/v1/admin/posts",
        r#"{"title":"Invalid schedule","slug":"invalid-schedule","status":"scheduled"}"#,
    );
    let updated_post = mutation_request(
        "PATCH",
        "/api/v1/admin/posts/4",
        r###"{"title":"Updated post","slug":"updated-post","excerpt":"Updated excerpt","body_source":"## Updated body","status":"draft","cover_media_id":"0","category_ids":[21],"tag_ids":[],"seo_title":"Updated SEO"}"###,
    );
    let missing_post_before_body =
        mutation_request("PATCH", "/api/v1/admin/posts/99999", "not-json");
    if !trashed_page.starts_with("HTTP/1.1 200 OK\r\n") {
        let mut process = child.0.take().unwrap();
        let _ = process.kill();
        let output = process.wait_with_output().unwrap();
        panic!("{trashed_page:?}; server stderr: {}", String::from_utf8_lossy(&output.stderr));
    }
    assert!(
        missing_deleted_page.starts_with("HTTP/1.1 409 Conflict\r\n"),
        "{missing_deleted_page:?}"
    );
    assert!(
        created_post.starts_with("HTTP/1.1 201 Created\r\n"),
        "{created_post:?}"
    );
    assert!(
        updated_post.starts_with("HTTP/1.1 200 OK\r\n"),
        "{updated_post:?}"
    );
    assert!(
        missing_post_before_body.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_post_before_body:?}"
    );
    assert!(
        duplicate_post.starts_with("HTTP/1.1 409 Conflict\r\n"),
        "{duplicate_post:?}"
    );
    assert!(
        invalid_post_cover.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{invalid_post_cover:?}"
    );
    assert!(
        invalid_scheduled_post.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{invalid_scheduled_post:?}"
    );
    let invalid_post_cover_body: serde_json::Value =
        serde_json::from_str(invalid_post_cover.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        invalid_post_cover_body,
        serde_json::json!({"error":"validation_error","message":"Cover media id does not exist in the media library."})
    );
    let created_post_body: serde_json::Value =
        serde_json::from_str(created_post.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        created_post_body,
        serde_json::json!({"post":{"id":"5","slug":"hello-and-good","status":"published","updated_at":created_post_body["post"]["updated_at"]}})
    );
    let updated_post_body: serde_json::Value =
        serde_json::from_str(updated_post.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        updated_post_body,
        serde_json::json!({"post":{"id":"4","slug":"updated-post","status":"draft","updated_at":updated_post_body["post"]["updated_at"]}})
    );
    let created_post_id = created_post_body["post"]["id"].as_str().unwrap();
    assert!(
        created_category.starts_with("HTTP/1.1 201 Created\r\n"),
        "{created_category:?}"
    );
    assert!(
        created_tag.starts_with("HTTP/1.1 201 Created\r\n"),
        "{created_tag:?}"
    );
    let created_category_body: serde_json::Value =
        serde_json::from_str(created_category.split_once("\r\n\r\n").unwrap().1).unwrap();
    let created_tag_body: serde_json::Value =
        serde_json::from_str(created_tag.split_once("\r\n\r\n").unwrap().1).unwrap();
    let new_category_id = created_category_body["item"]["id"].as_str().unwrap();
    let new_tag_id = created_tag_body["item"]["id"].as_str().unwrap();
    let updated_category = mutation_request(
        "PATCH",
        &format!("/api/v1/admin/categories/{new_category_id}"),
        r#"{"name":"Developer Operations","description":"updated"}"#,
    );
    let deleted_category = mutation_request("DELETE", "/api/v1/admin/categories/20", "");
    let deleted_tag = mutation_request("DELETE", &format!("/api/v1/admin/tags/{new_tag_id}"), "");
    let missing_deleted_taxonomy = mutation_request("DELETE", "/api/v1/admin/categories/99999", "");
    let missing_admin_post = admin_request("/api/v1/admin/posts/not-a-number");
    let missing_admin_page = admin_request("/api/v1/admin/pages/999");
    let missing_admin_media = admin_request("/api/v1/admin/media/999/preview");
    let sqlite_runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .unwrap();
    let external_pool = sqlite_runtime
        .block_on(sqlx::SqlitePool::connect(&format!(
            "sqlite://{}",
            database_path.display()
        )))
        .unwrap();
    let updated_profile: (String, String, i64) = sqlite_runtime
        .block_on(
            sqlx::query_as("SELECT display_name, bio, avatar_media_id FROM users WHERE id = 1")
                .fetch_one(&external_pool),
        )
        .unwrap();
    let updated_page_row: (String, String, String, i64, i64, String) = sqlite_runtime
        .block_on(sqlx::query_as("SELECT title, slug, body_html, show_in_nav, nav_order, nav_label FROM pages WHERE id = 5")
            .fetch_one(&external_pool))
        .unwrap();
    assert_eq!(
        updated_page_row,
        (
            "Updated About".to_owned(),
            "updated-about".to_owned(),
            "<p>Body line 1<br>\nBody line 2</p>".to_owned(),
            1,
            7,
            "Updated".to_owned(),
        )
    );
    let updated_post_row: (String, String, String, Option<String>, String, i64, i64, i64) = sqlite_runtime
        .block_on(sqlx::query_as("SELECT title, slug, excerpt, published_at, status, cover_media_id, (SELECT COUNT(*) FROM post_categories WHERE post_id = 4), (SELECT COUNT(*) FROM post_tags WHERE post_id = 4) FROM posts WHERE id = 4")
            .fetch_one(&external_pool))
        .unwrap();
    assert_eq!(
        updated_post_row,
        (
            "Updated post".to_owned(),
            "updated-post".to_owned(),
            "Updated excerpt".to_owned(),
            None,
            "draft".to_owned(),
            0,
            1,
            0
        )
    );
    let created_revision: (String, String, i64, String) = sqlite_runtime
        .block_on(sqlx::query_as("SELECT category_ids_csv, tag_ids_csv, editor_user_id, editor_username FROM post_revisions WHERE post_id = 5")
            .fetch_one(&external_pool))
        .unwrap();
    assert_eq!(
        created_revision,
        ("20".to_owned(), "11".to_owned(), 1, "admin".to_owned())
    );
    let generated_content: (String, String) = sqlite_runtime
        .block_on(
            sqlx::query_as("SELECT excerpt, body_html FROM posts WHERE id = 5")
                .fetch_one(&external_pool),
        )
        .unwrap();
    assert_eq!(generated_content.0, "Intro A bold link alt");
    assert_eq!(
        generated_content.1,
        "<h1 id=\"intro\">Intro</h1><p>A <strong>bold</strong> <a href=\"https://example.test\" target=\"_blank\" rel=\"noreferrer\">link</a> <img src=\"image.png\" alt=\"alt\" loading=\"lazy\" decoding=\"async\"></p><p>Ignore this</p>"
    );
    let post_version = created_post_body["post"]["updated_at"].as_str().unwrap();
    let trashed_post = mutation_request(
        "POST",
        &format!("/api/v1/admin/posts/{created_post_id}/trash"),
        &format!(r#"{{"expected_updated_at":"{post_version}"}}"#),
    );
    let trashed_post_body: serde_json::Value = serde_json::from_str(trashed_post.split_once("\r\n\r\n").unwrap().1).unwrap();
    let deleted_post = mutation_request(
        "DELETE",
        &format!("/api/v1/admin/posts/{created_post_id}"),
        &format!(r#"{{"expected_updated_at":"{}"}}"#, trashed_post_body["post"]["updated_at"].as_str().unwrap()),
    );
    assert!(
        trashed_post.starts_with("HTTP/1.1 200 OK\r\n"),
        "{trashed_post:?}"
    );
    assert!(
        deleted_post.starts_with("HTTP/1.1 200 OK\r\n"),
        "{deleted_post:?}"
    );
    let deleted_post_count: i64 = sqlite_runtime
        .block_on(
            sqlx::query_scalar("SELECT COUNT(*) FROM posts WHERE id = 5").fetch_one(&external_pool),
        )
        .unwrap();
    let deleted_post_categories: i64 = sqlite_runtime
        .block_on(
            sqlx::query_scalar("SELECT COUNT(*) FROM post_categories WHERE post_id = 5")
                .fetch_one(&external_pool),
        )
        .unwrap();
    let deleted_post_tags: i64 = sqlite_runtime
        .block_on(
            sqlx::query_scalar("SELECT COUNT(*) FROM post_tags WHERE post_id = 5")
                .fetch_one(&external_pool),
        )
        .unwrap();
    assert_eq!(
        (
            deleted_post_count,
            deleted_post_categories,
            deleted_post_tags
        ),
        (0, 0, 0)
    );
    let detached_category_links: i64 = sqlite_runtime
        .block_on(
            sqlx::query_scalar("SELECT COUNT(*) FROM post_categories WHERE category_id = 20")
                .fetch_one(&external_pool),
        )
        .unwrap();
    sqlite_runtime
        .block_on(sqlx::query("DROP TABLE pages").execute(&external_pool))
        .unwrap();
    sqlite_runtime
        .block_on(sqlx::query("DROP TABLE site_settings").execute(&external_pool))
        .unwrap();
    sqlite_runtime
        .block_on(sqlx::query("DROP TABLE categories").execute(&external_pool))
        .unwrap();
    sqlite_runtime
        .block_on(sqlx::query("DROP TABLE tags").execute(&external_pool))
        .unwrap();
    let failed_admin_pages = admin_request("/api/v1/admin/pages");
    let failed_admin_settings = admin_request("/api/v1/admin/settings");
    let failed_taxonomy_create =
        mutation_request("POST", "/api/v1/admin/tags", r#"{"name":"Failure"}"#);
    sqlite_runtime.block_on(external_pool.close());
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        tag_response.starts_with("HTTP/1.1 200 OK\r\n")
            && tag_response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && tag_response.contains(r#"{"id":"11","name":"Alpha","slug":"alpha","description":"","public_post_count":"1"}"#)
            && tag_response.contains(r#"{"id":"10","name":"beta","slug":"beta","description":"","public_post_count":"1"}"#),
        "{tag_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        category_response.starts_with("HTTP/1.1 200 OK\r\n")
            && category_response.contains(r#"{"id":"20","name":"News","slug":"news","description":"Public category","public_post_count":"1"}"#),
        "{category_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        not_found_response.starts_with("HTTP/1.1 404 Not Found\r\n")
            && not_found_response.ends_with("not found"),
        "{not_found_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        auth_response.starts_with("HTTP/1.1 401 Unauthorized\r\n")
            && auth_response
                .ends_with(r#"{"error":"unauthorized","message":"Authentication required."}"#),
        "{auth_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        admin_response.starts_with("HTTP/1.1 401 Unauthorized\r\n")
            && admin_response
                .ends_with(r#"{"error":"unauthorized","message":"Authentication required."}"#),
        "{admin_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        unauthorized_taxonomy_create.starts_with("HTTP/1.1 401 Unauthorized\r\n"),
        "{unauthorized_taxonomy_create:?}"
    );
    assert!(
        rejected_settings_theme.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{rejected_settings_theme:?}"
    );
    assert!(
        rejected_settings_media.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{rejected_settings_media:?}"
    );
    assert!(
        saved_settings.starts_with("HTTP/1.1 200 OK\r\n"),
        "{saved_settings:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    let saved_settings_body: serde_json::Value =
        serde_json::from_str(saved_settings.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(saved_settings_body["settings"]["site_title"], "VJ Press");
    assert_eq!(saved_settings_body["settings"]["site_tagline"], "Tagline");
    assert_eq!(
        saved_settings_body["settings"]["site_logo_storage_path"],
        "media/logo.png"
    );
    assert_eq!(saved_settings_body["settings"]["public_theme"], "classic");
    assert_eq!(updated_profile, ("Editor".to_owned(), "Bio".to_owned(), 8));
    assert!(
        duplicate_taxonomy.starts_with("HTTP/1.1 409 Conflict\r\n"),
        "{duplicate_taxonomy:?}"
    );
    assert!(
        failed_taxonomy_insert.starts_with("HTTP/1.1 500 Internal Server Error\r\n"),
        "{failed_taxonomy_insert:?}"
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(
            failed_taxonomy_insert.split_once("\r\n\r\n").unwrap().1
        )
        .unwrap(),
        serde_json::json!({"error":"internal_error","message":"The taxonomy item could not be created."})
    );
    assert!(
        missing_taxonomy_before_body.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_taxonomy_before_body:?}"
    );
    assert!(
        invalid_taxonomy_body.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{invalid_taxonomy_body:?}"
    );
    for mutation_response in [&updated_category, &deleted_category, &deleted_tag] {
        assert!(
            mutation_response.starts_with("HTTP/1.1 200 OK\r\n"),
            "{mutation_response:?}"
        );
    }
    assert!(
        missing_deleted_taxonomy.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{missing_deleted_taxonomy:?}"
    );
    assert_eq!(
        created_category_body["item"],
        serde_json::json!({"id":new_category_id,"name":"Dev Ops","slug":"dev-ops","description":"operations"})
    );
    assert_eq!(
        created_tag_body["item"],
        serde_json::json!({"id":new_tag_id,"name":"Rust","slug":"rust","description":""})
    );
    let updated_category_body: serde_json::Value =
        serde_json::from_str(updated_category.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        updated_category_body["item"],
        serde_json::json!({"id":new_category_id,"name":"Developer Operations","slug":"developer-operations","description":"updated"})
    );
    assert_eq!(
        detached_category_links, 0,
        "deleting a category must detach its post links"
    );
    assert!(
        failed_taxonomy_create.starts_with("HTTP/1.1 500 Internal Server Error\r\n"),
        "{failed_taxonomy_create:?}"
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(
            failed_taxonomy_create.split_once("\r\n\r\n").unwrap().1
        )
        .unwrap(),
        serde_json::json!({"error":"internal_error","message":"The taxonomy item could not be created."})
    );
    for (name, response) in [
        ("posts", &admin_posts), ("post", &admin_post), ("pages", &admin_pages), ("page", &admin_page),
        ("categories", &admin_categories), ("tags", &admin_tags), ("media", &admin_media),
        ("settings", &admin_settings), ("preview", &admin_preview),
    ] { assert!(response.starts_with("HTTP/1.1 200 OK\r\n"), "{name}: {response:?}"); }
    let post_list: serde_json::Value =
        serde_json::from_str(admin_posts.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(
        post_list["items"][0],
        serde_json::json!({
            "id":"4","title":"Post","slug":"post","status":"draft","updated_at":"2026-02-02 00:00:00",
            "accepting_comments":"0","review_state":"","author_id":"3","author_name":"Writer","is_private":"0"
        })
    );
    let post_detail: serde_json::Value =
        serde_json::from_str(admin_post.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(post_detail["post"]["id"], post_list["items"][0]["id"]);
    assert_eq!(post_detail["post"]["slug"], post_list["items"][0]["slug"]);
    let page_list: serde_json::Value =
        serde_json::from_str(admin_pages.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(page_list["items"][0]["id"], "5");
    let page_detail: serde_json::Value =
        serde_json::from_str(admin_page.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(page_detail["page"]["id"], page_list["items"][0]["id"]);
    assert_eq!(page_detail["page"]["slug"], page_list["items"][0]["slug"]);
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(
            admin_categories.split_once("\r\n\r\n").unwrap().1
        )
        .unwrap()["items"][0],
        serde_json::json!({"id":"20","name":"News","slug":"news","description":"Public category"})
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(admin_tags.split_once("\r\n\r\n").unwrap().1)
            .unwrap()["items"][0],
        serde_json::json!({"id":"11","name":"Alpha","slug":"alpha","description":""})
    );
    assert_eq!(
        serde_json::from_str::<serde_json::Value>(admin_media.split_once("\r\n\r\n").unwrap().1)
            .unwrap()["items"][0],
        serde_json::json!({"id":"8","storage_path":"media/logo.png","original_name":"logo.png","mime_type":"image/png","size_bytes":"23","alt_text":"site logo","caption":"","storage_provider":"local","created_at":"2026-01-01 00:00:00"})
    );
    let settings: serde_json::Value =
        serde_json::from_str(admin_settings.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(settings["settings"]["site_title"], "Test site");
    assert_eq!(
        settings["settings"]["site_logo_storage_path"],
        "media/logo.png"
    );
    let preview: serde_json::Value =
        serde_json::from_str(admin_preview.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(preview["preview_url"], "media/logo.png");
    assert_eq!(preview["preview_kind"], "image/png");
    for (response, error_body) in [
        (
            &missing_admin_post,
            r#"{"error":"not_found","message":"Post not found."}"#,
        ),
        (
            &missing_admin_page,
            r#"{"error":"not_found","message":"Page not found."}"#,
        ),
        (
            &missing_admin_media,
            r#"{"error":"not_found","message":"Media not found."}"#,
        ),
    ] {
        assert!(
            response.starts_with("HTTP/1.1 404 Not Found\r\n"),
            "{response:?}"
        );
        let body: serde_json::Value =
            serde_json::from_str(response.split_once("\r\n\r\n").unwrap().1).unwrap();
        assert_eq!(
            body,
            serde_json::from_str::<serde_json::Value>(error_body).unwrap()
        );
    }
    assert!(failed_admin_pages.starts_with("HTTP/1.1 500 Internal Server Error\r\n"), "{failed_admin_pages:?}");
    let failed_pages: serde_json::Value =
        serde_json::from_str(failed_admin_pages.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(failed_pages["error"], "internal_error");
    assert!(
        failed_admin_settings.starts_with("HTTP/1.1 200 OK\r\n"),
        "{failed_admin_settings:?}"
    );
    let failed_settings: serde_json::Value =
        serde_json::from_str(failed_admin_settings.split_once("\r\n\r\n").unwrap().1).unwrap();
    assert_eq!(failed_settings["settings"]["site_title"], "VJ Blog");
    assert_eq!(failed_settings["settings"]["site_logo_media_id"], "0");
}

#[test]
fn ordinary_run_starts_the_vjblog_product_entry_through_the_replacement_router() {
    crate::isolate_test!(
        ordinary_run_starts_the_vjblog_product_entry_through_the_replacement_router,
        __isolated_body_ordinary_run_starts_the_vjblog_product_entry_through_the_replacement_router
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_starts_the_vjblog_product_entry_through_the_replacement_router() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let repository_root = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap();
    let data_dir = package.0.join("data");
    fs::create_dir_all(&data_dir).unwrap();
    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .unwrap();
    let database_path = data_dir.join("vjblog.db");
    let pool = runtime
        .block_on(
            sqlx::sqlite::SqlitePoolOptions::new().connect_with(
                sqlx::sqlite::SqliteConnectOptions::new()
                    .filename(&database_path)
                    .create_if_missing(true),
            ),
        )
        .unwrap();
    for statement in [
        "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, role TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '')",
        "CREATE TABLE posts (id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL DEFAULT '', status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL DEFAULT '', updated_at TEXT NOT NULL DEFAULT '', is_private INTEGER NOT NULL DEFAULT 0, author_id INTEGER, cover_media_id INTEGER)",
        "CREATE TABLE pages (id INTEGER PRIMARY KEY, status TEXT NOT NULL DEFAULT '', is_private INTEGER NOT NULL DEFAULT 0, nav_parent_id INTEGER, show_in_nav INTEGER NOT NULL DEFAULT 0, title TEXT NOT NULL DEFAULT '', slug TEXT NOT NULL DEFAULT '', nav_label TEXT NOT NULL DEFAULT '', nav_order INTEGER NOT NULL DEFAULT 0)",
        "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
        "CREATE TABLE vjblog_schema_migrations (id INTEGER PRIMARY KEY, version INTEGER NOT NULL)",
        "CREATE TABLE working_copies (id INTEGER PRIMARY KEY)",
        "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY)",
        "CREATE TABLE media_storage (media_id INTEGER PRIMARY KEY)",
        "CREATE TABLE media_plugin_settings (id INTEGER PRIMARY KEY)",
        "CREATE TABLE media_upload_reservations (object_key TEXT PRIMARY KEY)",
        "CREATE TABLE admin_list_preferences (user_id INTEGER PRIMARY KEY)",
        "CREATE TABLE post_revisions (id INTEGER PRIMARY KEY, previous_status TEXT)",
        "CREATE TABLE page_revisions (id INTEGER PRIMARY KEY, previous_status TEXT)",
        "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL DEFAULT '', alt_text TEXT NOT NULL DEFAULT '', mime_type TEXT NOT NULL DEFAULT '', intrinsic_width INTEGER, caption TEXT)",
        "CREATE TABLE markdown_templates (id INTEGER PRIMARY KEY AUTOINCREMENT)",
        "CREATE TABLE post_reviews (post_id INTEGER PRIMARY KEY, return_note TEXT)",
        "CREATE TABLE post_review_history (id INTEGER PRIMARY KEY)",
        "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY)",
        "CREATE TABLE wxr_attachment_upload_claims (prefix TEXT PRIMARY KEY)",
        "CREATE TABLE media_upload_history (id INTEGER PRIMARY KEY)",
        "CREATE TABLE permalink_redirects (path TEXT PRIMARY KEY)",
        "CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL, slug TEXT NOT NULL, description TEXT NOT NULL DEFAULT '')",
        "CREATE TABLE post_categories (post_id INTEGER NOT NULL, category_id INTEGER NOT NULL, PRIMARY KEY (post_id, category_id))",
    ] {
        runtime
            .block_on(sqlx::query(statement).execute(&pool))
            .unwrap_or_else(|error| panic!("create VJBlog route fixture schema: {error}"));
    }
    runtime
        .block_on(async {
            sqlx::query("INSERT INTO users (id, username, role) VALUES (1, 'admin', 'admin')")
                .execute(&pool)
                .await?;
            sqlx::query("INSERT INTO site_settings (key, value) VALUES ('site_title', 'VJ Blog')")
                .execute(&pool)
                .await?;
            sqlx::query("INSERT INTO vjblog_schema_migrations (id, version) VALUES (1, 1)")
                .execute(&pool)
                .await?;
            sqlx::query("INSERT INTO categories (id, name, slug, description) VALUES (1, 'General', 'general', 'Default category for seeded content')")
                .execute(&pool)
                .await?;
            sqlx::query("INSERT INTO posts (id, title, slug, excerpt, status, published_at, created_at) VALUES (1, 'Hello VJ Blog', 'hello-vj-blog', '', 'published', CURRENT_TIMESTAMP, CURRENT_TIMESTAMP)")
                .execute(&pool)
                .await?;
            sqlx::query("INSERT INTO post_categories (post_id, category_id) VALUES (1, 1)")
                .execute(&pool)
                .await?;
            Ok::<(), sqlx::Error>(())
        })
        .unwrap();
    runtime.block_on(pool.close());

    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(repository_root.join("vjblog/api.vj"))
            .current_dir(repository_root)
            .envs(
                std::env::vars()
                    .filter(|(name, _)| !name.starts_with("VJ_") && !name.starts_with("VJBLOG_")),
            )
            .env("VJ_ENV", "development")
            .env("VJBLOG_ROOT", &package.0)
            .env("VJBLOG_PORT", port.to_string())
            .env("VJBLOG_CORS_ORIGIN", "https://blog.example.com")
            .env("VJBLOG_RATE_LIMIT_ENABLED", "1")
            .env("VJBLOG_RATE_LIMIT_MAX_REQUESTS", "5")
            .env("VJBLOG_JWT_ALLOW_EPHEMERAL", "1")
            .env("VJ_RUN_CACHE", package.0.join("api-cache"))
            .env_remove("VJBLOG_JWT_PRIVATE_KEY_HEX")
            .env_remove("VJBLOG_JWT_PUBLIC_KEY_HEX")
            .stdout(std::process::Stdio::piped())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(60);
    let health = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "ordinary VJBlog entry exited before readiness ({status}): stdout: {}; stderr: {}",
                String::from_utf8_lossy(&output.stdout),
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => {
                let response = send_http_request(stream, b"GET /health");
                if response.starts_with("HTTP/1.1 200 OK\r\n") {
                    break response;
                }
                if Instant::now() >= deadline {
                    panic!("ordinary VJBlog entry did not become healthy: {response:?}");
                }
            }
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(20)),
            Err(error) => {
                let mut process = child.0.take().unwrap();
                let _ = process.kill();
                let output = process.wait_with_output().unwrap();
                panic!(
                    "ordinary VJBlog entry did not listen: {error}; stdout: {}; stderr: {}",
                    String::from_utf8_lossy(&output.stdout),
                    String::from_utf8_lossy(&output.stderr)
                );
            }
        }
    };
    let categories = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/categories",
    );
    let allowed_origin = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        "GET /health HTTP/1.1\r\nHost: localhost\r\nOrigin: https://blog.example.com\r\nX-Request-ID: product-test-42\r\nConnection: close\r\n\r\n",
    );
    let denied_origin = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        "GET /health HTTP/1.1\r\nHost: localhost\r\nOrigin: https://attacker.example\r\nConnection: close\r\n\r\n",
    );
    let preflight = send_http_exchange(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        "OPTIONS /api/categories HTTP/1.1\r\nHost: localhost\r\nOrigin: https://blog.example.com\r\nConnection: close\r\n\r\n",
    );
    let sixth_request = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /health",
    );
    let rate_limited = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /health",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(health.contains(r#""schema_ready":true"#), "{health:?}");
    for header in [
        "x-content-type-options: nosniff",
        "x-frame-options: sameorigin",
        "referrer-policy: strict-origin-when-cross-origin",
        "x-request-id:",
    ] {
        assert!(health.to_ascii_lowercase().contains(header), "{health:?}");
    }
    assert!(
        allowed_origin.starts_with("HTTP/1.1 200 OK\r\n")
            && allowed_origin
                .to_ascii_lowercase()
                .contains("x-request-id: product-test-42")
            && allowed_origin
                .to_ascii_lowercase()
                .contains("access-control-allow-origin: https://blog.example.com"),
        "{allowed_origin:?}"
    );
    assert!(
        denied_origin.starts_with("HTTP/1.1 403 Forbidden\r\n")
            && denied_origin.contains("origin_not_allowed"),
        "{denied_origin:?}"
    );
    assert!(
        preflight.starts_with("HTTP/1.1 204 No Content\r\n")
            && preflight
                .to_ascii_lowercase()
                .contains("access-control-allow-methods:"),
        "{preflight:?}"
    );
    assert!(
        sixth_request.starts_with("HTTP/1.1 200 OK\r\n"),
        "{sixth_request:?}"
    );
    assert!(
        rate_limited.starts_with("HTTP/1.1 429 Too Many Requests\r\n")
            && rate_limited.to_ascii_lowercase().contains("retry-after:")
            && rate_limited.contains("rate_limited"),
        "{rate_limited:?}"
    );
    assert!(
        categories.starts_with("HTTP/1.1 200 OK\r\n")
            && categories.ends_with(
                r#"{"items":[{"id":"1","name":"General","slug":"general","description":"Default category for seeded content","public_post_count":"1"}],"page":"1","page_size":"10","total_items":"1","total_pages":"1"}"#
            ),
        "{categories:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_serves_vjblog_public_archive_routes_with_node_equivalent_json() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_archive_routes_with_node_equivalent_json,
        __isolated_body_ordinary_run_serves_vjblog_public_archive_routes_with_node_equivalent_json
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_archive_routes_with_node_equivalent_json() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("archive.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import archive from "vjblog/src/api/publicArchiveRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER, is_private INTEGER NOT NULL DEFAULT 0, cover_media_id INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL DEFAULT '', mime_type TEXT NOT NULL DEFAULT '', intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO posts(id, status, published_at, created_at, title, slug, excerpt, author_id) VALUES (1, 'published', '2025-03-20 12:00:00', '2025-03-20 12:00:00', 'March A', 'march-a', 'A', 1), (2, 'scheduled', '2025-03-10 12:00:00', '2025-03-10 12:00:00', 'March B', 'march-b', 'B', 1), (3, 'draft', NULL, '2025-03-05 12:00:00', 'Draft', 'draft', 'D', 1), (4, 'scheduled', '2999-01-01 00:00:00', '2025-03-01 12:00:00', 'Future', 'future', 'F', 1), (5, 'published', NULL, '2025-02-15 12:00:00', 'February', 'february', 'E', 1), (6, 'published', NULL, '2024-12-31 12:00:00', 'Last Year', 'last-year', 'Y', 1)", [])
    let _ = await db.execute(database, "INSERT INTO posts(id, status, published_at, created_at, title, slug, excerpt, author_id, is_private) VALUES (7, 'published', '2025-03-25 12:00:00', '2025-03-25 12:00:00', 'Private', 'private', 'Hidden', 1, 1), (8, 'published', '2025-02-20 12:00:00', '2025-02-20 12:00:00', 'Trashed', 'trashed', 'Hidden', 1, 0)", [])
    let _ = await db.execute(database, "INSERT INTO post_trash VALUES (8, 'published')", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, archive.publicArchiveRoutes(database))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let index_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public archive process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/archive"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public archive listener did not become ready: {error}"),
        }
    };
    let year_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/archive/2025?page=99",
    );
    let trimmed_year_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/archive/%202025%20?page=1",
    );
    let month_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/archive/2025/3?page=1",
    );
    let invalid_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/archive/2025/13",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let headers_ok = |response: &str, status: &str| {
        response.starts_with(status)
            && response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
    };
    let expected_index = r#"{"items":[{"year":"2025","month":"03","post_count":"2","label":"2025-03"},{"year":"2025","month":"02","post_count":"1","label":"2025-02"},{"year":"2024","month":"12","post_count":"1","label":"2024-12"}],"page":"1","page_size":"10","total_items":"3","total_pages":"1"}"#;
    let expected_posts = r#"[{"id":"1","title":"March A","slug":"march-a","excerpt":"A","published_at":"2025-03-20 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","cover_intrinsic_width":""},{"id":"2","title":"March B","slug":"march-b","excerpt":"B","published_at":"2025-03-10 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","cover_intrinsic_width":""},{"id":"5","title":"February","slug":"february","excerpt":"E","published_at":"2025-02-15 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","cover_intrinsic_width":""}]"#;
    assert!(
        headers_ok(&index_response, "HTTP/1.1 200 OK\r\n")
            && index_response.ends_with(expected_index),
        "{index_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        headers_ok(&year_response, "HTTP/1.1 200 OK\r\n")
            && year_response.ends_with(&format!("{{\"items\":{expected_posts},\"page\":\"1\",\"page_size\":\"10\",\"total_items\":\"3\",\"total_pages\":\"1\",\"year\":\"2025\",\"month\":\"\"}}")),
        "{year_response:?}"
    );
    assert!(
        headers_ok(&trimmed_year_response, "HTTP/1.1 200 OK\r\n")
            && trimmed_year_response.ends_with(&format!("{{\"items\":{expected_posts},\"page\":\"1\",\"page_size\":\"10\",\"total_items\":\"3\",\"total_pages\":\"1\",\"year\":\"2025\",\"month\":\"\"}}")),
        "{trimmed_year_response:?}"
    );
    let expected_month_posts = r#"[{"id":"1","title":"March A","slug":"march-a","excerpt":"A","published_at":"2025-03-20 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","cover_intrinsic_width":""},{"id":"2","title":"March B","slug":"march-b","excerpt":"B","published_at":"2025-03-10 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","cover_intrinsic_width":""}]"#;
    assert!(
        headers_ok(&month_response, "HTTP/1.1 200 OK\r\n")
            && month_response.ends_with(&format!("{{\"items\":{expected_month_posts},\"page\":\"1\",\"page_size\":\"10\",\"total_items\":\"2\",\"total_pages\":\"1\",\"year\":\"2025\",\"month\":\"03\"}}")),
        "{month_response:?}"
    );
    assert!(
        headers_ok(&invalid_response, "HTTP/1.1 400 Bad Request\r\n")
            && invalid_response.ends_with(
                r#"{"error":"invalid_archive","message":"Archive year or month is invalid."}"#
            ),
        "{invalid_response:?}"
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[test]
fn ordinary_run_serves_vjblog_public_feed_with_node_equivalent_json() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_feed_with_node_equivalent_json,
        __isolated_body_ordinary_run_serves_vjblog_public_feed_with_node_equivalent_json
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_feed_with_node_equivalent_json() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("feed.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import feed from "vjblog/src/api/publicFeedRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL, intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, slug TEXT NOT NULL, status TEXT NOT NULL, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO media(id, storage_path, alt_text, mime_type) VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp')", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('site_title', 'Example Site'), ('site_tagline', 'Fallback tagline'), ('site_description', 'Primary description')", [])
    let _ = await db.execute(database, "INSERT INTO posts(id, status, published_at, created_at, title, slug, excerpt, author_id, cover_media_id, updated_at) VALUES (1, 'published', '2025-03-20 12:00:00', '2025-03-20 12:00:00', 'March A', 'march-a', 'A', 1, 7, '2025-03-21 12:00:00'), (2, 'scheduled', '2025-03-10 12:00:00', '2025-03-10 12:00:00', 'March B', 'march-b', 'B', 1, NULL, '2025-03-11 12:00:00'), (3, 'draft', NULL, '2025-03-05 12:00:00', 'Draft', 'draft', 'D', 1, NULL, '2025-03-06 12:00:00'), (4, 'scheduled', '2999-01-01 00:00:00', '2025-03-01 12:00:00', 'Future', 'future', 'F', 1, NULL, '2025-03-02 12:00:00')", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, feed.publicFeedRoutes(database, false))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public feed process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/feed"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public feed listener did not become ready: {error}"),
        }
    };
    let metadata_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/metadata",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let expected = r#"{"site_title":"Example Site","site_description":"Primary description","limit":"20","items":[{"id":"1","title":"March A","slug":"march-a","excerpt":"A","published_at":"2025-03-20 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"7","cover_storage_path":"uploads/cover.webp","cover_alt_text":"Cover text","cover_mime_type":"image/webp","updated_at":"2025-03-21 12:00:00","cover_intrinsic_width":""},{"id":"2","title":"March B","slug":"march-b","excerpt":"B","published_at":"2025-03-10 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-11 12:00:00","cover_intrinsic_width":""}]}"#;
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && response.ends_with(expected),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        metadata_response.starts_with("HTTP/1.1 200 OK\r\n")
            && metadata_response.ends_with(r#"{"site_title":"Example Site","site_tagline":"Fallback tagline","site_description":"Primary description","site_about_url":"","site_github_url":"","site_x_url":"","site_footer_text":"","site_logo_storage_path":"","site_logo_alt_text":"","site_favicon_storage_path":"","home_page_slug":"","public_theme":"default"}"#),
        "{metadata_response:?}"
    );
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_backend_serves_vjblog_public_feed_with_node_equivalent_json() {
    crate::isolate_test!(
        native_backend_serves_vjblog_public_feed_with_node_equivalent_json,
        __isolated_body_native_backend_serves_vjblog_public_feed_with_node_equivalent_json
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_backend_serves_vjblog_public_feed_with_node_equivalent_json() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("feed.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import feed from "vjblog/src/api/publicFeedRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL, intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, slug TEXT NOT NULL, status TEXT NOT NULL, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO media(id, storage_path, alt_text, mime_type) VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp')", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('site_title', 'Example Site'), ('site_tagline', 'Fallback tagline'), ('site_description', 'Primary description')", [])
    let _ = await db.execute(database, "INSERT INTO posts(id, status, published_at, created_at, title, slug, excerpt, author_id, cover_media_id, updated_at) VALUES (1, 'published', '2025-03-20 12:00:00', '2025-03-20 12:00:00', 'March A', 'march-a', 'A', 1, 7, '2025-03-21 12:00:00'), (2, 'scheduled', '2025-03-10 12:00:00', '2025-03-10 12:00:00', 'March B', 'march-b', 'B', 1, NULL, '2025-03-11 12:00:00'), (3, 'draft', NULL, '2025-03-05 12:00:00', 'Draft', 'draft', 'D', 1, NULL, '2025-03-06 12:00:00'), (4, 'scheduled', '2999-01-01 00:00:00', '2025-03-01 12:00:00', 'Future', 'future', 'F', 1, NULL, '2025-03-02 12:00:00')", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, feed.publicFeedRoutes(database, false))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "native VJBlog public feed process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/feed"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public feed listener did not become ready: {error}"),
        }
    };
    let metadata_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/metadata",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let expected = r#"{"site_title":"Example Site","site_description":"Primary description","limit":"20","items":[{"id":"1","title":"March A","slug":"march-a","excerpt":"A","published_at":"2025-03-20 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"7","cover_storage_path":"uploads/cover.webp","cover_alt_text":"Cover text","cover_mime_type":"image/webp","updated_at":"2025-03-21 12:00:00","cover_intrinsic_width":""},{"id":"2","title":"March B","slug":"march-b","excerpt":"B","published_at":"2025-03-10 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-11 12:00:00","cover_intrinsic_width":""}]}"#;
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && response.ends_with(expected),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        metadata_response.starts_with("HTTP/1.1 200 OK\r\n")
            && metadata_response.ends_with(r#"{"site_title":"Example Site","site_tagline":"Fallback tagline","site_description":"Primary description","site_about_url":"","site_github_url":"","site_x_url":"","site_footer_text":"","site_logo_storage_path":"","site_logo_alt_text":"","site_favicon_storage_path":"","home_page_slug":"","public_theme":"default"}"#),
        "{metadata_response:?}"
    );
}

#[cfg(feature = "solution-native-baseline")]
#[test]
fn native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows() {
    crate::isolate_test!(
        native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows,
        __isolated_body_native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows
    );
}

#[cfg(feature = "solution-native-baseline")]
#[allow(dead_code)]
fn __isolated_body_native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("feed.sqlite");
    let workspace_source = TemporaryWorkspaceSource::new(&format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import feed from "vjblog/src/api/publicFeedRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, slug TEXT NOT NULL, title TEXT NOT NULL, status TEXT NOT NULL, is_private INTEGER NOT NULL DEFAULT 0, show_in_nav INTEGER NOT NULL DEFAULT 0, nav_parent_id INTEGER, nav_order INTEGER, nav_label TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('site_title', 'Native Feed'), ('site_tagline', 'Native tagline'), ('site_description', 'Native description')", [])
    let _ = await db.execute(database, "INSERT INTO pages VALUES (1, 'home', 'Home', 'published', 0, 1, NULL, NULL, '')", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, feed.publicFeedRoutes(database, false))
}}
"#,
        database_path.display(),
        port
    ));
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(10);
    let response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "native VJBlog public feed process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/metadata"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("native VJBlog feed listener did not become ready: {error}"),
        }
    };
    let navigation_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/navigation",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        database_path.exists(),
        "native route did not open its own database"
    );
    assert!(
        response.starts_with("HTTP/1.1 200 OK\r\n")
            && response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && response.ends_with(
                r#"{"site_title":"Native Feed","site_tagline":"Native tagline","site_description":"Native description","site_about_url":"","site_github_url":"","site_x_url":"","site_footer_text":"","site_logo_storage_path":"","site_logo_alt_text":"","site_favicon_storage_path":"","home_page_slug":"","public_theme":"default"}"#
            ),
        "{response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        navigation_response.starts_with("HTTP/1.1 200 OK\r\n")
            && navigation_response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && navigation_response
                .ends_with(r#"{"items":[{"slug":"home","label":"Home","order":""}]}"#),
        "{navigation_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_serves_vjblog_public_post_list_with_node_equivalent_pagination() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_post_list_with_node_equivalent_pagination,
        __isolated_body_ordinary_run_serves_vjblog_public_post_list_with_node_equivalent_pagination
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_post_list_with_node_equivalent_pagination() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("posts.sqlite");
    let post_rows = (1..=12)
        .map(|id| {
            let date = format!("2025-03-{id:02} 12:00:00");
            let cover_id = if id == 12 { "7" } else { "NULL" };
            format!(
                "({id}, 'published', '{date}', '{date}', 'Post {id}', 'post-{id}', 'Excerpt {id}', 1, {cover_id}, '{date}', 0)"
            )
        })
        .collect::<Vec<_>>()
        .join(", ");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import posts from "vjblog/src/api/publicPostListRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL, intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO media VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp', NULL)", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES {post_rows}, (13, 'draft', NULL, '2025-03-13 12:00:00', 'Draft', 'draft', 'Hidden', 1, NULL, '2025-03-13 12:00:00', 0), (14, 'scheduled', '2999-01-01 00:00:00', '2025-03-14 12:00:00', 'Future', 'future', 'Hidden', 1, NULL, '2025-03-14 12:00:00', 0)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, posts.publicPostListRoutes(database, false, false))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let clamped_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public posts process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/posts?page=999&limit=5"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public posts listener did not become ready: {error}"),
        }
    };
    let duplicate_query_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/posts?page=2&page=3&limit=5",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let page_items = r#"[{"id":"2","title":"Post 2","slug":"post-2","excerpt":"Excerpt 2","published_at":"2025-03-02 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-02 12:00:00","cover_intrinsic_width":""},{"id":"1","title":"Post 1","slug":"post-1","excerpt":"Excerpt 1","published_at":"2025-03-01 12:00:00","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-01 12:00:00","cover_intrinsic_width":""}]"#;
    let expected_page = format!(
        "{{\"items\":{page_items},\"page\":\"3\",\"page_size\":\"5\",\"total_items\":\"12\",\"total_pages\":\"3\"}}"
    );
    assert!(
        clamped_response.starts_with("HTTP/1.1 200 OK\r\n")
            && clamped_response
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && clamped_response.ends_with(&expected_page),
        "{clamped_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        duplicate_query_response.starts_with("HTTP/1.1 200 OK\r\n")
            && duplicate_query_response.ends_with(
                "\"page\":\"1\",\"page_size\":\"5\",\"total_items\":\"12\",\"total_pages\":\"3\"}"
            ),
        "{duplicate_query_response:?}"
    );
}

#[test]
fn ordinary_run_serves_vjblog_public_post_and_page_details() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_post_and_page_details,
        __isolated_body_ordinary_run_serves_vjblog_public_post_and_page_details
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_post_and_page_details() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("details.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import details from "vjblog/src/api/publicDetailRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT, original_name TEXT, size_bytes INTEGER, caption TEXT, intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT, published_at TEXT, created_at TEXT, title TEXT, slug TEXT, excerpt TEXT, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, body_html TEXT, seo_title TEXT, seo_description TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, body_html TEXT, show_in_nav INTEGER, nav_order INTEGER, nav_label TEXT, cover_media_id INTEGER, seo_title TEXT, seo_description TEXT, created_at TEXT, updated_at TEXT, status TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY, previous_status TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT, slug TEXT, description TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT, slug TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE post_categories (category_id INTEGER, post_id INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE post_tags (tag_id INTEGER, post_id INTEGER)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO media VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp', 'cover.webp', 1234, 'Cover caption', 640)", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'published', NULL, '2025-03-01', 'Hello', 'hello', 'Excerpt', 1, 7, '2025-03-02', '<p>Body</p>', 'Post SEO', 'Post SEO description', 0)", [])
    let _ = await db.execute(database, "INSERT INTO pages VALUES (2, 'About', 'about', 'About excerpt', '<p>About body</p>', 1, 2, 'About us', 7, 'SEO title', 'SEO description', '2025-02-01', '2025-02-02', 'published', 0)", [])
    let _ = await db.execute(database, "INSERT INTO categories VALUES (20, 'News', 'news', 'Public category')", [])
    let _ = await db.execute(database, "INSERT INTO tags VALUES (10, 'VJ', 'vj')", [])
    let _ = await db.execute(database, "INSERT INTO post_categories VALUES (20, 1)", [])
    let _ = await db.execute(database, "INSERT INTO post_tags VALUES (10, 1)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, details.publicDetailRoutes(database))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let post_response = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public detail process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /api/posts/hello"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public detail listener did not become ready: {error}"),
        }
    };
    let page_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/pages/about",
    );
    let missing_response = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/posts/missing",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        post_response.starts_with("HTTP/1.1 200 OK\r\n")
            && post_response.to_ascii_lowercase().contains("content-type: application/json; charset=utf-8")
            && post_response.ends_with(r#"{"post":{"id":"1","title":"Hello","slug":"hello","excerpt":"Excerpt","published_at":"2025-03-01","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"7","cover_storage_path":"uploads/cover.webp","cover_alt_text":"Cover text","cover_mime_type":"image/webp","updated_at":"2025-03-02","body_html":"<p>Body</p>","body_page":"1","body_total_pages":"1","created_at":"2025-03-01","cover_original_name":"cover.webp","cover_size_bytes":"1234","seo_title":"Post SEO","seo_description":"Post SEO description","cover_caption":"Cover caption","cover_intrinsic_width":"640","body_image_widths":{},"categories":[{"id":"20","name":"News","slug":"news","description":"Public category"}],"tags":[{"id":"10","name":"VJ","slug":"vj","description":""}]}}"#),
        "{post_response:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        page_response.starts_with("HTTP/1.1 200 OK\r\n")
            && page_response.ends_with(r#"{"page":{"id":"2","title":"About","slug":"about","excerpt":"About excerpt","body_html":"<p>About body</p>","body_page":"1","body_total_pages":"1","show_in_nav":"1","nav_order":"2","nav_label":"About us","cover_media_id":"7","cover_storage_path":"uploads/cover.webp","cover_alt_text":"Cover text","cover_mime_type":"image/webp","seo_title":"SEO title","seo_description":"SEO description","created_at":"2025-02-01","updated_at":"2025-02-02","cover_caption":"Cover caption","cover_intrinsic_width":"640","body_image_widths":{}}}"#),
        "{page_response:?}"
    );
    assert!(
        missing_response.starts_with("HTTP/1.1 404 Not Found\r\n")
            && missing_response.ends_with(r#"{"error":"not_found","message":"Post not found."}"#),
        "{missing_response:?}"
    );
}

#[test]
fn ordinary_run_serves_vjblog_sitemap_with_public_entries_only() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_sitemap_with_public_entries_only,
        __isolated_body_ordinary_run_serves_vjblog_sitemap_with_public_entries_only
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_sitemap_with_public_entries_only() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("sitemap.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import discovery from "vjblog/src/api/publicDiscoveryRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, slug TEXT NOT NULL, updated_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, status TEXT NOT NULL, is_private INTEGER NOT NULL DEFAULT 0, slug TEXT NOT NULL, updated_at TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE categories (id INTEGER PRIMARY KEY, slug TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE tags (id INTEGER PRIMARY KEY, slug TEXT NOT NULL)", [])
    let _ = await db.execute(database, "CREATE TABLE post_categories (category_id INTEGER, post_id INTEGER)", [])
    let _ = await db.execute(database, "CREATE TABLE post_tags (tag_id INTEGER, post_id INTEGER)", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'published', '2025-03-01', '2025-03-01', 'hello-world', '2025-03-02', 0), (2, 'draft', NULL, '2025-03-03', 'hidden-draft', '2025-03-03', 0), (3, 'published', '2025-03-04', '2025-03-04', 'hidden-trash', '2025-03-04', 0), (4, 'published', '2025-03-05', '2025-03-05', 'hidden-private', '2025-03-05', 1)", [])
    let _ = await db.execute(database, "INSERT INTO post_trash VALUES (3)", [])
    let _ = await db.execute(database, "INSERT INTO pages VALUES (10, 'published', 0, 'about', '2025-02-02'), (11, 'published', 1, 'hidden-private-page', '2025-02-02'), (12, 'published', 0, 'hidden-trash-page', '2025-02-02')", [])
    let _ = await db.execute(database, "INSERT INTO page_trash VALUES (12)", [])
    let _ = await db.execute(database, "INSERT INTO categories VALUES (20, 'news'), (21, 'hidden-category')", [])
    let _ = await db.execute(database, "INSERT INTO tags VALUES (30, 'vj'), (31, 'hidden-tag')", [])
    let _ = await db.execute(database, "INSERT INTO post_categories VALUES (20, 1), (21, 2)", [])
    let _ = await db.execute(database, "INSERT INTO post_tags VALUES (30, 1), (31, 2)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, discovery.publicDiscoveryRoutes(database, "https://blog.example"))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .env("VJBLOG_PUBLIC_ORIGIN", "https://blog.example")
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let sitemap = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog sitemap process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /sitemap.xml"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog sitemap listener did not become ready: {error}"),
        }
    };
    let invalid_page = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /sitemap.xml?page=0",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let expected = concat!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n",
        "<urlset xmlns=\"http://www.sitemaps.org/schemas/sitemap/0.9\">\n",
        "<url>\n<loc>https://blog.example/</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/archive</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/categories</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/tags</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/posts/hello-world</loc>\n",
        "<lastmod>2025-03-02T00:00:00Z</lastmod>\n</url>\n",
        "<url>\n<loc>https://blog.example/pages/about</loc>\n",
        "<lastmod>2025-02-02T00:00:00Z</lastmod>\n</url>\n",
        "<url>\n<loc>https://blog.example/categories/news</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/tags/vj</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/archive/2025</loc>\n</url>\n",
        "<url>\n<loc>https://blog.example/archive/2025/03</loc>\n</url>\n",
        "</urlset>\n",
    );
    assert!(
        sitemap.starts_with("HTTP/1.1 200 OK\r\n")
            && sitemap
                .to_ascii_lowercase()
                .contains("content-type: application/xml; charset=utf-8")
            && sitemap.ends_with(expected),
        "{sitemap:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        invalid_page.starts_with("HTTP/1.1 400 Bad Request\r\n")
            && invalid_page.ends_with(
                r#"{"error":"invalid_page","message":"Sitemap page must be a positive integer."}"#
            ),
        "{invalid_page:?}"
    );
}

#[test]
fn ordinary_run_serves_vjblog_rss_with_public_items_only() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_rss_with_public_items_only,
        __isolated_body_ordinary_run_serves_vjblog_rss_with_public_items_only
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_rss_with_public_items_only() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("rss.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import discovery from "vjblog/src/api/publicDiscoveryRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('site_title', 'A & B <Blog>'), ('site_description', 'Notes & <more>')", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer')", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT, mime_type TEXT)", [])
    let _ = await db.execute(database, "INSERT INTO media VALUES (1, '/media/oss/cover.png', 'image/png')", [])
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'Story <&>', 'story+one', 'Excerpt & <text>', 'published', '2026-11-19 00:00:00', '2026-11-19 00:00:00', 1, 1, '2026-11-20 00:00:00', 0), (2, 'Due scheduled', 'due-scheduled', 'Visible', 'scheduled', '2000-01-02 00:00:00', '2000-01-01 00:00:00', 1, NULL, '2000-01-02 00:00:00', 0), (3, 'Future scheduled', 'future-scheduled', 'Hidden', 'scheduled', '2999-01-02 00:00:00', '2000-01-01 00:00:00', 1, NULL, '2999-01-02 00:00:00', 0), (4, 'Draft', 'draft', 'Hidden', 'draft', NULL, '2000-01-01 00:00:00', 1, NULL, '2000-01-01 00:00:00', 0), (5, 'Trashed', 'trashed', 'Hidden', 'published', '1999-01-01 00:00:00', '1999-01-01 00:00:00', 1, NULL, '1999-01-01 00:00:00', 0), (6, 'Private', 'private', 'Hidden', 'published', '1998-01-01 00:00:00', '1998-01-01 00:00:00', 1, NULL, '1998-01-01 00:00:00', 1)", [])
    let _ = await db.execute(database, "INSERT INTO post_trash VALUES (5)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, discovery.publicDiscoveryRoutes(database, "https://blog.example"))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .env("VJBLOG_PUBLIC_ORIGIN", "https://blog.example")
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let rss = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog RSS process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /rss.xml"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog RSS listener did not become ready: {error}"),
        }
    };
    let alias = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /feed.xml",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    let expected = concat!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n",
        "<rss version=\"2.0\" xmlns:atom=\"http://www.w3.org/2005/Atom\" xmlns:media=\"http://search.yahoo.com/mrss/\"><channel>\n",
        "<title>A &amp; B &lt;Blog&gt;</title>\n",
        "<link>https://blog.example/</link>\n",
        "<description>Notes &amp; &lt;more&gt;</description>\n",
        "<atom:link href=\"https://blog.example/rss.xml\" rel=\"self\" type=\"application/rss+xml\" />\n",
        "<item>\n<title>Story &lt;&amp;&gt;</title>\n",
        "<link>https://blog.example/posts/story%2Bone</link>\n",
        "<guid>https://blog.example/posts/story%2Bone</guid>\n",
        "<description>Excerpt &amp; &lt;text&gt;</description>\n",
        "<pubDate>Thu, 19 Nov 2026 00:00:00 GMT</pubDate>\n",
        "<media:content url=\"https://blog.example/media/oss/cover.png\" type=\"image/png\" medium=\"image\" />\n",
        "</item>\n",
        "<item>\n<title>Due scheduled</title>\n",
        "<link>https://blog.example/posts/due-scheduled</link>\n",
        "<guid>https://blog.example/posts/due-scheduled</guid>\n",
        "<description>Visible</description>\n",
        "<pubDate>Sun, 02 Jan 2000 00:00:00 GMT</pubDate>\n",
        "</item>\n</channel></rss>\n",
    );
    assert!(
        rss.starts_with("HTTP/1.1 200 OK\r\n")
            && rss
                .to_ascii_lowercase()
                .contains("content-type: application/rss+xml; charset=utf-8")
            && rss.ends_with(expected),
        "{rss:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        alias.ends_with(expected),
        "{alias:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_serves_vjblog_public_search_with_node_equivalent_filtering() {
    crate::isolate_test!(
        ordinary_run_serves_vjblog_public_search_with_node_equivalent_filtering,
        __isolated_body_ordinary_run_serves_vjblog_public_search_with_node_equivalent_filtering
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_public_search_with_node_equivalent_filtering() {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let database_path = package.0.join("search.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import search from "vjblog/src/api/publicSearchRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('public_article_page_size', '10')", [])
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER, cover_media_id INTEGER, updated_at TEXT, body_source TEXT, body_html TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, status TEXT NOT NULL, created_at TEXT NOT NULL, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, cover_media_id INTEGER, updated_at TEXT, body_source TEXT, body_html TEXT, is_private INTEGER NOT NULL DEFAULT 0)", [])
    let _ = await db.execute(database, "CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE page_trash (page_id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT, intrinsic_width INTEGER)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'writer', 'Writer Name')", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'published', '2025-03-03', '2025-03-03', 'Rust runtime', 'rust-runtime', 'Engine', 1, NULL, '2025-03-03', 'A virtual machine', '<p>Source code</p>', 0), (2, 'published', '2025-03-02', '2025-03-02', 'Runtime notes', 'runtime-notes', 'Rust internals', 1, NULL, '2025-03-02', 'Notes', '<p>Details</p>', 0), (3, 'scheduled', '2999-01-01', '2025-03-01', 'Rust future', 'rust-future', 'Hidden', 1, NULL, '2025-03-01', 'Hidden', 'Hidden', 0), (4, 'draft', NULL, '2025-02-28', 'Rust draft', 'rust-draft', 'Hidden', 1, NULL, '2025-02-28', 'Hidden', 'Hidden', 0), (5, 'published', '2025-03-05', '2025-03-05', 'Rust private', 'rust-private', 'Hidden', 1, NULL, '2025-03-05', 'Hidden', 'Hidden', 1), (6, 'published', '2025-03-04', '2025-03-04', 'Rust trashed', 'rust-trashed', 'Hidden', 1, NULL, '2025-03-04', 'Hidden', 'Hidden', 0)", [])
    let _ = await db.execute(database, "INSERT INTO post_trash VALUES (6)", [])
    let _ = await db.execute(database, "INSERT INTO pages VALUES (1, 'published', '2025-03-01', 'Rust guide', 'rust-guide', 'Public guide', 0, '2025-03-01', 'Guide body', '<p>Guide</p>', 0), (2, 'published', '2025-03-06', 'Rust private page', 'rust-private-page', 'Hidden', 0, '2025-03-06', 'Hidden', 'Hidden', 1), (3, 'published', '2025-03-04', 'Rust trashed page', 'rust-trashed-page', 'Hidden', 0, '2025-03-04', 'Hidden', 'Hidden', 0), (4, 'draft', '2025-03-02', 'Rust draft page', 'rust-draft-page', 'Hidden', 0, '2025-03-02', 'Hidden', 'Hidden', 0)", [])
    let _ = await db.execute(database, "INSERT INTO page_trash VALUES (3)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, search.publicSearchRoutes(database))
}}
"#,
        database_path.display(),
        port
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let result = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog public search process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => {
                break send_http_request(
                    stream,
                    b"GET /api/search?q=%20Rust%20&kind=post&limit=1&page=999",
                );
            }
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog public search listener did not become ready: {error}"),
        }
    };
    let invalid = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/search?q=%20%20",
    );
    let duplicate = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/search?q=rust&q=runtime",
    );
    let pages = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /api/search?q=Rust&kind=page",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        result.starts_with("HTTP/1.1 200 OK\r\n")
            && result.to_ascii_lowercase().contains("content-type: application/json; charset=utf-8")
            && result.ends_with(r#"{"query":"Rust","items":[{"id":"2","title":"Runtime notes","slug":"runtime-notes","excerpt":"Rust internals","published_at":"2025-03-02","author_username":"writer","author_display_name":"Writer Name","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-02","kind":"post","cover_intrinsic_width":""}],"page":"2","page_size":"1","total_items":"2","total_pages":"2"}"#),
        "{result:?}; server stderr: {}", String::from_utf8_lossy(&server_output.stderr)
    );
    assert!(
        invalid.starts_with("HTTP/1.1 400 Bad Request\r\n")
            && invalid
                .ends_with(r#"{"error":"invalid_query","message":"Search query is required."}"#),
        "{invalid:?}"
    );
    assert!(duplicate.starts_with("HTTP/1.1 200 OK\r\n")
        && duplicate.ends_with(r#"{"query":"rust,runtime","items":[],"page":"1","page_size":"10","total_items":"0","total_pages":"1"}"#), "{duplicate:?}");
    assert!(pages.starts_with("HTTP/1.1 200 OK\r\n")
        && pages.ends_with(r#"{"query":"Rust","items":[{"id":"1","title":"Rust guide","slug":"rust-guide","excerpt":"Public guide","published_at":"2025-03-01","author_username":"","author_display_name":"","cover_media_id":"0","cover_storage_path":"","cover_alt_text":"","cover_mime_type":"","updated_at":"2025-03-01","kind":"page","cover_intrinsic_width":""}],"page":"1","page_size":"10","total_items":"1","total_pages":"1"}"#), "{pages:?}; server stderr: {}", String::from_utf8_lossy(&server_output.stderr));
}

#[test]
fn ordinary_run_serves_vjblog_health_with_node_equivalent_schema_and_directory_state() {
    crate::isolate_test!(ordinary_run_serves_vjblog_health_with_node_equivalent_schema_and_directory_state, __isolated_body_ordinary_run_serves_vjblog_health_with_node_equivalent_schema_and_directory_state);
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_serves_vjblog_health_with_node_equivalent_schema_and_directory_state()
 {
    let reservation = TcpListener::bind("127.0.0.1:0").unwrap();
    let port = reservation.local_addr().unwrap().port();
    drop(reservation);
    let package = TemporaryPackage::new("");
    let root = package.0.join("root");
    for directory in ["content", "media/uploads", "media/derived", "data"] {
        fs::create_dir_all(root.join(directory)).unwrap();
    }
    let database_path = root.join("data/vjblog.db");
    let root_literal = root.display().to_string();
    let source = format!(
        r#"
import db from "std.db"
import {{ Database }} from "std.db"
import {{ ServerConfig }} from "std.http"
import httpRouter from "std.httpRouter"
import health from "vjblog/src/api/publicHealthRoutes"

async func main() {{
    let database: Database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, role TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT, published_at TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE pages (id INTEGER PRIMARY KEY, title TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE site_settings (key TEXT, value TEXT)", [])
    let _ = await db.execute(database, "CREATE TABLE vjblog_schema_migrations (id INTEGER, version INTEGER)", [])
    let _ = await db.execute(database, "INSERT INTO users VALUES (1, 'admin', 'admin')", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1, 'published', NULL), (2, 'scheduled', '2000-01-01')", [])
    let _ = await db.execute(database, "INSERT INTO pages VALUES (1, 'About')", [])
    let _ = await db.execute(database, "INSERT INTO site_settings VALUES ('site_title', 'VJ Blog')", [])
    let _ = await db.execute(database, "INSERT INTO vjblog_schema_migrations VALUES (1, 1)", [])
    await httpRouter.serve(ServerConfig {{ host: "127.0.0.1", port: {}, maxRequestBodyBytes: 1048576 }}, health.publicHealthRoutes(database, "{}", "test", true, false))
}}
"#,
        database_path.display(),
        port,
        root_literal
    );
    let workspace_source = TemporaryWorkspaceSource::new(&source);
    let mut child = KillOnDrop(Some(
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(&workspace_source.0)
            .env("VJ_CACHE_DIR", package.0.join("cache"))
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::piped())
            .spawn()
            .unwrap(),
    ));
    let deadline = Instant::now() + Duration::from_secs(5);
    let healthy = loop {
        if let Some(status) = child.0.as_mut().unwrap().try_wait().unwrap() {
            let output = child.0.take().unwrap().wait_with_output().unwrap();
            panic!(
                "VJBlog health process exited before accepting a request ({status}): {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
        match TcpStream::connect(("127.0.0.1", port)) {
            Ok(stream) => break send_http_request(stream, b"GET /health"),
            Err(_) if Instant::now() < deadline => thread::sleep(Duration::from_millis(10)),
            Err(error) => panic!("VJBlog health listener did not become ready: {error}"),
        }
    };
    let expected = format!(
        r#"{{"status":"ok","app":{{"name":"vjblog","env":"test","root_dir":"{root_literal}","content_dir_ready":true,"media_dir_ready":true,"uploads_dir_ready":true,"derived_dir_ready":true,"status":"ok"}},"database":{{"engine":"sqlite","url":"sqlite:{root_literal}/data/vjblog.db","connected":true,"schema_ready":true,"status":"ok","required_tables_present":true,"schema_version":1,"admin_user_count":1,"published_post_count":2,"site_title_present":true}}}}"#
    );
    if !healthy.starts_with("HTTP/1.1 200 OK\r\n") {
        if let Some(mut process) = child.0.take() {
            let _ = process.kill();
            let output = process.wait_with_output().unwrap();
            panic!(
                "VJBlog health returned an unexpected response: {healthy:?}; server stderr: {}",
                String::from_utf8_lossy(&output.stderr)
            );
        }
    }
    assert!(
        healthy.starts_with("HTTP/1.1 200 OK\r\n")
            && healthy
                .to_ascii_lowercase()
                .contains("content-type: application/json; charset=utf-8")
            && healthy.ends_with(&expected),
        "{healthy:?}; content directory exists: {}; root: {}",
        root.join("content").is_dir(),
        root.display()
    );
    assert!(fs::remove_dir(root.join("content")).is_ok());
    let unhealthy = send_http_request(
        TcpStream::connect(("127.0.0.1", port)).unwrap(),
        b"GET /health",
    );
    let mut process = child.0.take().unwrap();
    process.kill().unwrap();
    let server_output = process.wait_with_output().unwrap();
    assert!(
        unhealthy.starts_with("HTTP/1.1 500 Internal Server Error\r\n")
            && unhealthy.contains(r#""content_dir_ready":false"#)
            && unhealthy.contains(r#""schema_ready":true"#)
            && unhealthy.contains(r#""status":"error""#),
        "{unhealthy:?}; server stderr: {}",
        String::from_utf8_lossy(&server_output.stderr)
    );
}

#[test]
fn ordinary_run_uses_shared_host_runtime_for_sqlite_queries() {
    crate::isolate_test!(
        ordinary_run_uses_shared_host_runtime_for_sqlite_queries,
        __isolated_body_ordinary_run_uses_shared_host_runtime_for_sqlite_queries
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_uses_shared_host_runtime_for_sqlite_queries() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("test.sqlite");
    let package_source = r#"
import db from "std.db"
import { SqlValue } from "std.db"

async func main() -> int {
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE people (id INTEGER, name TEXT)", [])
    let inserted = await db.execute(database, "INSERT INTO people VALUES (?, ?)", [SqlValue::Integer(7), SqlValue::String("Ada")])
    let rows = await db.query(database, "SELECT id, name FROM people WHERE id = ?", [SqlValue::Integer(7)])
    await db.close(database)
    if inserted != 1 { return 1; }
    match rows[0][0] {
        SqlValue::Integer(id) => {
            match rows[0][1] {
                SqlValue::String(name) => { if id == 7 && name == "Ada" { return 42; } }
                _ => { return 1; }
            }
        }
        _ => { return 1; }
    }
    return 1
}
"#;
    fs::write(
        package.entry(),
        package_source.replace("sqlite:{}", &format!("sqlite:{}", database.display())),
    )
    .unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-native-baseline"
))]
#[test]
fn executes_atomic_database_batches() {
    crate::isolate_test!(
        executes_atomic_database_batches,
        __isolated_body_executes_atomic_database_batches
    );
}

#[cfg(any(
    feature = "solution-specialized-interpreter",
    feature = "solution-native-baseline"
))]
#[allow(dead_code)]
fn __isolated_body_executes_atomic_database_batches() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("sync-and-batch.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER NOT NULL)", [])
    let escaped = await db.executeBatchOrNull(database,
        ["INSERT INTO values_table VALUES (1)", "COMMIT", "INSERT INTO values_table VALUES (2)"], [[], [], []])
    if escaped != null {{ return 40; }}
    let multiple = await db.executeBatchOrNull(database,
        ["INSERT INTO values_table VALUES (1); INSERT INTO values_table VALUES (2)"], [[]])
    if multiple != null {{ return 51; }}
    let empty = await db.query(database, "SELECT COUNT(*) FROM values_table", [])
    match empty[0][0] {{
        SqlValue::Integer(count) => {{ if count != 0 {{ return 52; }} }}
        _ => {{ return 42; }}
    }}
    let failed = await db.executeBatchOrNull(database,
        ["INSERT INTO values_table VALUES (1)", "INSERT INTO missing_table VALUES (2)"], [[], []])
    if failed != null {{ return 43; }}
    let rolled_back = await db.query(database, "SELECT COUNT(*) FROM values_table", [])
    match rolled_back[0][0] {{
        SqlValue::Integer(count) => {{ if count != 0 {{ return 44; }} }}
        _ => {{ return 45; }}
    }}
    let committed = await db.executeBatchOrNull(database,
        ["INSERT INTO values_table VALUES (?); -- trailing line comment\n", "INSERT INTO values_table VALUES (?); /* trailing block comment */"],
        [[SqlValue::Integer(3)], [SqlValue::Integer(4)]])
    if (committed ?? -1) != 0 {{ return 46; }}
    let rows = await db.query(database, "SELECT COUNT(*) FROM values_table", [])
    await db.close(database)
    match rows[0][0] {{
        SqlValue::Integer(count) => {{ if count == 2 {{ return 49; }} else {{ return 47; }} }}
        _ => {{ return 48; }}
    }}
    return 50
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(49),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[test]
fn specialized_interpreter_runs_sync_database_reads() {
    crate::isolate_test!(
        specialized_interpreter_runs_sync_database_reads,
        __isolated_body_specialized_interpreter_runs_sync_database_reads
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[allow(dead_code)]
fn __isolated_body_specialized_interpreter_runs_sync_database_reads() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("sync-read.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO values_table VALUES (42)", [])
    let rows = db.querySync(database, "SELECT value FROM values_table", [])
    await db.close(database)
    match rows[0][0] {{
        SqlValue::Integer(value) => {{ if value == 42 {{ return 42; }} }}
        _ => {{ return 1; }}
    }}
    return 1
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[test]
fn specialized_interpreter_rejects_row_producing_transaction_execute() {
    crate::isolate_test!(
        specialized_interpreter_rejects_row_producing_transaction_execute,
        __isolated_body_specialized_interpreter_rejects_row_producing_transaction_execute
    );
}

#[cfg(feature = "solution-specialized-interpreter")]
#[allow(dead_code)]
fn __isolated_body_specialized_interpreter_rejects_row_producing_transaction_execute() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("transaction-execute-returning.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER NOT NULL)", [])
    let transaction = await db.begin(database)
    let result = await db.executeTransactionOrNull(
        transaction,
        "INSERT INTO values_table VALUES (1) RETURNING value",
        [])
    await db.commit(transaction)
    let rows = await db.query(database, "SELECT COUNT(*) FROM values_table", [])
    await db.close(database)
    if result != null {{ return 40; }}
    match rows[0][0] {{
        SqlValue::Integer(count) => {{ if count == 0 {{ return 42; }} else {{ return 41; }} }}
        _ => {{ return 1; }}
    }}
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_rejects_writes_from_sync_database_query() {
    crate::isolate_test!(
        ordinary_run_rejects_writes_from_sync_database_query,
        __isolated_body_ordinary_run_rejects_writes_from_sync_database_query
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_writes_from_sync_database_query() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("sync-read-only.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER NOT NULL)", [])
    let _ = db.querySync(database, "INSERT INTO values_table VALUES (1)", [])
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("SQLite synchronous query failed"),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_rejects_connection_configuration_sql() {
    crate::isolate_test!(
        ordinary_run_rejects_connection_configuration_sql,
        __isolated_body_ordinary_run_rejects_connection_configuration_sql
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_connection_configuration_sql() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("database-authorizer.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "PRAGMA query_only = OFF", [])
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("SQLite execute failed"),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_rejects_caller_issued_quick_check_pragmas() {
    crate::isolate_test!(
        ordinary_run_rejects_caller_issued_quick_check_pragmas,
        __isolated_body_ordinary_run_rejects_caller_issued_quick_check_pragmas
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_caller_issued_quick_check_pragmas() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("quick-check-authorizer.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER)", [])
    let queried = await db.queryOrNull(database, "PRAGMA quick_check(values_table)", [])
    let executed = await db.executeOrNull(database, "PRAGMA quick_check(values_table)", [])
    await db.close(database)
    if queried != null {{ return 1; }}
    if executed != null {{ return 2; }}
    return 42
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_rejects_row_producing_sql_before_execute_effect() {
    crate::isolate_test!(
        ordinary_run_rejects_row_producing_sql_before_execute_effect,
        __isolated_body_ordinary_run_rejects_row_producing_sql_before_execute_effect
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_row_producing_sql_before_execute_effect() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("execute-returning.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE values_table (value INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO values_table VALUES (1) RETURNING value", [])
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("Row-producing SQL requires query"),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );

    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .unwrap();
    let sqlite_options = sqlx::sqlite::SqliteConnectOptions::new()
        .filename(&database)
        .create_if_missing(false);
    let pool = runtime
        .block_on(sqlx::sqlite::SqlitePoolOptions::new().connect_with(sqlite_options))
        .unwrap();
    let count = runtime
        .block_on(
            sqlx::query_scalar::<_, i64>("SELECT COUNT(*) FROM values_table").fetch_one(&pool),
        )
        .unwrap();
    runtime.block_on(pool.close());
    assert_eq!(count, 0, "execute must reject RETURNING before the write");
}

#[test]
fn ordinary_run_executes_alter_check_validation_without_accepting_returning_writes() {
    crate::isolate_test!(
        ordinary_run_executes_alter_check_validation_without_accepting_returning_writes,
        __isolated_body_ordinary_run_executes_alter_check_validation_without_accepting_returning_writes
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_executes_alter_check_validation_without_accepting_returning_writes()
{
    let package = TemporaryPackage::new("");
    let database = package.0.join("alter-check.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE posts (id INTEGER PRIMARY KEY)", [])
    let _ = await db.execute(database, "INSERT INTO posts VALUES (1)", [])
    if await db.execute(database,
        " /* schema upgrade */ ALTER TABLE posts ADD COLUMN visible INTEGER NOT NULL DEFAULT 0 CHECK(visible IN (0,1))", []) < 0 {{
        await db.close(database)
        return 1
    }}
    let visible = await db.query(database, "SELECT visible FROM posts WHERE id = 1", [])
    match visible[0][0] {{
        SqlValue::Integer(value) => {{ if value != 0 {{ return 2; }} }}
        _ => {{ return 3; }}
    }}

    let _ = await db.execute(database, "CREATE TABLE legacy_rows (value INTEGER)", [])
    let _ = await db.execute(database, "INSERT INTO legacy_rows VALUES (7)", [])
    let rejectedAlter = await db.executeOrNull(database,
        "ALTER TABLE legacy_rows ADD COLUMN checked INTEGER NOT NULL DEFAULT 0 CHECK(checked = 1)", [])
    if rejectedAlter != null {{
        await db.close(database)
        return 4
    }}
    if await db.execute(database,
        "ALTER TABLE legacy_rows ADD COLUMN checked INTEGER NOT NULL DEFAULT 0 CHECK(checked IN (0,1))", []) < 0 {{
        await db.close(database)
        return 5
    }}
    let checked = await db.query(database, "SELECT checked FROM legacy_rows", [])
    match checked[0][0] {{
        SqlValue::Integer(value) => {{ if value != 0 {{ return 6; }} }}
        _ => {{ return 7; }}
    }}

    let returning = await db.executeOrNull(database,
        "INSERT INTO posts (id) VALUES (2) RETURNING id", [])
    let count = await db.query(database, "SELECT COUNT(*) FROM posts", [])
    await db.close(database)
    if returning != null {{ return 8; }}
    match count[0][0] {{
        SqlValue::Integer(value) => {{ if value != 1 {{ return 9; }} }}
        _ => {{ return 10; }}
    }}
    return 42
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_supports_the_complete_standard_string_host_surface() {
    crate::isolate_test!(
        ordinary_run_supports_the_complete_standard_string_host_surface,
        __isolated_body_ordinary_run_supports_the_complete_standard_string_host_surface
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_supports_the_complete_standard_string_host_surface() {
    let package = TemporaryPackage::new(
        r#"
import strings from "std.string"

func main() -> int {
    if strings.concatParts(["VJ", "", "Blog"]) != "VJBlog" { return 1; }
    if strings.indexOfFrom("αβγα", "α", 1) != 3 { return 1; }
    if strings.indexOfFrom("αβγ", "missing", 0) != -1 { return 1; }
    if !strings.allAsciiIn("route_42", "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") { return 1; }
    if strings.allAsciiIn("café", "abcdefghijklmnopqrstuvwxyz") { return 1; }
    return 42
}
"#,
    );

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_pins_database_transactions_and_commits_or_rolls_back() {
    crate::isolate_test!(
        ordinary_run_pins_database_transactions_and_commits_or_rolls_back,
        __isolated_body_ordinary_run_pins_database_transactions_and_commits_or_rolls_back
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_pins_database_transactions_and_commits_or_rolls_back() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("transactions.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE counters (id INTEGER PRIMARY KEY, value INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO counters VALUES (1, 0)", [])

    let committed = await db.begin(database)
    let changed = await db.executeTransaction(committed, "UPDATE counters SET value = value + 1 WHERE id = 1", [])
    let pendingRows = await db.queryTransaction(committed, "SELECT value FROM counters WHERE id = 1", [])
    await db.commit(committed)

    let rolledBack = await db.begin(database)
    let _ = await db.executeTransaction(rolledBack, "UPDATE counters SET value = value + 10 WHERE id = 1", [])
    await db.rollback(rolledBack)

    let rows = await db.query(database, "SELECT value FROM counters WHERE id = 1", [])
    await db.close(database)
    if changed != 1 {{ return 1; }}
    match pendingRows[0][0] {{
        SqlValue::Integer(value) => {{ if value != 1 {{ return 1; }} }}
        _ => {{ return 1; }}
    }}
    match rows[0][0] {{
        SqlValue::Integer(value) => {{ if value == 1 {{ return 42; }} }}
        _ => {{ return 1; }}
    }}
    return 1
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn closing_database_rolls_back_open_transactions_before_pool_shutdown() {
    crate::isolate_test!(
        closing_database_rolls_back_open_transactions_before_pool_shutdown,
        __isolated_body_closing_database_rolls_back_open_transactions_before_pool_shutdown
    );
}

#[allow(dead_code)]
fn __isolated_body_closing_database_rolls_back_open_transactions_before_pool_shutdown() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("close-transaction.sqlite");
    let source = format!(
        r#"
import db from "std.db"
import {{ SqlValue }} from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let _ = await db.execute(database, "CREATE TABLE counters (id INTEGER PRIMARY KEY, value INTEGER NOT NULL)", [])
    let _ = await db.execute(database, "INSERT INTO counters VALUES (1, 4)", [])
    let transaction = await db.begin(database)
    let _ = await db.executeTransaction(transaction, "UPDATE counters SET value = 99 WHERE id = 1", [])
    await db.close(database)

    let reopened = await db.open("sqlite:{}")
    let rows = await db.query(reopened, "SELECT value FROM counters WHERE id = 1", [])
    await db.close(reopened)
    match rows[0][0] {{
        SqlValue::Integer(value) => {{ if value == 4 {{ return 42; }} }}
        _ => {{ return 1; }}
    }}
    return 1
}}
"#,
        database.display(),
        database.display()
    );
    fs::write(package.entry(), source).unwrap();

    let result = run_package(&package).output().unwrap();

    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_propagates_sqlite_open_failures() {
    crate::isolate_test!(
        ordinary_run_propagates_sqlite_open_failures,
        __isolated_body_ordinary_run_propagates_sqlite_open_failures
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_propagates_sqlite_open_failures() {
    let package = TemporaryPackage::new("");
    let impossible_path = package.0.join("missing-parent").join("data.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() {{
    let database = await db.open("sqlite:{}")
    await db.close(database)
}}
"#,
        impossible_path.display()
    );
    fs::write(package.entry(), source).unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("could not open SQLite database"));
}

#[test]
fn ordinary_run_database_query_or_null_is_an_explicit_recovery_policy() {
    crate::isolate_test!(
        ordinary_run_database_query_or_null_is_an_explicit_recovery_policy,
        __isolated_body_ordinary_run_database_query_or_null_is_an_explicit_recovery_policy
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_database_query_or_null_is_an_explicit_recovery_policy() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("query-recovery.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() -> int {{
    let database = await db.open("sqlite:{}")
    let rows = (await db.queryOrNull(database, "SELECT value FROM missing_table", [])) ?? []
    let failedWrite = await db.executeOrNull(database, "INSERT INTO missing_table VALUES (1)", [])
    let created = await db.executeOrNull(database, "CREATE TABLE values_table (value INTEGER)", [])
    let inserted = await db.executeOrNull(database, "INSERT INTO values_table VALUES (7)", [])
    let transaction = await db.begin(database)
    let failedTransactionWrite = await db.executeTransactionOrNull(transaction, "INSERT INTO missing_table VALUES (2)", [])
    await db.rollback(transaction)
    await db.close(database)
    if rows.length == 0 && failedWrite == null && (created ?? -1) == 0 && (inserted ?? -1) == 1 && failedTransactionWrite == null {{ return 42; }}
    return 1
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(
        result.status.code(),
        Some(42),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    assert!(
        result.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn ordinary_run_still_propagates_strict_sqlite_query_failures() {
    crate::isolate_test!(
        ordinary_run_still_propagates_strict_sqlite_query_failures,
        __isolated_body_ordinary_run_still_propagates_strict_sqlite_query_failures
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_still_propagates_strict_sqlite_query_failures() {
    let package = TemporaryPackage::new("");
    let database = package.0.join("strict-query.sqlite");
    let source = format!(
        r#"
import db from "std.db"

async func main() {{
    let database = await db.open("sqlite:{}")
    let _ = await db.query(database, "SELECT value FROM missing_table", [])
    await db.close(database)
}}
"#,
        database.display()
    );
    fs::write(package.entry(), source).unwrap();
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("SQLite query failed"));
}

fn send_http_request(mut stream: TcpStream, request_line: &[u8]) -> String {
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    stream.write_all(request_line).unwrap();
    stream
        .write_all(b" HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
        .unwrap();
    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    String::from_utf8(response).unwrap()
}

fn send_http_exchange(mut stream: TcpStream, request: &str) -> String {
    stream
        .set_read_timeout(Some(Duration::from_secs(3)))
        .unwrap();
    stream.write_all(request.as_bytes()).unwrap();
    let mut response = Vec::new();
    stream.read_to_end(&mut response).unwrap();
    String::from_utf8(response).unwrap()
}

#[test]
fn ordinary_run_round_trips_recursive_json_nominals_on_cold_and_cached_paths() {
    crate::isolate_test!(
        ordinary_run_round_trips_recursive_json_nominals_on_cold_and_cached_paths,
        __isolated_body_ordinary_run_round_trips_recursive_json_nominals_on_cold_and_cached_paths
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_round_trips_recursive_json_nominals_on_cold_and_cached_paths() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import json from \"std.json\"; import { JsonValue } from \"std.jsonValue\"; func main() { let value: JsonValue = json.parseValue(\"{\\\"outer\\\":[null,true,{\\\"n\\\":-2.5}]}\"); io.print(json.stringifyValue(value)); }",
    );
    let cache = package.0.join("cache");
    let run = || {
        Command::new(env!("CARGO_BIN_EXE_vj"))
            .args(["run"])
            .arg(package.entry())
            .env("VJ_CACHE_DIR", &cache)
            .env("VJ_TRACE_COMPILATION", "1")
            .output()
            .unwrap()
    };

    let cold = run();
    assert_eq!(
        cold.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&cold.stderr)
    );
    assert_eq!(cold.stdout, b"{\"outer\":[null,true,{\"n\":-2.5}]}\n");
    assert!(String::from_utf8_lossy(&cold.stderr).contains("source compilation"));

    let warm = run();
    assert_eq!(
        warm.status.code(),
        Some(0),
        "{}",
        String::from_utf8_lossy(&warm.stderr)
    );
    assert_eq!(warm.stdout, cold.stdout);
    assert!(String::from_utf8_lossy(&warm.stderr).contains("validated CFG artifact"));
}

#[test]
fn ordinary_run_rejects_json_numbers_outside_the_vj_integer_range() {
    crate::isolate_test!(
        ordinary_run_rejects_json_numbers_outside_the_vj_integer_range,
        __isolated_body_ordinary_run_rejects_json_numbers_outside_the_vj_integer_range
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_json_numbers_outside_the_vj_integer_range() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import json from \"std.json\"; func main() { io.print(json.stringify(json.parse(\"9223372036854775808\"))); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(result.stdout.is_empty());
    assert!(String::from_utf8_lossy(&result.stderr).contains("outside the VJ signed 64-bit range"));
}

#[test]
fn ordinary_run_keeps_first_key_position_and_last_value_for_duplicate_json_keys() {
    crate::isolate_test!(ordinary_run_keeps_first_key_position_and_last_value_for_duplicate_json_keys, __isolated_body_ordinary_run_keeps_first_key_position_and_last_value_for_duplicate_json_keys);
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_keeps_first_key_position_and_last_value_for_duplicate_json_keys() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import json from \"std.json\"; func main() { io.print(json.stringify(json.parse(\"{\\\"a\\\":1,\\\"b\\\":2,\\\"a\\\":3}\"))); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(0));
    assert_eq!(result.stdout, b"{\"a\":3,\"b\":2}\n");
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_rejects_non_json_runtime_values() {
    crate::isolate_test!(
        ordinary_run_rejects_non_json_runtime_values,
        __isolated_body_ordinary_run_rejects_non_json_runtime_values
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_rejects_non_json_runtime_values() {
    let package = TemporaryPackage::new(
        "import json from \"std.json\"; func value() -> int { return 1; } func main() { json.stringify(value); }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("value is not representable as JSON"));
}

#[test]
fn ordinary_run_validates_the_entire_json_document() {
    crate::isolate_test!(
        ordinary_run_validates_the_entire_json_document,
        __isolated_body_ordinary_run_validates_the_entire_json_document
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_validates_the_entire_json_document() {
    let package = TemporaryPackage::new(
        "import io from \"std.io\"; import json from \"std.json\"; func main() { if (json.isValid(\"{} {}\")) { io.print(\"trailing input accepted\"); } }",
    );
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(0));
    assert!(result.stdout.is_empty());
    assert!(result.stderr.is_empty());
}

#[test]
fn ordinary_run_reports_invalid_json_at_the_host_call() {
    crate::isolate_test!(
        ordinary_run_reports_invalid_json_at_the_host_call,
        __isolated_body_ordinary_run_reports_invalid_json_at_the_host_call
    );
}

#[allow(dead_code)]
fn __isolated_body_ordinary_run_reports_invalid_json_at_the_host_call() {
    let package =
        TemporaryPackage::new("import json from \"std.json\"; func main() { json.parse(\"{\"); }");
    let result = run_package(&package).output().unwrap();
    assert_eq!(result.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&result.stderr).contains("invalid JSON"));
}

#[test]
fn rust_debugger_stops_and_reads_checked_locals() {
    crate::isolate_test!(
        rust_debugger_stops_and_reads_checked_locals,
        check_rust_debugger_stops_and_reads_checked_locals
    );
}

fn check_rust_debugger_stops_and_reads_checked_locals() {
    use serde_json::{Value, json};
    use std::io::{BufRead, BufReader};
    use std::process::Stdio;

    let package = TemporaryPackage::new(
        "func main() -> int {\n    let value = 40\n    let bonus = 2\n    return value + bonus - 42\n}\n",
    );
    let child = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("debug")
        .arg(package.entry())
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .spawn()
        .unwrap();
    let mut child = KillOnDrop(Some(child));
    let process = child.0.as_mut().unwrap();
    let mut input = process.stdin.take().unwrap();
    let mut output = BufReader::new(process.stdout.take().unwrap());
    let read = |output: &mut BufReader<_>| -> Value {
        let mut line = String::new();
        output.read_line(&mut line).unwrap();
        serde_json::from_str(&line).unwrap_or_else(|_| panic!("missing debug response: {line:?}"))
    };
    let mut request = |output: &mut BufReader<_>, command: &str, args: Value| {
        writeln!(input, "{}", json!({"type":"request","seq":1,"command":command,"arguments":args})).unwrap();
        input.flush().unwrap();
        let response = read(output);
        assert_eq!(response["success"], true, "{response}");
        response["body"].clone()
    };
    request(&mut output, "initialize", json!({}));
    let stack = request(&mut output, "stackTrace", json!({}));
    assert_eq!(stack["stackFrames"][0]["line"], 2);
    let breakpoint = request(&mut output, "setBreakpoints", json!({
        "source":{"path": package.entry()}, "breakpoints":[{"line":3}]
    }));
    assert_eq!(breakpoint["breakpoints"][0]["verified"], true);
    request(&mut output, "continue", json!({}));
    assert_eq!(read(&mut output)["body"]["reason"], "breakpoint");
    let locals = request(&mut output, "variables", json!({"variablesReference":1}));
    assert_eq!(locals["variables"][0]["name"], "value");
    assert_eq!(locals["variables"][0]["value"], "40");
    request(&mut output, "next", json!({}));
    assert_eq!(read(&mut output)["body"]["reason"], "step");
    request(&mut output, "continue", json!({}));
    assert!(process.wait().unwrap().success());
}

#[path = "support/debugger_transport.rs"]
mod debugger_transport;

#[test]
fn rust_cli_preserves_guest_arguments() {
    crate::isolate_test!(rust_cli_preserves_guest_arguments, check_guest_arguments);
}

fn check_guest_arguments() {
    let package = TemporaryPackage::new(
        r#"import { args } from "std.processArgs"
func main() -> int {
    let values = args()
    if values.length != 4 { return 1 }
    if values[0] == "" { return 2 }
    if values[1] != "two words" || values[2] != "--stdlib" || values[3] != "" {
        return 3
    }
    return 0
}
"#,
    );
    let artifact = package.entry().with_extension("vjp");
    let build = Command::new(env!("CARGO_BIN_EXE_vj"))
        .arg("build")
        .arg(package.entry())
        .arg("-o")
        .arg(&artifact)
        .output().unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stderr));

    let mut source = Command::new(env!("CARGO_BIN_EXE_vj"));
    source.arg("run").arg(package.entry());
    let mut checked = Command::new(env!("CARGO_BIN_EXE_vj"));
    checked.arg("run").arg(&artifact);
    let mut runner = Command::new(env!("CARGO_BIN_EXE_vj-run"));
    runner.arg(&artifact);
    for command in [&mut source, &mut checked, &mut runner] {
        let output = command.args(["--", "two words", "--stdlib", ""]).output().unwrap();
        assert!(output.status.success(), "{command:?}: {:?} {}", output.status, String::from_utf8_lossy(&output.stderr));
    }
}
