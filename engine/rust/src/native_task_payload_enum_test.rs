use std::fs;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU64, Ordering};

use crate::checked_program::CheckedProgram;
use crate::execution::{Interpreter, NoHostFunctions, RuntimeValue};
use crate::execution_backend::{ExecutionBackend, ExecutionSession};
use crate::module_graph::CompilationSession;
use crate::native_baseline::NativeBaselineBackend;
use crate::resolver::PackageResolver;
use crate::semantic::PreludeSymbols;
use crate::source_parser::VjSourceParser;

struct TaskPayloadEnumPackage(PathBuf);

impl TaskPayloadEnumPackage {
    fn new() -> Self {
        static NEXT_ID: AtomicU64 = AtomicU64::new(0);
        let root = std::env::temp_dir().join(format!(
            "vj-native-task-payload-enum-{}-{}",
            std::process::id(),
            NEXT_ID.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir_all(root.join("stdlib")).expect("create isolated package directories");
        fs::write(
            root.join("vj.json"),
            r#"{"manifestVersion":1,"name":"native-task-payload-enum-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
        )
        .expect("write isolated package manifest");
        fs::write(
            root.join("main.vj"),
            r#"
enum Outcome { Number(int), Done }

async func choose() -> Outcome { return Outcome::Number(42); }
async func main() -> int {
    let task: Task<Outcome> = choose();
    let result: Outcome = await task;
    match result {
        Outcome::Number(value) => { return value; }
        Outcome::Done => { return 0; }
    }
}
"#,
        )
        .expect("write isolated VJ program");
        Self(root)
    }

    fn entry(&self) -> PathBuf {
        self.0.join("main.vj")
    }

    fn stdlib(&self) -> PathBuf {
        self.0.join("stdlib")
    }
}

impl Drop for TaskPayloadEnumPackage {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[test]
fn task_payload_enum_local_and_await_match_interpreter() {
    crate::isolated_test_process::run(
        "native_task_payload_enum_test",
        "native_task_payload_enum_test::task_payload_enum_local_and_await_match_interpreter",
        || {
            let package = TaskPayloadEnumPackage::new();
            let resolver = PackageResolver::load(package.entry(), package.stdlib(), [])
                .expect("package resolves");
            let session = CompilationSession::load(&package.entry(), &VjSourceParser, &resolver)
                .expect("package graph loads");
            let checked = CheckedProgram::check(&session, &PreludeSymbols::default())
                .expect("package checks");
            let entry_module = session.graph().entry();
            let main = checked.module_analysis().module_symbols[entry_module.index()]
                .declaration("main")
                .expect("async entry exists");
            let cfg = checked.lower_typed_cfg().expect("checked CFG lowers");

            let interpreted = {
                let mut host = NoHostFunctions;
                let mut interpreter =
                    Interpreter::new(&cfg, &mut host).expect("interpreter starts");
                interpreter
                    .run_entry_to_completion(main, Vec::new())
                    .expect("interpreter async entry completes")
            };
            let native = {
                let mut backend = NativeBaselineBackend;
                let mut host = NoHostFunctions;
                let mut native_session =
                    ExecutionBackend::create_session(&mut backend, &cfg, &mut host)
                        .expect("native runtime session starts");
                ExecutionSession::run_application(&mut native_session, main, true)
                    .expect("native async entry completes")
            };

            assert_eq!(interpreted, RuntimeValue::Integer(42));
            assert_eq!(native, interpreted);
        },
    );
}
