//! Checked nominal layouts for the Rust native execution frame.
//!
//! Layouts are derived from registered checked type declarations and CFG
//! constructors. They describe value words, nested records, and root-bearing
//! positions without inspecting runtime data.

use crate::cfg_ir::{CfgInstructionKind, TypedCfgProgram};
use crate::semantic::DeclarationId;
use crate::types::{BuiltinType, ExternalNominalLayout, TypeId, TypeKind, TypeStore};
use std::collections::{HashMap, HashSet};

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum NativeFrameWordKind {
    Scalar,
    Reference,
    TaggedHeader,
    TaggedPayload,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum NativeFrameValueShape {
    Scalar,
    Reference,
    Tagged,
    Record(TypeId),
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub(crate) struct NativeFrameFieldLayout {
    pub(crate) name: String,
    pub(crate) index: usize,
    pub(crate) type_id: TypeId,
    pub(crate) offset_words: u32,
    pub(crate) width_words: u32,
    pub(crate) shape: NativeFrameValueShape,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub(crate) struct NativeRecordFrameLayout {
    pub(crate) type_id: TypeId,
    pub(crate) declaration: DeclarationId,
    pub(crate) fields: Box<[NativeFrameFieldLayout]>,
    pub(crate) word_kinds: Box<[NativeFrameWordKind]>,
    /// Checked source type for each flattened storage word. Compound values
    /// repeat their source type for every ABI word; consumers must still use
    /// `word_kinds` to decide whether a word is scalar, a root, or tagged.
    pub(crate) word_types: Box<[TypeId]>,
    pub(crate) reference_word_offsets: Box<[u32]>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub(crate) enum NativeFrameLayoutError {
    MissingConstructorResult,
    NonNominalConstructor,
    ConstructorDeclarationMismatch,
    InvalidExternalNominalLayout,
    InvalidFieldOrder,
    ConflictingRecordShape,
    ByValueRecursiveRecord,
    LayoutTooLarge,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub(crate) struct NativeFrameLayoutRegistry {
    records: HashMap<TypeId, NativeRecordFrameLayout>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
struct RecordSchema {
    declaration: DeclarationId,
    fields: Vec<(String, TypeId)>,
}

impl NativeFrameLayoutRegistry {
    pub(crate) fn from_program(program: &TypedCfgProgram) -> Result<Self, NativeFrameLayoutError> {
        let mut schemas = HashMap::<TypeId, RecordSchema>::new();
        add_source_record_schemas(program.types(), &mut schemas)?;
        add_external_record_schemas(program.types(), &mut schemas)?;
        for module in program.modules.iter() {
            for function in module.functions.iter().chain(&module.closures) {
                for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
                    let CfgInstructionKind::MakeStruct {
                        declaration,
                        fields,
                    } = &instruction.kind
                    else {
                        continue;
                    };
                    let result = instruction
                        .result
                        .ok_or(NativeFrameLayoutError::MissingConstructorResult)?;
                    let TypeKind::Nominal {
                        declaration: result_declaration,
                        ..
                    } = program
                        .types()
                        .get(result.ty)
                        .map_err(|_| NativeFrameLayoutError::NonNominalConstructor)?
                    else {
                        return Err(NativeFrameLayoutError::NonNominalConstructor);
                    };
                    if result_declaration != declaration {
                        return Err(NativeFrameLayoutError::ConstructorDeclarationMismatch);
                    }
                    let mut ordered = fields
                        .iter()
                        .map(|(name, index, value)| (name.clone(), *index, value.ty))
                        .collect::<Vec<_>>();
                    ordered.sort_unstable_by_key(|(_, index, _)| *index);
                    if ordered
                        .iter()
                        .enumerate()
                        .any(|(expected, (_, actual, _))| expected != *actual)
                    {
                        return Err(NativeFrameLayoutError::InvalidFieldOrder);
                    }
                    let schema = RecordSchema {
                        declaration: *declaration,
                        fields: ordered
                            .into_iter()
                            .map(|(name, _, field_type)| (name, field_type))
                            .collect(),
                    };
                    if let Some(existing) = schemas.get(&result.ty) {
                        if existing.declaration != schema.declaration
                            || existing.fields.len() != schema.fields.len()
                            || existing.fields.iter().zip(&schema.fields).any(|((expected_name, expected_type), (actual_name, actual_type))| {
                                expected_name != actual_name || (expected_type != actual_type
                                    && !matches!(program.types().get(*expected_type), Ok(TypeKind::Builtin(BuiltinType::Any))))
                            })
                        {
                            return Err(NativeFrameLayoutError::ConflictingRecordShape);
                        }
                    } else {
                        schemas.insert(result.ty, schema);
                    }
                }
            }
        }

        Self::from_schemas(program.types(), schemas)
    }

    fn from_schemas(
        types: &TypeStore,
        schemas: HashMap<TypeId, RecordSchema>,
    ) -> Result<Self, NativeFrameLayoutError> {
        let mut registry = Self::default();
        let mut active = HashSet::new();
        for type_id in schemas.keys().copied() {
            registry.build_record(type_id, types, &schemas, &mut active)?;
        }
        Ok(registry)
    }

    fn build_record(
        &mut self,
        type_id: TypeId,
        types: &TypeStore,
        schemas: &HashMap<TypeId, RecordSchema>,
        active: &mut HashSet<TypeId>,
    ) -> Result<(), NativeFrameLayoutError> {
        if self.records.contains_key(&type_id) {
            return Ok(());
        }
        if !active.insert(type_id) {
            return Err(NativeFrameLayoutError::ByValueRecursiveRecord);
        }
        let schema = schemas
            .get(&type_id)
            .ok_or(NativeFrameLayoutError::NonNominalConstructor)?;
        let mut fields = Vec::with_capacity(schema.fields.len());
        let mut word_kinds = Vec::new();
        let mut word_types = Vec::new();
        for (index, (name, field_type)) in schema.fields.iter().enumerate() {
            let shape = self.value_shape(*field_type, types, schemas, active)?;
            let offset_words = u32::try_from(word_kinds.len())
                .map_err(|_| NativeFrameLayoutError::LayoutTooLarge)?;
            self.append_word_kinds(shape, types, schemas, active, &mut word_kinds)?;
            Self::append_word_types(shape, *field_type, &self.records, &mut word_types)?;
            let width_words = u32::try_from(word_kinds.len())
                .ok()
                .and_then(|end| end.checked_sub(offset_words))
                .ok_or(NativeFrameLayoutError::LayoutTooLarge)?;
            fields.push(NativeFrameFieldLayout {
                name: name.clone(),
                index,
                type_id: *field_type,
                offset_words,
                width_words,
                shape,
            });
        }
        active.remove(&type_id);
        let reference_word_offsets = word_kinds
            .iter()
            .enumerate()
            .filter_map(|(index, kind)| {
                (*kind == NativeFrameWordKind::Reference)
                    .then(|| u32::try_from(index).ok())
                    .flatten()
            })
            .collect::<Vec<_>>()
            .into_boxed_slice();
        self.records.insert(
            type_id,
            NativeRecordFrameLayout {
                type_id,
                declaration: schema.declaration,
                fields: fields.into_boxed_slice(),
                word_kinds: word_kinds.into_boxed_slice(),
                word_types: word_types.into_boxed_slice(),
                reference_word_offsets,
            },
        );
        Ok(())
    }

    fn value_shape(
        &mut self,
        type_id: TypeId,
        types: &TypeStore,
        schemas: &HashMap<TypeId, RecordSchema>,
        active: &mut HashSet<TypeId>,
    ) -> Result<NativeFrameValueShape, NativeFrameLayoutError> {
        let kind = types
            .get(type_id)
            .map_err(|_| NativeFrameLayoutError::NonNominalConstructor)?;
        Ok(match kind {
            TypeKind::Builtin(BuiltinType::Int | BuiltinType::Float | BuiltinType::Bool) => {
                NativeFrameValueShape::Scalar
            }
            TypeKind::Builtin(BuiltinType::String | BuiltinType::Bytes) | TypeKind::Array(_) => {
                NativeFrameValueShape::Reference
            }
            TypeKind::Nominal { .. } if schemas.contains_key(&type_id) => {
                self.build_record(type_id, types, schemas, active)?;
                NativeFrameValueShape::Record(type_id)
            }
            TypeKind::Builtin(_)
            | TypeKind::Interface(_)
            | TypeKind::Variable(_)
            | TypeKind::Nominal { .. }
            | TypeKind::Optional(_)
            | TypeKind::Union(_)
            | TypeKind::Function { .. }
            | TypeKind::Pointer(_)
            | TypeKind::Task(_) => NativeFrameValueShape::Tagged,
        })
    }

    fn append_word_kinds(
        &mut self,
        shape: NativeFrameValueShape,
        types: &TypeStore,
        schemas: &HashMap<TypeId, RecordSchema>,
        active: &mut HashSet<TypeId>,
        words: &mut Vec<NativeFrameWordKind>,
    ) -> Result<(), NativeFrameLayoutError> {
        match shape {
            NativeFrameValueShape::Scalar => words.push(NativeFrameWordKind::Scalar),
            NativeFrameValueShape::Reference => words.push(NativeFrameWordKind::Reference),
            NativeFrameValueShape::Tagged => {
                words.push(NativeFrameWordKind::TaggedHeader);
                words.push(NativeFrameWordKind::TaggedPayload);
            }
            NativeFrameValueShape::Record(type_id) => {
                let schema = schemas
                    .get(&type_id)
                    .ok_or(NativeFrameLayoutError::NonNominalConstructor)?;
                if !active.insert(type_id) {
                    return Err(NativeFrameLayoutError::ByValueRecursiveRecord);
                }
                for (_, field_type) in &schema.fields {
                    let nested = self.value_shape(*field_type, types, schemas, active)?;
                    self.append_word_kinds(nested, types, schemas, active, words)?;
                }
                active.remove(&type_id);
            }
        }
        if words.len() > u32::MAX as usize {
            return Err(NativeFrameLayoutError::LayoutTooLarge);
        }
        Ok(())
    }

    fn append_word_types(
        shape: NativeFrameValueShape,
        type_id: TypeId,
        records: &HashMap<TypeId, NativeRecordFrameLayout>,
        words: &mut Vec<TypeId>,
    ) -> Result<(), NativeFrameLayoutError> {
        match shape {
            NativeFrameValueShape::Scalar | NativeFrameValueShape::Reference => {
                words.push(type_id);
            }
            NativeFrameValueShape::Tagged => {
                words.extend([type_id, type_id]);
            }
            NativeFrameValueShape::Record(nested_type) => {
                let nested = records
                    .get(&nested_type)
                    .ok_or(NativeFrameLayoutError::NonNominalConstructor)?;
                for field in nested.fields.iter() {
                    Self::append_word_types(field.shape, field.type_id, records, words)?;
                }
            }
        }
        Ok(())
    }

    pub(crate) fn record(&self, type_id: TypeId) -> Option<&NativeRecordFrameLayout> {
        self.records.get(&type_id)
    }

    pub(crate) fn is_scalar_record(&self, type_id: TypeId) -> bool {
        self.record(type_id).is_some_and(|layout| {
            !layout.word_kinds.is_empty()
                && layout
                    .word_kinds
                    .iter()
                    .all(|kind| *kind == NativeFrameWordKind::Scalar)
        })
    }

    pub(crate) fn scalar_word_types(&self, type_id: TypeId) -> Option<&[TypeId]> {
        let layout = self.record(type_id)?;
        (!layout.word_kinds.is_empty()
            && layout.word_types.len() == layout.word_kinds.len()
            && layout
                .word_kinds
                .iter()
                .all(|kind| *kind == NativeFrameWordKind::Scalar))
        .then_some(&layout.word_types)
    }

    pub(crate) fn inline_word_types(&self, type_id: TypeId) -> Option<&[TypeId]> {
        let layout = self.record(type_id)?;
        (!layout.word_kinds.is_empty()
            && layout.word_types.len() == layout.word_kinds.len()
            && layout.word_kinds.iter().all(|kind| {
                matches!(
                    kind,
                    NativeFrameWordKind::Scalar | NativeFrameWordKind::Reference
                )
            }))
        .then_some(&layout.word_types)
    }

    pub(crate) fn is_inline_word_record(&self, type_id: TypeId) -> bool {
        self.inline_word_types(type_id).is_some()
    }

    pub(crate) fn is_flat_inline_record(&self, type_id: TypeId) -> bool {
        self.record(type_id).is_some_and(|layout| {
            !layout.word_kinds.is_empty()
                && layout.fields.iter().all(|field| {
                    matches!(
                        field.shape,
                        NativeFrameValueShape::Scalar | NativeFrameValueShape::Reference
                    ) && field.width_words == 1
                })
                && self.inline_word_types(type_id).is_some()
        })
    }

    /// A projection frame can retain the complete ABI value for supported
    /// tagged leaves. This is intentionally broader than
    /// `is_flat_inline_record`; each consumer separately validates the tagged
    /// word's operation and root semantics.
    pub(crate) fn is_flat_projection_frame_record(&self, type_id: TypeId) -> bool {
        self.record(type_id).is_some_and(|layout| {
            !layout.word_kinds.is_empty()
                && layout.word_types.len() == layout.word_kinds.len()
                && layout.fields.iter().all(|field| match field.shape {
                    NativeFrameValueShape::Scalar | NativeFrameValueShape::Reference => {
                        field.width_words == 1
                    }
                    NativeFrameValueShape::Tagged => field.width_words == 2,
                    NativeFrameValueShape::Record(nested_type) => {
                        self.record(nested_type).is_some_and(|nested| {
                            field.type_id == nested_type
                                && !nested.word_kinds.is_empty()
                                && field.width_words as usize == nested.word_kinds.len()
                        })
                    }
                })
        })
    }

    pub(crate) fn reference_word_offsets(&self, type_id: TypeId) -> Option<&[u32]> {
        let layout = self.record(type_id)?;
        if layout.word_types.len() != layout.word_kinds.len() {
            return None;
        }
        Some(&layout.reference_word_offsets)
    }
}

fn add_source_record_schemas(
    types: &TypeStore,
    schemas: &mut HashMap<TypeId, RecordSchema>,
) -> Result<(), NativeFrameLayoutError> {
    for (type_id, declaration, fields) in types.source_nominal_layouts() {
        let schema = RecordSchema {
            declaration,
            fields: fields
                .iter()
                .map(|field| (field.name.clone(), field.ty))
                .collect(),
        };
        if schemas
            .get(&type_id)
            .is_some_and(|existing| existing != &schema)
        {
            return Err(NativeFrameLayoutError::ConflictingRecordShape);
        }
        schemas.entry(type_id).or_insert(schema);
    }
    Ok(())
}

fn add_external_record_schemas(
    types: &TypeStore,
    schemas: &mut HashMap<TypeId, RecordSchema>,
) -> Result<(), NativeFrameLayoutError> {
    for (type_id, layout) in types.external_nominal_layouts() {
        let ExternalNominalLayout::Struct(fields) = layout else {
            continue;
        };
        let TypeKind::Nominal { declaration, .. } = types
            .get(type_id)
            .map_err(|_| NativeFrameLayoutError::InvalidExternalNominalLayout)?
        else {
            return Err(NativeFrameLayoutError::InvalidExternalNominalLayout);
        };
        let schema = RecordSchema {
            declaration: *declaration,
            fields: fields
                .iter()
                .map(|field| (field.name.clone(), field.ty))
                .collect(),
        };
        if schemas
            .get(&type_id)
            .is_some_and(|existing| existing != &schema)
        {
            return Err(NativeFrameLayoutError::ConflictingRecordShape);
        }
        schemas.entry(type_id).or_insert(schema);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::types::{ExternalNominalLayout, ExternalNominalType, ExternalStructFieldLayout};

    #[test]
    fn external_record_layout_uses_registered_field_types() {
        crate::isolate_test!(
            external_record_layout_uses_registered_field_types,
            __isolated_body_external_record_layout_uses_registered_field_types
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_external_record_layout_uses_registered_field_types() {
        let mut types = TypeStore::new().unwrap();
        let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let pointer_type = types.intern(TypeKind::Pointer(int_type)).unwrap();
        let task_type = types.intern(TypeKind::Task(int_type)).unwrap();
        let declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(4),
            item_index: 1,
        };
        let record_type = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: vec![],
            })
            .unwrap();
        types
            .bind_external_nominal(
                ExternalNominalType {
                    module: "std.httpRouter".to_owned(),
                    name: "Route".to_owned(),
                },
                record_type,
                ExternalNominalLayout::Struct(vec![
                    ExternalStructFieldLayout {
                        name: "context".to_owned(),
                        ty: pointer_type,
                    },
                    ExternalStructFieldLayout {
                        name: "completion".to_owned(),
                        ty: task_type,
                    },
                ]),
            )
            .unwrap();

        let mut schemas = HashMap::new();
        add_external_record_schemas(&types, &mut schemas).unwrap();
        let registry = NativeFrameLayoutRegistry::from_schemas(&types, schemas).unwrap();
        let layout = registry.record(record_type).unwrap();
        assert_eq!(layout.fields.len(), 2);
        assert_eq!(layout.fields[0].type_id, pointer_type);
        assert_eq!(layout.fields[0].shape, NativeFrameValueShape::Tagged);
        assert_eq!(layout.fields[1].type_id, task_type);
        assert_eq!(layout.fields[1].shape, NativeFrameValueShape::Tagged);
        assert_eq!(layout.word_kinds.len(), 4);
        assert!(registry.is_flat_projection_frame_record(record_type));
        assert!(!registry.is_flat_inline_record(record_type));
        assert_eq!(
            layout.word_kinds.as_ref(),
            [
                NativeFrameWordKind::TaggedHeader,
                NativeFrameWordKind::TaggedPayload,
                NativeFrameWordKind::TaggedHeader,
                NativeFrameWordKind::TaggedPayload,
            ]
        );
    }

    #[test]
    fn external_record_schema_conflicts_are_rejected() {
        crate::isolate_test!(
            external_record_schema_conflicts_are_rejected,
            __isolated_body_external_record_schema_conflicts_are_rejected
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_external_record_schema_conflicts_are_rejected() {
        let mut types = TypeStore::new().unwrap();
        let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let bool_type = types.intern(TypeKind::Builtin(BuiltinType::Bool)).unwrap();
        let declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(5),
            item_index: 2,
        };
        let record_type = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: vec![],
            })
            .unwrap();
        types
            .bind_external_nominal(
                ExternalNominalType {
                    module: "std.worker".to_owned(),
                    name: "Message".to_owned(),
                },
                record_type,
                ExternalNominalLayout::Struct(vec![ExternalStructFieldLayout {
                    name: "payload".to_owned(),
                    ty: int_type,
                }]),
            )
            .unwrap();

        let mut conflicting_schemas = HashMap::from([(
            record_type,
            RecordSchema {
                declaration,
                fields: vec![("payload".to_owned(), bool_type)],
            },
        )]);
        assert_eq!(
            add_external_record_schemas(&types, &mut conflicting_schemas).unwrap_err(),
            NativeFrameLayoutError::ConflictingRecordShape
        );
    }

    #[test]
    fn checked_record_layout_flattens_nested_values_and_marks_roots() {
        crate::isolate_test!(
            checked_record_layout_flattens_nested_values_and_marks_roots,
            __isolated_body_checked_record_layout_flattens_nested_values_and_marks_roots
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_record_layout_flattens_nested_values_and_marks_roots() {
        let mut types = TypeStore::new().unwrap();
        let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let bool_type = types.intern(TypeKind::Builtin(BuiltinType::Bool)).unwrap();
        let string_type = types
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let optional_int = types.intern(TypeKind::Optional(int_type)).unwrap();
        let inner_declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(1),
            item_index: 2,
        };
        let outer_declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(1),
            item_index: 3,
        };
        let scalar_declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(1),
            item_index: 4,
        };
        let inner_type = types
            .intern(TypeKind::Nominal {
                declaration: inner_declaration,
                arguments: vec![],
            })
            .unwrap();
        let outer_type = types
            .intern(TypeKind::Nominal {
                declaration: outer_declaration,
                arguments: vec![],
            })
            .unwrap();
        let scalar_type = types
            .intern(TypeKind::Nominal {
                declaration: scalar_declaration,
                arguments: vec![],
            })
            .unwrap();
        let schemas = HashMap::from([
            (
                inner_type,
                RecordSchema {
                    declaration: inner_declaration,
                    fields: vec![
                        ("id".to_owned(), int_type),
                        ("title".to_owned(), string_type),
                    ],
                },
            ),
            (
                outer_type,
                RecordSchema {
                    declaration: outer_declaration,
                    fields: vec![
                        ("enabled".to_owned(), bool_type),
                        ("inner".to_owned(), inner_type),
                        ("maybeId".to_owned(), optional_int),
                    ],
                },
            ),
            (
                scalar_type,
                RecordSchema {
                    declaration: scalar_declaration,
                    fields: vec![
                        ("count".to_owned(), int_type),
                        ("enabled".to_owned(), bool_type),
                    ],
                },
            ),
        ]);

        let registry = NativeFrameLayoutRegistry::from_schemas(&types, schemas).unwrap();
        let outer = registry.record(outer_type).unwrap();

        assert_eq!(outer.word_kinds.len(), 5);
        assert_eq!(
            outer.word_kinds.as_ref(),
            [
                NativeFrameWordKind::Scalar,
                NativeFrameWordKind::Scalar,
                NativeFrameWordKind::Reference,
                NativeFrameWordKind::TaggedHeader,
                NativeFrameWordKind::TaggedPayload,
            ]
        );
        assert_eq!(
            outer.word_types.as_ref(),
            [bool_type, int_type, string_type, optional_int, optional_int,]
        );
        assert_eq!(
            registry.scalar_word_types(scalar_type),
            Some([int_type, bool_type].as_slice())
        );
        assert!(registry.scalar_word_types(outer_type).is_none());
        assert!(!registry.is_flat_projection_frame_record(outer_type));
        assert!(registry.is_flat_projection_frame_record(scalar_type));
        assert_eq!(
            registry.reference_word_offsets(inner_type),
            Some([1].as_slice())
        );
        assert_eq!(
            registry.reference_word_offsets(scalar_type),
            Some([].as_slice())
        );
        assert_eq!(outer.fields[0].offset_words, 0);
        assert_eq!(outer.fields[0].width_words, 1);
        assert_eq!(outer.fields[1].offset_words, 1);
        assert_eq!(outer.fields[1].width_words, 2);
        assert_eq!(
            outer.fields[1].shape,
            NativeFrameValueShape::Record(inner_type)
        );
        assert_eq!(outer.fields[2].offset_words, 3);
        assert_eq!(outer.fields[2].width_words, 2);
        assert_eq!(outer.fields[2].shape, NativeFrameValueShape::Tagged);
    }

    #[test]
    fn checked_record_layout_rejects_recursive_inline_records() {
        crate::isolate_test!(
            checked_record_layout_rejects_recursive_inline_records,
            __isolated_body_checked_record_layout_rejects_recursive_inline_records
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_record_layout_rejects_recursive_inline_records() {
        let mut types = TypeStore::new().unwrap();
        let declaration = DeclarationId {
            module: crate::module_graph::ModuleId::from_index(2),
            item_index: 4,
        };
        let type_id = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: vec![],
            })
            .unwrap();
        let schemas = HashMap::from([(
            type_id,
            RecordSchema {
                declaration,
                fields: vec![("next".to_owned(), type_id)],
            },
        )]);

        assert_eq!(
            NativeFrameLayoutRegistry::from_schemas(&types, schemas).unwrap_err(),
            NativeFrameLayoutError::ByValueRecursiveRecord
        );
    }
}
