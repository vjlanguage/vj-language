//! Cranelift native baseline for the checked typed CFG.
//!
//! This backend is intentionally incomplete while its lowering surface is
//! being built. It accepts no-argument Void/Int entries and reachable named
//! helpers with non-variadic Int/Bool signatures. Async CFG can spill live
//! Int/Bool values across suspension and create statically resolved native
//! child tasks through the product task owner. The supported CFG subset
//! includes integer/boolean operations,
//! direct and host calls, branches, and scalar returns. Unsupported forms fail
//! compilation before module initialization or application host calls; they
//! never fall back to the interpreter.

#![allow(unsafe_code)]

use crate::cfg_ir::{
    CfgInstructionKind, CfgLiteral, CfgTerminator, CfgValueId, LocalSlotId, TypedCfgFunction,
    TypedCfgProgram,
};
#[cfg(not(feature = "solution-native-baseline"))]
use crate::cfg_liveness::analyze_cfg_async_liveness;
#[cfg(feature = "solution-native-baseline")]
use crate::cfg_liveness::analyze_cfg_function_liveness;
use crate::cfg_liveness::{CfgFunctionIdentity, CfgSafepointLiveness, CfgSuspensionLiveness};
#[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
use crate::execution::{
    ExecutionState, HostFunctions, RuntimeError, RuntimeErrorKind, RuntimeValue,
};
use crate::module_graph::{HostFunctionId, ModuleId};
#[cfg(feature = "solution-native-baseline")]
use crate::native_abi::VJ_VALUE_HEAP_HANDLE;
use crate::native_abi::{
    VJ_VALUE_BOOL, VJ_VALUE_FLOAT64, VJ_VALUE_FUNCTION_ID, VJ_VALUE_INT, VJ_VALUE_NULL,
    VJ_VALUE_TASK_HANDLE, VjNativeFrame, VjNativeStepFn, VjStatus, VjValue,
};
use crate::semantic::{DeclarationId, ModuleBinding, PreludeBindingId, ResolvedValue};
use crate::types::{BuiltinType, TypeKind};
use cranelift_codegen::ir::condcodes::IntCC;
use cranelift_codegen::ir::{
    AbiParam, Function, InstBuilder, MemFlagsData, StackSlotData, StackSlotKind, types,
};
use cranelift_codegen::settings::Configurable;
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext, Variable};
use cranelift_jit::{JITBuilder, JITModule};
use cranelift_module::{FuncId, Linkage, Module, default_libcall_names};
use std::collections::HashMap;
use std::ffi::c_void;
use std::panic::{AssertUnwindSafe, catch_unwind};

type NativeFrameEnter = unsafe extern "C" fn(*mut NativeRuntimeContext) -> i32;
type NativeFrameLeave = unsafe extern "C" fn(*mut NativeRuntimeContext);
type NativeSuspend = unsafe extern "C" fn(*mut NativeRuntimeContext, i64, u32, u32) -> i32;
type NativeResumeValue = unsafe extern "C" fn(*mut NativeRuntimeContext, u32) -> i64;
#[cfg(feature = "solution-native-baseline")]
type NativeStringLiteral = unsafe extern "C" fn(*mut NativeRuntimeContext, *const u8, u64) -> i64;

const MAX_NATIVE_ACTIVATION_DEPTH: usize = 512;
const INLINE_NATIVE_ARGUMENTS: usize = 8;

#[repr(C)]
struct NativeRuntimeContext {
    status: i32,
    depth: usize,
    user_data: *mut c_void,
    frame: *mut VjNativeFrame,
    safepoint_roots: *mut NativeSafepointRoots,
    pending_result_type: Option<crate::types::TypeId>,
    resume_error: Option<RuntimeError>,
}

/// Stack-linked roots to be published by generated native activations while
/// runtime helpers may allocate or collect. The value array and this node are
/// owned by the generated activation and remain valid until it unlinks the node.
#[repr(C)]
struct NativeSafepointRoots {
    previous: *mut NativeSafepointRoots,
    value_count: u32,
    reserved: u32,
    values: *const VjValue,
}

#[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
struct NativeHostAdapter<'a, 'program> {
    program: &'a TypedCfgProgram<'program>,
    host: &'a mut dyn HostFunctions,
    state: &'a mut ExecutionState<'program>,
    error: Option<RuntimeError>,
}

#[cfg(feature = "solution-native-baseline")]
#[derive(Clone, Copy)]
pub(crate) struct NativeTaskEntry {
    pub(crate) step: VjNativeStepFn,
    pub(crate) continuation_slot_count: usize,
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) struct NativeBaselineBackend;

#[cfg(feature = "solution-native-baseline")]
pub(crate) enum NativeStepOutcome {
    Returned(RuntimeValue),
    Pending {
        dependency: crate::execution::TaskId,
        result_type: crate::types::TypeId,
    },
}

#[cfg(feature = "solution-native-baseline")]
impl super::execution_backend::ExecutionBackend for NativeBaselineBackend {
    type Session<'program, 'host>
        = NativeBaselineSession<'program, 'host>
    where
        'program: 'host;

    fn create_session<'program, 'host>(
        &mut self,
        program: &'program TypedCfgProgram<'program>,
        host: &'host mut dyn HostFunctions,
    ) -> Result<Self::Session<'program, 'host>, RuntimeError>
    where
        'program: 'host,
    {
        Ok(NativeBaselineSession {
            program,
            interpreter: crate::execution::Interpreter::new(program, host)?,
            compiled_entries: HashMap::new(),
            task_entries: HashMap::new(),
        })
    }
}

#[cfg(feature = "solution-native-baseline")]
pub(crate) struct NativeBaselineSession<'program, 'host> {
    program: &'program TypedCfgProgram<'program>,
    interpreter: crate::execution::Interpreter<'program, 'host>,
    // Keep each JIT module alive for the entire execution session. Native
    // continuations store entry pointers into these modules across scheduler
    // turns; the code owner must outlive every activation that can resume it.
    compiled_entries: HashMap<DeclarationId, NativeCompiledFunction>,
    task_entries: HashMap<DeclarationId, NativeTaskEntry>,
}

#[cfg(feature = "solution-native-baseline")]
impl super::execution_backend::ExecutionSession for NativeBaselineSession<'_, '_> {
    fn run_application(
        &mut self,
        entry: DeclarationId,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        let function = find_entry(self.program, entry).ok_or_else(|| {
            backend_error(None, None, "entry declaration is missing from checked CFG")
        })?;
        NativeBaselineBackend::validate_entry(self.program, function, complete_async_entry)?;
        let mut pending = vec![entry];
        while let Some(declaration) = pending.pop() {
            if self.compiled_entries.contains_key(&declaration) {
                continue;
            }
            let target = find_declaration(self.program, declaration)
                .ok_or_else(|| backend_error(None, None, "native async call target is missing"))?;
            let compiled = NativeCompiledFunction::compile(self.program, target)
                .map_err(|error| backend_error(Some(error.module), error.span, error.message))?;
            pending.extend(compiled.async_dependencies.iter().copied());
            self.compiled_entries.insert(declaration, compiled);
        }
        self.task_entries = self
            .compiled_entries
            .iter()
            .filter_map(|(declaration, compiled)| {
                find_declaration(self.program, *declaration)
                    .filter(|function| function.asynchronous)
                    .map(|_| (*declaration, compiled.task_entry()))
            })
            .collect();
        self.interpreter
            .set_native_task_entries(self.task_entries.clone());
        let compiled = self.compiled_entries.get(&entry).ok_or_else(|| {
            backend_error(
                None,
                None,
                "compiled native entry was not retained by its session",
            )
        })?;
        self.interpreter
            .run_native_entry(compiled, entry, complete_async_entry)
    }
}

#[cfg(feature = "solution-native-baseline")]
impl NativeBaselineBackend {
    pub(crate) fn execute_task_step<'program>(
        program: &'program TypedCfgProgram<'program>,
        state: &mut ExecutionState<'program>,
        host: &mut dyn HostFunctions,
        entry: VjNativeStepFn,
        activation: &mut NativeActivation,
        result_type: crate::types::TypeId,
    ) -> Result<NativeStepOutcome, RuntimeError> {
        let mut adapter = NativeHostAdapter {
            program,
            host,
            state,
            error: None,
        };
        let mut runtime_context = NativeRuntimeContext {
            status: VjStatus::OK.0,
            depth: 1,
            user_data: (&mut adapter as *mut NativeHostAdapter<'_, '_>).cast(),
            frame: std::ptr::null_mut(),
            safepoint_roots: std::ptr::null_mut(),
            pending_result_type: None,
            resume_error: activation.resume_error.clone(),
        };
        let status = activation
            .invoke(
                entry,
                (&mut runtime_context as *mut NativeRuntimeContext).cast(),
                &[],
            )
            .ok_or_else(|| backend_error(None, None, "native task activation is invalid"))?;
        if status == VjStatus::FAILED || runtime_context.status == VjStatus::FAILED.0 {
            return Err(adapter.error.take().unwrap_or_else(|| {
                backend_error(
                    None,
                    None,
                    "native task step failed without a runtime error",
                )
            }));
        }
        match status {
            VjStatus::OK => decode_native_result(program, state, activation.result, result_type)
                .map(NativeStepOutcome::Returned),
            VjStatus::PENDING => {
                let result_type = runtime_context.pending_result_type.ok_or_else(|| {
                    backend_error(None, None, "native pending step omitted its result type")
                })?;
                let dependency = state.decode_native_task(activation.awaited_task)?;
                Ok(NativeStepOutcome::Pending {
                    dependency,
                    result_type,
                })
            }
            _ => Err(backend_error(
                None,
                None,
                "native task step returned an invalid status",
            )),
        }
    }

    fn validate_entry(
        program: &TypedCfgProgram<'_>,
        function: &TypedCfgFunction,
        complete_async_entry: bool,
    ) -> Result<(), RuntimeError> {
        if function.asynchronous && !complete_async_entry {
            return Err(backend_error(
                Some(function.module),
                None,
                "async native entry requires a completion owner",
            ));
        }
        if !function.parameters.is_empty() || !function.captures.is_empty() {
            return Err(backend_error(
                Some(function.module),
                None,
                "native baseline prototype requires an entry with no parameters or captures",
            ));
        }
        if function.result.is_some()
            && !is_builtin(program, function.result, BuiltinType::Void)
            && !is_builtin(program, function.result, BuiltinType::Int)
            && !function.result.is_some_and(|ty| is_task_type(program, ty))
        {
            return Err(backend_error(
                Some(function.module),
                None,
                "native baseline prototype currently requires a Void, Int, or Task entry result",
            ));
        }

        for module in program.modules.iter() {
            if module.initializer.is_some() || !module.globals.is_empty() {
                return Err(backend_error(
                    Some(module.module),
                    None,
                    "native baseline prototype does not yet lower module initializers or globals",
                ));
            }
        }
        Ok(())
    }

    pub(crate) fn execute_entry<'program>(
        &mut self,
        program: &'program TypedCfgProgram<'program>,
        state: &mut ExecutionState<'program>,
        compiled: &NativeCompiledFunction,
        entry: DeclarationId,
        host: &mut dyn HostFunctions,
        complete_async_entry: bool,
    ) -> Result<RuntimeValue, RuntimeError> {
        let function = find_entry(program, entry).ok_or_else(|| {
            backend_error(None, None, "entry declaration is missing from checked CFG")
        })?;
        Self::validate_entry(program, function, complete_async_entry)?;
        let mut adapter = NativeHostAdapter {
            program,
            host,
            state,
            error: None,
        };
        let mut runtime_context = NativeRuntimeContext {
            status: 0,
            depth: 1,
            user_data: (&mut adapter as *mut NativeHostAdapter<'_, '_>).cast(),
            frame: std::ptr::null_mut(),
            safepoint_roots: std::ptr::null_mut(),
            pending_result_type: None,
            resume_error: None,
        };
        let result = compiled
            .call_with_context(&mut runtime_context, &[])
            .ok_or_else(|| {
                backend_error(
                    Some(function.module),
                    None,
                    "native entry argument count mismatch",
                )
            })?;
        if runtime_context.status != 0 {
            return Err(adapter.error.take().unwrap_or_else(|| {
                backend_error(
                    Some(function.module),
                    None,
                    "native host call failed without a runtime error",
                )
            }));
        }
        match function.result {
            None => (result == VjValue::null())
                .then_some(RuntimeValue::Null)
                .ok_or_else(|| {
                    backend_error(
                        Some(function.module),
                        None,
                        "native void entry returned a non-null ABI value",
                    )
                }),
            Some(ty) if is_builtin(program, Some(ty), BuiltinType::Void) => (result
                == VjValue::null())
            .then_some(RuntimeValue::Null)
            .ok_or_else(|| {
                backend_error(
                    Some(function.module),
                    None,
                    "native void entry returned a non-null ABI value",
                )
            }),
            Some(ty) if is_task_type(program, ty) => {
                state.decode_native_task(result).map(RuntimeValue::Task)
            }
            Some(_) => result
                .as_integer()
                .map(RuntimeValue::Integer)
                .ok_or_else(|| {
                    backend_error(
                        Some(function.module),
                        None,
                        "native entry returned an invalid ABI v3 value",
                    )
                }),
        }
    }
}

pub(crate) struct NativeCompiledFunction {
    // The JIT module owns the executable memory for `entry`.
    module: JITModule,
    entry: VjNativeStepFn,
    parameter_tags: Vec<u32>,
    result_tag: u32,
    continuation_slot_count: usize,
    #[cfg(feature = "solution-native-baseline")]
    async_dependencies: Vec<DeclarationId>,
}

/// Runtime-owned native continuation state. `VjNativeFrame` is only a
/// call-scoped view over this storage; its pointers must never be parked in a
/// task record. Keeping the owned representation separate lets the scheduler
/// retain an activation across suspension without retaining caller arguments.
pub(crate) struct NativeActivation {
    resume_state: u32,
    slots: Vec<VjValue>,
    initial_arguments: Vec<VjValue>,
    pub(crate) awaited_task: VjValue,
    resume_value: VjValue,
    resume_error: Option<RuntimeError>,
    result: VjValue,
}

impl Default for NativeActivation {
    fn default() -> Self {
        Self {
            resume_state: 0,
            slots: Vec::new(),
            initial_arguments: Vec::new(),
            awaited_task: VjValue::null(),
            resume_value: VjValue::null(),
            resume_error: None,
            result: VjValue::default(),
        }
    }
}

impl NativeActivation {
    fn with_slot_count(slot_count: usize) -> Self {
        Self {
            slots: vec![VjValue::null(); slot_count],
            ..Self::default()
        }
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn for_native_task(slot_count: usize, arguments: Vec<VjValue>) -> Self {
        Self {
            initial_arguments: arguments,
            ..Self::with_slot_count(slot_count)
        }
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn set_test_continuation_slot(&mut self, index: usize, value: VjValue) {
        if self.slots.len() <= index {
            self.slots.resize(index + 1, VjValue::null());
        }
        self.slots[index] = value;
    }

    #[cfg(all(test, feature = "solution-native-baseline"))]
    pub(crate) fn resume_outcome(&self) -> Result<VjValue, RuntimeError> {
        self.resume_error.clone().map_or(Ok(self.resume_value), Err)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn set_resume_outcome(&mut self, outcome: Result<RuntimeValue, RuntimeError>) {
        // The scheduler records the dependency in `RuntimeTask::waiting_on`
        // before parking this activation. Once that dependency settles, the
        // activation must not retain the old task handle: it is no longer an
        // activation root and a subsequent native step may publish a new one.
        self.awaited_task = VjValue::null();
        match outcome {
            Ok(value) => match encode_native_value(value) {
                Ok(value) => {
                    self.resume_value = value;
                    self.resume_error = None;
                }
                Err(error) => {
                    self.resume_value = VjValue::null();
                    self.resume_error = Some(error);
                }
            },
            Err(error) => {
                self.resume_value = VjValue::null();
                self.resume_error = Some(error);
            }
        }
    }

    /// Dynamic runtime-value handles are valid only when the execution owner
    /// can resolve them through the native-value arena during root traversal.
    /// The awaited task handle is separately rooted by the owning RuntimeTask's
    /// validated `waiting_on` edge while this activation parks.
    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn is_root_safe(&self) -> bool {
        self.slots
            .iter()
            .chain(self.initial_arguments.iter())
            .chain([&self.resume_value, &self.result])
            .all(|value| match value.tag {
                VJ_VALUE_TASK_HANDLE => true,
                crate::native_abi::VJ_VALUE_INVALID
                | VJ_VALUE_NULL
                | VJ_VALUE_BOOL
                | VJ_VALUE_INT
                | VJ_VALUE_FLOAT64
                | VJ_VALUE_HEAP_HANDLE => true,
                _ => false,
            })
            && (self.awaited_task.tag == crate::native_abi::VJ_VALUE_TASK_HANDLE
                || matches!(
                    self.awaited_task.tag,
                    crate::native_abi::VJ_VALUE_INVALID
                        | VJ_VALUE_NULL
                        | VJ_VALUE_BOOL
                        | VJ_VALUE_INT
                        | VJ_VALUE_FLOAT64
                ))
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn runtime_value_handles(&self) -> impl Iterator<Item = VjValue> + '_ {
        self.slots
            .iter()
            .chain(self.initial_arguments.iter())
            .chain([&self.resume_value, &self.result])
            .copied()
            .filter(|value| value.tag == VJ_VALUE_HEAP_HANDLE)
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn runtime_task_handles(&self) -> impl Iterator<Item = VjValue> + '_ {
        self.slots
            .iter()
            .chain(self.initial_arguments.iter())
            .chain([&self.resume_value, &self.result])
            .copied()
            .filter(|value| value.tag == VJ_VALUE_TASK_HANDLE)
    }

    fn invoke(
        &mut self,
        entry: VjNativeStepFn,
        context: *mut c_void,
        arguments: &[VjValue],
    ) -> Option<VjStatus> {
        let arguments = if self.initial_arguments.is_empty() {
            arguments
        } else {
            &self.initial_arguments
        };
        let slot_count = u32::try_from(self.slots.len()).ok()?;
        let argument_count = u32::try_from(arguments.len()).ok()?;
        let mut frame = VjNativeFrame {
            resume_state: self.resume_state,
            slot_count,
            values: if self.slots.is_empty() {
                std::ptr::null_mut()
            } else {
                self.slots.as_mut_ptr()
            },
            argument_count,
            reserved: 0,
            arguments: if arguments.is_empty() {
                std::ptr::null()
            } else {
                arguments.as_ptr()
            },
            awaited_task: self.awaited_task,
            resume_value: self.resume_value,
            result: self.result,
        };
        // SAFETY: the frame's slot and argument pointers refer to owned or
        // borrowed storage kept alive for this call. Generated code may use
        // the view only until it returns; the owned fields are copied back
        // before either backing borrow ends.
        let previous_frame = if context.is_null() {
            std::ptr::null_mut()
        } else {
            // SAFETY: production callers pass NativeRuntimeContext; low-level
            // ABI probes may pass null and do not inspect its frame field.
            let runtime_context = unsafe { &mut *context.cast::<NativeRuntimeContext>() };
            let previous = runtime_context.frame;
            runtime_context.frame = &mut frame;
            previous
        };
        let status = unsafe { entry(context, &mut frame) };
        if !context.is_null() {
            // SAFETY: this restores the same invocation-local context field
            // saved immediately before the generated call.
            let runtime_context = unsafe { &mut *context.cast::<NativeRuntimeContext>() };
            runtime_context.frame = previous_frame;
        }
        if status == VjStatus::OK {
            frame.resume_state = 0;
            frame.awaited_task = VjValue::null();
        }
        self.resume_state = frame.resume_state;
        self.awaited_task = frame.awaited_task;
        self.resume_value = frame.resume_value;
        self.result = frame.result;
        if status != VjStatus::PENDING {
            self.resume_error = None;
        }
        Some(status)
    }
}

#[derive(Clone, Copy)]
struct NativeSpillSlot {
    index: usize,
    tag: u32,
}

#[derive(Default)]
struct NativeContinuationLayout {
    slot_count: usize,
    locals: HashMap<LocalSlotId, NativeSpillSlot>,
    values: HashMap<CfgValueId, NativeSpillSlot>,
}

struct NativeRootLayout {
    node_pointer: cranelift_codegen::ir::Value,
    previous: cranelift_codegen::ir::Value,
    values_pointer: cranelift_codegen::ir::Value,
    capacity: usize,
}

impl NativeCompiledFunction {
    pub(crate) fn compile(
        program: &TypedCfgProgram<'_>,
        function: &TypedCfgFunction,
    ) -> Result<Self, NativeCompileError> {
        let functions = program
            .modules
            .iter()
            .flat_map(|module| module.functions.iter())
            .filter_map(|function| function.declaration.map(|id| (id, function)))
            .collect::<HashMap<_, _>>();
        let entry_declaration = function.declaration.ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "native entry must have a declaration identity".to_owned(),
            )
        })?;
        let callable_facts =
            resolve_program_function_targets(program, &functions, entry_declaration);
        let reachable = reachable_functions(program, function, &functions, &callable_facts)?;
        #[cfg(feature = "solution-native-baseline")]
        let async_dependencies = collect_async_dependencies(program, &reachable, &callable_facts);
        #[cfg(feature = "solution-native-baseline")]
        let program_liveness = analyze_cfg_function_liveness(program).map_err(|error| {
            NativeCompileError::new(
                function.module,
                None,
                format!("native CFG liveness analysis failed: {error:?}"),
            )
        })?;
        #[cfg(not(feature = "solution-native-baseline"))]
        let program_liveness = analyze_cfg_async_liveness(program).map_err(|error| {
            NativeCompileError::new(
                function.module,
                None,
                format!("native async liveness analysis failed: {error:?}"),
            )
        })?;
        let mut suspensions_by_declaration =
            HashMap::<DeclarationId, Vec<CfgSuspensionLiveness>>::new();
        #[cfg(feature = "solution-native-baseline")]
        let mut safepoints_by_declaration =
            HashMap::<DeclarationId, Vec<CfgSafepointLiveness>>::new();
        let mut continuation_layouts_by_declaration =
            HashMap::<DeclarationId, NativeContinuationLayout>::new();
        for reachable_function in &reachable {
            let declaration = reachable_function.declaration.ok_or_else(|| {
                NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native direct calls require named function declarations".to_owned(),
                )
            })?;
            let identity = CfgFunctionIdentity::Declaration(declaration);
            let liveness = program_liveness
                .iter()
                .find(|function| function.function == identity)
                .cloned();
            let suspensions = liveness
                .as_ref()
                .map(|function| function.suspensions.clone())
                .unwrap_or_default();
            #[cfg(feature = "solution-native-baseline")]
            safepoints_by_declaration.insert(
                declaration,
                liveness
                    .as_ref()
                    .map(|function| function.safepoints.clone())
                    .unwrap_or_default(),
            );
            let mut layout = NativeContinuationLayout::default();
            if let Some(liveness) = &liveness {
                for local in &liveness.local_slots {
                    let Some(tag @ (VJ_VALUE_INT | VJ_VALUE_BOOL)) =
                        native_value_tag(program, local.ty)
                    else {
                        return Err(NativeCompileError::new(
                            reachable_function.module,
                            None,
                            "native continuations currently spill only Int and Bool locals"
                                .to_owned(),
                        ));
                    };
                    layout.locals.insert(
                        local.slot,
                        NativeSpillSlot {
                            index: layout.slot_count,
                            tag,
                        },
                    );
                    layout.slot_count += 1;
                }
                for value in &liveness.value_slots {
                    let Some(tag @ (VJ_VALUE_INT | VJ_VALUE_BOOL)) =
                        native_value_tag(program, value.value.ty)
                    else {
                        return Err(NativeCompileError::new(
                            reachable_function.module,
                            None,
                            "native continuations currently spill only Int and Bool CFG values"
                                .to_owned(),
                        ));
                    };
                    layout.values.insert(
                        value.value.id,
                        NativeSpillSlot {
                            index: layout.slot_count,
                            tag,
                        },
                    );
                    layout.slot_count += 1;
                }
            }
            for suspension in &suspensions {
                if native_value_tag(program, suspension.awaited_task.ty).is_none() {
                    let actual_type = program.types().get(suspension.awaited_task.ty);
                    return Err(NativeCompileError::new(
                        reachable_function.module,
                        None,
                        format!(
                            "native suspension requires a supported Task handle; got {actual_type:?}"
                        ),
                    ));
                }
            }
            suspensions_by_declaration.insert(declaration, suspensions);
            continuation_layouts_by_declaration.insert(declaration, layout);
        }
        let mut settings_builder = cranelift_codegen::settings::builder();
        settings_builder
            .set("opt_level", "speed")
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let flags = cranelift_codegen::settings::Flags::new(settings_builder);
        let isa_builder = cranelift_native::builder()
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_owned()))?;
        let isa = isa_builder
            .finish(flags)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut jit_builder = JITBuilder::with_isa(isa, default_libcall_names());
        jit_builder.symbol(
            "vj_native_host_call_thunk",
            native_host_call_thunk as *const u8,
        );
        #[cfg(feature = "solution-native-baseline")]
        jit_builder.symbol(
            "vj_native_string_literal",
            native_string_literal as *const u8,
        );
        jit_builder.symbol("vj_native_frame_enter", native_frame_enter as *const u8);
        jit_builder.symbol("vj_native_frame_leave", native_frame_leave as *const u8);
        jit_builder.symbol("vj_native_suspend", native_suspend as *const u8);
        jit_builder.symbol("vj_native_resume_value", native_resume_value as *const u8);
        jit_builder.symbol("vj_native_create_task", native_create_task as *const u8);
        let mut module = JITModule::new(jit_builder);
        let frontend_config = module.isa().frontend_config();
        let pointer_type = module.isa().pointer_type();
        let mut host_call_signature = module.make_signature();
        host_call_signature.params.push(AbiParam::new(pointer_type));
        host_call_signature.params.push(AbiParam::new(types::I32));
        host_call_signature.params.push(AbiParam::new(types::I32));
        host_call_signature.params.push(AbiParam::new(types::I32));
        host_call_signature.params.push(AbiParam::new(types::I32));
        host_call_signature.params.push(AbiParam::new(pointer_type));
        host_call_signature.params.push(AbiParam::new(types::I64));
        host_call_signature.params.push(AbiParam::new(pointer_type));
        host_call_signature.returns.push(AbiParam::new(types::I32));
        let host_call_id = module
            .declare_function(
                "vj_native_host_call_thunk",
                Linkage::Import,
                &host_call_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut string_literal_signature = module.make_signature();
        string_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_literal_signature
            .params
            .push(AbiParam::new(pointer_type));
        string_literal_signature
            .params
            .push(AbiParam::new(types::I64));
        string_literal_signature
            .returns
            .push(AbiParam::new(types::I64));
        let string_literal_id = module
            .declare_function(
                "vj_native_string_literal",
                Linkage::Import,
                &string_literal_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut frame_signature = module.make_signature();
        frame_signature.params.push(AbiParam::new(pointer_type));
        frame_signature.returns.push(AbiParam::new(types::I32));
        let frame_enter_id = module
            .declare_function("vj_native_frame_enter", Linkage::Import, &frame_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        frame_signature.returns.clear();
        let frame_leave_id = module
            .declare_function("vj_native_frame_leave", Linkage::Import, &frame_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut suspend_signature = module.make_signature();
        suspend_signature.params.push(AbiParam::new(pointer_type));
        suspend_signature.params.push(AbiParam::new(types::I64));
        suspend_signature.params.push(AbiParam::new(types::I32));
        suspend_signature.params.push(AbiParam::new(types::I32));
        suspend_signature.returns.push(AbiParam::new(types::I32));
        let suspend_id = module
            .declare_function("vj_native_suspend", Linkage::Import, &suspend_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut resume_value_signature = module.make_signature();
        resume_value_signature
            .params
            .push(AbiParam::new(pointer_type));
        resume_value_signature
            .params
            .push(AbiParam::new(types::I32));
        resume_value_signature
            .returns
            .push(AbiParam::new(types::I64));
        let resume_value_id = module
            .declare_function(
                "vj_native_resume_value",
                Linkage::Import,
                &resume_value_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut create_task_signature = module.make_signature();
        create_task_signature
            .params
            .push(AbiParam::new(pointer_type));
        create_task_signature.params.push(AbiParam::new(types::I32));
        create_task_signature.params.push(AbiParam::new(types::I32));
        create_task_signature
            .params
            .push(AbiParam::new(pointer_type));
        create_task_signature.params.push(AbiParam::new(types::I64));
        create_task_signature
            .params
            .push(AbiParam::new(pointer_type));
        create_task_signature
            .returns
            .push(AbiParam::new(types::I32));
        let create_task_id = module
            .declare_function(
                "vj_native_create_task",
                Linkage::Import,
                &create_task_signature,
            )
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut function_ids = HashMap::<DeclarationId, FuncId>::with_capacity(reachable.len());
        for (index, reachable_function) in reachable.iter().enumerate() {
            validate_native_signature(
                program,
                reachable_function,
                reachable_function.declaration == function.declaration,
            )?;
            let declaration = reachable_function.declaration.ok_or_else(|| {
                NativeCompileError::new(
                    reachable_function.module,
                    None,
                    "native direct calls require named function declarations".to_owned(),
                )
            })?;
            let mut signature = module.make_signature();
            signature
                .params
                .push(AbiParam::new(module.isa().pointer_type()));
            signature.params.resize(
                1 + reachable_function.parameters.len(),
                AbiParam::new(types::I64),
            );
            signature.returns.push(AbiParam::new(types::I64));
            let linkage = Linkage::Local;
            let name = format!("vj_native_function_{index}");
            let function_id = module
                .declare_function(&name, linkage, &signature)
                .map_err(|error| {
                    NativeCompileError::new(reachable_function.module, None, error.to_string())
                })?;
            function_ids.insert(declaration, function_id);
        }

        for reachable_function in &reachable {
            let declaration = reachable_function.declaration.unwrap();
            let suspensions = suspensions_by_declaration
                .get(&declaration)
                .map(Vec::as_slice)
                .unwrap_or(&[]);
            #[cfg(feature = "solution-native-baseline")]
            let safepoints = safepoints_by_declaration
                .get(&declaration)
                .map(Vec::as_slice)
                .unwrap_or(&[]);
            #[cfg(not(feature = "solution-native-baseline"))]
            let safepoints: &[CfgSafepointLiveness] = &[];
            let function_id = function_ids[&declaration];
            let mut context = module.make_context();
            context.func.signature = module.make_signature();
            context
                .func
                .signature
                .params
                .push(AbiParam::new(module.isa().pointer_type()));
            context.func.signature.params.resize(
                1 + reachable_function.parameters.len(),
                AbiParam::new(types::I64),
            );
            context
                .func
                .signature
                .returns
                .push(AbiParam::new(types::I64));
            let mut builder_context = FunctionBuilderContext::new();
            lower_function(
                program,
                reachable_function,
                &mut context.func,
                &mut builder_context,
                frontend_config,
                pointer_type,
                &mut module,
                &function_ids,
                host_call_id,
                string_literal_id,
                frame_enter_id,
                frame_leave_id,
                suspend_id,
                resume_value_id,
                create_task_id,
                suspensions,
                safepoints,
                continuation_layouts_by_declaration
                    .get(&declaration)
                    .expect("reachable declaration has continuation layout"),
                callable_facts
                    .get(&declaration)
                    .expect("compiled declaration has callable analysis"),
            )?;
            module
                .define_function(function_id, &mut context)
                .map_err(|error| {
                    NativeCompileError::new(reachable_function.module, None, error.to_string())
                })?;
            module.clear_context(&mut context);
        }

        let entry_declaration = function.declaration.unwrap();
        let entry_id = function_ids[&entry_declaration];
        let entry_suspensions = suspensions_by_declaration
            .get(&entry_declaration)
            .map(Vec::as_slice)
            .unwrap_or(&[]);
        let mut entry_signature = module.make_signature();
        entry_signature
            .params
            .push(AbiParam::new(module.isa().pointer_type()));
        entry_signature
            .params
            .push(AbiParam::new(module.isa().pointer_type()));
        entry_signature.returns.push(AbiParam::new(types::I32));
        let entry_wrapper_id = module
            .declare_function("vj_native_entry_abi_v2", Linkage::Export, &entry_signature)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        let mut wrapper_context = module.make_context();
        wrapper_context.func.signature = entry_signature;
        let mut wrapper_builder_context = FunctionBuilderContext::new();
        let mut wrapper =
            FunctionBuilder::new(&mut wrapper_context.func, &mut wrapper_builder_context);
        let wrapper_block = wrapper.create_block();
        wrapper.append_block_params_for_function_params(wrapper_block);
        wrapper.switch_to_block(wrapper_block);
        let runtime_context = wrapper.block_params(wrapper_block)[0];
        let frame_pointer = wrapper.block_params(wrapper_block)[1];
        let failed_status = wrapper
            .ins()
            .iconst(types::I32, i64::from(VjStatus::FAILED.0));
        let success_status = wrapper.ins().iconst(types::I32, i64::from(VjStatus::OK.0));
        let pending_status = wrapper
            .ins()
            .iconst(types::I32, i64::from(VjStatus::PENDING.0));
        let failed_block = wrapper.create_block();
        let frame_state_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, resume_state))
            .map_err(|_| {
            NativeCompileError::new(
                function.module,
                None,
                "native frame state offset exceeds Cranelift range".to_owned(),
            )
        })?;
        let frame_state = wrapper.ins().load(
            types::I32,
            MemFlagsData::trusted(),
            frame_pointer,
            frame_state_offset,
        );
        let frame_valid_block = wrapper.create_block();
        if entry_suspensions.is_empty() {
            let is_initial_entry = wrapper.ins().icmp_imm_s(IntCC::Equal, frame_state, 0);
            wrapper
                .ins()
                .brif(is_initial_entry, frame_valid_block, &[], failed_block, &[]);
        } else {
            wrapper.ins().jump(frame_valid_block, &[]);
        }
        wrapper.switch_to_block(frame_valid_block);

        let slot_count_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, slot_count))
            .map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native frame slot-count offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let slot_count = wrapper.ins().load(
            types::I32,
            MemFlagsData::trusted(),
            frame_pointer,
            slot_count_offset,
        );
        let values_offset =
            i32::try_from(std::mem::offset_of!(VjNativeFrame, values)).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native frame values offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let values_pointer = wrapper.ins().load(
            pointer_type,
            MemFlagsData::trusted(),
            frame_pointer,
            values_offset,
        );
        let no_value_slots = wrapper.ins().icmp_imm_s(IntCC::Equal, slot_count, 0);
        let has_value_slots = wrapper.ins().icmp_imm_s(IntCC::NotEqual, values_pointer, 0);
        let expected_slot_count =
            i32::try_from(continuation_layouts_by_declaration[&entry_declaration].slot_count)
                .map_err(|_| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        "native continuation slot count exceeds Cranelift range".to_owned(),
                    )
                })?;
        let slot_count_matches =
            wrapper
                .ins()
                .icmp_imm_s(IntCC::Equal, slot_count, i64::from(expected_slot_count));
        let storage_valid = wrapper.ins().bor(no_value_slots, has_value_slots);
        let slots_valid = wrapper.ins().band(storage_valid, slot_count_matches);
        let slots_valid_block = wrapper.create_block();
        wrapper
            .ins()
            .brif(slots_valid, slots_valid_block, &[], failed_block, &[]);
        wrapper.switch_to_block(slots_valid_block);

        let argument_count_offset =
            i32::try_from(std::mem::offset_of!(VjNativeFrame, argument_count)).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native frame argument-count offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let argument_count = wrapper.ins().load(
            types::I32,
            MemFlagsData::trusted(),
            frame_pointer,
            argument_count_offset,
        );
        let expected_argument_count = i32::try_from(function.parameters.len()).map_err(|_| {
            NativeCompileError::new(
                function.module,
                None,
                "native argument count exceeds Cranelift range".to_owned(),
            )
        })?;
        let argument_count_matches = wrapper.ins().icmp_imm_s(
            IntCC::Equal,
            argument_count,
            i64::from(expected_argument_count),
        );
        let argument_count_valid_block = wrapper.create_block();
        wrapper.ins().brif(
            argument_count_matches,
            argument_count_valid_block,
            &[],
            failed_block,
            &[],
        );
        wrapper.switch_to_block(argument_count_valid_block);

        let arguments_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, arguments))
            .map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native frame arguments offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let arguments_pointer = wrapper.ins().load(
            pointer_type,
            MemFlagsData::trusted(),
            frame_pointer,
            arguments_offset,
        );
        if !function.parameters.is_empty() {
            let arguments_pointer_valid =
                wrapper
                    .ins()
                    .icmp_imm_s(IntCC::NotEqual, arguments_pointer, 0);
            let arguments_valid_block = wrapper.create_block();
            wrapper.ins().brif(
                arguments_pointer_valid,
                arguments_valid_block,
                &[],
                failed_block,
                &[],
            );
            wrapper.switch_to_block(arguments_valid_block);
        }

        let mut native_arguments = Vec::with_capacity(function.parameters.len());
        for (index, parameter) in function.parameters.iter().enumerate() {
            let byte_offset = index
                .checked_mul(std::mem::size_of::<VjValue>())
                .ok_or_else(|| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        "native argument offset overflow".to_owned(),
                    )
                })?;
            let offset = i32::try_from(byte_offset).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native argument offset exceeds Cranelift range".to_owned(),
                )
            })?;
            let value_pointer = wrapper
                .ins()
                .iadd_imm_s(arguments_pointer, i64::from(offset));
            let expected_tag = native_value_tag(program, parameter.ty).ok_or_else(|| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native entry parameter has an unsupported value type".to_owned(),
                )
            })?;
            let tag_offset = i32::try_from(std::mem::offset_of!(VjValue, tag)).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native value tag offset exceeds Cranelift range".to_owned(),
                )
            })?;
            let tag = wrapper.ins().load(
                types::I32,
                MemFlagsData::trusted(),
                value_pointer,
                tag_offset,
            );
            let tag_matches = wrapper
                .ins()
                .icmp_imm_s(IntCC::Equal, tag, i64::from(expected_tag));
            let tag_valid_block = wrapper.create_block();
            wrapper
                .ins()
                .brif(tag_matches, tag_valid_block, &[], failed_block, &[]);
            wrapper.switch_to_block(tag_valid_block);

            let auxiliary_offset = i32::try_from(std::mem::offset_of!(VjValue, auxiliary))
                .map_err(|_| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        "native value auxiliary offset exceeds Cranelift range".to_owned(),
                    )
                })?;
            let auxiliary = wrapper.ins().load(
                types::I32,
                MemFlagsData::trusted(),
                value_pointer,
                auxiliary_offset,
            );
            let auxiliary_is_zero = wrapper.ins().icmp_imm_s(IntCC::Equal, auxiliary, 0);
            let auxiliary_valid_block = wrapper.create_block();
            wrapper.ins().brif(
                auxiliary_is_zero,
                auxiliary_valid_block,
                &[],
                failed_block,
                &[],
            );
            wrapper.switch_to_block(auxiliary_valid_block);

            let payload_offset =
                i32::try_from(std::mem::offset_of!(VjValue, payload)).map_err(|_| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        "native value payload offset exceeds Cranelift range".to_owned(),
                    )
                })?;
            let payload = wrapper.ins().load(
                types::I64,
                MemFlagsData::trusted(),
                value_pointer,
                payload_offset,
            );
            if expected_tag == VJ_VALUE_BOOL {
                let is_canonical_bool =
                    wrapper
                        .ins()
                        .icmp_imm_s(IntCC::UnsignedLessThanOrEqual, payload, 1);
                let bool_valid_block = wrapper.create_block();
                wrapper
                    .ins()
                    .brif(is_canonical_bool, bool_valid_block, &[], failed_block, &[]);
                wrapper.switch_to_block(bool_valid_block);
            }
            native_arguments.push(payload);
        }
        let entry_reference = module.declare_func_in_func(entry_id, wrapper.func);
        native_arguments.insert(0, runtime_context);
        let entry_call = wrapper.ins().call(entry_reference, &native_arguments);
        let result = wrapper.inst_results(entry_call)[0];
        let result_tag = native_result_tag(program, function.result).ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "native entry result has an unsupported value type".to_owned(),
            )
        })?;
        let context_status_offset =
            i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native context status offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let runtime_status = wrapper.ins().load(
            types::I32,
            MemFlagsData::trusted(),
            runtime_context,
            context_status_offset,
        );
        let context_is_ok = wrapper.ins().icmp_imm_s(IntCC::Equal, runtime_status, 0);
        let write_result_block = wrapper.create_block();
        let check_pending_block = wrapper.create_block();
        wrapper.ins().brif(
            context_is_ok,
            write_result_block,
            &[],
            check_pending_block,
            &[],
        );
        wrapper.switch_to_block(check_pending_block);
        let context_is_pending =
            wrapper
                .ins()
                .icmp_imm_s(IntCC::Equal, runtime_status, i64::from(VjStatus::PENDING.0));
        let pending_block = wrapper.create_block();
        wrapper
            .ins()
            .brif(context_is_pending, pending_block, &[], failed_block, &[]);
        wrapper.switch_to_block(pending_block);
        wrapper.ins().return_(&[pending_status]);
        wrapper.switch_to_block(write_result_block);
        let result_offset =
            i32::try_from(std::mem::offset_of!(VjNativeFrame, result)).map_err(|_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native frame result offset exceeds Cranelift range".to_owned(),
                )
            })?;
        let result_pointer = wrapper
            .ins()
            .iadd_imm_s(frame_pointer, i64::from(result_offset));
        let result_tag_value = wrapper.ins().iconst(types::I32, i64::from(result_tag));
        let zero_auxiliary = wrapper.ins().iconst(types::I32, 0);
        wrapper
            .ins()
            .store(MemFlagsData::trusted(), result_tag_value, result_pointer, 0);
        wrapper
            .ins()
            .store(MemFlagsData::trusted(), zero_auxiliary, result_pointer, 4);
        wrapper
            .ins()
            .store(MemFlagsData::trusted(), result, result_pointer, 8);
        wrapper.ins().return_(&[success_status]);
        wrapper.switch_to_block(failed_block);
        wrapper.ins().return_(&[failed_status]);
        wrapper.seal_all_blocks();
        wrapper.finalize(frontend_config);
        module
            .define_function(entry_wrapper_id, &mut wrapper_context)
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;
        module.clear_context(&mut wrapper_context);
        module
            .finalize_definitions()
            .map_err(|error| NativeCompileError::new(function.module, None, error.to_string()))?;

        let address = module.get_finalized_function(entry_wrapper_id);
        // SAFETY: Cranelift emitted this function from the exact C ABI signature
        // declared by VjNativeStepFn. `module` stays alive for the lifetime of
        // the typed function pointer and owns its executable code.
        let entry = unsafe { std::mem::transmute::<*const u8, VjNativeStepFn>(address) };
        let parameter_tags = function
            .parameters
            .iter()
            .map(|parameter| {
                native_value_tag(program, parameter.ty).ok_or_else(|| {
                    NativeCompileError::new(
                        function.module,
                        None,
                        "native parameter has an unsupported value type".to_owned(),
                    )
                })
            })
            .collect::<Result<Vec<_>, _>>()?;
        let result_tag = native_result_tag(program, function.result).ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "native function result has an unsupported value type".to_owned(),
            )
        })?;
        Ok(Self {
            module,
            entry,
            parameter_tags,
            result_tag,
            continuation_slot_count: continuation_layouts_by_declaration
                .get(&entry_declaration)
                .map_or(0, |layout| layout.slot_count),
            #[cfg(feature = "solution-native-baseline")]
            async_dependencies,
        })
    }

    #[cfg(feature = "solution-native-baseline")]
    pub(crate) fn entry_step(&self) -> VjNativeStepFn {
        self.entry
    }

    #[cfg(any(feature = "solution-native-baseline", feature = "solution-tiered-jit"))]
    pub(crate) fn new_activation(&self) -> NativeActivation {
        NativeActivation::with_slot_count(self.continuation_slot_count)
    }

    #[cfg(feature = "solution-native-baseline")]
    fn task_entry(&self) -> NativeTaskEntry {
        NativeTaskEntry {
            step: self.entry,
            continuation_slot_count: self.continuation_slot_count,
        }
    }

    #[cfg(feature = "solution-tiered-jit")]
    pub(crate) fn call(&self, arguments: &[i64]) -> Option<VjValue> {
        let mut context = NativeRuntimeContext {
            status: 0,
            depth: 1,
            user_data: std::ptr::null_mut(),
            frame: std::ptr::null_mut(),
            safepoint_roots: std::ptr::null_mut(),
            pending_result_type: None,
            resume_error: None,
        };
        let result = self.call_with_context(&mut context, arguments)?;
        (context.status == 0).then_some(result)
    }

    fn call_with_context(
        &self,
        context: &mut NativeRuntimeContext,
        arguments: &[i64],
    ) -> Option<VjValue> {
        if arguments.len() != self.parameter_tags.len() {
            return None;
        }
        // Keep the owning module observably borrowed across the native call.
        let _module_lifetime = &self.module;
        let mut inline_values = [VjValue::default(); INLINE_NATIVE_ARGUMENTS];
        let mut overflow_values = Vec::new();
        let values = if arguments.len() <= inline_values.len() {
            &mut inline_values[..arguments.len()]
        } else {
            overflow_values.reserve(arguments.len());
            overflow_values.extend(arguments.iter().zip(&self.parameter_tags).map(
                |(value, tag)| VjValue {
                    tag: *tag,
                    auxiliary: 0,
                    payload: *value as u64,
                },
            ));
            &mut overflow_values[..]
        };
        if arguments.len() <= INLINE_NATIVE_ARGUMENTS {
            for ((slot, value), tag) in values.iter_mut().zip(arguments).zip(&self.parameter_tags) {
                *slot = VjValue {
                    tag: *tag,
                    auxiliary: 0,
                    payload: *value as u64,
                };
            }
        }
        let mut activation = self.new_activation();
        let status = activation.invoke(
            self.entry,
            (context as *mut NativeRuntimeContext).cast(),
            values,
        )?;
        if status != VjStatus::OK {
            context.status = 1;
        }
        let mut result = activation.result;
        let mut expected_task_arena = None;
        #[cfg(feature = "solution-native-baseline")]
        if result.tag == VJ_VALUE_TASK_HANDLE && !context.user_data.is_null() {
            // SAFETY: native baseline entry calls provide the paired adapter
            // in user_data for the entire generated invocation.
            let adapter = unsafe { &mut *context.user_data.cast::<NativeHostAdapter<'_, '_>>() };
            let arena = adapter.state.native_task_arena_id();
            expected_task_arena = Some(arena);
            if result.auxiliary == 0 {
                result.auxiliary = arena;
            }
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        let _ = &mut expected_task_arena;
        let valid_auxiliary = if result.tag == VJ_VALUE_TASK_HANDLE {
            expected_task_arena.map_or(result.auxiliary == 0, |arena| result.auxiliary == arena)
        } else {
            result.auxiliary == 0
        };
        if status == VjStatus::OK && (result.tag != self.result_tag || !valid_auxiliary) {
            context.status = 1;
        }
        Some(result)
    }
}

fn lower_host_call(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    result: crate::cfg_ir::CfgValue,
    module_index: u32,
    ordinal: usize,
    arguments: &[crate::cfg_ir::CfgCallArgument],
    value_variables: &[Variable],
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    module: &mut JITModule,
    host_call_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let ordinal = u32::try_from(ordinal)
        .map_err(|_| fail("host function ordinal exceeds native ABI range"))?;
    let expected_tag = if is_builtin(program, Some(result.ty), BuiltinType::Int) {
        VJ_VALUE_INT
    } else if is_builtin(program, Some(result.ty), BuiltinType::Bool) {
        VJ_VALUE_BOOL
    } else if is_task_type(program, result.ty) {
        VJ_VALUE_TASK_HANDLE
    } else {
        return Err(fail(
            "native host calls currently support Int, Bool, and Task results",
        ));
    };

    let argument_pointer = if arguments.is_empty() {
        builder.ins().iconst(pointer_type, 0)
    } else {
        let byte_size = arguments
            .len()
            .checked_mul(std::mem::size_of::<VjValue>())
            .and_then(|size| u32::try_from(size).ok())
            .ok_or_else(|| fail("native host argument buffer exceeds ABI range"))?;
        let slot = builder.create_sized_stack_slot(StackSlotData::new(
            StackSlotKind::ExplicitSlot,
            byte_size,
            3,
        ));
        for (index, argument) in arguments.iter().enumerate() {
            let argument_type = argument.value.ty;
            let (tag, payload) = if is_builtin(program, Some(argument_type), BuiltinType::Int) {
                (
                    VJ_VALUE_INT,
                    use_value(builder, value_variables, argument.value.id, function)
                        .map_err(|message| fail(&message))?,
                )
            } else if is_builtin(program, Some(argument_type), BuiltinType::Bool) {
                (
                    VJ_VALUE_BOOL,
                    use_value(builder, value_variables, argument.value.id, function)
                        .map_err(|message| fail(&message))?,
                )
            } else if is_builtin(program, Some(argument_type), BuiltinType::String) {
                #[cfg(feature = "solution-native-baseline")]
                let string_argument = (
                    VJ_VALUE_HEAP_HANDLE,
                    use_value(builder, value_variables, argument.value.id, function)
                        .map_err(|message| fail(&message))?,
                );
                #[cfg(not(feature = "solution-native-baseline"))]
                return Err(fail("native backend does not support String arguments"));
                #[cfg(feature = "solution-native-baseline")]
                string_argument
            } else if is_task_type(program, argument_type) {
                (
                    VJ_VALUE_TASK_HANDLE,
                    use_value(builder, value_variables, argument.value.id, function)
                        .map_err(|message| fail(&message))?,
                )
            } else {
                return Err(fail(
                    "native host calls currently accept only Int, Bool, String, and Task arguments",
                ));
            };
            let base = index
                .checked_mul(std::mem::size_of::<VjValue>())
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native host argument offset exceeds Cranelift range"))?;
            let tag_value = builder.ins().iconst(types::I32, i64::from(tag));
            let zero = builder.ins().iconst(types::I32, 0);
            let record_pointer = builder.ins().stack_addr(pointer_type, slot, base);
            builder
                .ins()
                .store(MemFlagsData::trusted(), tag_value, record_pointer, 0);
            builder
                .ins()
                .store(MemFlagsData::trusted(), zero, record_pointer, 4);
            builder
                .ins()
                .store(MemFlagsData::trusted(), payload, record_pointer, 8);
        }
        builder.ins().stack_addr(pointer_type, slot, 0)
    };
    let result_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        std::mem::size_of::<VjValue>() as u32,
        3,
    ));
    let result_pointer = builder.ins().stack_addr(pointer_type, result_slot, 0);
    let helper = module.declare_func_in_func(host_call_id, builder.func);
    let module_value = builder.ins().iconst(types::I32, i64::from(module_index));
    let ordinal_value = builder.ins().iconst(types::I32, i64::from(ordinal));
    let expected_tag_value = builder.ins().iconst(types::I32, i64::from(expected_tag));
    let expected_type_index = builder
        .ins()
        .iconst(types::I32, i64::from(result.ty.index()));
    let argument_count = builder.ins().iconst(types::I64, arguments.len() as i64);
    let call = builder.ins().call(
        helper,
        &[
            native_context,
            module_value,
            ordinal_value,
            expected_tag_value,
            expected_type_index,
            argument_pointer,
            argument_count,
            result_pointer,
        ],
    );
    let _ = call;
    guard_native_status(builder, native_context, error_block);
    let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload))
        .map_err(|_| fail("native value payload offset exceeds Cranelift range"))?;
    Ok(builder.ins().load(
        types::I64,
        MemFlagsData::trusted(),
        result_pointer,
        payload_offset,
    ))
}

fn lower_native_task_call(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    declaration: DeclarationId,
    argument_types: &[crate::types::TypeId],
    argument_values: &[cranelift_codegen::ir::Value],
    pointer_type: types::Type,
    module: &mut JITModule,
    create_task_id: FuncId,
    native_context: cranelift_codegen::ir::Value,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    if argument_types.len() != argument_values.len() {
        return Err(fail("native async-call argument layout is inconsistent"));
    }
    let argument_pointer = if argument_values.is_empty() {
        builder.ins().iconst(pointer_type, 0)
    } else {
        let byte_size = argument_values
            .len()
            .checked_mul(std::mem::size_of::<VjValue>())
            .and_then(|size| u32::try_from(size).ok())
            .ok_or_else(|| fail("native async-call argument buffer exceeds ABI range"))?;
        let slot = builder.create_sized_stack_slot(StackSlotData::new(
            StackSlotKind::ExplicitSlot,
            byte_size,
            3,
        ));
        for (index, (ty, payload)) in argument_types.iter().zip(argument_values).enumerate() {
            let tag = native_value_tag(program, *ty)
                .filter(|tag| *tag == VJ_VALUE_INT || *tag == VJ_VALUE_BOOL)
                .ok_or_else(|| fail("native async-call arguments must be Int or Bool"))?;
            let byte_offset = index
                .checked_mul(std::mem::size_of::<VjValue>())
                .and_then(|offset| i32::try_from(offset).ok())
                .ok_or_else(|| fail("native async-call argument offset exceeds ABI range"))?;
            let record = builder.ins().stack_addr(pointer_type, slot, byte_offset);
            let tag_value = builder.ins().iconst(types::I32, i64::from(tag));
            let zero = builder.ins().iconst(types::I32, 0);
            builder
                .ins()
                .store(MemFlagsData::trusted(), tag_value, record, 0);
            builder
                .ins()
                .store(MemFlagsData::trusted(), zero, record, 4);
            builder
                .ins()
                .store(MemFlagsData::trusted(), *payload, record, 8);
        }
        builder.ins().stack_addr(pointer_type, slot, 0)
    };
    let result_slot = builder.create_sized_stack_slot(StackSlotData::new(
        StackSlotKind::ExplicitSlot,
        std::mem::size_of::<VjValue>() as u32,
        3,
    ));
    let result_pointer = builder.ins().stack_addr(pointer_type, result_slot, 0);
    let module_index = u32::try_from(declaration.module.index())
        .map_err(|_| fail("native async-call module index exceeds ABI range"))?;
    let item_index = u32::try_from(declaration.item_index)
        .map_err(|_| fail("native async-call declaration index exceeds ABI range"))?;
    let helper = module.declare_func_in_func(create_task_id, builder.func);
    let module_value = builder.ins().iconst(types::I32, i64::from(module_index));
    let item_value = builder.ins().iconst(types::I32, i64::from(item_index));
    let argument_count = builder
        .ins()
        .iconst(types::I64, argument_values.len() as i64);
    let call = builder.ins().call(
        helper,
        &[
            native_context,
            module_value,
            item_value,
            argument_pointer,
            argument_count,
            result_pointer,
        ],
    );
    if builder.inst_results(call).is_empty() {
        return Err(fail("native task-creation helper returned no status"));
    }
    guard_native_status(builder, native_context, error_block);
    let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload))
        .map_err(|_| fail("native value payload offset exceeds Cranelift range"))?;
    Ok(builder.ins().load(
        types::I64,
        MemFlagsData::trusted(),
        result_pointer,
        payload_offset,
    ))
}

fn lower_native_dynamic_function_call(
    program: &TypedCfgProgram<'_>,
    caller: &TypedCfgFunction,
    source: crate::syntax::Span,
    callee: &crate::cfg_ir::CfgValue,
    targets: &[DeclarationId],
    arguments: &[crate::cfg_ir::CfgCallArgument],
    result: crate::cfg_ir::CfgValue,
    value_variables: &[Variable],
    function_ids: &HashMap<DeclarationId, FuncId>,
    _pointer_type: types::Type,
    module: &mut JITModule,
    native_context: cranelift_codegen::ir::Value,
    frame_enter_id: FuncId,
    frame_leave_id: FuncId,
    error_block: cranelift_codegen::ir::Block,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(caller.module, Some(source), message.to_owned());
    if targets.len() < 2 {
        return Err(fail(
            "native dynamic-call lowering requires multiple targets",
        ));
    }
    if !is_builtin(program, Some(result.ty), BuiltinType::Int)
        && !is_builtin(program, Some(result.ty), BuiltinType::Bool)
    {
        return Err(fail(
            "native multi-target calls currently require Int or Bool results",
        ));
    }
    for target_id in targets {
        let target = find_declaration(program, *target_id)
            .ok_or_else(|| fail("native dynamic-call target is not a checked function"))?;
        if target.asynchronous || !target.captures.is_empty() {
            return Err(fail(
                "native multi-target calls currently require synchronous functions without captures",
            ));
        }
        if target.parameters.len() != arguments.len() || target.result != Some(result.ty) {
            return Err(fail(
                "native dynamic-call targets have incompatible signatures",
            ));
        }
        for (parameter, argument) in target.parameters.iter().zip(arguments) {
            if parameter.ty != argument.value.ty
                || (!is_builtin(program, Some(parameter.ty), BuiltinType::Int)
                    && !is_builtin(program, Some(parameter.ty), BuiltinType::Bool)
                    && !is_function_type(program, parameter.ty))
            {
                return Err(fail(
                    "native multi-target calls currently accept matching Int, Bool, or function arguments",
                ));
            }
        }
        if !function_ids.contains_key(target_id) {
            return Err(fail(
                "native dynamic-call target is outside the compiled function set",
            ));
        }
    }

    let callee_value =
        use_value(builder, value_variables, callee.id, caller).map_err(|message| fail(&message))?;
    let native_arguments = arguments
        .iter()
        .map(|argument| {
            use_value(builder, value_variables, argument.value.id, caller)
                .map_err(|message| fail(&message))
        })
        .collect::<Result<Vec<_>, _>>()?;
    let dispatch_result = builder.declare_var(types::I64);
    let dispatch_block = builder.create_block();
    let merge_block = builder.create_block();
    builder.ins().jump(dispatch_block, &[]);
    let mut next_block = dispatch_block;
    for target in targets {
        let target_block = builder.create_block();
        let fallthrough = builder.create_block();
        builder.switch_to_block(next_block);
        let module_index = u32::try_from(target.module.index())
            .map_err(|_| fail("native function module index exceeds ABI range"))?;
        let declaration_index = u32::try_from(target.item_index)
            .map_err(|_| fail("native function declaration index exceeds ABI range"))?;
        let target_id = VjValue::function_id(module_index, declaration_index);
        let matches_target =
            builder
                .ins()
                .icmp_imm_s(IntCC::Equal, callee_value, target_id.payload as i64);
        builder
            .ins()
            .brif(matches_target, target_block, &[], fallthrough, &[]);

        builder.switch_to_block(target_block);
        let frame_enter = module.declare_func_in_func(frame_enter_id, builder.func);
        let enter_call = builder.ins().call(frame_enter, &[native_context]);
        guard_native_status(builder, native_context, error_block);
        if builder.inst_results(enter_call).is_empty() {
            return Err(fail("native frame entry did not return a status"));
        }
        let target_id = function_ids[target];
        let target_ref = module.declare_func_in_func(target_id, builder.func);
        let mut call_arguments = Vec::with_capacity(native_arguments.len() + 1);
        call_arguments.push(native_context);
        call_arguments.extend(native_arguments.iter().copied());
        let call = builder.ins().call(target_ref, &call_arguments);
        let frame_leave = module.declare_func_in_func(frame_leave_id, builder.func);
        builder.ins().call(frame_leave, &[native_context]);
        guard_native_status(builder, native_context, error_block);
        let Some(value) = builder.inst_results(call).first().copied() else {
            return Err(fail("native dynamic target call returned no value"));
        };
        builder.def_var(dispatch_result, value);
        builder.ins().jump(merge_block, &[]);
        next_block = fallthrough;
    }

    builder.switch_to_block(next_block);
    let status_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status))
        .map_err(|_| fail("native context status offset exceeds Cranelift range"))?;
    let failed_status = builder
        .ins()
        .iconst(types::I32, i64::from(VjStatus::FAILED.0));
    builder.ins().store(
        MemFlagsData::trusted(),
        failed_status,
        native_context,
        status_offset,
    );
    builder.ins().jump(error_block, &[]);
    builder.switch_to_block(merge_block);
    Ok(builder.use_var(dispatch_result))
}

fn native_frame_spill_pointer(
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    spill_index: usize,
    function: &TypedCfgFunction,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    let frame_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, frame))
        .map_err(|_| fail("native context frame offset exceeds Cranelift range"))?;
    let frame = builder.ins().load(
        pointer_type,
        MemFlagsData::trusted(),
        native_context,
        frame_offset,
    );
    let values_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, values))
        .map_err(|_| fail("native frame values offset exceeds Cranelift range"))?;
    let values = builder
        .ins()
        .load(pointer_type, MemFlagsData::trusted(), frame, values_offset);
    let byte_offset = spill_index
        .checked_mul(std::mem::size_of::<VjValue>())
        .and_then(|offset| i32::try_from(offset).ok())
        .ok_or_else(|| fail("native spill offset exceeds Cranelift range"))?;
    Ok(builder.ins().iadd_imm_s(values, i64::from(byte_offset)))
}

fn native_frame_spill_load(
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    spill_index: usize,
    function: &TypedCfgFunction,
    builder: &mut FunctionBuilder<'_>,
) -> Result<cranelift_codegen::ir::Value, NativeCompileError> {
    let pointer =
        native_frame_spill_pointer(native_context, pointer_type, spill_index, function, builder)?;
    let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload)).map_err(|_| {
        NativeCompileError::new(
            function.module,
            None,
            "native value payload offset exceeds Cranelift range".to_owned(),
        )
    })?;
    Ok(builder
        .ins()
        .load(types::I64, MemFlagsData::trusted(), pointer, payload_offset))
}

fn native_frame_spill_store(
    native_context: cranelift_codegen::ir::Value,
    pointer_type: types::Type,
    spill_index: usize,
    tag: u32,
    payload: cranelift_codegen::ir::Value,
    function: &TypedCfgFunction,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let pointer =
        native_frame_spill_pointer(native_context, pointer_type, spill_index, function, builder)?;
    let tag_offset = i32::try_from(std::mem::offset_of!(VjValue, tag)).map_err(|_| {
        NativeCompileError::new(
            function.module,
            None,
            "native value tag offset exceeds Cranelift range".to_owned(),
        )
    })?;
    let auxiliary_offset =
        i32::try_from(std::mem::offset_of!(VjValue, auxiliary)).map_err(|_| {
            NativeCompileError::new(
                function.module,
                None,
                "native value auxiliary offset exceeds Cranelift range".to_owned(),
            )
        })?;
    let payload_offset = i32::try_from(std::mem::offset_of!(VjValue, payload)).map_err(|_| {
        NativeCompileError::new(
            function.module,
            None,
            "native value payload offset exceeds Cranelift range".to_owned(),
        )
    })?;
    let tag_value = builder.ins().iconst(types::I32, i64::from(tag));
    let zero = builder.ins().iconst(types::I32, 0);
    builder
        .ins()
        .store(MemFlagsData::trusted(), tag_value, pointer, tag_offset);
    builder
        .ins()
        .store(MemFlagsData::trusted(), zero, pointer, auxiliary_offset);
    builder
        .ins()
        .store(MemFlagsData::trusted(), payload, pointer, payload_offset);
    Ok(())
}

fn guard_native_status(
    builder: &mut FunctionBuilder<'_>,
    native_context: cranelift_codegen::ir::Value,
    error_block: cranelift_codegen::ir::Block,
) {
    let status = builder.ins().load(
        types::I32,
        MemFlagsData::trusted(),
        native_context,
        i32::try_from(std::mem::offset_of!(NativeRuntimeContext, status)).unwrap(),
    );
    let is_ok = builder.ins().icmp_imm_s(IntCC::Equal, status, 0);
    let continuation = builder.create_block();
    builder
        .ins()
        .brif(is_ok, continuation, &[], error_block, &[]);
    builder.switch_to_block(continuation);
}

unsafe extern "C" fn native_host_call_thunk(
    context: *mut c_void,
    module_index: u32,
    ordinal: u32,
    expected_result_tag: u32,
    expected_result_type_index: u32,
    arguments: *const VjValue,
    argument_count: u64,
    result: *mut VjValue,
) -> VjStatus {
    if context.is_null() {
        return VjStatus::FAILED;
    }
    // SAFETY: generated code passes a pointer to the invocation-local context
    // created by NativeBaselineBackend and keeps it alive for this call.
    let runtime_context = unsafe { &mut *context.cast::<NativeRuntimeContext>() };
    if runtime_context.user_data.is_null() || result.is_null() {
        runtime_context.status = 1;
        return VjStatus::FAILED;
    }
    // SAFETY: user_data points to the adapter paired with the runtime context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let argument_count = match usize::try_from(argument_count) {
        Ok(count) if count <= 1_000_000 => count,
        _ => {
            adapter.error = Some(native_abi_error("native host argument count is invalid"));
            runtime_context.status = 1;
            return VjStatus::FAILED;
        }
    };
    if argument_count > 0 && arguments.is_null() {
        adapter.error = Some(native_abi_error("native host argument pointer is null"));
        runtime_context.status = 1;
        return VjStatus::FAILED;
    }
    // SAFETY: Cranelift allocated exactly argument_count VjValue records for
    // this invocation and passed their first address.
    let arguments = if argument_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(arguments, argument_count) }
    };
    let mut normalized_arguments = arguments.to_vec();
    let task_arena_id = adapter.state.native_task_arena_id();
    for value in &mut normalized_arguments {
        if value.tag == VJ_VALUE_TASK_HANDLE && value.auxiliary == 0 {
            value.auxiliary = task_arena_id;
        }
    }
    #[cfg(feature = "solution-native-baseline")]
    {
        let native_roots = match unsafe {
            native_safepoint_values(
                runtime_context.frame,
                &normalized_arguments,
                runtime_context.safepoint_roots,
                adapter.state.native_value_arena_id(),
                adapter.state.native_task_arena_id(),
            )
        } {
            Ok(roots) => roots,
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return VjStatus::FAILED;
            }
        };
        adapter.state.begin_native_safepoint(native_roots);
    }
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        adapter.call(
            module_index,
            ordinal,
            expected_result_tag,
            expected_result_type_index,
            &normalized_arguments,
        )
    }));
    #[cfg(feature = "solution-native-baseline")]
    {
        let root_scope = adapter.state.end_native_safepoint();
        if let Err(error) = root_scope {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return VjStatus::FAILED;
        }
    }
    match outcome {
        Ok(Ok(value)) => {
            // SAFETY: the caller supplied a writable result record for this call.
            unsafe { *result = value };
            VjStatus::OK
        }
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = 1;
            VjStatus::FAILED
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic in native host-call adapter"));
            runtime_context.status = 1;
            VjStatus::FAILED
        }
    }
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_string_literal(
    context: *mut NativeRuntimeContext,
    bytes: *const u8,
    byte_count: u64,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the invocation-local context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    const MAX_NATIVE_STRING_LITERAL_BYTES: usize = 16 * 1024 * 1024;
    let byte_count = match usize::try_from(byte_count) {
        Ok(count) if count <= MAX_NATIVE_STRING_LITERAL_BYTES => count,
        _ => {
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    if byte_count > 0 && bytes.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: generated code owns `byte_count` bytes in a stack slot through
    // this helper call, and the CFG literal was validated as UTF-8 source.
    let bytes = if byte_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(bytes, byte_count) }
    };
    let text = match std::str::from_utf8(bytes) {
        Ok(text) => text,
        Err(_) => {
            runtime_context.status = VjStatus::FAILED.0;
            return 0;
        }
    };
    // SAFETY: user_data points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    match catch_unwind(AssertUnwindSafe(|| {
        adapter
            .state
            .intern_native_string(std::sync::Arc::<str>::from(text))
    })) {
        Ok(Ok(handle)) => handle.payload as i64,
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
        Err(_) => {
            adapter.error = Some(native_abi_error(
                "panic while interning a native string literal",
            ));
            runtime_context.status = VjStatus::FAILED.0;
            0
        }
    }
}

const _: crate::native_abi::VjHostCallFn = native_host_call_thunk;
#[cfg(feature = "solution-native-baseline")]
const _: NativeStringLiteral = native_string_literal;

/// Copy managed-value and task handles that remain live while a runtime helper
/// may collect either owner. Scalar values need no runtime root.
#[cfg(feature = "solution-native-baseline")]
unsafe fn native_safepoint_values(
    frame: *mut VjNativeFrame,
    arguments: &[VjValue],
    mut safepoint_roots: *mut NativeSafepointRoots,
    value_arena_id: u32,
    task_arena_id: u32,
) -> Result<Vec<VjValue>, RuntimeError> {
    fn push_heap_handle(roots: &mut Vec<VjValue>, mut value: VjValue, arena_id: u32) {
        if value.tag == VJ_VALUE_HEAP_HANDLE {
            if value.auxiliary == 0 {
                value.auxiliary = arena_id;
            }
            roots.push(value);
        }
    }
    fn push_task_handle(roots: &mut Vec<VjValue>, mut value: VjValue, arena_id: u32) {
        if value.tag == VJ_VALUE_TASK_HANDLE {
            if value.auxiliary == 0 {
                value.auxiliary = arena_id;
            }
            roots.push(value);
        }
    }
    let mut roots = Vec::new();
    for argument in arguments {
        push_heap_handle(&mut roots, *argument, value_arena_id);
        push_task_handle(&mut roots, *argument, task_arena_id);
    }
    const MAX_NATIVE_ROOT_FRAMES: usize = 4096;
    const MAX_NATIVE_ROOT_SLOTS: usize = 1_000_000;
    let mut root_frame_count = 0;
    while !safepoint_roots.is_null() {
        root_frame_count += 1;
        if root_frame_count > MAX_NATIVE_ROOT_FRAMES {
            return Err(native_abi_error("native safepoint root chain is too deep"));
        }
        // SAFETY: each published node is a generated stack record linked only
        // while its activation is live on this owner thread.
        let root_frame = unsafe { &*safepoint_roots };
        let value_count = usize::try_from(root_frame.value_count)
            .ok()
            .filter(|count| *count <= MAX_NATIVE_ROOT_SLOTS)
            .ok_or_else(|| native_abi_error("native safepoint root count is invalid"))?;
        if root_frame.reserved != 0 {
            return Err(native_abi_error(
                "native safepoint root reserved field is nonzero",
            ));
        }
        if value_count > 0 && root_frame.values.is_null() {
            return Err(native_abi_error(
                "native safepoint root value pointer is null",
            ));
        }
        if value_count > 0 {
            // SAFETY: the generated activation owns `value_count` records for
            // at least the duration of the helper call that snapshots them.
            for value in unsafe { std::slice::from_raw_parts(root_frame.values, value_count) } {
                push_heap_handle(&mut roots, *value, value_arena_id);
                push_task_handle(&mut roots, *value, task_arena_id);
            }
        }
        safepoint_roots = root_frame.previous;
    }
    if frame.is_null() {
        return Ok(roots);
    }
    // SAFETY: callers pass the active frame installed by NativeActivation::invoke.
    let frame = unsafe { &*frame };
    let slot_count = usize::try_from(frame.slot_count)
        .ok()
        .filter(|count| *count <= MAX_NATIVE_ROOT_SLOTS)
        .ok_or_else(|| native_abi_error("native safepoint slot count is invalid"))?;
    let argument_count = usize::try_from(frame.argument_count)
        .ok()
        .filter(|count| *count <= MAX_NATIVE_ROOT_SLOTS)
        .ok_or_else(|| native_abi_error("native safepoint argument count is invalid"))?;
    if slot_count > 0 && frame.values.is_null() {
        return Err(native_abi_error("native safepoint slot pointer is null"));
    }
    if argument_count > 0 && frame.arguments.is_null() {
        return Err(native_abi_error(
            "native safepoint argument pointer is null",
        ));
    }
    // SAFETY: the frame ABI counts and pointers are created together by
    // NativeActivation::invoke and remain live for the complete helper call.
    if slot_count > 0 {
        for value in unsafe { std::slice::from_raw_parts(frame.values, slot_count) } {
            push_heap_handle(&mut roots, *value, value_arena_id);
            push_task_handle(&mut roots, *value, task_arena_id);
        }
    }
    if argument_count > 0 {
        for value in unsafe { std::slice::from_raw_parts(frame.arguments, argument_count) } {
            push_heap_handle(&mut roots, *value, value_arena_id);
            push_task_handle(&mut roots, *value, task_arena_id);
        }
    }
    push_heap_handle(&mut roots, frame.resume_value, value_arena_id);
    push_task_handle(&mut roots, frame.resume_value, task_arena_id);
    push_heap_handle(&mut roots, frame.result, value_arena_id);
    push_task_handle(&mut roots, frame.result, task_arena_id);
    Ok(roots)
}

#[cfg(feature = "solution-native-baseline")]
unsafe extern "C" fn native_create_task(
    context: *mut NativeRuntimeContext,
    module_index: u32,
    item_index: u32,
    arguments: *const VjValue,
    argument_count: u64,
    result: *mut VjValue,
) -> i32 {
    if context.is_null() || result.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the invocation-local context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: user_data points at the adapter paired with this context.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let argument_count = match usize::try_from(argument_count) {
        Ok(count) if count <= 1024 => count,
        _ => {
            adapter.error = Some(native_abi_error("native task argument count is invalid"));
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
    };
    if argument_count > 0 && arguments.is_null() {
        adapter.error = Some(native_abi_error("native task argument pointer is null"));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    // SAFETY: generated code allocates an argument record for every argument.
    let native_arguments = if argument_count == 0 {
        &[][..]
    } else {
        unsafe { std::slice::from_raw_parts(arguments, argument_count) }
    };
    let declaration = DeclarationId {
        module: ModuleId::from_index(module_index),
        item_index: item_index as usize,
    };
    let Some(function) = find_declaration(adapter.program, declaration) else {
        adapter.error = Some(native_abi_error("native async-call target is not checked"));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    let Some(entry) = adapter.state.native_task_entry(&declaration) else {
        adapter.error = Some(native_abi_error(
            "native async-call target was not compiled",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    if !function.asynchronous || function.parameters.len() != argument_count {
        adapter.error = Some(native_abi_error(
            "native async-call signature is inconsistent",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    }
    let task_arena_id = adapter.state.native_task_arena_id();
    let mut normalized_native_arguments = native_arguments.to_vec();
    for native in &mut normalized_native_arguments {
        if native.tag == VJ_VALUE_TASK_HANDLE && native.auxiliary == 0 {
            native.auxiliary = task_arena_id;
        }
    }
    let mut decoded_arguments = Vec::with_capacity(argument_count);
    for (native, parameter) in normalized_native_arguments.iter().zip(&function.parameters) {
        if native_value_tag(adapter.program, parameter.ty) != Some(native.tag)
            || (native.tag == VJ_VALUE_TASK_HANDLE && native.auxiliary != task_arena_id)
            || (native.tag != VJ_VALUE_TASK_HANDLE && native.auxiliary != 0)
        {
            adapter.error = Some(RuntimeError {
                module: Some(function.module),
                span: Some(crate::syntax::Span { start: 0, end: 0 }),
                kind: RuntimeErrorKind::ArgumentTypeMismatch,
            });
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
        let decoded = decode_host_argument(*native, adapter.state);
        match decoded {
            Ok(value) => decoded_arguments.push(value),
            Err(error) => {
                adapter.error = Some(error);
                runtime_context.status = VjStatus::FAILED.0;
                return 1;
            }
        }
    }
    let activation = NativeActivation::for_native_task(
        entry.continuation_slot_count,
        normalized_native_arguments,
    );
    let task = match adapter.state.create_native_task(
        function,
        decoded_arguments,
        activation,
        entry.step,
        adapter.program.types(),
    ) {
        Ok(task) => task,
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            return 1;
        }
    };
    match adapter.state.encode_native_task(task) {
        Ok(value) => {
            // SAFETY: result points to the generated call's writable ABI slot.
            unsafe { *result = value };
            0
        }
        Err(error) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
    }
}

#[cfg(not(feature = "solution-native-baseline"))]
unsafe extern "C" fn native_create_task(
    context: *mut NativeRuntimeContext,
    _module_index: u32,
    _item_index: u32,
    _arguments: *const VjValue,
    _argument_count: u64,
    _result: *mut VjValue,
) -> i32 {
    if !context.is_null() {
        // SAFETY: generated code supplies the active runtime context.
        unsafe { (*context).status = VjStatus::FAILED.0 };
    }
    1
}

unsafe extern "C" fn native_suspend(
    context: *mut NativeRuntimeContext,
    task_payload: i64,
    result_type_index: u32,
    resume_state: u32,
) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: generated code passes the invocation-local runtime context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() || runtime_context.frame.is_null() || resume_state == 0 {
        runtime_context.status = 1;
        return 1;
    }
    // SAFETY: the context points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    let task_value = VjValue {
        tag: VJ_VALUE_TASK_HANDLE,
        auxiliary: adapter.state.native_task_arena_id(),
        payload: task_payload as u64,
    };
    let Some(expected_result_type) = adapter.program.types().type_id_at_index(result_type_index)
    else {
        adapter.error = Some(native_abi_error(
            "native await result type identity is invalid",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 1;
    };
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        adapter
            .state
            .validate_native_await(task_value, expected_result_type)
    }));
    match outcome {
        Ok(Ok(_)) => {
            // SAFETY: NativeActivation::invoke owns this frame for the full
            // generated call and rebinds the pointer before each resume.
            let frame = unsafe { &mut *runtime_context.frame };
            frame.awaited_task = task_value;
            frame.resume_state = resume_state;
            runtime_context.pending_result_type = Some(expected_result_type);
            runtime_context.status = VjStatus::PENDING.0;
            0
        }
        Ok(Err(error)) => {
            adapter.error = Some(error);
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
        Err(_) => {
            adapter.error = Some(native_abi_error("panic in native suspension adapter"));
            runtime_context.status = VjStatus::FAILED.0;
            1
        }
    }
}

unsafe extern "C" fn native_resume_value(
    context: *mut NativeRuntimeContext,
    expected_tag: u32,
) -> i64 {
    if context.is_null() {
        return 0;
    }
    // SAFETY: generated code passes the invocation-local runtime context.
    let runtime_context = unsafe { &mut *context };
    if runtime_context.user_data.is_null() || runtime_context.frame.is_null() {
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: the context points to the adapter paired with this invocation.
    let adapter = unsafe {
        &mut *runtime_context
            .user_data
            .cast::<NativeHostAdapter<'_, '_>>()
    };
    if let Some(error) = runtime_context.resume_error.take() {
        adapter.error = Some(error);
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    }
    // SAFETY: NativeActivation::invoke owns the frame through this call.
    let frame = unsafe { &mut *runtime_context.frame };
    let value = frame.resume_value;
    let valid = match expected_tag {
        VJ_VALUE_INT => value.as_integer().map(|_| value.payload as i64),
        VJ_VALUE_BOOL => value.as_boolean().map(i64::from),
        _ => None,
    };
    let Some(value_payload) = valid else {
        adapter.error = Some(native_abi_error(
            "native resumed with a malformed task result",
        ));
        runtime_context.status = VjStatus::FAILED.0;
        return 0;
    };
    frame.resume_value = VjValue::null();
    value_payload
}

const _: NativeSuspend = native_suspend;
const _: NativeResumeValue = native_resume_value;

impl NativeHostAdapter<'_, '_> {
    fn call(
        &mut self,
        module_index: u32,
        ordinal: u32,
        expected_tag: u32,
        expected_result_type_index: u32,
        arguments: &[VjValue],
    ) -> Result<VjValue, RuntimeError> {
        let ordinal = usize::try_from(ordinal)
            .map_err(|_| native_abi_error("native host function ordinal is invalid"))?;
        const PRELUDE_MODULE_INDEX: u32 = u32::MAX;
        let runtime_arguments = arguments
            .iter()
            .copied()
            .map(|value| decode_host_argument(value, self.state))
            .collect::<Result<Vec<_>, _>>()?;
        let result_type = self
            .program
            .types()
            .type_id_at_index(expected_result_type_index)
            .ok_or_else(|| native_abi_error("native host result type identity is invalid"))?;
        if native_value_tag(self.program, result_type) != Some(expected_tag) {
            return Err(native_abi_error(
                "native host result type does not match its ABI tag",
            ));
        }
        let function = if module_index == PRELUDE_MODULE_INDEX {
            ResolvedValue::Prelude(PreludeBindingId::from_index(ordinal))
        } else {
            let module = self
                .program
                .host_modules
                .get(module_index as usize)
                .filter(|module| module.id.index() == module_index as usize)
                .ok_or_else(|| native_abi_error("native host module identity is invalid"))?;
            if ordinal >= module.spec.functions.len() {
                return Err(native_abi_error(
                    "native host function ordinal is out of range",
                ));
            }
            ResolvedValue::Module(ModuleBinding::HostFunction(HostFunctionId::new(
                module.id, ordinal,
            )))
        };
        let value = self
            .state
            .call_host(
                self.host,
                self.program.types(),
                function,
                &runtime_arguments,
                Some(result_type),
            )
            .map_err(|message| RuntimeError {
                module: None,
                span: None,
                kind: RuntimeErrorKind::HostFailure(message),
            })?;
        let encoded = encode_host_result(value, self.state)?;
        if encoded.tag != expected_tag {
            return Err(RuntimeError {
                module: None,
                span: None,
                kind: RuntimeErrorKind::CallResultTypeMismatch,
            });
        }
        Ok(encoded)
    }
}

fn decode_native_value(value: VjValue) -> Result<RuntimeValue, RuntimeError> {
    match value.tag {
        VJ_VALUE_NULL if value == VjValue::null() => Ok(RuntimeValue::Null),
        VJ_VALUE_BOOL => value
            .as_boolean()
            .map(RuntimeValue::Boolean)
            .ok_or_else(|| native_abi_error("native Bool argument is malformed")),
        VJ_VALUE_INT => value
            .as_integer()
            .map(RuntimeValue::Integer)
            .ok_or_else(|| native_abi_error("native Int argument is malformed")),
        VJ_VALUE_FLOAT64 => value
            .as_float64()
            .map(RuntimeValue::Float)
            .ok_or_else(|| native_abi_error("native Float64 argument is malformed")),
        _ => Err(native_abi_error(
            "native host argument uses an unsupported value tag",
        )),
    }
}

fn decode_host_argument(
    value: VjValue,
    state: &ExecutionState<'_>,
) -> Result<RuntimeValue, RuntimeError> {
    if value.tag == VJ_VALUE_TASK_HANDLE {
        return state.decode_native_task(value).map(RuntimeValue::Task);
    }
    #[cfg(feature = "solution-native-baseline")]
    if value.tag == VJ_VALUE_HEAP_HANDLE {
        return state.decode_native_heap_value(value);
    }
    decode_native_value(value)
}

fn encode_host_result(
    value: RuntimeValue,
    state: &ExecutionState<'_>,
) -> Result<VjValue, RuntimeError> {
    match value {
        RuntimeValue::Task(task) => state.encode_native_task(task),
        value => encode_native_value(value),
    }
}

fn encode_native_value(value: RuntimeValue) -> Result<VjValue, RuntimeError> {
    match value {
        RuntimeValue::Null => Ok(VjValue::null()),
        RuntimeValue::Boolean(value) => Ok(VjValue::boolean(value)),
        RuntimeValue::Integer(value) => Ok(VjValue::integer(value)),
        RuntimeValue::Float(value) => Ok(VjValue::float64(value)),
        _ => Err(native_abi_error(
            "native host result uses an unsupported value kind",
        )),
    }
}

fn native_abi_error(message: &str) -> RuntimeError {
    RuntimeError {
        module: None,
        span: None,
        kind: RuntimeErrorKind::NativeBackendCompile(message.to_owned()),
    }
}

unsafe extern "C" fn native_frame_enter(context: *mut NativeRuntimeContext) -> i32 {
    if context.is_null() {
        return 1;
    }
    // SAFETY: Generated code passes the live context supplied to NativeEntry.
    let context = unsafe { &mut *context };
    if context.status != 0 {
        return 1;
    }
    if context.depth >= MAX_NATIVE_ACTIVATION_DEPTH {
        context.status = 1;
        if !context.user_data.is_null() {
            // SAFETY: Baseline execution stores a live NativeHostAdapter here
            // for the complete generated call tree.
            let adapter = unsafe { &mut *context.user_data.cast::<NativeHostAdapter<'_, '_>>() };
            adapter.error = Some(RuntimeError {
                module: None,
                span: None,
                kind: RuntimeErrorKind::RecursionLimit,
            });
        }
        return 1;
    }
    context.depth += 1;
    0
}

unsafe extern "C" fn native_frame_leave(context: *mut NativeRuntimeContext) {
    if context.is_null() {
        return;
    }
    // SAFETY: Generated code passes the live context supplied to NativeEntry.
    let context = unsafe { &mut *context };
    context.depth = context.depth.saturating_sub(1);
}

const _: NativeFrameEnter = native_frame_enter;
const _: NativeFrameLeave = native_frame_leave;

#[allow(dead_code)]
pub(crate) struct NativeCompileError {
    module: ModuleId,
    span: Option<crate::syntax::Span>,
    message: String,
}

impl NativeCompileError {
    fn new(module: ModuleId, span: Option<crate::syntax::Span>, message: String) -> Self {
        Self {
            module,
            span,
            message,
        }
    }
}

fn lower_function(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    output: &mut Function,
    builder_context: &mut FunctionBuilderContext,
    frontend_config: cranelift_codegen::isa::TargetFrontendConfig,
    pointer_type: types::Type,
    module: &mut JITModule,
    function_ids: &HashMap<DeclarationId, FuncId>,
    host_call_id: FuncId,
    string_literal_id: FuncId,
    frame_enter_id: FuncId,
    frame_leave_id: FuncId,
    suspend_id: FuncId,
    resume_value_id: FuncId,
    create_task_id: FuncId,
    suspensions: &[CfgSuspensionLiveness],
    safepoints: &[CfgSafepointLiveness],
    continuation_layout: &NativeContinuationLayout,
    function_target_values: &HashMap<CfgValueId, Vec<DeclarationId>>,
) -> Result<(), NativeCompileError> {
    #[cfg(not(feature = "solution-native-baseline"))]
    let _ = string_literal_id;
    let fail =
        |span, message: &str| NativeCompileError::new(function.module, span, message.to_owned());
    if function.blocks.is_empty() {
        return Err(fail(None, "cannot lower a function with no CFG blocks"));
    }
    let mut builder = FunctionBuilder::new(output, builder_context);
    if !function
        .blocks
        .iter()
        .any(|block| block.id == function.entry)
    {
        return Err(fail(None, "CFG entry block does not exist"));
    }
    let prologue = builder.create_block();
    let mut blocks = HashMap::with_capacity(function.blocks.len());
    for cfg_block in &function.blocks {
        blocks.insert(cfg_block.id, builder.create_block());
    }

    let mut value_variables = Vec::with_capacity(function.value_count);
    for index in 0..function.value_count {
        u32::try_from(index)
            .map_err(|_| fail(None, "CFG value count exceeds Cranelift variable range"))?;
        value_variables.push(builder.declare_var(types::I64));
    }
    let mut local_variables = Vec::with_capacity(function.local_count);
    for index in 0..function.local_count {
        function
            .value_count
            .checked_add(index)
            .and_then(|index| u32::try_from(index).ok())
            .ok_or_else(|| fail(None, "CFG local count exceeds Cranelift variable range"))?;
        local_variables.push(builder.declare_var(types::I64));
    }

    let direct_function_values = function_target_values
        .iter()
        .filter_map(|(value, targets)| (targets.len() == 1).then_some((*value, targets[0])))
        .collect::<HashMap<_, _>>();
    let mut host_function_values = HashMap::new();
    for cfg_block in &function.blocks {
        for instruction in &cfg_block.instructions {
            if let (Some(result), CfgInstructionKind::LoadResolved(resolved)) =
                (instruction.result, &instruction.kind)
                && matches!(
                    resolved,
                    ResolvedValue::Module(ModuleBinding::HostFunction(_))
                        | ResolvedValue::Prelude(_)
                )
            {
                host_function_values.insert(result.id, *resolved);
            }
        }
    }
    let error_block = builder.create_block();
    builder.append_block_params_for_function_params(prologue);
    let entry_parameters = builder.block_params(prologue).to_vec();
    if entry_parameters.len() != function.parameters.len() + 1 {
        return Err(fail(
            None,
            "native function hidden context layout is inconsistent",
        ));
    }
    let native_context = entry_parameters[0];
    builder.switch_to_block(prologue);
    for (parameter, value) in function
        .parameters
        .iter()
        .zip(entry_parameters.iter().copied().skip(1))
    {
        let slot = function
            .slot_for_binding(parameter.binding)
            .ok_or_else(|| fail(None, "function parameter has no local slot"))?;
        let variable = local_variables
            .get(slot.0)
            .copied()
            .ok_or_else(|| fail(None, "function parameter local slot is invalid"))?;
        builder.def_var(variable, value);
    }
    let root_capacity = safepoints
        .iter()
        .map(|point| {
            point
                .live_slots
                .len()
                .saturating_add(point.live_values.len())
        })
        .max()
        .unwrap_or(0);
    let native_roots = if root_capacity == 0 {
        None
    } else {
        let byte_size = root_capacity
            .checked_mul(std::mem::size_of::<VjValue>())
            .and_then(|size| u32::try_from(size).ok())
            .ok_or_else(|| fail(None, "native safepoint root buffer exceeds ABI range"))?;
        let values_slot = builder.create_sized_stack_slot(StackSlotData::new(
            StackSlotKind::ExplicitSlot,
            byte_size,
            3,
        ));
        let node_slot = builder.create_sized_stack_slot(StackSlotData::new(
            StackSlotKind::ExplicitSlot,
            u32::try_from(std::mem::size_of::<NativeSafepointRoots>())
                .map_err(|_| fail(None, "native safepoint root node exceeds ABI range"))?,
            3,
        ));
        let values_pointer = builder.ins().stack_addr(pointer_type, values_slot, 0);
        let node_pointer = builder.ins().stack_addr(pointer_type, node_slot, 0);
        let context_roots_offset =
            i32::try_from(std::mem::offset_of!(NativeRuntimeContext, safepoint_roots))
                .map_err(|_| fail(None, "native context root pointer offset exceeds ABI range"))?;
        let previous = builder.ins().load(
            pointer_type,
            MemFlagsData::trusted(),
            native_context,
            context_roots_offset,
        );
        let previous_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, previous))
            .map_err(|_| {
            fail(
                None,
                "native root previous-pointer offset exceeds ABI range",
            )
        })?;
        builder.ins().store(
            MemFlagsData::trusted(),
            previous,
            node_pointer,
            previous_offset,
        );
        let count_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, value_count))
            .map_err(|_| fail(None, "native root count offset exceeds ABI range"))?;
        let zero_count = builder.ins().iconst(types::I32, 0);
        builder.ins().store(
            MemFlagsData::trusted(),
            zero_count,
            node_pointer,
            count_offset,
        );
        let reserved_offset =
            i32::try_from(std::mem::offset_of!(NativeSafepointRoots, reserved))
                .map_err(|_| fail(None, "native root reserved-field offset exceeds ABI range"))?;
        let zero_reserved = builder.ins().iconst(types::I32, 0);
        builder.ins().store(
            MemFlagsData::trusted(),
            zero_reserved,
            node_pointer,
            reserved_offset,
        );
        let values_pointer_offset =
            i32::try_from(std::mem::offset_of!(NativeSafepointRoots, values))
                .map_err(|_| fail(None, "native root values-pointer offset exceeds ABI range"))?;
        builder.ins().store(
            MemFlagsData::trusted(),
            values_pointer,
            node_pointer,
            values_pointer_offset,
        );
        builder.ins().store(
            MemFlagsData::trusted(),
            node_pointer,
            native_context,
            context_roots_offset,
        );
        Some(NativeRootLayout {
            node_pointer,
            previous,
            values_pointer,
            capacity: root_capacity,
        })
    };
    if suspensions.is_empty() {
        builder.ins().jump(blocks[&function.entry], &[]);
    } else {
        let frame_offset = i32::try_from(std::mem::offset_of!(NativeRuntimeContext, frame))
            .map_err(|_| fail(None, "native context frame offset exceeds Cranelift range"))?;
        let frame_pointer = builder.ins().load(
            pointer_type,
            MemFlagsData::trusted(),
            native_context,
            frame_offset,
        );
        let frame_pointer_valid = builder.ins().icmp_imm_s(IntCC::NotEqual, frame_pointer, 0);
        let frame_valid_block = builder.create_block();
        builder.ins().brif(
            frame_pointer_valid,
            frame_valid_block,
            &[],
            error_block,
            &[],
        );
        builder.switch_to_block(frame_valid_block);
        let state_offset = i32::try_from(std::mem::offset_of!(VjNativeFrame, resume_state))
            .map_err(|_| fail(None, "native frame state offset exceeds Cranelift range"))?;
        let resume_state = builder.ins().load(
            types::I32,
            MemFlagsData::trusted(),
            frame_pointer,
            state_offset,
        );
        let initial_state = builder.ins().icmp_imm_s(IntCC::Equal, resume_state, 0);
        let mut dispatch_block = builder.create_block();
        builder.ins().brif(
            initial_state,
            blocks[&function.entry],
            &[],
            dispatch_block,
            &[],
        );
        for suspension in suspensions {
            builder.switch_to_block(dispatch_block);
            let state = u32::try_from(suspension.block.0)
                .ok()
                .and_then(|block| block.checked_add(1))
                .ok_or_else(|| fail(None, "native resume-state identity overflow"))?;
            let matches_state =
                builder
                    .ins()
                    .icmp_imm_s(IntCC::Equal, resume_state, i64::from(state));
            let next_dispatch = builder.create_block();
            let resume_block = blocks
                .get(&suspension.resume)
                .copied()
                .ok_or_else(|| fail(None, "native resume target does not exist"))?;
            let restore_block = builder.create_block();
            builder
                .ins()
                .brif(matches_state, restore_block, &[], next_dispatch, &[]);
            builder.switch_to_block(restore_block);
            for slot in &suspension.live_slots {
                let spill = continuation_layout
                    .locals
                    .get(slot)
                    .ok_or_else(|| fail(None, "live local has no native continuation slot"))?;
                let variable = local_variables
                    .get(slot.0)
                    .copied()
                    .ok_or_else(|| fail(None, "live local slot is outside the function"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
            }
            for value in &suspension.live_values {
                let spill = continuation_layout
                    .values
                    .get(&value.id)
                    .ok_or_else(|| fail(None, "live CFG value has no native continuation slot"))?;
                let variable = value_variables
                    .get(value.id.0)
                    .copied()
                    .ok_or_else(|| fail(None, "live CFG value identity is outside the function"))?;
                let payload = native_frame_spill_load(
                    native_context,
                    pointer_type,
                    spill.index,
                    function,
                    &mut builder,
                )?;
                builder.def_var(variable, payload);
            }
            builder.ins().jump(resume_block, &[]);
            dispatch_block = next_dispatch;
        }
        builder.switch_to_block(dispatch_block);
        builder.ins().jump(error_block, &[]);
    }

    for cfg_block in &function.blocks {
        let Some(block) = blocks.get(&cfg_block.id).copied() else {
            return Err(fail(None, "CFG block identity is not dense and valid"));
        };
        builder.switch_to_block(block);
        for (instruction_index, instruction) in cfg_block.instructions.iter().enumerate() {
            if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind {
                if instruction.result.is_some() {
                    return Err(fail(
                        Some(instruction.source),
                        "local stores must not produce a CFG value",
                    ));
                }
                if !is_builtin(program, Some(value.ty), BuiltinType::Int)
                    && !is_builtin(program, Some(value.ty), BuiltinType::Bool)
                    && !is_builtin(program, Some(value.ty), BuiltinType::String)
                    && !function_target_values.contains_key(&value.id)
                {
                    return Err(fail(
                        Some(instruction.source),
                        "native baseline local stores currently require Int, Bool, String, or statically resolved function values",
                    ));
                }
                let Some(variable) = local_variables.get(slot.0).copied() else {
                    return Err(fail(Some(instruction.source), "invalid local slot"));
                };
                let value = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(Some(instruction.source), &message))?;
                builder.def_var(variable, value);
                continue;
            }
            let Some(result) = instruction.result else {
                return Err(fail(
                    Some(instruction.source),
                    "native baseline prototype only accepts value-producing instructions",
                ));
            };
            let mut roots_published = false;
            if matches!(
                &instruction.kind,
                CfgInstructionKind::Call { .. }
                    | CfgInstructionKind::Literal(CfgLiteral::String(_))
            ) && let Some(root_layout) = &native_roots
            {
                let point = safepoints
                    .iter()
                    .find(|point| {
                        point.block == cfg_block.id && point.instruction_index == instruction_index
                    })
                    .ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native runtime helper is missing safepoint liveness facts",
                        )
                    })?;
                roots_published = store_native_safepoint_roots(
                    program,
                    function,
                    instruction.source,
                    point,
                    &value_variables,
                    &local_variables,
                    root_layout,
                    &mut builder,
                )? > 0;
            }
            let result_is_int = is_builtin(program, Some(result.ty), BuiltinType::Int);
            let result_is_bool = is_builtin(program, Some(result.ty), BuiltinType::Bool);
            let result_is_string = is_builtin(program, Some(result.ty), BuiltinType::String);
            let result_is_task = is_task_type(program, result.ty);
            let is_direct_function = function_target_values.contains_key(&result.id);
            let is_host_function = matches!(
                &instruction.kind,
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::HostFunction(_),
                ))
            );
            let is_prelude_function = matches!(
                &instruction.kind,
                CfgInstructionKind::LoadResolved(ResolvedValue::Prelude(_))
            );
            if !result_is_int
                && !result_is_bool
                && !result_is_string
                && !result_is_task
                && !is_direct_function
                && !is_host_function
                && !is_prelude_function
            {
                return Err(fail(
                    Some(instruction.source),
                    "native baseline prototype currently lowers only Int, Bool, String, and Task results",
                ));
            }
            let value = match &instruction.kind {
                CfgInstructionKind::Literal(CfgLiteral::String(_text)) => {
                    #[cfg(not(feature = "solution-native-baseline"))]
                    return Err(fail(
                        Some(instruction.source),
                        "this native backend does not support String literals",
                    ));
                    #[cfg(feature = "solution-native-baseline")]
                    {
                        let text = _text;
                        if !result_is_string {
                            return Err(fail(
                                Some(instruction.source),
                                "string literal has a non-String checked type",
                            ));
                        }
                        let byte_size = u32::try_from(text.len().max(1)).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native string literal is too large",
                            )
                        })?;
                        let literal_slot = builder.create_sized_stack_slot(StackSlotData::new(
                            StackSlotKind::ExplicitSlot,
                            byte_size,
                            0,
                        ));
                        for (index, byte) in text.bytes().enumerate() {
                            let offset = i32::try_from(index).map_err(|_| {
                                fail(
                                    Some(instruction.source),
                                    "native string literal offset exceeds Cranelift range",
                                )
                            })?;
                            let byte_pointer =
                                builder.ins().stack_addr(pointer_type, literal_slot, offset);
                            let byte_value = builder.ins().iconst(types::I8, i64::from(byte));
                            builder.ins().store(
                                MemFlagsData::trusted(),
                                byte_value,
                                byte_pointer,
                                0,
                            );
                        }
                        let literal_pointer =
                            builder.ins().stack_addr(pointer_type, literal_slot, 0);
                        let byte_count = i64::try_from(text.len()).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native string literal length exceeds ABI range",
                            )
                        })?;
                        let byte_count = builder.ins().iconst(types::I64, byte_count);
                        let literal_ref =
                            module.declare_func_in_func(string_literal_id, builder.func);
                        let call = builder
                            .ins()
                            .call(literal_ref, &[native_context, literal_pointer, byte_count]);
                        guard_native_status(&mut builder, native_context, error_block);
                        *builder.inst_results(call).first().ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "string literal helper returned no handle",
                            )
                        })?
                    }
                }
                CfgInstructionKind::Literal(CfgLiteral::Integer(text)) => {
                    if !result_is_int {
                        return Err(fail(
                            Some(instruction.source),
                            "integer literal has a non-Int checked type",
                        ));
                    }
                    let integer = crate::execution::parse_integer(text).ok_or_else(|| {
                        fail(Some(instruction.source), "invalid checked integer literal")
                    })?;
                    builder.ins().iconst(types::I64, integer)
                }
                CfgInstructionKind::Literal(CfgLiteral::Boolean(value)) => {
                    if !result_is_bool {
                        return Err(fail(
                            Some(instruction.source),
                            "boolean literal has a non-Bool checked type",
                        ));
                    }
                    builder.ins().iconst(types::I64, i64::from(*value))
                }
                CfgInstructionKind::Unary { operator, operand } => {
                    let operand_is_int = is_builtin(program, Some(operand.ty), BuiltinType::Int);
                    let operand_is_bool = is_builtin(program, Some(operand.ty), BuiltinType::Bool);
                    let operand = use_value(&mut builder, &value_variables, operand.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    match operator.as_str() {
                        "+" if result_is_int && operand_is_int => operand,
                        "-" if result_is_int && operand_is_int => builder.ins().ineg(operand),
                        "!" if result_is_bool && operand_is_bool => {
                            let value = builder.ins().icmp_imm_s(IntCC::Equal, operand, 0);
                            builder.ins().uextend(types::I64, value)
                        }
                        _ => {
                            return Err(fail(
                                Some(instruction.source),
                                "unsupported unary operator in native baseline prototype",
                            ));
                        }
                    }
                }
                CfgInstructionKind::Binary {
                    operator,
                    left,
                    right,
                } => {
                    let int_operands = is_builtin(program, Some(left.ty), BuiltinType::Int)
                        && is_builtin(program, Some(right.ty), BuiltinType::Int);
                    if !int_operands {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline arithmetic currently requires Int operands",
                        ));
                    }
                    let left = use_value(&mut builder, &value_variables, left.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    let right = use_value(&mut builder, &value_variables, right.id, function)
                        .map_err(|message| fail(Some(instruction.source), &message))?;
                    match operator.as_str() {
                        "+" if result_is_int => builder.ins().iadd(left, right),
                        "-" if result_is_int => builder.ins().isub(left, right),
                        "*" if result_is_int => builder.ins().imul(left, right),
                        "==" if result_is_bool => {
                            let comparison = builder.ins().icmp(IntCC::Equal, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        "!=" if result_is_bool => {
                            let comparison = builder.ins().icmp(IntCC::NotEqual, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        "<" if result_is_bool => {
                            let comparison = builder.ins().icmp(IntCC::SignedLessThan, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        ">" if result_is_bool => {
                            let comparison =
                                builder.ins().icmp(IntCC::SignedGreaterThan, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        "<=" if result_is_bool => {
                            let comparison =
                                builder
                                    .ins()
                                    .icmp(IntCC::SignedLessThanOrEqual, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        ">=" if result_is_bool => {
                            let comparison =
                                builder
                                    .ins()
                                    .icmp(IntCC::SignedGreaterThanOrEqual, left, right);
                            builder.ins().uextend(types::I64, comparison)
                        }
                        _ => {
                            return Err(fail(
                                Some(instruction.source),
                                "unsupported binary operator in native baseline prototype",
                            ));
                        }
                    }
                }
                CfgInstructionKind::ResumeValue => {
                    let expected_tag = native_value_tag(program, result.ty).ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native resumed task result must be Int or Bool",
                        )
                    })?;
                    if expected_tag != VJ_VALUE_INT && expected_tag != VJ_VALUE_BOOL {
                        return Err(fail(
                            Some(instruction.source),
                            "native resumed task result must be Int or Bool",
                        ));
                    }
                    let helper = module.declare_func_in_func(resume_value_id, builder.func);
                    let expected_tag = builder.ins().iconst(types::I32, i64::from(expected_tag));
                    let call = builder.ins().call(helper, &[native_context, expected_tag]);
                    guard_native_status(&mut builder, native_context, error_block);
                    *builder.inst_results(call).first().ok_or_else(|| {
                        fail(
                            Some(instruction.source),
                            "native resume helper returned no value",
                        )
                    })?
                }
                CfgInstructionKind::LoadLocal(slot) => {
                    let Some(variable) = local_variables.get(slot.0).copied() else {
                        return Err(fail(Some(instruction.source), "invalid local slot"));
                    };
                    builder.use_var(variable)
                }
                CfgInstructionKind::Phi(_) => {
                    let declaration = direct_function_values
                        .get(&result.id)
                        .ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native baseline only lowers a phi when every input is the same checked function",
                            )
                        })?;
                    let module_index = u32::try_from(declaration.module.index()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native function module index exceeds ABI range",
                        )
                    })?;
                    let declaration_index =
                        u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native function declaration index exceeds ABI range",
                            )
                        })?;
                    let packed = VjValue::function_id(module_index, declaration_index);
                    builder.ins().iconst(types::I64, packed.payload as i64)
                }
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::Declaration(declaration),
                )) => {
                    if find_declaration(program, *declaration).is_none() {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline does not lower module globals as function IDs",
                        ));
                    }
                    let module_index = u32::try_from(declaration.module.index()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native function module index exceeds ABI range",
                        )
                    })?;
                    let declaration_index =
                        u32::try_from(declaration.item_index).map_err(|_| {
                            fail(
                                Some(instruction.source),
                                "native function declaration index exceeds ABI range",
                            )
                        })?;
                    let packed =
                        crate::native_abi::VjValue::function_id(module_index, declaration_index);
                    builder.ins().iconst(types::I64, packed.payload as i64)
                }
                CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                    ModuleBinding::HostFunction(function),
                )) => {
                    let module_index = u32::try_from(function.module().index()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native host module index exceeds ABI range",
                        )
                    })?;
                    let ordinal = u32::try_from(function.ordinal()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native host function ordinal exceeds ABI range",
                        )
                    })?;
                    let packed =
                        crate::native_abi::VjValue::host_function_id(module_index, ordinal);
                    builder.ins().iconst(types::I64, packed.payload as i64)
                }
                CfgInstructionKind::LoadResolved(ResolvedValue::Prelude(binding)) => {
                    let ordinal = u32::try_from(binding.index()).map_err(|_| {
                        fail(
                            Some(instruction.source),
                            "native prelude function ordinal exceeds ABI range",
                        )
                    })?;
                    let packed = crate::native_abi::VjValue::host_function_id(u32::MAX, ordinal);
                    builder.ins().iconst(types::I64, packed.payload as i64)
                }
                CfgInstructionKind::Call { callee, arguments } => {
                    if !result_is_int && !result_is_bool && !result_is_string && !result_is_task {
                        return Err(fail(
                            Some(instruction.source),
                            "native calls currently require Int, Bool, String, or Task results",
                        ));
                    }
                    if let Some(declaration) = direct_function_values.get(&callee.id).copied() {
                        let target = find_declaration(program, declaration).ok_or_else(|| {
                            fail(
                                Some(instruction.source),
                                "native direct-call target is not a function",
                            )
                        })?;
                        if target.parameters.len() != arguments.len() {
                            return Err(fail(
                                Some(instruction.source),
                                "native direct-call argument count does not match its target",
                            ));
                        }
                        if target.asynchronous {
                            if !result_is_task {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native async calls must produce a Task handle",
                                ));
                            }
                            let mut native_arguments = Vec::with_capacity(arguments.len());
                            for (argument, parameter) in arguments.iter().zip(&target.parameters) {
                                let compatible_ints =
                                    is_builtin(program, Some(argument.value.ty), BuiltinType::Int)
                                        && is_builtin(
                                            program,
                                            Some(parameter.ty),
                                            BuiltinType::Int,
                                        );
                                let compatible_bools =
                                    is_builtin(program, Some(argument.value.ty), BuiltinType::Bool)
                                        && is_builtin(
                                            program,
                                            Some(parameter.ty),
                                            BuiltinType::Bool,
                                        );
                                if !compatible_ints && !compatible_bools {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native async calls currently accept only Int and Bool arguments",
                                    ));
                                }
                                native_arguments.push(
                                    use_value(
                                        &mut builder,
                                        &value_variables,
                                        argument.value.id,
                                        function,
                                    )
                                    .map_err(|message| fail(Some(instruction.source), &message))?,
                                );
                            }
                            lower_native_task_call(
                                program,
                                function,
                                instruction.source,
                                declaration,
                                &arguments
                                    .iter()
                                    .map(|argument| argument.value.ty)
                                    .collect::<Vec<_>>(),
                                &native_arguments,
                                pointer_type,
                                module,
                                create_task_id,
                                native_context,
                                error_block,
                                &mut builder,
                            )?
                        } else {
                            let Some(target_id) = function_ids.get(&declaration).copied() else {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native direct-call target is outside the compiled function set",
                                ));
                            };
                            let mut native_arguments = vec![native_context];
                            for (argument, parameter) in arguments.iter().zip(&target.parameters) {
                                let compatible = argument.value.ty == parameter.ty
                                    && native_value_tag(program, parameter.ty).is_some();
                                if !compatible {
                                    return Err(fail(
                                        Some(instruction.source),
                                        "native direct calls require matching supported parameter types",
                                    ));
                                }
                                native_arguments.push(
                                    use_value(
                                        &mut builder,
                                        &value_variables,
                                        argument.value.id,
                                        function,
                                    )
                                    .map_err(|message| fail(Some(instruction.source), &message))?,
                                );
                            }
                            let frame_enter_ref =
                                module.declare_func_in_func(frame_enter_id, builder.func);
                            let enter_call = builder.ins().call(frame_enter_ref, &[native_context]);
                            guard_native_status(&mut builder, native_context, error_block);
                            if builder.inst_results(enter_call).is_empty() {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native frame entry did not return a status",
                                ));
                            }
                            let function_ref = module.declare_func_in_func(target_id, builder.func);
                            let call = builder.ins().call(function_ref, &native_arguments);
                            let frame_leave_ref =
                                module.declare_func_in_func(frame_leave_id, builder.func);
                            builder.ins().call(frame_leave_ref, &[native_context]);
                            guard_native_status(&mut builder, native_context, error_block);
                            let Some(value) = builder.inst_results(call).first().copied() else {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native direct call did not produce a result",
                                ));
                            };
                            value
                        }
                    } else if let Some(targets) = function_target_values.get(&callee.id) {
                        if targets.len() < 2 {
                            return Err(fail(
                                Some(instruction.source),
                                "native callable target analysis produced an empty target set",
                            ));
                        }
                        lower_native_dynamic_function_call(
                            program,
                            function,
                            instruction.source,
                            callee,
                            targets,
                            arguments,
                            result,
                            &value_variables,
                            &function_ids,
                            pointer_type,
                            module,
                            native_context,
                            frame_enter_id,
                            frame_leave_id,
                            error_block,
                            &mut builder,
                        )?
                    } else if let Some(host_function) =
                        host_function_values.get(&callee.id).copied()
                    {
                        let (host_module_index, host_function_ordinal) = match host_function {
                            ResolvedValue::Module(ModuleBinding::HostFunction(function)) => (
                                u32::try_from(function.module().index()).map_err(|_| {
                                    fail(
                                        Some(instruction.source),
                                        "host module index exceeds native ABI range",
                                    )
                                })?,
                                function.ordinal(),
                            ),
                            ResolvedValue::Prelude(binding) => (u32::MAX, binding.index()),
                            _ => {
                                return Err(fail(
                                    Some(instruction.source),
                                    "native host call target has an invalid resolved identity",
                                ));
                            }
                        };
                        lower_host_call(
                            program,
                            function,
                            instruction.source,
                            result,
                            host_module_index,
                            host_function_ordinal,
                            arguments,
                            &value_variables,
                            native_context,
                            pointer_type,
                            module,
                            host_call_id,
                            error_block,
                            &mut builder,
                        )?
                    } else {
                        return Err(fail(
                            Some(instruction.source),
                            "native baseline currently requires a statically resolved direct or host call",
                        ));
                    }
                }
                CfgInstructionKind::LoadResolved(_) => {
                    return Err(fail(
                        Some(instruction.source),
                        "native baseline does not lower a function value outside direct calls",
                    ));
                }
                _ => {
                    return Err(fail(
                        Some(instruction.source),
                        "CFG instruction is not yet lowered by the native baseline prototype",
                    ));
                }
            };
            let Some(variable) = value_variables.get(result.id.0).copied() else {
                return Err(fail(Some(instruction.source), "invalid CFG value identity"));
            };
            builder.def_var(variable, value);
            if roots_published {
                clear_native_safepoint_roots(
                    function,
                    native_roots.as_ref().unwrap(),
                    &mut builder,
                )?;
            }
        }

        match &cfg_block.terminator {
            CfgTerminator::Jump(target) => {
                let target = blocks
                    .get(target)
                    .copied()
                    .ok_or_else(|| fail(None, "jump target does not exist"))?;
                builder.ins().jump(target, &[]);
            }
            CfgTerminator::Branch {
                condition,
                if_true,
                if_false,
            } => {
                if !is_builtin(program, Some(condition.ty), BuiltinType::Bool) {
                    return Err(fail(None, "native branch condition must have Bool type"));
                }
                let condition = use_value(&mut builder, &value_variables, condition.id, function)
                    .map_err(|message| fail(None, &message))?;
                let condition = builder.ins().icmp_imm_s(IntCC::NotEqual, condition, 0);
                let if_true = blocks
                    .get(if_true)
                    .copied()
                    .ok_or_else(|| fail(None, "true branch target does not exist"))?;
                let if_false = blocks
                    .get(if_false)
                    .copied()
                    .ok_or_else(|| fail(None, "false branch target does not exist"))?;
                builder.ins().brif(condition, if_true, &[], if_false, &[]);
            }
            CfgTerminator::Suspend {
                task, result_type, ..
            } => {
                if !function.asynchronous {
                    return Err(fail(None, "only async native functions may suspend"));
                }
                let state = u32::try_from(cfg_block.id.0)
                    .ok()
                    .and_then(|block| block.checked_add(1))
                    .ok_or_else(|| fail(None, "native resume-state identity overflow"))?;
                let task = use_value(&mut builder, &value_variables, task.id, function)
                    .map_err(|message| fail(None, &message))?;
                let suspension = suspensions
                    .iter()
                    .find(|suspension| suspension.block == cfg_block.id)
                    .ok_or_else(|| fail(None, "native suspension is missing liveness facts"))?;
                for slot in &suspension.live_slots {
                    let spill = continuation_layout
                        .locals
                        .get(slot)
                        .ok_or_else(|| fail(None, "live local has no native continuation slot"))?;
                    let variable = local_variables
                        .get(slot.0)
                        .copied()
                        .ok_or_else(|| fail(None, "live local slot is outside the function"))?;
                    let payload = builder.use_var(variable);
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        spill.tag,
                        payload,
                        function,
                        &mut builder,
                    )?;
                }
                for value in &suspension.live_values {
                    let spill = continuation_layout.values.get(&value.id).ok_or_else(|| {
                        fail(None, "live CFG value has no native continuation slot")
                    })?;
                    let payload = use_value(&mut builder, &value_variables, value.id, function)
                        .map_err(|message| fail(None, &message))?;
                    native_frame_spill_store(
                        native_context,
                        pointer_type,
                        spill.index,
                        spill.tag,
                        payload,
                        function,
                        &mut builder,
                    )?;
                }
                let helper = module.declare_func_in_func(suspend_id, builder.func);
                let result_type_index = builder
                    .ins()
                    .iconst(types::I32, i64::from(result_type.index()));
                let resume_state = builder.ins().iconst(types::I32, i64::from(state));
                let call = builder.ins().call(
                    helper,
                    &[native_context, task, result_type_index, resume_state],
                );
                let helper_status = *builder
                    .inst_results(call)
                    .first()
                    .ok_or_else(|| fail(None, "native suspension helper returned no status"))?;
                let accepted = builder.ins().icmp_imm_s(IntCC::Equal, helper_status, 0);
                let pending_block = builder.create_block();
                builder
                    .ins()
                    .brif(accepted, pending_block, &[], error_block, &[]);
                builder.switch_to_block(pending_block);
                if let Some(root_layout) = &native_roots {
                    unlink_native_safepoint_roots(
                        function,
                        native_context,
                        root_layout,
                        &mut builder,
                    )?;
                }
                let zero = builder.ins().iconst(types::I64, 0);
                builder.ins().return_(&[zero]);
            }
            CfgTerminator::Return(Some(value)) => {
                if !is_builtin(program, Some(value.ty), BuiltinType::Int)
                    && !is_builtin(program, Some(value.ty), BuiltinType::Bool)
                    && !is_builtin(program, Some(value.ty), BuiltinType::String)
                    && !is_task_type(program, value.ty)
                {
                    return Err(fail(
                        None,
                        "native baseline returns currently require Int, Bool, String, or a task handle",
                    ));
                }
                let value = use_value(&mut builder, &value_variables, value.id, function)
                    .map_err(|message| fail(None, &message))?;
                if let Some(root_layout) = &native_roots {
                    unlink_native_safepoint_roots(
                        function,
                        native_context,
                        root_layout,
                        &mut builder,
                    )?;
                }
                builder.ins().return_(&[value]);
            }
            CfgTerminator::Return(None)
                if function.result.is_none()
                    || is_builtin(program, function.result, BuiltinType::Void) =>
            {
                if let Some(root_layout) = &native_roots {
                    unlink_native_safepoint_roots(
                        function,
                        native_context,
                        root_layout,
                        &mut builder,
                    )?;
                }
                let zero = builder.ins().iconst(types::I64, 0);
                builder.ins().return_(&[zero]);
            }
            _ => {
                return Err(fail(
                    None,
                    "CFG terminator is not yet lowered by the native baseline prototype",
                ));
            }
        }
    }

    builder.switch_to_block(error_block);
    if let Some(root_layout) = &native_roots {
        unlink_native_safepoint_roots(function, native_context, root_layout, &mut builder)?;
    }
    let zero = builder.ins().iconst(types::I64, 0);
    builder.ins().return_(&[zero]);

    builder.seal_all_blocks();
    builder.finalize(frontend_config);
    Ok(())
}

fn store_native_safepoint_roots(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    source: crate::syntax::Span,
    point: &CfgSafepointLiveness,
    value_variables: &[Variable],
    local_variables: &[Variable],
    root_layout: &NativeRootLayout,
    builder: &mut FunctionBuilder<'_>,
) -> Result<usize, NativeCompileError> {
    let fail =
        |message: &str| NativeCompileError::new(function.module, Some(source), message.into());
    let mut roots = Vec::with_capacity(point.live_slots.len() + point.live_values.len());
    for local in &point.live_slots {
        let tag = native_value_tag(program, local.ty)
            .ok_or_else(|| fail("live local at native safepoint has no supported ABI value tag"))?;
        let variable = local_variables
            .get(local.slot.0)
            .copied()
            .ok_or_else(|| fail("live local slot is outside the native function"))?;
        roots.push((tag, builder.use_var(variable)));
    }
    for value in &point.live_values {
        let tag = native_value_tag(program, value.ty).ok_or_else(|| {
            fail("live SSA value at native safepoint has no supported ABI value tag")
        })?;
        let payload = use_value(builder, value_variables, value.id, function)
            .map_err(|message| fail(&message))?;
        roots.push((tag, payload));
    }
    if roots.len() > root_layout.capacity {
        return Err(fail(
            "native safepoint root set exceeds its stack-map capacity",
        ));
    }
    let count_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, value_count))
        .map_err(|_| fail("native root count offset exceeds ABI range"))?;
    for (index, (tag, payload)) in roots.iter().copied().enumerate() {
        let base = index
            .checked_mul(std::mem::size_of::<VjValue>())
            .and_then(|offset| i32::try_from(offset).ok())
            .ok_or_else(|| fail("native root value offset exceeds Cranelift range"))?;
        let record = builder
            .ins()
            .iadd_imm_s(root_layout.values_pointer, i64::from(base));
        let tag_value = builder.ins().iconst(types::I32, i64::from(tag));
        let zero = builder.ins().iconst(types::I32, 0);
        builder
            .ins()
            .store(MemFlagsData::trusted(), tag_value, record, 0);
        builder
            .ins()
            .store(MemFlagsData::trusted(), zero, record, 4);
        builder
            .ins()
            .store(MemFlagsData::trusted(), payload, record, 8);
    }
    let count = i32::try_from(roots.len())
        .map_err(|_| fail("native root value count exceeds ABI range"))?;
    let count_value = builder.ins().iconst(types::I32, i64::from(count));
    builder.ins().store(
        MemFlagsData::trusted(),
        count_value,
        root_layout.node_pointer,
        count_offset,
    );
    Ok(roots.len())
}

fn clear_native_safepoint_roots(
    function: &TypedCfgFunction,
    root_layout: &NativeRootLayout,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let count_offset = i32::try_from(std::mem::offset_of!(NativeSafepointRoots, value_count))
        .map_err(|_| {
            NativeCompileError::new(
                function.module,
                None,
                "native root count offset exceeds ABI range".to_owned(),
            )
        })?;
    let zero = builder.ins().iconst(types::I32, 0);
    builder.ins().store(
        MemFlagsData::trusted(),
        zero,
        root_layout.node_pointer,
        count_offset,
    );
    Ok(())
}

fn unlink_native_safepoint_roots(
    function: &TypedCfgFunction,
    native_context: cranelift_codegen::ir::Value,
    root_layout: &NativeRootLayout,
    builder: &mut FunctionBuilder<'_>,
) -> Result<(), NativeCompileError> {
    let context_roots_offset =
        i32::try_from(std::mem::offset_of!(NativeRuntimeContext, safepoint_roots)).map_err(
            |_| {
                NativeCompileError::new(
                    function.module,
                    None,
                    "native context root pointer offset exceeds ABI range".to_owned(),
                )
            },
        )?;
    builder.ins().store(
        MemFlagsData::trusted(),
        root_layout.previous,
        native_context,
        context_roots_offset,
    );
    Ok(())
}

fn use_value(
    builder: &mut FunctionBuilder<'_>,
    variables: &[Variable],
    id: crate::cfg_ir::CfgValueId,
    function: &TypedCfgFunction,
) -> Result<cranelift_codegen::ir::Value, String> {
    let variable = variables
        .get(id.0)
        .copied()
        .ok_or_else(|| "invalid CFG value identity".to_owned())?;
    if id.0 >= function.value_count {
        return Err("CFG value identity exceeds function value range".to_owned());
    }
    Ok(builder.use_var(variable))
}

fn is_builtin(
    program: &TypedCfgProgram<'_>,
    ty: Option<crate::types::TypeId>,
    expected: BuiltinType,
) -> bool {
    ty.and_then(|ty| program.types().get(ty).ok())
        .is_some_and(|kind| *kind == TypeKind::Builtin(expected))
}

fn native_value_tag(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> Option<u32> {
    if is_builtin(program, Some(ty), BuiltinType::Int) {
        Some(VJ_VALUE_INT)
    } else if is_builtin(program, Some(ty), BuiltinType::Bool) {
        Some(VJ_VALUE_BOOL)
    } else if is_builtin(program, Some(ty), BuiltinType::String) {
        #[cfg(feature = "solution-native-baseline")]
        {
            Some(VJ_VALUE_HEAP_HANDLE)
        }
        #[cfg(not(feature = "solution-native-baseline"))]
        {
            None
        }
    } else if is_task_type(program, ty) {
        Some(VJ_VALUE_TASK_HANDLE)
    } else if is_function_type(program, ty) {
        Some(VJ_VALUE_FUNCTION_ID)
    } else {
        None
    }
}

fn is_function_type(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(program.types().get(ty), Ok(TypeKind::Function { .. }))
}

fn is_task_type(program: &TypedCfgProgram<'_>, ty: crate::types::TypeId) -> bool {
    matches!(program.types().get(ty), Ok(TypeKind::Task(_)))
}

fn native_result_tag(
    program: &TypedCfgProgram<'_>,
    result: Option<crate::types::TypeId>,
) -> Option<u32> {
    result.map_or(Some(VJ_VALUE_NULL), |ty| {
        if is_builtin(program, Some(ty), BuiltinType::Void) {
            Some(VJ_VALUE_NULL)
        } else {
            native_value_tag(program, ty)
        }
    })
}

#[cfg(feature = "solution-native-baseline")]
fn decode_native_result(
    program: &TypedCfgProgram<'_>,
    state: &ExecutionState<'_>,
    value: VjValue,
    expected: crate::types::TypeId,
) -> Result<RuntimeValue, RuntimeError> {
    match program.types().get(expected) {
        Ok(TypeKind::Builtin(BuiltinType::Void))
            if value.tag == VJ_VALUE_NULL && value.auxiliary == 0 =>
        {
            Ok(RuntimeValue::Null)
        }
        Ok(TypeKind::Builtin(BuiltinType::Int)) => value
            .as_integer()
            .map(RuntimeValue::Integer)
            .ok_or_else(native_task_result_mismatch),
        Ok(TypeKind::Builtin(BuiltinType::Bool)) => value
            .as_boolean()
            .map(RuntimeValue::Boolean)
            .ok_or_else(native_task_result_mismatch),
        #[cfg(feature = "solution-native-baseline")]
        Ok(TypeKind::Builtin(BuiltinType::String)) if value.tag == VJ_VALUE_HEAP_HANDLE => {
            state.decode_native_heap_value(value)
        }
        Ok(TypeKind::Task(_)) if value.tag == VJ_VALUE_TASK_HANDLE => {
            state.decode_native_task(value).map(RuntimeValue::Task)
        }
        _ => Err(native_task_result_mismatch()),
    }
}

#[cfg(feature = "solution-native-baseline")]
fn native_task_result_mismatch() -> RuntimeError {
    RuntimeError {
        module: None,
        span: None,
        kind: RuntimeErrorKind::TaskResultTypeMismatch,
    }
}

fn validate_native_signature(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    allow_void_result: bool,
) -> Result<(), NativeCompileError> {
    let fail = |message: &str| NativeCompileError::new(function.module, None, message.to_owned());
    if function.asynchronous && !allow_void_result {
        return Err(fail(
            "native async functions must enter through the runtime task-creation boundary",
        ));
    }
    if !function.captures.is_empty() {
        return Err(fail(
            "native direct calls do not yet lower captured functions",
        ));
    }
    if function.result.is_some()
        && !(allow_void_result && is_builtin(program, function.result, BuiltinType::Void))
        && !function
            .result
            .is_some_and(|ty| native_value_tag(program, ty).is_some())
        && !(allow_void_result && function.result.is_some_and(|ty| is_task_type(program, ty)))
    {
        return Err(fail(
            "native baseline direct calls require a supported result type",
        ));
    }
    if function.parameters.iter().any(|parameter| {
        parameter.variadic
            || (native_value_tag(program, parameter.ty).is_none()
                && !is_function_type(program, parameter.ty))
    }) {
        return Err(fail(
            "native baseline direct calls require non-variadic supported parameter types",
        ));
    }
    Ok(())
}

fn reachable_functions<'a, 'types>(
    program: &'a TypedCfgProgram<'types>,
    entry: &'a TypedCfgFunction,
    functions: &HashMap<DeclarationId, &'a TypedCfgFunction>,
    callable_facts: &ProgramFunctionTargets,
) -> Result<Vec<&'a TypedCfgFunction>, NativeCompileError> {
    let mut pending = vec![entry.declaration.ok_or_else(|| {
        NativeCompileError::new(
            entry.module,
            None,
            "native baseline entry must be a named function".to_owned(),
        )
    })?];
    let mut reachable = Vec::new();
    let mut seen = std::collections::HashSet::new();
    while let Some(declaration) = pending.pop() {
        if !seen.insert(declaration) {
            continue;
        }
        let function = functions.get(&declaration).copied().ok_or_else(|| {
            NativeCompileError::new(
                declaration.module,
                None,
                "native direct-call target is not a checked function".to_owned(),
            )
        })?;
        reachable.push(function);

        let function_values = callable_facts.get(&declaration).ok_or_else(|| {
            NativeCompileError::new(
                function.module,
                None,
                "native callable analysis omitted a reachable function".to_owned(),
            )
        })?;
        let mut host_function_values = std::collections::HashSet::new();
        for block in &function.blocks {
            for instruction in &block.instructions {
                if let (
                    Some(result),
                    CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                        ModuleBinding::HostFunction(_),
                    )),
                ) = (instruction.result, &instruction.kind)
                {
                    host_function_values.insert(result.id);
                }
                if let (Some(result), CfgInstructionKind::LoadResolved(ResolvedValue::Prelude(_))) =
                    (instruction.result, &instruction.kind)
                {
                    host_function_values.insert(result.id);
                }
            }
        }
        for block in &function.blocks {
            for instruction in &block.instructions {
                if let CfgInstructionKind::Call { callee, .. } = &instruction.kind {
                    let Some(targets) = function_values.get(&callee.id) else {
                        if host_function_values.contains(&callee.id) {
                            continue;
                        }
                        let call_target = function
                            .blocks
                            .iter()
                            .flat_map(|block| &block.instructions)
                            .find(|definition| definition.result == Some(*callee))
                            .map(|definition| match &definition.kind {
                                CfgInstructionKind::Index { .. } => {
                                    "an indexed value (dynamic callable)"
                                }
                                CfgInstructionKind::MakeClosure { .. } => "a closure value",
                                CfgInstructionKind::LoadLocal(_) => "a local value",
                                CfgInstructionKind::Phi(_) => "a merged control-flow value",
                                _ => "a computed value",
                            })
                            .unwrap_or("an undefined CFG value");
                        return Err(NativeCompileError::new(
                            function.module,
                            Some(instruction.source),
                            format!(
                                "native baseline does not yet support indirect calls through {call_target}"
                            ),
                        ));
                    };
                    for target in targets {
                        if !functions
                            .get(target)
                            .is_some_and(|function| function.asynchronous)
                        {
                            pending.push(*target);
                        }
                    }
                }
            }
        }
    }
    let _program_lifetime = program;
    Ok(reachable)
}

fn resolve_function_target_sets(
    program: &TypedCfgProgram<'_>,
    function: &TypedCfgFunction,
    parameter_targets: &[Vec<DeclarationId>],
) -> HashMap<CfgValueId, Vec<DeclarationId>> {
    let mut values = HashMap::<CfgValueId, Vec<DeclarationId>>::new();
    let mut local_stores = HashMap::<LocalSlotId, Vec<CfgValueId>>::new();
    let mut local_loads = Vec::new();
    let mut phi_values = Vec::new();
    for block in &function.blocks {
        for instruction in &block.instructions {
            match (&instruction.result, &instruction.kind) {
                (
                    Some(result),
                    CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                        ModuleBinding::Declaration(declaration),
                    )),
                ) if find_declaration(program, *declaration).is_some() => {
                    values.insert(result.id, vec![*declaration]);
                }
                (Some(result), CfgInstructionKind::LoadLocal(slot)) => {
                    local_loads.push((result.id, *slot));
                    for (index, parameter) in function.parameters.iter().enumerate() {
                        if function.slot_for_binding(parameter.binding) == Some(*slot)
                            && let Some(targets) = parameter_targets.get(index)
                            && !targets.is_empty()
                        {
                            values.insert(result.id, targets.clone());
                        }
                    }
                }
                (Some(result), CfgInstructionKind::Phi(inputs)) => {
                    phi_values.push((result.id, inputs.clone()));
                }
                _ => {}
            }
            if let CfgInstructionKind::StoreLocal { slot, value } = &instruction.kind {
                local_stores.entry(*slot).or_default().push(value.id);
            }
        }
    }

    // Grow the possible-target sets only when every source is known. This
    // handles local reassignment and CFG merges without guessing about values
    // that came from parameters, indexing, closures, or runtime helpers.
    loop {
        let mut changed = false;
        for (result, inputs) in &phi_values {
            let sources = inputs
                .iter()
                .map(|input| input.value.id)
                .collect::<Vec<_>>();
            if sources.is_empty() || sources.iter().any(|source| !values.contains_key(source)) {
                continue;
            }
            let candidates = sources
                .iter()
                .flat_map(|source| values[source].iter().copied())
                .collect::<Vec<_>>();
            changed |= merge_function_targets(&mut values, *result, candidates);
        }
        for (result, slot) in &local_loads {
            let Some(stores) = local_stores.get(slot) else {
                continue;
            };
            if stores.is_empty() || stores.iter().any(|source| !values.contains_key(source)) {
                continue;
            }
            let candidates = stores
                .iter()
                .flat_map(|source| values[source].iter().copied())
                .collect::<Vec<_>>();
            changed |= merge_function_targets(&mut values, *result, candidates);
        }
        if !changed {
            break;
        }
    }
    for targets in values.values_mut() {
        targets.sort_by_key(|declaration| (declaration.module.index(), declaration.item_index));
        targets.dedup();
    }
    values
}

type ProgramFunctionTargets = HashMap<DeclarationId, HashMap<CfgValueId, Vec<DeclarationId>>>;

fn resolve_program_function_targets(
    program: &TypedCfgProgram<'_>,
    functions: &HashMap<DeclarationId, &TypedCfgFunction>,
    root: DeclarationId,
) -> ProgramFunctionTargets {
    let mut parameter_targets = functions
        .iter()
        .map(|(declaration, function)| {
            (
                *declaration,
                vec![Vec::<DeclarationId>::new(); function.parameters.len()],
            )
        })
        .collect::<HashMap<_, _>>();

    let mut reachable = std::collections::HashSet::from([root]);
    loop {
        let values = reachable
            .iter()
            .filter_map(|declaration| {
                let function = functions.get(declaration)?;
                let parameters = &parameter_targets[declaration];
                Some((
                    *declaration,
                    resolve_function_target_sets(program, function, parameters),
                ))
            })
            .collect::<ProgramFunctionTargets>();
        let mut changed = false;
        let mut discovered = Vec::new();

        for caller_id in &reachable {
            let Some(caller) = functions.get(caller_id) else {
                continue;
            };
            let caller_values = &values[caller_id];
            for block in &caller.blocks {
                for instruction in &block.instructions {
                    let CfgInstructionKind::Call { callee, arguments } = &instruction.kind else {
                        continue;
                    };
                    let Some(targets) = caller_values.get(&callee.id) else {
                        continue;
                    };
                    for target_id in targets {
                        let Some(target) = functions.get(target_id) else {
                            continue;
                        };
                        if target.asynchronous || target.parameters.len() != arguments.len() {
                            continue;
                        }
                        discovered.push(*target_id);
                        let Some(target_parameters) = parameter_targets.get_mut(target_id) else {
                            continue;
                        };
                        for (index, argument) in arguments.iter().enumerate() {
                            if !is_function_type(program, target.parameters[index].ty) {
                                continue;
                            }
                            let Some(argument_targets) = caller_values.get(&argument.value.id)
                            else {
                                continue;
                            };
                            for candidate in argument_targets {
                                if !target_parameters[index].contains(candidate) {
                                    target_parameters[index].push(*candidate);
                                    changed = true;
                                }
                            }
                        }
                    }
                }
            }
        }
        for declaration in discovered {
            changed |= reachable.insert(declaration);
        }
        if !changed {
            return values;
        }
    }
}

fn merge_function_targets(
    values: &mut HashMap<CfgValueId, Vec<DeclarationId>>,
    result: CfgValueId,
    candidates: Vec<DeclarationId>,
) -> bool {
    let targets = values.entry(result).or_default();
    let mut changed = false;
    for candidate in candidates {
        if !targets.contains(&candidate) {
            targets.push(candidate);
            changed = true;
        }
    }
    changed
}

#[cfg(feature = "solution-native-baseline")]
fn collect_async_dependencies(
    program: &TypedCfgProgram<'_>,
    functions: &[&TypedCfgFunction],
    callable_facts: &ProgramFunctionTargets,
) -> Vec<DeclarationId> {
    let mut dependencies = std::collections::HashSet::new();
    for function in functions {
        let Some(declaration) = function.declaration else {
            continue;
        };
        let Some(declarations) = callable_facts.get(&declaration) else {
            continue;
        };
        for block in &function.blocks {
            for instruction in &block.instructions {
                if let CfgInstructionKind::Call { callee, .. } = &instruction.kind
                    && let Some(targets) = declarations.get(&callee.id)
                {
                    dependencies.extend(targets.iter().copied().filter(|declaration| {
                        find_declaration(program, *declaration)
                            .is_some_and(|target| target.asynchronous)
                    }));
                }
            }
        }
    }
    let mut dependencies = dependencies.into_iter().collect::<Vec<_>>();
    dependencies.sort_by_key(|declaration| (declaration.module.index(), declaration.item_index));
    dependencies
}

fn find_declaration<'program>(
    program: &'program TypedCfgProgram<'_>,
    declaration: DeclarationId,
) -> Option<&'program TypedCfgFunction> {
    program
        .modules
        .iter()
        .flat_map(|module| module.functions.iter())
        .find(|function| function.declaration == Some(declaration))
}

#[cfg(feature = "solution-native-baseline")]
fn find_entry<'program>(
    program: &'program TypedCfgProgram<'program>,
    entry: DeclarationId,
) -> Option<&'program TypedCfgFunction> {
    program
        .modules
        .iter()
        .flat_map(|module| module.functions.iter())
        .find(|function| function.declaration == Some(entry))
}

#[cfg(feature = "solution-native-baseline")]
fn backend_error(
    module: Option<ModuleId>,
    span: Option<crate::syntax::Span>,
    message: impl Into<String>,
) -> RuntimeError {
    RuntimeError {
        module,
        span,
        kind: RuntimeErrorKind::NativeBackendCompile(message.into()),
    }
}

#[cfg(all(test, feature = "solution-native-baseline"))]
mod tests {
    #[cfg(feature = "solution-native-baseline")]
    use super::native_safepoint_values;
    use super::{
        NativeActivation, NativeBaselineBackend, NativeCompiledFunction, NativeHostAdapter,
        NativeRuntimeContext, NativeSafepointRoots, find_entry,
    };
    use crate::cfg_ir::{
        CfgBasicBlock, CfgBlockId, CfgCallArgument, CfgInstruction, CfgInstructionKind, CfgLiteral,
        CfgTerminator, CfgValue, CfgValueId, TypedCfgFunction, TypedCfgModule, TypedCfgProgram,
    };
    use crate::execution::{
        ExecutionState, HostFunctions, RuntimeError, RuntimeErrorKind, RuntimeValue,
    };
    use crate::execution_backend::{ExecutionBackend, ExecutionSession};
    use crate::module_graph::{
        HostFunctionId, HostFunctionSpec, HostModule, HostModuleId, HostModuleKey, HostModuleSpec,
        ModuleId,
    };
    use crate::native_abi::{
        VJ_VALUE_HEAP_HANDLE, VJ_VALUE_TASK_HANDLE, VjNativeFrame, VjStatus, VjValue,
    };
    use crate::semantic::{DeclarationId, ModuleBinding, ResolvedValue};
    use crate::types::{BuiltinType, ExternalFunctionSignature, ExternalType, TypeKind, TypeStore};
    use std::collections::HashMap;
    use std::sync::Arc;

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn native_helper_safepoint_snapshot_includes_arguments_and_activation_slots() {
        let root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (3_u64 << 32) | 11,
        };
        let frame_root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (5_u64 << 32) | 17,
        };
        let generated_root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (7_u64 << 32) | 19,
        };
        let generated_register_root = VjValue {
            auxiliary: 0,
            ..generated_root
        };
        let parent_root = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 9,
            payload: (8_u64 << 32) | 23,
        };
        let scalar_root = VjValue::integer(99);
        let generated_values = [generated_register_root, scalar_root];
        let parent_values = [parent_root];
        let parent_frame = NativeSafepointRoots {
            previous: std::ptr::null_mut(),
            value_count: parent_values.len() as u32,
            reserved: 0,
            values: parent_values.as_ptr(),
        };
        let generated_frame = NativeSafepointRoots {
            previous: (&parent_frame as *const NativeSafepointRoots).cast_mut(),
            value_count: generated_values.len() as u32,
            reserved: 0,
            values: generated_values.as_ptr(),
        };
        let mut slots = [frame_root];
        let frame_arguments = [VjValue::integer(4)];
        let frame = VjNativeFrame {
            resume_state: 0,
            slot_count: slots.len() as u32,
            values: slots.as_mut_ptr(),
            argument_count: frame_arguments.len() as u32,
            reserved: 0,
            arguments: frame_arguments.as_ptr(),
            awaited_task: VjValue::null(),
            resume_value: VjValue::null(),
            result: VjValue::null(),
        };
        let call_arguments = [root];

        let roots = unsafe {
            native_safepoint_values(
                (&frame as *const VjNativeFrame).cast_mut(),
                &call_arguments,
                (&generated_frame as *const NativeSafepointRoots).cast_mut(),
                9,
                10,
            )
        }
        .unwrap();

        assert!(roots.contains(&root));
        assert!(roots.contains(&frame_root));
        assert!(roots.contains(&generated_root));
        assert!(roots.contains(&parent_root));
        assert!(!roots.contains(&VjValue::integer(4)));
        assert!(!roots.contains(&scalar_root));
    }

    #[test]
    fn native_internal_call_abi_rejects_async_functions() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let module_id = ModuleId::from_index(0);
        let program = TypedCfgProgram::from_parts(
            &types,
            Vec::new(),
            Vec::new(),
            Vec::new(),
            HashMap::new(),
            HashMap::new(),
        );
        let function = TypedCfgFunction {
            module: module_id,
            declaration: Some(DeclarationId {
                module: module_id,
                item_index: 0,
            }),
            closure_code: None,
            asynchronous: true,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(int),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count: 0,
            blocks: Vec::new(),
        };

        let error = super::validate_native_signature(&program, &function, false).unwrap_err();
        assert_eq!(
            error.message,
            "native async functions must enter through the runtime task-creation boundary"
        );
    }

    #[test]
    fn native_task_continuations_publish_managed_handles_for_gc_tracing() {
        let mut activation = NativeActivation::default();
        assert!(activation.is_root_safe());
        let handle = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        activation.slots.push(handle);
        assert!(activation.is_root_safe());
        assert_eq!(
            activation.runtime_value_handles().collect::<Vec<_>>(),
            [handle]
        );
        activation.slots.clear();
        activation.awaited_task = VjValue {
            tag: VJ_VALUE_TASK_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        assert!(activation.is_root_safe());
        assert_eq!(activation.runtime_task_handles().collect::<Vec<_>>(), []);
        activation.awaited_task = VjValue::null();
        activation.slots.push(VjValue {
            tag: VJ_VALUE_TASK_HANDLE,
            auxiliary: 1,
            payload: 2,
        });
        assert_eq!(
            activation.runtime_task_handles().collect::<Vec<_>>(),
            [VjValue {
                tag: VJ_VALUE_TASK_HANDLE,
                auxiliary: 1,
                payload: 2,
            }]
        );
    }

    #[test]
    fn native_task_continuation_stores_success_or_failure_for_resume() {
        let mut activation = NativeActivation::default();
        activation.awaited_task = VjValue {
            tag: VJ_VALUE_TASK_HANDLE,
            auxiliary: 1,
            payload: 1,
        };
        activation.set_resume_outcome(Ok(RuntimeValue::Integer(42)));
        assert_eq!(activation.awaited_task, VjValue::null());
        assert_eq!(activation.resume_value.as_integer(), Some(42));
        assert!(activation.resume_error.is_none());
        assert!(activation.is_root_safe());

        let error = RuntimeError {
            module: None,
            span: None,
            kind: RuntimeErrorKind::HostFailure("host failed".to_owned()),
        };
        activation.set_resume_outcome(Err(error.clone()));
        assert_eq!(activation.resume_value, VjValue::null());
        assert_eq!(activation.resume_error, Some(error));
    }

    unsafe extern "C" fn resumable_activation_probe(
        _context: *mut std::ffi::c_void,
        frame: *mut VjNativeFrame,
    ) -> VjStatus {
        if frame.is_null() {
            return VjStatus::FAILED;
        }
        // SAFETY: NativeActivation::invoke passes a live writable frame for
        // the duration of this callback.
        let frame = unsafe { &mut *frame };
        match frame.resume_state {
            0 if frame.slot_count == 1
                && frame.argument_count == 1
                && !frame.values.is_null()
                && !frame.arguments.is_null() =>
            {
                // SAFETY: pointer/count validation above confirms each record
                // is present in the invocation-owned backing storage.
                let argument = unsafe { *frame.arguments };
                unsafe { *frame.values = argument };
                frame.awaited_task = VjValue {
                    tag: VJ_VALUE_TASK_HANDLE,
                    auxiliary: 1,
                    payload: 1,
                };
                frame.resume_state = 7;
                VjStatus::PENDING
            }
            7 if frame.slot_count == 1
                && frame.argument_count == 0
                && !frame.values.is_null()
                && frame.arguments.is_null()
                && frame.awaited_task == VjValue::null()
                && frame.resume_value == VjValue::integer(17) =>
            {
                // SAFETY: the owned activation still supplies one slot.
                let spilled = unsafe { *frame.values };
                if spilled != frame.resume_value {
                    return VjStatus::FAILED;
                }
                frame.result = frame.resume_value;
                frame.resume_state = 0;
                VjStatus::OK
            }
            _ => VjStatus::FAILED,
        }
    }

    #[test]
    fn native_activation_keeps_continuation_slots_separate_from_call_arguments() {
        let mut activation = NativeActivation {
            slots: vec![VjValue::default()],
            ..NativeActivation::default()
        };
        let arguments = [VjValue::integer(17)];
        assert_eq!(
            activation.invoke(resumable_activation_probe, std::ptr::null_mut(), &arguments,),
            Some(VjStatus::PENDING)
        );
        assert_eq!(activation.resume_state, 7);
        assert_eq!(activation.slots, arguments);
        assert_eq!(activation.awaited_task.tag, VJ_VALUE_TASK_HANDLE);

        activation.awaited_task = VjValue::null();
        activation.resume_value = VjValue::integer(17);
        assert_eq!(
            activation.invoke(resumable_activation_probe, std::ptr::null_mut(), &[],),
            Some(VjStatus::OK)
        );
        assert_eq!(activation.resume_state, 0);
        assert_eq!(activation.result, VjValue::integer(17));
    }

    struct NoHost;

    impl HostFunctions for NoHost {
        fn link(
            &mut self,
            _modules: &[crate::module_graph::HostModule],
            _types: &TypeStore,
        ) -> Result<(), String> {
            Ok(())
        }

        fn call(
            &mut self,
            _function: crate::semantic::ResolvedValue,
            _arguments: &[RuntimeValue],
            _context: &mut crate::execution::HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            Err("unexpected host call".to_owned())
        }
    }

    #[derive(Default)]
    struct TaskCreatingHost {
        task: Option<crate::execution::TaskId>,
    }

    impl HostFunctions for TaskCreatingHost {
        fn link(
            &mut self,
            _modules: &[crate::module_graph::HostModule],
            _types: &TypeStore,
        ) -> Result<(), String> {
            Ok(())
        }

        fn call(
            &mut self,
            _function: crate::semantic::ResolvedValue,
            _arguments: &[RuntimeValue],
            context: &mut crate::execution::HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            let task = context
                .create_pending_task_for_call()
                .map_err(|error| format!("task creation failed: {:?}", error.kind))?;
            self.task = Some(task);
            Ok(RuntimeValue::Task(task))
        }
    }

    #[test]
    fn native_host_call_passes_checked_task_result_type_to_host_context() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let task_int = types.intern(TypeKind::Task(int)).unwrap();
        let host_module = HostModule {
            id: HostModuleId::from_index(0),
            spec: HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.test".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "createTask".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: Vec::new(),
                        result: ExternalType::Task(Box::new(ExternalType::Builtin(
                            BuiltinType::Int,
                        ))),
                    },
                }],
            },
        };
        let program = TypedCfgProgram::from_parts(
            &types,
            Vec::new(),
            Vec::new(),
            vec![host_module],
            HashMap::new(),
            HashMap::new(),
        );
        let mut state = ExecutionState::new(&program).unwrap();
        let mut host = TaskCreatingHost::default();
        let mut adapter = NativeHostAdapter {
            program: &program,
            host: &mut host,
            state: &mut state,
            error: None,
        };

        let encoded = adapter
            .call(0, 0, VJ_VALUE_TASK_HANDLE, task_int.index(), &[])
            .unwrap();
        drop(adapter);

        let task = host
            .task
            .expect("host should create the declared task type");
        assert_eq!(state.decode_native_task(encoded), Ok(task));
    }

    #[test]
    fn native_generated_suspend_and_resume_preserve_task_result_type() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let task_int = types.intern(TypeKind::Task(int)).unwrap();
        let host_function_type = types
            .intern(TypeKind::Function {
                parameters: Vec::new(),
                result: task_int,
            })
            .unwrap();
        let module_id = ModuleId::from_index(0);
        let entry = DeclarationId {
            module: module_id,
            item_index: 0,
        };
        let host_module = HostModule {
            id: HostModuleId::from_index(0),
            spec: HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.test".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "createTask".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: Vec::new(),
                        result: ExternalType::Task(Box::new(ExternalType::Builtin(
                            BuiltinType::Int,
                        ))),
                    },
                }],
            },
        };
        let function = TypedCfgFunction {
            module: module_id,
            declaration: Some(entry),
            closure_code: None,
            asynchronous: true,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(int),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count: 5,
            blocks: vec![
                CfgBasicBlock {
                    id: CfgBlockId(0),
                    instructions: vec![
                        CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: Some(CfgValue {
                                id: CfgValueId(0),
                                ty: int,
                            }),
                            kind: CfgInstructionKind::Literal(CfgLiteral::Integer("10".to_owned())),
                        },
                        CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: Some(CfgValue {
                                id: CfgValueId(1),
                                ty: host_function_type,
                            }),
                            kind: CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                                ModuleBinding::HostFunction(HostFunctionId::new(
                                    HostModuleId::from_index(0),
                                    0,
                                )),
                            )),
                        },
                        CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: Some(CfgValue {
                                id: CfgValueId(2),
                                ty: task_int,
                            }),
                            kind: CfgInstructionKind::Call {
                                callee: CfgValue {
                                    id: CfgValueId(1),
                                    ty: host_function_type,
                                },
                                arguments: Vec::<CfgCallArgument>::new(),
                            },
                        },
                    ],
                    terminator: CfgTerminator::Suspend {
                        task: CfgValue {
                            id: CfgValueId(2),
                            ty: task_int,
                        },
                        task_type: task_int,
                        result_type: int,
                        resume: CfgBlockId(1),
                    },
                },
                CfgBasicBlock {
                    id: CfgBlockId(1),
                    instructions: vec![
                        CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: Some(CfgValue {
                                id: CfgValueId(3),
                                ty: int,
                            }),
                            kind: CfgInstructionKind::ResumeValue,
                        },
                        CfgInstruction {
                            source: crate::syntax::Span { start: 0, end: 0 },
                            result: Some(CfgValue {
                                id: CfgValueId(4),
                                ty: int,
                            }),
                            kind: CfgInstructionKind::Binary {
                                operator: "+".to_owned(),
                                left: CfgValue {
                                    id: CfgValueId(0),
                                    ty: int,
                                },
                                right: CfgValue {
                                    id: CfgValueId(3),
                                    ty: int,
                                },
                            },
                        },
                    ],
                    terminator: CfgTerminator::Return(Some(CfgValue {
                        id: CfgValueId(4),
                        ty: int,
                    })),
                },
            ],
        };
        let program = TypedCfgProgram::from_parts(
            &types,
            vec![TypedCfgModule {
                module: module_id,
                constants: Vec::new(),
                globals: Vec::new(),
                initializer: None,
                functions: vec![function],
                closures: Vec::new(),
            }],
            vec![module_id],
            vec![host_module],
            HashMap::from([(module_id, Arc::from(""))]),
            HashMap::new(),
        );
        let mut state = ExecutionState::new(&program).unwrap();
        let function = find_entry(&program, entry).unwrap();
        let compiled = NativeCompiledFunction::compile(&program, function)
            .unwrap_or_else(|error| panic!("native await lowering failed: {}", error.message));
        let mut host = TaskCreatingHost::default();
        let mut activation = compiled.new_activation();
        assert_eq!(activation.slots.len(), 1);
        let mut adapter = NativeHostAdapter {
            program: &program,
            host: &mut host,
            state: &mut state,
            error: None,
        };
        let mut runtime_context = NativeRuntimeContext {
            status: 0,
            depth: 1,
            user_data: (&mut adapter as *mut NativeHostAdapter<'_, '_>).cast(),
            frame: std::ptr::null_mut(),
            safepoint_roots: std::ptr::null_mut(),
            pending_result_type: None,
            resume_error: None,
        };
        let status = activation
            .invoke(
                compiled.entry,
                (&mut runtime_context as *mut NativeRuntimeContext).cast(),
                &[],
            )
            .expect("generated async entry should return a native status");
        assert_eq!(status, VjStatus::PENDING);
        assert!(runtime_context.safepoint_roots.is_null());
        assert_eq!(runtime_context.pending_result_type, Some(int));
        assert_eq!(adapter.error, None);
        assert_eq!(activation.slots[0].as_integer(), Some(10));
        drop(adapter);
        let task = host.task.expect("generated host call should create a task");
        let encoded = state.encode_native_task(task).unwrap();
        assert_eq!(activation.awaited_task, encoded);
        assert_eq!(activation.resume_state, 1);

        activation.set_resume_outcome(Ok(RuntimeValue::Integer(41)));
        let mut adapter = NativeHostAdapter {
            program: &program,
            host: &mut host,
            state: &mut state,
            error: None,
        };
        let mut runtime_context = NativeRuntimeContext {
            status: 0,
            depth: 1,
            user_data: (&mut adapter as *mut NativeHostAdapter<'_, '_>).cast(),
            frame: std::ptr::null_mut(),
            safepoint_roots: std::ptr::null_mut(),
            pending_result_type: None,
            resume_error: None,
        };
        let resumed = activation
            .invoke(
                compiled.entry,
                (&mut runtime_context as *mut NativeRuntimeContext).cast(),
                &[],
            )
            .expect("generated async entry should resume");
        assert_eq!(resumed, VjStatus::OK);
        assert!(runtime_context.safepoint_roots.is_null());
        assert_eq!(activation.result.as_integer(), Some(51));
        assert_eq!(activation.resume_state, 0);
        assert_eq!(activation.awaited_task, VjValue::null());
        assert_eq!(adapter.error, None);
    }

    struct TaskCompletingHost {
        task: Option<crate::execution::TaskId>,
        link_calls: usize,
    }

    impl HostFunctions for TaskCompletingHost {
        fn link(
            &mut self,
            _modules: &[crate::module_graph::HostModule],
            _types: &TypeStore,
        ) -> Result<(), String> {
            self.link_calls += 1;
            Ok(())
        }

        fn call(
            &mut self,
            _function: crate::semantic::ResolvedValue,
            _arguments: &[RuntimeValue],
            context: &mut crate::execution::HostCallContext<'_>,
        ) -> Result<RuntimeValue, String> {
            let task = context
                .create_pending_task_for_call()
                .map_err(|error| format!("task creation failed: {:?}", error.kind))?;
            self.task = Some(task);
            Ok(RuntimeValue::Task(task))
        }

        fn wait_for_event(
            &mut self,
            _timeout: std::time::Duration,
        ) -> Result<crate::execution::HostEventPoll, String> {
            let Some(task) = self.task.take() else {
                return Ok(crate::execution::HostEventPoll::Unavailable);
            };
            Ok(crate::execution::HostEventPoll::Event(
                crate::execution::HostEvent::TaskCompletion(crate::execution::HostTaskCompletion {
                    task,
                    outcome: Ok(crate::execution::HostValue::Integer(42)),
                }),
            ))
        }
    }

    #[test]
    fn native_host_task_uses_the_shared_interpreter_completion_owner() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let task_int = types.intern(TypeKind::Task(int)).unwrap();
        let host_function_type = types
            .intern(TypeKind::Function {
                parameters: Vec::new(),
                result: task_int,
            })
            .unwrap();
        let module_id = ModuleId::from_index(0);
        let entry = DeclarationId {
            module: module_id,
            item_index: 0,
        };
        let host_module = HostModule {
            id: HostModuleId::from_index(0),
            spec: HostModuleSpec {
                key: HostModuleKey {
                    name: "intrinsic.test".to_owned(),
                    abi_version: 1,
                },
                nominal_types: Vec::new(),
                functions: vec![HostFunctionSpec {
                    name: "createTask".to_owned(),
                    signature: ExternalFunctionSignature {
                        parameters: Vec::new(),
                        result: ExternalType::Task(Box::new(ExternalType::Builtin(
                            BuiltinType::Int,
                        ))),
                    },
                }],
            },
        };
        let function = TypedCfgFunction {
            module: module_id,
            declaration: Some(entry),
            closure_code: None,
            asynchronous: false,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(task_int),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count: 2,
            blocks: vec![CfgBasicBlock {
                id: CfgBlockId(0),
                instructions: vec![
                    CfgInstruction {
                        source: crate::syntax::Span { start: 0, end: 0 },
                        result: Some(CfgValue {
                            id: CfgValueId(0),
                            ty: host_function_type,
                        }),
                        kind: CfgInstructionKind::LoadResolved(ResolvedValue::Module(
                            ModuleBinding::HostFunction(HostFunctionId::new(
                                HostModuleId::from_index(0),
                                0,
                            )),
                        )),
                    },
                    CfgInstruction {
                        source: crate::syntax::Span { start: 0, end: 0 },
                        result: Some(CfgValue {
                            id: CfgValueId(1),
                            ty: task_int,
                        }),
                        kind: CfgInstructionKind::Call {
                            callee: CfgValue {
                                id: CfgValueId(0),
                                ty: host_function_type,
                            },
                            arguments: Vec::new(),
                        },
                    },
                ],
                terminator: CfgTerminator::Return(Some(CfgValue {
                    id: CfgValueId(1),
                    ty: task_int,
                })),
            }],
        };
        let program = TypedCfgProgram::from_parts(
            &types,
            vec![TypedCfgModule {
                module: module_id,
                constants: Vec::new(),
                globals: Vec::new(),
                initializer: None,
                functions: vec![function],
                closures: Vec::new(),
            }],
            vec![module_id],
            vec![host_module],
            HashMap::from([(module_id, Arc::from(""))]),
            HashMap::new(),
        );
        let mut host = TaskCompletingHost {
            task: None,
            link_calls: 0,
        };
        let mut backend = NativeBaselineBackend;
        let mut session = backend.create_session(&program, &mut host).unwrap();

        assert_eq!(
            session.run_application(entry, true),
            Ok(RuntimeValue::Integer(42))
        );
        drop(session);
        assert_eq!(host.link_calls, 1);
        assert!(host.task.is_none());
    }

    #[test]
    fn compiles_checked_integer_cfg_to_native_machine_code() {
        let mut types = TypeStore::new().unwrap();
        let int = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let module_id = ModuleId::from_index(0);
        let entry = DeclarationId {
            module: module_id,
            item_index: 0,
        };
        let function = TypedCfgFunction {
            module: module_id,
            declaration: Some(entry),
            closure_code: None,
            asynchronous: false,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(int),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count: 3,
            blocks: vec![CfgBasicBlock {
                id: CfgBlockId(0),
                instructions: vec![
                    CfgInstruction {
                        source: crate::syntax::Span { start: 0, end: 0 },
                        result: Some(CfgValue {
                            id: CfgValueId(0),
                            ty: int,
                        }),
                        kind: CfgInstructionKind::Literal(CfgLiteral::Integer("20".to_owned())),
                    },
                    CfgInstruction {
                        source: crate::syntax::Span { start: 0, end: 0 },
                        result: Some(CfgValue {
                            id: CfgValueId(1),
                            ty: int,
                        }),
                        kind: CfgInstructionKind::Literal(CfgLiteral::Integer("22".to_owned())),
                    },
                    CfgInstruction {
                        source: crate::syntax::Span { start: 0, end: 0 },
                        result: Some(CfgValue {
                            id: CfgValueId(2),
                            ty: int,
                        }),
                        kind: CfgInstructionKind::Binary {
                            operator: "+".to_owned(),
                            left: CfgValue {
                                id: CfgValueId(0),
                                ty: int,
                            },
                            right: CfgValue {
                                id: CfgValueId(1),
                                ty: int,
                            },
                        },
                    },
                ],
                terminator: CfgTerminator::Return(Some(CfgValue {
                    id: CfgValueId(2),
                    ty: int,
                })),
            }],
        };
        let program = TypedCfgProgram::from_parts(
            &types,
            vec![TypedCfgModule {
                module: module_id,
                constants: Vec::new(),
                globals: Vec::new(),
                initializer: None,
                functions: vec![function],
                closures: Vec::new(),
            }],
            vec![module_id],
            Vec::new(),
            HashMap::from([(module_id, Arc::from(""))]),
            HashMap::new(),
        );
        let mut backend = NativeBaselineBackend;
        let mut state = ExecutionState::new(&program).unwrap();
        let function = find_entry(&program, entry).unwrap();
        let compiled = NativeCompiledFunction::compile(&program, function)
            .unwrap_or_else(|error| panic!("native CFG compilation failed: {}", error.message));
        let result = backend
            .execute_entry(&program, &mut state, &compiled, entry, &mut NoHost, false)
            .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));

        let mut host = NoHost;
        let mut session = backend.create_session(&program, &mut host).unwrap();
        assert_eq!(
            session.run_application(entry, false).unwrap(),
            RuntimeValue::Integer(42)
        );
        let retained_module =
            std::ptr::from_ref(&session.compiled_entries.get(&entry).unwrap().module);
        assert_eq!(
            session.run_application(entry, false).unwrap(),
            RuntimeValue::Integer(42)
        );
        assert_eq!(session.compiled_entries.len(), 1);
        assert_eq!(
            std::ptr::from_ref(&session.compiled_entries.get(&entry).unwrap().module),
            retained_module,
            "the JIT module remains owned by the execution session across runs"
        );
    }
}
