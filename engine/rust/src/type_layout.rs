//! Finite inline-layout validation for nominal type declarations.

use crate::module_graph::{ModuleGraph, ModuleId};
use crate::semantic::{DeclarationId, SemanticDiagnostic, SemanticDiagnosticCode};
use crate::syntax::ItemKind;
use crate::type_definitions::{TypeDefinitionError, TypeDefinitionTable};
use crate::type_resolver::ModuleTypeResolution;
use crate::types::{TypeId, TypeKind, TypeStore, TypeStoreError, TypeVariableId};
use std::collections::{HashMap, HashSet};

/// Reject nominal types whose inline fields have no finite representation.
///
/// Dynamic arrays, pointers, and function values are fixed-size reference-like
/// representations, so their payload/signature types do not contribute inline
/// layout edges. Optional and union payloads remain inline and are traversed.
pub fn validate_finite_layouts(
    graph: &ModuleGraph,
    resolutions: &[ModuleTypeResolution<'_>],
    store: &mut TypeStore,
) -> Result<(), Vec<SemanticDiagnostic>> {
    let definitions = TypeDefinitionTable::new(graph, resolutions).map_err(|error| {
        vec![diagnostic(
            graph,
            None,
            0,
            error,
            "invalid type definition input",
        )]
    })?;
    let mut diagnostics = Vec::new();
    let mut reported = HashSet::new();
    let mut finite_nominals = HashSet::new();

    for module in graph.modules() {
        for (item_index, item) in module.syntax.items.iter().enumerate() {
            let type_parameters = match &item.kind {
                ItemKind::Struct(declaration) => Some(&declaration.type_parameters),
                ItemKind::Enum(declaration) => Some(&declaration.type_parameters),
                _ => None,
            };
            let Some(type_parameters) = type_parameters else {
                continue;
            };
            let declaration = DeclarationId {
                module: module.id,
                item_index,
            };
            let arguments = type_parameters
                .iter()
                .enumerate()
                .map(|(ordinal, _)| {
                    u32::try_from(ordinal)
                        .map(|ordinal| {
                            store.intern(TypeKind::Variable(TypeVariableId::new(
                                declaration,
                                ordinal,
                            )))
                        })
                        .map_err(|_| TypeDefinitionError::InvalidTypeArguments)
                        .and_then(|result| result.map_err(TypeDefinitionError::from))
                })
                .collect::<Result<Vec<_>, _>>();
            let arguments = match arguments {
                Ok(arguments) => arguments,
                Err(error) => {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(declaration),
                        item.span.start,
                        error,
                        "could not construct generic type identity",
                    ));
                    continue;
                }
            };
            let nominal = match store.intern(TypeKind::Nominal {
                declaration,
                arguments,
            }) {
                Ok(nominal) => nominal,
                Err(error) => {
                    diagnostics.push(diagnostic(
                        graph,
                        Some(declaration),
                        item.span.start,
                        TypeDefinitionError::from(error),
                        "could not construct nominal type identity",
                    ));
                    continue;
                }
            };
            visit_inline_types(
                graph,
                &definitions,
                store,
                vec![LayoutWork::Visit(nominal, module.id, item.span.start)],
                &mut finite_nominals,
                &mut reported,
                &mut diagnostics,
            );
        }
    }

    if diagnostics.is_empty() {
        Ok(())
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

fn visit_inline_types(
    graph: &ModuleGraph,
    definitions: &TypeDefinitionTable<'_>,
    store: &mut TypeStore,
    mut pending: Vec<LayoutWork>,
    finite_nominals: &mut HashSet<TypeId>,
    reported: &mut HashSet<(TypeId, usize)>,
    diagnostics: &mut Vec<SemanticDiagnostic>,
) {
    let mut active = HashMap::<DeclarationId, Vec<TypeId>>::new();
    let mut validity = Vec::<bool>::new();
    while let Some(work) = pending.pop() {
        match work {
            LayoutWork::ExitNominal(ty, declaration) => {
                let valid = validity.pop().expect("nominal validity frame exists");
                let instances = active
                    .get_mut(&declaration)
                    .expect("active nominal declaration exists");
                debug_assert_eq!(instances.pop(), Some(ty));
                if instances.is_empty() {
                    active.remove(&declaration);
                }
                if valid {
                    finite_nominals.insert(ty);
                } else if let Some(parent_validity) = validity.last_mut() {
                    *parent_validity = false;
                }
            }
            LayoutWork::Visit(ty, source_module, byte_offset) => {
                let path = &graph.modules()[source_module.index()].path;
                let kind = match store.get(ty) {
                    Ok(kind) => kind.clone(),
                    Err(error) => {
                        validity.fill(false);
                        diagnostics.push(SemanticDiagnostic {
                            path: path.clone(),
                            byte_offset,
                            code: TypeDefinitionError::from(error).diagnostic_code(),
                            message: "type layout references an invalid semantic type".to_owned(),
                        });
                        continue;
                    }
                };
                match kind {
                    TypeKind::Builtin(_) | TypeKind::Variable(_) => {}
                    TypeKind::Array(_)
                    | TypeKind::Pointer(_)
                    | TypeKind::Task(_)
                    | TypeKind::Interface(_)
                    | TypeKind::Function { .. } => {}
                    TypeKind::Optional(inner) => {
                        pending.push(LayoutWork::Visit(inner, source_module, byte_offset))
                    }
                    TypeKind::Union(members) => {
                        pending.extend(
                            members.into_iter().rev().map(|member| {
                                LayoutWork::Visit(member, source_module, byte_offset)
                            }),
                        );
                    }
                    TypeKind::Nominal { declaration, .. } => {
                        if finite_nominals.contains(&ty) {
                            continue;
                        }
                        let active_instances = active.get(&declaration).map(Vec::as_slice);
                        let exact_cycle =
                            active_instances.is_some_and(|instances| instances.contains(&ty));
                        let non_decreasing_recursion =
                            match has_non_decreasing_recursion(active_instances, ty, store) {
                                Ok(value) => value,
                                Err(error) => {
                                    validity.fill(false);
                                    let diagnostic = SemanticDiagnostic {
                                    path: path.clone(),
                                    byte_offset,
                                    code: TypeDefinitionError::from(error).diagnostic_code(),
                                    message:
                                        "type layout recursion references an invalid semantic type"
                                            .to_owned(),
                                };
                                    diagnostics.push(diagnostic);
                                    continue;
                                }
                            };
                        if exact_cycle || non_decreasing_recursion {
                            validity.fill(false);
                            if reported.insert((ty, byte_offset)) {
                                diagnostics.push(SemanticDiagnostic {
                                    path: path.clone(),
                                    byte_offset,
                                    code: SemanticDiagnosticCode::InfiniteTypeSize,
                                    message: "recursive nominal fields have infinite inline size; add a pointer or dynamic array indirection".to_owned(),
                                });
                            }
                            continue;
                        }
                        active.entry(declaration).or_default().push(ty);
                        validity.push(true);
                        pending.push(LayoutWork::ExitNominal(ty, declaration));
                        match definitions.nominal_fields(ty, store) {
                            Ok(fields) => {
                                let field_module = declaration.module;
                                pending.extend(fields.into_iter().rev().map(|(field, span)| {
                                    LayoutWork::Visit(field, field_module, span.start)
                                }));
                            }
                            Err(error) => {
                                validity.fill(false);
                                diagnostics.push(diagnostic(
                                    graph,
                                    Some(declaration),
                                    byte_offset,
                                    error,
                                    "could not lower nominal fields for layout validation",
                                ));
                            }
                        }
                    }
                }
            }
        }
    }
}

enum LayoutWork {
    Visit(TypeId, ModuleId, usize),
    ExitNominal(TypeId, DeclarationId),
}

fn has_non_decreasing_recursion(
    active: Option<&[TypeId]>,
    current: TypeId,
    store: &TypeStore,
) -> Result<bool, TypeStoreError> {
    // Compare with the nearest active instance of this declaration;
    // comparing with an older instance can misclassify nested finite generic
    // values after an intervening recursive instantiation.
    active
        .and_then(|instances| instances.last())
        .map_or(Ok(false), |ancestor| {
            store
                .contains_nested_type(*ancestor, current)
                .map(|contains| !contains)
        })
}

fn diagnostic(
    graph: &ModuleGraph,
    declaration: Option<DeclarationId>,
    byte_offset: usize,
    error: TypeDefinitionError,
    message: &str,
) -> SemanticDiagnostic {
    let path = declaration
        .and_then(|declaration| graph.modules().get(declaration.module.index()))
        .or_else(|| graph.modules().first())
        .map_or_else(std::path::PathBuf::new, |module| module.path.clone());
    SemanticDiagnostic {
        path,
        byte_offset,
        code: error.diagnostic_code(),
        message: format!("{message}: {error:?}"),
    }
}
