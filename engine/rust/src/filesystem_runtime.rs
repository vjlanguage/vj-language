//! Filesystem operations shared by the process host and its async entry points.

use std::collections::hash_map::DefaultHasher;
use std::collections::{HashMap, HashSet};
use std::fs::{self, File, Metadata, OpenOptions};
use std::hash::{Hash, Hasher};
use std::io::{self, Write};
use std::path::{Component, Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

static NEXT_PRIVATE_TEMPORARY: AtomicU64 = AtomicU64::new(1);
const OWNED_FILE_LOCK_COUNT: usize = 64;

use crate::execution::WeakCancellationScope;

#[derive(Clone, Copy)]
pub(crate) enum AsyncOperation {
    Exists,
    IsFile,
    IsDirectory,
    CreateDirectory,
    WriteBytes,
    WritePrivateBytes,
    WriteBytesNew,
    RemoveFile,
    CommitFile,
    TryLock,
    Unlock,
}

pub(crate) struct ScopedResources {
    scopes: HashMap<usize, ScopeResources>,
    owned_file_locks: Arc<Vec<Mutex<()>>>,
}

struct ScopeResources {
    scope: Option<WeakCancellationScope>,
    owned_files: HashSet<PathBuf>,
    locks: HashMap<PathBuf, File>,
}

impl Default for ScopedResources {
    fn default() -> Self {
        Self {
            scopes: HashMap::new(),
            owned_file_locks: Arc::new(
                (0..OWNED_FILE_LOCK_COUNT).map(|_| Mutex::new(())).collect(),
            ),
        }
    }
}

impl Default for ScopeResources {
    fn default() -> Self {
        Self {
            scope: None,
            owned_files: HashSet::new(),
            locks: HashMap::new(),
        }
    }
}

impl ScopedResources {
    pub(crate) fn is_empty(&self) -> bool {
        self.scopes.is_empty()
    }

    fn entry(&mut self, scope: &WeakCancellationScope) -> &mut ScopeResources {
        let resources = self.scopes.entry(scope.identity()).or_default();
        resources.scope.get_or_insert_with(|| scope.clone());
        resources
    }
}

pub(crate) fn prune_scopes(resources: &Mutex<ScopedResources>) {
    let (locks, cancelled_files) = {
        let mut resources = lock_resources(resources);
        resources.scopes.retain(|_, owned| {
            owned
                .scope
                .as_ref()
                .is_some_and(|scope| scope.is_cancelled() || scope.is_alive())
        });
        let cancelled_files = resources
            .scopes
            .iter()
            .filter(|(_, owned)| {
                owned
                    .scope
                    .as_ref()
                    .is_some_and(WeakCancellationScope::is_cancelled)
            })
            .flat_map(|(identity, owned)| {
                owned
                    .owned_files
                    .iter()
                    .cloned()
                    .map(|path| (*identity, path))
                    .collect::<Vec<_>>()
            })
            .collect::<Vec<_>>();
        (resources.owned_file_locks.clone(), cancelled_files)
    };

    for (identity, path) in cancelled_files {
        let _path_guard = locks[path_lock_index(&path)]
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        let mut resources = lock_resources(resources);
        let should_remove = resources.scopes.get_mut(&identity).is_some_and(|owned| {
            owned
                .scope
                .as_ref()
                .is_some_and(WeakCancellationScope::is_cancelled)
                && owned.owned_files.remove(&path)
        });
        if should_remove {
            let _ = fs::remove_file(&path);
        }
    }

    lock_resources(resources).scopes.retain(|_, owned| {
        owned
            .scope
            .as_ref()
            .is_some_and(|scope| !scope.is_cancelled() && scope.is_alive())
    });
}

pub(crate) fn run_async(
    cwd: &Path,
    scope: &WeakCancellationScope,
    operation: AsyncOperation,
    raw_path: &str,
    contents: &[u8],
    resources: &Mutex<ScopedResources>,
) -> Result<bool, String> {
    prune_scopes(resources);
    if scope.is_cancelled() || !scope.is_alive() {
        return Err("filesystem operation was cancelled with its execution scope".to_owned());
    }
    if contents.len() > 0
        && !matches!(
            operation,
            AsyncOperation::WriteBytes
                | AsyncOperation::WritePrivateBytes
                | AsyncOperation::WriteBytesNew
        )
    {
        return Err("filesystem operation does not accept byte contents".to_owned());
    }
    let path = resolve_path(cwd, raw_path).map_err(|error| error.to_string())?;

    if matches!(
        operation,
        AsyncOperation::WriteBytes
            | AsyncOperation::WritePrivateBytes
            | AsyncOperation::WriteBytesNew
            | AsyncOperation::RemoveFile
            | AsyncOperation::CommitFile
    ) {
        let ownership_path = ownership_path(&path);
        let locks = lock_resources(resources).owned_file_locks.clone();
        let _path_guard = locks[path_lock_index(&ownership_path)]
            .lock()
            .unwrap_or_else(std::sync::PoisonError::into_inner);
        if scope.is_cancelled() || !scope.is_alive() {
            return Err("filesystem operation was cancelled with its execution scope".to_owned());
        }

        return match operation {
            AsyncOperation::WriteBytes => {
                write_bytes(&path, contents)
                    .map_err(|error| format!("filesystem operation failed: {error}"))?;
                forget_owned_file(&mut lock_resources(resources), &ownership_path);
                Ok(true)
            }
            AsyncOperation::WritePrivateBytes => {
                let result = write_private_bytes(&path, contents)
                    .map(|()| true)
                    .map_err(|error| format!("filesystem operation failed: {error}"))?;
                forget_owned_file(&mut lock_resources(resources), &ownership_path);
                Ok(result)
            }
            AsyncOperation::WriteBytesNew => {
                let created = write_bytes_new(&path, contents)
                    .map_err(|error| format!("filesystem operation failed: {error}"))?;
                if !created {
                    return Ok(false);
                }
                if scope.is_cancelled() || !scope.is_alive() {
                    let _ = fs::remove_file(&path);
                    return Ok(false);
                }
                let mut resources = lock_resources(resources);
                forget_owned_file(&mut resources, &ownership_path);
                resources.entry(scope).owned_files.insert(ownership_path);
                Ok(true)
            }
            AsyncOperation::RemoveFile => {
                let removed = remove_file(&path)
                    .map_err(|error| format!("filesystem operation failed: {error}"))?;
                forget_owned_file(&mut lock_resources(resources), &ownership_path);
                Ok(removed)
            }
            AsyncOperation::CommitFile => Ok(lock_resources(resources)
                .scopes
                .get_mut(&scope.identity())
                .is_some_and(|owned| owned.owned_files.remove(&ownership_path))),
            _ => unreachable!(),
        };
    }

    let result = match operation {
        AsyncOperation::Exists => exists(&path),
        AsyncOperation::IsFile => is_file(&path),
        AsyncOperation::IsDirectory => is_directory(&path),
        AsyncOperation::CreateDirectory => create_directory(&path),
        AsyncOperation::WriteBytes
        | AsyncOperation::WritePrivateBytes
        | AsyncOperation::WriteBytesNew
        | AsyncOperation::RemoveFile
        | AsyncOperation::CommitFile => unreachable!(),
        AsyncOperation::TryLock => {
            let lock_path = lexical_normalize(path.clone());
            let Some(file) = try_lock(&lock_path) else {
                return Ok(false);
            };
            let mut resources = lock_resources(resources);
            if scope.is_cancelled() || !scope.is_alive() {
                return Ok(false);
            }
            resources.entry(scope).locks.insert(lock_path, file);
            Ok(true)
        }
        AsyncOperation::Unlock => {
            let lock_path = lexical_normalize(path.clone());
            let mut resources = lock_resources(resources);
            Ok(resources
                .scopes
                .get_mut(&scope.identity())
                .is_some_and(|owned| owned.locks.remove(&lock_path).is_some()))
        }
    }
    .map_err(|error| format!("filesystem operation failed: {error}"))?;

    Ok(result)
}

pub(crate) fn run_sync(
    cwd: &Path,
    operation: AsyncOperation,
    raw_path: &str,
    contents: &[u8],
    resources: &Mutex<ScopedResources>,
) -> Result<bool, String> {
    if !matches!(
        operation,
        AsyncOperation::WriteBytes | AsyncOperation::WriteBytesNew | AsyncOperation::RemoveFile
    ) || (!contents.is_empty() && matches!(operation, AsyncOperation::RemoveFile))
    {
        return Err(
            "synchronous filesystem mutation has an invalid operation or payload".to_owned(),
        );
    }
    prune_scopes(resources);
    let path = resolve_path(cwd, raw_path).map_err(|error| error.to_string())?;
    let ownership_path = ownership_path(&path);
    let locks = lock_resources(resources).owned_file_locks.clone();
    let _path_guard = locks[path_lock_index(&ownership_path)]
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner);

    match operation {
        AsyncOperation::WriteBytes => {
            write_bytes(&path, contents)
                .map_err(|error| format!("filesystem operation failed: {error}"))?;
            forget_owned_file(&mut lock_resources(resources), &ownership_path);
            Ok(true)
        }
        AsyncOperation::WriteBytesNew => {
            let created = write_bytes_new(&path, contents)
                .map_err(|error| format!("filesystem operation failed: {error}"))?;
            if created {
                forget_owned_file(&mut lock_resources(resources), &ownership_path);
            }
            Ok(created)
        }
        AsyncOperation::RemoveFile => {
            let removed = remove_file(&path)
                .map_err(|error| format!("filesystem operation failed: {error}"))?;
            forget_owned_file(&mut lock_resources(resources), &ownership_path);
            Ok(removed)
        }
        _ => unreachable!(),
    }
}

fn forget_owned_file(resources: &mut ScopedResources, path: &Path) {
    for owned in resources.scopes.values_mut() {
        owned.owned_files.remove(path);
    }
}

fn path_lock_index(path: &Path) -> usize {
    let mut hasher = DefaultHasher::new();
    path.hash(&mut hasher);
    (hasher.finish() as usize) % OWNED_FILE_LOCK_COUNT
}

fn ownership_path(path: &Path) -> PathBuf {
    let Some(file_name) = path.file_name() else {
        return lexical_normalize(path.to_path_buf());
    };
    if let Some(parent) = path.parent()
        && let Ok(parent) = fs::canonicalize(parent)
    {
        return parent.join(file_name);
    }
    lexical_normalize(path.to_path_buf())
}

fn lock_resources(
    resources: &Mutex<ScopedResources>,
) -> std::sync::MutexGuard<'_, ScopedResources> {
    resources
        .lock()
        .unwrap_or_else(std::sync::PoisonError::into_inner)
}

pub(crate) fn resolve_path(cwd: &Path, raw: &str) -> io::Result<PathBuf> {
    if raw.is_empty() || raw.contains('\0') {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "filesystem path is empty or contains NUL",
        ));
    }
    let path = Path::new(raw);
    Ok(if path.is_absolute() {
        path.to_path_buf()
    } else {
        cwd.join(path)
    })
}

pub(crate) fn absolute_path(cwd: &Path, raw: &str) -> io::Result<PathBuf> {
    resolve_path(cwd, raw).map(lexical_normalize)
}

fn lexical_normalize(path: PathBuf) -> PathBuf {
    let mut normalized = PathBuf::new();
    for component in path.components() {
        match component {
            Component::Prefix(prefix) => normalized.push(prefix.as_os_str()),
            Component::RootDir => normalized.push(component.as_os_str()),
            Component::CurDir => {}
            Component::ParentDir => {
                if !normalized.pop() && !path.is_absolute() {
                    normalized.push(component.as_os_str());
                }
            }
            Component::Normal(value) => normalized.push(value),
        }
    }
    normalized
}

pub(crate) fn metadata(path: &Path) -> io::Result<Metadata> {
    fs::metadata(path)
}

pub(crate) fn exists(path: &Path) -> io::Result<bool> {
    match fs::metadata(path) {
        Ok(_) => Ok(true),
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::NotADirectory
            ) =>
        {
            Ok(false)
        }
        Err(error) => Err(error),
    }
}

pub(crate) fn is_file(path: &Path) -> io::Result<bool> {
    match fs::metadata(path) {
        Ok(metadata) => Ok(metadata.is_file()),
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::NotADirectory
            ) =>
        {
            Ok(false)
        }
        Err(error) => Err(error),
    }
}

pub(crate) fn is_directory(path: &Path) -> io::Result<bool> {
    match fs::metadata(path) {
        Ok(metadata) => Ok(metadata.is_dir()),
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::NotADirectory
            ) =>
        {
            Ok(false)
        }
        Err(error) => Err(error),
    }
}

pub(crate) fn create_directory(path: &Path) -> io::Result<bool> {
    match fs::metadata(path) {
        Ok(metadata) => return Ok(metadata.is_dir()),
        Err(error) if error.kind() == io::ErrorKind::NotFound => {}
        Err(error) => return Err(error),
    }
    match fs::create_dir(path) {
        Ok(()) => Ok(true),
        Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {
            fs::metadata(path).map(|metadata| metadata.is_dir())
        }
        Err(error) => Err(error),
    }
}

pub(crate) fn write_bytes(path: &Path, contents: &[u8]) -> io::Result<()> {
    fs::write(path, contents)
}

pub(crate) fn write_bytes_new(path: &Path, contents: &[u8]) -> io::Result<bool> {
    let mut file = match OpenOptions::new().write(true).create_new(true).open(path) {
        Ok(file) => file,
        Err(error) if error.kind() == io::ErrorKind::AlreadyExists => return Ok(false),
        Err(error) => return Err(error),
    };
    if let Err(error) = file.write_all(contents) {
        drop(file);
        let _ = fs::remove_file(path);
        return Err(error);
    }
    Ok(true)
}

#[cfg(unix)]
pub(crate) fn write_private_bytes(path: &Path, contents: &[u8]) -> io::Result<()> {
    use std::os::unix::fs::{OpenOptionsExt as _, PermissionsExt as _};

    let parent = path.parent().unwrap_or_else(|| Path::new("."));
    let name = path.file_name().ok_or_else(|| {
        io::Error::new(io::ErrorKind::InvalidInput, "private file path has no name")
    })?;
    let mut last_collision = None;
    for _ in 0..128 {
        let sequence = NEXT_PRIVATE_TEMPORARY.fetch_add(1, Ordering::Relaxed);
        let mut temporary_name = name.to_os_string();
        temporary_name.push(format!(".{}.{}.tmp", std::process::id(), sequence));
        let temporary = parent.join(temporary_name);
        let mut file = match OpenOptions::new()
            .write(true)
            .create_new(true)
            .mode(0o600)
            .open(&temporary)
        {
            Ok(file) => file,
            Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {
                last_collision = Some(error);
                continue;
            }
            Err(error) => return Err(error),
        };
        let result = file
            .set_permissions(fs::Permissions::from_mode(0o600))
            .and_then(|()| file.write_all(contents));
        drop(file);
        if let Err(error) = result {
            let _ = fs::remove_file(&temporary);
            return Err(error);
        }
        if let Err(error) = fs::rename(&temporary, path) {
            let _ = fs::remove_file(&temporary);
            return Err(error);
        }
        return Ok(());
    }
    Err(last_collision.unwrap_or_else(|| {
        io::Error::new(
            io::ErrorKind::AlreadyExists,
            "could not allocate private temporary file",
        )
    }))
}

#[cfg(not(unix))]
pub(crate) fn write_private_bytes(_path: &Path, _contents: &[u8]) -> io::Result<()> {
    Err(io::Error::new(
        io::ErrorKind::Unsupported,
        "atomic private filesystem replacement is unsupported on this target",
    ))
}

pub(crate) fn remove_file(path: &Path) -> io::Result<bool> {
    match fs::symlink_metadata(path) {
        Ok(metadata) if !(metadata.is_file() || metadata.file_type().is_symlink()) => {
            return Ok(false);
        }
        Err(error)
            if matches!(
                error.kind(),
                io::ErrorKind::NotFound | io::ErrorKind::NotADirectory
            ) =>
        {
            return Ok(true);
        }
        Err(error) => return Err(error),
        _ => {}
    }
    match fs::remove_file(path) {
        Ok(()) => Ok(true),
        Err(error) if error.kind() == io::ErrorKind::NotFound => Ok(true),
        Err(error) => Err(error),
    }
}

pub(crate) fn read_text(path: &Path) -> io::Result<String> {
    if !fs::metadata(path)?.is_file() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "filesystem entry is not a regular file",
        ));
    }
    String::from_utf8(fs::read(path)?)
        .map_err(|error| io::Error::new(io::ErrorKind::InvalidData, error))
}

#[cfg(unix)]
pub(crate) fn try_lock(path: &Path) -> Option<File> {
    use std::os::unix::fs::OpenOptionsExt as _;

    let file = OpenOptions::new()
        .read(true)
        .write(true)
        .create(true)
        .mode(0o600)
        .custom_flags(libc::O_NOFOLLOW | libc::O_NONBLOCK)
        .open(path)
        .ok()?;
    if !file.metadata().ok()?.is_file() || file.try_lock().is_err() {
        return None;
    }
    Some(file)
}

#[cfg(not(unix))]
pub(crate) fn try_lock(_path: &Path) -> Option<File> {
    None
}

#[cfg(test)]
mod tests {
    use super::{
        NEXT_PRIVATE_TEMPORARY, absolute_path, create_directory, remove_file, write_bytes,
    };
    use std::fs;
    use std::io;
    use std::path::{Path, PathBuf};
    use std::sync::atomic::Ordering;

    static NEXT_TEST_ROOT: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(1);

    struct TestRoot(PathBuf);

    impl TestRoot {
        fn new() -> Self {
            loop {
                let path = std::env::temp_dir().join(format!(
                    "vj-filesystem-runtime-{}-{}",
                    std::process::id(),
                    NEXT_TEST_ROOT.fetch_add(1, Ordering::Relaxed)
                ));
                match fs::create_dir(&path) {
                    Ok(()) => return Self(path),
                    Err(error) if error.kind() == io::ErrorKind::AlreadyExists => continue,
                    Err(error) => panic!("create isolated filesystem test root: {error}"),
                }
            }
        }
    }

    impl Drop for TestRoot {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn concurrently_allocated_test_roots_are_disjoint() {
        crate::isolate_test!(
            concurrently_allocated_test_roots_are_disjoint,
            __isolated_body_concurrently_allocated_test_roots_are_disjoint
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_concurrently_allocated_test_roots_are_disjoint() {
        let roots = (0..8)
            .map(|_| std::thread::spawn(TestRoot::new))
            .map(|worker| worker.join().expect("allocate test root"))
            .collect::<Vec<_>>();
        let unique = roots
            .iter()
            .map(|root| root.0.clone())
            .collect::<std::collections::HashSet<_>>();

        assert_eq!(unique.len(), roots.len());
    }

    #[test]
    fn remove_file_contract_is_idempotent_and_entry_safe() {
        crate::isolate_test!(
            remove_file_contract_is_idempotent_and_entry_safe,
            __isolated_body_remove_file_contract_is_idempotent_and_entry_safe
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_remove_file_contract_is_idempotent_and_entry_safe() {
        let root = TestRoot::new();
        assert!(super::resolve_path(&root.0, "").is_err());
        assert!(super::resolve_path(&root.0, "bad\0path").is_err());
        assert!(remove_file(&root.0.join("missing")).expect("remove missing path"));
        let directory = root.0.join("directory");
        fs::create_dir(&directory).expect("create test directory");

        assert!(!remove_file(&directory).expect("remove directory entry"));
        assert!(directory.is_dir(), "removeFile must preserve directories");

        #[cfg(unix)]
        {
            use std::os::unix::fs::symlink;

            let directory_link = root.0.join("directory-link");
            symlink(&directory, &directory_link).expect("create directory symlink");
            assert!(remove_file(&directory_link).expect("remove directory symlink"));
            assert!(
                directory.is_dir(),
                "removeFile must preserve symlink targets"
            );
            assert!(fs::symlink_metadata(&directory_link).is_err());

            let file = root.0.join("file");
            let file_link = root.0.join("file-link");
            fs::write(&file, b"payload").expect("create symlink target file");
            symlink(&file, &file_link).expect("create file symlink");
            assert!(remove_file(&file_link).expect("remove file symlink"));
            assert!(
                file.is_file(),
                "removeFile must unlink the entry, not its target"
            );
            assert!(fs::symlink_metadata(&file_link).is_err());
        }

        let file = root.0.join("regular-file");
        fs::write(&file, b"payload").expect("create regular file");
        assert!(remove_file(&file).expect("remove regular file"));
        assert!(!file.exists());

        let too_long = root.0.join("x".repeat(5000));
        assert!(remove_file(&too_long).is_err());
    }

    #[test]
    fn create_directory_is_idempotent_and_rejects_file_entries() {
        crate::isolate_test!(
            create_directory_is_idempotent_and_rejects_file_entries,
            __isolated_body_create_directory_is_idempotent_and_rejects_file_entries
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_create_directory_is_idempotent_and_rejects_file_entries() {
        let root = TestRoot::new();
        let directory = root.0.join("directory");

        assert!(super::resolve_path(&root.0, "").is_err());
        assert!(super::resolve_path(&root.0, "bad\0path").is_err());
        assert!(create_directory(&directory).expect("create directory"));
        assert!(create_directory(&directory).expect("accept existing directory"));
        assert!(directory.is_dir());

        let file = root.0.join("file");
        fs::write(&file, b"preserve").expect("create file entry");
        assert!(!create_directory(&file).expect("reject existing non-directory"));
        assert_eq!(fs::read(&file).expect("read unchanged file"), b"preserve");
    }

    #[test]
    fn write_bytes_preserves_embedded_nul_payload() {
        crate::isolate_test!(
            write_bytes_preserves_embedded_nul_payload,
            __isolated_body_write_bytes_preserves_embedded_nul_payload
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_write_bytes_preserves_embedded_nul_payload() {
        let root = TestRoot::new();
        let path = root.0.join("binary-payload");
        let payload = b"left\0right";

        write_bytes(&path, payload).expect("write payload");

        assert_eq!(fs::read(path).expect("read payload"), payload);
    }

    #[test]
    fn absolute_path_normalizes_trailing_separator() {
        crate::isolate_test!(
            absolute_path_normalizes_trailing_separator,
            __isolated_body_absolute_path_normalizes_trailing_separator
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_absolute_path_normalizes_trailing_separator() {
        let cwd = Path::new("/tmp/vj-absolute-path");
        assert_eq!(
            absolute_path(cwd, "nested/").expect("make lexical path absolute"),
            cwd.join("nested")
        );
    }

    #[test]
    fn read_text_rejects_invalid_utf8() {
        crate::isolate_test!(
            read_text_rejects_invalid_utf8,
            __isolated_body_read_text_rejects_invalid_utf8
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_read_text_rejects_invalid_utf8() {
        let root = std::env::temp_dir().join(format!(
            "vj-read-text-invalid-{}-{}",
            std::process::id(),
            NEXT_PRIVATE_TEMPORARY.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&root).expect("create isolated readText test root");
        struct Root(PathBuf);
        impl Drop for Root {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }
        let _root = Root(root.clone());
        let path = root.join("invalid.txt");
        fs::write(&path, [0xc0, 0xaf]).expect("write invalid UTF-8 bytes");

        let error = super::read_text(&path).expect_err("reject invalid UTF-8 text");

        assert_eq!(error.kind(), io::ErrorKind::InvalidData);
    }
}
