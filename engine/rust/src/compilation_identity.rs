//! Stable source and resolver identity for reusable compiler artifacts.

use crate::module_graph::{ModuleGraph, ModuleId};
use crate::resolver::PackageResolver;
use crate::module_graph::ModuleResolver;
use crate::semantic::PreludeSymbols;
use serde::{Deserialize, Serialize};
use std::fs;
use std::path::{Path, PathBuf};

pub const COMPILER_ABI_VERSION: u32 = 7;

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct ModuleSourceFingerprint {
    pub module: ModuleId,
    #[serde(with = "path_serde")]
    pub path: PathBuf,
    pub digest: [u8; 32],
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct CompilationInputManifest {
    pub compiler_abi_version: u32,
    #[serde(with = "path_serde")]
    pub entry: PathBuf,
    pub resolver_fingerprint: [u8; 32],
    pub prelude_fingerprint: [u8; 32],
    pub modules: Vec<ModuleSourceFingerprint>,
    pub fingerprint: [u8; 32],
}

mod path_serde {
    use serde::{Deserialize, Deserializer, Serializer};
    use std::path::{Path, PathBuf};

    #[cfg(unix)]
    pub fn serialize<S>(path: &Path, serializer: S) -> Result<S::Ok, S::Error>
    where
        S: Serializer,
    {
        use std::os::unix::ffi::OsStrExt;
        serializer.serialize_bytes(path.as_os_str().as_bytes())
    }

    #[cfg(windows)]
    pub fn serialize<S>(path: &Path, serializer: S) -> Result<S::Ok, S::Error>
    where
        S: Serializer,
    {
        use std::os::windows::ffi::OsStrExt;
        let bytes: Vec<u8> = path
            .as_os_str()
            .encode_wide()
            .flat_map(u16::to_le_bytes)
            .collect();
        serializer.serialize_bytes(&bytes)
    }

    #[cfg(not(any(unix, windows)))]
    pub fn serialize<S>(path: &Path, serializer: S) -> Result<S::Ok, S::Error>
    where
        S: Serializer,
    {
        serializer.serialize_str(&path.to_string_lossy())
    }

    #[cfg(unix)]
    pub fn deserialize<'de, D>(deserializer: D) -> Result<PathBuf, D::Error>
    where
        D: Deserializer<'de>,
    {
        use std::os::unix::ffi::OsStringExt;
        let bytes = Vec::<u8>::deserialize(deserializer)?;
        Ok(PathBuf::from(std::ffi::OsString::from_vec(bytes)))
    }

    #[cfg(windows)]
    pub fn deserialize<'de, D>(deserializer: D) -> Result<PathBuf, D::Error>
    where
        D: Deserializer<'de>,
    {
        use std::os::windows::ffi::OsStringExt;
        let bytes = Vec::<u8>::deserialize(deserializer)?;
        if bytes.len() % 2 != 0 {
            return Err(serde::de::Error::custom("invalid Windows path byte length"));
        }
        let wide = bytes
            .chunks_exact(2)
            .map(|chunk| u16::from_le_bytes([chunk[0], chunk[1]]))
            .collect::<Vec<_>>();
        Ok(PathBuf::from(std::ffi::OsString::from_wide(&wide)))
    }

    #[cfg(not(any(unix, windows)))]
    pub fn deserialize<'de, D>(deserializer: D) -> Result<PathBuf, D::Error>
    where
        D: Deserializer<'de>,
    {
        String::deserialize(deserializer).map(PathBuf::from)
    }
}

impl CompilationInputManifest {
    pub fn from_graph(
        graph: &ModuleGraph,
        resolver: &PackageResolver,
    ) -> Result<Self, CompilationIdentityError> {
        Self::from_graph_with_prelude(graph, resolver, &PreludeSymbols::default())
    }

    pub fn from_graph_with_prelude(
        graph: &ModuleGraph,
        resolver: &PackageResolver,
        prelude: &PreludeSymbols,
    ) -> Result<Self, CompilationIdentityError> {
        let entry = graph
            .module(graph.entry())
            .ok_or(CompilationIdentityError::InvalidModuleGraph)?
            .path
            .clone();
        let mut modules = Vec::with_capacity(graph.modules().len());
        for module in graph.modules() {
            if resolver.compiled_module(&module.path).is_none()
                && fs::canonicalize(&module.path).ok().as_ref() != Some(&module.path)
            {
                return Err(CompilationIdentityError::NonCanonicalSourcePath);
            }
            modules.push(ModuleSourceFingerprint {
                module: module.id,
                path: module.path.clone(),
                digest: *blake3::hash(module.syntax.source.as_bytes()).as_bytes(),
            });
        }
        let resolver_fingerprint = resolver.compilation_fingerprint();
        let prelude_fingerprint = prelude.compilation_fingerprint();
        let fingerprint = compilation_fingerprint(
            COMPILER_ABI_VERSION,
            &entry,
            &resolver_fingerprint,
            &prelude_fingerprint,
            &modules,
        );
        Ok(Self {
            compiler_abi_version: COMPILER_ABI_VERSION,
            entry,
            resolver_fingerprint,
            prelude_fingerprint,
            modules,
            fingerprint,
        })
    }

    /// Recheck the complete recorded source set without parsing it. This is
    /// only an artifact-validation primitive; callers still validate resolver
    /// configuration and artifact structure before execution.
    pub fn matches_current_sources(&self, resolver: &PackageResolver) -> bool {
        if self.compiler_abi_version != COMPILER_ABI_VERSION
            || self.resolver_fingerprint != resolver.compilation_fingerprint()
            || !self.modules.iter().any(|module| module.path == self.entry)
        {
            return false;
        }
        self.modules.iter().all(|module| {
            if resolver.compiled_module(&module.path).is_some() {
                return false;
            }
            let Ok(canonical_path) = fs::canonicalize(&module.path) else {
                return false;
            };
            if canonical_path != module.path {
                return false;
            }
            let Ok(source) = fs::read(&module.path) else {
                return false;
            };
            blake3::hash(&source).as_bytes() == &module.digest
        })
    }

    /// Confirm that no source input changed between graph construction and
    /// artifact publication. The manifest is built from the exact source
    /// buffers consumed by parsing, then disk contents are revalidated here.
    pub fn inputs_unchanged_after_compilation(&self, resolver: &PackageResolver) -> bool {
        self.inputs_unchanged_with_prelude(resolver, &PreludeSymbols::default())
    }

    pub fn inputs_unchanged_with_prelude(
        &self,
        resolver: &PackageResolver,
        prelude: &PreludeSymbols,
    ) -> bool {
        self.matches_current_sources(resolver)
            && self.prelude_fingerprint == prelude.compilation_fingerprint()
            && self.fingerprint
                == compilation_fingerprint(
                    self.compiler_abi_version,
                    &self.entry,
                    &self.resolver_fingerprint,
                    &self.prelude_fingerprint,
                    &self.modules,
                )
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum CompilationIdentityError {
    InvalidModuleGraph,
    NonCanonicalSourcePath,
}

fn compilation_fingerprint(
    compiler_abi_version: u32,
    entry: &Path,
    resolver_fingerprint: &[u8; 32],
    prelude_fingerprint: &[u8; 32],
    modules: &[ModuleSourceFingerprint],
) -> [u8; 32] {
    let mut hasher = blake3::Hasher::new();
    hash_bytes(&mut hasher, b"vj-compiled-program-input-v1");
    hasher.update(&compiler_abi_version.to_le_bytes());
    hash_path(&mut hasher, entry);
    hasher.update(resolver_fingerprint);
    hasher.update(prelude_fingerprint);
    hasher.update(&(modules.len() as u64).to_le_bytes());
    for module in modules {
        hasher.update(&(module.module.index() as u64).to_le_bytes());
        hash_path(&mut hasher, &module.path);
        hasher.update(&module.digest);
    }
    *hasher.finalize().as_bytes()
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

#[cfg(test)]
mod tests {
    use super::*;
    use crate::module_graph::{
        CompilationSession, HostFunctionSpec, HostModuleKey, HostModuleSpec,
    };
    use crate::resolver::PackageResolver;
use crate::module_graph::ModuleResolver;
    use crate::source_parser::VjSourceParser;
    use crate::types::{BuiltinType, ExternalFunctionSignature, ExternalNominalType, ExternalType};
    use std::fs;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};

    struct TempPackage(PathBuf);

    impl TempPackage {
        fn new() -> Self {
            static NEXT: AtomicU64 = AtomicU64::new(0);
            let root = std::env::temp_dir().join(format!(
                "vj-compilation-identity-{}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(root.join("stdlib")).unwrap();
            fs::write(
                root.join("vj.json"),
                r#"{"manifestVersion":1,"name":"identity-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
            )
            .unwrap();
            fs::write(root.join("main.vj"), "func main() -> int { return 7; }\n").unwrap();
            Self(root)
        }

        fn resolver(
            &self,
            host_modules: impl IntoIterator<Item = HostModuleSpec>,
        ) -> PackageResolver {
            PackageResolver::load(self.0.join("main.vj"), self.0.join("stdlib"), host_modules)
                .unwrap()
        }

        fn graph(&self, resolver: &PackageResolver) -> ModuleGraph {
            CompilationSession::load(self.0.join("main.vj"), &VjSourceParser, resolver)
                .unwrap()
                .graph()
                .clone()
        }
    }

    impl Drop for TempPackage {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn host_module(name: &str) -> HostModuleSpec {
        HostModuleSpec {
            key: crate::module_graph::HostModuleKey {
                name: name.to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: Vec::new(),
        }
    }

    #[test]
    fn compilation_identity_is_stable_for_the_same_graph_and_resolver() {
        crate::isolate_test!(
            compilation_identity_is_stable_for_the_same_graph_and_resolver,
            __isolated_body_compilation_identity_is_stable_for_the_same_graph_and_resolver
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_compilation_identity_is_stable_for_the_same_graph_and_resolver() {
        let package = TempPackage::new();
        let resolver = package.resolver([]);
        let first_graph = package.graph(&resolver);
        let second_graph = package.graph(&resolver);

        let first = CompilationInputManifest::from_graph(&first_graph, &resolver).unwrap();
        let second = CompilationInputManifest::from_graph(&second_graph, &resolver).unwrap();

        assert_eq!(first, second);
        assert!(first.inputs_unchanged_after_compilation(&resolver));
    }

    #[test]
    fn source_changes_invalidate_the_recorded_manifest() {
        crate::isolate_test!(
            source_changes_invalidate_the_recorded_manifest,
            __isolated_body_source_changes_invalidate_the_recorded_manifest
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_source_changes_invalidate_the_recorded_manifest() {
        let package = TempPackage::new();
        let resolver = package.resolver([]);
        let graph = package.graph(&resolver);
        let manifest = CompilationInputManifest::from_graph(&graph, &resolver).unwrap();

        fs::write(
            package.0.join("main.vj"),
            "func main() -> int { return 8; }\n",
        )
        .unwrap();

        assert!(!manifest.matches_current_sources(&resolver));
        assert!(!manifest.inputs_unchanged_after_compilation(&resolver));
    }

    #[test]
    fn host_catalog_changes_invalidate_compilation_identity() {
        crate::isolate_test!(
            host_catalog_changes_invalidate_compilation_identity,
            __isolated_body_host_catalog_changes_invalidate_compilation_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_catalog_changes_invalidate_compilation_identity() {
        let package = TempPackage::new();
        let first = package.resolver([host_module("intrinsic.first")]);
        let second = package.resolver([host_module("intrinsic.second")]);
        let first_graph = package.graph(&first);
        let second_graph = package.graph(&second);

        let first_manifest = CompilationInputManifest::from_graph(&first_graph, &first).unwrap();
        let second_manifest = CompilationInputManifest::from_graph(&second_graph, &second).unwrap();

        assert_ne!(first_manifest.fingerprint, second_manifest.fingerprint);
        assert!(!first_manifest.matches_current_sources(&second));
    }

    #[test]
    fn nominal_host_type_key_changes_compilation_identity() {
        crate::isolate_test!(
            nominal_host_type_key_changes_compilation_identity,
            __isolated_body_nominal_host_type_key_changes_compilation_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nominal_host_type_key_changes_compilation_identity() {
        let package = TempPackage::new();
        let host = |name: &str| HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.json".to_owned(),
                abi_version: 2,
            },
            nominal_types: Vec::new(),
            functions: vec![HostFunctionSpec {
                name: "parse".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![ExternalType::Builtin(BuiltinType::String)],
                    result: ExternalType::Nominal(ExternalNominalType {
                        module: "std.jsonValue".to_owned(),
                        name: name.to_owned(),
                    }),
                },
            }],
        };
        let first = package.resolver([host("JsonValue")]);
        let second = package.resolver([host("OtherValue")]);
        let first_graph = package.graph(&first);
        let second_graph = package.graph(&second);

        let first_manifest = CompilationInputManifest::from_graph(&first_graph, &first).unwrap();
        let second_manifest = CompilationInputManifest::from_graph(&second_graph, &second).unwrap();

        assert_ne!(first_manifest.fingerprint, second_manifest.fingerprint);
        assert!(!first_manifest.matches_current_sources(&second));
    }

    #[test]
    fn prelude_changes_invalidate_compilation_identity() {
        crate::isolate_test!(
            prelude_changes_invalidate_compilation_identity,
            __isolated_body_prelude_changes_invalidate_compilation_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_prelude_changes_invalidate_compilation_identity() {
        let package = TempPackage::new();
        let resolver = package.resolver([]);
        let graph = package.graph(&resolver);
        let empty = PreludeSymbols::default();
        let with_name = PreludeSymbols::from_names(["intrinsic.value"]);
        let first =
            CompilationInputManifest::from_graph_with_prelude(&graph, &resolver, &empty).unwrap();
        let second =
            CompilationInputManifest::from_graph_with_prelude(&graph, &resolver, &with_name)
                .unwrap();

        assert_ne!(first.fingerprint, second.fingerprint);
        assert!(!first.inputs_unchanged_with_prelude(&resolver, &with_name));
    }

    #[cfg(unix)]
    #[test]
    fn serialized_paths_preserve_non_utf8_os_bytes() {
        crate::isolate_test!(
            serialized_paths_preserve_non_utf8_os_bytes,
            __isolated_body_serialized_paths_preserve_non_utf8_os_bytes
        );
    }

    #[cfg(unix)]
    #[allow(dead_code)]
    fn __isolated_body_serialized_paths_preserve_non_utf8_os_bytes() {
        #[derive(Serialize, Deserialize)]
        struct PathCarrier(#[serde(with = "super::path_serde")] PathBuf);

        use std::os::unix::ffi::OsStringExt;
        let path = PathBuf::from(std::ffi::OsString::from_vec(vec![b'a', 0xff, b'b']));
        let encoded = serde_json::to_vec(&PathCarrier(path.clone())).unwrap();
        let decoded: PathCarrier = serde_json::from_slice(&encoded).unwrap();
        assert_eq!(decoded.0, path);
    }
}
