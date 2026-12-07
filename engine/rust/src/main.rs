use std::env;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

use vj_engine::driver::{
    RunFailure, default_artifact_cache_directory, run_executable_entry, run_executable_entry_cached,
};
use vj_engine::execution::RuntimeValue;
use vj_engine::host::{self, ProcessHost};
use vj_engine::semantic::PreludeSymbols;

#[cfg(test)]
#[path = "isolated_test_process.rs"]
mod isolated_test_process;

fn main() -> ExitCode {
    match run_cli(env::args_os().skip(1)) {
        Ok(status) => ExitCode::from(status),
        Err(message) => {
            eprintln!("vj: {message}");
            ExitCode::FAILURE
        }
    }
}

fn run_cli(arguments: impl IntoIterator<Item = std::ffi::OsString>) -> Result<u8, String> {
    let mut arguments = arguments.into_iter();
    let command = arguments
        .next()
        .ok_or_else(usage)?
        .into_string()
        .map_err(|_| "command must be valid UTF-8".to_owned())?;
    if command == "build-info" {
        if arguments.next().is_some() {
            return Err(usage());
        }
        println!(
            "{{\"schema\":\"vj-build-info/v1\",\"executionSolution\":\"{}\"}}",
            env!("VJ_EXECUTION_SOLUTION")
        );
        return Ok(0);
    }
    if command != "run" {
        return Err(usage());
    }
    let entry = arguments.next().ok_or_else(usage)?;
    let mut stdlib_root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../vj/rust/std");
    if let Some(argument) = arguments.next() {
        if argument != "--stdlib" {
            return Err(usage());
        }
        stdlib_root = PathBuf::from(arguments.next().ok_or_else(usage)?);
    }
    if arguments.next().is_some() {
        return Err(usage());
    }

    let result = if let Some(count) = env::var_os("VJ_HTTP_EXECUTION_WORKERS").filter(|value| !value.is_empty()) {
        let count = count.to_str().and_then(|value| match value {
            "1" | "2" | "3" | "4" => value.parse().ok(),
            _ => None,
        }).ok_or_else(|| "VJ_HTTP_EXECUTION_WORKERS requires a count from 1 to 4".to_owned())?;
        vj_engine::driver::run_http_worker_entry(Path::new(&entry), &stdlib_root, count)
    } else {
        let mut host = ProcessHost::default();
        host.enable_standalone_shutdown();
        match default_artifact_cache_directory() {
            Some(cache_directory) => run_executable_entry_cached(
                Path::new(&entry),
                stdlib_root,
                host::modules(),
                &PreludeSymbols::default(),
                &mut host,
                cache_directory,
            ),
            None => run_executable_entry(
                Path::new(&entry),
                stdlib_root,
                host::modules(),
                &PreludeSymbols::default(),
                &mut host,
            ),
        }
    }
    .map_err(format_run_failure)?;
    match result {
        RuntimeValue::Null => Ok(0),
        RuntimeValue::Integer(status) => Ok(status.rem_euclid(256) as u8),
        _ => Err("entry function must return void or int".to_owned()),
    }
}

fn usage() -> String {
    "usage: vj run <entry.vj> [--stdlib <directory>] | vj build-info".to_owned()
}

fn format_run_failure(failure: RunFailure) -> String {
    match failure {
        RunFailure::Resolver(message) => message,
        RunFailure::Frontend(failures) => failures
            .into_iter()
            .map(|failure| {
                let location = failure
                    .byte_offset
                    .map_or_else(String::new, |offset| format!(" at byte {offset}"));
                format!(
                    "{}: {:?}{location}: {}",
                    failure.path.display(),
                    failure.phase,
                    failure.message
                )
            })
            .collect::<Vec<_>>()
            .join("\n"),
        RunFailure::Semantic(diagnostics) => diagnostics
            .into_iter()
            .map(|diagnostic| {
                format!(
                    "{}:{}: {:?}: {}",
                    diagnostic.path.display(),
                    diagnostic.byte_offset,
                    diagnostic.code,
                    diagnostic.message
                )
            })
            .collect::<Vec<_>>()
            .join("\n"),
        other => format!("{other:?}"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cli_rejects_unknown_commands_and_extra_arguments() {
        crate::isolate_test!(
            cli_rejects_unknown_commands_and_extra_arguments,
            __isolated_body_cli_rejects_unknown_commands_and_extra_arguments
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_cli_rejects_unknown_commands_and_extra_arguments() {
        assert!(run_cli(["build".into()]).is_err());
        assert!(run_cli(["run".into(), "main.vj".into(), "extra".into()]).is_err());
        assert_eq!(run_cli(["build-info".into()]).unwrap(), 0);
        assert!(run_cli(["build-info".into(), "extra".into()]).is_err());
    }
}
