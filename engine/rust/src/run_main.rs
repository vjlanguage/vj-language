use std::path::Path;
use std::process::ExitCode;

use vj_engine::driver::run_executable_artifact;
use vj_engine::execution::RuntimeValue;
use vj_engine::host::ProcessHost;

fn main() -> ExitCode {
    let mut arguments = std::env::args_os().skip(1);
    let Some(path) = arguments.next() else {
        eprintln!("usage: vj-run <program.vjp> [-- arguments]");
        return ExitCode::FAILURE;
    };
    let guest = match arguments.next() {
        None => Vec::new(),
        Some(separator) if separator == "--" => arguments.collect(),
        Some(_) => {
            eprintln!("usage: vj-run <program.vjp> [-- arguments]");
            return ExitCode::FAILURE;
        }
    };
    if path == "--version" && guest.is_empty() {
        println!("vjlanguage {}", env!("VJ_RELEASE_VERSION"));
        return ExitCode::SUCCESS;
    }
    if path == "--help" {
        println!("usage: vj-run <program.vjp> [-- arguments]");
        return ExitCode::SUCCESS;
    }
    let mut host = match ProcessHost::with_guest_arguments(&path, guest) {
        Ok(host) => host,
        Err(error) => {
            eprintln!("vj-run: {error}");
            return ExitCode::FAILURE;
        }
    };
    host.enable_standalone_shutdown();
    match run_executable_artifact(Path::new(&path), &mut host) {
        Ok(RuntimeValue::Null) => ExitCode::SUCCESS,
        Ok(RuntimeValue::Integer(status)) => ExitCode::from(status.rem_euclid(256) as u8),
        Ok(_) => {
            eprintln!("vj-run: entry function must return void or int");
            ExitCode::FAILURE
        }
        Err(error) => {
            eprintln!("vj-run: {error:?}");
            ExitCode::FAILURE
        }
    }
}
