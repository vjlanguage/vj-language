//! Session-local semantic type identities and exact structural interning.
//!
//! Source syntax types remain in `syntax`; this module owns normalized
//! representations used by later semantic passes. Transparent aliases are
//! expanded before interning; nominal declarations preserve declaration
//! identity. Assignability, inference, and runtime layout are separate phases.

use crate::semantic::DeclarationId;
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet, hash_map::RandomState};
use std::hash::BuildHasher;
use std::sync::atomic::{AtomicU64, Ordering};

impl Serialize for TypeId {
    fn serialize<S>(&self, serializer: S) -> Result<S::Ok, S::Error>
    where
        S: serde::Serializer,
    {
        (self.arena, self.index).serialize(serializer)
    }
}

impl<'de> Deserialize<'de> for TypeId {
    fn deserialize<D>(deserializer: D) -> Result<Self, D::Error>
    where
        D: serde::Deserializer<'de>,
    {
        let (arena, index) = <(u64, u32)>::deserialize(deserializer)?;
        Ok(Self { arena, index })
    }
}

static NEXT_ARENA_ID: AtomicU64 = AtomicU64::new(1);

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct TypeId {
    arena: u64,
    index: u32,
}

impl TypeId {
    pub(crate) const fn arena_id(self) -> u64 {
        self.arena
    }

    pub(crate) const fn index(self) -> u32 {
        self.index
    }
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct TypeVariableId {
    owner: DeclarationId,
    ordinal: u32,
}

impl TypeVariableId {
    pub const fn new(owner: DeclarationId, ordinal: u32) -> Self {
        Self { owner, ordinal }
    }

    pub const fn owner(self) -> DeclarationId {
        self.owner
    }

    pub const fn ordinal(self) -> u32 {
        self.ordinal
    }
}

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub enum BuiltinType {
    Int,
    Float,
    Bool,
    String,
    Bytes,
    Void,
    Any,
    Object,
    Null,
}

/// Source-independent type descriptor used by compiler and host declarations.
/// It contains no session-local `TypeId` and can therefore be owned by a
/// toolchain interface and lowered separately in each compilation session.
#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum ExternalType {
    Builtin(BuiltinType),
    Nominal(ExternalNominalType),
    Array(Box<ExternalType>),
    Optional(Box<ExternalType>),
    Task(Box<ExternalType>),
    Function(Vec<ExternalType>, Box<ExternalType>),
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct ExternalFunctionSignature {
    pub parameters: Vec<ExternalType>,
    pub result: ExternalType,
}

/// Stable reference to an exported source nominal type from a toolchain module.
/// The compiler resolves this key to a session-local declaration identity;
/// host ABI data never persists `DeclarationId` or `TypeId`.
#[derive(Clone, Debug, Eq, Hash, PartialEq, Serialize, Deserialize)]
pub struct ExternalNominalType {
    pub module: String,
    pub name: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub enum ExternalNominalLayout {
    Enum(Vec<ExternalEnumVariantLayout>),
    Struct(Vec<ExternalStructFieldLayout>),
}

impl ExternalNominalLayout {
    fn type_ids(&self) -> Vec<TypeId> {
        match self {
            Self::Enum(variants) => variants
                .iter()
                .flat_map(|variant| variant.payload.iter().copied())
                .collect(),
            Self::Struct(fields) => fields.iter().map(|field| field.ty).collect(),
        }
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ExternalEnumVariantLayout {
    pub name: String,
    pub payload: Vec<TypeId>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct ExternalStructFieldLayout {
    pub name: String,
    pub ty: TypeId,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum PortableExternalNominalLayout {
    Enum(Vec<PortableExternalEnumVariantLayout>),
    Struct(Vec<PortableExternalStructFieldLayout>),
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct PortableExternalEnumVariantLayout {
    pub name: String,
    pub payload: Vec<u32>,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct PortableExternalStructFieldLayout {
    pub name: String,
    pub ty: u32,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct PortableExternalNominalBinding {
    pub key: ExternalNominalType,
    pub type_index: u32,
    pub layout: PortableExternalNominalLayout,
}

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct PortableSourceNominalLayout {
    pub type_index: u32,
    pub declaration: DeclarationId,
    pub fields: Vec<PortableExternalStructFieldLayout>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct ExternalNominalBinding {
    type_id: TypeId,
    layout: ExternalNominalLayout,
}

#[derive(Clone, Debug, Eq, Hash, PartialEq)]
pub enum TypeKind {
    Builtin(BuiltinType),
    Variable(TypeVariableId),
    Nominal {
        declaration: DeclarationId,
        arguments: Vec<TypeId>,
    },
    Interface(DeclarationId),
    Array(TypeId),
    Pointer(TypeId),
    Optional(TypeId),
    Task(TypeId),
    Union(Vec<TypeId>),
    Function {
        parameters: Vec<TypeId>,
        result: TypeId,
    },
}

/// Arena-independent representation of one interned type node.
///
/// Child references are indices in the enclosing portable type table rather
/// than session-owned `TypeId`s. This is the representation serialized in a
/// compiler artifact; restoring it always creates fresh process-local IDs.
#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub enum PortableTypeKind {
    Builtin(BuiltinType),
    Variable(TypeVariableId),
    Nominal {
        declaration: DeclarationId,
        arguments: Vec<u32>,
    },
    Interface(DeclarationId),
    Array(u32),
    Pointer(u32),
    Optional(u32),
    Task(u32),
    Union(Vec<u32>),
    Function {
        parameters: Vec<u32>,
        result: u32,
    },
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum PortableTypeError {
    InvalidChildIndex,
    InvalidPortableId,
    InvalidExternalNominalBinding,
    InvalidSourceNominalLayout,
    TypeStore(TypeStoreError),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum TypeStoreError {
    ArenaIdExhausted,
    TypeIndexExhausted,
    ForeignTypeId,
    ExternalNominalRequiresGraphResolution,
    ConflictingExternalNominalBinding,
    SourceNominalLayoutRequiresDeclaration,
    ConflictingSourceNominalLayout,
}

/// A compilation-session owner for semantic types.
///
/// Types are interned by their exact constructor and child IDs. In particular,
/// nominal declarations are distinguished by `DeclarationId`; union members
/// are intentionally neither flattened nor reordered until language rules
/// specify their normalization.
pub struct TypeStore {
    arena: u64,
    types: Vec<TypeKind>,
    interned: HashMap<u64, Vec<TypeId>>,
    external_nominals: HashMap<ExternalNominalType, ExternalNominalBinding>,
    source_nominal_layouts: HashMap<TypeId, SourceNominalLayout>,
    hash_builder: RandomState,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct SourceNominalLayout {
    declaration: DeclarationId,
    fields: Vec<ExternalStructFieldLayout>,
}

impl TypeStore {
    pub fn new() -> Result<Self, TypeStoreError> {
        let arena = NEXT_ARENA_ID
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| TypeStoreError::ArenaIdExhausted)?;
        Ok(Self {
            arena,
            types: Vec::new(),
            interned: HashMap::new(),
            external_nominals: HashMap::new(),
            source_nominal_layouts: HashMap::new(),
            hash_builder: RandomState::new(),
        })
    }

    pub fn intern(&mut self, kind: TypeKind) -> Result<TypeId, TypeStoreError> {
        kind.for_each_child(|child| self.validate(child))?;
        let hash = self.hash_builder.hash_one(&kind);
        if let Some(id) = self.interned.get(&hash).and_then(|bucket| {
            bucket
                .iter()
                .find(|id| self.types[id.index as usize] == kind)
        }) {
            return Ok(*id);
        }
        let index =
            u32::try_from(self.types.len()).map_err(|_| TypeStoreError::TypeIndexExhausted)?;
        let id = TypeId {
            arena: self.arena,
            index,
        };
        self.types.push(kind);
        self.interned.entry(hash).or_default().push(id);
        Ok(id)
    }

    pub fn get(&self, id: TypeId) -> Result<&TypeKind, TypeStoreError> {
        self.validate(id)?;
        Ok(&self.types[id.index as usize])
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) fn type_id_at_index(&self, index: u32) -> Option<TypeId> {
        let id = TypeId {
            arena: self.arena,
            index,
        };
        self.get(id).ok().map(|_| id)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn indexed_types(&self) -> impl Iterator<Item = (TypeId, &TypeKind)> + '_ {
        self.types.iter().enumerate().map(|(index, kind)| {
            (
                TypeId {
                    arena: self.arena,
                    index: index as u32,
                },
                kind,
            )
        })
    }

    pub fn builtin(&self, builtin: BuiltinType) -> Option<TypeId> {
        let kind = TypeKind::Builtin(builtin);
        let hash = self.hash_builder.hash_one(&kind);
        self.interned.get(&hash)?.iter().copied().find(|id| {
            self.types
                .get(id.index as usize)
                .is_some_and(|candidate| candidate == &kind)
        })
    }

    pub fn bind_external_nominal(
        &mut self,
        key: ExternalNominalType,
        id: TypeId,
        layout: ExternalNominalLayout,
    ) -> Result<(), TypeStoreError> {
        self.validate(id)?;
        if !matches!(self.types[id.index as usize], TypeKind::Nominal { .. }) {
            return Err(TypeStoreError::ExternalNominalRequiresGraphResolution);
        }
        if self
            .external_nominals
            .get(&key)
            .is_some_and(|previous| previous.type_id != id || previous.layout != layout)
        {
            return Err(TypeStoreError::ConflictingExternalNominalBinding);
        }
        for child in layout.type_ids() {
            self.validate(child)?;
        }
        if self.source_nominal_layouts.get(&id).is_some_and(|source| {
            !matches!(&layout, ExternalNominalLayout::Struct(fields) if fields == &source.fields)
        }) {
            return Err(TypeStoreError::ConflictingExternalNominalBinding);
        }
        self.external_nominals.insert(
            key,
            ExternalNominalBinding {
                type_id: id,
                layout,
            },
        );
        Ok(())
    }

    pub fn external_nominal_declaration(&self, key: &ExternalNominalType) -> Option<DeclarationId> {
        let id = self.external_nominals.get(key)?.type_id;
        match self.get(id).ok()? {
            TypeKind::Nominal { declaration, .. } => Some(*declaration),
            _ => None,
        }
    }

    pub fn external_nominal_type_id(&self, key: &ExternalNominalType) -> Option<TypeId> {
        Some(self.external_nominals.get(key)?.type_id)
    }

    pub fn external_nominal_layout(
        &self,
        key: &ExternalNominalType,
    ) -> Option<&ExternalNominalLayout> {
        Some(&self.external_nominals.get(key)?.layout)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn external_nominal_layouts(
        &self,
    ) -> impl Iterator<Item = (TypeId, &ExternalNominalLayout)> + '_ {
        self.external_nominals
            .values()
            .map(|binding| (binding.type_id, &binding.layout))
    }

    pub(crate) fn bind_source_nominal_layout(
        &mut self,
        id: TypeId,
        declaration: DeclarationId,
        fields: Vec<ExternalStructFieldLayout>,
    ) -> Result<(), TypeStoreError> {
        self.validate(id)?;
        if !matches!(
            self.types[id.index as usize],
            TypeKind::Nominal {
                declaration: actual,
                ..
            } if actual == declaration
        ) {
            return Err(TypeStoreError::SourceNominalLayoutRequiresDeclaration);
        }
        for field in &fields {
            self.validate(field.ty)?;
        }
        let layout = SourceNominalLayout {
            declaration,
            fields,
        };
        if self.external_nominals.values().any(|existing| {
            if existing.type_id != id {
                return false;
            }
            match &existing.layout {
                ExternalNominalLayout::Struct(fields) => fields != &layout.fields,
                ExternalNominalLayout::Enum(_) => true,
            }
        }) {
            return Err(TypeStoreError::ConflictingSourceNominalLayout);
        }
        if self
            .source_nominal_layouts
            .get(&id)
            .is_some_and(|existing| existing != &layout)
        {
            return Err(TypeStoreError::ConflictingSourceNominalLayout);
        }
        self.source_nominal_layouts.insert(id, layout);
        Ok(())
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn source_struct_fields(&self, id: TypeId) -> Option<&[ExternalStructFieldLayout]> {
        Some(self.source_nominal_layouts.get(&id)?.fields.as_slice())
    }

    pub(crate) fn source_nominal_layouts(
        &self,
    ) -> impl Iterator<Item = (TypeId, DeclarationId, &[ExternalStructFieldLayout])> + '_ {
        self.source_nominal_layouts
            .iter()
            .map(|(id, layout)| (*id, layout.declaration, layout.fields.as_slice()))
    }

    pub fn portable_source_nominal_layouts(
        &self,
    ) -> Result<Vec<PortableSourceNominalLayout>, PortableTypeError> {
        let mut layouts = self
            .source_nominal_layouts()
            .map(|(type_id, declaration, fields)| {
                self.validate(type_id)
                    .map_err(PortableTypeError::TypeStore)?;
                let TypeKind::Nominal {
                    declaration: actual,
                    ..
                } = self.get(type_id).map_err(PortableTypeError::TypeStore)?
                else {
                    return Err(PortableTypeError::InvalidSourceNominalLayout);
                };
                if *actual != declaration {
                    return Err(PortableTypeError::InvalidSourceNominalLayout);
                }
                let fields = fields
                    .iter()
                    .map(|field| {
                        self.validate(field.ty)
                            .map_err(PortableTypeError::TypeStore)?;
                        Ok(PortableExternalStructFieldLayout {
                            name: field.name.clone(),
                            ty: field.ty.index,
                        })
                    })
                    .collect::<Result<_, PortableTypeError>>()?;
                Ok(PortableSourceNominalLayout {
                    type_index: type_id.index,
                    declaration,
                    fields,
                })
            })
            .collect::<Result<Vec<_>, PortableTypeError>>()?;
        layouts.sort_by_key(|layout| layout.type_index);
        Ok(layouts)
    }

    pub fn portable_external_nominals(
        &self,
    ) -> Result<Vec<PortableExternalNominalBinding>, PortableTypeError> {
        let mut bindings = self
            .external_nominals
            .iter()
            .map(|(key, binding)| {
                self.validate(binding.type_id)
                    .map_err(PortableTypeError::TypeStore)?;
                let index = |id: TypeId| -> Result<u32, PortableTypeError> {
                    self.validate(id).map_err(PortableTypeError::TypeStore)?;
                    Ok(id.index)
                };
                let layout = match &binding.layout {
                    ExternalNominalLayout::Enum(variants) => PortableExternalNominalLayout::Enum(
                        variants
                            .iter()
                            .map(|variant| {
                                Ok(PortableExternalEnumVariantLayout {
                                    name: variant.name.clone(),
                                    payload: variant
                                        .payload
                                        .iter()
                                        .copied()
                                        .map(index)
                                        .collect::<Result<_, _>>()?,
                                })
                            })
                            .collect::<Result<_, PortableTypeError>>()?,
                    ),
                    ExternalNominalLayout::Struct(fields) => PortableExternalNominalLayout::Struct(
                        fields
                            .iter()
                            .map(|field| {
                                Ok(PortableExternalStructFieldLayout {
                                    name: field.name.clone(),
                                    ty: index(field.ty)?,
                                })
                            })
                            .collect::<Result<_, PortableTypeError>>()?,
                    ),
                };
                Ok(PortableExternalNominalBinding {
                    key: key.clone(),
                    type_index: binding.type_id.index,
                    layout,
                })
            })
            .collect::<Result<Vec<_>, PortableTypeError>>()?;
        bindings.sort_by(|left, right| {
            left.key
                .module
                .cmp(&right.key.module)
                .then_with(|| left.key.name.cmp(&right.key.name))
        });
        Ok(bindings)
    }

    pub fn len(&self) -> usize {
        self.types.len()
    }

    /// Export type constructors without exposing this arena's identity.
    pub fn portable_types(&self) -> Result<Vec<PortableTypeKind>, PortableTypeError> {
        self.types
            .iter()
            .map(|kind| self.portable_kind(kind))
            .collect()
    }

    /// Restore a portable type table into a fresh arena and return the
    /// artifact-index-to-session-ID map used to rebind typed CFG references.
    pub fn from_portable_types(
        portable: &[PortableTypeKind],
    ) -> Result<(Self, Vec<TypeId>), PortableTypeError> {
        Self::from_portable_types_with_external_nominals(portable, &[])
    }

    pub fn from_portable_types_with_external_nominals(
        portable: &[PortableTypeKind],
        external_nominals: &[PortableExternalNominalBinding],
    ) -> Result<(Self, Vec<TypeId>), PortableTypeError> {
        Self::from_portable_types_with_nominal_layouts(portable, external_nominals, &[])
    }

    pub fn from_portable_types_with_nominal_layouts(
        portable: &[PortableTypeKind],
        external_nominals: &[PortableExternalNominalBinding],
        source_nominal_layouts: &[PortableSourceNominalLayout],
    ) -> Result<(Self, Vec<TypeId>), PortableTypeError> {
        let mut store = Self::new().map_err(PortableTypeError::TypeStore)?;
        let mut remap = Vec::with_capacity(portable.len());
        for kind in portable {
            let kind = restore_portable_kind(kind, &remap)?;
            remap.push(store.intern(kind).map_err(PortableTypeError::TypeStore)?);
        }
        for binding in external_nominals {
            if store.external_nominals.contains_key(&binding.key) {
                return Err(PortableTypeError::InvalidExternalNominalBinding);
            }
            let id = remap
                .get(binding.type_index as usize)
                .copied()
                .ok_or(PortableTypeError::InvalidExternalNominalBinding)?;
            let restored_id = |index: u32| {
                remap
                    .get(index as usize)
                    .copied()
                    .ok_or(PortableTypeError::InvalidExternalNominalBinding)
            };
            let layout = match &binding.layout {
                PortableExternalNominalLayout::Enum(variants) => ExternalNominalLayout::Enum(
                    variants
                        .iter()
                        .map(|variant| {
                            Ok(ExternalEnumVariantLayout {
                                name: variant.name.clone(),
                                payload: variant
                                    .payload
                                    .iter()
                                    .copied()
                                    .map(restored_id)
                                    .collect::<Result<_, _>>()?,
                            })
                        })
                        .collect::<Result<_, PortableTypeError>>()?,
                ),
                PortableExternalNominalLayout::Struct(fields) => ExternalNominalLayout::Struct(
                    fields
                        .iter()
                        .map(|field| {
                            Ok(ExternalStructFieldLayout {
                                name: field.name.clone(),
                                ty: restored_id(field.ty)?,
                            })
                        })
                        .collect::<Result<_, PortableTypeError>>()?,
                ),
            };
            store
                .bind_external_nominal(binding.key.clone(), id, layout)
                .map_err(|_| PortableTypeError::InvalidExternalNominalBinding)?;
        }
        let mut seen_source_layouts = HashSet::new();
        for layout in source_nominal_layouts {
            if !seen_source_layouts.insert(layout.type_index) {
                return Err(PortableTypeError::InvalidSourceNominalLayout);
            }
            let id = remap
                .get(layout.type_index as usize)
                .copied()
                .ok_or(PortableTypeError::InvalidSourceNominalLayout)?;
            let fields = layout
                .fields
                .iter()
                .map(|field| {
                    let ty = remap
                        .get(field.ty as usize)
                        .copied()
                        .ok_or(PortableTypeError::InvalidSourceNominalLayout)?;
                    Ok(ExternalStructFieldLayout {
                        name: field.name.clone(),
                        ty,
                    })
                })
                .collect::<Result<Vec<_>, PortableTypeError>>()?;
            store
                .bind_source_nominal_layout(id, layout.declaration, fields)
                .map_err(|_| PortableTypeError::InvalidSourceNominalLayout)?;
        }
        Ok((store, remap))
    }

    pub(crate) fn remap_portable_id(
        id: TypeId,
        remap: &[TypeId],
        expected_arena: u64,
    ) -> Result<TypeId, PortableTypeError> {
        if id.arena != expected_arena {
            return Err(PortableTypeError::InvalidPortableId);
        }
        remap
            .get(id.index as usize)
            .copied()
            .ok_or(PortableTypeError::InvalidChildIndex)
    }

    pub(crate) fn portable_id_valid(id: TypeId, arena: u64, type_count: usize) -> bool {
        id.arena == arena && (id.index as usize) < type_count
    }

    pub(crate) fn arena_id(&self) -> u64 {
        self.arena
    }

    fn portable_kind(&self, kind: &TypeKind) -> Result<PortableTypeKind, PortableTypeError> {
        let index = |id: TypeId| -> Result<u32, PortableTypeError> {
            self.validate(id).map_err(PortableTypeError::TypeStore)?;
            Ok(id.index)
        };
        Ok(match kind {
            TypeKind::Builtin(builtin) => PortableTypeKind::Builtin(*builtin),
            TypeKind::Variable(variable) => PortableTypeKind::Variable(*variable),
            TypeKind::Nominal {
                declaration,
                arguments,
            } => PortableTypeKind::Nominal {
                declaration: *declaration,
                arguments: arguments
                    .iter()
                    .copied()
                    .map(index)
                    .collect::<Result<_, _>>()?,
            },
            TypeKind::Interface(declaration) => PortableTypeKind::Interface(*declaration),
            TypeKind::Array(element) => PortableTypeKind::Array(index(*element)?),
            TypeKind::Pointer(element) => PortableTypeKind::Pointer(index(*element)?),
            TypeKind::Optional(element) => PortableTypeKind::Optional(index(*element)?),
            TypeKind::Task(element) => PortableTypeKind::Task(index(*element)?),
            TypeKind::Union(members) => PortableTypeKind::Union(
                members
                    .iter()
                    .copied()
                    .map(index)
                    .collect::<Result<_, _>>()?,
            ),
            TypeKind::Function { parameters, result } => PortableTypeKind::Function {
                parameters: parameters
                    .iter()
                    .copied()
                    .map(index)
                    .collect::<Result<_, _>>()?,
                result: index(*result)?,
            },
        })
    }

    pub fn is_empty(&self) -> bool {
        self.types.is_empty()
    }

    /// Whether `candidate` occurs strictly below `root` in the interned type
    /// constructor graph. This supports termination checks for generic layout
    /// recursion whose instantiated argument becomes structurally smaller.
    pub fn contains_nested_type(
        &self,
        root: TypeId,
        candidate: TypeId,
    ) -> Result<bool, TypeStoreError> {
        self.validate(root)?;
        self.validate(candidate)?;
        let mut pending = Vec::new();
        self.types[root.index as usize].for_each_child(|child| {
            pending.push(child);
            Ok(())
        })?;
        let mut visited = std::collections::HashSet::<u32>::new();
        while let Some(current) = pending.pop() {
            if current == candidate {
                return Ok(true);
            }
            if visited.insert(current.index) {
                self.types[current.index as usize].for_each_child(|child| {
                    pending.push(child);
                    Ok(())
                })?;
            }
        }
        Ok(false)
    }

    fn validate(&self, id: TypeId) -> Result<(), TypeStoreError> {
        if id.arena != self.arena || id.index as usize >= self.types.len() {
            Err(TypeStoreError::ForeignTypeId)
        } else {
            Ok(())
        }
    }
}

fn restore_portable_kind(
    kind: &PortableTypeKind,
    remap: &[TypeId],
) -> Result<TypeKind, PortableTypeError> {
    let type_id = |index: u32| {
        remap
            .get(index as usize)
            .copied()
            .ok_or(PortableTypeError::InvalidChildIndex)
    };
    Ok(match kind {
        PortableTypeKind::Builtin(builtin) => TypeKind::Builtin(*builtin),
        PortableTypeKind::Variable(variable) => TypeKind::Variable(*variable),
        PortableTypeKind::Nominal {
            declaration,
            arguments,
        } => TypeKind::Nominal {
            declaration: *declaration,
            arguments: arguments
                .iter()
                .copied()
                .map(type_id)
                .collect::<Result<_, _>>()?,
        },
        PortableTypeKind::Interface(declaration) => TypeKind::Interface(*declaration),
        PortableTypeKind::Array(element) => TypeKind::Array(type_id(*element)?),
        PortableTypeKind::Pointer(element) => TypeKind::Pointer(type_id(*element)?),
        PortableTypeKind::Optional(element) => TypeKind::Optional(type_id(*element)?),
        PortableTypeKind::Task(element) => TypeKind::Task(type_id(*element)?),
        PortableTypeKind::Union(members) => TypeKind::Union(
            members
                .iter()
                .copied()
                .map(type_id)
                .collect::<Result<_, _>>()?,
        ),
        PortableTypeKind::Function { parameters, result } => TypeKind::Function {
            parameters: parameters
                .iter()
                .copied()
                .map(type_id)
                .collect::<Result<_, _>>()?,
            result: type_id(*result)?,
        },
    })
}

impl TypeKind {
    fn for_each_child(
        &self,
        mut validate: impl FnMut(TypeId) -> Result<(), TypeStoreError>,
    ) -> Result<(), TypeStoreError> {
        match self {
            Self::Builtin(_) | Self::Variable(_) | Self::Interface(_) => Ok(()),
            Self::Nominal { arguments, .. } | Self::Union(arguments) => {
                arguments.iter().try_for_each(|child| validate(*child))
            }
            Self::Array(element)
            | Self::Pointer(element)
            | Self::Optional(element)
            | Self::Task(element) => validate(*element),
            Self::Function { parameters, result } => {
                parameters.iter().try_for_each(|child| validate(*child))?;
                validate(*result)
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::module_graph::ModuleId;

    #[test]
    fn interns_equal_structural_types_once() {
        crate::isolate_test!(
            interns_equal_structural_types_once,
            __isolated_body_interns_equal_structural_types_once
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_interns_equal_structural_types_once() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let first = types.intern(TypeKind::Array(int)).unwrap();
        let second = types.intern(TypeKind::Array(int)).unwrap();

        assert_eq!(first, second);
        assert_eq!(types.len(), 2);
    }

    #[test]
    fn portable_type_graph_round_trips_into_a_fresh_arena() {
        crate::isolate_test!(
            portable_type_graph_round_trips_into_a_fresh_arena,
            __isolated_body_portable_type_graph_round_trips_into_a_fresh_arena
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_portable_type_graph_round_trips_into_a_fresh_arena() {
        let mut original = TypeStore::new().unwrap();
        let integer = original
            .intern(TypeKind::Builtin(BuiltinType::Int))
            .unwrap();
        let array = original.intern(TypeKind::Array(integer)).unwrap();
        let task = original.intern(TypeKind::Task(array)).unwrap();
        let portable = original.portable_types().unwrap();
        let encoded = serde_json::to_vec(&portable).unwrap();
        let decoded: Vec<PortableTypeKind> = serde_json::from_slice(&encoded).unwrap();

        let (restored, remap) = TypeStore::from_portable_types(&decoded).unwrap();

        assert_eq!(
            restored.get(remap[0]).unwrap(),
            &TypeKind::Builtin(BuiltinType::Int)
        );
        assert_eq!(restored.get(remap[1]).unwrap(), &TypeKind::Array(remap[0]));
        assert_eq!(restored.get(remap[2]).unwrap(), &TypeKind::Task(remap[1]));
        assert_ne!(integer, remap[0]);
        assert_ne!(array, remap[1]);
        assert_ne!(task, remap[2]);
    }

    #[test]
    fn portable_external_nominal_bindings_rebind_to_fresh_type_ids() {
        crate::isolate_test!(
            portable_external_nominal_bindings_rebind_to_fresh_type_ids,
            __isolated_body_portable_external_nominal_bindings_rebind_to_fresh_type_ids
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_portable_external_nominal_bindings_rebind_to_fresh_type_ids() {
        let key = ExternalNominalType {
            module: "std.jsonValue".to_owned(),
            name: "JsonValue".to_owned(),
        };
        let declaration = DeclarationId {
            module: ModuleId::from_index(2),
            item_index: 1,
        };
        let mut original = TypeStore::new().unwrap();
        let integer = original
            .intern(TypeKind::Builtin(BuiltinType::Int))
            .unwrap();
        let json_value = original
            .intern(TypeKind::Nominal {
                declaration,
                arguments: Vec::new(),
            })
            .unwrap();
        let json_array = original.intern(TypeKind::Array(json_value)).unwrap();
        original
            .bind_external_nominal(
                key.clone(),
                json_value,
                ExternalNominalLayout::Enum(vec![
                    ExternalEnumVariantLayout {
                        name: "Integer".to_owned(),
                        payload: vec![integer],
                    },
                    ExternalEnumVariantLayout {
                        name: "Array".to_owned(),
                        payload: vec![json_array],
                    },
                ]),
            )
            .unwrap();

        let portable_types = original.portable_types().unwrap();
        let portable_bindings = original.portable_external_nominals().unwrap();
        let (restored, remap) = TypeStore::from_portable_types_with_external_nominals(
            &portable_types,
            &portable_bindings,
        )
        .unwrap();

        assert_ne!(json_value, remap[0]);
        assert_eq!(
            restored.external_nominal_declaration(&key),
            Some(declaration)
        );
        let Some(ExternalNominalLayout::Enum(variants)) = restored.external_nominal_layout(&key)
        else {
            panic!("portable enum layout must be restored");
        };
        assert_eq!(variants[0].name, "Integer");
        assert_eq!(variants[0].payload, vec![remap[0]]);
        assert_eq!(variants[1].name, "Array");
        assert_eq!(variants[1].payload, vec![remap[2]]);
    }

    #[test]
    fn portable_external_nominal_binding_rejects_non_nominal_and_invalid_indices() {
        crate::isolate_test!(portable_external_nominal_binding_rejects_non_nominal_and_invalid_indices, __isolated_body_portable_external_nominal_binding_rejects_non_nominal_and_invalid_indices);
    }

    #[allow(dead_code)]
    fn __isolated_body_portable_external_nominal_binding_rejects_non_nominal_and_invalid_indices() {
        let key = ExternalNominalType {
            module: "std.jsonValue".to_owned(),
            name: "JsonValue".to_owned(),
        };
        let non_nominal = [PortableTypeKind::Builtin(BuiltinType::Int)];
        assert!(matches!(
            TypeStore::from_portable_types_with_external_nominals(
                &non_nominal,
                &[PortableExternalNominalBinding {
                    key: key.clone(),
                    type_index: 0,
                    layout: PortableExternalNominalLayout::Enum(Vec::new()),
                }]
            ),
            Err(PortableTypeError::InvalidExternalNominalBinding)
        ));
        assert!(matches!(
            TypeStore::from_portable_types_with_external_nominals(
                &[],
                &[PortableExternalNominalBinding {
                    key,
                    type_index: 4,
                    layout: PortableExternalNominalLayout::Enum(Vec::new()),
                }]
            ),
            Err(PortableTypeError::InvalidExternalNominalBinding)
        ));
    }

    #[test]
    fn portable_type_graph_rejects_forward_or_out_of_range_references() {
        crate::isolate_test!(
            portable_type_graph_rejects_forward_or_out_of_range_references,
            __isolated_body_portable_type_graph_rejects_forward_or_out_of_range_references
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_portable_type_graph_rejects_forward_or_out_of_range_references() {
        let malformed = [PortableTypeKind::Array(0)];
        assert!(matches!(
            TypeStore::from_portable_types(&malformed),
            Err(PortableTypeError::InvalidChildIndex)
        ));
    }

    #[test]
    fn keeps_distinct_nominal_declarations_distinct() {
        crate::isolate_test!(
            keeps_distinct_nominal_declarations_distinct,
            __isolated_body_keeps_distinct_nominal_declarations_distinct
        );
    }

    #[test]
    fn source_nominal_layout_is_bound_to_its_checked_instantiation() {
        crate::isolate_test!(
            source_nominal_layout_is_bound_to_its_checked_instantiation,
            __isolated_body_source_nominal_layout_is_bound_to_its_checked_instantiation
        );
    }

    #[test]
    fn source_and_external_nominal_layout_conflicts_are_order_independent() {
        crate::isolate_test!(
            source_and_external_nominal_layout_conflicts_are_order_independent,
            __isolated_body_source_and_external_nominal_layout_conflicts_are_order_independent
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_source_and_external_nominal_layout_conflicts_are_order_independent() {
        fn fixture() -> (TypeStore, TypeId, DeclarationId, TypeId, TypeId) {
            let mut types = TypeStore::new().unwrap();
            let integer = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
            let boolean = types.intern(TypeKind::Builtin(BuiltinType::Bool)).unwrap();
            let declaration = DeclarationId {
                module: ModuleId::from_index(8),
                item_index: 2,
            };
            let record = types
                .intern(TypeKind::Nominal {
                    declaration,
                    arguments: Vec::new(),
                })
                .unwrap();
            (types, record, declaration, integer, boolean)
        }

        let source_field = |ty| ExternalStructFieldLayout {
            name: "value".to_owned(),
            ty,
        };
        let (mut source_first, record, declaration, integer, boolean) = fixture();
        source_first
            .bind_source_nominal_layout(record, declaration, vec![source_field(integer)])
            .unwrap();
        assert_eq!(
            source_first.bind_external_nominal(
                ExternalNominalType {
                    module: "test.sourceFirst".to_owned(),
                    name: "Record".to_owned(),
                },
                record,
                ExternalNominalLayout::Struct(vec![source_field(boolean)]),
            ),
            Err(TypeStoreError::ConflictingExternalNominalBinding)
        );

        let (mut external_first, record, declaration, integer, boolean) = fixture();
        external_first
            .bind_external_nominal(
                ExternalNominalType {
                    module: "test.externalFirst".to_owned(),
                    name: "Record".to_owned(),
                },
                record,
                ExternalNominalLayout::Struct(vec![source_field(boolean)]),
            )
            .unwrap();
        assert_eq!(
            external_first.bind_source_nominal_layout(
                record,
                declaration,
                vec![source_field(integer)],
            ),
            Err(TypeStoreError::ConflictingSourceNominalLayout)
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_source_nominal_layout_is_bound_to_its_checked_instantiation() {
        let mut types = TypeStore::new().unwrap();
        let integer = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let declaration = DeclarationId {
            module: ModuleId::from_index(3),
            item_index: 7,
        };
        let record = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: Vec::new(),
            })
            .unwrap();
        let fields = vec![ExternalStructFieldLayout {
            name: "value".to_owned(),
            ty: integer,
        }];

        types
            .bind_source_nominal_layout(record, declaration, fields.clone())
            .unwrap();
        assert!(types.source_nominal_layouts().any(
            |(actual, actual_declaration, actual_fields)| {
                actual == record
                    && actual_declaration == declaration
                    && actual_fields == fields.as_slice()
            }
        ));
        let boolean = types.intern(TypeKind::Builtin(BuiltinType::Bool)).unwrap();
        assert_eq!(
            types.bind_source_nominal_layout(
                record,
                declaration,
                vec![ExternalStructFieldLayout {
                    name: "value".to_owned(),
                    ty: boolean,
                }],
            ),
            Err(TypeStoreError::ConflictingSourceNominalLayout)
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_keeps_distinct_nominal_declarations_distinct() {
        let mut types = TypeStore::new().unwrap();
        let left = types
            .intern(TypeKind::Nominal {
                declaration: DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
                arguments: Vec::new(),
            })
            .unwrap();
        let right = types
            .intern(TypeKind::Nominal {
                declaration: DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 1,
                },
                arguments: Vec::new(),
            })
            .unwrap();

        assert_ne!(left, right);
    }

    #[test]
    fn keeps_same_spelled_parameters_from_different_declarations_distinct() {
        crate::isolate_test!(
            keeps_same_spelled_parameters_from_different_declarations_distinct,
            __isolated_body_keeps_same_spelled_parameters_from_different_declarations_distinct
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_keeps_same_spelled_parameters_from_different_declarations_distinct() {
        let mut types = TypeStore::new().unwrap();
        let first = types
            .intern(TypeKind::Variable(TypeVariableId::new(
                DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
                0,
            )))
            .unwrap();
        let second = types
            .intern(TypeKind::Variable(TypeVariableId::new(
                DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 1,
                },
                0,
            )))
            .unwrap();

        assert_ne!(first, second);
    }

    #[test]
    fn rejects_type_ids_owned_by_another_store() {
        crate::isolate_test!(
            rejects_type_ids_owned_by_another_store,
            __isolated_body_rejects_type_ids_owned_by_another_store
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_rejects_type_ids_owned_by_another_store() {
        let mut first = TypeStore::new().unwrap();
        let foreign = first
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let mut second = TypeStore::new().unwrap();

        assert_eq!(second.get(foreign), Err(TypeStoreError::ForeignTypeId));
        assert_eq!(
            second.intern(TypeKind::Array(foreign)),
            Err(TypeStoreError::ForeignTypeId)
        );
    }
}
