//! Atomic graph-wide module binding and type-declaration analysis.

use crate::module_graph::{HostFunctionId, ModuleGraph};
use crate::module_initialization::{ModuleInitializationPlan, plan_module_initialization};
use crate::semantic::{
    DeclarationId, ModuleNameResolution, ModuleSymbols, PreludeBindingId, PreludeSymbols,
    SemanticDiagnostic, SemanticDiagnosticCode, resolve_module_symbols, resolve_value_names,
};
use crate::signatures::{
    FunctionSignatures, lower_host_functions, lower_prelude_functions, resolve_function_signatures,
};
use crate::syntax::Span;
use crate::type_definitions::TypeDefinitionTable;
use crate::type_layout::validate_finite_layouts;
use crate::type_resolver::{ModuleTypeResolution, resolve_type_names};
use crate::types::{TypeId, TypeStore, TypeStoreError};
use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::Arc;

/// Successful declaration, binding, type-declaration, and signature analysis.
///
/// This is deliberately not a checked program: it does not establish value
/// expression types, complete control-flow validity, or execution safety. The
/// separate body-analysis pass currently checks only its documented rule set.
pub struct ModuleAnalysis<'a> {
    pub module_symbols: Vec<ModuleSymbols>,
    /// Dependency-first evaluation order for source module bodies.
    pub initialization: ModuleInitializationPlan,
    pub value_names: Vec<ModuleNameResolution>,
    pub type_names: Vec<ModuleTypeResolution<'a>>,
    /// Lowered IDs for each module's top-level type roots, keyed by source span.
    /// This lets later passes reuse canonical IDs instead of lowering syntax again.
    pub lowered_type_roots: Vec<HashMap<Span, TypeId>>,
    pub function_signatures: FunctionSignatures,
    /// Module value types keyed by declaration identity. Body analysis adds inferred types.
    pub module_values: HashMap<DeclarationId, TypeId>,
    /// Callable prelude values lowered into this analysis session's type arena.
    pub prelude_functions: HashMap<PreludeBindingId, TypeId>,
    /// Source-free host declarations lowered into this analysis session.
    pub host_functions: HashMap<HostFunctionId, TypeId>,
    /// Type identities become immutable checked-program input after declaration
    /// and body analysis. The Arc is unique until body analysis completes.
    pub types: Arc<TypeStore>,
}

/// Run declaration collection, whole-graph value/type-name resolution,
/// alias-cycle rejection, alias lowering, and finite-layout validation as one
/// publication boundary. A partial result is never returned. This is not a
/// fully checked program: expression types and control flow remain unchecked.
pub fn analyze_modules<'graph>(
    graph: &'graph ModuleGraph,
    prelude: &PreludeSymbols,
) -> Result<ModuleAnalysis<'graph>, Vec<SemanticDiagnostic>> {
    let initialization = plan_module_initialization(graph)?;
    let module_symbols = resolve_module_symbols(graph)?;
    let value_names = resolve_value_names(graph, &module_symbols, prelude)?;
    let type_names = resolve_type_names(graph, &module_symbols)?;
    let mut types = TypeStore::new().map_err(|error| {
        vec![resource_diagnostic(
            graph,
            error,
            "could not create type arena",
        )]
    })?;
    let lowered_type_roots = TypeDefinitionTable::new(graph, &type_names)
        .and_then(|definitions| definitions.lower_all_type_roots(&mut types))
        .map_err(|error| {
            vec![SemanticDiagnostic {
                path: graph
                    .modules()
                    .first()
                    .map_or_else(PathBuf::new, |module| module.path.clone()),
                byte_offset: 0,
                code: error.diagnostic_code(),
                message: format!("could not lower reachable type syntax: {error:?}"),
            }]
        })?;
    let lowered_type_roots: Vec<HashMap<Span, TypeId>> = type_names
        .iter()
        .zip(lowered_type_roots)
        .map(|(resolution, lowered)| {
            resolution
                .type_roots
                .iter()
                .zip(lowered)
                .map(|(root, type_id)| (root.span, type_id))
                .collect()
        })
        .collect();
    let function_signatures =
        resolve_function_signatures(graph, &module_symbols, &lowered_type_roots, &mut types)?;
    let mut module_values = HashMap::new();
    for module in graph.modules() {
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let crate::syntax::ItemKind::Variable(variable) = &item.kind else {
                continue;
            };
            let Some(annotation) = &variable.ty else {
                continue;
            };
            let Some(ty) = lowered_type_roots[module.id.index()]
                .get(&annotation.span)
                .copied()
            else {
                return Err(vec![SemanticDiagnostic {
                    path: module.path.clone(),
                    byte_offset: annotation.span.start,
                    code: SemanticDiagnosticCode::InvalidSemanticInput,
                    message: "module value annotation is missing its lowered type".to_owned(),
                }]);
            };
            module_values.insert(
                DeclarationId {
                    module: module.id,
                    item_index,
                },
                ty,
            );
        }
    }
    let prelude_functions = lower_prelude_functions(prelude, &mut types).map_err(|error| {
        vec![resource_diagnostic(
            graph,
            error,
            "could not lower prelude function signatures",
        )]
    })?;
    let host_functions = lower_host_functions(graph, &module_symbols, &type_names, &mut types)
        .map_err(|message| {
            vec![SemanticDiagnostic {
                path: graph
                    .modules()
                    .first()
                    .map_or_else(PathBuf::new, |module| module.path.clone()),
                byte_offset: 0,
                code: SemanticDiagnosticCode::InvalidSemanticInput,
                message: format!("could not lower host function signatures: {message}"),
            }]
        })?;
    validate_finite_layouts(graph, &type_names, &mut types)?;
    Ok(ModuleAnalysis {
        module_symbols,
        initialization,
        value_names,
        type_names,
        lowered_type_roots,
        function_signatures,
        module_values,
        prelude_functions,
        host_functions,
        types: Arc::new(types),
    })
}

fn resource_diagnostic(
    graph: &ModuleGraph,
    error: TypeStoreError,
    message: &str,
) -> SemanticDiagnostic {
    SemanticDiagnostic {
        path: graph
            .modules()
            .first()
            .map_or_else(PathBuf::new, |module| module.path.clone()),
        byte_offset: 0,
        code: match error {
            TypeStoreError::ArenaIdExhausted | TypeStoreError::TypeIndexExhausted => {
                SemanticDiagnosticCode::ResourceLimit
            }
            TypeStoreError::ForeignTypeId
            | TypeStoreError::ExternalNominalRequiresGraphResolution
            | TypeStoreError::ConflictingExternalNominalBinding
            | TypeStoreError::SourceNominalLayoutRequiresDeclaration
            | TypeStoreError::ConflictingSourceNominalLayout => {
                SemanticDiagnosticCode::InvalidSemanticInput
            }
        },
        message: format!("{message}: {error:?}"),
    }
}
