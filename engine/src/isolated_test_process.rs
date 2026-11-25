use std::fs;
use std::future::Future;
#[cfg(unix)]
use std::os::unix::fs::PermissionsExt;
use std::process::Command;
use std::sync::atomic::{AtomicU64, Ordering};

const ISOLATED_TEST_MODULE: &str = "VJ_ISOLATED_TEST_MODULE";
const ISOLATED_TEST_PARENT_PID: &str = "VJ_ISOLATED_TEST_PARENT_PID";

pub(crate) fn run(module: &str, test_name: &str, test: impl FnOnce()) {
    if is_isolated_child(module) {
        test();
        return;
    }

    run_in_child_process(module, test_name);
}

pub(crate) fn run_path(test_path: &str, test: impl FnOnce()) {
    let test_name = test_name_without_crate_prefix(test_path);
    run(test_path, test_name, test);
}

pub(crate) async fn run_async_path(test_path: &str, test: impl Future<Output = ()>) {
    if is_isolated_child(test_path) {
        test.await;
        return;
    }

    run_in_child_process(test_path, test_name_without_crate_prefix(test_path));
}

fn is_isolated_child(module: &str) -> bool {
    let child_module = std::env::var(ISOLATED_TEST_MODULE).ok();
    let parent_pid = std::env::var(ISOLATED_TEST_PARENT_PID)
        .ok()
        .and_then(|value| value.parse::<u32>().ok());
    child_module.as_deref() == Some(module)
        && parent_pid.is_some_and(|parent_pid| parent_pid != std::process::id())
}

fn test_name_without_crate_prefix(test_path: &str) -> &str {
    test_path
        .split_once("::")
        .map_or(test_path, |(_, test_name)| test_name)
}

fn run_in_child_process(module: &str, test_name: &str) {
    static NEXT_ID: AtomicU64 = AtomicU64::new(0);
    let temporary_root = loop {
        let candidate = std::env::temp_dir().join(format!(
            "vj-isolated-test-{}-{}",
            std::process::id(),
            NEXT_ID.fetch_add(1, Ordering::Relaxed)
        ));
        match fs::create_dir(&candidate) {
            Ok(()) => break candidate,
            Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => continue,
            Err(error) => panic!("create isolated test temporary directory: {error}"),
        }
    };
    #[cfg(unix)]
    fs::set_permissions(&temporary_root, fs::Permissions::from_mode(0o700))
        .expect("restrict isolated test temporary directory");
    let home = temporary_root.join("home");
    let xdg_cache = temporary_root.join("xdg").join("cache");
    let xdg_config = temporary_root.join("xdg").join("config");
    let xdg_data = temporary_root.join("xdg").join("data");
    let xdg_state = temporary_root.join("xdg").join("state");
    let xdg_runtime = temporary_root.join("xdg").join("runtime");
    for directory in [
        &home,
        &xdg_cache,
        &xdg_config,
        &xdg_data,
        &xdg_state,
        &xdg_runtime,
    ] {
        fs::create_dir_all(directory).expect("create isolated test environment directory");
    }
    #[cfg(unix)]
    fs::set_permissions(&xdg_runtime, fs::Permissions::from_mode(0o700))
        .expect("restrict isolated XDG runtime directory");

    let mut command = Command::new(std::env::current_exe().expect("locate test harness"));
    command
        .current_dir(&temporary_root)
        .args(["--exact", test_name, "--nocapture"])
        .env_clear()
        .env(ISOLATED_TEST_MODULE, module)
        .env(ISOLATED_TEST_PARENT_PID, std::process::id().to_string())
        .env("HOME", &home)
        .env("XDG_CACHE_HOME", &xdg_cache)
        .env("XDG_CONFIG_HOME", &xdg_config)
        .env("XDG_DATA_HOME", &xdg_data)
        .env("XDG_STATE_HOME", &xdg_state)
        .env("XDG_RUNTIME_DIR", &xdg_runtime)
        .env("TMPDIR", &temporary_root)
        .env("TMP", &temporary_root)
        .env("TEMP", &temporary_root);

    for name in [
        "LD_LIBRARY_PATH",
        "DYLD_LIBRARY_PATH",
        "DYLD_FALLBACK_LIBRARY_PATH",
    ] {
        if let Some(value) = std::env::var_os(name) {
            command.env(name, value);
        }
    }
    #[cfg(windows)]
    for name in ["PATH", "SYSTEMROOT"] {
        if let Some(value) = std::env::var_os(name) {
            command.env(name, value);
        }
    }

    let status = command.status();
    let cleanup = fs::remove_dir_all(&temporary_root);

    let status = status.expect("launch isolated test process");
    cleanup.expect("remove isolated test temporary directory");
    assert!(
        status.success(),
        "isolated test process failed: {test_name}"
    );
}

#[cfg(test)]
#[macro_export]
macro_rules! isolate_test {
    ($test_name:ident, $test_body:ident) => {
        $crate::isolated_test_process::run_path(
            concat!(module_path!(), "::", stringify!($test_name)),
            $test_body,
        );
    };
}

#[cfg(test)]
#[macro_export]
macro_rules! isolate_async_test {
    ($test_name:ident, $test_body:ident) => {
        $crate::isolated_test_process::run_async_path(
            concat!(module_path!(), "::", stringify!($test_name)),
            $test_body(),
        )
        .await;
    };
}

#[cfg(test)]
mod tests {
    use super::run;
    use std::fs;
    use std::path::PathBuf;

    #[test]
    fn relative_files_use_the_module_scratch_directory() {
        run(
            "isolated-test-process-relative-working-directory",
            "isolated_test_process::tests::relative_files_use_the_module_scratch_directory",
            || {
                let scratch = PathBuf::from(std::env::var_os("TMPDIR").unwrap());
                assert_eq!(
                    std::env::current_dir().unwrap(),
                    fs::canonicalize(&scratch).unwrap()
                );
                assert!(
                    scratch
                        .file_name()
                        .unwrap()
                        .to_string_lossy()
                        .bytes()
                        .all(|byte| byte.is_ascii_alphanumeric() || byte == b'-')
                );
                for name in [
                    "HOME",
                    "XDG_CACHE_HOME",
                    "XDG_CONFIG_HOME",
                    "XDG_DATA_HOME",
                    "XDG_STATE_HOME",
                    "XDG_RUNTIME_DIR",
                ] {
                    let path = PathBuf::from(std::env::var_os(name).unwrap());
                    assert!(path.starts_with(&scratch), "{name} escaped module scratch");
                    assert!(path.is_dir(), "{name} is not a directory");
                }

                fs::write("relative-artifact", b"module-owned").unwrap();
                assert_eq!(
                    fs::read(scratch.join("relative-artifact")).unwrap(),
                    b"module-owned"
                );
            },
        );
    }
}
