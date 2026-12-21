use crate::diagnostics::ParseError;
use crate::syntax::{self, ImportBinding, Module as SyntaxModule, Span};
use crate::types::{ExternalFunctionSignature, ExternalNominalType, ExternalType};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, VecDeque};
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::Arc;

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct ModuleId(u32);

impl ModuleId {
    pub fn index(self) -> usize {
        self.0 as usize
    }

    #[cfg(any(test, feature = "solution-native-baseline"))]
    pub(crate) const fn from_index(index: u32) -> Self {
        Self(index)
    }
}

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct HostModuleId(u32);

impl HostModuleId {
    pub fn index(self) -> usize {
        self.0 as usize
    }

    #[cfg(test)]
    pub(crate) const fn from_index(index: u32) -> Self {
        Self(index)
    }
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct HostFunctionId {
    module: HostModuleId,
    ordinal: usize,
}

impl HostFunctionId {
    pub(crate) const fn new(module: HostModuleId, ordinal: usize) -> Self {
        Self { module, ordinal }
    }

    pub const fn module(self) -> HostModuleId {
        self.module
    }

    pub const fn ordinal(self) -> usize {
        self.ordinal
    }
}

#[derive(Clone, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct HostModuleKey {
    pub name: String,
    pub abi_version: u32,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct HostFunctionSpec {
    pub name: String,
    pub signature: ExternalFunctionSignature,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct HostModuleSpec {
    pub key: HostModuleKey,
    pub nominal_types: Vec<ExternalNominalType>,
    pub functions: Vec<HostFunctionSpec>,
}

impl HostModuleSpec {
    pub fn validate(&self) -> Result<(), String> {
        if !self.key.name.starts_with("intrinsic.")
            || self.key.name["intrinsic.".len()..]
                .split('.')
                .any(|segment| !is_ascii_identifier(segment))
            || self.key.abi_version == 0
        {
            return Err("host module has an invalid identity or ABI version".to_owned());
        }
        let mut names = std::collections::HashSet::new();
        let mut nominal_types = std::collections::HashSet::new();
        if self
            .nominal_types
            .iter()
            .any(|key| !valid_external_nominal(key) || !nominal_types.insert(key))
        {
            return Err(format!(
                "host module '{}' has an invalid or duplicate nominal type",
                self.key.name
            ));
        }
        if self.functions.iter().any(|function| {
            !is_ascii_identifier(&function.name)
                || !names.insert(&function.name)
                || function
                    .signature
                    .parameters
                    .iter()
                    .any(|ty| !valid_external_type(ty))
                || !valid_external_type(&function.signature.result)
        }) {
            return Err(format!(
                "host module '{}' has an invalid or duplicate function name",
                self.key.name
            ));
        }
        Ok(())
    }
}

fn valid_external_type(ty: &ExternalType) -> bool {
    match ty {
        ExternalType::Builtin(_) => true,
        ExternalType::Nominal(key) => valid_external_nominal(key),
        ExternalType::Array(element)
        | ExternalType::Optional(element)
        | ExternalType::Task(element) => valid_external_type(element),
        ExternalType::Function(parameters, result) => {
            parameters.iter().all(valid_external_type) && valid_external_type(result)
        }
    }
}

fn valid_external_nominal(key: &ExternalNominalType) -> bool {
    key.module
        .strip_prefix("std.")
        .is_some_and(|module| !module.is_empty() && module.split('.').all(is_ascii_identifier))
        && is_ascii_identifier(&key.name)
}

fn is_ascii_identifier(name: &str) -> bool {
    let mut chars = name.chars();
    chars
        .next()
        .is_some_and(|first| first == '_' || first.is_ascii_alphabetic())
        && chars.all(|character| character == '_' || character.is_ascii_alphanumeric())
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct HostModule {
    pub id: HostModuleId,
    pub spec: HostModuleSpec,
}

#[derive(Clone, Debug, Eq, Hash, PartialEq)]
pub struct CanonicalSourcePath(PathBuf);

impl CanonicalSourcePath {
    pub(crate) fn compiled(path: PathBuf) -> Self {
        Self(path)
    }

    pub fn resolve(path: impl AsRef<Path>) -> std::io::Result<Self> {
        fs::canonicalize(path).map(Self)
    }

    pub fn as_path(&self) -> &Path {
        &self.0
    }
}

#[derive(Clone, Copy, Debug, Eq, Ord, PartialEq, PartialOrd)]
pub enum FailurePhase {
    Entry,
    Load,
    Parse,
    Resolve,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct FrontendFailure {
    pub path: PathBuf,
    pub phase: FailurePhase,
    pub byte_offset: Option<usize>,
    pub message: String,
}

pub trait SourceParser {
    fn parse_module(&self, source: Arc<str>) -> Result<SyntaxModule, Vec<ParseError>>;
}

pub trait ModuleResolver {
    fn compiled_module(&self, _path: &Path) -> Option<&SyntaxModule> {
        None
    }

    /// Resolve a static import from a canonical importer path to either source
    /// or an immutable toolchain-owned host interface module.
    fn resolve(&self, importer: &Path, specifier: &str) -> Result<ResolvedModule, String>;
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ResolvedModule {
    Source(CanonicalSourcePath),
    Host(HostModuleSpec),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum ImportTarget {
    Source(ModuleId),
    Host(HostModuleId),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ResolvedImport {
    pub exported: bool,
    pub specifier: String,
    pub byte_offset: usize,
    pub bindings: Vec<ImportBinding>,
    pub target: ImportTarget,
}

#[derive(Clone, Debug, PartialEq)]
pub struct SourceModule {
    pub id: ModuleId,
    pub path: PathBuf,
    pub syntax: SyntaxModule,
    pub imports: Vec<ResolvedImport>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ModuleGraph {
    entry: ModuleId,
    modules: Vec<SourceModule>,
    host_modules: Vec<HostModule>,
}

impl ModuleGraph {
    pub fn load(
        entry_path: impl AsRef<Path>,
        parser: &impl SourceParser,
        resolver: &impl ModuleResolver,
    ) -> Result<Self, Vec<FrontendFailure>> {
        let mut builder = GraphBuilder {
            modules: Vec::new(),
            module_by_path: HashMap::new(),
            host_modules: Vec::new(),
            host_module_by_name: HashMap::new(),
            pending: VecDeque::new(),
            failures: Vec::new(),
        };

        let entry_path = match CanonicalSourcePath::resolve(entry_path.as_ref()) {
            Ok(path) => path,
            Err(error) => {
                return Err(vec![FrontendFailure {
                    path: entry_path.as_ref().to_path_buf(),
                    phase: FailurePhase::Entry,
                    byte_offset: None,
                    message: format!("could not resolve entry source: {error}"),
                }]);
            }
        };
        let entry = match builder.register(&entry_path, resolver) {
            Ok(id) => id,
            Err(failure) => return Err(vec![failure]),
        };

        while let Some(module_id) = builder.pending.pop_front() {
            let index = module_id.index();
            let path = builder.modules[index].path.clone();
            let syntax = if let Some(module) = resolver.compiled_module(&path) {
                module.clone()
            } else {
                match parser.parse_module(Arc::clone(&builder.modules[index].syntax.source)) {
                    Ok(syntax) => syntax,
                    Err(errors) => {
                        builder
                            .failures
                            .extend(errors.into_iter().map(|error| FrontendFailure {
                                path: path.clone(),
                                phase: FailurePhase::Parse,
                                byte_offset: error.byte_offset,
                                message: error.message,
                            }));
                        continue;
                    }
                }
            };
            let imports = syntax::imports(&syntax);
            builder.modules[index].syntax = syntax;

            for import in imports {
                let resolved_target = match resolver.resolve(&path, &import.specifier) {
                    Ok(path) => path,
                    Err(message) => {
                        builder.failures.push(FrontendFailure {
                            path: path.clone(),
                            phase: FailurePhase::Resolve,
                            byte_offset: Some(import.byte_offset),
                            message,
                        });
                        continue;
                    }
                };
                let target = match resolved_target {
                    ResolvedModule::Source(target_path) => match builder.register(&target_path, resolver) {
                        Ok(id) => ImportTarget::Source(id),
                        Err(mut failure) => {
                            failure.byte_offset = Some(import.byte_offset);
                            builder.failures.push(failure);
                            continue;
                        }
                    },
                    ResolvedModule::Host(spec) => match builder.register_host(spec, &path) {
                        Ok(id) => ImportTarget::Host(id),
                        Err(mut failure) => {
                            failure.byte_offset = Some(import.byte_offset);
                            builder.failures.push(failure);
                            continue;
                        }
                    },
                };
                builder.modules[index].imports.push(ResolvedImport {
                    exported: import.exported,
                    specifier: import.specifier,
                    byte_offset: import.byte_offset,
                    bindings: import.bindings,
                    target,
                });
            }
        }

        if builder.failures.is_empty() {
            Ok(Self {
                entry,
                modules: builder.modules,
                host_modules: builder.host_modules,
            })
        } else {
            builder.failures.sort_by(|left, right| {
                left.path
                    .cmp(&right.path)
                    .then_with(|| left.byte_offset.cmp(&right.byte_offset))
                    .then_with(|| left.phase.cmp(&right.phase))
                    .then_with(|| left.message.cmp(&right.message))
            });
            Err(builder.failures)
        }
    }

    pub fn entry(&self) -> ModuleId {
        self.entry
    }

    pub fn modules(&self) -> &[SourceModule] {
        &self.modules
    }

    pub fn host_modules(&self) -> &[HostModule] {
        &self.host_modules
    }

    pub fn host_module(&self, id: HostModuleId) -> Option<&HostModule> {
        self.host_modules
            .get(id.index())
            .filter(|module| module.id == id)
    }

    pub fn module(&self, id: ModuleId) -> Option<&SourceModule> {
        self.modules
            .get(id.index())
            .filter(|module| module.id == id)
    }
}

pub struct CompilationSession {
    graph: ModuleGraph,
}

impl CompilationSession {
    pub fn load(
        entry_path: impl AsRef<Path>,
        parser: &impl SourceParser,
        resolver: &impl ModuleResolver,
    ) -> Result<Self, Vec<FrontendFailure>> {
        ModuleGraph::load(entry_path, parser, resolver).map(|graph| Self { graph })
    }

    pub fn graph(&self) -> &ModuleGraph {
        &self.graph
    }
}

struct GraphBuilder {
    modules: Vec<SourceModule>,
    module_by_path: HashMap<PathBuf, ModuleId>,
    host_modules: Vec<HostModule>,
    host_module_by_name: HashMap<String, HostModuleId>,
    pending: VecDeque<ModuleId>,
    failures: Vec<FrontendFailure>,
}

impl GraphBuilder {
    fn register_host(
        &mut self,
        spec: HostModuleSpec,
        importer: &Path,
    ) -> Result<HostModuleId, FrontendFailure> {
        if let Err(message) = spec.validate() {
            return Err(FrontendFailure {
                path: importer.to_path_buf(),
                phase: FailurePhase::Resolve,
                byte_offset: None,
                message,
            });
        }
        if let Some(id) = self.host_module_by_name.get(&spec.key.name).copied() {
            if self.host_modules[id.index()].spec == spec {
                return Ok(id);
            }
            return Err(FrontendFailure {
                path: importer.to_path_buf(),
                phase: FailurePhase::Resolve,
                byte_offset: None,
                message: format!(
                    "host module '{}' resolved to conflicting declarations",
                    spec.key.name
                ),
            });
        }
        let id =
            HostModuleId(
                u32::try_from(self.host_modules.len()).map_err(|_| FrontendFailure {
                    path: importer.to_path_buf(),
                    phase: FailurePhase::Load,
                    byte_offset: None,
                    message: "host module graph exceeds the supported ID range".to_owned(),
                })?,
            );
        self.host_module_by_name.insert(spec.key.name.clone(), id);
        self.host_modules.push(HostModule { id, spec });
        Ok(id)
    }

    fn register(
        &mut self,
        canonical_path: &CanonicalSourcePath,
        resolver: &impl ModuleResolver,
    ) -> Result<ModuleId, FrontendFailure> {
        let path = canonical_path.as_path();

        if let Some(id) = self.module_by_path.get(path) {
            return Ok(*id);
        }

        let source = if let Some(module) = resolver.compiled_module(path) {
            Arc::clone(&module.source)
        } else {
            fs::read_to_string(path)
                .map(Arc::<str>::from)
                .map_err(|error| FrontendFailure {
                    path: path.to_path_buf(),
                    phase: FailurePhase::Load,
                    byte_offset: None,
                    message: format!("could not read UTF-8 source file: {error}"),
                })?
        };
        let id = ModuleId(
            u32::try_from(self.modules.len()).map_err(|_| FrontendFailure {
                path: path.to_path_buf(),
                phase: FailurePhase::Load,
                byte_offset: None,
                message: "module graph exceeds the supported module ID range".to_owned(),
            })?,
        );

        self.module_by_path.insert(path.to_path_buf(), id);
        self.modules.push(SourceModule {
            id,
            path: path.to_path_buf(),
            syntax: SyntaxModule {
                source,
                items: Vec::new(),
                span: Span { start: 0, end: 0 },
            },
            imports: Vec::new(),
        });
        self.pending.push_back(id);
        Ok(id)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::resolver::PackageResolver;
    use crate::source_parser::VjSourceParser;
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_TEMP_ID: AtomicU64 = AtomicU64::new(0);

    struct TempTree(PathBuf);

    impl TempTree {
        fn new() -> Self {
            let id = NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed);
            let path = std::env::temp_dir().join(format!(
                "vj-engine-module-graph-{}-{id}",
                std::process::id()
            ));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }

        fn write(&self, relative: &str, source: &str) -> PathBuf {
            let path = self.0.join(relative);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, source).unwrap();
            path
        }

        fn package_resolver(&self) -> PackageResolver {
            self.package_resolver_with_hosts(Vec::new())
        }

        fn package_resolver_with_hosts(
            &self,
            host_modules: Vec<HostModuleSpec>,
        ) -> PackageResolver {
            self.write(
                "vj.json",
                r#"{"manifestVersion":1,"name":"fixture","version":"1.0.0","entry":"main","exports":{".":"main"}}"#,
            );
            if !self.0.join("stdlib/json.vj").exists() {
                self.write("stdlib/json.vj", "");
            }
            PackageResolver::load(self.0.join("main.vj"), self.0.join("stdlib"), host_modules)
                .unwrap()
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[derive(Default)]
    struct CountingSourceParser {
        inner: VjSourceParser,
        calls: std::sync::atomic::AtomicUsize,
    }

    impl SourceParser for CountingSourceParser {
        fn parse_module(&self, source: Arc<str>) -> Result<SyntaxModule, Vec<ParseError>> {
            self.calls.fetch_add(1, Ordering::Relaxed);
            let source_owner = Arc::clone(&source);
            let syntax = self.inner.parse_module(source)?;
            assert!(Arc::ptr_eq(&source_owner, &syntax.source));
            Ok(syntax)
        }
    }

    #[test]
    fn loads_cycles_and_canonical_aliases_once() {
        crate::isolate_test!(
            loads_cycles_and_canonical_aliases_once,
            __isolated_body_loads_cycles_and_canonical_aliases_once
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_loads_cycles_and_canonical_aliases_once() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { value } from \"./lib.vj\";\nimport { value as other } from \"./nested/../lib.vj\";\n",
        );
        fs::create_dir_all(tree.0.join("nested")).unwrap();
        tree.write("lib.vj", "import { entry } from \"./main.vj\";\n");

        let parser = CountingSourceParser::default();
        let resolver = tree.package_resolver();
        let session = CompilationSession::load(&entry, &parser, &resolver).unwrap();
        let graph = session.graph();

        assert_eq!(graph.modules().len(), 2);
        assert_eq!(graph.entry().index(), 0);
        assert_eq!(graph.modules()[0].syntax.items.len(), 2);
        assert_eq!(graph.modules()[1].syntax.items.len(), 1);
        assert_eq!(graph.modules()[0].imports.len(), 2);
        assert_eq!(graph.modules()[1].imports.len(), 1);
        assert_eq!(parser.calls.load(Ordering::Relaxed), 2);
        assert_eq!(
            graph.modules()[0].imports[0].target,
            graph.modules()[0].imports[1].target
        );
        assert_eq!(
            graph.modules()[1].imports[0].target,
            ImportTarget::Source(graph.entry())
        );
    }

    #[test]
    fn resolution_failure_never_publishes_a_partial_graph() {
        crate::isolate_test!(
            resolution_failure_never_publishes_a_partial_graph,
            __isolated_body_resolution_failure_never_publishes_a_partial_graph
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolution_failure_never_publishes_a_partial_graph() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { missing } from \"./missing.vj\";\nimport { x } from \"bare-module\";\n",
        );

        let resolver = tree.package_resolver();
        let failures = ModuleGraph::load(&entry, &VjSourceParser, &resolver).unwrap_err();
        assert_eq!(failures.len(), 2);
        assert!(failures.windows(2).all(|pair| pair[0].path <= pair[1].path));
        assert!(
            failures
                .iter()
                .any(|failure| failure.phase == FailurePhase::Resolve)
        );
    }

    #[test]
    fn source_read_failures_remain_distinct_from_resolution_failures() {
        crate::isolate_test!(
            source_read_failures_remain_distinct_from_resolution_failures,
            __isolated_body_source_read_failures_remain_distinct_from_resolution_failures
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_source_read_failures_remain_distinct_from_resolution_failures() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "import { value } from \"./invalid.vj\";\n");
        fs::write(tree.0.join("invalid.vj"), [0xff]).unwrap();

        let resolver = tree.package_resolver();
        let failures = ModuleGraph::load(&entry, &VjSourceParser, &resolver).unwrap_err();

        assert_eq!(failures.len(), 1);
        assert_eq!(failures[0].phase, FailurePhase::Load);
        assert!(failures[0].message.contains("UTF-8"));
    }

    #[test]
    fn reports_parse_failures_with_source_offsets() {
        crate::isolate_test!(
            reports_parse_failures_with_source_offsets,
            __isolated_body_reports_parse_failures_with_source_offsets
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reports_parse_failures_with_source_offsets() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "header\nimport { value as } from \"module\";\n");

        let resolver = tree.package_resolver();
        let failures = ModuleGraph::load(&entry, &VjSourceParser, &resolver).unwrap_err();

        assert_eq!(failures.len(), 1);
        assert_eq!(failures[0].phase, FailurePhase::Parse);
        assert!(failures[0].byte_offset.unwrap() > 7);
    }

    #[test]
    fn canonical_path_identity_is_stable_after_vector_growth() {
        crate::isolate_test!(
            canonical_path_identity_is_stable_after_vector_growth,
            __isolated_body_canonical_path_identity_is_stable_after_vector_growth
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_canonical_path_identity_is_stable_after_vector_growth() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { a } from \"./a.vj\";\nimport { b } from \"./b.vj\";\nimport { again } from \"./a.vj\";\n",
        );
        tree.write("a.vj", "");
        tree.write("b.vj", "");

        let resolver = tree.package_resolver();
        let graph = ModuleGraph::load(&entry, &VjSourceParser, &resolver).unwrap();

        assert_eq!(graph.modules().len(), 3);
        assert_eq!(
            graph.modules()[0].imports[0].target,
            graph.modules()[0].imports[2].target
        );
        assert_eq!(
            graph
                .module(match graph.modules()[0].imports[0].target {
                    ImportTarget::Source(id) => id,
                    ImportTarget::Host(_) => panic!("expected a source module"),
                })
                .unwrap()
                .path
                .file_name()
                .unwrap(),
            "a.vj"
        );
    }

    #[test]
    fn package_resolver_feeds_canonical_modules_to_graph_loader() {
        crate::isolate_test!(
            package_resolver_feeds_canonical_modules_to_graph_loader,
            __isolated_body_package_resolver_feeds_canonical_modules_to_graph_loader
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_package_resolver_feeds_canonical_modules_to_graph_loader() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import json from \"std.json\";\nimport { value } from \"./lib\";\n",
        );
        tree.write("lib.vj", "");
        let resolver = tree.package_resolver();
        let session = CompilationSession::load(&entry, &VjSourceParser, &resolver).unwrap();
        let graph = session.graph();

        assert_eq!(graph.modules().len(), 3);
        assert_eq!(graph.modules()[0].imports.len(), 2);
        assert!(graph.modules().iter().all(|module| {
            module.imports.iter().all(|import| match import.target {
                ImportTarget::Source(id) => graph.module(id).is_some(),
                ImportTarget::Host(id) => graph.host_module(id).is_some(),
            })
        }));
    }

    #[test]
    fn module_initialization_orders_imports_before_importers_once() {
        crate::isolate_test!(
            module_initialization_orders_imports_before_importers_once,
            __isolated_body_module_initialization_orders_imports_before_importers_once
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_module_initialization_orders_imports_before_importers_once() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import * as left from \"./left.vj\"\nimport * as right from \"./right.vj\"\n",
        );
        tree.write("left.vj", "import * as shared from \"./shared.vj\"\n");
        tree.write("right.vj", "import * as shared from \"./shared.vj\"\n");
        tree.write("shared.vj", "");
        let graph = ModuleGraph::load(&entry, &VjSourceParser, &tree.package_resolver()).unwrap();

        let plan = crate::module_initialization::plan_module_initialization(&graph).unwrap();
        let names = plan
            .modules
            .iter()
            .map(|id| {
                graph
                    .module(*id)
                    .unwrap()
                    .path
                    .file_stem()
                    .unwrap()
                    .to_string_lossy()
                    .into_owned()
            })
            .collect::<Vec<_>>();

        assert_eq!(names, ["shared", "left", "right", "main"]);
    }

    #[test]
    fn complete_module_analysis_rejects_static_import_cycles() {
        crate::isolate_test!(
            complete_module_analysis_rejects_static_import_cycles,
            __isolated_body_complete_module_analysis_rejects_static_import_cycles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_complete_module_analysis_rejects_static_import_cycles() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "import * as other from \"./other.vj\"\n");
        tree.write("other.vj", "import * as main from \"./main.vj\"\n");
        let graph = ModuleGraph::load(&entry, &VjSourceParser, &tree.package_resolver()).unwrap();

        let diagnostics = match crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        ) {
            Err(diagnostics) => diagnostics,
            Ok(_) => panic!("static import cycle was accepted"),
        };

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(
            diagnostics[0].code,
            crate::semantic::SemanticDiagnosticCode::ModuleImportCycle
        );
        assert!(diagnostics[0].message.contains("main.vj ->"));
    }

    #[test]
    fn checked_program_publishes_only_after_uncalled_bodies_are_validated() {
        crate::isolate_test!(
            checked_program_publishes_only_after_uncalled_bodies_are_validated,
            __isolated_body_checked_program_publishes_only_after_uncalled_bodies_are_validated
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_program_publishes_only_after_uncalled_bodies_are_validated() {
        let tree = TempTree::new();
        let entry = tree.write("main.vj", "func main() -> int { return 42; }\n");
        let session =
            CompilationSession::load(&entry, &VjSourceParser, &tree.package_resolver()).unwrap();
        let checked = crate::checked_program::CheckedProgram::check(
            &session,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        assert_eq!(checked.graph().modules().len(), 1);
        assert_eq!(checked.initialization_order().len(), 1);

        let invalid_entry = tree.write(
            "invalid.vj",
            "func main() -> int { return 0; }\nfunc neverCalled() -> int { return 1 + \"x\"; }\n",
        );
        let invalid_session =
            CompilationSession::load(&invalid_entry, &VjSourceParser, &tree.package_resolver())
                .unwrap();
        let diagnostics = match crate::checked_program::CheckedProgram::check(
            &invalid_session,
            &crate::semantic::PreludeSymbols::default(),
        ) {
            Err(diagnostics) => diagnostics,
            Ok(_) => panic!("invalid uncalled function body was published"),
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::TypeMismatch
        }));
    }

    #[test]
    fn checked_program_types_scoped_enum_variant_constructors() {
        crate::isolate_test!(
            checked_program_types_scoped_enum_variant_constructors,
            __isolated_body_checked_program_types_scoped_enum_variant_constructors
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_program_types_scoped_enum_variant_constructors() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import * as values from \"./values.vj\"\nfunc main() -> values.JsonValue { return values.JsonValue::Bool(true); }\nfunc nested() -> values.JsonValue { return values.JsonValue::Array([values.JsonValue::Bool(true)]); }\nfunc empty() -> values.JsonValue { return values.JsonValue::Empty; }\n",
        );
        tree.write(
            "values.vj",
            "export enum JsonValue { Bool(bool), Array([JsonValue]), Empty }\n",
        );
        let session =
            CompilationSession::load(&entry, &VjSourceParser, &tree.package_resolver()).unwrap();
        let checked = crate::checked_program::CheckedProgram::check(
            &session,
            &crate::semantic::PreludeSymbols::default(),
        );
        if let Err(diagnostics) = checked {
            panic!("valid enum constructor was rejected: {diagnostics:?}");
        }

        let invalid_entry = tree.write(
            "invalid.vj",
            "import * as values from \"./values.vj\"\nfunc main() -> values.JsonValue { return values.JsonValue::Bool(1); }\n",
        );
        let invalid_session =
            CompilationSession::load(&invalid_entry, &VjSourceParser, &tree.package_resolver())
                .unwrap();
        let diagnostics = match crate::checked_program::CheckedProgram::check(
            &invalid_session,
            &crate::semantic::PreludeSymbols::default(),
        ) {
            Err(diagnostics) => diagnostics,
            Ok(_) => panic!("enum constructor accepted a mismatched payload"),
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::TypeMismatch
        }));

        let missing_entry = tree.write(
            "missing.vj",
            "import * as values from \"./values.vj\"\nfunc main() -> values.JsonValue { return values.JsonValue::Missing; }\n",
        );
        let missing_session =
            CompilationSession::load(&missing_entry, &VjSourceParser, &tree.package_resolver())
                .unwrap();
        let diagnostics = match crate::checked_program::CheckedProgram::check(
            &missing_session,
            &crate::semantic::PreludeSymbols::default(),
        ) {
            Err(diagnostics) => diagnostics,
            Ok(_) => panic!("unknown enum variant was accepted"),
        };
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::UnresolvedValueName
        }));
    }

    #[test]
    fn checked_program_checks_enum_match_identity_arity_exhaustiveness_and_bindings() {
        crate::isolate_test!(checked_program_checks_enum_match_identity_arity_exhaustiveness_and_bindings, __isolated_body_checked_program_checks_enum_match_identity_arity_exhaustiveness_and_bindings);
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_program_checks_enum_match_identity_arity_exhaustiveness_and_bindings()
     {
        let tree = TempTree::new();
        let valid_entry = tree.write(
            "main.vj",
            "enum Value { Bool(bool), Number(int), Empty }\nfunc main(value: Value) -> int { match value {\nValue::Bool(flag) => { if (flag) { return 1; } else { return 0; } }\nValue::Number(number) => { return number; }\nValue::Empty => { return 0; }\n} }\n",
        );
        let valid_session =
            CompilationSession::load(&valid_entry, &VjSourceParser, &tree.package_resolver())
                .unwrap();
        let checked = crate::checked_program::CheckedProgram::check(
            &valid_session,
            &crate::semantic::PreludeSymbols::default(),
        );
        if let Err(diagnostics) = checked {
            panic!("valid exhaustive enum match was rejected: {diagnostics:?}");
        }

        let non_exhaustive_entry = tree.write(
            "main.vj",
            "enum Value { Bool(bool), Empty }\nfunc main(value: Value) -> int { match value { Value::Bool(flag) => { return 1; } } }\n",
        );
        let non_exhaustive_session = CompilationSession::load(
            &non_exhaustive_entry,
            &VjSourceParser,
            &tree.package_resolver(),
        )
        .unwrap();
        let diagnostics = crate::checked_program::CheckedProgram::check(
            &non_exhaustive_session,
            &crate::semantic::PreludeSymbols::default(),
        )
        .err()
        .expect("non-exhaustive match must fail checking");
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::NonExhaustiveMatch
        }));

        let wrong_arity_entry = tree.write(
            "main.vj",
            "enum Value { Number(int), Empty }\nfunc main(value: Value) { match value {\nValue::Number => {}\nValue::Empty => {}\n} }\n",
        );
        let wrong_arity_session = CompilationSession::load(
            &wrong_arity_entry,
            &VjSourceParser,
            &tree.package_resolver(),
        )
        .unwrap();
        let diagnostics = crate::checked_program::CheckedProgram::check(
            &wrong_arity_session,
            &crate::semantic::PreludeSymbols::default(),
        )
        .err()
        .expect("wrong payload arity must fail checking");
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::MatchPayloadArity
        }));

        let invalid_identity_entry = tree.write(
            "main.vj",
            "enum Value { Empty } enum Other { Empty } func main(value: Value) { match value { Other::Empty => {}, _ => {} } }\n",
        );
        let invalid_identity_session = CompilationSession::load(
            &invalid_identity_entry,
            &VjSourceParser,
            &tree.package_resolver(),
        )
        .unwrap();
        let diagnostics = crate::checked_program::CheckedProgram::check(
            &invalid_identity_session,
            &crate::semantic::PreludeSymbols::default(),
        )
        .err()
        .expect("a variant from another enum must be rejected");
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::InvalidMatchPattern
        }));

        let duplicate_entry = tree.write(
            "main.vj",
            "enum Value { Empty } func main(value: Value) { match value { Value::Empty => {}, Value::Empty => {} } }\n",
        );
        let duplicate_session =
            CompilationSession::load(&duplicate_entry, &VjSourceParser, &tree.package_resolver())
                .unwrap();
        let diagnostics = crate::checked_program::CheckedProgram::check(
            &duplicate_session,
            &crate::semantic::PreludeSymbols::default(),
        )
        .err()
        .expect("a repeated enum variant must be rejected");
        assert!(diagnostics.iter().any(|diagnostic| {
            diagnostic.code == crate::semantic::SemanticDiagnosticCode::DuplicateMatchArm
        }));
    }

    #[test]
    fn host_modules_are_source_free_graph_nodes_with_checked_named_imports() {
        crate::isolate_test!(
            host_modules_are_source_free_graph_nodes_with_checked_named_imports,
            __isolated_body_host_modules_are_source_free_graph_nodes_with_checked_named_imports
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_modules_are_source_free_graph_nodes_with_checked_named_imports() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { sum } from \"std.json\";\nfunc main() -> int { return sum(40, 2); }\n",
        );
        tree.write(
            "stdlib/json.vj",
            "import { hostAdd } from \"intrinsic.math\";\nimport { hostAdd as hostPlus } from \"intrinsic.math\";\nexport func sum(left: int, right: int) -> int { return hostPlus(left, right); }\n",
        );
        let spec = HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.math".to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: vec![HostFunctionSpec {
                name: "hostAdd".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: vec![
                        crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                        crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                    ],
                    result: crate::types::ExternalType::Builtin(crate::types::BuiltinType::Int),
                },
            }],
        };
        let resolver = tree.package_resolver_with_hosts(vec![spec]);
        let parser = CountingSourceParser::default();
        let graph = ModuleGraph::load(&entry, &parser, &resolver).unwrap();

        assert_eq!(graph.modules().len(), 2);
        assert_eq!(graph.host_modules().len(), 1);
        assert_eq!(parser.calls.load(Ordering::Relaxed), 2);
        assert_eq!(
            graph.modules()[1].imports[0].target,
            ImportTarget::Host(graph.host_modules()[0].id)
        );
        assert_eq!(
            graph.modules()[1].imports[0].target,
            graph.modules()[1].imports[1].target
        );

        let mut analysis = crate::module_analysis::analyze_modules(
            &graph,
            &crate::semantic::PreludeSymbols::default(),
        )
        .unwrap();
        crate::body_analysis::analyze_bodies(&graph, &mut analysis).unwrap();
    }

    #[test]
    fn host_abi_rejects_malformed_nominal_type_keys() {
        crate::isolate_test!(
            host_abi_rejects_malformed_nominal_type_keys,
            __isolated_body_host_abi_rejects_malformed_nominal_type_keys
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_host_abi_rejects_malformed_nominal_type_keys() {
        let module = HostModuleSpec {
            key: HostModuleKey {
                name: "intrinsic.json".to_owned(),
                abi_version: 1,
            },
            nominal_types: Vec::new(),
            functions: vec![HostFunctionSpec {
                name: "parse".to_owned(),
                signature: ExternalFunctionSignature {
                    parameters: Vec::new(),
                    result: ExternalType::Nominal(ExternalNominalType {
                        module: "std../outside".to_owned(),
                        name: "JsonValue".to_owned(),
                    }),
                },
            }],
        };
        assert!(module.validate().is_err());
    }
}
