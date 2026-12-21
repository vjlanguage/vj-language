//! Backward dataflow over typed CFG for values that survive async suspension.
//!
//! This is the replacement frame-layout analysis. It treats lexical locals and
//! SSA temporaries separately and accounts for phi operands on predecessor
//! edges, as required by conventional SSA liveness.

use crate::cfg_ir::{
    CfgBlockId, CfgInstructionKind, CfgLiteral, CfgTerminator, CfgValue, CfgValueId, LocalSlotId,
    TypedCfgFunction, TypedCfgProgram,
};
use crate::semantic::{MethodDeclarationId, DeclarationId, LocalBindingId};
use crate::typed_hir::{CaptureMode, ClosureCodeId};
use crate::types::TypeId;
use std::collections::{BTreeSet, HashMap, HashSet, VecDeque};

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct CfgFunctionLiveness {
    pub function: CfgFunctionIdentity,
    pub suspensions: Vec<CfgSuspensionLiveness>,
    /// Values and locals that must survive a native async-call handoff. The
    /// call result is included when it is live after the call, so resumed code
    /// can continue after the call site without executing it a second time.
    pub call_continuations: Vec<CfgCallContinuationLiveness>,
    pub local_slots: Vec<CfgLocalSlot>,
    pub value_slots: Vec<CfgValueSlot>,
    pub safepoints: Vec<CfgSafepointLiveness>,
    pub terminator_safepoints: Vec<CfgSafepointLiveness>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct CfgCallContinuationLiveness {
    pub block: CfgBlockId,
    pub instruction_index: usize,
    pub live_slots: Vec<CfgLocalSlot>,
    pub live_values: Vec<CfgValue>,
}

/// Backwards-compatible name for consumers that only inspect suspension data.
pub type CfgAsyncFunctionLiveness = CfgFunctionLiveness;

#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub enum CfgFunctionIdentity {
    Declaration(DeclarationId),
    Method(MethodDeclarationId),
    Closure(ClosureCodeId),
}

impl CfgFunctionIdentity {
    pub(crate) fn of(function: &TypedCfgFunction) -> Option<Self> {
        function.method.map(Self::Method)
            .or_else(|| function.declaration.map(Self::Declaration))
            .or_else(|| function.closure_code.map(Self::Closure))
    }
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct CfgSuspensionLiveness {
    pub block: CfgBlockId,
    pub resume: CfgBlockId,
    pub cancel: CfgBlockId,
    /// The awaited task is retained by the pending-task state machine, not as a
    /// normal SSA spill slot.
    pub awaited_task: CfgValue,
    /// Semantic identities retained for diagnostics and analysis consumers.
    pub live_locals: Vec<LocalBindingId>,
    /// Dense frame slots used by the runtime at suspension.
    pub live_slots: Vec<LocalSlotId>,
    pub live_values: Vec<CfgValue>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct CfgLocalSlot {
    pub binding: LocalBindingId,
    pub slot: LocalSlotId,
    pub ty: TypeId,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct CfgValueSlot {
    pub value: CfgValue,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct CfgSafepointLiveness {
    pub block: CfgBlockId,
    pub instruction_index: usize,
    pub live_slots: Vec<CfgLocalSlot>,
    pub live_values: Vec<CfgValue>,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum CfgLivenessError {
    MissingDeclaration,
    MissingLocalType,
    MissingValueType,
    InvalidControlFlow,
}

#[derive(Clone, Default)]
struct LiveSet {
    locals: HashSet<LocalSlotId>,
    values: HashSet<CfgValueId>,
}

impl LiveSet {
    fn union_with(&mut self, other: &Self) -> bool {
        let mut changed = false;
        for local in &other.locals {
            changed |= self.locals.insert(*local);
        }
        for value in &other.values {
            changed |= self.values.insert(*value);
        }
        changed
    }

    fn remove_defs(&mut self, defs: &Self) {
        self.locals.retain(|item| !defs.locals.contains(item));
        self.values.retain(|item| !defs.values.contains(item));
    }

    fn union_successor(&mut self, successor: &Self, phi_defs: &HashSet<CfgValueId>) {
        self.locals.extend(successor.locals.iter().copied());
        self.values.extend(
            successor
                .values
                .iter()
                .copied()
                .filter(|value| !phi_defs.contains(value)),
        );
    }
}

#[derive(Default)]
struct BlockFacts {
    uses: LiveSet,
    defs: LiveSet,
    phi_defs: HashSet<CfgValueId>,
    phi_edge_uses: HashMap<CfgBlockId, LiveSet>,
}

/// Compute precise local and temporary spills at every async suspension.
pub fn analyze_cfg_async_liveness(
    program: &TypedCfgProgram,
) -> Result<Vec<CfgAsyncFunctionLiveness>, CfgLivenessError> {
    analyze_cfg_liveness(program, |function| {
        function
            .blocks
            .iter()
            .any(|block| matches!(&block.terminator, CfgTerminator::Suspend { .. }))
    })
}

/// Compute precise local and SSA liveness at runtime-helper safepoints for all
/// named functions and closure bodies in the checked CFG.
pub fn analyze_cfg_function_liveness(
    program: &TypedCfgProgram,
) -> Result<Vec<CfgFunctionLiveness>, CfgLivenessError> {
    analyze_cfg_liveness(program, |_| true)
}

fn analyze_cfg_liveness(
    program: &TypedCfgProgram,
    mut include: impl FnMut(&TypedCfgFunction) -> bool,
) -> Result<Vec<CfgFunctionLiveness>, CfgLivenessError> {
    let mut output = Vec::new();
    for module in program.modules.iter() {
        for function in module
            .functions
            .iter()
            .chain(module.closures.iter())
            .filter(|function| include(function))
        {
            output.push(analyze_function(function)?);
        }
    }
    Ok(output)
}

/// Attach ownership-transfer facts to CFG call operands. A value is transferred
/// only when it is dead after the call and appears exactly once among that
/// call's operands. The latter condition prevents moving one SSA slot twice.
pub fn annotate_cfg_call_ownership(program: &mut TypedCfgProgram) -> Result<(), CfgLivenessError> {
    for module in Arc::make_mut(&mut program.modules) {
        if let Some(initializer) = &mut module.initializer {
            annotate_function_call_ownership(initializer)?;
        }
        for function in module
            .functions
            .iter_mut()
            .chain(module.closures.iter_mut())
        {
            annotate_function_call_ownership(function)?;
        }
    }
    Ok(())
}

/// Recompute call transfer facts when validating a portable CFG artifact.
pub(crate) fn validate_cfg_call_ownership(
    function: &TypedCfgFunction,
) -> Result<bool, CfgLivenessError> {
    let expected = expected_call_argument_transfers(function)?;
    for (block, expected_instructions) in function.blocks.iter().zip(expected) {
        for (instruction, expected_arguments) in
            block.instructions.iter().zip(expected_instructions)
        {
            let CfgInstructionKind::Call { arguments, .. } = &instruction.kind else {
                continue;
            };
            let Some(expected_arguments) = expected_arguments else {
                continue;
            };
            if arguments
                .iter()
                .zip(expected_arguments)
                .any(|(argument, expected)| argument.transfer != expected)
            {
                return Ok(false);
            }
        }
    }
    Ok(true)
}

use std::sync::Arc;

fn annotate_function_call_ownership(
    function: &mut TypedCfgFunction,
) -> Result<(), CfgLivenessError> {
    let expected = expected_call_argument_transfers(function)?;
    for (block, expected_instructions) in function.blocks.iter_mut().zip(expected) {
        for (instruction, expected_arguments) in
            block.instructions.iter_mut().zip(expected_instructions)
        {
            let CfgInstructionKind::Call { arguments, .. } = &mut instruction.kind else {
                continue;
            };
            let Some(expected_arguments) = expected_arguments else {
                continue;
            };
            for (argument, transfer) in arguments.iter_mut().zip(expected_arguments) {
                argument.transfer = transfer;
            }
        }
    }
    Ok(())
}

fn expected_call_argument_transfers(
    function: &TypedCfgFunction,
) -> Result<Vec<Vec<Option<Vec<bool>>>>, CfgLivenessError> {
    if function.blocks.is_empty() || function.entry.0 >= function.blocks.len() {
        return Err(CfgLivenessError::InvalidControlFlow);
    }

    let mut facts = Vec::with_capacity(function.blocks.len());
    for block in &function.blocks {
        let mut block_facts = BlockFacts::default();
        for instruction in &block.instructions {
            if let Some(result) = instruction.result {
                block_facts.defs.values.insert(result.id);
            }
            if let CfgInstructionKind::Phi(inputs) = &instruction.kind {
                let result = instruction
                    .result
                    .ok_or(CfgLivenessError::InvalidControlFlow)?;
                block_facts.phi_defs.insert(result.id);
                for input in inputs {
                    if input.predecessor.0 >= function.blocks.len() {
                        return Err(CfgLivenessError::InvalidControlFlow);
                    }
                    block_facts
                        .phi_edge_uses
                        .entry(input.predecessor)
                        .or_default()
                        .values
                        .insert(input.value.id);
                }
            } else {
                let (_, values) = instruction_uses(&instruction.kind);
                record_uses(&mut block_facts, [], values);
            }
        }
        let (_, values) = terminator_uses(&block.terminator);
        record_uses(&mut block_facts, [], values);
        facts.push(block_facts);
    }

    let mut predecessors = vec![Vec::new(); facts.len()];
    for (index, block) in function.blocks.iter().enumerate() {
        for successor in block.successors() {
            if successor.0 >= facts.len() {
                return Err(CfgLivenessError::InvalidControlFlow);
            }
            predecessors[successor.0].push(index);
        }
    }
    let mut live_in = vec![LiveSet::default(); facts.len()];
    let mut live_out = vec![LiveSet::default(); facts.len()];
    let mut work = (0..facts.len()).rev().collect::<VecDeque<_>>();
    let mut queued = vec![true; facts.len()];
    while let Some(index) = work.pop_front() {
        queued[index] = false;
        let mut out = LiveSet::default();
        for successor in function.blocks[index].successors() {
            out.union_successor(&live_in[successor.0], &facts[successor.0].phi_defs);
            if let Some(phi_uses) = facts[successor.0].phi_edge_uses.get(&CfgBlockId(index)) {
                out.union_with(phi_uses);
            }
        }
        let mut input = out.clone();
        input.remove_defs(&facts[index].defs);
        input.union_with(&facts[index].uses);
        if same_live_set(&out, &live_out[index]) && same_live_set(&input, &live_in[index]) {
            continue;
        }
        live_out[index] = out;
        live_in[index] = input;
        for predecessor in &predecessors[index] {
            if !queued[*predecessor] {
                queued[*predecessor] = true;
                work.push_back(*predecessor);
            }
        }
    }

    let mut output = function
        .blocks
        .iter()
        .map(|block| vec![None; block.instructions.len()])
        .collect::<Vec<_>>();
    for (block_index, block) in function.blocks.iter().enumerate() {
        let mut live = live_out[block_index].clone();
        let (_, terminal_uses) = terminator_uses(&block.terminator);
        for value in terminal_uses {
            live.values.insert(value.id);
        }

        for (instruction_index, instruction) in block.instructions.iter().enumerate().rev() {
            if let CfgInstructionKind::Call { arguments, .. } = &instruction.kind {
                let mut counts = HashMap::<CfgValueId, usize>::new();
                for argument in arguments {
                    *counts.entry(argument.value.id).or_default() += 1;
                }
                output[block_index][instruction_index] = Some(
                    arguments
                        .iter()
                        .map(|argument| {
                            !live.values.contains(&argument.value.id)
                                && counts.get(&argument.value.id) == Some(&1)
                        })
                        .collect(),
                );
            }

            if let Some(result) = instruction.result {
                live.values.remove(&result.id);
            }
            if !matches!(&instruction.kind, CfgInstructionKind::Phi(_)) {
                let (_, values) = instruction_uses(&instruction.kind);
                for value in values {
                    live.values.insert(value.id);
                }
            }
        }
    }
    Ok(output)
}

fn analyze_function(
    function: &TypedCfgFunction,
) -> Result<CfgAsyncFunctionLiveness, CfgLivenessError> {
    let identity = CfgFunctionIdentity::of(function).ok_or(CfgLivenessError::MissingDeclaration)?;
    if function.blocks.is_empty() || function.entry.0 >= function.blocks.len() {
        return Err(CfgLivenessError::InvalidControlFlow);
    }
    let local_by_slot = function
        .locals
        .iter()
        .map(|local| (local.slot, local))
        .collect::<HashMap<_, _>>();
    // Storing through a shared capture reads the slot's cell handle.
    let mut shared_cell_slots = HashSet::new();
    for capture in &function.captures {
        if capture.mode == CaptureMode::SharedCell {
            shared_cell_slots.insert(
                function
                    .slot_for_binding(capture.binding)
                    .ok_or(CfgLivenessError::MissingLocalType)?,
            );
        }
    }
    let mut value_types = HashMap::<CfgValueId, TypeId>::new();
    let mut facts = Vec::with_capacity(function.blocks.len());
    for block in &function.blocks {
        let mut block_facts = BlockFacts::default();
        for instruction in &block.instructions {
            if let Some(result) = instruction.result {
                value_types.insert(result.id, result.ty);
                block_facts.defs.values.insert(result.id);
            }
            match &instruction.kind {
                CfgInstructionKind::Phi(inputs) => {
                    let result = instruction
                        .result
                        .ok_or(CfgLivenessError::InvalidControlFlow)?;
                    block_facts.phi_defs.insert(result.id);
                    for input in inputs {
                        if input.predecessor.0 >= function.blocks.len() {
                            return Err(CfgLivenessError::InvalidControlFlow);
                        }
                        value_types.insert(input.value.id, input.value.ty);
                        block_facts
                            .phi_edge_uses
                            .entry(input.predecessor)
                            .or_default()
                            .values
                            .insert(input.value.id);
                    }
                }
                _ => {
                    let (locals, values) = instruction_uses(&instruction.kind);
                    record_uses(&mut block_facts, locals, values);
                }
            }
            if let CfgInstructionKind::LoadLocal(slot) = &instruction.kind
                && !block_facts.defs.locals.contains(slot)
            {
                block_facts.uses.locals.insert(*slot);
            }
            if let CfgInstructionKind::StoreLocal { slot, .. } = &instruction.kind {
                if shared_cell_slots.contains(slot) && !block_facts.defs.locals.contains(slot) {
                    block_facts.uses.locals.insert(*slot);
                }
                block_facts.defs.locals.insert(*slot);
            }
            if let CfgInstructionKind::ArrayAppend { slot, .. }
            | CfgInstructionKind::ArraySet { slot, .. }
            | CfgInstructionKind::StructSet { slot, .. } = &instruction.kind
            {
                if !block_facts.defs.locals.contains(slot) {
                    block_facts.uses.locals.insert(*slot);
                }
                block_facts.defs.locals.insert(*slot);
            }
        }
        let (locals, values) = terminator_uses(&block.terminator);
        record_uses(&mut block_facts, locals, values);
        if let CfgTerminator::Suspend { task, .. } = &block.terminator {
            value_types.insert(task.id, task.ty);
        }
        facts.push(block_facts);
    }

    let mut predecessors = vec![Vec::new(); facts.len()];
    for (index, block) in function.blocks.iter().enumerate() {
        for successor in block.successors() {
            if successor.0 >= facts.len() {
                return Err(CfgLivenessError::InvalidControlFlow);
            }
            predecessors[successor.0].push(index);
        }
    }
    let mut live_in = vec![LiveSet::default(); facts.len()];
    let mut live_out = vec![LiveSet::default(); facts.len()];
    let mut work = (0..facts.len()).rev().collect::<VecDeque<_>>();
    let mut queued = vec![true; facts.len()];
    while let Some(index) = work.pop_front() {
        queued[index] = false;
        let mut out = LiveSet::default();
        for successor in function.blocks[index].successors() {
            out.union_successor(&live_in[successor.0], &facts[successor.0].phi_defs);
            if let Some(phi_uses) = facts[successor.0].phi_edge_uses.get(&CfgBlockId(index)) {
                out.union_with(phi_uses);
            }
        }
        let mut input = out.clone();
        input.remove_defs(&facts[index].defs);
        input.union_with(&facts[index].uses);
        if same_live_set(&out, &live_out[index]) && same_live_set(&input, &live_in[index]) {
            continue;
        }
        live_out[index] = out;
        live_in[index] = input;
        for predecessor in &predecessors[index] {
            if !queued[*predecessor] {
                queued[*predecessor] = true;
                work.push_back(*predecessor);
            }
        }
    }

    let mut suspensions = Vec::new();
    let mut call_continuations = Vec::new();
    let mut all_live_locals = BTreeSet::new();
    let mut all_live_values = BTreeSet::new();
    for (index, block) in function.blocks.iter().enumerate() {
        let CfgTerminator::Suspend {
            task,
            resume,
            cancel,
            ..
        } = &block.terminator
        else {
            continue;
        };
        if resume.0 >= function.blocks.len() || cancel.0 >= function.blocks.len() {
            return Err(CfgLivenessError::InvalidControlFlow);
        }
        let mut live_slots = live_out[index].locals.iter().copied().collect::<Vec<_>>();
        live_slots.sort_unstable();
        let locals = live_slots
            .iter()
            .map(|slot| {
                local_by_slot
                    .get(slot)
                    .map(|local| local.binding)
                    .ok_or(CfgLivenessError::MissingLocalType)
            })
            .collect::<Result<Vec<_>, _>>()?;
        let mut values = live_out[index]
            .values
            .iter()
            .copied()
            .map(|id| {
                value_types
                    .get(&id)
                    .copied()
                    .map(|ty| CfgValue { id, ty })
                    .ok_or(CfgLivenessError::MissingValueType)
            })
            .collect::<Result<Vec<_>, _>>()?;
        values.sort_by_key(|value| value.id);
        all_live_locals.extend(live_slots.iter().copied());
        all_live_values.extend(values.iter().map(|value| value.id));
        suspensions.push(CfgSuspensionLiveness {
            block: CfgBlockId(index),
            resume: *resume,
            cancel: *cancel,
            awaited_task: *task,
            live_locals: locals,
            live_slots,
            live_values: values,
        });
    }
    let mut safepoints = Vec::new();
    let mut terminator_safepoints = Vec::new();
    for (block_index, block) in function.blocks.iter().enumerate() {
        let mut live = live_out[block_index].clone();
        let (_, terminal_values) = terminator_uses(&block.terminator);
        for value in terminal_values {
            live.values.insert(value.id);
        }
        if terminator_may_safepoint(&block.terminator) {
            let mut live_slots = live.locals.iter().copied().collect::<Vec<_>>();
            live_slots.sort_unstable();
            let live_slots = live_slots
                .into_iter()
                .map(|slot| {
                    local_by_slot
                        .get(&slot)
                        .map(|local| CfgLocalSlot {
                            binding: local.binding,
                            slot,
                            ty: local.ty,
                        })
                        .ok_or(CfgLivenessError::MissingLocalType)
                })
                .collect::<Result<Vec<_>, _>>()?;
            let mut live_values = live
                .values
                .iter()
                .copied()
                .map(|id| {
                    value_types
                        .get(&id)
                        .copied()
                        .map(|ty| CfgValue { id, ty })
                        .ok_or(CfgLivenessError::MissingValueType)
                })
                .collect::<Result<Vec<_>, _>>()?;
            live_values.sort_by_key(|value| value.id);
            terminator_safepoints.push(CfgSafepointLiveness {
                block: CfgBlockId(block_index),
                instruction_index: block.instructions.len(),
                live_slots,
                live_values,
            });
        }
        for (instruction_index, instruction) in block.instructions.iter().enumerate().rev() {
            if matches!(&instruction.kind, CfgInstructionKind::Call { .. }) {
                let mut live_slots = live.locals.iter().copied().collect::<Vec<_>>();
                live_slots.sort_unstable();
                let live_slots = live_slots
                    .iter()
                    .map(|slot| {
                        local_by_slot
                            .get(slot)
                            .map(|local| CfgLocalSlot {
                                binding: local.binding,
                                slot: *slot,
                                ty: local.ty,
                            })
                            .ok_or(CfgLivenessError::MissingLocalType)
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                let mut live_values = live
                    .values
                    .iter()
                    .copied()
                    .map(|id| {
                        value_types
                            .get(&id)
                            .copied()
                            .map(|ty| CfgValue { id, ty })
                            .ok_or(CfgLivenessError::MissingValueType)
                    })
                    .collect::<Result<Vec<_>, _>>()?;
                live_values.sort_by_key(|value| value.id);
                call_continuations.push(CfgCallContinuationLiveness {
                    block: CfgBlockId(block_index),
                    instruction_index,
                    live_slots,
                    live_values,
                });
            }
            if let Some(result) = instruction.result {
                live.values.remove(&result.id);
            }
            match &instruction.kind {
                CfgInstructionKind::LoadLocal(slot) => {
                    live.locals.insert(*slot);
                }
                CfgInstructionKind::StoreLocal { slot, .. } => {
                    if shared_cell_slots.contains(slot) {
                        live.locals.insert(*slot);
                    } else {
                        live.locals.remove(slot);
                    }
                }
                CfgInstructionKind::ArrayAppend { slot, .. }
                | CfgInstructionKind::ArraySet { slot, .. }
                | CfgInstructionKind::StructSet { slot, .. } => {
                    live.locals.remove(slot);
                    live.locals.insert(*slot);
                }
                _ => {}
            }
            if !matches!(&instruction.kind, CfgInstructionKind::Phi(_)) {
                let (locals, values) = instruction_uses(&instruction.kind);
                live.locals.extend(locals);
                live.values.extend(values.into_iter().map(|value| value.id));
            }
            if !instruction_may_safepoint(&instruction.kind) {
                continue;
            }

            let mut live_slots = live.locals.iter().copied().collect::<Vec<_>>();
            live_slots.sort_unstable();
            let live_slots = live_slots
                .into_iter()
                .map(|slot| {
                    local_by_slot
                        .get(&slot)
                        .map(|local| CfgLocalSlot {
                            binding: local.binding,
                            slot,
                            ty: local.ty,
                        })
                        .ok_or(CfgLivenessError::MissingLocalType)
                })
                .collect::<Result<Vec<_>, _>>()?;
            let mut live_values = live
                .values
                .iter()
                .copied()
                .map(|id| {
                    value_types
                        .get(&id)
                        .copied()
                        .map(|ty| CfgValue { id, ty })
                        .ok_or(CfgLivenessError::MissingValueType)
                })
                .collect::<Result<Vec<_>, _>>()?;
            live_values.sort_by_key(|value| value.id);
            safepoints.push(CfgSafepointLiveness {
                block: CfgBlockId(block_index),
                instruction_index,
                live_slots,
                live_values,
            });
        }
    }
    safepoints.sort_by_key(|point| (point.block, point.instruction_index));
    suspensions.sort_by_key(|suspension| suspension.block);
    call_continuations.sort_by_key(|point| (point.block, point.instruction_index));
    let local_slots = all_live_locals
        .into_iter()
        .map(|slot| {
            local_by_slot
                .get(&slot)
                .map(|local| CfgLocalSlot {
                    binding: local.binding,
                    slot,
                    ty: local.ty,
                })
                .ok_or(CfgLivenessError::MissingLocalType)
        })
        .collect::<Result<Vec<_>, _>>()?;
    let value_slots = all_live_values
        .into_iter()
        .map(|id| {
            value_types
                .get(&id)
                .copied()
                .map(|ty| CfgValueSlot {
                    value: CfgValue { id, ty },
                })
                .ok_or(CfgLivenessError::MissingValueType)
        })
        .collect::<Result<Vec<_>, _>>()?;
    Ok(CfgFunctionLiveness {
        function: identity,
        suspensions,
        call_continuations,
        local_slots,
        value_slots,
        safepoints,
        terminator_safepoints,
    })
}

pub(crate) fn terminator_may_safepoint(terminator: &CfgTerminator) -> bool {
    matches!(
        terminator,
        CfgTerminator::ForEachArray { .. } | CfgTerminator::EnumMatch { .. }
    )
}

pub(crate) fn instruction_may_safepoint(kind: &CfgInstructionKind) -> bool {
    matches!(
        kind,
        CfgInstructionKind::Literal(CfgLiteral::String(_))
            | CfgInstructionKind::LoadResolved(_)
            | CfgInstructionKind::Unary { .. }
            | CfgInstructionKind::Binary { .. }
            | CfgInstructionKind::OptionalWrap(_)
            | CfgInstructionKind::Call { .. }
            | CfgInstructionKind::MakeClosure { .. }
            | CfgInstructionKind::StoreGlobal { .. }
            | CfgInstructionKind::MakeArray(_)
            | CfgInstructionKind::MakeObject(_)
            | CfgInstructionKind::MakeStruct { .. }
            | CfgInstructionKind::Template(_)
            | CfgInstructionKind::Index { .. }
            | CfgInstructionKind::StructField { .. }
            | CfgInstructionKind::EnumPayload { .. }
            | CfgInstructionKind::ArrayAppend { .. }
            | CfgInstructionKind::ArraySet { .. }
            | CfgInstructionKind::StructSet { .. }
            | CfgInstructionKind::ArrayReplace { .. }
            | CfgInstructionKind::StructReplace { .. }
            | CfgInstructionKind::ArrayLength(_)
    )
}

fn record_uses(
    facts: &mut BlockFacts,
    locals: impl IntoIterator<Item = LocalSlotId>,
    values: impl IntoIterator<Item = CfgValue>,
) {
    for local in locals {
        if !facts.defs.locals.contains(&local) {
            facts.uses.locals.insert(local);
        }
    }
    for value in values {
        if !facts.defs.values.contains(&value.id) {
            facts.uses.values.insert(value.id);
        }
    }
}

pub(crate) fn instruction_uses(kind: &CfgInstructionKind) -> (Vec<LocalSlotId>, Vec<CfgValue>) {
    let locals = match kind {
        CfgInstructionKind::MakeClosure { captures, .. } => {
            captures.iter().map(|capture| capture.slot).collect()
        }
        CfgInstructionKind::StructSet { slot, .. } | CfgInstructionKind::LocalInitialized(slot) => vec![*slot],
        _ => Vec::new(),
    };
    let values = match kind {
        CfgInstructionKind::StoreLocal { value, .. }
        | CfgInstructionKind::StoreGlobal { value, .. }
        | CfgInstructionKind::StructSet { value, .. }
        | CfgInstructionKind::ArrayAppend { value, .. }
        | CfgInstructionKind::Unary { operand: value, .. }
        | CfgInstructionKind::OptionalWrap(value)
        | CfgInstructionKind::OptionalUnwrap(value)
        | CfgInstructionKind::CallableNarrow(value)
        | CfgInstructionKind::CheckedCast(value)
        | CfgInstructionKind::EnumPayload { value, .. }
        | CfgInstructionKind::ArrayLength(value)
        | CfgInstructionKind::StructField {
            receiver: value, ..
        } => vec![*value],
        CfgInstructionKind::ArraySet { index, value, .. } => vec![*index, *value],
        CfgInstructionKind::StructReplace {
            receiver, value, ..
        } => vec![*receiver, *value],
        CfgInstructionKind::ArrayReplace {
            receiver,
            index,
            value,
        } => vec![*receiver, *index, *value],
        CfgInstructionKind::Binary { left, right, .. }
        | CfgInstructionKind::Index {
            receiver: left,
            index: right,
        } => vec![*left, *right],
        CfgInstructionKind::Call { callee, arguments } => std::iter::once(*callee)
            .chain(arguments.iter().map(|argument| argument.value))
            .collect(),
        CfgInstructionKind::MakeArray(values) => values.clone(),
        CfgInstructionKind::MakeObject(properties) => {
            properties.iter().map(|(_, value)| *value).collect()
        }
        CfgInstructionKind::MakeStruct { fields, .. } => {
            fields.iter().map(|(_, _, value)| *value).collect()
        }
        CfgInstructionKind::Template(parts) => parts
            .iter()
            .filter_map(|part| match part {
                crate::cfg_ir::CfgTemplatePart::Text(_) => None,
                crate::cfg_ir::CfgTemplatePart::Value(value) => Some(*value),
            })
            .collect(),
        _ => Vec::new(),
    };
    (locals, values)
}

pub(crate) fn terminator_uses(terminator: &CfgTerminator) -> (Vec<LocalSlotId>, Vec<CfgValue>) {
    let values = match terminator {
        CfgTerminator::Branch { condition, .. } => vec![*condition],
        CfgTerminator::Return(value) => value.iter().copied().collect(),
        CfgTerminator::Failure(value) => vec![*value],
        CfgTerminator::Suspend { task, .. } => vec![*task],
        CfgTerminator::ForEachArray { iterable, .. } => vec![*iterable],
        CfgTerminator::EnumMatch { value, .. } => vec![*value],
        CfgTerminator::Jump(_) | CfgTerminator::Cancelled | CfgTerminator::Unreachable | CfgTerminator::Catch(_) => {
            Vec::new()
        }
    };
    (Vec::new(), values)
}

fn same_live_set(left: &LiveSet, right: &LiveSet) -> bool {
    left.locals == right.locals && left.values == right.values
}

#[cfg(test)]
mod ownership_tests {
    use super::*;
    use crate::cfg_ir::{
        CfgBasicBlock, CfgCallArgument, CfgInstruction, CfgLiteral, CfgValue, TypedCfgFunction,
    };
    use crate::module_graph::ModuleId;
    use crate::semantic::DeclarationId;
    use crate::syntax::Span;
    use crate::types::{BuiltinType, TypeKind, TypeStore};

    fn test_type() -> TypeId {
        TypeStore::new()
            .unwrap()
            .intern(TypeKind::Builtin(BuiltinType::Int))
            .unwrap()
    }

    fn value(index: usize) -> CfgValue {
        CfgValue {
            id: CfgValueId(index),
            ty: test_type(),
        }
    }

    fn function(blocks: Vec<CfgBasicBlock>, value_count: usize) -> TypedCfgFunction {
        let module = ModuleId::from_index(0);
        TypedCfgFunction {
            module,
            declaration: Some(DeclarationId {
                module,
                item_index: 0,
            }),
            method: None,
            implementation_target: None,
            implementation_interface: None,
            method_name: None,
            closure_code: None,
            asynchronous: false,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(test_type()),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count,
            blocks,
        }
    }

    fn instruction(result: Option<CfgValue>, kind: CfgInstructionKind) -> CfgInstruction {
        CfgInstruction {
            source: Span { start: 0, end: 0 },
            result,
            kind,
        }
    }

    fn call(argument_ids: &[usize], result: usize) -> CfgInstruction {
        instruction(
            Some(value(result)),
            CfgInstructionKind::Call {
                callee: value(0),
                arguments: argument_ids
                    .iter()
                    .map(|id| CfgCallArgument {
                        value: value(*id),
                        transfer: false,
                    })
                    .collect(),
            },
        )
    }

    fn block(
        id: usize,
        instructions: Vec<CfgInstruction>,
        terminator: CfgTerminator,
    ) -> CfgBasicBlock {
        CfgBasicBlock {
            exception_target: None,
            id: CfgBlockId(id),
            instructions,
            terminator,
        }
    }

    #[test]
    fn transfer_is_allowed_for_a_dead_unique_call_argument() {
        crate::isolate_test!(
            transfer_is_allowed_for_a_dead_unique_call_argument,
            __isolated_body_transfer_is_allowed_for_a_dead_unique_call_argument
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_transfer_is_allowed_for_a_dead_unique_call_argument() {
        let function = function(
            vec![block(
                0,
                vec![call(&[1], 2)],
                CfgTerminator::Return(Some(value(2))),
            )],
            3,
        );
        assert_eq!(
            expected_call_argument_transfers(&function).unwrap()[0][0],
            Some(vec![true])
        );
    }

    #[test]
    fn transfer_is_rejected_when_the_argument_is_used_after_the_call() {
        crate::isolate_test!(
            transfer_is_rejected_when_the_argument_is_used_after_the_call,
            __isolated_body_transfer_is_rejected_when_the_argument_is_used_after_the_call
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_transfer_is_rejected_when_the_argument_is_used_after_the_call() {
        let function = function(
            vec![block(
                0,
                vec![
                    call(&[1], 2),
                    instruction(
                        Some(value(3)),
                        CfgInstructionKind::Unary {
                            operator: "!".to_owned(),
                            operand: value(1),
                        },
                    ),
                ],
                CfgTerminator::Return(Some(value(2))),
            )],
            4,
        );
        assert_eq!(
            expected_call_argument_transfers(&function).unwrap()[0][0],
            Some(vec![false])
        );
    }

    #[test]
    fn call_continuation_records_only_live_out_values() {
        crate::isolate_test!(
            call_continuation_records_only_live_out_values,
            __isolated_body_call_continuation_records_only_live_out_values
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_call_continuation_records_only_live_out_values() {
        let function = function(
            vec![block(
                0,
                vec![
                    instruction(
                        Some(value(0)),
                        CfgInstructionKind::Literal(CfgLiteral::Integer("0".to_owned())),
                    ),
                    instruction(
                        Some(value(1)),
                        CfgInstructionKind::Literal(CfgLiteral::Integer("1".to_owned())),
                    ),
                    call(&[], 3),
                    instruction(
                        Some(value(4)),
                        CfgInstructionKind::Unary {
                            operator: "-".to_owned(),
                            operand: value(3),
                        },
                    ),
                    instruction(
                        Some(value(5)),
                        CfgInstructionKind::Binary {
                            operator: "+".to_owned(),
                            left: value(1),
                            right: value(4),
                        },
                    ),
                ],
                CfgTerminator::Return(Some(value(5))),
            )],
            6,
        );
        let facts = analyze_function(&function).unwrap();
        assert!(facts.local_slots.is_empty());
        assert!(facts.value_slots.is_empty());
        assert_eq!(facts.call_continuations.len(), 1);
        assert_eq!(facts.call_continuations[0].block, CfgBlockId(0));
        assert_eq!(facts.call_continuations[0].instruction_index, 2);
        assert_eq!(
            facts.call_continuations[0]
                .live_values
                .iter()
                .map(|value| value.id)
                .collect::<Vec<_>>(),
            vec![CfgValueId(1), CfgValueId(3)]
        );
    }

    #[test]
    fn transfer_is_rejected_for_duplicate_operands_and_loop_backedges() {
        crate::isolate_test!(
            transfer_is_rejected_for_duplicate_operands_and_loop_backedges,
            __isolated_body_transfer_is_rejected_for_duplicate_operands_and_loop_backedges
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_transfer_is_rejected_for_duplicate_operands_and_loop_backedges() {
        let duplicate = function(
            vec![block(
                0,
                vec![call(&[1, 1], 2)],
                CfgTerminator::Return(Some(value(2))),
            )],
            3,
        );
        assert_eq!(
            expected_call_argument_transfers(&duplicate).unwrap()[0][0],
            Some(vec![false, false])
        );

        let looped = function(
            vec![
                block(
                    0,
                    vec![instruction(
                        Some(value(1)),
                        CfgInstructionKind::Literal(CfgLiteral::String("arg".into())),
                    )],
                    CfgTerminator::Jump(CfgBlockId(1)),
                ),
                block(
                    1,
                    vec![
                        call(&[1], 3),
                        instruction(
                            Some(value(2)),
                            CfgInstructionKind::Literal(CfgLiteral::Boolean(false)),
                        ),
                    ],
                    CfgTerminator::Branch {
                        condition: value(2),
                        if_true: CfgBlockId(1),
                        if_false: CfgBlockId(2),
                    },
                ),
                block(2, Vec::new(), CfgTerminator::Return(Some(value(3)))),
            ],
            4,
        );
        assert_eq!(
            expected_call_argument_transfers(&looped).unwrap()[1][0],
            Some(vec![false])
        );
    }
}
