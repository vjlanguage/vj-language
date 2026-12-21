//! Semantic properties derived from the canonical type graph.
//!
//! These checks are shared by body analysis and later lowering passes so an
//! operation is accepted only when every component type satisfies its rules.

use crate::type_definitions::{TypeDefinitionError, TypeDefinitionTable};
use crate::types::{BuiltinType, TypeId, TypeKind, TypeStore};
use std::collections::{HashMap, HashSet};

/// Whether structural value equality is defined for a type.
///
/// Dynamic arrays, functions, `any`, and `object` are intentionally excluded:
/// their equality semantics require runtime representation decisions that are
/// not selected yet. Pointers use identity equality. Nominal values are
/// comparable when all stored fields or enum payloads are comparable.
pub fn is_equality_comparable(
    ty: TypeId,
    definitions: &TypeDefinitionTable<'_>,
    types: &mut TypeStore,
) -> Result<bool, TypeDefinitionError> {
    let mut active = HashSet::new();
    let mut memo = HashMap::new();
    equality_comparable(ty, definitions, types, &mut active, &mut memo)
}

fn equality_comparable(
    ty: TypeId,
    definitions: &TypeDefinitionTable<'_>,
    types: &mut TypeStore,
    active: &mut HashSet<TypeId>,
    memo: &mut HashMap<TypeId, bool>,
) -> Result<bool, TypeDefinitionError> {
    if let Some(comparable) = memo.get(&ty) {
        return Ok(*comparable);
    }
    if !active.insert(ty) {
        // Inline recursive types are rejected before this property query.
        return Ok(false);
    }

    let kind = types.get(ty)?.clone();
    let comparable = match kind {
        TypeKind::Builtin(BuiltinType::Null) => true,
        TypeKind::Builtin(
            BuiltinType::Bool
            | BuiltinType::Int
            | BuiltinType::Float
            | BuiltinType::String
            | BuiltinType::Bytes,
        )
        | TypeKind::Pointer(_) => true,
        TypeKind::Optional(inner) => equality_comparable(inner, definitions, types, active, memo)?,
        TypeKind::Union(members) => {
            let mut comparable = true;
            for member in members {
                comparable &= equality_comparable(member, definitions, types, active, memo)?;
            }
            comparable
        }
        TypeKind::Nominal { .. } => {
            let fields = definitions.nominal_fields(ty, types)?;
            let mut comparable = true;
            for (field, _) in fields {
                comparable &= equality_comparable(field, definitions, types, active, memo)?;
            }
            comparable
        }
        TypeKind::Builtin(BuiltinType::Void | BuiltinType::Any | BuiltinType::Object)
        | TypeKind::Variable(_)
        | TypeKind::Array(_)
        | TypeKind::Task(_)
        | TypeKind::Interface(_)
        | TypeKind::Function { .. } => false,
    };

    active.remove(&ty);
    memo.insert(ty, comparable);
    Ok(comparable)
}
