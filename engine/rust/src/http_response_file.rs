//! Open regular files used as HTTP response representations.

use std::io;
use std::path::Path;

pub(crate) async fn open_response_file(
    path: &str,
    remove_file_after_open: bool,
) -> Result<Option<(tokio::fs::File, u64)>, io::Error> {
    let path = Path::new(path);
    // Opening a FIFO can wait for a writer, so reject non-regular paths first.
    match tokio::fs::metadata(path).await {
        Ok(metadata) if metadata.is_file() => {}
        Ok(_) => return Ok(None),
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::PermissionDenied
            ) =>
        {
            return Ok(None);
        }
        Err(error) => return Err(error),
    }

    let file = match tokio::fs::File::open(path).await {
        Ok(file) => file,
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::PermissionDenied
            ) =>
        {
            return Ok(None);
        }
        Err(error) => return Err(error),
    };
    let metadata = file.metadata().await?;
    if !metadata.is_file() {
        return Ok(None);
    }
    let representation_length = metadata.len();
    if remove_file_after_open {
        tokio::fs::remove_file(path).await.map_err(|error| {
            io::Error::new(
                error.kind(),
                format!("HTTP temporary file could not be removed after opening: {error}"),
            )
        })?;
    }
    Ok(Some((file, representation_length)))
}

#[cfg(test)]
mod tests {
    #[cfg(unix)]
    use super::open_response_file;
    #[cfg(unix)]
    use std::path::PathBuf;
    #[cfg(unix)]
    use std::process::Command;
    #[cfg(unix)]
    use std::sync::atomic::{AtomicU64, Ordering};

    #[cfg(unix)]
    static NEXT_PATH: AtomicU64 = AtomicU64::new(0);

    #[cfg(unix)]
    struct TemporaryPath(PathBuf);

    #[cfg(unix)]
    impl Drop for TemporaryPath {
        fn drop(&mut self) {
            let _ = std::fs::remove_file(&self.0);
        }
    }

    #[cfg(unix)]
    fn temporary_path(name: &str) -> PathBuf {
        std::env::temp_dir().join(format!(
            "vj-http-response-file-{name}-{}-{}",
            std::process::id(),
            NEXT_PATH.fetch_add(1, Ordering::Relaxed)
        ))
    }

    #[cfg(unix)]
    #[test]
    fn fifo_is_rejected_before_open_can_wait_for_a_writer() {
        crate::isolated_test_process::run(
            "http-response-file-fifo",
            "http_response_file::tests::fifo_is_rejected_before_open_can_wait_for_a_writer",
            || {
                let path = TemporaryPath(temporary_path("fifo"));
                let status = Command::new("mkfifo").arg(&path.0).status().unwrap();
                assert!(status.success());

                let runtime = tokio::runtime::Builder::new_current_thread()
                    .build()
                    .unwrap();
                let result = runtime.block_on(open_response_file(path.0.to_str().unwrap(), false));
                assert!(result.unwrap().is_none());
            },
        );
    }
}
