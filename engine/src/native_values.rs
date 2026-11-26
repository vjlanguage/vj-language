//! Session-scoped handles for Rust runtime values used by generated code.
//!
//! The ABI exposes only an arena identity and a generational slot. Runtime
//! values remain owned by this table and are never represented by Rust
//! pointers or enum layout in generated code. Activation root maps and scoped
//! helper-root snapshots select live slots at native safepoints.
#![allow(dead_code)] // Generated dynamic-value lowering is still incomplete.

use crate::execution::RuntimeValue;
use crate::native_abi::{VJ_VALUE_HEAP_HANDLE, VjValue};
use bytes::Bytes;
use std::collections::{HashMap, HashSet};
use std::sync::Arc;
use std::sync::atomic::{AtomicU32, Ordering};

pub(crate) const MAX_NATIVE_INT_ARRAY_LENGTH: usize = 4096;
const MAX_NATIVE_ARRAYS_PER_SESSION: usize = 65_536;
const MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION: usize = 262_144;
const MAX_NATIVE_BYTES_PER_SESSION: usize = 65_536;
const MAX_NATIVE_BYTE_PAYLOADS_PER_SESSION: usize = 67_108_864;
pub(crate) const MAX_NATIVE_STRUCT_FIELDS: usize = 64;
const MAX_NATIVE_STRUCTS_PER_SESSION: usize = 65_536;
const MAX_NATIVE_STRUCT_FIELDS_PER_SESSION: usize = 262_144;
const MAX_NATIVE_ENUMS_PER_SESSION: usize = 65_536;
const MAX_NATIVE_ENUM_PAYLOADS_PER_SESSION: usize = 262_144;
const NATIVE_VALUE_SWEEP_INTERVAL: usize = 1_024;

static NEXT_NATIVE_VALUE_ARENA: AtomicU32 = AtomicU32::new(1);

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum NativeValueError {
    ArenaIdExhausted,
    SlotIdExhausted,
    InvalidTag,
    ForeignArena,
    StaleOrInvalidHandle,
    CapacityExceeded,
    InvalidValue,
    InvalidIndex,
}

struct Slot {
    generation: u32,
    value: Option<RuntimeValue>,
    retired: bool,
}

#[derive(Clone, Debug, Eq, Hash, PartialEq)]
enum NominalStructFieldKey {
    Integer(i64),
    Boolean(bool),
    String(Arc<str>),
    Function(crate::semantic::DeclarationId),
}

#[derive(Clone, Debug, Eq, Hash, PartialEq)]
struct NominalStructKey {
    declaration: crate::semantic::DeclarationId,
    type_arguments: Vec<crate::types::TypeId>,
    fields: Vec<(String, NominalStructFieldKey)>,
}

/// Owns dynamic Rust values referenced by one native execution session.
///
/// Handles are capabilities: they may only be decoded by the arena that
/// created them. Live slots remain owned while published in native root maps;
/// safepoint collection reclaims slots absent from the complete root snapshot.
pub(crate) struct NativeValueStore {
    arena: u32,
    slots: Vec<Slot>,
    free: Vec<u32>,
    live: usize,
    allocations_since_sweep: usize,
    interned_strings: HashMap<Arc<str>, VjValue>,
    nominal_structs: HashMap<NominalStructKey, VjValue>,
    array_count: usize,
    array_element_count: usize,
    byte_payload_count: usize,
    byte_payload_bytes: usize,
    struct_count: usize,
    struct_field_count: usize,
    enum_count: usize,
    enum_payload_count: usize,
}

impl NativeValueStore {
    pub(crate) fn new() -> Result<Self, NativeValueError> {
        let arena = NEXT_NATIVE_VALUE_ARENA
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| NativeValueError::ArenaIdExhausted)?;
        Ok(Self {
            arena,
            slots: Vec::new(),
            free: Vec::new(),
            live: 0,
            allocations_since_sweep: 0,
            interned_strings: HashMap::new(),
            nominal_structs: HashMap::new(),
            array_count: 0,
            array_element_count: 0,
            byte_payload_count: 0,
            byte_payload_bytes: 0,
            struct_count: 0,
            struct_field_count: 0,
            enum_count: 0,
            enum_payload_count: 0,
        })
    }

    pub(crate) fn arena_id(&self) -> u32 {
        self.arena
    }

    /// Intern an immutable source literal for the lifetime of the execution
    /// owner. The pool is bounded by the program's distinct literal set.
    pub(crate) fn intern_string(&mut self, value: Arc<str>) -> Result<VjValue, NativeValueError> {
        if let Some(handle) = self.interned_strings.get(&value).copied() {
            self.get(handle)?;
            return Ok(handle);
        }
        let handle = self.insert(RuntimeValue::String(value.clone()))?;
        self.interned_strings.insert(value, handle);
        Ok(handle)
    }

    /// Generated registers carry the owner-local slot/generation payload and
    /// leave the arena word zero. Reattach this store's arena at helper edges.
    pub(crate) fn normalize(&self, mut handle: VjValue) -> Result<VjValue, NativeValueError> {
        if handle.tag != VJ_VALUE_HEAP_HANDLE {
            return Err(NativeValueError::InvalidTag);
        }
        if handle.auxiliary == 0 {
            handle.auxiliary = self.arena;
        } else if handle.auxiliary != self.arena {
            return Err(NativeValueError::ForeignArena);
        }
        self.get(handle)?;
        Ok(handle)
    }

    pub(crate) fn insert(&mut self, value: RuntimeValue) -> Result<VjValue, NativeValueError> {
        let live = self
            .live
            .checked_add(1)
            .ok_or(NativeValueError::SlotIdExhausted)?;
        if let Some(slot_id) = self.free.pop() {
            let generation = {
                let slot = &mut self.slots[slot_id as usize];
                debug_assert!(!slot.retired && slot.value.is_none());
                slot.value = Some(value);
                slot.generation
            };
            self.live = live;
            self.allocations_since_sweep = self.allocations_since_sweep.saturating_add(1);
            return Ok(self.handle(slot_id, generation));
        }

        let slot_id = u32::try_from(self.slots.len())
            .ok()
            .filter(|slot_id| {
                slot_id.checked_add(1).is_some_and(|slot_plus_one| {
                    u64::from(slot_plus_one) < crate::native_abi::VJ_NATIVE_CLOSURE_REFERENCE_BIT
                })
            })
            .ok_or(NativeValueError::SlotIdExhausted)?;
        self.slots.push(Slot {
            generation: 0,
            value: Some(value),
            retired: false,
        });
        self.live = live;
        self.allocations_since_sweep = self.allocations_since_sweep.saturating_add(1);
        Ok(self.handle(slot_id, 0))
    }

    pub(crate) fn collection_due(&self) -> bool {
        self.allocations_since_sweep >= NATIVE_VALUE_SWEEP_INTERVAL
    }

    /// Store an immutable array of supported scalar/nominal/callable values behind an
    /// owner-local heap handle. Session limits apply to live values; runtime
    /// safepoints reclaim values absent from native and task root maps.
    pub(crate) fn insert_array(
        &mut self,
        values: Vec<RuntimeValue>,
    ) -> Result<VjValue, NativeValueError> {
        if values.len() > MAX_NATIVE_INT_ARRAY_LENGTH
            || self.array_count >= MAX_NATIVE_ARRAYS_PER_SESSION
            || self
                .array_element_count
                .checked_add(values.len())
                .is_none_or(|total| total > MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION)
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        if values.iter().any(|value| match value {
            RuntimeValue::Null
            | RuntimeValue::Boolean(_)
            | RuntimeValue::Integer(_)
            | RuntimeValue::Float(_)
            | RuntimeValue::String(_)
            | RuntimeValue::Bytes(_)
            | RuntimeValue::Array(_)
            | RuntimeValue::Enum { .. }
            | RuntimeValue::Function(_)
            | RuntimeValue::Closure(_) => false,
            RuntimeValue::Struct { type_arguments, .. } => !type_arguments.is_empty(),
            _ => true,
        }) {
            return Err(NativeValueError::InvalidValue);
        }
        let element_count = values.len();
        let handle = self.insert(RuntimeValue::Array(Arc::new(values)))?;
        self.array_count += 1;
        self.array_element_count += element_count;
        Ok(handle)
    }

    pub(crate) fn insert_int_array(
        &mut self,
        values: Vec<i64>,
    ) -> Result<VjValue, NativeValueError> {
        self.insert_array(values.into_iter().map(RuntimeValue::Integer).collect())
    }

    /// Store a bounded immutable Bytes payload behind an owner-local handle.
    /// Object count and payload bytes are bounded across live session values.
    pub(crate) fn insert_bytes(&mut self, value: Bytes) -> Result<VjValue, NativeValueError> {
        if self.byte_payload_count >= MAX_NATIVE_BYTES_PER_SESSION
            || self
                .byte_payload_bytes
                .checked_add(value.len())
                .is_none_or(|total| total > MAX_NATIVE_BYTE_PAYLOADS_PER_SESSION)
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        let byte_count = value.len();
        let handle = self.insert(RuntimeValue::Bytes(value))?;
        self.byte_payload_count += 1;
        self.byte_payload_bytes += byte_count;
        Ok(handle)
    }

    /// Store one checked enum value in its execution owner's handle arena.
    /// Payload values are immutable and bounded for the lifetime of the owner;
    /// a foreign or stale handle can never be interpreted as a Rust enum.
    pub(crate) fn insert_enum(
        &mut self,
        declaration: crate::semantic::DeclarationId,
        variant: usize,
        payload: Vec<RuntimeValue>,
    ) -> Result<VjValue, NativeValueError> {
        if payload.len() > MAX_NATIVE_STRUCT_FIELDS
            || self.enum_count >= MAX_NATIVE_ENUMS_PER_SESSION
            || self
                .enum_payload_count
                .checked_add(payload.len())
                .is_none_or(|total| total > MAX_NATIVE_ENUM_PAYLOADS_PER_SESSION)
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        if payload.iter().any(|value| {
            !matches!(
                value,
                RuntimeValue::Null
                    | RuntimeValue::Boolean(_)
                    | RuntimeValue::Integer(_)
                    | RuntimeValue::Float(_)
                    | RuntimeValue::String(_)
                    | RuntimeValue::Bytes(_)
                    | RuntimeValue::Array(_)
                    | RuntimeValue::Object(_)
                    | RuntimeValue::Struct { .. }
                    | RuntimeValue::Enum { .. }
                    | RuntimeValue::Function(_)
                    | RuntimeValue::Closure(_)
                    | RuntimeValue::Task(_)
            )
        }) {
            return Err(NativeValueError::InvalidValue);
        }
        let payload_count = payload.len();
        let handle = self.insert(RuntimeValue::Enum {
            declaration,
            variant,
            payload: Arc::from(payload),
        })?;
        self.enum_count += 1;
        self.enum_payload_count += payload_count;
        Ok(handle)
    }

    pub(crate) fn insert_nominal_struct_array(
        &mut self,
        declaration: crate::semantic::DeclarationId,
        values: Vec<RuntimeValue>,
    ) -> Result<VjValue, NativeValueError> {
        if values.iter().any(|value| {
            !matches!(
                value,
                RuntimeValue::Struct {
                    declaration: actual,
                    type_arguments,
                    ..
                } if *actual == declaration && type_arguments.is_empty()
            )
        }) {
            return Err(NativeValueError::InvalidValue);
        }
        self.insert_array(values)
    }

    pub(crate) fn append_array_value(
        &mut self,
        handle: VjValue,
        value: RuntimeValue,
    ) -> Result<VjValue, NativeValueError> {
        let supported = match &value {
            RuntimeValue::Null
            | RuntimeValue::Boolean(_)
            | RuntimeValue::Integer(_)
            | RuntimeValue::Float(_)
            | RuntimeValue::String(_)
            | RuntimeValue::Bytes(_)
            | RuntimeValue::Array(_)
            | RuntimeValue::Enum { .. }
            | RuntimeValue::Function(_)
            | RuntimeValue::Closure(_) => true,
            RuntimeValue::Struct { type_arguments, .. } => type_arguments.is_empty(),
            _ => false,
        };
        if !supported {
            return Err(NativeValueError::InvalidValue);
        }
        if self.array_element_count >= MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION {
            return Err(NativeValueError::CapacityExceeded);
        }
        let mut values = match self.get(handle)? {
            RuntimeValue::Array(values) => values.as_ref().clone(),
            _ => return Err(NativeValueError::InvalidValue),
        };
        if values.len() >= MAX_NATIVE_INT_ARRAY_LENGTH {
            return Err(NativeValueError::CapacityExceeded);
        }
        values.push(value);
        self.insert_array(values)
    }

    pub(crate) fn set_array_element(
        &mut self,
        handle: VjValue,
        index: i64,
        value: RuntimeValue,
    ) -> Result<VjValue, NativeValueError> {
        let supported = match &value {
            RuntimeValue::Null
            | RuntimeValue::Boolean(_)
            | RuntimeValue::Integer(_)
            | RuntimeValue::Float(_)
            | RuntimeValue::String(_)
            | RuntimeValue::Bytes(_)
            | RuntimeValue::Array(_)
            | RuntimeValue::Enum { .. }
            | RuntimeValue::Function(_)
            | RuntimeValue::Closure(_) => true,
            RuntimeValue::Struct { type_arguments, .. } => type_arguments.is_empty(),
            _ => false,
        };
        if !supported {
            return Err(NativeValueError::InvalidValue);
        }
        let index = usize::try_from(index).map_err(|_| NativeValueError::InvalidIndex)?;
        let mut values = match self.get(handle)? {
            RuntimeValue::Array(values) => values.as_ref().clone(),
            _ => return Err(NativeValueError::InvalidValue),
        };
        let target = values
            .get_mut(index)
            .ok_or(NativeValueError::InvalidIndex)?;
        *target = value;
        self.insert_array(values)
    }

    /// Store an immutable nongeneric struct behind an owner-local handle.
    /// Structs whose fields cannot be compared structurally are retained
    /// without interning. All structs consume the same bounded session budget.
    pub(crate) fn insert_nominal_struct(
        &mut self,
        declaration: crate::semantic::DeclarationId,
        type_arguments: Vec<crate::types::TypeId>,
        fields: Vec<(String, RuntimeValue)>,
    ) -> Result<VjValue, NativeValueError> {
        if fields.len() > MAX_NATIVE_STRUCT_FIELDS
            || self.struct_count >= MAX_NATIVE_STRUCTS_PER_SESSION
            || self
                .struct_field_count
                .checked_add(fields.len())
                .is_none_or(|total| total > MAX_NATIVE_STRUCT_FIELDS_PER_SESSION)
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        let field_count = fields.len();
        let mut field_names = HashSet::with_capacity(field_count);
        if fields.iter().any(|(name, value)| {
            name.is_empty()
                || !field_names.insert(name.as_str())
                || !matches!(
                    value,
                    RuntimeValue::Null
                        | RuntimeValue::Integer(_)
                        | RuntimeValue::Boolean(_)
                        | RuntimeValue::Float(_)
                        | RuntimeValue::String(_)
                        | RuntimeValue::Function(_)
                        | RuntimeValue::Closure(_)
                        | RuntimeValue::Array(_)
                        | RuntimeValue::Struct { .. }
                        | RuntimeValue::HttpRouteIndex(_)
                        | RuntimeValue::Enum { .. }
                        | RuntimeValue::Bytes(_)
                )
        }) {
            return Err(NativeValueError::InvalidValue);
        }
        let key = fields
            .iter()
            .map(|(name, value)| {
                let field = match value {
                    RuntimeValue::Integer(value) => Some(NominalStructFieldKey::Integer(*value)),
                    RuntimeValue::Boolean(value) => Some(NominalStructFieldKey::Boolean(*value)),
                    RuntimeValue::String(value) => {
                        Some(NominalStructFieldKey::String(value.clone()))
                    }
                    RuntimeValue::Function(declaration) => {
                        Some(NominalStructFieldKey::Function(*declaration))
                    }
                    RuntimeValue::Closure(_)
                    | RuntimeValue::HttpRouteIndex(_)
                    | RuntimeValue::Float(_)
                    | RuntimeValue::Enum { .. }
                    | RuntimeValue::Null
                    | RuntimeValue::Array(_)
                    | RuntimeValue::Struct { .. }
                    | RuntimeValue::Bytes(_) => None,
                    _ => unreachable!("field values were checked above"),
                }?;
                Some((name.clone(), field))
            })
            .collect::<Option<Vec<_>>>()
            .map(|fields| NominalStructKey {
                declaration,
                type_arguments: type_arguments.clone(),
                fields,
            });
        if let Some(key) = &key {
            if let Some(handle) = self.nominal_structs.get(key).copied() {
                if self.get(handle).is_ok() {
                    return Ok(handle);
                }
                self.nominal_structs.remove(key);
            }
        }
        let value = RuntimeValue::Struct {
            declaration,
            type_arguments: Arc::from(type_arguments),
            fields: Arc::from(fields),
        };
        let handle = self.insert(value)?;
        self.struct_count += 1;
        self.struct_field_count += field_count;
        if let Some(key) = key {
            self.nominal_structs.insert(key, handle);
        }
        Ok(handle)
    }

    pub(crate) fn set_nominal_struct_field(
        &mut self,
        handle: VjValue,
        declaration: crate::semantic::DeclarationId,
        expected_type_arguments: &[crate::types::TypeId],
        name: &str,
        value: RuntimeValue,
    ) -> Result<VjValue, NativeValueError> {
        let RuntimeValue::Struct {
            declaration: actual,
            type_arguments: actual_type_arguments,
            fields,
        } = self.get(handle)?.clone()
        else {
            return Err(NativeValueError::InvalidValue);
        };
        if actual != declaration || actual_type_arguments.as_ref() != expected_type_arguments {
            return Err(NativeValueError::InvalidValue);
        }
        let mut fields = fields.to_vec();
        let Some((_, field)) = fields.iter_mut().find(|(field, _)| field == name) else {
            return Err(NativeValueError::InvalidValue);
        };
        *field = value;
        self.insert_nominal_struct(declaration, expected_type_arguments.to_vec(), fields)
    }

    pub(crate) fn array_element(
        &self,
        handle: VjValue,
        index: i64,
    ) -> Result<RuntimeValue, NativeValueError> {
        let RuntimeValue::Array(values) = self.get(handle)? else {
            return Err(NativeValueError::InvalidValue);
        };
        let index = usize::try_from(index).map_err(|_| NativeValueError::InvalidIndex)?;
        values
            .get(index)
            .cloned()
            .ok_or(NativeValueError::InvalidIndex)
    }

    pub(crate) fn get(&self, handle: VjValue) -> Result<&RuntimeValue, NativeValueError> {
        let slot = self.slot(handle)?;
        slot.value
            .as_ref()
            .ok_or(NativeValueError::StaleOrInvalidHandle)
    }

    pub(crate) fn get_mut(
        &mut self,
        handle: VjValue,
    ) -> Result<&mut RuntimeValue, NativeValueError> {
        let slot = self.slot_mut(handle)?;
        slot.value
            .as_mut()
            .ok_or(NativeValueError::StaleOrInvalidHandle)
    }

    pub(crate) fn release(&mut self, handle: VjValue) -> Result<RuntimeValue, NativeValueError> {
        let slot_id = self.decode_slot(handle)?;
        let slot = self
            .slots
            .get_mut(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if slot.retired || slot.generation != (handle.payload >> 32) as u32 {
            return Err(NativeValueError::StaleOrInvalidHandle);
        }
        let value = slot
            .value
            .take()
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        self.live -= 1;
        match &value {
            RuntimeValue::Array(values) => {
                self.array_count -= 1;
                self.array_element_count -= values.len();
            }
            RuntimeValue::Bytes(value) => {
                self.byte_payload_count -= 1;
                self.byte_payload_bytes -= value.len();
            }
            RuntimeValue::Struct { fields, .. } => {
                self.struct_count -= 1;
                self.struct_field_count -= fields.len();
            }
            RuntimeValue::Enum { payload, .. } => {
                self.enum_count -= 1;
                self.enum_payload_count -= payload.len();
            }
            _ => {}
        }
        if let Some(next_generation) = slot.generation.checked_add(1) {
            slot.generation = next_generation;
            self.free.push(slot_id);
        } else {
            slot.retired = true;
        }
        Ok(value)
    }

    pub(crate) fn live_len(&self) -> usize {
        self.live
    }

    /// Reclaim handles not present in the caller's complete active-root
    /// snapshot. Null heap-handle sentinels are not object roots. Source
    /// literals remain interned only while their owner publishes them as roots.
    pub(crate) fn sweep_unrooted(&mut self, roots: &[VjValue]) -> Result<usize, NativeValueError> {
        let mut live_handles = HashSet::with_capacity(roots.len());
        for root in roots {
            if root.is_nullable_heap_handle_sentinel() {
                continue;
            }
            let normalized = self.normalize(*root)?;
            live_handles.insert(normalized.payload);
        }
        for (slot_index, slot) in self.slots.iter().enumerate() {
            if slot.generation < 75 {
                continue;
            }
            if let Some(value @ RuntimeValue::Closure(_)) = &slot.value {
                let payload = (u64::from(slot.generation) << 32) | (slot_index as u64 + 1);
                eprintln!(
                    "TEMP native closure sweep slot={} generation={} rooted={} value={value:?}",
                    slot_index + 1,
                    slot.generation,
                    live_handles.contains(&payload)
                );
            }
        }

        self.interned_strings
            .retain(|_, handle| live_handles.contains(&handle.payload));
        self.nominal_structs
            .retain(|_, handle| live_handles.contains(&handle.payload));

        let dead_handles = self
            .slots
            .iter()
            .enumerate()
            .filter_map(|(slot_id, slot)| {
                let value = slot.value.as_ref()?;
                let payload = (u64::from(slot.generation) << 32) | (slot_id as u64 + 1);
                if live_handles.contains(&payload) {
                    return None;
                }
                Some((payload, value))
            })
            .map(|(payload, _)| VjValue {
                tag: VJ_VALUE_HEAP_HANDLE,
                auxiliary: self.arena,
                payload,
            })
            .collect::<Vec<_>>();

        let reclaimed = dead_handles.len();
        for handle in dead_handles {
            self.release(handle)?;
        }
        self.allocations_since_sweep = 0;
        Ok(reclaimed)
    }

    fn handle(&self, slot: u32, generation: u32) -> VjValue {
        VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: self.arena,
            // Keep zero available as the native nullable-handle sentinel, in
            // agreement with the C++ value store's index-plus-one encoding.
            payload: (u64::from(generation) << 32) | (u64::from(slot) + 1),
        }
    }

    fn decode_slot(&self, handle: VjValue) -> Result<u32, NativeValueError> {
        if handle.tag != VJ_VALUE_HEAP_HANDLE {
            return Err(NativeValueError::InvalidTag);
        }
        if handle.auxiliary != self.arena {
            return Err(NativeValueError::ForeignArena);
        }
        (handle.payload as u32)
            .checked_sub(1)
            .ok_or(NativeValueError::StaleOrInvalidHandle)
    }

    fn slot(&self, handle: VjValue) -> Result<&Slot, NativeValueError> {
        let slot_id = self.decode_slot(handle)?;
        let slot = self
            .slots
            .get(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if slot.retired || slot.generation != (handle.payload >> 32) as u32 {
            return Err(NativeValueError::StaleOrInvalidHandle);
        }
        Ok(slot)
    }

    fn slot_mut(&mut self, handle: VjValue) -> Result<&mut Slot, NativeValueError> {
        let slot_id = self.decode_slot(handle)?;
        let slot = self
            .slots
            .get_mut(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if slot.retired || slot.generation != (handle.payload >> 32) as u32 {
            return Err(NativeValueError::StaleOrInvalidHandle);
        }
        Ok(slot)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::Arc;

    fn string(value: &str) -> RuntimeValue {
        RuntimeValue::String(Arc::from(value))
    }

    #[test]
    fn runtime_values_round_trip_and_release_once() {
        crate::isolate_test!(
            runtime_values_round_trip_and_release_once,
            __isolated_body_runtime_values_round_trip_and_release_once
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_runtime_values_round_trip_and_release_once() {
        let mut store = NativeValueStore::new().unwrap();
        let handle = store.insert(string("first")).unwrap();

        assert_eq!(store.get(handle).unwrap(), &string("first"));
        assert_eq!(store.live_len(), 1);
        assert_eq!(store.release(handle).unwrap(), string("first"));
        assert_eq!(store.live_len(), 0);
        assert_eq!(
            store.get(handle),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(
            store.release(handle),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
    }

    #[test]
    fn int_array_handles_are_owner_scoped_and_session_bounded() {
        crate::isolate_test!(
            int_array_handles_are_owner_scoped_and_session_bounded,
            __isolated_body_int_array_handles_are_owner_scoped_and_session_bounded
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_int_array_handles_are_owner_scoped_and_session_bounded() {
        let mut store = NativeValueStore::new().unwrap();
        let handle = store.insert_int_array(vec![3, 5]).unwrap();

        assert_eq!(handle.tag, VJ_VALUE_HEAP_HANDLE);
        assert_eq!(
            store.get(handle).unwrap(),
            &RuntimeValue::Array(Arc::new(vec![
                RuntimeValue::Integer(3),
                RuntimeValue::Integer(5),
            ]))
        );
        assert_eq!(store.live_len(), 1);
        assert_eq!(
            store.insert_int_array(vec![0; MAX_NATIVE_INT_ARRAY_LENGTH + 1]),
            Err(NativeValueError::CapacityExceeded)
        );
        assert_eq!(store.live_len(), 1);

        let mut bounded_store = NativeValueStore::new().unwrap();
        for _ in 0..(MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION / MAX_NATIVE_INT_ARRAY_LENGTH) {
            bounded_store
                .insert_int_array(vec![0; MAX_NATIVE_INT_ARRAY_LENGTH])
                .unwrap();
        }
        assert_eq!(
            bounded_store.insert_int_array(vec![0]),
            Err(NativeValueError::CapacityExceeded)
        );
        assert_eq!(
            bounded_store.live_len(),
            MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION / MAX_NATIVE_INT_ARRAY_LENGTH
        );
    }

    #[test]
    fn nominal_struct_handles_preserve_identity_int_and_string_fields() {
        crate::isolate_test!(
            nominal_struct_handles_preserve_identity_int_and_string_fields,
            __isolated_body_nominal_struct_handles_preserve_identity_int_and_string_fields
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nominal_struct_handles_preserve_identity_int_and_string_fields() {
        let declaration = crate::semantic::DeclarationId {
            module: crate::module_graph::ModuleId::from_index(1),
            item_index: 4,
        };
        let mut owner = NativeValueStore::new().unwrap();
        let foreign_owner = NativeValueStore::new().unwrap();
        let handle = owner
            .insert_nominal_struct(
                declaration,
                Vec::new(),
                vec![
                    ("right".to_owned(), RuntimeValue::Integer(20)),
                    ("name".to_owned(), string("payload")),
                ],
            )
            .unwrap();

        assert_eq!(handle.tag, VJ_VALUE_HEAP_HANDLE);
        assert_eq!(
            owner.get(handle).unwrap(),
            &RuntimeValue::Struct {
                declaration,
                type_arguments: Arc::from([]),
                fields: Arc::from([
                    ("right".to_owned(), RuntimeValue::Integer(20)),
                    ("name".to_owned(), string("payload")),
                ]),
            }
        );
        assert_eq!(
            foreign_owner.get(handle),
            Err(NativeValueError::ForeignArena)
        );
        assert_eq!(
            owner.insert_nominal_struct(
                declaration,
                Vec::new(),
                (0..=MAX_NATIVE_STRUCT_FIELDS)
                    .map(|index| { (format!("field{index}"), RuntimeValue::Integer(index as i64)) })
                    .collect(),
            ),
            Err(NativeValueError::CapacityExceeded)
        );
        assert_eq!(owner.live_len(), 1);
    }

    #[test]
    fn enum_handles_are_owner_scoped_and_payload_bounded() {
        crate::isolate_test!(
            enum_handles_are_owner_scoped_and_payload_bounded,
            __isolated_body_enum_handles_are_owner_scoped_and_payload_bounded
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_enum_handles_are_owner_scoped_and_payload_bounded() {
        let declaration = crate::semantic::DeclarationId {
            module: crate::module_graph::ModuleId::from_index(2),
            item_index: 7,
        };
        let mut owner = NativeValueStore::new().unwrap();
        let foreign_owner = NativeValueStore::new().unwrap();
        let handle = owner
            .insert_enum(
                declaration,
                3,
                vec![RuntimeValue::Float(1.5), string("value")],
            )
            .unwrap();

        assert_eq!(handle.tag, VJ_VALUE_HEAP_HANDLE);
        assert_eq!(
            owner.get(handle).unwrap(),
            &RuntimeValue::Enum {
                declaration,
                variant: 3,
                payload: Arc::from([RuntimeValue::Float(1.5), string("value")]),
            }
        );
        assert_eq!(
            foreign_owner.get(handle),
            Err(NativeValueError::ForeignArena)
        );
        assert_eq!(
            owner.insert_enum(
                declaration,
                0,
                vec![RuntimeValue::Integer(0); MAX_NATIVE_STRUCT_FIELDS + 1],
            ),
            Err(NativeValueError::CapacityExceeded)
        );
        assert_eq!(owner.live_len(), 1);
    }

    #[test]
    fn reused_slots_advance_generation_and_reject_stale_handles() {
        crate::isolate_test!(
            reused_slots_advance_generation_and_reject_stale_handles,
            __isolated_body_reused_slots_advance_generation_and_reject_stale_handles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reused_slots_advance_generation_and_reject_stale_handles() {
        let mut store = NativeValueStore::new().unwrap();
        let stale = store.insert(string("old")).unwrap();
        store.release(stale).unwrap();

        let current = store.insert(string("new")).unwrap();
        assert_eq!(stale.payload as u32, current.payload as u32);
        assert_ne!(stale.payload >> 32, current.payload >> 32);
        assert_eq!(
            store.get(stale),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(store.get(current).unwrap(), &string("new"));
    }

    #[test]
    fn handles_are_rejected_by_foreign_arenas_and_wrong_tags() {
        crate::isolate_test!(
            handles_are_rejected_by_foreign_arenas_and_wrong_tags,
            __isolated_body_handles_are_rejected_by_foreign_arenas_and_wrong_tags
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_handles_are_rejected_by_foreign_arenas_and_wrong_tags() {
        let mut first = NativeValueStore::new().unwrap();
        let second = NativeValueStore::new().unwrap();
        let handle = first.insert(string("owned")).unwrap();

        assert_eq!(second.get(handle), Err(NativeValueError::ForeignArena));
        let invalid_tag = VjValue { tag: 0, ..handle };
        assert_eq!(first.get(invalid_tag), Err(NativeValueError::InvalidTag));
    }

    #[test]
    fn first_handle_payload_is_reserved_away_from_null() {
        crate::isolate_test!(
            first_handle_payload_is_reserved_away_from_null,
            __isolated_body_first_handle_payload_is_reserved_away_from_null
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_first_handle_payload_is_reserved_away_from_null() {
        let mut store = NativeValueStore::new().unwrap();
        let handle = store.insert(string("first")).unwrap();

        assert_ne!(handle.payload, 0);
        assert_eq!(store.get(handle).unwrap(), &string("first"));
        assert_eq!(
            store.get(VjValue::null()),
            Err(NativeValueError::InvalidTag)
        );
    }

    #[test]
    fn mutable_access_changes_the_owned_runtime_value() {
        crate::isolate_test!(
            mutable_access_changes_the_owned_runtime_value,
            __isolated_body_mutable_access_changes_the_owned_runtime_value
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_mutable_access_changes_the_owned_runtime_value() {
        let mut store = NativeValueStore::new().unwrap();
        let handle = store.insert(string("before")).unwrap();
        *store.get_mut(handle).unwrap() = string("after");
        assert_eq!(store.get(handle).unwrap(), &string("after"));
    }

    #[test]
    fn sweep_reclaims_unrooted_handles_and_removes_their_literal_intern_entries() {
        crate::isolate_test!(sweep_reclaims_unrooted_handles_and_removes_their_literal_intern_entries, __isolated_body_sweep_reclaims_unrooted_handles_and_removes_their_literal_intern_entries);
    }

    #[allow(dead_code)]
    fn __isolated_body_sweep_reclaims_unrooted_handles_and_removes_their_literal_intern_entries() {
        let mut store = NativeValueStore::new().unwrap();
        let rooted = store.intern_string(Arc::from("rooted")).unwrap();
        let dead = store.intern_string(Arc::from("dead")).unwrap();
        let transient = store.insert(string("transient")).unwrap();

        assert_eq!(store.sweep_unrooted(&[rooted]).unwrap(), 2);
        assert_eq!(store.get(rooted).unwrap(), &string("rooted"));
        assert_eq!(store.get(dead), Err(NativeValueError::StaleOrInvalidHandle));
        assert_eq!(
            store.get(transient),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        let reinterned = store.intern_string(Arc::from("dead")).unwrap();
        assert_ne!(reinterned.payload >> 32, dead.payload >> 32);
    }

    #[test]
    fn sweep_ignores_nullable_heap_handle_sentinels() {
        crate::isolate_test!(
            sweep_ignores_nullable_heap_handle_sentinels,
            __isolated_body_sweep_ignores_nullable_heap_handle_sentinels
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweep_ignores_nullable_heap_handle_sentinels() {
        let mut store = NativeValueStore::new().unwrap();
        let dead = store.insert(string("unrooted")).unwrap();
        let null = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: store.arena_id(),
            payload: 0,
        };

        assert_eq!(store.sweep_unrooted(&[null]).unwrap(), 1);
        assert_eq!(store.live_len(), 0);
        assert_eq!(store.get(dead), Err(NativeValueError::StaleOrInvalidHandle));
    }

    #[test]
    fn sweeping_releases_live_resource_budgets_for_reuse() {
        crate::isolate_test!(
            sweeping_releases_live_resource_budgets_for_reuse,
            __isolated_body_sweeping_releases_live_resource_budgets_for_reuse
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweeping_releases_live_resource_budgets_for_reuse() {
        let mut store = NativeValueStore::new().unwrap();
        store.insert_int_array(vec![1, 2, 3]).unwrap();
        store.insert_bytes(Bytes::from_static(b"payload")).unwrap();
        store
            .insert_nominal_struct(
                crate::semantic::DeclarationId {
                    module: crate::module_graph::ModuleId::from_index(1),
                    item_index: 2,
                },
                Vec::new(),
                vec![("value".to_owned(), RuntimeValue::Integer(7))],
            )
            .unwrap();
        store
            .insert_enum(
                crate::semantic::DeclarationId {
                    module: crate::module_graph::ModuleId::from_index(1),
                    item_index: 3,
                },
                0,
                vec![RuntimeValue::Integer(9)],
            )
            .unwrap();

        assert_eq!(store.sweep_unrooted(&[]).unwrap(), 4);
        assert_eq!(store.array_count, 0);
        assert_eq!(store.array_element_count, 0);
        assert_eq!(store.byte_payload_count, 0);
        assert_eq!(store.byte_payload_bytes, 0);
        assert_eq!(store.struct_count, 0);
        assert_eq!(store.struct_field_count, 0);
        assert_eq!(store.enum_count, 0);
        assert_eq!(store.enum_payload_count, 0);

        store.insert_int_array(vec![4]).unwrap();
        store.insert_bytes(Bytes::from_static(b"next")).unwrap();
        assert_eq!(store.array_count, 1);
        assert_eq!(store.array_element_count, 1);
        assert_eq!(store.byte_payload_count, 1);
        assert_eq!(store.byte_payload_bytes, 4);
    }

    #[test]
    fn sweep_rejects_invalid_roots_without_releasing_live_values() {
        crate::isolate_test!(
            sweep_rejects_invalid_roots_without_releasing_live_values,
            __isolated_body_sweep_rejects_invalid_roots_without_releasing_live_values
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweep_rejects_invalid_roots_without_releasing_live_values() {
        let mut store = NativeValueStore::new().unwrap();
        let value = store.insert(string("kept")).unwrap();
        let invalid = VjValue { tag: 0, ..value };

        assert_eq!(
            store.sweep_unrooted(&[invalid]),
            Err(NativeValueError::InvalidTag)
        );
        assert_eq!(store.get(value).unwrap(), &string("kept"));
    }

    #[test]
    fn exhausted_generations_retire_slots_instead_of_revalidating_stale_handles() {
        crate::isolate_test!(exhausted_generations_retire_slots_instead_of_revalidating_stale_handles, __isolated_body_exhausted_generations_retire_slots_instead_of_revalidating_stale_handles);
    }

    #[allow(dead_code)]
    fn __isolated_body_exhausted_generations_retire_slots_instead_of_revalidating_stale_handles() {
        let mut store = NativeValueStore::new().unwrap();
        let initial = store.insert(string("last generation")).unwrap();
        let slot = store.decode_slot(initial).unwrap();
        store.slots[slot as usize].generation = u32::MAX;
        let final_generation = store.handle(slot, u32::MAX);

        store.release(final_generation).unwrap();
        let next = store.insert(string("new slot")).unwrap();

        assert_ne!(next.payload as u32, final_generation.payload as u32);
        assert_eq!(
            store.get(final_generation),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(store.get(next).unwrap(), &string("new slot"));
    }
}
