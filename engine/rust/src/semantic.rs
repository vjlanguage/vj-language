//! Graph-wide module declaration and import binding validation.
//!
//! This is the first semantic phase. It does not yet type-check expressions or
//! function bodies; successful output must not be treated as a fully checked
//! program.

use crate::module_graph::{HostFunctionId, ImportTarget, ModuleGraph, ModuleId};
use crate::syntax::{
    Block, Expr, ExprKind, Function, FunctionExpr, ImportBindingKind, ItemKind, LambdaBody,
    MatchPattern, Module as SyntaxModule, Name, Span, Stmt, StmtKind, TemplatePart, TypePath,
    Variable,
};
use crate::types::ExternalFunctionSignature;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, HashMap};
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct DeclarationId {
    pub module: ModuleId,
    pub item_index: usize,
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct MethodDeclarationId {
    pub module: ModuleId,
    pub impl_item_index: usize,
    pub method_index: usize,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum ModuleBinding {
    Declaration(DeclarationId),
    EnumVariant {
        declaration: DeclarationId,
        variant_index: usize,
    },
    Namespace(ModuleId),
    HostFunction(HostFunctionId),
}

#[derive(Clone, Copy, Debug, Eq, Ord, PartialEq, PartialOrd)]
pub enum SemanticDiagnosticCode {
    DuplicateModuleName,
    DuplicateLocalName,
    DuplicateStructField,
    DuplicateTypeParameter,
    InvalidQualifiedTypePath,
    InvalidSemanticInput,
    InvalidFunctionSignature,
    InvalidControlFlow,
    InfiniteTypeSize,
    ModuleImportCycle,
    MissingParameterType,
    MissingModuleValueType,
    MissingReturn,
    UninitializedBinding,
    InvalidReturn,
    InvalidAwaitContext,
    AwaitNonTask,
    TypeMismatch,
    InvalidMatchScrutinee,
    InvalidMatchPattern,
    MatchPayloadArity,
    DuplicateMatchArm,
    NonExhaustiveMatch,
    UnsupportedTypeRule,
    InvalidTypeName,
    RecursiveTypeAlias,
    ResourceLimit,
    TypeArgumentCount,
    UnresolvedNamedImport,
    UnresolvedTypeName,
    UnresolvedValueName,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct SemanticDiagnostic {
    pub path: PathBuf,
    pub byte_offset: usize,
    pub code: SemanticDiagnosticCode,
    pub message: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct ModuleSymbols {
    pub module: ModuleId,
    declarations: HashMap<String, DeclarationId>,
    exports: HashMap<String, DeclarationId>,
    bindings: HashMap<String, ModuleBinding>,
    overloads: HashMap<String, Overloads>,
    exported_overloads: HashMap<String, Overloads>,
}

type Overloads = BTreeMap<usize, DeclarationId>;

fn fixed_arity(item: &ItemKind) -> Option<usize> {
    let ItemKind::Function(function) = item else { return None };
    function.parameters.iter().all(|parameter| !parameter.variadic && parameter.default.is_none())
        .then_some(function.parameters.len())
}

impl ModuleSymbols {
    pub fn declaration(&self, name: &str) -> Option<DeclarationId> {
        self.declarations.get(name).copied()
    }

    pub(crate) fn contains_declaration(&self, name: &str, declaration: DeclarationId) -> bool {
        self.declaration(name) == Some(declaration)
            || self.overloads.get(name).is_some_and(|family| family.values().any(|id| *id == declaration))
    }

    pub fn exported_declaration(&self, name: &str) -> Option<DeclarationId> {
        self.exports.get(name).copied()
    }

    pub fn binding(&self, name: &str) -> Option<ModuleBinding> {
        self.bindings.get(name).copied()
    }
}

/// Module-level declaration and import bindings for a parsed, resolved graph.
///
/// A successful result validates only module-scope names. It is not a checked
/// program: local scopes, type rules, and every function body remain unchecked.
pub fn resolve_module_symbols(
    graph: &ModuleGraph,
) -> Result<Vec<ModuleSymbols>, Vec<SemanticDiagnostic>> {
    let mut diagnostics = Vec::new();
    let mut modules = Vec::with_capacity(graph.modules().len());

    // Resolve source imports after their dependencies. The graph builder keeps
    // entry modules first, while re-exported declarations need the dependency
    // symbol table to be complete before an importer is checked.
    fn dependency_first_order(
        index: usize,
        graph: &ModuleGraph,
        states: &mut [u8],
        order: &mut Vec<usize>,
    ) {
        if states[index] == 2 {
            return;
        }
        if states[index] == 1 {
            return;
        }
        states[index] = 1;
        for import in &graph.modules()[index].imports {
            if let ImportTarget::Source(target) = import.target {
                dependency_first_order(target.index(), graph, states, order);
            }
        }
        states[index] = 2;
        order.push(index);
    }

    let mut order = Vec::with_capacity(graph.modules().len());
    let mut states = vec![0; graph.modules().len()];
    for index in 0..graph.modules().len() {
        dependency_first_order(index, graph, &mut states, &mut order);
    }

    for module in graph.modules() {
        let mut symbols = ModuleSymbols {
            module: module.id,
            declarations: HashMap::new(),
            exports: HashMap::new(),
            bindings: HashMap::new(),
            overloads: HashMap::new(),
            exported_overloads: HashMap::new(),
        };

        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let Some((name, span)) = declaration_name(&item.kind) else {
                continue;
            };
            let name_text = module.syntax.name_text(name);
            let declaration = DeclarationId {
                module: module.id,
                item_index,
            };
            if let Some(&previous) = symbols.declarations.get(name_text) {
                let previous_item = &module.syntax.items[previous.item_index];
                if name_text != "main"
                    && let (Some(arity), Some(previous_arity)) =
                        (fixed_arity(&item.kind), fixed_arity(&previous_item.kind))
                    && arity != previous_arity
                    && !symbols.overloads.get(name_text).is_some_and(|family| family.contains_key(&arity))
                {
                    symbols.overloads.entry(name_text.to_owned())
                        .or_insert_with(|| BTreeMap::from([(previous_arity, previous)]))
                        .insert(arity, declaration);
                    if item.exported {
                        if let Some(&public) = symbols.exports.get(name_text) {
                            let public_arity = fixed_arity(&module.syntax.items[public.item_index].kind)
                                .expect("exported member of a fixed-arity overload family");
                            symbols.exported_overloads.entry(name_text.to_owned())
                                .or_insert_with(|| BTreeMap::from([(public_arity, public)]))
                                .insert(arity, declaration);
                        } else {
                            symbols.exports.insert(name_text.to_owned(), declaration);
                        }
                    }
                    continue;
                }
                diagnostics.push(SemanticDiagnostic {
                    path: module.path.clone(),
                    byte_offset: span.start,
                    code: SemanticDiagnosticCode::DuplicateModuleName,
                    message: format!(
                        "duplicate module declaration '{name_text}' (first declared at byte {})",
                        declaration_name(&previous_item.kind)
                            .map_or(previous_item.span.start, |(_, previous_span)| previous_span
                                .start)
                    ),
                });
                continue;
            }
            symbols
                .declarations
                .insert(name_text.to_owned(), declaration);
            if item.exported {
                symbols.exports.insert(name_text.to_owned(), declaration);
            }
            symbols.bindings.insert(
                name_text.to_owned(),
                ModuleBinding::Declaration(declaration),
            );
        }
        modules.push(symbols);
    }

    for index in order {
        let module = &graph.modules()[index];
        let mut pending_bindings = Vec::new();
        for import in &module.imports {
            for binding in &import.bindings {
                let local_name = binding.local_name.as_str();
                let mut overloads = None;
                let resolved = match import.target {
                    ImportTarget::Source(target_id) => {
                        let Some(target) = graph.module(target_id) else {
                            continue;
                        };
                        let target_symbols = &modules[target_id.index()];
                        match &binding.kind {
                            ImportBindingKind::Default | ImportBindingKind::Namespace => {
                                Some(ModuleBinding::Namespace(target_id))
                            }
                            ImportBindingKind::Named(imported_name) => {
                                match target_symbols.exported_declaration(imported_name) {
                                    Some(declaration) => {
                                        overloads = target_symbols.exported_overloads.get(imported_name).cloned();
                                        Some(ModuleBinding::Declaration(declaration))
                                    }
                                    None => {
                                        diagnostics.push(SemanticDiagnostic {
                                            path: module.path.clone(),
                                            byte_offset: binding.byte_offset,
                                            code: SemanticDiagnosticCode::UnresolvedNamedImport,
                                            message: format!(
                                                "module '{}' does not export '{imported_name}'",
                                                target.path.display()
                                            ),
                                        });
                                        None
                                    }
                                }
                            }
                        }
                    }
                    ImportTarget::Host(host_id) => {
                        let Some(target) = graph.host_module(host_id) else {
                            continue;
                        };
                        match &binding.kind {
                            ImportBindingKind::Named(imported_name) => target
                                .spec
                                .functions
                                .iter()
                                .position(|function| function.name == *imported_name)
                                .map(|ordinal| {
                                    ModuleBinding::HostFunction(HostFunctionId::new(
                                        host_id, ordinal,
                                    ))
                                })
                                .or_else(|| {
                                    diagnostics.push(SemanticDiagnostic {
                                        path: module.path.clone(),
                                        byte_offset: binding.byte_offset,
                                        code: SemanticDiagnosticCode::UnresolvedNamedImport,
                                        message: format!(
                                            "host module '{}' does not export '{imported_name}'",
                                            target.spec.key.name
                                        ),
                                    });
                                    None
                                }),
                            ImportBindingKind::Default | ImportBindingKind::Namespace => {
                                diagnostics.push(SemanticDiagnostic {
                                    path: module.path.clone(),
                                    byte_offset: binding.byte_offset,
                                    code: SemanticDiagnosticCode::UnresolvedNamedImport,
                                    message: format!(
                                        "host module '{}' supports named function imports only",
                                        target.spec.key.name
                                    ),
                                });
                                None
                            }
                        }
                    }
                };
                let Some(resolved) = resolved else {
                    continue;
                };
                pending_bindings.push((
                    local_name.to_owned(),
                    binding.local_byte_offset,
                    resolved,
                    import.exported,
                    overloads,
                ));
            }
        }

        let module_symbols = &mut modules[index];
        for (local_name, byte_offset, resolved, exported, overloads) in pending_bindings {
            if let Some(existing) = module_symbols.bindings.get(&local_name).copied() {
                // A public re-export normally has a matching local import so
                // declarations in the current module can use the type/value.
                // Treat that pair as one binding when both imports resolve to
                // the same declaration; a genuinely conflicting import still
                // fails closed below.
                if existing == resolved && module_symbols.overloads.get(&local_name) == overloads.as_ref() {
                    if exported {
                        if let Some(family) = overloads {
                            module_symbols.exported_overloads.insert(local_name.clone(), family);
                        }
                        if let ModuleBinding::Declaration(declaration) = resolved {
                            module_symbols
                                .exports
                                .insert(local_name.clone(), declaration);
                        }
                    }
                    continue;
                }
                diagnostics.push(SemanticDiagnostic {
                    path: module.path.clone(),
                    byte_offset,
                    code: SemanticDiagnosticCode::DuplicateModuleName,
                    message: format!(
                        "import binding '{local_name}' conflicts with another module binding"
                    ),
                });
                continue;
            }
            if let Some(family) = overloads {
                if exported {
                    module_symbols.exported_overloads.insert(local_name.clone(), family.clone());
                }
                module_symbols.overloads.insert(local_name.clone(), family);
            }
            if exported {
                if let ModuleBinding::Declaration(declaration) = resolved {
                    module_symbols
                        .exports
                        .insert(local_name.clone(), declaration);
                }
            }
            module_symbols.bindings.insert(local_name, resolved);
        }
    }

    if diagnostics.is_empty() {
        Ok(modules)
    } else {
        diagnostics.sort_by(|left, right| {
            left.path
                .cmp(&right.path)
                .then_with(|| left.byte_offset.cmp(&right.byte_offset))
                .then_with(|| left.code.cmp(&right.code))
                .then_with(|| left.message.cmp(&right.message))
        });
        Err(diagnostics)
    }
}

#[derive(Clone, Copy, Debug, Eq, Hash, Ord, PartialEq, PartialOrd, Serialize, Deserialize)]
pub struct LocalBindingId {
    pub module: ModuleId,
    pub ordinal: usize,
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct PreludeBindingId(usize);

impl PreludeBindingId {
    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) const fn index(self) -> usize {
        self.0
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) fn from_index(index: usize) -> Self {
        Self(index)
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum PreludeError {
    DuplicateName,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum ResolvedValue {
    Local(LocalBindingId),
    Module(ModuleBinding),
    Prelude(PreludeBindingId),
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct PreludeSymbols {
    values: HashMap<String, PreludeBindingId>,
    functions: HashMap<PreludeBindingId, ExternalFunctionSignature>,
}

impl PreludeSymbols {
    /// Stable identity for value names and callable signatures consumed by
    /// whole-program semantic checking.
    pub fn compilation_fingerprint(&self) -> [u8; 32] {
        let mut values = self.values.iter().collect::<Vec<_>>();
        values.sort_by(|left, right| left.0.cmp(right.0));
        let mut hasher = blake3::Hasher::new();
        hasher.update(b"vj-prelude-abi-v1");
        for (name, binding) in values {
            hash_fingerprint_field(&mut hasher, name.as_bytes());
            hasher.update(&(binding.0 as u64).to_le_bytes());
            match self.functions.get(binding) {
                Some(signature) => {
                    hasher.update(&[1]);
                    let encoded = serde_json::to_vec(signature)
                        .expect("external function signatures are serializable");
                    hash_fingerprint_field(&mut hasher, &encoded);
                }
                None => {
                    hasher.update(&[0]);
                }
            }
        }
        *hasher.finalize().as_bytes()
    }

    /// Create the explicit set of compiler-provided value names visible in
    /// every module. Name resolution never silently accepts other names.
    pub fn from_names<I, S>(names: I) -> Self
    where
        I: IntoIterator<Item = S>,
        S: AsRef<str>,
    {
        let mut names = names
            .into_iter()
            .map(|name| name.as_ref().to_owned())
            .collect::<Vec<_>>();
        names.sort_unstable();
        names.dedup();
        let values = names
            .into_iter()
            .enumerate()
            .map(|(index, name)| (name, PreludeBindingId(index)))
            .collect();
        Self {
            values,
            functions: HashMap::new(),
        }
    }

    /// Construct prelude declarations with ordinary, monomorphic function
    /// types. Builtins whose rules depend on argument types need a dedicated
    /// call-checking form instead of an inaccurate erased function type.
    pub fn from_functions<I, S>(functions: I) -> Result<Self, PreludeError>
    where
        I: IntoIterator<Item = (S, ExternalFunctionSignature)>,
        S: AsRef<str>,
    {
        Self::from_declarations(std::iter::empty::<String>(), functions)
    }

    /// Construct one prelude namespace containing typed callable values and
    /// explicitly named values whose type contract is not modeled yet.
    pub fn from_declarations<I, S, J, T>(names: I, functions: J) -> Result<Self, PreludeError>
    where
        I: IntoIterator<Item = S>,
        S: AsRef<str>,
        J: IntoIterator<Item = (T, ExternalFunctionSignature)>,
        T: AsRef<str>,
    {
        let mut declarations = names
            .into_iter()
            .map(|name| (name.as_ref().to_owned(), None))
            .chain(
                functions
                    .into_iter()
                    .map(|(name, signature)| (name.as_ref().to_owned(), Some(signature))),
            )
            .collect::<Vec<_>>();
        declarations.sort_by(|left, right| left.0.cmp(&right.0));
        if declarations.windows(2).any(|pair| pair[0].0 == pair[1].0) {
            return Err(PreludeError::DuplicateName);
        }

        let mut values = HashMap::with_capacity(declarations.len());
        let mut signatures = HashMap::new();
        for (index, (name, signature)) in declarations.into_iter().enumerate() {
            let binding = PreludeBindingId(index);
            values.insert(name, binding);
            if let Some(signature) = signature {
                signatures.insert(binding, signature);
            }
        }
        Ok(Self {
            values,
            functions: signatures,
        })
    }

    pub fn binding(&self, name: &str) -> Option<PreludeBindingId> {
        self.values.get(name).copied()
    }

    pub fn function(&self, binding: PreludeBindingId) -> Option<&ExternalFunctionSignature> {
        self.functions.get(&binding)
    }

    pub fn functions(
        &self,
    ) -> impl Iterator<Item = (PreludeBindingId, &ExternalFunctionSignature)> {
        self.functions
            .iter()
            .map(|(binding, signature)| (*binding, signature))
    }
}

fn hash_fingerprint_field(hasher: &mut blake3::Hasher, bytes: &[u8]) {
    hasher.update(&(bytes.len() as u64).to_le_bytes());
    hasher.update(bytes);
}

#[derive(Clone, Debug, PartialEq)]
pub struct ModuleNameResolution {
    pub module: ModuleId,
    /// References to value names, keyed by their source span.
    pub references: HashMap<Span, ResolvedValue>,
    /// Statically resolved members of imported module namespaces, keyed by the
    /// member-name source span. Object and type members are resolved later.
    pub member_references: HashMap<Span, ResolvedValue>,
    /// Enum match patterns resolved to stable declaration and variant IDs.
    pub enum_match_variants: HashMap<Span, (DeclarationId, usize)>,
    pub method_references: HashMap<Span, MethodDeclarationId>,
    /// Local declarations, keyed by the source span of their declared name.
    pub locals: HashMap<Span, LocalBindingId>,
    /// Precise lexical captures for each function expression, keyed by its
    /// source span. Nested closures include forwarded captures they need.
    pub closure_captures: HashMap<Span, Vec<LocalBindingId>>,
}

/// Resolve local, module, imported, and explicit prelude value names in every
/// function, initializer, and top-level statement in a parsed module graph.
///
/// This phase checks name binding only. Type paths, member validity, expression
/// types, mutability, and control-flow correctness are handled by later passes.
pub fn resolve_value_names(
    graph: &ModuleGraph,
    module_symbols: &[ModuleSymbols],
    prelude: &PreludeSymbols,
) -> Result<Vec<ModuleNameResolution>, Vec<SemanticDiagnostic>> {
    let mut diagnostics = Vec::new();
    if module_symbols.len() != graph.modules().len()
        || graph.modules().iter().any(|module| {
            module_symbols
                .get(module.id.index())
                .is_none_or(|symbols| symbols.module != module.id)
        })
    {
        return Err(vec![SemanticDiagnostic {
            path: graph
                .modules()
                .first()
                .map_or_else(PathBuf::new, |module| module.path.clone()),
            byte_offset: 0,
            code: SemanticDiagnosticCode::InvalidSemanticInput,
            message: "module symbol tables do not match the parsed module graph".to_owned(),
        }]);
    }

    let mut resolutions = Vec::with_capacity(graph.modules().len());
    for module in graph.modules() {
        let mut resolver = ValueNameResolver {
            graph,
            module: &module.syntax,
            path: &module.path,
            module_id: module.id,
            module_symbols: &module_symbols[module.id.index()],
            all_module_symbols: module_symbols,
            prelude,
            diagnostics: &mut diagnostics,
            scopes: Vec::new(),
            references: HashMap::new(),
            member_references: HashMap::new(),
            enum_match_variants: HashMap::new(),
            method_references: HashMap::new(),
            locals: HashMap::new(),
            closure_stack: Vec::new(),
            local_closure_depths: HashMap::new(),
            closure_captures: HashMap::new(),
            next_local_ordinal: 0,
        };
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            match &item.kind {
                ItemKind::Function(function) => resolver.function(function),
                ItemKind::Variable(variable) => resolver.variable_initializer(variable),
                ItemKind::TopLevel(statement) => resolver.statement(statement),
                ItemKind::Import(_)
                | ItemKind::Struct(_)
                | ItemKind::Enum(_)
                | ItemKind::Interface(_)
                | ItemKind::TypeAlias(_) => {}
                ItemKind::Impl(implementation) => {
                    for method in &implementation.methods {
                        resolver.method_function(method);
                    }
                    let _ = item_index;
                }
            }
        }
        resolutions.push(ModuleNameResolution {
            module: module.id,
            references: resolver.references,
            member_references: resolver.member_references,
            enum_match_variants: resolver.enum_match_variants,
            method_references: resolver.method_references,
            locals: resolver.locals,
            closure_captures: resolver.closure_captures,
        });
    }

    if diagnostics.is_empty() {
        Ok(resolutions)
    } else {
        diagnostics.sort_by(|left, right| {
            left.path
                .cmp(&right.path)
                .then_with(|| left.byte_offset.cmp(&right.byte_offset))
                .then_with(|| left.code.cmp(&right.code))
                .then_with(|| left.message.cmp(&right.message))
        });
        Err(diagnostics)
    }
}

struct LocalScope {
    bindings: HashMap<String, (LocalBindingId, usize)>,
}

struct ValueNameResolver<'a> {
    graph: &'a ModuleGraph,
    module: &'a SyntaxModule,
    path: &'a Path,
    module_id: ModuleId,
    module_symbols: &'a ModuleSymbols,
    all_module_symbols: &'a [ModuleSymbols],
    prelude: &'a PreludeSymbols,
    diagnostics: &'a mut Vec<SemanticDiagnostic>,
    scopes: Vec<LocalScope>,
    references: HashMap<Span, ResolvedValue>,
    member_references: HashMap<Span, ResolvedValue>,
    enum_match_variants: HashMap<Span, (DeclarationId, usize)>,
    method_references: HashMap<Span, MethodDeclarationId>,
    locals: HashMap<Span, LocalBindingId>,
    closure_stack: Vec<Span>,
    local_closure_depths: HashMap<LocalBindingId, usize>,
    closure_captures: HashMap<Span, Vec<LocalBindingId>>,
    next_local_ordinal: usize,
}

impl ValueNameResolver<'_> {
    fn resolve_enum_match_variant(
        &mut self,
        enum_path: &TypePath,
        variant: Name,
    ) -> Option<(DeclarationId, usize)> {
        let declaration = match enum_path {
            TypePath::Single(name) => {
                match self.module_symbols.binding(self.module.name_text(*name)) {
                    Some(ModuleBinding::Declaration(declaration)) => Some(declaration),
                    _ => {
                        self.diagnostics.push(SemanticDiagnostic {
                            path: self.path.to_path_buf(),
                            byte_offset: name.span.start,
                            code: SemanticDiagnosticCode::UnresolvedTypeName,
                            message: format!(
                                "unresolved enum type '{}' in match pattern",
                                self.module.name_text(*name)
                            ),
                        });
                        None
                    }
                }
            }
            TypePath::Qualified(path) if path.len() == 2 => {
                let namespace = self.module.name_text(path[0]);
                let declaration = match self.module_symbols.binding(namespace) {
                    Some(ModuleBinding::Namespace(target)) => self
                        .all_module_symbols
                        .get(target.index())
                        .and_then(|symbols| {
                            symbols.exported_declaration(self.module.name_text(path[1]))
                        }),
                    _ => None,
                };
                if declaration.is_none() {
                    self.diagnostics.push(SemanticDiagnostic {
                        path: self.path.to_path_buf(),
                        byte_offset: path[1].span.start,
                        code: SemanticDiagnosticCode::InvalidQualifiedTypePath,
                        message: format!(
                            "unresolved enum type '{}.{}' in match pattern",
                            namespace,
                            self.module.name_text(path[1])
                        ),
                    });
                }
                declaration
            }
            TypePath::Qualified(path) => {
                self.diagnostics.push(SemanticDiagnostic {
                    path: self.path.to_path_buf(),
                    byte_offset: path
                        .first()
                        .map_or(variant.span.start, |name| name.span.start),
                    code: SemanticDiagnosticCode::InvalidQualifiedTypePath,
                    message: "enum match type paths must be a name or imported namespace member"
                        .to_owned(),
                });
                None
            }
        }?;
        let item = self
            .graph
            .module(declaration.module)
            .and_then(|module| module.syntax.items.get(declaration.item_index))?;
        let ItemKind::Enum(definition) = &item.kind else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset: match enum_path {
                    TypePath::Single(name) => name.span.start,
                    TypePath::Qualified(path) => path
                        .last()
                        .map_or(variant.span.start, |name| name.span.start),
                },
                code: SemanticDiagnosticCode::InvalidMatchPattern,
                message: "match variant path does not name an enum declaration".to_owned(),
            });
            return None;
        };
        let variant_name = self.module.name_text(variant);
        let declaration_module = self.graph.module(declaration.module)?;
        let variant_index = definition.variants.iter().position(|candidate| {
            declaration_module.syntax.name_text(candidate.name) == variant_name
        });
        let Some(variant_index) = variant_index.filter(|index| *index < definition.variants.len())
        else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset: variant.span.start,
                code: SemanticDiagnosticCode::UnresolvedValueName,
                message: format!("enum has no variant '{variant_name}'"),
            });
            return None;
        };
        Some((declaration, variant_index))
    }

    fn function(&mut self, function: &Function) {
        self.function_body(function, false);
    }

    fn method_function(&mut self, function: &Function) {
        self.function_body(function, true);
    }

    fn function_body(&mut self, function: &Function, has_implicit_self: bool) {
        for parameter in &function.parameters {
            if let Some(default) = &parameter.default {
                self.expression(default);
            }
        }
        self.push_scope();
        if has_implicit_self
            && !function
                .parameters
                .iter()
                .any(|parameter| self.module.name_text(parameter.name) == "self")
        {
            self.declare_synthetic("self", function.name.span);
        }
        for parameter in &function.parameters {
            self.declare(parameter.name);
        }
        self.block(&function.body, false);
        self.pop_scope();
    }

    fn begin_closure(&mut self, span: Span) {
        self.closure_stack.push(span);
        self.closure_captures.entry(span).or_default();
    }

    fn finish_closure(&mut self, span: Span) {
        debug_assert_eq!(self.closure_stack.pop(), Some(span));
        if let Some(captures) = self.closure_captures.get_mut(&span) {
            captures.sort_unstable();
            captures.dedup();
        }
    }

    fn function_expression(&mut self, function: &FunctionExpr, span: Span) {
        self.begin_closure(span);
        for parameter in &function.parameters {
            if let Some(default) = &parameter.default {
                self.expression(default);
            }
        }
        self.push_scope();
        for parameter in &function.parameters {
            self.declare(parameter.name);
        }
        self.block(&function.body, false);
        self.pop_scope();
        self.finish_closure(span);
    }

    fn lambda_expression(
        &mut self,
        span: Span,
        parameters: &[crate::syntax::Parameter],
        body: &LambdaBody,
    ) {
        self.begin_closure(span);
        for parameter in parameters {
            if let Some(default) = &parameter.default {
                self.expression(default);
            }
        }
        self.push_scope();
        for parameter in parameters {
            self.declare(parameter.name);
        }
        match body {
            LambdaBody::Block(block) => self.block(block, false),
            LambdaBody::Expression(expression) => self.expression(expression),
        }
        self.pop_scope();
        self.finish_closure(span);
    }

    fn record_capture(&mut self, binding: LocalBindingId, reference: Span) {
        let Some(owner_depth) = self.local_closure_depths.get(&binding).copied() else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset: reference.start,
                code: SemanticDiagnosticCode::InvalidSemanticInput,
                message: "resolved local has no lexical owner".to_owned(),
            });
            return;
        };
        if owner_depth >= self.closure_stack.len() {
            return;
        }
        for closure in self.closure_stack.iter().skip(owner_depth) {
            self.closure_captures
                .entry(*closure)
                .or_default()
                .push(binding);
        }
    }

    fn variable_initializer(&mut self, variable: &Variable) {
        if let Some(initializer) = &variable.initializer {
            self.expression(initializer);
        }
    }

    fn push_scope(&mut self) {
        self.scopes.push(LocalScope {
            bindings: HashMap::new(),
        });
    }

    fn pop_scope(&mut self) {
        self.scopes.pop();
    }

    fn declare(&mut self, name: Name) {
        self.declare_local(self.module.name_text(name).to_owned(), name.span);
    }

    fn declare_synthetic(&mut self, spelling: &str, span: Span) {
        self.declare_local(spelling.to_owned(), span);
    }

    fn declare_local(&mut self, spelling: String, span: Span) {
        let byte_offset = span.start;
        let Some(scope) = self.scopes.last_mut() else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset,
                code: SemanticDiagnosticCode::InvalidSemanticInput,
                message: "local declaration was visited without an active lexical scope".to_owned(),
            });
            return;
        };
        if let Some((_, previous_offset)) = scope.bindings.get(&spelling) {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset,
                code: SemanticDiagnosticCode::DuplicateLocalName,
                message: format!(
                    "duplicate local binding '{spelling}' (first declared at byte {previous_offset})"
                ),
            });
            return;
        }
        let binding = LocalBindingId {
            module: self.module_id,
            ordinal: self.next_local_ordinal,
        };
        let Some(next_ordinal) = self.next_local_ordinal.checked_add(1) else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset,
                code: SemanticDiagnosticCode::ResourceLimit,
                message: "module exceeds the supported local binding count".to_owned(),
            });
            return;
        };
        self.next_local_ordinal = next_ordinal;
        scope.bindings.insert(spelling, (binding, byte_offset));
        self.locals.insert(span, binding);
        self.local_closure_depths
            .insert(binding, self.closure_stack.len());
    }

    fn select_overload(
        &mut self,
        name: Name,
        arity: Option<usize>,
        family: &Overloads,
    ) -> Option<DeclarationId> {
        if let Some(declaration) = arity.and_then(|arity| family.get(&arity)) {
            return Some(*declaration);
        }
        let spelling = self.module.name_text(name);
        let message = match arity {
            Some(arity) => format!("no overload of '{spelling}' accepts {arity} argument(s)"),
            None => format!("overloaded function '{spelling}' requires a direct call"),
        };
        self.diagnostics.push(SemanticDiagnostic {
            path: self.path.to_path_buf(),
            byte_offset: name.span.start,
            code: SemanticDiagnosticCode::UnresolvedValueName,
            message,
        });
        None
    }

    fn resolve_name(&mut self, name: Name, arity: Option<usize>) {
        let spelling = self.module.name_text(name);
        let local = self.scopes.iter().rev().find_map(|scope| {
            scope.bindings.get(spelling).map(|(id, _)| ResolvedValue::Local(*id))
        });
        let resolved = if let Some(local) = local {
            Some(local)
        } else if let Some(family) = self.module_symbols.overloads.get(spelling) {
            let Some(declaration) = self.select_overload(name, arity, family) else { return };
            Some(ResolvedValue::Module(ModuleBinding::Declaration(declaration)))
        } else {
            self.module_symbols.binding(spelling).map(ResolvedValue::Module)
                .or_else(|| self.prelude.binding(spelling).map(ResolvedValue::Prelude))
        };
        if let Some(resolved) = resolved {
            if let ResolvedValue::Local(binding) = resolved {
                self.record_capture(binding, name.span);
            }
            self.references.insert(name.span, resolved);
        } else {
            self.diagnostics.push(SemanticDiagnostic {
                path: self.path.to_path_buf(),
                byte_offset: name.span.start,
                code: SemanticDiagnosticCode::UnresolvedValueName,
                message: format!("unresolved value name '{spelling}'"),
            });
        }
    }

    fn block(&mut self, block: &Block, create_scope: bool) {
        if create_scope {
            self.push_scope();
        }
        for statement in &block.statements {
            self.statement(statement);
        }
        if create_scope {
            self.pop_scope();
        }
    }

    fn statement(&mut self, statement: &Stmt) {
        match &statement.kind {
            StmtKind::Block(block) => self.block(block, true),
            StmtKind::Variable(variable) => {
                self.variable_initializer(variable);
                if self.module.name_text(variable.name) != "_" {
                    self.declare(variable.name);
                }
            }
            StmtKind::Expression(expression) | StmtKind::Throw(expression) => {
                self.expression(expression)
            }
            StmtKind::If {
                binding,
                condition,
                then_branch,
                else_branch,
            } => {
                self.expression(condition);
                if let Some(name) = binding {
                    self.push_scope();
                    self.declare(*name);
                    self.block(then_branch, true);
                    self.pop_scope();
                } else {
                    self.block(then_branch, true);
                }
                if let Some(else_branch) = else_branch {
                    self.statement(else_branch);
                }
            }
            StmtKind::While { condition, body } => {
                self.expression(condition);
                self.block(body, true);
            }
            StmtKind::For {
                initializer,
                condition,
                update,
                body,
            } => {
                self.push_scope();
                if let Some(initializer) = initializer {
                    self.statement(initializer);
                }
                if let Some(condition) = condition {
                    self.expression(condition);
                }
                if let Some(update) = update {
                    self.expression(update);
                }
                self.block(body, true);
                self.pop_scope();
            }
            StmtKind::ForEach {
                binding,
                iterable,
                body,
            } => {
                self.expression(iterable);
                self.push_scope();
                self.declare(*binding);
                self.block(body, true);
                self.pop_scope();
            }
            StmtKind::Match { value, arms } => {
                self.match_arms(value, arms, |resolver, body| resolver.block(body, false));
            }
            StmtKind::Return(value) => {
                if let Some(value) = value {
                    self.expression(value);
                }
            }
            StmtKind::Break | StmtKind::Continue => {}
            StmtKind::Try { body, catches } => {
                self.block(body, true);
                for clause in catches {
                    self.push_scope();
                    if let Some(name) = clause.name {
                        self.declare(name);
                    }
                    self.block(&clause.body, true);
                    self.pop_scope();
                }
            }
            StmtKind::Defer(block) => self.block(block, true),
        }
    }

    fn match_arms<T>(
        &mut self,
        value: &Expr,
        arms: &[crate::syntax::MatchArm<T>],
        visit: impl Fn(&mut Self, &T),
    ) {
        self.expression(value);
        for arm in arms {
            self.push_scope();
            if let MatchPattern::EnumVariant {
                enum_path,
                variant,
                payload,
            } = &arm.pattern
            {
                if let Some(resolved) = self.resolve_enum_match_variant(enum_path, *variant)
                {
                    self.enum_match_variants.insert(variant.span, resolved);
                }
                for binding in payload.iter().flatten() {
                    self.declare(*binding);
                }
            }
            visit(self, &arm.body);
            self.pop_scope();
        }
    }

    fn expression(&mut self, expression: &Expr) {
        self.expression_with_arity(expression, None);
    }

    fn expression_with_arity(&mut self, expression: &Expr, arity: Option<usize>) {
        match &expression.kind {
            ExprKind::Name(name) => self.resolve_name(*name, arity),
            ExprKind::Group(inner) => self.expression_with_arity(inner, arity),
            ExprKind::Unary { operand, .. } => self.expression(operand),
            ExprKind::Number { .. } | ExprKind::String(_) | ExprKind::Bool(_) | ExprKind::Null | ExprKind::Undefined => {}
            ExprKind::Template(parts) => {
                for part in parts {
                    if let TemplatePart::Expression(expression) = part {
                        self.expression(expression);
                    }
                }
            }
            ExprKind::Array(elements) => {
                for element in elements {
                    self.expression(element);
                }
            }
            ExprKind::Object(properties) => {
                for (_, value) in properties {
                    self.expression(value);
                }
            }
            ExprKind::Function(function) => self.function_expression(function, expression.span),
            ExprKind::Lambda {
                parameters, body, ..
            } => self.lambda_expression(expression.span, parameters, body),
            ExprKind::Binary { left, right, .. } => {
                self.expression(left);
                self.expression(right);
            }
            ExprKind::Assign { target, value, .. } => {
                self.expression(target);
                self.expression(value);
            }
            ExprKind::Call { callee, arguments } => {
                self.expression_with_arity(callee, Some(arguments.len()));
                for argument in arguments {
                    self.expression(argument);
                }
            }
            ExprKind::Member {
                receiver,
                name,
                optional,
                scoped,
            } => {
                self.expression(receiver);
                if *optional {
                    return;
                }
                let receiver_value = match receiver.kind {
                    ExprKind::Name(receiver_name) => self.references.get(&receiver_name.span),
                    ExprKind::Member {
                        name: receiver_name,
                        ..
                    } => self.member_references.get(&receiver_name.span),
                    _ => None,
                }
                .copied();
                if !*scoped
                    && !matches!(receiver_value, Some(ResolvedValue::Module(ModuleBinding::Namespace(_))))
                {
                    let method_name = self.module.name_text(*name).to_owned();
                    let candidates =
                        self.module
                            .items
                            .iter()
                            .enumerate()
                            .flat_map(|(impl_item_index, item)| {
                                let ItemKind::Impl(implementation) = &item.kind else {
                                    return Vec::new();
                                };
                                implementation
                                    .methods
                                    .iter()
                                    .enumerate()
                                    .filter_map(|(method_index, method)| {
                                        (self.module.name_text(method.name) == method_name)
                                            .then_some(MethodDeclarationId {
                                                module: self.module_id,
                                                impl_item_index,
                                                method_index,
                                            })
                                    })
                                    .collect::<Vec<_>>()
                            })
                            .collect::<Vec<_>>();
                    if candidates.len() == 1 {
                        self.method_references.insert(name.span, candidates[0]);
                        return;
                    }
                }
                match receiver_value {
                    Some(ResolvedValue::Module(ModuleBinding::Namespace(target))) => {
                        let Some(target_symbols) = self.all_module_symbols.get(target.index())
                        else {
                            self.diagnostics.push(SemanticDiagnostic {
                                path: self.path.to_path_buf(),
                                byte_offset: name.span.start,
                                code: SemanticDiagnosticCode::InvalidSemanticInput,
                                message: "module namespace identity is outside the symbol graph"
                                    .to_owned(),
                            });
                            return;
                        };
                        let spelling = self.module.name_text(*name);
                        let declaration = if let Some(family) = target_symbols.exported_overloads.get(spelling) {
                            let Some(declaration) = self.select_overload(*name, arity, family) else { return };
                            Some(declaration)
                        } else {
                            target_symbols.exported_declaration(spelling)
                        };
                        match declaration {
                            Some(declaration) => {
                                self.member_references.insert(
                                    name.span,
                                    ResolvedValue::Module(ModuleBinding::Declaration(declaration)),
                                );
                            }
                            None => self.diagnostics.push(SemanticDiagnostic {
                                path: self.path.to_path_buf(),
                                byte_offset: name.span.start,
                                code: SemanticDiagnosticCode::UnresolvedNamedImport,
                                message: format!(
                                    "imported module does not export '{}'",
                                    self.module.name_text(*name)
                                ),
                            }),
                        }
                    }
                    Some(ResolvedValue::Module(ModuleBinding::Declaration(declaration)))
                        if *scoped =>
                    {
                        let target_item = self
                            .graph
                            .module(declaration.module)
                            .and_then(|module| module.syntax.items.get(declaration.item_index));
                        let variant_index = target_item.and_then(|item| match &item.kind {
                            ItemKind::Enum(definition) => {
                                self.graph.module(declaration.module).and_then(|module| {
                                    definition.variants.iter().position(|variant| {
                                        module.syntax.name_text(variant.name)
                                            == self.module.name_text(*name)
                                    })
                                })
                            }
                            _ => None,
                        });
                        if let Some(variant_index) = variant_index {
                            self.member_references.insert(
                                name.span,
                                ResolvedValue::Module(ModuleBinding::EnumVariant {
                                    declaration,
                                    variant_index,
                                }),
                            );
                        } else if target_item
                            .is_some_and(|item| matches!(item.kind, ItemKind::Enum(_)))
                        {
                            self.diagnostics.push(SemanticDiagnostic {
                                path: self.path.to_path_buf(),
                                byte_offset: name.span.start,
                                code: SemanticDiagnosticCode::UnresolvedValueName,
                                message: format!(
                                    "enum has no variant '{}'",
                                    self.module.name_text(*name)
                                ),
                            });
                        }
                    }
                    _ => {}
                }
            }
            ExprKind::Index { receiver, index } => {
                self.expression(receiver);
                self.expression(index);
            }
            ExprKind::StructInit { fields, .. } => {
                for (_, value) in fields {
                    self.expression(value);
                }
            }
            ExprKind::Cast { value, .. } | ExprKind::Await(value) => self.expression(value),
            ExprKind::Match { value, arms } => {
                self.match_arms(value, arms, Self::expression);
            }
            ExprKind::Conditional {
                condition,
                then_value,
                else_value,
            } => {
                self.expression(condition);
                self.expression(then_value);
                self.expression(else_value);
            }
        }
    }
}

fn declaration_name(kind: &ItemKind) -> Option<(crate::syntax::Name, Span)> {
    match kind {
        ItemKind::Function(function) => Some((function.name, function.name.span)),
        ItemKind::Variable(variable) => Some((variable.name, variable.name.span)),
        ItemKind::Struct(declaration) => Some((declaration.name, declaration.name.span)),
        ItemKind::Enum(declaration) => Some((declaration.name, declaration.name.span)),
        ItemKind::Interface(declaration) => Some((declaration.name, declaration.name.span)),
        ItemKind::TypeAlias(declaration) => Some((declaration.name, declaration.name.span)),
        ItemKind::Import(_) | ItemKind::Impl(_) | ItemKind::TopLevel(_) => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::module_graph::{CanonicalSourcePath, ModuleResolver, ResolvedModule};
    use crate::source_parser::VjSourceParser;
    use std::fs;
    use std::path::{Path, PathBuf};
    use std::sync::atomic::{AtomicU64, Ordering};

    static NEXT_TEMP_ID: AtomicU64 = AtomicU64::new(0);

    struct TempTree(PathBuf);

    impl TempTree {
        fn new() -> Self {
            let id = NEXT_TEMP_ID.fetch_add(1, Ordering::Relaxed);
            let path = std::env::temp_dir()
                .join(format!("vj-engine-semantic-{}-{id}", std::process::id()));
            fs::create_dir_all(&path).unwrap();
            Self(path)
        }

        fn write(&self, relative: &str, source: &str) -> PathBuf {
            let path = self.0.join(relative);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, source).unwrap();
            path
        }

        fn graph(&self, entry: &Path) -> ModuleGraph {
            ModuleGraph::load(entry, &VjSourceParser, &RelativeResolver).unwrap()
        }
    }

    impl Drop for TempTree {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    struct RelativeResolver;

    impl ModuleResolver for RelativeResolver {
        fn resolve(&self, importer: &Path, specifier: &str) -> Result<ResolvedModule, String> {
            let mut path = importer
                .parent()
                .ok_or_else(|| "importer has no parent".to_owned())?
                .join(specifier);
            if path.extension().is_none() {
                path.set_extension("vj");
            }
            CanonicalSourcePath::resolve(&path)
                .map_err(|error| format!("could not resolve {}: {error}", path.display()))
                .map(ResolvedModule::Source)
        }
    }

    fn resolve_names(
        graph: &ModuleGraph,
    ) -> Result<Vec<ModuleNameResolution>, Vec<SemanticDiagnostic>> {
        let symbols = resolve_module_symbols(graph).unwrap();
        resolve_value_names(graph, &symbols, &PreludeSymbols::default())
    }

    #[test]
    fn checks_unresolved_names_in_uncalled_function_bodies() {
        crate::isolate_test!(
            checks_unresolved_names_in_uncalled_function_bodies,
            __isolated_body_checks_unresolved_names_in_uncalled_function_bodies
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checks_unresolved_names_in_uncalled_function_bodies() {
        let tree = TempTree::new();
        let source =
            "func entry() {}\nfunc neverCalled() { let message = `result ${missingCall()}`; }\n";
        let entry = tree.write("main.vj", source);
        let graph = tree.graph(&entry);

        let diagnostics = resolve_names(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(
            diagnostics[0].code,
            SemanticDiagnosticCode::UnresolvedValueName
        );
        assert_eq!(diagnostics[0].path, graph.modules()[0].path);
        assert_eq!(
            diagnostics[0].byte_offset,
            source.find("missingCall").unwrap()
        );
    }

    #[test]
    fn resolves_local_initializers_and_closure_captures_lexically() {
        crate::isolate_test!(
            resolves_local_initializers_and_closure_captures_lexically,
            __isolated_body_resolves_local_initializers_and_closure_captures_lexically
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_local_initializers_and_closure_captures_lexically() {
        let tree = TempTree::new();
        let source = "func outer(root: int) {\n    let first = root;\n    {\n        let root = first;\n        let captured = () => root;\n        captured();\n    }\n}\n";
        let entry = tree.write("main.vj", source);
        let graph = tree.graph(&entry);
        let symbols = resolve_module_symbols(&graph).unwrap();
        let resolutions =
            resolve_value_names(&graph, &symbols, &PreludeSymbols::default()).unwrap();
        let resolved = &resolutions[graph.entry().index()];

        let roots = source
            .match_indices("root")
            .map(|(start, _)| start)
            .collect::<Vec<_>>();
        let parameter = resolved.locals[&Span {
            start: roots[0],
            end: roots[0] + "root".len(),
        }];
        let local_shadow = resolved.locals[&Span {
            start: roots[2],
            end: roots[2] + "root".len(),
        }];

        assert_ne!(parameter, local_shadow);
        assert_eq!(
            resolved.references[&Span {
                start: roots[1],
                end: roots[1] + "root".len(),
            }],
            ResolvedValue::Local(parameter)
        );
        assert_eq!(
            resolved.references[&Span {
                start: roots[3],
                end: roots[3] + "root".len(),
            }],
            ResolvedValue::Local(local_shadow)
        );
        let closure_start = source.find("() => root").unwrap();
        assert_eq!(
            resolved.closure_captures[&Span {
                start: closure_start,
                end: source[closure_start..].find(';').unwrap() + closure_start,
            }],
            [local_shadow]
        );
    }

    #[test]
    fn computes_precise_nested_capture_sets_and_forwards_outer_bindings() {
        crate::isolate_test!(
            computes_precise_nested_capture_sets_and_forwards_outer_bindings,
            __isolated_body_computes_precise_nested_capture_sets_and_forwards_outer_bindings
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_computes_precise_nested_capture_sets_and_forwards_outer_bindings() {
        let tree = TempTree::new();
        let source = "func make(root: int) { let unused: int = 99; let outer = () => { let innerOnly: int = 7; return () => root + innerOnly; }; }\n";
        let entry = tree.write("main.vj", source);
        let graph = tree.graph(&entry);
        let symbols = resolve_module_symbols(&graph).unwrap();
        let resolutions =
            resolve_value_names(&graph, &symbols, &PreludeSymbols::default()).unwrap();
        let resolved = &resolutions[graph.entry().index()];
        let root_start = source.find("root: int").unwrap();
        let root = resolved.locals[&Span {
            start: root_start,
            end: root_start + "root".len(),
        }];
        let inner_start = source.find("innerOnly: int").unwrap();
        let inner_only = resolved.locals[&Span {
            start: inner_start,
            end: inner_start + "innerOnly".len(),
        }];
        let outer_start = source.find("() => {").unwrap();
        let outer_span = Span {
            start: outer_start,
            end: outer_start
                + "() => { let innerOnly: int = 7; return () => root + innerOnly; }".len(),
        };
        let inner_start = source.find("() => root").unwrap();
        let inner_span = Span {
            start: inner_start,
            end: inner_start + "() => root + innerOnly".len(),
        };

        assert_eq!(resolved.closure_captures[&outer_span], [root]);
        assert_eq!(resolved.closure_captures[&inner_span], [root, inner_only]);
    }

    #[test]
    fn escaped_template_interpolation_is_text_not_a_name_reference() {
        crate::isolate_test!(
            escaped_template_interpolation_is_text_not_a_name_reference,
            __isolated_body_escaped_template_interpolation_is_text_not_a_name_reference
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_escaped_template_interpolation_is_text_not_a_name_reference() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            r#"func render() { let message = `literal \${notAValue}`; }"#,
        );
        let graph = tree.graph(&entry);

        assert!(resolve_names(&graph).is_ok());
    }

    #[test]
    fn rejects_same_scope_redeclarations_but_allows_nested_shadowing() {
        crate::isolate_test!(
            rejects_same_scope_redeclarations_but_allows_nested_shadowing,
            __isolated_body_rejects_same_scope_redeclarations_but_allows_nested_shadowing
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_same_scope_redeclarations_but_allows_nested_shadowing() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func check(value: int) {\n    let item = value;\n    { let item = 2; }\n    let item = 3;\n}\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve_names(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 1);
        assert_eq!(
            diagnostics[0].code,
            SemanticDiagnosticCode::DuplicateLocalName
        );
        assert_eq!(
            diagnostics[0].byte_offset,
            "func check(value: int) {\n    let item = value;\n    { let item = 2; }\n    let "
                .len()
        );
    }

    #[test]
    fn scopes_loop_and_catch_bindings_to_their_constructs() {
        crate::isolate_test!(
            scopes_loop_and_catch_bindings_to_their_constructs,
            __isolated_body_scopes_loop_and_catch_bindings_to_their_constructs
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_scopes_loop_and_catch_bindings_to_their_constructs() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func consume(value: int) {}\nfunc check(items: [int]) {\n    for item in items { consume(item); }\n    consume(item);\n    try {} catch (failure) { let saved = failure; }\n    let escaped = failure;\n}\n",
        );
        let graph = tree.graph(&entry);

        let diagnostics = resolve_names(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 2);
        assert!(
            diagnostics.iter().all(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::UnresolvedValueName
            })
        );
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| diagnostic.message.contains("item"))
        );
        assert!(
            diagnostics
                .iter()
                .any(|diagnostic| diagnostic.message.contains("failure"))
        );
    }

    #[test]
    fn module_functions_are_visible_independent_of_source_order_and_prelude_is_explicit() {
        crate::isolate_test!(module_functions_are_visible_independent_of_source_order_and_prelude_is_explicit, __isolated_body_module_functions_are_visible_independent_of_source_order_and_prelude_is_explicit);
    }

    #[allow(dead_code)]
    fn __isolated_body_module_functions_are_visible_independent_of_source_order_and_prelude_is_explicit()
     {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "func first() { later(); trace(); }\nfunc later() {}\n",
        );
        let graph = tree.graph(&entry);
        let symbols = resolve_module_symbols(&graph).unwrap();
        let prelude = PreludeSymbols::from_names(["trace", "trace"]);
        let resolutions = resolve_value_names(&graph, &symbols, &prelude).unwrap();
        let source = &graph.modules()[0].syntax.source;
        let later = source.find("later()").unwrap();
        let trace = source.find("trace()").unwrap();

        assert_eq!(
            resolutions[0].references[&Span {
                start: later,
                end: later + "later".len(),
            }],
            ResolvedValue::Module(ModuleBinding::Declaration(
                symbols[0].declaration("later").unwrap()
            ))
        );
        assert!(matches!(
            resolutions[0].references[&Span {
                start: trace,
                end: trace + "trace".len(),
            }],
            ResolvedValue::Prelude(_)
        ));
    }

    #[test]
    fn resolves_named_imports_to_exported_declaration_ids() {
        crate::isolate_test!(
            resolves_named_imports_to_exported_declaration_ids,
            __isolated_body_resolves_named_imports_to_exported_declaration_ids
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_resolves_named_imports_to_exported_declaration_ids() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { publicValue as localValue } from \"./library\";\nfunc caller() { localValue(); }\n",
        );
        tree.write(
            "library.vj",
            "export func publicValue() -> int { return 1 }\n",
        );

        let graph = tree.graph(&entry);
        let symbols = resolve_module_symbols(&graph).unwrap();
        let local = symbols[graph.entry().index()]
            .binding("localValue")
            .unwrap();
        let exported = symbols[1].exported_declaration("publicValue").unwrap();

        assert_eq!(local, ModuleBinding::Declaration(exported));

        let resolutions =
            resolve_value_names(&graph, &symbols, &PreludeSymbols::default()).unwrap();
        let call_name = graph.modules()[0]
            .syntax
            .source
            .find("localValue()")
            .unwrap();
        assert_eq!(
            resolutions[0].references[&Span {
                start: call_name,
                end: call_name + "localValue".len(),
            }],
            ResolvedValue::Module(ModuleBinding::Declaration(exported))
        );
    }

    #[test]
    fn rejects_private_and_missing_named_imports() {
        crate::isolate_test!(
            rejects_private_and_missing_named_imports,
            __isolated_body_rejects_private_and_missing_named_imports
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_private_and_missing_named_imports() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { privateValue, absent } from \"./library\";\n",
        );
        tree.write("library.vj", "func privateValue() -> int { return 1 }\n");

        let graph = tree.graph(&entry);
        let diagnostics = resolve_module_symbols(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 2);
        assert!(diagnostics.iter().all(|diagnostic| {
            diagnostic.code == SemanticDiagnosticCode::UnresolvedNamedImport
        }));
    }

    #[test]
    fn default_and_namespace_imports_resolve_to_module_namespace() {
        crate::isolate_test!(
            default_and_namespace_imports_resolve_to_module_namespace,
            __isolated_body_default_and_namespace_imports_resolve_to_module_namespace
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_default_and_namespace_imports_resolve_to_module_namespace() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import library from \"./library\";\nimport * as other from \"./library\";\n",
        );
        tree.write("library.vj", "export func value() -> int { return 1 }\n");

        let graph = tree.graph(&entry);
        let symbols = resolve_module_symbols(&graph).unwrap();
        let entry_symbols = &symbols[graph.entry().index()];

        assert_eq!(
            entry_symbols.binding("library"),
            Some(ModuleBinding::Namespace(graph.modules()[1].id))
        );
        assert_eq!(
            entry_symbols.binding("other"),
            Some(ModuleBinding::Namespace(graph.modules()[1].id))
        );
    }

    #[test]
    fn reports_duplicate_module_declarations_and_import_bindings() {
        crate::isolate_test!(
            reports_duplicate_module_declarations_and_import_bindings,
            __isolated_body_reports_duplicate_module_declarations_and_import_bindings
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reports_duplicate_module_declarations_and_import_bindings() {
        let tree = TempTree::new();
        let entry = tree.write(
            "main.vj",
            "import { value as shared } from \"./library\";\nfunc shared() {}\nfunc repeated() {}\nfunc repeated() {}\n",
        );
        tree.write("library.vj", "export func value() {}\n");

        let graph = tree.graph(&entry);
        let diagnostics = resolve_module_symbols(&graph).unwrap_err();

        assert_eq!(diagnostics.len(), 2);
        assert!(
            diagnostics.iter().all(|diagnostic| {
                diagnostic.code == SemanticDiagnosticCode::DuplicateModuleName
            })
        );
        assert_eq!(diagnostics[0].byte_offset, "import { value as ".len());
        assert!(diagnostics.windows(2).all(|pair| {
            pair[0].path < pair[1].path
                || (pair[0].path == pair[1].path && pair[0].byte_offset <= pair[1].byte_offset)
        }));
    }
}
