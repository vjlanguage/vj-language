//! Runtime-owned stable-handle heap with cycle-safe mark/sweep collection.
//!
//! The heap does not decide which runtime values are roots or which objects
//! point to other objects. The execution-state owner supplies both policies
//! at a safepoint, keeping runtime ownership and heap mechanics separate.

use std::collections::HashSet;
use std::sync::atomic::{AtomicU64, Ordering};

static NEXT_HEAP_ARENA: AtomicU64 = AtomicU64::new(1);

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct HeapId {
    arena: u64,
    slot: u32,
    generation: u32,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum HeapError {
    ArenaIdExhausted,
    SlotIdExhausted,
    ForeignOrStaleHandle,
    InvalidMarkSet,
}

struct Slot<T> {
    generation: u32,
    value: Option<T>,
    retired: bool,
}

/// Stable, non-moving object slots. A collection is a full stop-the-world
/// mark/sweep pass over roots supplied by the single execution-state owner.
pub struct ManagedHeap<T> {
    arena: u64,
    slots: Vec<Slot<T>>,
    free: Vec<u32>,
    live: usize,
}

impl<T> ManagedHeap<T> {
    pub fn new() -> Result<Self, HeapError> {
        let arena = NEXT_HEAP_ARENA
            .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |current| {
                current.checked_add(1)
            })
            .map_err(|_| HeapError::ArenaIdExhausted)?;
        Ok(Self {
            arena,
            slots: Vec::new(),
            free: Vec::new(),
            live: 0,
        })
    }

    pub fn allocate(&mut self, value: T) -> Result<HeapId, HeapError> {
        self.live = self.live.checked_add(1).ok_or(HeapError::SlotIdExhausted)?;
        if let Some(slot_id) = self.free.pop() {
            let slot = &mut self.slots[slot_id as usize];
            debug_assert!(!slot.retired && slot.value.is_none());
            slot.value = Some(value);
            return Ok(HeapId {
                arena: self.arena,
                slot: slot_id,
                generation: slot.generation,
            });
        }

        let slot_id = u32::try_from(self.slots.len()).map_err(|_| {
            self.live -= 1;
            HeapError::SlotIdExhausted
        })?;
        self.slots.push(Slot {
            generation: 0,
            value: Some(value),
            retired: false,
        });
        Ok(HeapId {
            arena: self.arena,
            slot: slot_id,
            generation: 0,
        })
    }

    pub fn get(&self, id: HeapId) -> Result<&T, HeapError> {
        let slot = self.slot(id)?;
        slot.value.as_ref().ok_or(HeapError::ForeignOrStaleHandle)
    }

    pub fn get_mut(&mut self, id: HeapId) -> Result<&mut T, HeapError> {
        let slot = self.slot_mut(id)?;
        slot.value.as_mut().ok_or(HeapError::ForeignOrStaleHandle)
    }

    pub fn live_len(&self) -> usize {
        self.live
    }

    pub(crate) fn slot_len(&self) -> usize {
        self.slots.len()
    }

    pub(crate) fn mark_slot_for_collection(
        &self,
        id: HeapId,
        marked: &mut [u8],
    ) -> Result<bool, HeapError> {
        if marked.len() != self.slots.len() {
            return Err(HeapError::InvalidMarkSet);
        }
        self.slot(id)?;
        let mark = &mut marked[id.slot as usize];
        if *mark != 0 {
            return Ok(false);
        }
        *mark = 1;
        Ok(true)
    }

    /// Trace references from live objects using an iterative worklist, then
    /// reclaim every unreachable object. Cycles are reclaimed because reach-
    /// ability, rather than reference counts, determines liveness.
    pub fn collect(
        &mut self,
        roots: impl IntoIterator<Item = HeapId>,
        mut visit_children: impl FnMut(&T, &mut Vec<HeapId>),
    ) -> Result<usize, HeapError> {
        let mut marked = vec![false; self.slots.len()];
        let mut pending = roots.into_iter().collect::<Vec<_>>();
        while let Some(id) = pending.pop() {
            let slot = self.slot(id)?;
            if slot.value.is_none() || marked[id.slot as usize] {
                continue;
            }
            marked[id.slot as usize] = true;
            visit_children(
                slot.value.as_ref().expect("checked live slot"),
                &mut pending,
            );
        }

        let mut reclaimed = 0;
        for (index, slot) in self.slots.iter_mut().enumerate() {
            if slot.value.is_none() || marked[index] {
                continue;
            }
            drop(slot.value.take());
            reclaimed += 1;
            if let Some(next_generation) = slot.generation.checked_add(1) {
                slot.generation = next_generation;
                self.free.push(index as u32);
            } else {
                slot.retired = true;
            }
        }
        self.live -= reclaimed;
        Ok(reclaimed)
    }

    /// Reclaim objects using marks produced by an owner-managed graph traversal.
    pub fn sweep_marked(&mut self, marked: &HashSet<HeapId>) -> Result<usize, HeapError> {
        for id in marked {
            self.slot(*id)?;
        }
        let mut reclaimed = 0;
        for (index, slot) in self.slots.iter_mut().enumerate() {
            if slot.value.is_none() {
                continue;
            }
            let id = HeapId {
                arena: self.arena,
                slot: index as u32,
                generation: slot.generation,
            };
            if marked.contains(&id) {
                continue;
            }
            drop(slot.value.take());
            reclaimed += 1;
            if let Some(next_generation) = slot.generation.checked_add(1) {
                slot.generation = next_generation;
                self.free.push(index as u32);
            } else {
                slot.retired = true;
            }
        }
        self.live -= reclaimed;
        Ok(reclaimed)
    }

    pub(crate) fn sweep_marked_slots(&mut self, marked: &[u8]) -> Result<usize, HeapError> {
        if marked.len() != self.slots.len() || marked.iter().any(|mark| *mark > 1) {
            return Err(HeapError::InvalidMarkSet);
        }
        let mut reclaimed = 0;
        for (index, slot) in self.slots.iter_mut().enumerate() {
            if slot.value.is_none() || marked[index] != 0 {
                continue;
            }
            drop(slot.value.take());
            reclaimed += 1;
            if let Some(next_generation) = slot.generation.checked_add(1) {
                slot.generation = next_generation;
                self.free.push(index as u32);
            } else {
                slot.retired = true;
            }
        }
        self.live -= reclaimed;
        Ok(reclaimed)
    }

    fn slot(&self, id: HeapId) -> Result<&Slot<T>, HeapError> {
        if id.arena != self.arena {
            return Err(HeapError::ForeignOrStaleHandle);
        }
        let slot = self
            .slots
            .get(id.slot as usize)
            .ok_or(HeapError::ForeignOrStaleHandle)?;
        if slot.generation != id.generation {
            return Err(HeapError::ForeignOrStaleHandle);
        }
        Ok(slot)
    }

    fn slot_mut(&mut self, id: HeapId) -> Result<&mut Slot<T>, HeapError> {
        if id.arena != self.arena {
            return Err(HeapError::ForeignOrStaleHandle);
        }
        let slot = self
            .slots
            .get_mut(id.slot as usize)
            .ok_or(HeapError::ForeignOrStaleHandle)?;
        if slot.generation != id.generation {
            return Err(HeapError::ForeignOrStaleHandle);
        }
        Ok(slot)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[derive(Debug, Eq, PartialEq)]
    struct Node(Vec<HeapId>);

    #[test]
    fn collection_preserves_roots_and_reclaims_unreachable_cycles() {
        crate::isolate_test!(
            collection_preserves_roots_and_reclaims_unreachable_cycles,
            __isolated_body_collection_preserves_roots_and_reclaims_unreachable_cycles
        );
    }

    #[test]
    fn marked_sweep_preserves_live_roots_and_reclaims_unmarked_cycles() {
        crate::isolate_test!(
            marked_sweep_preserves_live_roots_and_reclaims_unmarked_cycles,
            __isolated_body_marked_sweep_preserves_live_roots_and_reclaims_unmarked_cycles
        );
    }

    #[test]
    fn slot_marks_preserve_live_roots_and_reclaim_unmarked_cycles() {
        crate::isolate_test!(
            slot_marks_preserve_live_roots_and_reclaim_unmarked_cycles,
            __isolated_body_slot_marks_preserve_live_roots_and_reclaim_unmarked_cycles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_slot_marks_preserve_live_roots_and_reclaim_unmarked_cycles() {
        let mut heap = ManagedHeap::new().unwrap();
        let live = heap.allocate(Node(Vec::new())).unwrap();
        let orphan_left = heap.allocate(Node(Vec::new())).unwrap();
        let orphan_right = heap.allocate(Node(vec![orphan_left])).unwrap();
        heap.get_mut(orphan_left).unwrap().0.push(orphan_right);
        let mut marks = vec![0; 3];

        assert_eq!(heap.mark_slot_for_collection(live, &mut marks), Ok(true));
        assert_eq!(heap.mark_slot_for_collection(live, &mut marks), Ok(false));
        assert_eq!(heap.sweep_marked_slots(&marks), Ok(2));
        assert_eq!(heap.live_len(), 1);
        assert_eq!(heap.get(live), Ok(&Node(Vec::new())));
        assert_eq!(heap.get(orphan_left), Err(HeapError::ForeignOrStaleHandle));
        assert_eq!(heap.get(orphan_right), Err(HeapError::ForeignOrStaleHandle));
    }

    #[allow(dead_code)]
    fn __isolated_body_marked_sweep_preserves_live_roots_and_reclaims_unmarked_cycles() {
        let mut heap = ManagedHeap::new().unwrap();
        let live = heap.allocate(Node(Vec::new())).unwrap();
        let orphan_left = heap.allocate(Node(Vec::new())).unwrap();
        let orphan_right = heap.allocate(Node(vec![orphan_left])).unwrap();
        heap.get_mut(orphan_left).unwrap().0.push(orphan_right);

        let marks = HashSet::from([live]);
        assert_eq!(heap.sweep_marked(&marks), Ok(2));
        assert_eq!(heap.live_len(), 1);
        assert_eq!(heap.get(live), Ok(&Node(Vec::new())));
        assert_eq!(heap.get(orphan_left), Err(HeapError::ForeignOrStaleHandle));
        assert_eq!(heap.get(orphan_right), Err(HeapError::ForeignOrStaleHandle));
    }

    #[allow(dead_code)]
    fn __isolated_body_collection_preserves_roots_and_reclaims_unreachable_cycles() {
        let mut heap = ManagedHeap::new().unwrap();
        let left = heap.allocate(Node(Vec::new())).unwrap();
        let right = heap.allocate(Node(vec![left])).unwrap();
        heap.get_mut(left).unwrap().0.push(right);
        let orphan_left = heap.allocate(Node(Vec::new())).unwrap();
        let orphan_right = heap.allocate(Node(vec![orphan_left])).unwrap();
        heap.get_mut(orphan_left).unwrap().0.push(orphan_right);

        assert_eq!(
            heap.collect([left], |node, children| children.extend(&node.0)),
            Ok(2)
        );
        assert_eq!(heap.live_len(), 2);
        assert_eq!(heap.get(left), Ok(&Node(vec![right])));
        assert_eq!(heap.get(right), Ok(&Node(vec![left])));
        assert_eq!(heap.get(orphan_left), Err(HeapError::ForeignOrStaleHandle));
    }

    #[test]
    fn reused_slots_reject_stale_and_foreign_handles() {
        crate::isolate_test!(
            reused_slots_reject_stale_and_foreign_handles,
            __isolated_body_reused_slots_reject_stale_and_foreign_handles
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_reused_slots_reject_stale_and_foreign_handles() {
        let mut heap = ManagedHeap::new().unwrap();
        let stale = heap.allocate(7_u8).unwrap();
        assert_eq!(heap.collect([], |_, _| {}), Ok(1));
        let replacement = heap.allocate(9_u8).unwrap();
        assert_eq!(stale.slot, replacement.slot);
        assert_ne!(stale.generation, replacement.generation);
        assert_eq!(heap.get(stale), Err(HeapError::ForeignOrStaleHandle));
        assert_eq!(heap.get(replacement), Ok(&9));

        let other = ManagedHeap::<u8>::new().unwrap();
        assert_eq!(other.get(replacement), Err(HeapError::ForeignOrStaleHandle));
    }
}
