//! Session-scoped handles for Rust runtime values used by generated code.
//!
//! The ABI exposes only an arena identity and a generational slot. Runtime
//! values remain owned by this table and are never represented by Rust
//! pointers or enum layout in generated code. Activation root maps and scoped
//! helper-root snapshots select live slots at native safepoints.
#![allow(dead_code)] // Generated dynamic-value lowering is still incomplete.

use crate::execution::RuntimeValue;
use crate::native_abi::{
    VJ_VALUE_BOOL, VJ_VALUE_FLOAT64, VJ_VALUE_FUNCTION_ID, VJ_VALUE_HEAP_HANDLE,
    VJ_VALUE_HOST_FUNCTION_ID, VJ_VALUE_INT, VJ_VALUE_NULL, VJ_VALUE_TASK_HANDLE, VjValue,
};
use bytes::Bytes;
#[cfg(feature = "execution-diagnostics")]
use std::collections::VecDeque;
use std::collections::{HashMap, HashSet};
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};

pub(crate) const MAX_NATIVE_INT_ARRAY_LENGTH: usize = 4096;
const MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION: usize = 65_536;
const MAX_NATIVE_ARRAYS_PER_SESSION: usize = MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION;
const MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION: usize = 262_144;
const MAX_NATIVE_BYTES_PER_SESSION: usize = MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION;
const MAX_NATIVE_BYTE_PAYLOADS_PER_SESSION: usize = 67_108_864;
pub(crate) const MAX_NATIVE_STRUCT_FIELDS: usize = 64;
const MAX_NATIVE_STRUCTS_PER_SESSION: usize = MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION;
const MAX_NATIVE_STRUCT_FIELDS_PER_SESSION: usize = 262_144;
const MAX_NATIVE_ENUMS_PER_SESSION: usize = MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION;
const MAX_NATIVE_ENUM_PAYLOADS_PER_SESSION: usize = 262_144;
pub(crate) const NATIVE_VALUE_SWEEP_INTERVAL: usize =
    MAX_NATIVE_VALUE_SLOTS_PER_KIND_PER_SESSION / 8;

static NEXT_NATIVE_VALUE_ARENA: AtomicU32 = AtomicU32::new(1);
#[cfg(feature = "execution-diagnostics")]
static NATIVE_HANDLE_FAILURE_REPORTED: AtomicBool = AtomicBool::new(false);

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
    value: Option<StoredValue>,
    retired: bool,
}

enum StoredValue {
    Runtime(RuntimeValue),
    NativeStruct(NativeStruct),
    NativeArray(NativeArray),
}

pub(crate) enum NativeValueEdge<'a> {
    Runtime(&'a RuntimeValue),
    Native(VjValue),
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Debug)]
struct DiagnosticRelease {
    payload: u64,
    kind: &'static str,
    owner: Option<crate::cfg_liveness::CfgFunctionIdentity>,
    source_start: Option<usize>,
    edges: Vec<u64>,
}

#[cfg(feature = "execution-diagnostics")]
#[derive(Debug)]
struct DiagnosticAllocation {
    payload: u64,
    kind: &'static str,
    owner: Option<crate::cfg_liveness::CfgFunctionIdentity>,
    source_start: Option<usize>,
}

#[derive(Clone)]
pub(crate) struct NativeArray {
    pub(crate) element_type: crate::types::TypeId,
    pub(crate) values: Vec<VjValue>,
}

#[derive(Clone)]
pub(crate) struct NativeStructField {
    pub(crate) name: String,
    pub(crate) ty: crate::types::TypeId,
    pub(crate) value: VjValue,
}

#[derive(Clone)]
pub(crate) struct NativeStruct {
    pub(crate) type_id: crate::types::TypeId,
    pub(crate) fields: Vec<NativeStructField>,
}

/// Owns dynamic Rust values referenced by one native execution session.
///
/// Handles are capabilities: they may only be decoded by the arena that
/// created them. Live slots remain owned while published in native root maps;
/// safepoint collection reclaims slots absent from the complete root snapshot.
pub(crate) struct NativeValueStore {
    arena: u32,
    slots: Vec<Slot>,
    collection_epoch: u32,
    marked_epochs: Vec<u32>,
    pending_mark_slots: Vec<u32>,
    free: Vec<u32>,
    live: usize,
    allocations_since_sweep: usize,
    next_sweep_allocation_threshold: usize,
    interned_strings: HashMap<Arc<str>, VjValue>,
    array_count: usize,
    array_element_count: usize,
    byte_payload_count: usize,
    byte_payload_bytes: usize,
    struct_count: usize,
    struct_field_count: usize,
    enum_count: usize,
    enum_payload_count: usize,
    #[cfg(feature = "execution-diagnostics")]
    diagnostic_active_function: Option<crate::cfg_liveness::CfgFunctionIdentity>,
    #[cfg(feature = "execution-diagnostics")]
    diagnostic_active_source_start: Option<usize>,
    #[cfg(feature = "execution-diagnostics")]
    diagnostic_recent_releases: VecDeque<DiagnosticRelease>,
    #[cfg(feature = "execution-diagnostics")]
    diagnostic_recent_allocations: VecDeque<DiagnosticAllocation>,
    #[cfg(feature = "execution-diagnostics")]
    diagnostic_allocation_counts: HashMap<
        (
            &'static str,
            &'static str,
            Option<crate::cfg_liveness::CfgFunctionIdentity>,
        ),
        u64,
    >,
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
            collection_epoch: 0,
            marked_epochs: Vec::new(),
            pending_mark_slots: Vec::new(),
            free: Vec::new(),
            live: 0,
            allocations_since_sweep: 0,
            next_sweep_allocation_threshold: NATIVE_VALUE_SWEEP_INTERVAL,
            interned_strings: HashMap::new(),
            array_count: 0,
            array_element_count: 0,
            byte_payload_count: 0,
            byte_payload_bytes: 0,
            struct_count: 0,
            struct_field_count: 0,
            enum_count: 0,
            enum_payload_count: 0,
            #[cfg(feature = "execution-diagnostics")]
            diagnostic_active_function: None,
            #[cfg(feature = "execution-diagnostics")]
            diagnostic_active_source_start: None,
            #[cfg(feature = "execution-diagnostics")]
            diagnostic_recent_releases: VecDeque::new(),
            #[cfg(feature = "execution-diagnostics")]
            diagnostic_recent_allocations: VecDeque::new(),
            #[cfg(feature = "execution-diagnostics")]
            diagnostic_allocation_counts: HashMap::new(),
        })
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn set_diagnostic_active_function(
        &mut self,
        function: Option<crate::cfg_liveness::CfgFunctionIdentity>,
    ) {
        self.diagnostic_active_function = function;
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn set_diagnostic_active_source_start(&mut self, source_start: Option<usize>) {
        self.diagnostic_active_source_start = source_start;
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
    pub(crate) fn normalize(&self, handle: VjValue) -> Result<VjValue, NativeValueError> {
        match Self::normalize_handle_parts(self.arena, &self.slots, handle) {
            Ok((normalized, _)) => Ok(normalized),
            Err(error) => {
                if error != NativeValueError::StaleOrInvalidHandle {
                    return Err(error);
                }
                #[cfg(feature = "execution-diagnostics")]
                if !NATIVE_HANDLE_FAILURE_REPORTED.swap(true, Ordering::Relaxed) {
                    let handle = VjValue {
                        auxiliary: if handle.auxiliary == 0 {
                            self.arena
                        } else {
                            handle.auxiliary
                        },
                        ..handle
                    };
                    let slot_plus_one = handle.payload as u32;
                    let slot_index = slot_plus_one.checked_sub(1).map(|index| index as usize);
                    let current = slot_index
                        .and_then(|index| self.slots.get(index))
                        .map(|slot| (slot.generation, slot.value.is_some(), slot.retired));
                    eprintln!(
                        "[VJ_NATIVE_HANDLE_VALIDATION_FAILURE] handle={handle:?} requested_generation={} slot_index={slot_index:?} current={current:?} arena={} live={} function={:?} source_start={:?} error={error:?}",
                        (handle.payload >> 32) as u32,
                        self.arena,
                        self.live,
                        self.diagnostic_active_function,
                        self.diagnostic_active_source_start,
                    );
                    if handle.payload == 0 {
                        eprintln!(
                            "[VJ_NATIVE_HANDLE_VALIDATION_BACKTRACE] {}",
                            std::backtrace::Backtrace::force_capture()
                        );
                    }
                    if let Some(release) = self
                        .diagnostic_recent_releases
                        .iter()
                        .rev()
                        .find(|release| release.payload == handle.payload)
                    {
                        eprintln!(
                            "[VJ_NATIVE_STALE_HANDLE_RELEASE] payload={} kind={} owner={:?} source_start={:?} child_handles={:?}",
                            release.payload,
                            release.kind,
                            release.owner,
                            release.source_start,
                            release.edges,
                        );
                    } else {
                        eprintln!(
                            "[VJ_NATIVE_STALE_HANDLE_RELEASE] payload={} release_not_in_recent_window recent_count={}",
                            handle.payload,
                            self.diagnostic_recent_releases.len(),
                        );
                    }
                    if let Some(allocation) = self
                        .diagnostic_recent_allocations
                        .iter()
                        .rev()
                        .find(|allocation| allocation.payload == handle.payload)
                    {
                        eprintln!(
                            "[VJ_NATIVE_STALE_HANDLE_ALLOCATION] payload={} kind={} owner={:?} source_start={:?}",
                            allocation.payload,
                            allocation.kind,
                            allocation.owner,
                            allocation.source_start,
                        );
                    }
                }
                Err(error)
            }
        }
    }

    pub(crate) fn insert(&mut self, value: RuntimeValue) -> Result<VjValue, NativeValueError> {
        self.insert_with_origin(value, "runtime-insert")
    }

    fn insert_with_origin(
        &mut self,
        value: RuntimeValue,
        origin: &'static str,
    ) -> Result<VjValue, NativeValueError> {
        #[cfg(feature = "execution-diagnostics")]
        let diagnostic_kind = Self::diagnostic_runtime_value_kind(&value);
        let live = self
            .live
            .checked_add(1)
            .ok_or(NativeValueError::SlotIdExhausted)?;
        if let Some(slot_id) = self.free.pop() {
            let generation = {
                let slot = &mut self.slots[slot_id as usize];
                debug_assert!(!slot.retired && slot.value.is_none());
                slot.value = Some(StoredValue::Runtime(value));
                slot.generation
            };
            self.live = live;
            self.allocations_since_sweep = self.allocations_since_sweep.saturating_add(1);
            let handle = self.handle(slot_id, generation);
            #[cfg(feature = "execution-diagnostics")]
            self.record_diagnostic_allocation(handle, diagnostic_kind, origin);
            return Ok(handle);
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
            value: Some(StoredValue::Runtime(value)),
            retired: false,
        });
        self.marked_epochs.push(0);
        self.live = live;
        self.allocations_since_sweep = self.allocations_since_sweep.saturating_add(1);
        let handle = self.handle(slot_id, 0);
        #[cfg(feature = "execution-diagnostics")]
        self.record_diagnostic_allocation(handle, diagnostic_kind, origin);
        Ok(handle)
    }

    pub(crate) fn collection_due(&self) -> bool {
        self.allocations_since_sweep >= self.next_sweep_allocation_threshold
    }

    /// Store an immutable array of supported scalar/nominal/callable values behind an
    /// owner-local heap handle. Session limits apply to live values; runtime
    /// safepoints reclaim values absent from native and task root maps.
    pub(crate) fn insert_array(
        &mut self,
        values: Vec<RuntimeValue>,
    ) -> Result<VjValue, NativeValueError> {
        self.insert_array_with_origin(values, "insert-array")
    }

    pub(crate) fn insert_array_with_origin(
        &mut self,
        values: Vec<RuntimeValue>,
        origin: &'static str,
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
        let handle = self.insert_with_origin(RuntimeValue::Array(Arc::new(values)), origin)?;
        self.array_count += 1;
        self.array_element_count += element_count;
        Ok(handle)
    }

    /// Store checked native ABI values without expanding them into the much
    /// larger interpreter `RuntimeValue` representation. The checked element
    /// type remains attached to the immutable array and is verified on reads
    /// and copy-on-write updates.
    pub(crate) fn insert_native_array(
        &mut self,
        element_type: crate::types::TypeId,
        values: Vec<VjValue>,
    ) -> Result<VjValue, NativeValueError> {
        if element_type.arena_id() == 0
            || values.len() > MAX_NATIVE_INT_ARRAY_LENGTH
            || self.array_count >= MAX_NATIVE_ARRAYS_PER_SESSION
            || self
                .array_element_count
                .checked_add(values.len())
                .is_none_or(|total| total > MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION)
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        for value in &values {
            self.referenced_native_root(*value)?;
        }
        let element_count = values.len();
        let handle = self.insert_stored(StoredValue::NativeArray(NativeArray {
            element_type,
            values,
        }))?;
        self.array_count += 1;
        self.array_element_count += element_count;
        Ok(handle)
    }

    pub(crate) fn native_array_type(
        &self,
        handle: VjValue,
    ) -> Result<Option<crate::types::TypeId>, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeArray(value)) => Ok(Some(value.element_type)),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => Ok(None),
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn native_array_values(
        &self,
        handle: VjValue,
    ) -> Result<Option<&Vec<VjValue>>, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeArray(value)) => Ok(Some(&value.values)),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => Ok(None),
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn native_array_snapshot(
        &self,
        handle: VjValue,
    ) -> Result<Option<(crate::types::TypeId, &Vec<VjValue>)>, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeArray(value)) => Ok(Some((value.element_type, &value.values))),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => Ok(None),
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn native_array_element_if_typed(
        &self,
        handle: VjValue,
        index: i64,
        expected_element_type: crate::types::TypeId,
    ) -> Result<Option<VjValue>, NativeValueError> {
        let index = usize::try_from(index).map_err(|_| NativeValueError::InvalidIndex)?;
        let slot = self.slot(handle)?;
        let array = match slot.value.as_ref() {
            Some(StoredValue::NativeArray(array)) => array,
            Some(StoredValue::Runtime(RuntimeValue::Array(_))) => return Ok(None),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => {
                return Err(NativeValueError::InvalidValue);
            }
            None => return Err(NativeValueError::StaleOrInvalidHandle),
        };
        if array.element_type != expected_element_type {
            return Err(NativeValueError::InvalidValue);
        }
        array
            .values
            .get(index)
            .copied()
            .map(Some)
            .ok_or(NativeValueError::InvalidIndex)
    }

    pub(crate) fn append_native_array_element(
        &mut self,
        handle: VjValue,
        expected_element_type: crate::types::TypeId,
        value: VjValue,
    ) -> Result<Option<VjValue>, NativeValueError> {
        let (source, element_type) = {
            let slot = self.slot(handle)?;
            let array = match slot.value.as_ref() {
                Some(StoredValue::NativeArray(array)) => array,
                Some(StoredValue::Runtime(RuntimeValue::Array(_))) => return Ok(None),
                Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => {
                    return Err(NativeValueError::InvalidValue);
                }
                None => return Err(NativeValueError::StaleOrInvalidHandle),
            };
            if array.element_type != expected_element_type {
                return Err(NativeValueError::InvalidValue);
            }
            (&array.values, array.element_type)
        };
        if self.array_element_count >= MAX_NATIVE_ARRAY_ELEMENTS_PER_SESSION
            || source.len() >= MAX_NATIVE_INT_ARRAY_LENGTH
        {
            return Err(NativeValueError::CapacityExceeded);
        }
        self.referenced_native_root(value)?;
        let mut values = Vec::with_capacity(source.len() + 1);
        values.extend_from_slice(source);
        values.push(value);
        self.insert_native_array(element_type, values).map(Some)
    }

    pub(crate) fn set_native_array_element(
        &mut self,
        handle: VjValue,
        index: i64,
        expected_element_type: crate::types::TypeId,
        value: VjValue,
    ) -> Result<Option<VjValue>, NativeValueError> {
        let index = usize::try_from(index).map_err(|_| NativeValueError::InvalidIndex)?;
        let (mut values, element_type) = {
            let slot = self.slot(handle)?;
            let array = match slot.value.as_ref() {
                Some(StoredValue::NativeArray(array)) => array,
                Some(StoredValue::Runtime(RuntimeValue::Array(_))) => return Ok(None),
                Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => {
                    return Err(NativeValueError::InvalidValue);
                }
                None => return Err(NativeValueError::StaleOrInvalidHandle),
            };
            if array.element_type != expected_element_type {
                return Err(NativeValueError::InvalidValue);
            }
            (array.values.clone(), array.element_type)
        };
        let Some(target) = values.get_mut(index) else {
            return Err(NativeValueError::InvalidIndex);
        };
        self.referenced_native_root(value)?;
        *target = value;
        self.insert_native_array(element_type, values).map(Some)
    }

    pub(crate) fn array_len(&self, handle: VjValue) -> Result<usize, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeArray(array)) => Ok(array.values.len()),
            Some(StoredValue::Runtime(RuntimeValue::Array(array))) => Ok(array.len()),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeStruct(_)) => {
                Err(NativeValueError::InvalidValue)
            }
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn insert_int_array(
        &mut self,
        values: Vec<i64>,
    ) -> Result<VjValue, NativeValueError> {
        self.insert_array_with_origin(
            values.into_iter().map(RuntimeValue::Integer).collect(),
            "insert-int-array",
        )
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
        self.insert_array_with_origin(values, "insert-nominal-struct-array")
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
        self.insert_array_with_origin(values, "append-array-value")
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
        self.insert_array_with_origin(values, "set-array-element")
    }

    /// Store an immutable nominal struct behind an owner-local handle. Each
    /// construction owns a distinct value; struct equality is evaluated by
    /// the language value semantics rather than handle interning. All structs
    /// consume the same bounded session budget.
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
        let value = RuntimeValue::Struct {
            declaration,
            type_arguments: Arc::from(type_arguments),
            fields: Arc::from(fields),
        };
        let handle = self.insert(value)?;
        self.struct_count += 1;
        self.struct_field_count += field_count;
        Ok(handle)
    }

    pub(crate) fn insert_native_struct(
        &mut self,
        type_id: crate::types::TypeId,
        fields: Vec<NativeStructField>,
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
        if type_id.arena_id() == 0 {
            return Err(NativeValueError::InvalidValue);
        }
        let mut names = HashSet::with_capacity(fields.len());
        for field in &fields {
            if field.name.is_empty()
                || !names.insert(field.name.as_str())
                || field.ty.arena_id() != type_id.arena_id()
            {
                return Err(NativeValueError::InvalidValue);
            }
            self.referenced_native_root(field.value)?;
        }
        let field_count = fields.len();
        let handle =
            self.insert_stored(StoredValue::NativeStruct(NativeStruct { type_id, fields }))?;
        self.struct_count += 1;
        self.struct_field_count += field_count;
        Ok(handle)
    }

    pub(crate) fn native_struct(
        &self,
        handle: VjValue,
    ) -> Result<Option<NativeStruct>, NativeValueError> {
        self.native_struct_ref(handle).map(|value| value.cloned())
    }

    pub(crate) fn native_struct_ref(
        &self,
        handle: VjValue,
    ) -> Result<Option<&NativeStruct>, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeStruct(value)) => Ok(Some(value)),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeArray(_)) => Ok(None),
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn native_struct_fields(
        &self,
        handle: VjValue,
    ) -> Result<Option<&[NativeStructField]>, NativeValueError> {
        match self.slot(handle)?.value.as_ref() {
            Some(StoredValue::NativeStruct(value)) => Ok(Some(&value.fields)),
            Some(StoredValue::Runtime(_)) | Some(StoredValue::NativeArray(_)) => Ok(None),
            None => Err(NativeValueError::StaleOrInvalidHandle),
        }
    }

    pub(crate) fn native_struct_field(
        &self,
        handle: VjValue,
        type_id: crate::types::TypeId,
        field_index: usize,
        expected_type: crate::types::TypeId,
    ) -> Result<Option<VjValue>, NativeValueError> {
        let slot = self.slot(handle)?;
        let value = match slot.value.as_ref() {
            Some(StoredValue::NativeStruct(value)) => value,
            Some(StoredValue::Runtime(_) | StoredValue::NativeArray(_)) => return Ok(None),
            None => return Err(NativeValueError::StaleOrInvalidHandle),
        };
        if value.type_id != type_id {
            return Err(NativeValueError::InvalidValue);
        }
        let field = value
            .fields
            .get(field_index)
            .ok_or(NativeValueError::InvalidIndex)?;
        if field.ty != expected_type {
            return Err(NativeValueError::InvalidValue);
        }
        Ok(Some(field.value))
    }

    pub(crate) fn set_native_struct_field(
        &mut self,
        handle: VjValue,
        type_id: crate::types::TypeId,
        field_index: usize,
        expected_type: crate::types::TypeId,
        value: VjValue,
    ) -> Result<Option<VjValue>, NativeValueError> {
        let Some(mut current) = self.native_struct(handle)? else {
            return Ok(None);
        };
        if current.type_id != type_id {
            return Err(NativeValueError::InvalidValue);
        }
        let field = current
            .fields
            .get(field_index)
            .ok_or(NativeValueError::InvalidIndex)?;
        if field.ty != expected_type {
            return Err(NativeValueError::InvalidValue);
        }
        if value.tag == VJ_VALUE_HEAP_HANDLE && !value.is_nullable_heap_handle_sentinel() {
            let mut handle = value;
            if handle.auxiliary == 0 {
                handle.auxiliary = self.arena;
            }
            self.normalize(handle)?;
        }
        current.fields[field_index].value = VjValue {
            auxiliary: 0,
            ..value
        };
        self.insert_native_struct(current.type_id, current.fields)
            .map(Some)
    }

    pub(crate) fn array_element(
        &self,
        handle: VjValue,
        index: i64,
    ) -> Result<RuntimeValue, NativeValueError> {
        let index = usize::try_from(index).map_err(|_| NativeValueError::InvalidIndex)?;
        let RuntimeValue::Array(values) = self.get(handle)? else {
            return Err(NativeValueError::InvalidValue);
        };
        values
            .get(index)
            .cloned()
            .ok_or(NativeValueError::InvalidIndex)
    }

    pub(crate) fn get(&self, handle: VjValue) -> Result<&RuntimeValue, NativeValueError> {
        let slot = self.slot(handle)?;
        match slot
            .value
            .as_ref()
            .ok_or(NativeValueError::StaleOrInvalidHandle)?
        {
            StoredValue::Runtime(value) => Ok(value),
            StoredValue::NativeStruct(_) | StoredValue::NativeArray(_) => {
                Err(NativeValueError::InvalidValue)
            }
        }
    }

    pub(crate) fn get_mut(
        &mut self,
        handle: VjValue,
    ) -> Result<&mut RuntimeValue, NativeValueError> {
        let slot = self.slot_mut(handle)?;
        match slot
            .value
            .as_mut()
            .ok_or(NativeValueError::StaleOrInvalidHandle)?
        {
            StoredValue::Runtime(value) => Ok(value),
            StoredValue::NativeStruct(_) | StoredValue::NativeArray(_) => {
                Err(NativeValueError::InvalidValue)
            }
        }
    }

    pub(crate) fn release(&mut self, handle: VjValue) -> Result<RuntimeValue, NativeValueError> {
        if matches!(
            self.slot(handle)?.value.as_ref(),
            Some(StoredValue::NativeStruct(_) | StoredValue::NativeArray(_))
        ) {
            return Err(NativeValueError::InvalidValue);
        }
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
            StoredValue::Runtime(RuntimeValue::Array(values)) => {
                self.array_count -= 1;
                self.array_element_count -= values.len();
            }
            StoredValue::NativeArray(values) => {
                self.array_count -= 1;
                self.array_element_count -= values.values.len();
            }
            StoredValue::Runtime(RuntimeValue::Bytes(value)) => {
                self.byte_payload_count -= 1;
                self.byte_payload_bytes -= value.len();
            }
            StoredValue::Runtime(RuntimeValue::Struct { fields, .. }) => {
                self.struct_count -= 1;
                self.struct_field_count -= fields.len();
            }
            StoredValue::NativeStruct(value) => {
                self.struct_count -= 1;
                self.struct_field_count -= value.fields.len();
            }
            StoredValue::Runtime(RuntimeValue::Enum { payload, .. }) => {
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
        match value {
            StoredValue::Runtime(value) => Ok(value),
            StoredValue::NativeStruct(_) | StoredValue::NativeArray(_) => {
                Err(NativeValueError::InvalidValue)
            }
        }
    }

    pub(crate) fn live_len(&self) -> usize {
        self.live
    }

    pub(crate) fn begin_marking(&mut self) -> Result<u32, NativeValueError> {
        if self.marked_epochs.len() != self.slots.len() {
            return Err(NativeValueError::InvalidValue);
        }
        Ok(self.begin_collection_epoch())
    }

    pub(crate) fn mark_root(
        &mut self,
        epoch: u32,
        value: VjValue,
    ) -> Result<Option<u32>, NativeValueError> {
        if epoch == 0 || epoch != self.collection_epoch {
            return Err(NativeValueError::InvalidValue);
        }
        let Some((_, slot_id)) =
            Self::referenced_native_root_parts(self.arena, &self.slots, value)?
        else {
            return Ok(None);
        };
        let mark = self
            .marked_epochs
            .get_mut(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if *mark == epoch {
            return Ok(None);
        }
        *mark = epoch;
        Ok(Some(slot_id))
    }

    pub(crate) fn visit_marked_slot_edges(
        &self,
        epoch: u32,
        slot_id: u32,
        mut visit: impl FnMut(NativeValueEdge<'_>),
    ) -> Result<(), NativeValueError> {
        if epoch == 0
            || epoch != self.collection_epoch
            || self.marked_epochs.get(slot_id as usize) != Some(&epoch)
        {
            return Err(NativeValueError::InvalidValue);
        }
        let slot = self
            .slots
            .get(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        let value = slot
            .value
            .as_ref()
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        match value {
            StoredValue::Runtime(value) => visit(NativeValueEdge::Runtime(value)),
            StoredValue::NativeStruct(value) => {
                for field in &value.fields {
                    visit(NativeValueEdge::Native(field.value));
                }
            }
            StoredValue::NativeArray(value) => {
                for child in value.values.iter() {
                    visit(NativeValueEdge::Native(*child));
                }
            }
        }
        Ok(())
    }

    pub(crate) fn sweep_marked(&mut self, epoch: u32) -> Result<usize, NativeValueError> {
        if epoch == 0
            || epoch != self.collection_epoch
            || self.marked_epochs.len() != self.slots.len()
        {
            return Err(NativeValueError::InvalidValue);
        }
        self.sweep_marked_epoch(epoch)
    }

    /// Reclaim handles not present in the caller's complete active-root
    /// snapshot. Null heap-handle sentinels are not object roots. Source
    /// literals remain interned only while their owner publishes them as roots.
    pub(crate) fn sweep_unrooted(&mut self, roots: &[VjValue]) -> Result<usize, NativeValueError> {
        #[cfg(feature = "execution-diagnostics")]
        {
            let payload = 180_388_626_487;
            let target_live = self.slots.iter().enumerate().any(|(slot_id, slot)| {
                slot.value.is_some()
                    && ((u64::from(slot.generation) << 32) | (slot_id as u64 + 1)) == payload
            });
            if target_live {
                eprintln!(
                    "[VJ_NATIVE_TARGET_ROOT_SNAPSHOT] payload={payload} source={:?} direct_root={} roots={:?}",
                    self.diagnostic_active_source_start,
                    roots
                        .iter()
                        .any(|root| root.tag == VJ_VALUE_HEAP_HANDLE && root.payload == payload),
                    roots
                        .iter()
                        .map(|root| (root.tag, root.payload))
                        .collect::<Vec<_>>(),
                );
                for root in roots.iter().filter(|root| root.tag == VJ_VALUE_HEAP_HANDLE) {
                    let Some(slot_id) = (root.payload & u64::from(u32::MAX))
                        .checked_sub(1)
                        .and_then(|value| usize::try_from(value).ok())
                    else {
                        continue;
                    };
                    let Some(slot) = self.slots.get(slot_id) else {
                        continue;
                    };
                    let Some(value) = slot.value.as_ref() else {
                        continue;
                    };
                    let description = match value {
                        StoredValue::Runtime(RuntimeValue::Struct {
                            declaration,
                            fields,
                            ..
                        }) => format!(
                            "runtime-struct:{declaration:?}:{:?}",
                            fields
                                .iter()
                                .map(|(name, value)| (
                                    name.as_str(),
                                    match value {
                                        RuntimeValue::Array(values) =>
                                            format!("array:{}", values.len()),
                                        RuntimeValue::Struct { declaration, .. } =>
                                            format!("struct:{declaration:?}"),
                                        _ => "other".to_owned(),
                                    }
                                ))
                                .collect::<Vec<_>>()
                        ),
                        StoredValue::Runtime(RuntimeValue::Array(values)) => {
                            format!("runtime-array:{}", values.len())
                        }
                        StoredValue::NativeArray(values) => {
                            format!("native-array:{}", values.values.len())
                        }
                        StoredValue::Runtime(RuntimeValue::Bytes(value)) => {
                            format!("bytes:{}", value.len())
                        }
                        StoredValue::NativeStruct(value) => format!(
                            "native-struct:{:?}:{:?}",
                            value.type_id,
                            value
                                .fields
                                .iter()
                                .map(|field| (
                                    field.name.as_str(),
                                    field.value.tag,
                                    field.value.payload
                                ))
                                .collect::<Vec<_>>()
                        ),
                        StoredValue::Runtime(_) => "runtime-other".to_owned(),
                    };
                    eprintln!(
                        "[VJ_NATIVE_TARGET_ROOT_KIND] payload={} {description}",
                        root.payload
                    );
                }
                for (slot_id, slot) in self.slots.iter().enumerate() {
                    let Some(StoredValue::NativeStruct(value)) = slot.value.as_ref() else {
                        continue;
                    };
                    let edges = value
                        .fields
                        .iter()
                        .filter(|field| field.value.tag == VJ_VALUE_HEAP_HANDLE)
                        .map(|field| (field.name.as_str(), field.value.payload))
                        .collect::<Vec<_>>();
                    if edges.iter().any(|(_, edge)| *edge == payload) {
                        eprintln!(
                            "[VJ_NATIVE_TARGET_PARENT] payload={} type={:?} rooted={} edges={edges:?}",
                            (u64::from(slot.generation) << 32) | (slot_id as u64 + 1),
                            value.type_id,
                            roots.iter().any(|root| {
                                root.payload
                                    == ((u64::from(slot.generation) << 32) | (slot_id as u64 + 1))
                            }),
                        );
                    }
                }
            }
        }
        if self.marked_epochs.len() != self.slots.len() {
            return Err(NativeValueError::InvalidValue);
        }
        let epoch = self.begin_collection_epoch();
        {
            let arena = self.arena;
            let slots = &self.slots;
            let marked_epochs = &mut self.marked_epochs;
            let pending_mark_slots = &mut self.pending_mark_slots;
            for root in roots {
                Self::mark_reachable_value_parts(
                    arena,
                    slots,
                    marked_epochs,
                    pending_mark_slots,
                    epoch,
                    *root,
                )?;
            }
            while let Some(slot_id) = pending_mark_slots.pop() {
                let slot = slots
                    .get(slot_id as usize)
                    .ok_or(NativeValueError::StaleOrInvalidHandle)?;
                let value = slot
                    .value
                    .as_ref()
                    .ok_or(NativeValueError::StaleOrInvalidHandle)?;
                match value {
                    StoredValue::NativeStruct(value) => {
                        for field in &value.fields {
                            Self::mark_reachable_value_parts(
                                arena,
                                slots,
                                marked_epochs,
                                pending_mark_slots,
                                epoch,
                                field.value,
                            )?;
                        }
                    }
                    StoredValue::NativeArray(value) => {
                        for child in value.values.iter() {
                            Self::mark_reachable_value_parts(
                                arena,
                                slots,
                                marked_epochs,
                                pending_mark_slots,
                                epoch,
                                *child,
                            )?;
                        }
                    }
                    StoredValue::Runtime(_) => {}
                }
            }
        }
        self.sweep_marked_epoch(epoch)
    }

    fn sweep_marked_epoch(&mut self, epoch: u32) -> Result<usize, NativeValueError> {
        self.interned_strings.retain(|_, handle| {
            let Some(slot_id) = (handle.payload as u32).checked_sub(1) else {
                return false;
            };
            let Some(slot) = self.slots.get(slot_id as usize) else {
                return false;
            };
            slot.generation == (handle.payload >> 32) as u32
                && self.marked_epochs.get(slot_id as usize) == Some(&epoch)
        });
        let mut reclaimed = 0;
        for slot_id in 0..self.slots.len() {
            let Some(slot) = self.slots.get(slot_id) else {
                continue;
            };
            if slot.value.is_none() {
                continue;
            }
            if self.marked_epochs[slot_id] == epoch {
                continue;
            }
            let payload = (u64::from(slot.generation) << 32) | (slot_id as u64 + 1);
            self.release_any(VjValue {
                tag: VJ_VALUE_HEAP_HANDLE,
                auxiliary: self.arena,
                payload,
            })?;
            reclaimed += 1;
        }
        self.allocations_since_sweep = 0;
        self.next_sweep_allocation_threshold = (self.live / 4).max(NATIVE_VALUE_SWEEP_INTERVAL);
        Ok(reclaimed)
    }

    fn referenced_native_root(&self, value: VjValue) -> Result<Option<VjValue>, NativeValueError> {
        match value.tag {
            VJ_VALUE_HEAP_HANDLE => {
                if value.is_nullable_heap_handle_sentinel() {
                    return Ok(None);
                }
                self.normalize(value).map(Some)
            }
            VJ_VALUE_FUNCTION_ID => {
                if let Some(handle) = value.as_native_closure_handle(self.arena) {
                    self.normalize(handle).map(Some)
                } else if value.as_function_id().is_some() {
                    Ok(None)
                } else {
                    Err(NativeValueError::InvalidTag)
                }
            }
            VJ_VALUE_NULL if value == VjValue::null() => Ok(None),
            VJ_VALUE_BOOL if value.as_boolean().is_some() => Ok(None),
            VJ_VALUE_INT if value.as_integer().is_some() => Ok(None),
            VJ_VALUE_FLOAT64 if value.as_float64().is_some() => Ok(None),
            VJ_VALUE_HOST_FUNCTION_ID if value.as_host_function_id().is_some() => Ok(None),
            VJ_VALUE_TASK_HANDLE => Ok(None),
            _ => Err(NativeValueError::InvalidTag),
        }
    }

    fn referenced_native_root_parts(
        arena: u32,
        slots: &[Slot],
        value: VjValue,
    ) -> Result<Option<(VjValue, u32)>, NativeValueError> {
        let normalize = |handle| Self::normalize_handle_parts(arena, slots, handle).map(Some);
        match value.tag {
            VJ_VALUE_HEAP_HANDLE => {
                if value.is_nullable_heap_handle_sentinel() {
                    return Ok(None);
                }
                normalize(value)
            }
            VJ_VALUE_FUNCTION_ID => {
                if let Some(handle) = value.as_native_closure_handle(arena) {
                    normalize(handle)
                } else if value.as_function_id().is_some() {
                    Ok(None)
                } else {
                    Err(NativeValueError::InvalidTag)
                }
            }
            VJ_VALUE_NULL if value == VjValue::null() => Ok(None),
            VJ_VALUE_BOOL if value.as_boolean().is_some() => Ok(None),
            VJ_VALUE_INT if value.as_integer().is_some() => Ok(None),
            VJ_VALUE_FLOAT64 if value.as_float64().is_some() => Ok(None),
            VJ_VALUE_HOST_FUNCTION_ID if value.as_host_function_id().is_some() => Ok(None),
            VJ_VALUE_TASK_HANDLE => Ok(None),
            _ => Err(NativeValueError::InvalidTag),
        }
    }

    fn mark_reachable_value_parts(
        arena: u32,
        slots: &[Slot],
        marked_epochs: &mut [u32],
        pending_mark_slots: &mut Vec<u32>,
        epoch: u32,
        value: VjValue,
    ) -> Result<(), NativeValueError> {
        if let Some((_, slot_id)) = Self::referenced_native_root_parts(arena, slots, value)? {
            Self::enqueue_marked_slot(slot_id, epoch, marked_epochs, pending_mark_slots)?;
        }
        Ok(())
    }

    fn normalize_handle_parts(
        arena: u32,
        slots: &[Slot],
        mut handle: VjValue,
    ) -> Result<(VjValue, u32), NativeValueError> {
        if handle.tag != VJ_VALUE_HEAP_HANDLE {
            return Err(NativeValueError::InvalidTag);
        }
        if handle.auxiliary == 0 {
            handle.auxiliary = arena;
        } else if handle.auxiliary != arena {
            return Err(NativeValueError::ForeignArena);
        }
        let slot_id = Self::decode_slot_for_arena(arena, handle)?;
        let slot = slots
            .get(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if slot.retired || slot.generation != (handle.payload >> 32) as u32 {
            return Err(NativeValueError::StaleOrInvalidHandle);
        }
        Ok((handle, slot_id))
    }

    fn begin_collection_epoch(&mut self) -> u32 {
        let next_epoch = self.collection_epoch.wrapping_add(1);
        if next_epoch == 0 {
            self.marked_epochs.fill(0);
            self.collection_epoch = 1;
        } else {
            self.collection_epoch = next_epoch;
        }
        self.pending_mark_slots.clear();
        self.collection_epoch
    }

    fn enqueue_marked_slot(
        slot_id: u32,
        epoch: u32,
        marked_epochs: &mut [u32],
        pending_mark_slots: &mut Vec<u32>,
    ) -> Result<(), NativeValueError> {
        let mark = marked_epochs
            .get_mut(slot_id as usize)
            .ok_or(NativeValueError::StaleOrInvalidHandle)?;
        if *mark != epoch {
            *mark = epoch;
            pending_mark_slots.push(slot_id);
        }
        Ok(())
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

    fn insert_stored(&mut self, value: StoredValue) -> Result<VjValue, NativeValueError> {
        #[cfg(feature = "execution-diagnostics")]
        let diagnostic_kind = match &value {
            StoredValue::Runtime(value) => Self::diagnostic_runtime_value_kind(value),
            StoredValue::NativeArray(_) => "native-array",
            StoredValue::NativeStruct(_) => "native-struct",
        };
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
            let handle = self.handle(slot_id, generation);
            #[cfg(feature = "execution-diagnostics")]
            self.record_diagnostic_allocation(handle, diagnostic_kind, "stored-value-insert");
            return Ok(handle);
        }
        let slot_id = u32::try_from(self.slots.len())
            .ok()
            .filter(|slot_id| {
                slot_id.checked_add(1).is_some_and(|next| {
                    u64::from(next) < crate::native_abi::VJ_NATIVE_CLOSURE_REFERENCE_BIT
                })
            })
            .ok_or(NativeValueError::SlotIdExhausted)?;
        self.slots.push(Slot {
            generation: 0,
            value: Some(value),
            retired: false,
        });
        self.marked_epochs.push(0);
        self.live = live;
        self.allocations_since_sweep = self.allocations_since_sweep.saturating_add(1);
        let handle = self.handle(slot_id, 0);
        #[cfg(feature = "execution-diagnostics")]
        self.record_diagnostic_allocation(handle, diagnostic_kind, "stored-value-insert");
        Ok(handle)
    }

    #[cfg(feature = "execution-diagnostics")]
    fn diagnostic_runtime_value_kind(value: &RuntimeValue) -> &'static str {
        match value {
            RuntimeValue::String(_) => "runtime-string",
            RuntimeValue::Bytes(_) => "runtime-bytes",
            RuntimeValue::Array(_) => "runtime-array",
            RuntimeValue::Object(_) => "runtime-object",
            RuntimeValue::Struct { .. } => "runtime-struct",
            RuntimeValue::Enum { .. } => "runtime-enum",
            RuntimeValue::EnumConstructor { .. } => "runtime-enum-constructor",
            RuntimeValue::HttpRouteIndex(_) => "runtime-http-route-index",
            RuntimeValue::Function(_) => "runtime-function",
            RuntimeValue::Closure(_) => "runtime-closure",
            RuntimeValue::Cell(_) => "runtime-cell",
            RuntimeValue::HostCallable(_) => "runtime-host-callable",
            RuntimeValue::Task(_) => "runtime-task",
            RuntimeValue::Null
            | RuntimeValue::Undefined
            | RuntimeValue::Boolean(_)
            | RuntimeValue::Integer(_)
            | RuntimeValue::Float(_) => "runtime-scalar",
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    fn record_diagnostic_allocation(
        &mut self,
        handle: VjValue,
        kind: &'static str,
        origin: &'static str,
    ) {
        let count = self
            .diagnostic_allocation_counts
            .entry((kind, origin, self.diagnostic_active_function))
            .or_default();
        *count = count.saturating_add(1);
        self.diagnostic_recent_allocations
            .push_back(DiagnosticAllocation {
                payload: handle.payload,
                kind,
                owner: self.diagnostic_active_function,
                source_start: self.diagnostic_active_source_start,
            });
        while self.diagnostic_recent_allocations.len() > 16_384 {
            self.diagnostic_recent_allocations.pop_front();
        }
    }

    #[cfg(feature = "execution-diagnostics")]
    pub(crate) fn diagnostic_allocation_counts(
        &self,
    ) -> Vec<(
        &'static str,
        &'static str,
        Option<crate::cfg_liveness::CfgFunctionIdentity>,
        u64,
    )> {
        self.diagnostic_allocation_counts
            .iter()
            .map(|((kind, origin, owner), count)| (*kind, *origin, *owner, *count))
            .collect()
    }

    fn release_any(&mut self, handle: VjValue) -> Result<(), NativeValueError> {
        let slot_id = self.decode_slot(handle)?;
        #[cfg(feature = "execution-diagnostics")]
        if let Some(value) = self
            .slots
            .get(slot_id as usize)
            .and_then(|slot| slot.value.as_ref())
        {
            let (kind, edges) = match value {
                StoredValue::Runtime(RuntimeValue::Array(_)) => ("runtime-array", Vec::new()),
                StoredValue::Runtime(RuntimeValue::Struct { .. }) => ("runtime-struct", Vec::new()),
                StoredValue::Runtime(_) => ("runtime-value", Vec::new()),
                StoredValue::NativeArray(array) => (
                    "native-array",
                    array.values.iter().map(|value| value.payload).collect(),
                ),
                StoredValue::NativeStruct(value) => (
                    "native-struct",
                    value
                        .fields
                        .iter()
                        .filter(|field| field.value.tag == VJ_VALUE_HEAP_HANDLE)
                        .map(|field| field.value.payload)
                        .collect(),
                ),
            };
            self.diagnostic_recent_releases
                .push_back(DiagnosticRelease {
                    payload: handle.payload,
                    kind,
                    owner: self.diagnostic_active_function,
                    source_start: self.diagnostic_active_source_start,
                    edges,
                });
            while self.diagnostic_recent_releases.len() > 8192 {
                self.diagnostic_recent_releases.pop_front();
            }
        }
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
        match value {
            StoredValue::Runtime(RuntimeValue::Array(values)) => {
                self.array_count -= 1;
                self.array_element_count -= values.len();
            }
            StoredValue::NativeArray(values) => {
                self.array_count -= 1;
                self.array_element_count -= values.values.len();
            }
            StoredValue::Runtime(RuntimeValue::Bytes(value)) => {
                self.byte_payload_count -= 1;
                self.byte_payload_bytes -= value.len();
            }
            StoredValue::Runtime(RuntimeValue::Struct { fields, .. }) => {
                self.struct_count -= 1;
                self.struct_field_count -= fields.len();
            }
            StoredValue::NativeStruct(value) => {
                self.struct_count -= 1;
                self.struct_field_count -= value.fields.len();
            }
            StoredValue::Runtime(RuntimeValue::Enum { payload, .. }) => {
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
        Ok(())
    }

    fn decode_slot(&self, handle: VjValue) -> Result<u32, NativeValueError> {
        Self::decode_slot_for_arena(self.arena, handle)
    }

    fn decode_slot_for_arena(arena: u32, handle: VjValue) -> Result<u32, NativeValueError> {
        if handle.tag != VJ_VALUE_HEAP_HANDLE {
            return Err(NativeValueError::InvalidTag);
        }
        if handle.auxiliary != arena {
            return Err(NativeValueError::ForeignArena);
        }
        (handle.payload as u32)
            .checked_sub(1)
            .ok_or(NativeValueError::StaleOrInvalidHandle)
    }

    fn slot(&self, handle: VjValue) -> Result<&Slot, NativeValueError> {
        let slot_id = self.decode_slot(handle)?;
        Self::slot_for_arena(&self.slots, slot_id, handle)
    }

    fn slot_for_arena(
        slots: &[Slot],
        slot_id: u32,
        handle: VjValue,
    ) -> Result<&Slot, NativeValueError> {
        let slot = slots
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

    #[cfg(feature = "execution-diagnostics")]
    #[test]
    fn array_allocation_diagnostics_keep_insertion_origin() {
        crate::isolate_test!(
            array_allocation_diagnostics_keep_insertion_origin,
            __isolated_body_array_allocation_diagnostics_keep_insertion_origin
        );
    }

    #[cfg(feature = "execution-diagnostics")]
    #[allow(dead_code)]
    fn __isolated_body_array_allocation_diagnostics_keep_insertion_origin() {
        let mut store = NativeValueStore::new().unwrap();
        store.insert_int_array(vec![1, 2]).unwrap();
        store
            .insert_array_with_origin(vec![RuntimeValue::Boolean(true)], "diagnostic-test-origin")
            .unwrap();

        let counts = store.diagnostic_allocation_counts();
        assert!(counts.iter().any(|(kind, origin, _, count)| {
            *kind == "runtime-array" && *origin == "insert-int-array" && *count == 1
        }));
        assert!(counts.iter().any(|(kind, origin, _, count)| {
            *kind == "runtime-array" && *origin == "diagnostic-test-origin" && *count == 1
        }));
    }

    #[test]
    fn typed_native_arrays_preserve_copy_on_write_and_trace_heap_elements() {
        crate::isolate_test!(
            typed_native_arrays_preserve_copy_on_write_and_trace_heap_elements,
            __isolated_body_typed_native_arrays_preserve_copy_on_write_and_trace_heap_elements
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_native_arrays_preserve_copy_on_write_and_trace_heap_elements() {
        use crate::types::{BuiltinType, TypeKind, TypeStore};

        let mut types = TypeStore::new().unwrap();
        let string_type = types
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let mut store = NativeValueStore::new().unwrap();
        let first = store.insert(string("first")).unwrap();
        let second = store.insert(string("second")).unwrap();
        let original = store
            .insert_native_array(
                string_type,
                vec![VjValue {
                    auxiliary: 0,
                    ..first
                }],
            )
            .unwrap();
        let updated = store
            .append_native_array_element(
                original,
                string_type,
                VjValue {
                    auxiliary: 0,
                    ..second
                },
            )
            .unwrap()
            .unwrap();

        assert_eq!(store.array_len(original).unwrap(), 1);
        assert_eq!(store.array_len(updated).unwrap(), 2);
        assert_eq!(store.native_array_type(updated).unwrap(), Some(string_type));
        assert_eq!(
            store
                .native_array_element_if_typed(updated, 0, string_type)
                .unwrap()
                .unwrap()
                .payload,
            first.payload
        );
        assert_eq!(
            store
                .native_array_element_if_typed(updated, 1, string_type)
                .unwrap()
                .unwrap()
                .payload,
            second.payload
        );
        assert_eq!(store.sweep_unrooted(&[updated]).unwrap(), 1);
        assert_eq!(
            store.get(original),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(store.get(first).unwrap(), &string("first"));
        assert_eq!(store.get(second).unwrap(), &string("second"));
        assert_eq!(store.array_count, 1);
        assert_eq!(store.array_element_count, 2);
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
        let equal_value = owner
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
        assert_ne!(handle, equal_value);
        assert_eq!(owner.get(handle).unwrap(), owner.get(equal_value).unwrap());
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
        assert_eq!(owner.live_len(), 2);
    }

    #[test]
    fn nominal_struct_owner_rejects_duplicate_field_names() {
        crate::isolate_test!(
            nominal_struct_owner_rejects_duplicate_field_names,
            __isolated_body_nominal_struct_owner_rejects_duplicate_field_names
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_nominal_struct_owner_rejects_duplicate_field_names() {
        let declaration = crate::semantic::DeclarationId {
            module: crate::module_graph::ModuleId::from_index(3),
            item_index: 9,
        };
        let mut owner = NativeValueStore::new().unwrap();

        assert_eq!(
            owner.insert_nominal_struct(
                declaration,
                Vec::new(),
                vec![
                    ("duplicate".to_owned(), RuntimeValue::Integer(1)),
                    ("duplicate".to_owned(), RuntimeValue::Integer(2)),
                ],
            ),
            Err(NativeValueError::InvalidValue)
        );
        assert_eq!(owner.live_len(), 0);
    }

    #[test]
    fn native_struct_projection_preserves_child_handles_until_owner_sweep() {
        crate::isolate_test!(
            native_struct_projection_preserves_child_handles_until_owner_sweep,
            __isolated_body_native_struct_projection_preserves_child_handles_until_owner_sweep
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_struct_projection_preserves_child_handles_until_owner_sweep() {
        use crate::types::{BuiltinType, TypeKind, TypeStore};

        let mut types = TypeStore::new().unwrap();
        let string_type = types
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let declaration = crate::semantic::DeclarationId {
            module: crate::module_graph::ModuleId::from_index(3),
            item_index: 9,
        };
        let int_type = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let string_struct_type = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: vec![string_type],
            })
            .unwrap();
        let int_struct_type = types
            .intern(TypeKind::Nominal {
                declaration,
                arguments: vec![int_type],
            })
            .unwrap();
        let mut owner = NativeValueStore::new().unwrap();
        let child = owner.insert(string("retained child")).unwrap();
        let child_abi = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 0,
            payload: child.payload,
        };
        let parent = owner
            .insert_native_struct(
                string_struct_type,
                vec![NativeStructField {
                    name: "label".to_owned(),
                    ty: string_type,
                    value: child_abi,
                }],
            )
            .unwrap();

        assert_eq!(owner.get(parent), Err(NativeValueError::InvalidValue));
        assert_eq!(
            owner.native_struct_field(parent, string_struct_type, 0, string_type),
            Ok(Some(child_abi))
        );
        assert_eq!(
            owner.native_struct_field(parent, int_struct_type, 0, string_type),
            Err(NativeValueError::InvalidValue)
        );
        assert_eq!(owner.sweep_unrooted(&[parent]).unwrap(), 0);
        assert_eq!(owner.get(child).unwrap(), &string("retained child"));
        assert_eq!(owner.sweep_unrooted(&[]).unwrap(), 2);
        assert_eq!(owner.live_len(), 0);
    }

    #[test]
    fn sweep_traces_native_array_child_handles() {
        crate::isolate_test!(
            sweep_traces_native_array_child_handles,
            __isolated_body_sweep_traces_native_array_child_handles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweep_traces_native_array_child_handles() {
        use crate::types::{BuiltinType, TypeKind, TypeStore};

        let mut types = TypeStore::new().unwrap();
        let string_type = types
            .intern(TypeKind::Builtin(BuiltinType::String))
            .unwrap();
        let mut store = NativeValueStore::new().unwrap();
        let child = store.insert(string("array child")).unwrap();
        let child_without_arena = VjValue {
            auxiliary: 0,
            ..child
        };
        let unrooted = store.insert(string("sweep this value")).unwrap();
        let array = store
            .insert_native_array(string_type, vec![child_without_arena])
            .unwrap();

        assert_eq!(store.sweep_unrooted(&[array]).unwrap(), 1);
        assert_eq!(store.get(child).unwrap(), &string("array child"));
        assert_eq!(
            store.get(unrooted),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(store.sweep_unrooted(&[child]).unwrap(), 1);
        assert_eq!(store.get(child).unwrap(), &string("array child"));
        assert_eq!(store.live_len(), 1);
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
    fn native_value_sweep_budget_scales_with_retained_live_values() {
        crate::isolate_test!(
            native_value_sweep_budget_scales_with_retained_live_values,
            __isolated_body_native_value_sweep_budget_scales_with_retained_live_values
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_value_sweep_budget_scales_with_retained_live_values() {
        let mut store = NativeValueStore::new().unwrap();
        let mut roots = (0..NATIVE_VALUE_SWEEP_INTERVAL)
            .map(|index| store.insert(string(&index.to_string())).unwrap())
            .collect::<Vec<_>>();

        assert_eq!(store.sweep_unrooted(&roots).unwrap(), 0);
        assert_eq!(store.live_len(), roots.len());
        assert_eq!(
            store.next_sweep_allocation_threshold,
            NATIVE_VALUE_SWEEP_INTERVAL
        );

        for index in 0..NATIVE_VALUE_SWEEP_INTERVAL - 1 {
            store.insert(string(&format!("transient-{index}"))).unwrap();
        }
        assert!(!store.collection_due());
        store.insert(string("last-before-sweep")).unwrap();
        assert!(store.collection_due());
        assert_eq!(
            store.sweep_unrooted(&roots).unwrap(),
            NATIVE_VALUE_SWEEP_INTERVAL
        );
        assert_eq!(store.live_len(), roots.len());
        assert!(roots.iter().all(|root| store.get(*root).is_ok()));

        roots.extend(
            (0..40_000).map(|index| store.insert(string(&format!("retained-{index}"))).unwrap()),
        );
        assert_eq!(store.sweep_unrooted(&roots).unwrap(), 0);
        assert_eq!(store.next_sweep_allocation_threshold, roots.len() / 4);
        for index in 0..roots.len() / 4 - 1 {
            store
                .insert(string(&format!("live-scaled-{index}")))
                .unwrap();
        }
        assert!(!store.collection_due());
        store.insert(string("live-scaled-boundary")).unwrap();
        assert!(store.collection_due());
        assert_eq!(store.sweep_unrooted(&roots).unwrap(), roots.len() / 4);
        assert!(roots.iter().all(|root| store.get(*root).is_ok()));
    }

    #[test]
    fn sweeping_marks_duplicate_roots_by_current_slot_generation() {
        crate::isolate_test!(
            sweeping_marks_duplicate_roots_by_current_slot_generation,
            __isolated_body_sweeping_marks_duplicate_roots_by_current_slot_generation
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweeping_marks_duplicate_roots_by_current_slot_generation() {
        let mut store = NativeValueStore::new().unwrap();
        let stale = store.insert(string("stale generation")).unwrap();
        assert_eq!(store.sweep_unrooted(&[]).unwrap(), 1);

        let current = store.insert(string("current generation")).unwrap();
        assert_eq!(current.payload as u32, stale.payload as u32);
        assert_ne!(current.payload >> 32, stale.payload >> 32);
        assert_eq!(store.sweep_unrooted(&[current, current]).unwrap(), 0);
        assert_eq!(store.get(current).unwrap(), &string("current generation"));
        assert_eq!(
            store.get(stale),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(store.sweep_unrooted(&[]).unwrap(), 1);
        assert_eq!(
            store.get(current),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
    }

    #[test]
    fn sweep_epoch_wrap_clears_previous_slot_marks() {
        crate::isolate_test!(
            sweep_epoch_wrap_clears_previous_slot_marks,
            __isolated_body_sweep_epoch_wrap_clears_previous_slot_marks
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_sweep_epoch_wrap_clears_previous_slot_marks() {
        let mut store = NativeValueStore::new().unwrap();
        let dead = store.insert(string("unrooted before wrap")).unwrap();
        let native = store.insert_int_array(vec![1, 2]).unwrap();
        assert_eq!(store.marked_epochs.len(), store.slots.len());
        let dead_slot = (dead.payload as u32 - 1) as usize;
        store.collection_epoch = u32::MAX;
        store.marked_epochs[dead_slot] = 1;

        assert_eq!(store.sweep_unrooted(&[native]).unwrap(), 1);
        assert_eq!(store.collection_epoch, 1);
        assert_eq!(store.marked_epochs[dead_slot], 0);
        assert_eq!(store.live_len(), 1);
        assert_eq!(store.marked_epochs.len(), store.slots.len());
        assert_eq!(store.array_len(native).unwrap(), 2);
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
        let other = store
            .insert(string("also kept until the next sweep"))
            .unwrap();
        let invalid = VjValue { tag: 0, ..value };

        assert_eq!(
            store.sweep_unrooted(&[value, invalid]),
            Err(NativeValueError::InvalidTag)
        );
        assert_eq!(store.get(value).unwrap(), &string("kept"));
        assert_eq!(
            store.get(other).unwrap(),
            &string("also kept until the next sweep")
        );
        assert_eq!(store.sweep_unrooted(&[]).unwrap(), 2);
        assert_eq!(
            store.get(value),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
        assert_eq!(
            store.get(other),
            Err(NativeValueError::StaleOrInvalidHandle)
        );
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
