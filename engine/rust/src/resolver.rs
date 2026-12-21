//! Deterministic package resolution for the replacement frontend.
//!
//! A workspace is discovered from the entry file, never from the process
//! working directory. Package imports are restricted to declared dependencies
//! and explicit exports. Relative imports remain inside their package.

use crate::module_graph::{CanonicalSourcePath, HostModuleSpec, ModuleResolver, ResolvedModule};
use serde::Deserialize;
use std::collections::BTreeMap;
use std::fs;
use std::path::{Component, Path, PathBuf};

const MANIFEST_FILE: &str = "vj.json";
const MANIFEST_VERSION: u32 = 1;

#[derive(Clone, Debug, PartialEq)]
pub struct PackageResolver {
    packages: BTreeMap<String, Package>,
    package_by_root: BTreeMap<PathBuf, String>,
    stdlib_root: PathBuf,
    stdlib_modules: crate::stdlib_package::Modules,
    extension: String,
    host_modules: BTreeMap<String, HostModuleSpec>,
    entry_source: Option<PathBuf>,
}

/// An already-discovered package input for one immutable workspace graph.
/// Paths in `dependencies`, `entry`, and `exports` are relative to the owning
/// package root; the resolver canonicalizes roots before publishing the graph.
#[derive(Clone, Debug, Eq, PartialEq)]
pub struct PackageDefinition {
    pub name: String,
    pub root: PathBuf,
    pub entry: String,
    pub exports: BTreeMap<String, String>,
    pub dependencies: BTreeMap<String, String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct Package {
    name: String,
    root: PathBuf,
    exports: BTreeMap<String, PathBuf>,
    declared_dependencies: BTreeMap<String, String>,
    dependencies: BTreeMap<String, PathBuf>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
struct Manifest {
    #[serde(rename = "manifestVersion")]
    manifest_version: u32,
    #[serde(default)]
    name: Option<String>,
    #[serde(default)]
    version: Option<String>,
    #[serde(default)]
    #[serde(rename = "description")]
    _description: Option<String>,
    #[serde(default)]
    _license: Option<String>,
    #[serde(default)]
    entry: Option<String>,
    #[serde(default)]
    exports: BTreeMap<String, String>,
    #[serde(default)]
    dependencies: BTreeMap<String, Dependency>,
    #[serde(default)]
    workspace: Option<Workspace>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
struct Dependency {
    path: String,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
struct Workspace {
    members: Vec<String>,
}

impl PackageResolver {
    pub fn host_module_spec(&self, name: &str) -> Option<&HostModuleSpec> {
        self.host_modules.get(name)
    }

    /// Stable identity for package and host-resolution inputs used by a
    /// compilation artifact. This intentionally excludes source contents,
    /// which are tracked by the loaded module graph itself.
    pub fn compilation_fingerprint(&self) -> [u8; 32] {
        let mut hasher = blake3::Hasher::new();
        hash_bytes(&mut hasher, b"vj-package-resolution-v1");
        hash_path(&mut hasher, &self.stdlib_root);
        hash_bytes(&mut hasher, self.extension.as_bytes());
        for (name, package) in &self.packages {
            hash_bytes(&mut hasher, name.as_bytes());
            hash_path(&mut hasher, &package.root);
            for (export, target) in &package.exports {
                hash_bytes(&mut hasher, export.as_bytes());
                hash_path(&mut hasher, target);
            }
            for (dependency, declared_path) in &package.declared_dependencies {
                hash_bytes(&mut hasher, dependency.as_bytes());
                hash_bytes(&mut hasher, declared_path.as_bytes());
            }
            for (dependency, root) in &package.dependencies {
                hash_bytes(&mut hasher, dependency.as_bytes());
                hash_path(&mut hasher, root);
            }
        }
        for (name, module) in &self.host_modules {
            hash_bytes(&mut hasher, name.as_bytes());
            hasher.update(&module.key.abi_version.to_le_bytes());
            hasher.update(&(module.nominal_types.len() as u64).to_le_bytes());
            for nominal in &module.nominal_types {
                hash_bytes(&mut hasher, nominal.module.as_bytes());
                hash_bytes(&mut hasher, nominal.name.as_bytes());
            }
            for function in &module.functions {
                hash_bytes(&mut hasher, function.name.as_bytes());
                hash_external_type_list(&mut hasher, &function.signature.parameters);
                hash_external_type(&mut hasher, &function.signature.result);
            }
        }
        *hasher.finalize().as_bytes()
    }

    /// Construct resolution state from an explicit package graph. This is the
    /// resolver's configuration boundary; filesystem manifest discovery is a
    /// separate frontend concern.
    pub fn from_workspace(
        workspace_root: impl AsRef<Path>,
        stdlib_root: impl AsRef<Path>,
        definitions: impl IntoIterator<Item = PackageDefinition>,
        host_modules: impl IntoIterator<Item = HostModuleSpec>,
    ) -> Result<Self, String> {
        let workspace_root = canonical_root(workspace_root.as_ref(), "workspace")?;
        let stdlib_root = canonical_root(stdlib_root.as_ref(), "standard-library")?;
        let mut packages = BTreeMap::new();
        let mut package_by_root = BTreeMap::new();

        for definition in definitions {
            validate_package_name(&definition.name)?;
            if definition.name == "std" {
                return Err("the package name 'std' is reserved by the toolchain".to_owned());
            }
            let package_root = if definition.root.is_absolute() {
                definition.root.clone()
            } else {
                workspace_root.join(&definition.root)
            };
            let root = canonical_root(&package_root, "package")?;
            if !root.starts_with(&workspace_root) {
                return Err(format!(
                    "package root escapes workspace: {}",
                    root.display()
                ));
            }
            if root.starts_with(&stdlib_root) {
                return Err(
                    "application packages cannot be rooted inside the toolchain standard library"
                        .to_owned(),
                );
            }
            let entry = clean_relative_path(Path::new(&definition.entry), "package entry")?;
            let mut exports = BTreeMap::new();
            for (key, value) in definition.exports {
                let key = normalize_export_key(&key)?;
                let target = clean_relative_path(Path::new(&value), "export target")?;
                if exports.insert(key.clone(), target).is_some() {
                    return Err(format!(
                        "duplicate package export {key} in {}",
                        definition.name
                    ));
                }
            }
            if exports.get(".") != Some(&entry) {
                return Err(format!(
                    "package {} must explicitly export its entry as '.'",
                    definition.name
                ));
            }
            if packages.contains_key(&definition.name) {
                return Err(format!("duplicate package name: {}", definition.name));
            }
            if package_by_root.contains_key(&root) {
                return Err(format!(
                    "duplicate workspace package root: {}",
                    root.display()
                ));
            }
            package_by_root.insert(root.clone(), definition.name.clone());
            packages.insert(
                definition.name.clone(),
                Package {
                    name: definition.name,
                    root,
                    exports,
                    declared_dependencies: definition.dependencies,
                    dependencies: BTreeMap::new(),
                },
            );
        }

        if packages.is_empty() {
            return Err("workspace must contain at least one application package".to_owned());
        }
        Self::finish(
            packages,
            package_by_root,
            workspace_root,
            stdlib_root,
            host_modules,
        )
    }

    /// Load the package set containing `entry_source` and use `stdlib_root` as
    /// the compiler-owned root for the reserved `std.*` import namespace.
    pub fn load(
        entry_source: impl AsRef<Path>,
        stdlib_root: impl AsRef<Path>,
        host_modules: impl IntoIterator<Item = HostModuleSpec>,
    ) -> Result<Self, String> {
        let entry_source = fs::canonicalize(entry_source.as_ref()).map_err(|error| {
            format!(
                "could not resolve entry source {}: {error}",
                entry_source.as_ref().display()
            )
        })?;
        let stdlib_root = fs::canonicalize(stdlib_root.as_ref()).map_err(|error| {
            format!(
                "could not resolve standard-library root {}: {error}",
                stdlib_root.as_ref().display()
            )
        })?;
        if entry_source.starts_with(&stdlib_root) {
            return Err(
                "the application entry cannot be a toolchain standard-library source".to_owned(),
            );
        }
        let package_root = find_manifest_root(&entry_source)?;
        if package_root.starts_with(&stdlib_root) {
            return Err(
                "application packages cannot be rooted inside the toolchain standard library"
                    .to_owned(),
            );
        }
        let entry_manifest = read_manifest(&package_root)?;
        let workspace_root =
            find_workspace_root(&package_root)?.unwrap_or_else(|| package_root.clone());
        let workspace_manifest = read_manifest(&workspace_root)?;
        let member_roots = workspace_manifest
            .workspace
            .as_ref()
            .map(|workspace| workspace.members.as_slice())
            .unwrap_or(&[]);

        let mut definitions = Vec::new();
        for member in member_roots {
            let member_root = resolve_manifest_path(&workspace_root, member)?;
            if !member_root.starts_with(&workspace_root) {
                return Err(format!("workspace member escapes workspace root: {member}"));
            }
            if member_root.starts_with(&stdlib_root) {
                return Err(format!(
                    "workspace member cannot enter the toolchain standard library: {member}"
                ));
            }
            let manifest = if member_root == package_root {
                entry_manifest.clone()
            } else {
                read_manifest(&member_root)?
            };
            definitions.push(package_definition(&member_root, manifest)?);
        }
        if entry_manifest.name.is_some()
            && !definitions
                .iter()
                .any(|definition: &PackageDefinition| definition.root == package_root)
        {
            definitions.push(package_definition(&package_root, entry_manifest)?);
        }
        if !definitions
            .iter()
            .any(|definition| entry_source.starts_with(&definition.root))
        {
            return Err("entry source is not inside a declared workspace package".to_owned());
        }
        let mut resolver =
            Self::from_workspace(workspace_root, stdlib_root, definitions, host_modules)?;
        resolver.entry_source = Some(entry_source);
        Ok(resolver)
    }

    fn finish(
        mut packages: BTreeMap<String, Package>,
        package_by_root: BTreeMap<PathBuf, String>,
        workspace_root: PathBuf,
        stdlib_root: PathBuf,
        host_modules: impl IntoIterator<Item = HostModuleSpec>,
    ) -> Result<Self, String> {
        for package in packages.values_mut() {
            for (dependency_name, dependency_path) in &package.declared_dependencies {
                if dependency_name == "std" {
                    return Err("the reserved package name 'std' cannot be a dependency".to_owned());
                }
                validate_package_name(dependency_name)?;
                let dependency_root = resolve_manifest_path(&package.root, dependency_path)?;
                if !dependency_root.starts_with(&workspace_root) {
                    return Err(format!(
                        "dependency path escapes workspace root: {}",
                        dependency_path
                    ));
                }
                let Some(actual_name) = package_by_root.get(&dependency_root) else {
                    return Err(format!(
                        "dependency {dependency_name} of {} is not a workspace package",
                        package.name
                    ));
                };
                if actual_name != dependency_name {
                    return Err(format!(
                        "dependency name {dependency_name} resolves to package {actual_name}"
                    ));
                }
                package
                    .dependencies
                    .insert(dependency_name.clone(), dependency_root);
            }
        }

        let mut registered_host_modules = BTreeMap::new();
        for host_module in host_modules {
            host_module.validate()?;
            if registered_host_modules
                .insert(host_module.key.name.clone(), host_module)
                .is_some()
            {
                return Err("toolchain host interface contains a duplicate module".to_owned());
            }
        }

        let resolver = Self {
            packages,
            package_by_root,
            stdlib_modules: crate::stdlib_package::load(&stdlib_root)?,
            stdlib_root,
            extension: ".vj".to_owned(),
            host_modules: registered_host_modules,
            entry_source: None,
        };
        Ok(resolver)
    }

    pub fn entry_source(&self) -> Option<&Path> {
        self.entry_source.as_deref()
    }

    fn package_for_importer(&self, importer: &Path) -> Result<&Package, String> {
        let root = self
            .package_by_root
            .keys()
            .filter(|root| importer.starts_with(root))
            .max_by_key(|root| root.components().count())
            .ok_or_else(|| {
                format!(
                    "importing source {} is outside the workspace",
                    importer.display()
                )
            })?;
        let name = &self.package_by_root[root];
        Ok(&self.packages[name])
    }

    fn resolve_relative(
        &self,
        importer: &Path,
        specifier: &str,
    ) -> Result<CanonicalSourcePath, String> {
        let package = self.package_for_importer(importer)?;
        let parent = importer
            .parent()
            .ok_or_else(|| "importing source has no parent directory".to_owned())?;
        let mut path = parent.join(specifier);
        append_extension(&mut path, &self.extension);
        let target = canonical_within(&package.root, &path, "relative import")?;
        if !importer.starts_with(&self.stdlib_root)
            && target.as_path().starts_with(&self.stdlib_root)
        {
            return Err(
                "application modules cannot reach toolchain sources through relative imports"
                    .to_owned(),
            );
        }
        Ok(target)
    }

    fn resolve_standard(&self, specifier: &str) -> Result<CanonicalSourcePath, String> {
        let Some(module) = specifier.strip_prefix("std.") else {
            return Err(format!("invalid standard-library import: {specifier}"));
        };
        if module.is_empty() || module.contains('/') || module.contains('\\') {
            return Err(format!("invalid standard-library import: {specifier}"));
        }
        let mut path = self.stdlib_root.clone();
        for segment in module.split('.') {
            validate_path_segment(segment, specifier)?;
            path.push(segment);
        }
        append_extension(&mut path, &self.extension);
        if self.compiled_module(&path).is_some() {
            return Ok(CanonicalSourcePath::compiled(path));
        }
        canonical_within(&self.stdlib_root, &path, "standard-library import")
    }

    fn resolve_package(
        &self,
        importer: &Path,
        specifier: &str,
    ) -> Result<CanonicalSourcePath, String> {
        let importer_package = self.package_for_importer(importer)?;
        let (dependency_name, subpath) = split_package_specifier(specifier)?;
        let target_root = if dependency_name == importer_package.name {
            &importer_package.root
        } else {
            importer_package
                .dependencies
                .get(dependency_name)
                .ok_or_else(|| {
                    format!(
                        "package {dependency_name} is not a declared dependency of {}",
                        importer_package.name
                    )
                })?
        };
        let package_name = self.package_by_root.get(target_root).ok_or_else(|| {
            format!(
                "package root {} is not in this workspace",
                target_root.display()
            )
        })?;
        let target_package = &self.packages[package_name];
        let export_key = if subpath.is_empty() {
            ".".to_owned()
        } else {
            format!("./{subpath}")
        };
        let target = target_package
            .exports
            .get(&export_key)
            .ok_or_else(|| format!("package {dependency_name} does not export {export_key}"))?;
        let mut path = target_root.join(target);
        append_extension(&mut path, &self.extension);
        let target = canonical_within(target_root, &path, "package export")?;
        if target.as_path().starts_with(&self.stdlib_root) {
            return Err(
                "package exports cannot target toolchain standard-library sources".to_owned(),
            );
        }
        Ok(target)
    }
}

fn hash_path(hasher: &mut blake3::Hasher, path: &Path) {
    #[cfg(unix)]
    {
        use std::os::unix::ffi::OsStrExt;
        hasher.update(&[1]);
        hash_bytes(hasher, path.as_os_str().as_bytes());
    }
    #[cfg(windows)]
    {
        use std::os::windows::ffi::OsStrExt;
        hasher.update(&[2]);
        let encoded: Vec<u8> = path
            .as_os_str()
            .encode_wide()
            .flat_map(u16::to_le_bytes)
            .collect();
        hash_bytes(hasher, &encoded);
    }
    #[cfg(not(any(unix, windows)))]
    {
        hasher.update(&[0]);
        hash_bytes(hasher, path.to_string_lossy().as_bytes());
    }
}

fn hash_bytes(hasher: &mut blake3::Hasher, bytes: &[u8]) {
    hasher.update(&(bytes.len() as u64).to_le_bytes());
    hasher.update(bytes);
}

fn hash_external_type_list(hasher: &mut blake3::Hasher, types: &[crate::types::ExternalType]) {
    hasher.update(&(types.len() as u64).to_le_bytes());
    for ty in types {
        hash_external_type(hasher, ty);
    }
}

fn hash_external_type(hasher: &mut blake3::Hasher, ty: &crate::types::ExternalType) {
    use crate::types::ExternalType;
    match ty {
        ExternalType::Builtin(builtin) => {
            hasher.update(&[0]);
            hasher.update(&[*builtin as u8]);
        }
        ExternalType::Nominal(nominal) => {
            hasher.update(&[5]);
            hash_bytes(hasher, nominal.module.as_bytes());
            hash_bytes(hasher, nominal.name.as_bytes());
        }
        ExternalType::Array(element) => {
            hasher.update(&[1]);
            hash_external_type(hasher, element);
        }
        ExternalType::Optional(inner) => {
            hasher.update(&[2]);
            hash_external_type(hasher, inner);
        }
        ExternalType::Task(result) => {
            hasher.update(&[3]);
            hash_external_type(hasher, result);
        }
        ExternalType::Function(parameters, result) => {
            hasher.update(&[4]);
            hash_external_type_list(hasher, parameters);
            hash_external_type(hasher, result);
        }
    }
}

impl ModuleResolver for PackageResolver {
    fn compiled_module(&self, path: &Path) -> Option<&crate::syntax::Module> {
        let relative = path.strip_prefix(&self.stdlib_root).ok()?;
        self.stdlib_modules.get(relative)
    }

    fn resolve(&self, importer: &Path, specifier: &str) -> Result<ResolvedModule, String> {
        if specifier == "intrinsic" || specifier.starts_with("intrinsic/") {
            return Err(format!("invalid host intrinsic import: {specifier}"));
        }
        if let Some(module_name) = specifier.strip_prefix("intrinsic.") {
            if !importer.starts_with(&self.stdlib_root) {
                return Err(
                    "host intrinsics are private to the toolchain standard library".to_owned(),
                );
            }
            let key = format!("intrinsic.{module_name}");
            return self
                .host_modules
                .get(&key)
                .cloned()
                .map(ResolvedModule::Host)
                .ok_or_else(|| format!("toolchain does not provide host module {key}"));
        }
        if specifier == "std" || specifier.starts_with("std/") {
            return Err(format!("invalid standard-library import: {specifier}"));
        }
        if specifier.starts_with("std.") {
            self.resolve_standard(specifier).map(ResolvedModule::Source)
        } else if specifier.starts_with("./") || specifier.starts_with("../") {
            self.resolve_relative(importer, specifier)
                .map(ResolvedModule::Source)
        } else {
            self.resolve_package(importer, specifier)
                .map(ResolvedModule::Source)
        }
    }
}

fn package_definition(root: &Path, manifest: Manifest) -> Result<PackageDefinition, String> {
    if manifest.manifest_version != MANIFEST_VERSION {
        return Err(format!(
            "unsupported {MANIFEST_FILE} manifestVersion {}",
            manifest.manifest_version
        ));
    }
    let name = manifest
        .name
        .ok_or_else(|| format!("package manifest {} has no name", root.display()))?;
    validate_package_name(&name)?;
    if name == "std" {
        return Err("the package name 'std' is reserved by the toolchain".to_owned());
    }
    let version = manifest
        .version
        .ok_or_else(|| format!("package {name} has no version"))?;
    if version.trim().is_empty() {
        return Err(format!("package {name} has an empty version"));
    }
    let entry = manifest
        .entry
        .ok_or_else(|| format!("package {name} has no entry"))?;
    let dependencies = manifest
        .dependencies
        .into_iter()
        .map(|(name, dependency)| (name, dependency.path))
        .collect();
    Ok(PackageDefinition {
        name,
        root: root.to_path_buf(),
        entry,
        exports: manifest.exports,
        dependencies,
    })
}

fn read_manifest(root: &Path) -> Result<Manifest, String> {
    let path = root.join(MANIFEST_FILE);
    let content = fs::read_to_string(&path).map_err(|error| {
        format!(
            "could not read package manifest {}: {error}",
            path.display()
        )
    })?;
    serde_json::from_str(&content)
        .map_err(|error| format!("invalid package manifest {}: {error}", path.display()))
}

fn find_manifest_root(source: &Path) -> Result<PathBuf, String> {
    let directory = if source.is_dir() {
        source
    } else {
        source
            .parent()
            .ok_or_else(|| "entry source has no parent directory".to_owned())?
    };
    for ancestor in directory.ancestors() {
        if ancestor.join(MANIFEST_FILE).is_file() {
            return fs::canonicalize(ancestor)
                .map_err(|error| format!("could not resolve package root: {error}"));
        }
    }
    Err(format!("no {MANIFEST_FILE} found for {}", source.display()))
}

fn find_workspace_root(package_root: &Path) -> Result<Option<PathBuf>, String> {
    for ancestor in package_root.ancestors() {
        let manifest_path = ancestor.join(MANIFEST_FILE);
        if !manifest_path.is_file() {
            continue;
        }
        let manifest = read_manifest(ancestor)?;
        if manifest.workspace.is_some() {
            return fs::canonicalize(ancestor)
                .map(Some)
                .map_err(|error| format!("could not resolve workspace root: {error}"));
        }
    }
    Ok(None)
}

fn canonical_root(path: &Path, label: &str) -> Result<PathBuf, String> {
    let canonical = fs::canonicalize(path)
        .map_err(|error| format!("could not resolve {label} root {}: {error}", path.display()))?;
    if !canonical.is_dir() {
        return Err(format!(
            "{label} root is not a directory: {}",
            canonical.display()
        ));
    }
    Ok(canonical)
}

fn resolve_manifest_path(root: &Path, relative: &str) -> Result<PathBuf, String> {
    let relative = Path::new(relative);
    if relative.as_os_str().is_empty()
        || relative.is_absolute()
        || relative
            .components()
            .any(|component| matches!(component, Component::RootDir | Component::Prefix(_)))
    {
        return Err(format!(
            "manifest path must be relative: {}",
            relative.display()
        ));
    }
    let path = root.join(relative);
    fs::canonicalize(&path).map_err(|error| {
        format!(
            "could not resolve manifest path {}: {error}",
            path.display()
        )
    })
}

fn canonical_within(root: &Path, path: &Path, what: &str) -> Result<CanonicalSourcePath, String> {
    let canonical = CanonicalSourcePath::resolve(path)
        .map_err(|error| format!("could not resolve {what} {}: {error}", path.display()))?;
    if !canonical.as_path().starts_with(root) {
        return Err(format!(
            "{what} escapes its owning root: {}",
            path.display()
        ));
    }
    Ok(canonical)
}

fn split_package_specifier(specifier: &str) -> Result<(&str, &str), String> {
    if specifier.ends_with('/') {
        return Err(format!("invalid package import: {specifier}"));
    }
    let mut components = specifier.splitn(2, '/');
    let package = components.next().unwrap_or_default();
    let subpath = components.next().unwrap_or_default();
    validate_package_name(package)?;
    if package == "std" || package.is_empty() || subpath.starts_with('/') || subpath.contains('\\')
    {
        return Err(format!("invalid package import: {specifier}"));
    }
    if !subpath.is_empty() {
        for segment in subpath.split('/') {
            validate_path_segment(segment, specifier)?;
        }
    }
    Ok((package, subpath))
}

fn validate_package_name(name: &str) -> Result<(), String> {
    if name.is_empty()
        || name.starts_with('.')
        || name.contains('/')
        || name.contains('\\')
        || name.chars().any(char::is_whitespace)
    {
        return Err(format!("invalid package name: {name}"));
    }
    Ok(())
}

fn normalize_export_key(key: &str) -> Result<String, String> {
    if key == "." {
        return Ok(key.to_owned());
    }
    let Some(subpath) = key.strip_prefix("./") else {
        return Err(format!(
            "package export key must be '.' or './subpath': {key}"
        ));
    };
    for segment in subpath.split('/') {
        validate_path_segment(segment, key)?;
    }
    Ok(key.to_owned())
}

fn clean_relative_path(path: &Path, what: &str) -> Result<PathBuf, String> {
    if path.as_os_str().is_empty() || path.is_absolute() {
        return Err(format!("{what} must be a non-empty relative path"));
    }
    let mut clean = PathBuf::new();
    for component in path.components() {
        match component {
            Component::Normal(segment) => clean.push(segment),
            _ => {
                return Err(format!(
                    "{what} contains a forbidden path component: {}",
                    path.display()
                ));
            }
        }
    }
    Ok(clean)
}

fn validate_path_segment(segment: &str, specifier: &str) -> Result<(), String> {
    if segment.is_empty() || segment == "." || segment == ".." || segment.contains(':') {
        return Err(format!("invalid path segment in {specifier}"));
    }
    Ok(())
}

fn append_extension(path: &mut PathBuf, extension: &str) {
    if path.extension().is_none() {
        path.as_mut_os_string().push(extension);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_TEMP_ID: AtomicU64 = AtomicU64::new(0);

    struct TempTree(PathBuf);

    impl TempTree {
        fn new() -> Self {
            let id = NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed);
            let root = std::env::temp_dir()
                .join(format!("vj-engine-packages-{}-{id}", std::process::id()));
            fs::create_dir_all(&root).unwrap();
            Self(root)
        }

        fn write(&self, path: &str, contents: &str) {
            let path = self.0.join(path);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, contents).unwrap();
        }

        fn resolver(&self) -> PackageResolver {
            PackageResolver::load(
                self.0.join("workspace/app/main.vj"),
                self.0.join("toolchain/std"),
                Vec::new(),
            )
            .unwrap()
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn fixture() -> TempTree {
        let tree = TempTree::new();
        tree.write(
            "workspace/vj.json",
            r#"{"manifestVersion":1,"workspace":{"members":["app","lib"]}}"#,
        );
        tree.write("workspace/app/vj.json", r#"{"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main","exports":{".":"main"},"dependencies":{"lib":{"path":"../lib"}}}"#);
        tree.write("workspace/app/main.vj", "");
        tree.write("workspace/app/private/helper.vj", "");
        tree.write("workspace/lib/vj.json", r#"{"manifestVersion":1,"name":"lib","version":"1.0.0","entry":"index","exports":{".":"index","./public":"src/public"}}"#);
        tree.write("workspace/lib/index.vj", "");
        tree.write("workspace/lib/src/public.vj", "");
        tree.write("workspace/lib/src/private.vj", "");
        tree.write("toolchain/std/json.vj", "");
        tree
    }

    #[test]
    fn loads_workspace_only_root_and_resolves_local_package_dependencies() {
        crate::isolate_test!(
            loads_workspace_only_root_and_resolves_local_package_dependencies,
            __isolated_body_loads_workspace_only_root_and_resolves_local_package_dependencies
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_loads_workspace_only_root_and_resolves_local_package_dependencies() {
        let tree = TempTree::new();
        tree.write(
            "vj.json",
            r#"{"manifestVersion":1,"workspace":{"members":["app","packages/net"]}}"#,
        );
        tree.write(
            "app/vj.json",
            r#"{"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main","exports":{".":"main"},"dependencies":{"net":{"path":"../packages/net"}}}"#,
        );
        tree.write("app/main.vj", "");
        tree.write(
            "packages/net/vj.json",
            r#"{"manifestVersion":1,"name":"net","version":"1.0.0","entry":"index","exports":{".":"index","./client":"client"}}"#,
        );
        tree.write("packages/net/index.vj", "");
        tree.write("packages/net/client.vj", "");
        tree.write("toolchain/std/json.vj", "");

        let resolver = PackageResolver::load(
            tree.0.join("app/main.vj"),
            tree.0.join("toolchain/std"),
            Vec::new(),
        )
        .unwrap();
        let importer = fs::canonicalize(tree.0.join("app/main.vj")).unwrap();
        let expected = fs::canonicalize(tree.0.join("packages/net/client.vj")).unwrap();
        assert!(matches!(
            resolver.resolve(&importer, "net/client").unwrap(),
            ResolvedModule::Source(path) if path.as_path() == expected
        ));
    }

    #[test]
    fn resolves_relative_declared_package_exports_and_reserved_std() {
        crate::isolate_test!(
            resolves_relative_declared_package_exports_and_reserved_std,
            __isolated_body_resolves_relative_declared_package_exports_and_reserved_std
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_relative_declared_package_exports_and_reserved_std() {
        let tree = fixture();
        let resolver = tree.resolver();
        let importer = fs::canonicalize(tree.0.join("workspace/app/main.vj")).unwrap();
        for (specifier, expected) in [
            ("./private/helper", "workspace/app/private/helper.vj"),
            ("lib", "workspace/lib/index.vj"),
            ("lib/public", "workspace/lib/src/public.vj"),
            ("std.json", "toolchain/std/json.vj"),
        ] {
            let actual = match resolver.resolve(&importer, specifier).unwrap() {
                ResolvedModule::Source(path) => path.as_path().to_path_buf(),
                ResolvedModule::Host(_) => panic!("expected source module"),
            };
            assert_eq!(actual, fs::canonicalize(tree.0.join(expected)).unwrap());
        }
    }

    #[test]
    fn constructs_the_same_immutable_graph_from_explicit_package_definitions() {
        crate::isolate_test!(
            constructs_the_same_immutable_graph_from_explicit_package_definitions,
            __isolated_body_constructs_the_same_immutable_graph_from_explicit_package_definitions
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_constructs_the_same_immutable_graph_from_explicit_package_definitions() {
        let tree = fixture();
        let workspace = fs::canonicalize(tree.0.join("workspace")).unwrap();
        let stdlib = fs::canonicalize(tree.0.join("toolchain/std")).unwrap();
        let resolver = PackageResolver::from_workspace(
            &workspace,
            &stdlib,
            [
                PackageDefinition {
                    name: "app".to_owned(),
                    root: PathBuf::from("app"),
                    entry: "main".to_owned(),
                    exports: BTreeMap::from([(".".to_owned(), "main".to_owned())]),
                    dependencies: BTreeMap::from([("lib".to_owned(), "../lib".to_owned())]),
                },
                PackageDefinition {
                    name: "lib".to_owned(),
                    root: PathBuf::from("lib"),
                    entry: "index".to_owned(),
                    exports: BTreeMap::from([
                        (".".to_owned(), "index".to_owned()),
                        ("./public".to_owned(), "src/public".to_owned()),
                    ]),
                    dependencies: BTreeMap::new(),
                },
            ],
            [],
        )
        .unwrap();
        let importer = fs::canonicalize(tree.0.join("workspace/app/main.vj")).unwrap();
        let resolved = resolver.resolve(&importer, "lib/public").unwrap();
        let ResolvedModule::Source(resolved) = resolved else {
            panic!("expected a source module")
        };
        assert_eq!(
            resolved.as_path(),
            fs::canonicalize(tree.0.join("workspace/lib/src/public.vj")).unwrap()
        );
        assert!(resolver.resolve(&importer, "lib/src/private").is_err());
    }

    #[test]
    fn explicit_workspace_graph_rejects_package_and_dependency_escape() {
        crate::isolate_test!(
            explicit_workspace_graph_rejects_package_and_dependency_escape,
            __isolated_body_explicit_workspace_graph_rejects_package_and_dependency_escape
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_explicit_workspace_graph_rejects_package_and_dependency_escape() {
        let tree = fixture();
        let workspace = fs::canonicalize(tree.0.join("workspace")).unwrap();
        let stdlib = fs::canonicalize(tree.0.join("toolchain/std")).unwrap();
        let outside = fs::canonicalize(tree.0.join("toolchain")).unwrap();
        let app = PackageDefinition {
            name: "app".to_owned(),
            root: outside,
            entry: "main".to_owned(),
            exports: BTreeMap::from([(".".to_owned(), "main".to_owned())]),
            dependencies: BTreeMap::new(),
        };
        assert!(PackageResolver::from_workspace(&workspace, &stdlib, [app], []).is_err());

        let file_root = PackageDefinition {
            name: "app".to_owned(),
            root: tree.0.join("workspace/app/main.vj"),
            entry: "main".to_owned(),
            exports: BTreeMap::from([(".".to_owned(), "main".to_owned())]),
            dependencies: BTreeMap::new(),
        };
        assert!(PackageResolver::from_workspace(&workspace, &stdlib, [file_root], []).is_err());

        let app = PackageDefinition {
            name: "app".to_owned(),
            root: PathBuf::from("app"),
            entry: "main".to_owned(),
            exports: BTreeMap::from([(".".to_owned(), "main".to_owned())]),
            dependencies: BTreeMap::from([("outside".to_owned(), "../../toolchain".to_owned())]),
        };
        assert!(PackageResolver::from_workspace(&workspace, &stdlib, [app], []).is_err());
    }

    #[test]
    fn rejects_undeclared_dependencies_private_exports_and_std_shadowing() {
        crate::isolate_test!(
            rejects_undeclared_dependencies_private_exports_and_std_shadowing,
            __isolated_body_rejects_undeclared_dependencies_private_exports_and_std_shadowing
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_undeclared_dependencies_private_exports_and_std_shadowing() {
        let tree = fixture();
        let resolver = tree.resolver();
        let importer = fs::canonicalize(tree.0.join("workspace/app/main.vj")).unwrap();
        assert!(resolver.resolve(&importer, "lib/src/private").is_err());
        assert!(resolver.resolve(&importer, "missing").is_err());
        assert!(resolver.resolve(&importer, "std/crypto").is_err());
        assert!(resolver.resolve(&importer, "stdx.json").is_err());
        assert!(resolver.resolve(&importer, "../lib/index").is_err());
    }

    #[test]
    fn host_intrinsics_are_resolvable_only_from_toolchain_standard_library_sources() {
        crate::isolate_test!(host_intrinsics_are_resolvable_only_from_toolchain_standard_library_sources, __isolated_body_host_intrinsics_are_resolvable_only_from_toolchain_standard_library_sources);
    }

    #[allow(dead_code)]
    fn __isolated_body_host_intrinsics_are_resolvable_only_from_toolchain_standard_library_sources()
    {
        let tree = fixture();
        let host = HostModuleSpec {
            key: crate::module_graph::HostModuleKey {
                name: "intrinsic.math".to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: vec![crate::module_graph::HostFunctionSpec {
                name: "hostAdd".to_owned(),
                signature: crate::types::ExternalFunctionSignature {
                    parameters: vec![
                        crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                        crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                    ],
                    result: crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                },
            }],
        };
        let resolver = PackageResolver::load(
            tree.0.join("workspace/app/main.vj"),
            tree.0.join("toolchain/std"),
            [host],
        )
        .unwrap();
        let application = fs::canonicalize(tree.0.join("workspace/app/main.vj")).unwrap();
        let standard_module = fs::canonicalize(tree.0.join("toolchain/std/json.vj")).unwrap();

        assert!(resolver.resolve(&application, "intrinsic.math").is_err());
        assert!(matches!(
            resolver.resolve(&standard_module, "intrinsic.math"),
            Ok(ResolvedModule::Host(_))
        ));
        assert!(
            resolver
                .resolve(&standard_module, "intrinsic.missing")
                .is_err()
        );
    }

    #[test]
    fn application_cannot_reach_nested_toolchain_sources_through_relative_paths() {
        crate::isolate_test!(application_cannot_reach_nested_toolchain_sources_through_relative_paths, __isolated_body_application_cannot_reach_nested_toolchain_sources_through_relative_paths);
    }

    #[allow(dead_code)]
    fn __isolated_body_application_cannot_reach_nested_toolchain_sources_through_relative_paths() {
        let tree = TempTree::new();
        tree.write(
            "vj.json",
            r#"{"manifestVersion":1,"name":"app","version":"1.0.0","entry":"main","exports":{".":"main","./toolchain-source":"toolchain/std/json"}}"#,
        );
        tree.write("main.vj", "");
        tree.write("toolchain/std/json.vj", "");
        let stdlib = tree.0.join("toolchain/std");
        let resolver = PackageResolver::load(tree.0.join("main.vj"), &stdlib, Vec::new()).unwrap();
        let app_source = fs::canonicalize(tree.0.join("main.vj")).unwrap();

        assert!(
            resolver
                .resolve(&app_source, "./toolchain/std/json")
                .is_err()
        );
        assert!(
            resolver
                .resolve(&app_source, "app/toolchain-source")
                .is_err()
        );
        assert!(
            PackageResolver::load(tree.0.join("toolchain/std/json.vj"), &stdlib, Vec::new())
                .is_err()
        );
    }

    #[test]
    fn rejects_symlink_escape_from_package_and_std_roots() {
        crate::isolate_test!(
            rejects_symlink_escape_from_package_and_std_roots,
            __isolated_body_rejects_symlink_escape_from_package_and_std_roots
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_symlink_escape_from_package_and_std_roots() {
        #[cfg(unix)]
        {
            use std::os::unix::fs::symlink;
            let tree = fixture();
            tree.write("workspace/outside/secret.vj", "");
            symlink(
                tree.0.join("workspace/outside"),
                tree.0.join("workspace/app/external"),
            )
            .unwrap();
            symlink(
                tree.0.join("workspace/outside"),
                tree.0.join("toolchain/std/external"),
            )
            .unwrap();
            let resolver = tree.resolver();
            let importer = fs::canonicalize(tree.0.join("workspace/app/main.vj")).unwrap();
            assert!(resolver.resolve(&importer, "./external/secret").is_err());
            assert!(resolver.resolve(&importer, "std.external.secret").is_err());
        }
    }
}
