//! Session-scoped handles for Rust runtime values used by generated code.
//!
//! The ABI exposes only an arena identity and a generational slot. Runtime
//! values remain owned by this table and are never represented by Rust
//! pointers or enum layout in generated code. Activation root maps and scoped
//! helper-root snapshots select live slots at native safepoints.
#![allow(dead_code)] // Generated dynamic-value lowering is still incomplete.

use crate::execution::RuntimeValue;
use crate::native_abi::{VJ_VALUE_HEAP_HANDLE, VjValue};
use std::collections::{HashMap, HashSet};
use std::sync::Arc;
use std::sync::atomic::{AtomicU32, Ordering};

static NEXT_NATIVE_VALUE_ARENA: AtomicU32 = AtomicU32::new(1);

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub(crate) enum NativeValueError {
    ArenaIdExhausted,
    SlotIdExhausted,
    InvalidTag,
    ForeignArena,
    StaleOrInvalidHandle,
}

struct Slot {
    generation: u32,
    value: Option<RuntimeValue>,
    retired: bool,
}

/// Owns dynamic Rust values referenced by one native execution session.
///
/// Handles are capabilities: they may only be decoded by the arena that
/// created them. A slot stays owned until its activation releases the handle;
/// root-map integration must release dead values at CFG-proven last uses.
pub(crate) struct NativeValueStore {
    arena: u32,
    slots: Vec<Slot>,
    free: Vec<u32>,
    live: usize,
    interned_strings: HashMap<Arc<str>, VjValue>,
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
            interned_strings: HashMap::new(),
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
            return Ok(self.handle(slot_id, generation));
        }

        let slot_id =
            u32::try_from(self.slots.len()).map_err(|_| NativeValueError::SlotIdExhausted)?;
        self.slots.push(Slot {
            generation: 0,
            value: Some(value),
            retired: false,
        });
        self.live = live;
        Ok(self.handle(slot_id, 0))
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
    /// snapshot. Source literals remain in the intern table only while their
    /// owner has published them as roots.
    pub(crate) fn sweep_unrooted(&mut self, roots: &[VjValue]) -> Result<usize, NativeValueError> {
        let mut live_handles = HashSet::with_capacity(roots.len());
        for root in roots {
            let normalized = self.normalize(*root)?;
            live_handles.insert(normalized.payload);
        }

        self.interned_strings
            .retain(|_, handle| live_handles.contains(&handle.payload));

        let dead_handles = self
            .slots
            .iter()
            .enumerate()
            .filter_map(|(slot_id, slot)| {
                let value = slot.value.as_ref()?;
                let payload = (u64::from(slot.generation) << 32) | slot_id as u64;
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
        Ok(reclaimed)
    }

    fn handle(&self, slot: u32, generation: u32) -> VjValue {
        VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: self.arena,
            payload: (u64::from(generation) << 32) | u64::from(slot),
        }
    }

    fn decode_slot(&self, handle: VjValue) -> Result<u32, NativeValueError> {
        if handle.tag != VJ_VALUE_HEAP_HANDLE {
            return Err(NativeValueError::InvalidTag);
        }
        if handle.auxiliary != self.arena {
            return Err(NativeValueError::ForeignArena);
        }
        Ok(handle.payload as u32)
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
    fn reused_slots_advance_generation_and_reject_stale_handles() {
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
        let mut first = NativeValueStore::new().unwrap();
        let second = NativeValueStore::new().unwrap();
        let handle = first.insert(string("owned")).unwrap();

        assert_eq!(second.get(handle), Err(NativeValueError::ForeignArena));
        let invalid_tag = VjValue { tag: 0, ..handle };
        assert_eq!(first.get(invalid_tag), Err(NativeValueError::InvalidTag));
    }

    #[test]
    fn mutable_access_changes_the_owned_runtime_value() {
        let mut store = NativeValueStore::new().unwrap();
        let handle = store.insert(string("before")).unwrap();
        *store.get_mut(handle).unwrap() = string("after");
        assert_eq!(store.get(handle).unwrap(), &string("after"));
    }

    #[test]
    fn sweep_reclaims_unrooted_handles_and_removes_their_literal_intern_entries() {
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
    fn sweep_rejects_invalid_roots_without_releasing_live_values() {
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
        let mut store = NativeValueStore::new().unwrap();
        let initial = store.insert(string("last generation")).unwrap();
        store.slots[initial.payload as u32 as usize].generation = u32::MAX;
        let final_generation = store.handle(initial.payload as u32, u32::MAX);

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
