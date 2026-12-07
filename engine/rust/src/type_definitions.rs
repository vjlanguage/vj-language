//! Lower resolved source types into canonical session-local semantic types.
//!
//! Type aliases are transparent: lowering substitutes their generic arguments
//! and lowers the target directly. Structs and enums remain nominal and are
//! represented by declaration identity without recursively expanding fields.

use crate::module_graph::{ModuleGraph, ModuleId};
use crate::semantic::{DeclarationId, SemanticDiagnosticCode};
use crate::syntax::{ItemKind, Span, Type, TypeKind as SyntaxTypeKind};
use crate::type_resolver::{ModuleTypeResolution, ResolvedTypeName};
use crate::types::{TypeId, TypeKind, TypeStore, TypeStoreError, TypeVariableId};
use std::collections::{HashMap, HashSet};

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TypeDefinitionError {
    InvalidModuleGraph,
    MissingTypeResolution,
    MissingResolvedName,
    InvalidDeclaration,
    InvalidTypeArguments,
    MissingFieldType,
    RecursiveAlias,
    TypeStore(TypeStoreError),
}

impl From<TypeStoreError> for TypeDefinitionError {
    fn from(error: TypeStoreError) -> Self {
        Self::TypeStore(error)
    }
}

/// View over a successful whole-graph name-resolution result.
pub struct TypeDefinitionTable<'a> {
    graph: &'a ModuleGraph,
    resolutions: &'a [ModuleTypeResolution<'a>],
}

impl<'a> TypeDefinitionTable<'a> {
    pub fn new(
        graph: &'a ModuleGraph,
        resolutions: &'a [ModuleTypeResolution<'a>],
    ) -> Result<Self, TypeDefinitionError> {
        if resolutions.len() != graph.modules().len()
            || graph.modules().iter().any(|module| {
                resolutions
                    .get(module.id.index())
                    .is_none_or(|resolution| resolution.module != module.id)
            })
        {
            return Err(TypeDefinitionError::InvalidModuleGraph);
        }
        Ok(Self { graph, resolutions })
    }

    pub(crate) fn declaration_at(&self, module: ModuleId, span: Span) -> Option<DeclarationId> {
        match self
            .resolutions
            .get(module.index())?
            .references
            .get(&span)?
        {
            crate::type_resolver::ResolvedTypeName::Declaration(declaration) => Some(*declaration),
            _ => None,
        }
    }

    /// Lower one source type in its owning module.
    ///
    /// This operation requires successful complete name resolution, including
    /// alias-cycle and generic-arity checks. It still rejects malformed
    /// compiler-owned inputs defensively rather than manufacturing a type.
    pub fn lower(
        &self,
        module: ModuleId,
        ty: &Type,
        store: &mut TypeStore,
    ) -> Result<TypeId, TypeDefinitionError> {
        if self
            .graph
            .modules()
            .get(module.index())
            .is_none_or(|owner| owner.id != module)
        {
            return Err(TypeDefinitionError::InvalidModuleGraph);
        }
        self.lower_with_substitution(module, ty, store, &HashMap::new(), &mut HashSet::new())
    }

    /// Lower every type annotation and declaration type root collected during
    /// whole-graph name resolution, preserving module and source-root order.
    /// Callers can pair each result with `ModuleTypeResolution::type_roots` to
    /// build checked signatures without repeating alias substitution.
    pub fn lower_all_type_roots(
        &self,
        store: &mut TypeStore,
    ) -> Result<Vec<Vec<TypeId>>, TypeDefinitionError> {
        let mut lowered = Vec::with_capacity(self.resolutions.len());
        for resolution in self.resolutions {
            let mut module_types = Vec::with_capacity(resolution.type_roots.len());
            for ty in &resolution.type_roots {
                module_types.push(self.lower(resolution.module, ty, store)?);
            }
            lowered.push(module_types);
        }
        Ok(lowered)
    }

    pub(crate) fn nominal_fields(
        &self,
        nominal: TypeId,
        store: &mut TypeStore,
    ) -> Result<Vec<(TypeId, Span)>, TypeDefinitionError> {
        let TypeKind::Nominal {
            declaration,
            arguments,
        } = store.get(nominal)?.clone()
        else {
            return Err(TypeDefinitionError::InvalidDeclaration);
        };
        let module = self
            .graph
            .modules()
            .get(declaration.module.index())
            .filter(|module| module.id == declaration.module)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let item = module
            .syntax
            .items
            .get(declaration.item_index)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let type_parameters = match &item.kind {
            ItemKind::Struct(definition) => definition.type_parameters.as_slice(),
            ItemKind::Enum(definition) => definition.type_parameters.as_slice(),
            ItemKind::Interface(_) => &[],
            _ => return Err(TypeDefinitionError::InvalidDeclaration),
        };
        if type_parameters.len() != arguments.len() {
            return Err(TypeDefinitionError::InvalidTypeArguments);
        }
        let substitution = type_parameters
            .iter()
            .enumerate()
            .map(|(ordinal, _)| {
                u32::try_from(ordinal)
                    .map(|ordinal| TypeVariableId::new(declaration, ordinal))
                    .map_err(|_| TypeDefinitionError::InvalidTypeArguments)
            })
            .collect::<Result<Vec<_>, _>>()?
            .into_iter()
            .zip(arguments)
            .collect::<HashMap<_, _>>();
        let mut lowered = Vec::new();
        match &item.kind {
            ItemKind::Struct(definition) => {
                for field in &definition.fields {
                    let ty = field
                        .ty
                        .as_ref()
                        .ok_or(TypeDefinitionError::MissingFieldType)?;
                    let type_id = self.lower_with_substitution(
                        declaration.module,
                        ty,
                        store,
                        &substitution,
                        &mut HashSet::new(),
                    )?;
                    lowered.push((type_id, ty.span));
                }
            }
            ItemKind::Enum(definition) => {
                for variant in &definition.variants {
                    for ty in &variant.payload {
                        let type_id = self.lower_with_substitution(
                            declaration.module,
                            ty,
                            store,
                            &substitution,
                            &mut HashSet::new(),
                        )?;
                        lowered.push((type_id, ty.span));
                    }
                }
            }
            ItemKind::Interface(_) => {}
            _ => unreachable!(),
        }
        Ok(lowered)
    }

    /// Lower the named fields of a nominal struct while applying its generic
    /// arguments. Field names stay explicit so HIR and host-created values do
    /// not depend on source initializer order.
    pub(crate) fn nominal_struct_fields(
        &self,
        nominal: TypeId,
        store: &mut TypeStore,
    ) -> Result<Vec<(String, TypeId, Span, bool)>, TypeDefinitionError> {
        let TypeKind::Nominal {
            declaration,
            arguments,
        } = store.get(nominal)?.clone()
        else {
            return Err(TypeDefinitionError::InvalidDeclaration);
        };
        let module = self
            .graph
            .modules()
            .get(declaration.module.index())
            .filter(|module| module.id == declaration.module)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let item = module
            .syntax
            .items
            .get(declaration.item_index)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let ItemKind::Struct(definition) = &item.kind else {
            return Err(TypeDefinitionError::InvalidDeclaration);
        };
        if definition.type_parameters.len() != arguments.len() {
            return Err(TypeDefinitionError::InvalidTypeArguments);
        }
        let substitution = definition
            .type_parameters
            .iter()
            .enumerate()
            .map(|(ordinal, _)| {
                u32::try_from(ordinal)
                    .map(|ordinal| TypeVariableId::new(declaration, ordinal))
                    .map_err(|_| TypeDefinitionError::InvalidTypeArguments)
            })
            .collect::<Result<Vec<_>, _>>()?
            .into_iter()
            .zip(arguments)
            .collect::<HashMap<_, _>>();
        let fields = definition
            .fields
            .iter()
            .map(|field| {
                let ty = field
                    .ty
                    .as_ref()
                    .ok_or(TypeDefinitionError::MissingFieldType)?;
                self.lower_with_substitution(
                    declaration.module,
                    ty,
                    store,
                    &substitution,
                    &mut HashSet::new(),
                )
                .map(|lowered| {
                    (
                        module.syntax.name_text(field.name).to_owned(),
                        lowered,
                        ty.span,
                        field.default.is_some(),
                    )
                })
            })
            .collect::<Result<Vec<_>, _>>()?;
        store.bind_source_nominal_layout(
            nominal,
            declaration,
            fields
                .iter()
                .map(|(name, ty, _, _)| crate::types::ExternalStructFieldLayout {
                    name: name.clone(),
                    ty: *ty,
                })
                .collect(),
        )?;
        Ok(fields)
    }

    pub(crate) fn enum_variant_payloads(
        &self,
        nominal: TypeId,
        variant_index: usize,
        store: &mut TypeStore,
    ) -> Result<Vec<(TypeId, Span)>, TypeDefinitionError> {
        let TypeKind::Nominal {
            declaration,
            arguments,
        } = store.get(nominal)?.clone()
        else {
            return Err(TypeDefinitionError::InvalidDeclaration);
        };
        let module = self
            .graph
            .modules()
            .get(declaration.module.index())
            .filter(|module| module.id == declaration.module)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let item = module
            .syntax
            .items
            .get(declaration.item_index)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let ItemKind::Enum(definition) = &item.kind else {
            return Err(TypeDefinitionError::InvalidDeclaration);
        };
        if definition.type_parameters.len() != arguments.len() {
            return Err(TypeDefinitionError::InvalidTypeArguments);
        }
        let variant = definition
            .variants
            .get(variant_index)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let variables = definition
            .type_parameters
            .iter()
            .enumerate()
            .map(|(ordinal, _)| {
                u32::try_from(ordinal)
                    .map(|ordinal| TypeVariableId::new(declaration, ordinal))
                    .map_err(|_| TypeDefinitionError::InvalidTypeArguments)
            })
            .collect::<Result<Vec<_>, _>>()?;
        let substitution = variables
            .into_iter()
            .zip(arguments)
            .collect::<HashMap<_, _>>();
        variant
            .payload
            .iter()
            .map(|ty| {
                self.lower_with_substitution(
                    declaration.module,
                    ty,
                    store,
                    &substitution,
                    &mut HashSet::new(),
                )
                .map(|lowered| (lowered, ty.span))
            })
            .collect()
    }

    fn lower_with_substitution(
        &self,
        module: ModuleId,
        ty: &Type,
        store: &mut TypeStore,
        substitution: &HashMap<TypeVariableId, TypeId>,
        active_aliases: &mut HashSet<DeclarationId>,
    ) -> Result<TypeId, TypeDefinitionError> {
        let resolution = self
            .resolutions
            .get(module.index())
            .ok_or(TypeDefinitionError::MissingTypeResolution)?;
        match &ty.kind {
            SyntaxTypeKind::Name(_) => {
                let resolved = resolution
                    .references
                    .get(&ty.span)
                    .copied()
                    .ok_or(TypeDefinitionError::MissingResolvedName)?;
                self.lower_resolved(resolved, Vec::new(), store, substitution, active_aliases)
            }
            SyntaxTypeKind::Apply { arguments, .. } => {
                let arguments = arguments
                    .iter()
                    .map(|argument| {
                        self.lower_with_substitution(
                            module,
                            argument,
                            store,
                            substitution,
                            active_aliases,
                        )
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                let resolved = resolution
                    .references
                    .get(&ty.span)
                    .copied()
                    .ok_or(TypeDefinitionError::MissingResolvedName)?;
                self.lower_resolved(resolved, arguments, store, substitution, active_aliases)
            }
            SyntaxTypeKind::Array(element) => {
                let element = self.lower_with_substitution(
                    module,
                    element,
                    store,
                    substitution,
                    active_aliases,
                )?;
                Ok(store.intern(TypeKind::Array(element))?)
            }
            SyntaxTypeKind::Pointer(element) => {
                let element = self.lower_with_substitution(
                    module,
                    element,
                    store,
                    substitution,
                    active_aliases,
                )?;
                Ok(store.intern(TypeKind::Pointer(element))?)
            }
            SyntaxTypeKind::Optional(inner) => {
                let inner = self.lower_with_substitution(
                    module,
                    inner,
                    store,
                    substitution,
                    active_aliases,
                )?;
                Ok(store.intern(TypeKind::Optional(inner))?)
            }
            SyntaxTypeKind::Union(members) => {
                let members = members
                    .iter()
                    .map(|member| {
                        self.lower_with_substitution(
                            module,
                            member,
                            store,
                            substitution,
                            active_aliases,
                        )
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                Ok(store.intern(TypeKind::Union(members))?)
            }
            SyntaxTypeKind::Function { parameters, result } => {
                let parameters = parameters
                    .iter()
                    .map(|parameter| {
                        self.lower_with_substitution(
                            module,
                            parameter,
                            store,
                            substitution,
                            active_aliases,
                        )
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                let result = self.lower_with_substitution(
                    module,
                    result,
                    store,
                    substitution,
                    active_aliases,
                )?;
                Ok(store.intern(TypeKind::Function { parameters, result })?)
            }
        }
    }

    fn lower_resolved(
        &self,
        resolved: ResolvedTypeName,
        arguments: Vec<TypeId>,
        store: &mut TypeStore,
        substitution: &HashMap<TypeVariableId, TypeId>,
        active_aliases: &mut HashSet<DeclarationId>,
    ) -> Result<TypeId, TypeDefinitionError> {
        match resolved {
            ResolvedTypeName::Builtin(builtin) if arguments.is_empty() => {
                Ok(store.intern(TypeKind::Builtin(builtin))?)
            }
            ResolvedTypeName::TaskConstructor if arguments.len() == 1 => {
                Ok(store.intern(TypeKind::Task(arguments[0]))?)
            }
            ResolvedTypeName::Variable(variable) if arguments.is_empty() => {
                match substitution.get(&variable).copied() {
                    Some(argument) => Ok(argument),
                    None => Ok(store.intern(TypeKind::Variable(variable))?),
                }
            }
            ResolvedTypeName::Declaration(declaration) => {
                self.lower_declaration(declaration, arguments, store, active_aliases)
            }
            _ => Err(TypeDefinitionError::InvalidTypeArguments),
        }
    }

    fn lower_declaration(
        &self,
        declaration: DeclarationId,
        arguments: Vec<TypeId>,
        store: &mut TypeStore,
        active_aliases: &mut HashSet<DeclarationId>,
    ) -> Result<TypeId, TypeDefinitionError> {
        let module = self
            .graph
            .modules()
            .get(declaration.module.index())
            .filter(|module| module.id == declaration.module)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        let item = module
            .syntax
            .items
            .get(declaration.item_index)
            .ok_or(TypeDefinitionError::InvalidDeclaration)?;
        match &item.kind {
            ItemKind::Struct(definition) => {
                let expected = definition.type_parameters.len();
                if arguments.len() != expected {
                    return Err(TypeDefinitionError::InvalidTypeArguments);
                }
                Ok(store.intern(TypeKind::Nominal {
                    declaration,
                    arguments,
                })?)
            }
            ItemKind::Enum(definition) => {
                let expected = definition.type_parameters.len();
                if arguments.len() != expected {
                    return Err(TypeDefinitionError::InvalidTypeArguments);
                }
                Ok(store.intern(TypeKind::Nominal {
                    declaration,
                    arguments,
                })?)
            }
            ItemKind::Interface(_) => {
                if !arguments.is_empty() {
                    return Err(TypeDefinitionError::InvalidTypeArguments);
                }
                Ok(store.intern(TypeKind::Interface(declaration))?)
            }
            ItemKind::TypeAlias(alias) => {
                if arguments.len() != alias.type_parameters.len() {
                    return Err(TypeDefinitionError::InvalidTypeArguments);
                }
                if !active_aliases.insert(declaration) {
                    return Err(TypeDefinitionError::RecursiveAlias);
                }
                let lowered = (|| {
                    let variables = alias
                        .type_parameters
                        .iter()
                        .enumerate()
                        .map(|(ordinal, _)| {
                            u32::try_from(ordinal)
                                .map(|ordinal| TypeVariableId::new(declaration, ordinal))
                                .map_err(|_| TypeDefinitionError::InvalidTypeArguments)
                        })
                        .collect::<Result<Vec<_>, _>>()?;
                    let alias_substitution = variables.into_iter().zip(arguments).collect();
                    self.lower_with_substitution(
                        declaration.module,
                        &alias.ty,
                        store,
                        &alias_substitution,
                        active_aliases,
                    )
                })();
                active_aliases.remove(&declaration);
                lowered
            }
            _ => Err(TypeDefinitionError::InvalidDeclaration),
        }
    }
}

impl TypeDefinitionError {
    pub const fn diagnostic_code(self) -> SemanticDiagnosticCode {
        match self {
            Self::InvalidModuleGraph | Self::MissingTypeResolution | Self::MissingResolvedName => {
                SemanticDiagnosticCode::InvalidSemanticInput
            }
            Self::RecursiveAlias => SemanticDiagnosticCode::RecursiveTypeAlias,
            Self::InvalidDeclaration | Self::InvalidTypeArguments | Self::MissingFieldType => {
                SemanticDiagnosticCode::InvalidTypeName
            }
            Self::TypeStore(
                TypeStoreError::ForeignTypeId
                | TypeStoreError::ExternalNominalRequiresGraphResolution
                | TypeStoreError::ConflictingExternalNominalBinding
                | TypeStoreError::SourceNominalLayoutRequiresDeclaration
                | TypeStoreError::ConflictingSourceNominalLayout,
            ) => SemanticDiagnosticCode::InvalidSemanticInput,
            Self::TypeStore(
                TypeStoreError::ArenaIdExhausted | TypeStoreError::TypeIndexExhausted,
            ) => SemanticDiagnosticCode::ResourceLimit,
        }
    }
}
