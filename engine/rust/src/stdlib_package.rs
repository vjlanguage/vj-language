use crate::syntax;
use std::cell::RefCell;
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::Arc;

pub const FILE_NAME: &str = "stdlib.vjp";
const MAGIC: &[u8] = b"VJRSTD\x02";

pub(crate) type Modules = BTreeMap<PathBuf, syntax::Module>;

pub fn build(root: &Path, output: &Path) -> Result<(), String> {
    let mut modules = Modules::new();
    compile_directory(root, root, &mut modules).map_err(|error| error.to_string())?;
    if modules.is_empty() {
        return Err("standard library has no modules".to_owned());
    }
    let mut bytes = MAGIC.to_vec();
    serde_json::to_writer(&mut bytes, &modules).map_err(|error| error.to_string())?;
    fs::write(output, bytes).map_err(|error| error.to_string())
}

fn compile_directory(root: &Path, directory: &Path, modules: &mut Modules) -> std::io::Result<()> {
    for entry in fs::read_dir(directory)? {
        let entry = entry?;
        let kind = entry.file_type()?;
        let path = entry.path();
        if kind.is_dir() {
            compile_directory(root, &path, modules)?;
        } else if kind.is_file() && path.extension().is_some_and(|ext| ext == "vj") {
            let source: Arc<str> = fs::read_to_string(&path)?.into();
            let spans = RefCell::new(Vec::new());
            let mut module = syntax::parse_with_spellings(Arc::clone(&source), Some(&spans))
                .map_err(|errors| std::io::Error::other(format!("{}: {errors:?}", path.display())))?;
            // Semantic analysis and template lowering need the original spellings
            // at their offsets. The package retains these operands and the tree.
            let mut spellings = vec![b' '; source.len()];
            for span in spans.into_inner() {
                let range = span.start..span.end;
                spellings[range.clone()].copy_from_slice(&source.as_bytes()[range]);
            }
            module.source = String::from_utf8(spellings)
                .map_err(std::io::Error::other)?
                .into();
            modules.insert(path.strip_prefix(root).unwrap().to_path_buf(), module);
        }
    }
    Ok(())
}

pub(crate) fn load(root: &Path) -> Result<Modules, String> {
    let path = root.join(FILE_NAME);
    let bytes = match fs::read(&path) {
        Ok(bytes) => bytes,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(Modules::new()),
        Err(error) => return Err(format!("{}: {error}", path.display())),
    };
    let payload = bytes.strip_prefix(MAGIC)
        .ok_or_else(|| format!("{}: unsupported Rust standard-library package", path.display()))?;
    serde_json::from_slice(payload).map_err(|error| format!("{}: {error}", path.display()))
}
